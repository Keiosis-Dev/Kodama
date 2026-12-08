// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <cassert>
#include <limits>
#include <vector>
#include "video_core/renderer_vulkan/kodama_driver_cache_policy.h"
using namespace Vulkan::Kodama;
static void put(std::span<char> b, unsigned off, std::uint32_t x) {
    for (unsigned i=0; i<4; ++i) b[off+i]=static_cast<char>((x>>(8*i))&255);
}
int main() {
    constexpr std::uint32_t vendor=0x5143, device=0x12345678;
    std::array<std::uint8_t,16> uuid{};
    for (unsigned i=0;i<uuid.size();++i) uuid[i]=static_cast<std::uint8_t>(0x80+i);
    std::array<char,64> data{};
    put(data,0,32); put(data,4,1); put(data,8,vendor); put(data,12,device);
    for (unsigned i=0;i<uuid.size();++i) data[16+i]=static_cast<char>(uuid[i]);
    auto valid=[&](std::span<const char> b){return DriverCacheCompatible(b,vendor,device,uuid);};
    assert(valid(data)); assert(valid(std::span(data).first(32)));
    for(unsigned n=0;n<32;++n) assert(!valid(std::span(data).first(n)));
    for(unsigned i=0;i<32;++i) {auto copy=data;copy[i]^=1;assert(!valid(copy));}
    for(unsigned i=32;i<data.size();++i) {auto copy=data;copy[i]^=1;assert(valid(copy));} // opaque payload, not a CRC
    assert(!DriverCacheCompatible(data,vendor+1,device,uuid));
    assert(!DriverCacheCompatible(data,vendor,device+1,uuid));
    auto wrong=uuid; wrong.back()^=1; assert(!DriverCacheCompatible(data,vendor,device,wrong));
    assert(!DriverCacheSizeAllowed(0)); assert(!DriverCacheSizeAllowed(31));
    assert(DriverCacheSizeAllowed(32)); assert(DriverCacheSizeAllowed(AndroidDriverCacheLimit));
    assert(!DriverCacheSizeAllowed(AndroidDriverCacheLimit+1));
    assert(!DriverCacheSizeAllowed(std::numeric_limits<std::uintmax_t>::max()));
    std::vector<char> large(AndroidDriverCacheLimit+1);
    std::copy(data.begin(),data.end(),large.begin());
    assert(valid(std::span(large).first(AndroidDriverCacheLimit))); assert(!valid(large));
}
