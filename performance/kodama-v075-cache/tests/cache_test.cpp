#include "../pipeline_cache.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace kodama::cache;
int main(){
    char t[]="/tmp/kodama-cache-XXXXXX"; assert(mkdtemp(t));
    std::string p=std::string(t)+"/cache";
    Device d{0x5143,123,{}}; d.uuid[0]=9;
    Bytes b(128,42); put(b.data(),32); put(b.data()+4,1); put(b.data()+8,d.vendor); put(b.data()+12,d.device); std::copy(d.uuid.begin(),d.uuid.end(),b.begin()+16);
    assert(crc(Bytes{'1','2','3','4','5','6','7','8','9'})==0xcbf43926u);
    assert(load(p,d).empty()); assert(save(p,d,b)); assert(load(p,d)==b);
    auto other=d; other.uuid[1]=2; assert(load(p,other).empty());
    other=d; other.device++; assert(load(p,other).empty());
    other=d; other.vendor++; assert(load(p,other).empty());
    auto bad=b; put(bad.data()+4,2); assert(!save(p,d,bad)); assert(load(p,d)==b);
    bad=b; put(bad.data(),31); assert(!save(p,d,bad));
    assert(!save(p,d,Bytes(31))); assert(!save(p,d,Bytes(max_payload+1)));
    {std::fstream f(p,std::ios::binary|std::ios::in|std::ios::out); f.seekp(60); f.put('X');}
    assert(load(p,d).empty()); assert(save(p,d,b));
    assert(truncate(p.c_str(),50)==0); assert(load(p,d).empty());
    assert(save(p,d,b)); {std::ofstream f(p,std::ios::binary|std::ios::app); f.put('X');} assert(load(p,d).empty());
    assert(save(p,d,b)); auto q=p+".link"; assert(symlink(p.c_str(),q.c_str())==0); assert(load(q,d).empty()); unlink(q.c_str());
    assert(mkfifo(q.c_str(),0600)==0); assert(load(q,d).empty()); unlink(q.c_str());
    assert(!save(p+"/missing",d,b));
    auto newer=b; newer.back()=7; assert(save(p,d,newer)); assert(load(p,d)==newer);
    unlink(p.c_str()); rmdir(t); std::cout<<"All pipeline cache checks passed\n";
}
