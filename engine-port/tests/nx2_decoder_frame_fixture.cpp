// SPDX-License-Identifier: GPL-3.0-or-later
// Compile the actual patched method using a minimal host-only FFmpeg stand-in.
#include <cassert>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>
#include <set>
#include <iostream>
#include <cerrno>
#include <string>

constexpr int AVERROR_EOF = -1000;
constexpr int AVERROR(int err) { return -err; }
constexpr auto AV_NOPTS_VALUE = std::numeric_limits<int64_t>::min();
constexpr int PreferredGpuFormat = 23;
#define LOG_ERROR(...) do {} while (0)
using u64 = uint64_t;
using s64 = int64_t;
using u32 = uint32_t;
struct AVFrame {
    s64 pts = AV_NOPTS_VALUE;
    s64 best_effort_timestamp = AV_NOPTS_VALUE;
    int format = -1;
    int width = 1920;
    int height = 1080;
};
struct AVCodecContext {
    void* hw_device_ctx{};
    int result{};
    s64 pts{};
    s64 best{};
};
static int allocations{}, live{}, receives{}, transfers{}, transfer_result{}, fail_allocation{};
class Frame {
public:
    Frame() {
        ++allocations;
        if (allocations != fail_allocation) {
            frame = new AVFrame;
            ++live;
        }
    }
    ~Frame() { if (frame) { delete frame; --live; } }
    AVFrame* GetFrame() const { return frame; }
    void SetFormat(int f) { frame->format = f; }
private:
    AVFrame* frame{};
};
int avcodec_receive_frame(AVCodecContext* ctx, AVFrame* frame) {
    assert(frame); ++receives;
    if (ctx->result < 0) return ctx->result;
    frame->pts = ctx->pts;
    frame->best_effort_timestamp = ctx->best;
    return 0;
}
int av_hwframe_transfer_data(AVFrame* out, AVFrame* in, int flags) {
    assert(out && in && flags == 0); ++transfers;
    assert(out->format == PreferredGpuFormat);
    // Model a pixel-only copy: timestamps are not copied by this stub.
    return transfer_result;
}
class DecoderContext {
public:
    explicit DecoderContext(AVCodecContext* c) : m_codec_context(c) {}
    std::shared_ptr<Frame> ReceiveFrame();
private:
    AVCodecContext* m_codec_context;
};
#include "decoder_method.inc"

void reset() {
    assert(live == 0);
    allocations = receives = transfers = transfer_result = fail_allocation = 0;
}
int main() {
    AVCodecContext c{};
    DecoderContext decoder(&c);
    reset();
    for (int i = 0; i < 10000; ++i) {
        c.pts = i; c.best = i + 1;
        auto frame = decoder.ReceiveFrame();
        assert(frame && frame->GetFrame()->pts == i && frame->GetFrame()->best_effort_timestamp == i+1);
        assert(allocations == i + 1 && live == 1 && transfers == 0);
    }
    assert(live == 0 && receives == 10000);
    reset(); c.hw_device_ctx = &c;
    const s64 stamps[] = {30, 10, 20, AV_NOPTS_VALUE, 0, std::numeric_limits<s64>::max()};
    for (s64 pts : stamps) for (s64 best : stamps) {
        c.pts = pts; c.best = best;
        auto frame = decoder.ReceiveFrame();
        assert(frame && frame->GetFrame()->pts == pts && frame->GetFrame()->best_effort_timestamp == best);
        assert(frame->GetFrame()->format == PreferredGpuFormat && live == 1);
    }
    assert(allocations == 72 && transfers == 36 && live == 0);
    for (int err : {AVERROR(EAGAIN), AVERROR_EOF, -123}) {
        reset(); c.result = err;
        assert(!decoder.ReceiveFrame());
        assert(allocations == 1 && receives == 1 && transfers == 0 && live == 0);
    }
    c.result = 0;
    reset(); fail_allocation = 1;
    assert(!decoder.ReceiveFrame() && receives == 0 && live == 0);
    reset(); fail_allocation = 2;
    assert(!decoder.ReceiveFrame() && receives == 1 && transfers == 0 && live == 0);
    reset(); transfer_result = -123;
    assert(!decoder.ReceiveFrame() && transfers == 1 && live == 0);
    reset(); c.hw_device_ctx = nullptr;
    // A later frame must not invalidate a retained frame.
    c.pts = 101; auto a = decoder.ReceiveFrame();
    c.pts = 202; auto b = decoder.ReceiveFrame();
    assert(a && b && a->GetFrame()->pts == 101 && b->GetFrame()->pts == 202 && live == 2);
    a.reset(); b.reset(); assert(live == 0);
    std::cout << "10000 software frames (10000 wrapper allocations), 36 GPU timestamp pairs, 7 error/lifetime scenarios passed\n";
}
