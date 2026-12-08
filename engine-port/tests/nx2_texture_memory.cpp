// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <iostream>
#include <limits>
#include "video_core/texture_cache/kodama_texture_memory.h"
using namespace VideoCommon::KodamaTextureMemory;
int main() {
    constexpr std::size_t MiB = 1U << 20, cap = 64 * MiB;
    unsigned checks = 0;
    for (std::size_t n=0; n<=cap+MiB; n+=4093) {
        auto result=UploadCapacity(n,cap);
        assert(result>=n && result-n<MiB);
        assert(n>cap ? result==n : result<=cap);
        checks+=2;
    }
    assert(UploadCapacity(std::numeric_limits<std::size_t>::max(),cap)==std::numeric_limits<std::size_t>::max());
    assert(UploadCapacity(0,cap)==0);
    assert(UploadCapacity(cap,cap)==cap);
    checks+=3;
    for (std::uint64_t available=0; available<=8192*MiB; available+=MiB) {
        for (std::uint64_t reserve : {256ULL*MiB,1280ULL*MiB}) {
            assert(SubtractFloor(available,reserve)==(available>=reserve?available-reserve:0));
            ++checks;
        }
    }
    Common::ScratchBuffer<unsigned char> scratch, original;
    unsigned old_growth=0,new_growth=0;
    for (std::size_t n=MiB; n<2*MiB; n+=4096) {
        old_growth+=n>original.capacity();
        new_growth+=n>scratch.capacity();
        original.resize_destructive(n);
        ResizeUploadScratch(scratch,n,cap);
        assert(scratch.size()==n && scratch.capacity()>=n && scratch.capacity()<=cap);
        scratch.data()[n-1]=42;
        assert(scratch.data()[n-1]==42);
        checks+=2;
    }
    assert(old_growth==256 && new_growth==2);
    auto pointer=scratch.data();
    ResizeUploadScratch(scratch,1,cap);
    assert(scratch.size()==1 && scratch.data()==pointer);
    ResizeUploadScratch(scratch,0,cap);
    assert(scratch.size()==0 && scratch.data()==pointer);
    ResizeUploadScratch(scratch,cap+1,cap);
    assert(scratch.size()==cap+1 && scratch.capacity()==cap+1);
    scratch.release();
    assert(scratch.size()==0 && scratch.capacity()==0);
    checks+=5;
    std::cout<<checks<<" checks passed; synthetic upload growth events: "<<old_growth<<" -> "<<new_growth<<"\n";
}
