// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <iostream>
#include "jni/kodama_driver_launch.h"
using namespace KodamaDriverLaunch;
int main() {
    int custom_obj=1, system_obj=2, bad_obj=3; unsigned cases=0;
    for (bool requested : {false,true}) for (bool busy : {false,true})
    for (int c : {0,1,2}) for (int s : {0,1,2}) {
        int custom_calls=0,system_calls=0, rejected=0;
        auto r=Select(requested,busy,[&]() -> void* {++custom_calls; return c==0?nullptr:c==1?&custom_obj:&bad_obj;},
            [&]() -> void* {++system_calls; return s==0?nullptr:s==1?&system_obj:&bad_obj;},
            [&](void* h){if(h==&bad_obj) ++rejected; return h && h!=&bad_obj;});
        auto expected=busy?Result::Busy:requested&&c==1?Result::Custom:s==1?Result::System:Result::Failed;
        assert(r.result==expected);
        assert(r.handle==(expected==Result::Custom?&custom_obj:expected==Result::System?&system_obj:nullptr));
        assert(custom_calls==(!busy&&requested?1:0));
        assert(system_calls==(!busy&&!(requested&&c==1)?1:0));
        assert(rejected==(custom_calls&&c==2?1:0)+(system_calls&&s==2?1:0));
        ++cases;
    }
    std::cout<<cases<<" driver selection scenarios passed\n";
}
