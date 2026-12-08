// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <optional>
#include <vector>
#include <iostream>
using u64 = std::uint64_t;
namespace VideoCommon {
#include "arena_clock.inc"
namespace Nx2Profile { bool Enabled() { return false; } }
}
namespace Settings { bool cap=true; bool SceneMemoryCapEnabled(){return cap;} }
enum class MemoryUsage { Upload, Download, DeviceLocal };
struct Scheduler {
    u64 current=100, done=0, waited=0; unsigned waits=0, finishes=0;
    u64 CurrentTick() const {return current;}
    bool IsFree(u64 tick) const {return tick<=done;}
    void Wait(u64 tick){assert(tick<current); ++waits; waited=tick; done=std::max(done,tick);}
    void Finish(){++finishes; done=current++;}
};
struct StagingBufferRef {int id;};
struct StagingBuffer {u64 tick; int id;};
struct StagingBuffers {std::vector<StagingBuffer> entries; size_t delete_index=1, iterate_index=1;};
std::atomic<u64> g_staging_bytes{};
struct StagingBufferPool {
    static constexpr size_t NUM_LEVELS=32;
    using StagingBuffersCache=std::array<StagingBuffers,NUM_LEVELS>;
    Scheduler scheduler;
    const VideoCommon::ArenaClock* clock=nullptr;
    std::array<StagingBuffersCache,3> caches{};
    unsigned creates=0, tries=0;
    bool reuse=false;
    bool IsFree(u64 tick) const noexcept;
    StagingBuffersCache& GetCache(MemoryUsage u){return caches[static_cast<size_t>(u)];}
    std::optional<StagingBufferRef> TryGetReservedBuffer(size_t, MemoryUsage u, bool){
        ++tries;
        if (reuse) for (auto& e:GetCache(u)[28].entries) if(IsFree(e.tick)) {
            e.tick=clock?clock->Now():scheduler.CurrentTick(); return StagingBufferRef{e.id};
        }
        return std::nullopt;
    }
    StagingBufferRef CreateStagingBuffer(size_t, MemoryUsage, bool){++creates;return {-1};}
    StagingBufferRef GetStagingBuffer(size_t,MemoryUsage,bool);
};
#include "staging_methods.inc"
int main(){
    constexpr auto U=MemoryUsage::Upload;
    constexpr auto D=MemoryUsage::Download;
    constexpr size_t request=1;
    // Actual ArenaClock translates stamps to scheduler ticks, including unmapped stamps.
    for(int i=0;i<1000;++i){
        VideoCommon::ArenaClock clock;
        clock.Map(90); // stamp 1 completed after wait
        clock.Map(100); // stamp 2 remains in open tick
        StagingBufferPool p; p.clock=&clock;
        auto& cache=p.GetCache(U); cache[28].entries={{1,1},{2,2},{3,3}};
        assert(p.GetStagingBuffer(request,U,false).id==-1);
        assert(p.scheduler.waits==1 && p.scheduler.waited==99 && p.scheduler.finishes==0);
        assert(p.scheduler.current==100 && p.creates==1 && p.tries==2);
        assert(cache[28].entries.size()==2 && cache[28].entries[0].id==2 && cache[28].entries[1].id==3);
        assert(cache[28].iterate_index==0 && cache[28].delete_index==0);
    }
    {StagingBufferPool p;auto& e=p.GetCache(U)[28].entries;e={{90,1},{100,2}};
     p.GetStagingBuffer(request,U,false); assert(e.size()==1&&e[0].id==2&&p.scheduler.finishes==0);}
    {StagingBufferPool p;p.reuse=true;auto& e=p.GetCache(U)[28].entries;e={{90,1},{100,2}};
     assert(p.GetStagingBuffer(request,U,false).id==1);assert(e.size()==2&&p.creates==0&&p.scheduler.waits==1);}
    {StagingBufferPool p;p.reuse=true;p.scheduler.done=99;p.GetCache(U)[28].entries={{90,1}};
     assert(p.GetStagingBuffer(request,U,false).id==1);assert(p.scheduler.waits==0&&p.creates==0);}
    for(int variant=0;variant<4;++variant){StagingBufferPool p;
        auto usage=variant==0?D:U; bool deferred=variant==1; Settings::cap=variant!=2;
        if(variant!=3)p.GetCache(usage)[28].entries={{90,1}};
        p.GetStagingBuffer(request,usage,deferred);assert(p.scheduler.waits==0&&p.scheduler.finishes==0&&p.creates==1);
    }
    Settings::cap=true;
    std::cout<<"1000 arena lifetime rounds and 7 staging scenarios passed\n";
}
