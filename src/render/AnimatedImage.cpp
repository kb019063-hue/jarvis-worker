#include "litebird/render/AnimatedImage.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>

namespace litebird {

namespace {
// A frame's duration of 20 ms or less is unusably fast on the displays this
// engine paints for, and every browser normalizes it the same way: to 100 ms.
// The GIF stream stores hundredths of a second, so "0" (as fast as possible)
// and "1" (10 ms) both land here.
constexpr int kMinimumFrameDelayMs = 100;
constexpr int kNormalizedDelayCeilingMs = 20;
} // namespace

int normalized_frame_delay_ms(int raw_delay_ms) {
    if (raw_delay_ms <= kNormalizedDelayCeilingMs) return kMinimumFrameDelayMs;
    return raw_delay_ms;
}

int64_t AnimatedImage::total_duration_ms() const {
    int64_t total = 0;
    for (const int delay : delays_ms) total += delay;
    return total;
}

size_t AnimatedImage::frame_index_at(int64_t elapsed_ms) const {
    if (frames.empty()) return 0;
    if (frames.size() == 1) return 0;
    const int64_t total = total_duration_ms();
    if (total <= 0) return 0;
    // Negative elapsed (a clock that started before the animation) is the
    // first frame, as a clock that has not reached frame one yet.
    if (elapsed_ms < 0) return 0;

    const bool loops_for_ever = has_loop_extension && loop_count == 0;
    if (loops_for_ever) {
        int64_t within = elapsed_ms % total;
        int64_t walked = 0;
        for (size_t i = 0; i < delays_ms.size(); ++i) {
            walked += delays_ms[i];
            if (within < walked) return i;
        }
        return frames.size() - 1;
    }

    // A finite animation: with the NETSCAPE extension's loop count N the
    // image plays N times after its first showing (N + 1 plays in all), and
    // without one it plays once. The last frame is held afterwards — an
    // image that finished animating does not go blank.
    const int64_t plays = has_loop_extension ? loop_count + 1 : 1;
    const int64_t whole_runs = elapsed_ms / total;
    if (whole_runs >= plays) return frames.size() - 1;
    int64_t within = elapsed_ms % total;
    int64_t walked = 0;
    for (size_t i = 0; i < delays_ms.size(); ++i) {
        walked += delays_ms[i];
        if (within < walked) return i;
    }
    return frames.size() - 1;
}

std::shared_ptr<ImageData> AnimatedImage::current_frame() const {
    if (frames.empty()) return nullptr;
    int64_t elapsed;
    const int64_t frozen = animation_elapsed_override_ms();
    if (frozen >= 0) {
        elapsed = frozen; // the frozen clock IS an elapsed value, for the oracles
    } else {
        elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count() - start_ms;
    }
    return frames[frame_index_at(elapsed)];
}

int64_t animation_elapsed_override_ms() {
    static const int64_t frozen = []() {
        const char* value = std::getenv("LITEBIRD_ANIMATION_CLOCK_MS");
        if (!value || !*value) return int64_t{-1};
        char* end = nullptr;
        const long long parsed = std::strtoll(value, &end, 10);
        if (end == value || parsed < 0) return int64_t{-1};
        return static_cast<int64_t>(parsed);
    }();
    return frozen;
}

} // namespace litebird
