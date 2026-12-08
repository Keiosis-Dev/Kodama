// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
#include <vector>
#include "audio_core/sink/kodama_audio_scratch.h"
#include "video_core/renderer_vulkan/kodama_compute_order.h"

int main() {
    using namespace AudioCore::Sink::Kodama;
    std::size_t capture_checks=0, scratch_checks=0, sort_checks=0;
    std::vector<std::int16_t> scratch;
    scratch.reserve(4096);
    const auto* original = scratch.data();
    for (std::size_t channels=0; channels<=8; ++channels) {
        for (int available=-3; available<=513; ++available) {
            const int expected=channels>=1 && channels<=6 && available>0 ?
                available / static_cast<int>(channels*2)*static_cast<int>(channels*2) : 0;
            assert(CaptureBytes(available,channels)==expected);
            for (int mode=0;mode<4;++mode) {
                int reads=0, consumes=0;
                int got=0;
                ReadCapture(available,channels,scratch,[&](std::int16_t* pcm,int n){
                    ++reads; assert(n==expected); std::fill_n(pcm,n/2,std::int16_t{42});
                    got=mode==0?n:mode==1?n-1:mode==2?-1:n+2;
                    return got;
                },[&](std::span<const std::int16_t> pcm,std::size_t frames){
                    ++consumes; assert(frames>0 && pcm.size()==frames*channels);
                    assert(pcm.size_bytes()==static_cast<std::size_t>(CaptureBytes(std::min(got,expected),channels)));
                    assert(std::ranges::all_of(pcm,[](auto v){return v==42;}));
                });
                assert(reads==(expected>0));
                assert(consumes==(expected>0 && CaptureBytes(std::min(got,expected),channels)>0));
                assert(scratch.data()==original); ++capture_checks;
            }
        }
    }
    assert(CaptureBytes(std::numeric_limits<int>::max(),6)%12==0);
    for (std::size_t count=0;count<=3000;++count) {
        WithZeroedSamples<1440>(count,[&](std::span<std::int16_t> pcm){
            assert(pcm.size()==count);
            assert(std::ranges::all_of(pcm,[](auto v){return v==0;}));
            std::fill(pcm.begin(),pcm.end(),std::int16_t{-123});
        }); ++scratch_checks;
    }
    std::mt19937 rng(115);
    for (int i=0;i<10000;++i) {
        std::vector<std::vector<std::uint64_t>> keys(rng()%40);
        for (auto& set:keys) {
            for (unsigned n=rng()%30;n>0;--n) set.push_back(rng()%25);
            std::ranges::sort(set);
        }
        std::vector<std::size_t> expected(keys.size());
        std::iota(expected.begin(),expected.end(),0);
        if (!keys.empty()) {
            const auto keeps_first=[&](std::size_t index){return std::ranges::includes(keys[index],keys.front());};
            std::ranges::stable_sort(expected,[&](auto lhs,auto rhs){
                const bool lhs_keeps=keeps_first(lhs);
                if(lhs_keeps!=keeps_first(rhs)) return lhs_keeps;
                return lhs_keeps && keys[lhs].size()>keys[rhs].size();
            });
        }
        assert(Vulkan::Kodama::ComputeTranslationOrder(keys)==expected); ++sort_checks;
    }
    std::cout<<capture_checks<<" capture cases, "<<scratch_checks<<" scratch cases, "<<sort_checks<<" ordering cases passed\n";
}
