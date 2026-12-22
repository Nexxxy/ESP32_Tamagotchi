// Health figures of one minute (namespace health): counting logic of the log line "health: ..." (src/app.cpp), platform neutral, header
// only, the time comes from the caller (microseconds, monotonic, also counting on in the light sleep).
//
// The window is kWindowUs of AWAKE time: pause() at the start of a sleep, resume() at its end. A sleep therefore never produces a line of
// its own and never a row of caught-up lines; the line after it covers the awake time before and after, and its span is longer than its
// awake time by the time slept. frame() counts the frame steps, sample() (once a second) records the free heap and hands out the summary
// when the window is full; the next window starts there.
#pragma once

#include <cstdint>

namespace health {

struct Summary {
    uint32_t spanS = 0;       // time since the window started, sleep included (rounded)
    uint32_t awakeS = 0;      // of that the time awake (rounded)
    uint32_t frames = 0;      // frames sent
    uint32_t maxFrameUs = 0;  // longest frame step
    uint32_t minHeap = 0;     // smallest free heap of the samples
};

class MinuteStats {
public:
    static constexpr uint64_t kWindowUs = 60ULL * 1000 * 1000;
    static constexpr uint64_t kSlackUs = 500ULL * 1000;  // half a sample period: a tick that is a little early still closes the window

    // Starts the first window, awake.
    void start(uint64_t nowUs) {
        reset(nowUs);
        paused_ = false;
    }

    // The device goes to sleep: the awake time stands still. No effect while paused.
    void pause(uint64_t nowUs) {
        if (paused_) return;
        awakeUs_ += nowUs - awakeSinceUs_;
        paused_ = true;
    }

    // The device is awake again. No effect while not paused.
    void resume(uint64_t nowUs) {
        if (!paused_) return;
        awakeSinceUs_ = nowUs;
        paused_ = false;
    }

    // One frame step: sent = a frame went to the display, durationUs = how long the step took.
    void frame(bool sent, uint32_t durationUs) {
        if (sent) ++frames_;
        if (durationUs > maxFrameUs_) maxFrameUs_ = durationUs;
    }

    // Records the free heap. True when the window is full: out holds its figures and the next window has started. While paused nothing
    // is recorded and the result is false (timers that run at a wake by a timer).
    bool sample(uint64_t nowUs, uint32_t freeHeap, Summary& out) {
        if (paused_) return false;
        record(freeHeap);
        if (awake(nowUs) + kSlackUs < kWindowUs) return false;
        close(nowUs, out);
        return true;
    }

    // Closes the running window now, however short it is (command "health"): samples the heap, hands out the figures and starts the next
    // window. False while paused (nothing happens).
    bool flush(uint64_t nowUs, uint32_t freeHeap, Summary& out) {
        if (paused_) return false;
        record(freeHeap);
        close(nowUs, out);
        return true;
    }

private:
    void record(uint32_t freeHeap) {
        if (!sampled_ || freeHeap < minHeap_) minHeap_ = freeHeap;
        sampled_ = true;
    }

    uint64_t awake(uint64_t nowUs) const { return awakeUs_ + (nowUs - awakeSinceUs_); }

    void close(uint64_t nowUs, Summary& out) {
        out.spanS = seconds(nowUs - startUs_);
        out.awakeS = seconds(awake(nowUs));
        out.frames = frames_;
        out.maxFrameUs = maxFrameUs_;
        out.minHeap = minHeap_;
        reset(nowUs);
    }

    static uint32_t seconds(uint64_t us) { return static_cast<uint32_t>((us + 500000) / 1000000); }

    void reset(uint64_t nowUs) {
        startUs_ = nowUs;
        awakeSinceUs_ = nowUs;
        awakeUs_ = 0;
        frames_ = 0;
        maxFrameUs_ = 0;
        minHeap_ = 0;
        sampled_ = false;
    }

    uint64_t startUs_ = 0;
    uint64_t awakeSinceUs_ = 0;
    uint64_t awakeUs_ = 0;  // awake time of the window before the last resume()
    uint32_t frames_ = 0;
    uint32_t maxFrameUs_ = 0;
    uint32_t minHeap_ = 0;
    bool sampled_ = false;
    bool paused_ = false;
};

}  // namespace health
