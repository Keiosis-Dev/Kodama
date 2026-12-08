// SPDX-License-Identifier: GPL-3.0-or-later
// Host fixture: includes verbatim PresentManager methods, with Vulkan and scheduler stubs.
#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <future>
#include <functional>
#include <mutex>
#include <semaphore>
#include <stop_token>
#include <thread>
#include <utility>
using namespace std::chrono_literals;
namespace vk { struct CommandBuffer {}; }
namespace VideoCommon::Nx2Profile {
enum class Zone { PresentWait };
struct Scope { explicit Scope(Zone) {} ~Scope() {} };
}
namespace Common {
enum class ThreadPriority { High };
void SetCurrentThreadName(const char*) {}
void SetCurrentThreadPriority(ThreadPriority) {}
void SetCurrentThreadToPerformanceCores() {}
struct DkbFrameTrace { static bool Enabled() { return false; } };
}
namespace Settings { struct { struct { bool GetValue() { return false; } } frame_gen; } values; }
constexpr int VK_COLOR_SPACE_SRGB_NONLINEAR_KHR=0;
void SleepUntil(std::chrono::steady_clock::time_point t) { std::this_thread::sleep_until(t); }
struct Fence {
    std::binary_semaphore entered{0}, ready{0};
    void Wait() { entered.release(); ready.acquire(); }
    void Reset() {}
};
struct Frame {
    Fence present_done;
    int color_space{}, game_frame_presents{};
    std::chrono::nanoseconds present_spacing{};
};
struct Scheduler {
    template<class F> void Record(F f) { f(vk::CommandBuffer{}); }
    void WaitWorker() {}
};
struct PresentManager {
    std::mutex free_mutex, queue_mutex, swapchain_mutex;
    std::condition_variable free_cv, drained_cv;
    std::condition_variable_any frame_cv;
    std::deque<Frame*> free_queue, present_queue;
    std::atomic<std::chrono::steady_clock::rep> blocked_time{};
    bool use_present_thread{};
    Scheduler scheduler;
    std::chrono::steady_clock::time_point next_present{};
    std::function<void(Frame*)> copy = [](Frame*) {};
    void CopyToSwapchain(Frame* f) { copy(f); }
    void StartPresentThread() { assert(false); }
    template<class... T> void LogPacing(T&&...) {}
    Frame* GetRenderFrame();
    void Present(Frame*);
    void ReturnFreeFrame(Frame*);
    void WaitPresent();
    void PresentThread(std::stop_token);
};
#include "present_methods.inc"

template<class T> void ready(std::future<T>& f) { assert(f.wait_for(3s)==std::future_status::ready); }
int main() {
    // A blocked fence cannot prevent other frames being returned or acquired.
    {
        PresentManager p; Frame a,b;
        p.free_queue.push_back(&a);
        auto pending=std::async(std::launch::async,[&]{return p.GetRenderFrame();});
        assert(a.present_done.entered.try_acquire_for(3s));
        auto returned=std::async(std::launch::async,[&]{p.Present(&b);});
        ready(returned); returned.get();
        auto second=std::async(std::launch::async,[&]{return p.GetRenderFrame();});
        assert(b.present_done.entered.try_acquire_for(3s));
        b.present_done.ready.release(); ready(second); assert(second.get()==&b);
        assert(pending.wait_for(0ms)==std::future_status::timeout);
        a.present_done.ready.release(); ready(pending); assert(pending.get()==&a);
        assert(p.free_queue.empty());
    }
    // The synchronous return path notifies a waiter that found an empty queue.
    {
        PresentManager p; Frame a;
        auto pending=std::async(std::launch::async,[&]{return p.GetRenderFrame();});
        p.Present(&a);
        assert(a.present_done.entered.try_acquire_for(3s));
        a.present_done.ready.release(); ready(pending); assert(pending.get()==&a);
    }
    // Async presentation preserves FIFO and every drain waiter observes completion.
    for (int round=0;round<25;++round) {
        PresentManager p; Frame a,b,c;
        p.use_present_thread=true;
        std::binary_semaphore entered{0}, allow_last{0};
        std::atomic<int> copies{0};
        p.copy=[&](Frame* f){
            int i=copies.fetch_add(1);
            assert(f==(i==0?&a:i==1?&b:&c));
            if(i==2){entered.release(); allow_last.acquire();}
        };
        p.Present(&a); p.Present(&b); p.Present(&c);
        auto w1=std::async(std::launch::async,[&]{p.WaitPresent();});
        auto w2=std::async(std::launch::async,[&]{p.WaitPresent();});
        std::jthread worker([&](std::stop_token s){p.PresentThread(s);});
        assert(entered.try_acquire_for(3s));
        assert(w1.wait_for(0ms)==std::future_status::timeout);
        assert(w2.wait_for(0ms)==std::future_status::timeout);
        allow_last.release(); ready(w1); ready(w2); w1.get(); w2.get();
        worker.request_stop(); worker.join();
        assert(copies==3 && p.free_queue.size()==3 && p.present_queue.empty());
        assert(p.free_queue[0]==&a && p.free_queue[1]==&b && p.free_queue[2]==&c);
    }
}
