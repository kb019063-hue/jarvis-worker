#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace litebird {

struct ImageData;

/// A decoded animation: the composited canvas of every frame, each frame's
/// duration, and the loop convention the file asks for. The frames are the
/// same full-canvas images `GifDecoder::decode_frames` composites (all four
/// disposal methods applied), so the painter only ever answers "which canvas
/// is showing".
///
/// The clock is a pure function: `current_frame()` derives the frame from the
/// elapsed time, and `LITEBIRD_ANIMATION_CLOCK_MS` — read once, when first
/// asked — freezes that elapsed value for a render, so a painted page is a
/// function of the clock alone and an oracle can compare frame N against a
/// reference without racing anything.
struct AnimatedImage {
    std::vector<std::shared_ptr<ImageData>> frames;
    std::vector<int> delays_ms;        // per-frame duration, normalized (<= 20 ms -> 100 ms)
    int loop_count{0};                 // NETSCAPE2.0's value; 0 with the extension = loop for ever
    bool has_loop_extension{false};    // no extension: play once and hold
    int64_t start_ms{0};               // when this animation began (steady clock)

    bool is_animated() const { return frames.size() > 1; }
    int64_t total_duration_ms() const;
    /// The frame that is showing `elapsed_ms` after the animation began.
    /// Past the last play of a finite loop the last frame is held.
    size_t frame_index_at(int64_t elapsed_ms) const;
    std::shared_ptr<ImageData> current_frame() const;
};

/// The elapsed animation time the next `current_frame()` answers against: the
/// `LITEBIRD_ANIMATION_CLOCK_MS` value when that variable is set (a frozen
/// instant, for the oracles), the steady clock otherwise.
///
/// The display delay for a frame whose stream-stored delay is `raw_delay_ms`.
/// A stored delay of 20 ms or less is normalized up to 100 ms — the stream
/// cannot express "faster than a hundredth of a second" usefully, and every
/// browser paints such frames at 100 ms rather than strobing.
int normalized_frame_delay_ms(int raw_delay_ms);

int64_t animation_elapsed_override_ms();

} // namespace litebird
