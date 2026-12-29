// Phase 1587, finding 1587: a frame's callbacks are handed the frame's time
// on the frame grid, not the frame's start. Rounded up to the next grid
// point of the frame interval (16 ms here, the interval the frame timer
// itself uses), as a browser's compositor hands every frame's callbacks a
// vsync-aligned time, which can be later than a performance.now() the page
// read on its way into the frame. The rounding is up, never down: every
// callback of one frame keeps the frame's one stamp (Phase 1476), the stamp
// is no earlier than the frame's own start, and successive frames' stamps
// are strictly increasing.
//
// The read that distinguishes up from down is taken just before the frame:
// each round registers its callback, busy-waits to a fixed point 14 ms into
// the frame's 16 ms wait (the frame cannot fire before its timer's due time,
// so the read is always before the frame's start), and the callback checks
// its stamp against that read. Rounding down puts the stamp at or before the
// frame's start, below such a read unless the registration happens to land
// in a narrow band of the grid; six rounds make that chance negligible, and
// the grid check alone kills the no-rounding behaviour deterministically.
TEST(the_frames_stamp_is_rounded_to_the_frame_grid) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    // Settle by counted frames, as suite 1476 does: repeat until the frames
    // have run, so a slow machine under the sanitizers cannot end the settle
    // before the frames' ticks and read as a behaviour break.
    const auto settle_frames = [](EventLoop& loop, size_t count) {
        const size_t before = loop.animation_frames_run();
        const auto deadline = Clock::now() + std::chrono::seconds(60);
        while (loop.animation_frames_run() - before < count && Clock::now() < deadline)
            loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                std::chrono::seconds(5), size_t{1});
        return loop.animation_frames_run() - before;
    };

    {
        EventLoop& previous = EventLoop::default_loop();
        EventLoop loop;
        EventLoop::set_current(&loop);
        struct Restore {
            EventLoop& previous;
            ~Restore() { EventLoop::set_current(&previous); }
        } restore{previous};

        TestPage page;
        page.load(R"HTML(<!DOCTYPE html><body><script>
            var bad = [], stamps = [], t1s = [], round = 0;
            function chk(name, actual, expected) {
                if (actual !== expected) bad.push(name + ': ' + actual + ' vs ' + expected);
            }
            function run(t) {
                var i = round;
                round++;
                stamps.push(t);
                chk('round ' + i + ' stamp is on the grid', t % 16 === 0, true);
                chk('round ' + i + ' stamp is not before the read on the way in', t >= t1s[i], true);
                chk('round ' + i + ' stamp is not far past the read', t <= t1s[i] + 40, true);
                if (i > 0) chk('round ' + i + ' stamp is after the previous', t > stamps[i - 1], true);
                if (round < 6) {
                    // The next round's callback is asked for during this
                    // running frame, so it belongs to the next one (Phase
                    // 1476's cutoff); its read is taken just before that
                    // frame fires.
                    var R = performance.now();
                    requestAnimationFrame(run);
                    var end = R + 14;
                    while (performance.now() < end) {}
                    t1s.push(performance.now());
                }
            }
            var R0 = performance.now();
            requestAnimationFrame(run);
            var end0 = R0 + 14;
            while (performance.now() < end0) {}
            t1s.push(performance.now());
            window.__check = function () {
                chk('six stamps', stamps.length, 6);
                return bad.join('; ');
            };
        </script></body>)HTML");

        assert(settle_frames(loop, 6) == 6);

        assert(page.js.eval("stamps.length").to_number() == 6);
        assert(page.js.eval("__check()").to_string().empty());
    }
}
