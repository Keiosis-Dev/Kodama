// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <deque>
#include <iostream>
#include <random>
#include <thread>
#include <vector>
#include "common/ring_buffer.h"
#include "video_core/renderer_vulkan/vk_master_semaphore.h"
#include "video_core/renderer_vulkan/vk_resource_pool.h"

struct Pool : Vulkan::ResourcePool {
    explicit Pool(Vulkan::MasterSemaphore& sem) : ResourcePool(sem, 4) {}
    using ResourcePool::CommitResource;
    std::size_t allocated{};
    void Allocate(std::size_t begin, std::size_t end) override {
        assert(begin == allocated && end - begin == 4);
        allocated = end;
    }
};

int main() {
    Common::RingBuffer<int, 16> ring;
    std::deque<int> reference;
    std::mt19937 rng(136);
    for (int i = 0; i < 100000; ++i) {
        const unsigned n = rng() % 25;
        switch (rng() % 4) {
        case 0: {
            std::vector<int> values(n);
            for (auto& v : values) v = static_cast<int>(rng() % 10000);
            const auto expected = std::min<std::size_t>(n, 16 - reference.size());
            assert(ring.Push(values.data(), n) == expected);
            reference.insert(reference.end(), values.begin(), values.begin()+expected);
            break;
        }
        case 1: {
            std::vector<int> values(n);
            const auto expected = std::min<std::size_t>(n, reference.size());
            assert(ring.Pop(values.data(), n) == expected);
            for (std::size_t j=0;j<expected;++j) {assert(values[j]==reference.front()); reference.pop_front();}
            break;
        }
        case 2:
            ring.DiscardAll(); reference.clear(); break;
        default: {
            auto values=ring.Pop(static_cast<std::size_t>(n));
            assert(values.size() == std::min<std::size_t>(n,reference.size()));
            for (auto v : values) {assert(v==reference.front());reference.pop_front();}
            break;
        }
        }
        assert(ring.Size()==reference.size());
    }
    ring.DiscardAll();
    assert(ring.Pop(nullptr,0)==0 && ring.Pop(nullptr,1)==0 && ring.Push(nullptr,0)==0);
    std::array<int,16> full{};
    assert(ring.Push(full)==16 && ring.Push(nullptr,1)==0);
    ring.DiscardAll();
    std::thread producer([&]{ for(int i=0;i<50000;++i) while(!ring.Push(&i,1)) std::this_thread::yield(); });
    for(int i=0;i<50000;++i){int v=-1;while(!ring.Pop(&v,1)) std::this_thread::yield();assert(v==i);}
    producer.join(); assert(ring.Size()==0);

    Vulkan::MasterSemaphore sem;
    Pool pool(sem);
    std::vector<u64> ticks;
    std::size_t hint=0;
    unsigned expected_refreshes=0;
    for (unsigned i=0;i<20000;++i) {
        sem.current++;
        if (rng()%4==0) sem.known=sem.current-1;
        sem.next=sem.known;
        if (rng()%3==0) sem.next=sem.current-1;
        auto search=[&](u64 tick){for(std::size_t j=0;j<ticks.size();++j){auto k=(hint+j)%ticks.size();if(ticks[k]<=tick)return k;}return ticks.size();};
        auto expected=search(sem.known);
        if(expected==ticks.size()){++expected_refreshes;expected=search(sem.next);}
        if(expected==ticks.size())ticks.resize(ticks.size()+4);
        ticks[expected]=sem.current; hint=(expected+1)%ticks.size();
        assert(pool.CommitResource()==expected);
        assert(pool.allocated==ticks.size() && sem.refreshes==expected_refreshes);
    }
    std::cout << "100000 ring operations, 50000 concurrent transfers, 20000 GPU pool decisions passed\n";
}
