// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_core/sink/kodama_pcm_diagnostics.h"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>
using AudioCore::Sink::Kodama::RepeatLastFrame;
int main() {
    std::size_t checks=0;
    const std::array<std::int16_t,6> last{-32768,32767,1,-2,301,-899};
    for(std::size_t c=1;c<=6;++c) for(std::size_t n=0;n<=2048;++n) {
        std::vector<std::int16_t> dst(n+4,77);
        RepeatLastFrame(std::span{dst}.subspan(2,n),std::span{last}.first(c));
        for(std::size_t i=0;i<n;++i) assert(dst[i+2]==last[i%c]);
        assert(dst[0]==77&&dst[1]==77&&dst[n+2]==77&&dst[n+3]==77);
        ++checks;
    }
    std::array<std::int16_t,2> sentinel{2,3}; RepeatLastFrame(sentinel,{});assert(sentinel[0]==2&&sentinel[1]==3);
    std::cout<<checks+1<<" underrun repetition cases passed\n";
}
