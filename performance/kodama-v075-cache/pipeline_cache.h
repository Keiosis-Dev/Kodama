#pragma once
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace kodama::cache {
using Bytes = std::vector<std::uint8_t>;
struct Device {
    std::uint32_t vendor, device;
    std::array<std::uint8_t,16> uuid;
};
constexpr std::size_t max_payload = 32u * 1024u * 1024u;
inline std::uint32_t le(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1])<<8) |
           (std::uint32_t(p[2])<<16) | (std::uint32_t(p[3])<<24);
}
inline void put(std::uint8_t* p, std::uint32_t v) {
    for (unsigned i=0;i<4;++i) p[i]=static_cast<std::uint8_t>(v>>(8*i));
}
inline bool compatible(const Bytes& b, const Device& d) {
    return b.size() >= 32 && b.size() <= max_payload &&
        le(b.data()) == 32 && le(b.data()+4) == 1 &&
        le(b.data()+8) == d.vendor && le(b.data()+12) == d.device &&
        std::equal(d.uuid.begin(),d.uuid.end(),b.begin()+16);
}
inline std::uint32_t crc(const Bytes& b) {
    static const auto table=[] {
        std::array<std::uint32_t,256> t{};
        for (std::uint32_t i=0;i<256;++i) {
            auto c=i; for(int j=0;j<8;++j) c=(c>>1)^((c&1)?0xedb88320u:0u);
            t[i]=c;
        } return t;
    }();
    std::uint32_t c=0xffffffffu;
    for (auto v:b) c=(c>>8)^table[(c^v)&255];
    return c^0xffffffffu;
}
struct Fd {
    int v;
    explicit Fd(int x):v(x){} ~Fd(){if(v>=0) ::close(v);}
    Fd(const Fd&)=delete; Fd& operator=(const Fd&)=delete;
};
inline bool read_all(int fd, std::uint8_t* p, std::size_t n) {
    while(n) { auto k=::read(fd,p,n); if(k<0 && errno==EINTR) continue;
        if(k<=0) return false;
        p+=k; n-=static_cast<std::size_t>(k);
    } return true;
}
inline bool write_all(int fd,const std::uint8_t* p,std::size_t n) {
    while(n) { auto k=::write(fd,p,n); if(k<0 && errno==EINTR) continue;
        if(k<=0) return false;
        p+=k; n-=static_cast<std::size_t>(k);
    } return true;
}
// Only use trusted, app-private paths. The wrapper is not a Vulkan blob.
inline Bytes load(const std::string& path,const Device& d) {
    Fd fd(::open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));
    struct stat st{};
    if(fd.v<0 || ::fstat(fd.v,&st)!=0 || !S_ISREG(st.st_mode) ||
       st.st_size<48 || st.st_size>static_cast<off_t>(max_payload+16)) return {};
    std::array<std::uint8_t,16> h{};
    if(!read_all(fd.v,h.data(),h.size()) || std::memcmp(h.data(),"KPCACHE1",8)!=0) return {};
    auto n=le(h.data()+8);
    if(n<32 || n>max_payload || st.st_size!=static_cast<off_t>(n+16)) return {};
    Bytes b(n);
    if(!read_all(fd.v,b.data(),b.size()) || !compatible(b,d) || crc(b)!=le(h.data()+12)) return {};
    std::uint8_t extra; ssize_t k;
    do { k=::read(fd.v,&extra,1); } while(k<0 && errno==EINTR);
    if(k!=0) return {};
    return b;
}
// Atomic replacement, preserving the old file on pre-rename failure.
// Caller serializes writers per path; no cache I/O on render thread.
inline bool save(const std::string& path,const Device& d,const Bytes& b) {
    if(!compatible(b,d)) return false;
    std::array<std::uint8_t,16> h{};
    std::memcpy(h.data(),"KPCACHE1",8);
    put(h.data()+8,static_cast<std::uint32_t>(b.size())); put(h.data()+12,crc(b));
    auto tmp=path+".tmp.XXXXXX";
    Fd fd(::mkstemp(tmp.data()));
    if(fd.v<0) return false;
    bool ok=::fcntl(fd.v,F_SETFD,FD_CLOEXEC)!=-1 &&
        write_all(fd.v,h.data(),h.size()) && write_all(fd.v,b.data(),b.size()) && ::fsync(fd.v)==0;
    int raw=fd.v; fd.v=-1;
    if(::close(raw)!=0) ok=false;
    if(ok) ok=::rename(tmp.c_str(),path.c_str())==0;
    if(!ok) ::unlink(tmp.c_str());
    // Parent directory fsync not performed: rename atomic, not power-loss durable.
    return ok;
}
} // namespace kodama::cache
