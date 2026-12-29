// Phase 1476, finding 1476: an animation frame is every callback a page
// asked for before the frame, not one callback with a due time of its own.
// Two callbacks asked for milliseconds apart used to come due milliseconds
// apart, so they were two frames -- and a host that gives a page one frame
// dropped the second for good. Now the frame takes every waiting callback
// when it begins, counts once, and hands them all its one time; a callback
// asked for during the frame belongs to the next, and one the budget has no
// frame for keeps waiting instead of being dropped.
TEST(every_waiting_animation_callback_runs_in_one_frame) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    // Settle by counted frames, as suite 1049 does: repeat until the frame
    // has run, so a slow machine under the sanitizers cannot end the settle
    // before the frame's tick and read as a behaviour break.
    const auto settle_one_frame = [](EventLoop& loop) {
        const size_t before = loop.animation_frames_run();
        const auto deadline = Clock::now() + std::chrono::seconds(30);
        while (loop.animation_frames_run() - before < 1 && Clock::now() < deadline)
            loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                std::chrono::seconds(5), size_t{1});
        return loop.animation_frames_run() - before;
    };

    // Two callbacks asked for apart -- a busy few milliseconds between the
    // two requests -- are one frame, as in a browser: both run under a
    // budget of one frame, and both are handed the frame's one time. On the
    // old due times the second came due five milliseconds after the first's
    // frame, was counted as the next frame, and the budget dropped it.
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
            var log = '', ta = -1, tb = -1;
            requestAnimationFrame(function (t) { ta = t; log += 'a '; });
            var end = performance.now() + 4;
            while (performance.now() < end) {}
            requestAnimationFrame(function (t) { tb = t; log += 'b '; });
        </script></body>)HTML");

        const size_t frames = settle_one_frame(loop);
        assert(frames == 1);
        assert(page.js.eval("log").to_string() == "a b ");
        const double ta = page.js.eval("ta").to_number();
        const double tb = page.js.eval("tb").to_number();
        assert(ta >= 0 && ta == tb);
        loop.clear();
    }

    // A callback asked for during its frame belongs to the next frame, and
    // the budget of the first frame does not drop it: it is still waiting
    // when the first frame is spent, and the next frame runs it.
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
            var log = '';
            requestAnimationFrame(function () {
                log += 'a ';
                requestAnimationFrame(function () { log += 'c '; });
            });
        </script></body>)HTML");

        assert(settle_one_frame(loop) == 1);
        assert(page.js.eval("log").to_string() == "a ");
        assert(loop.has_pending_tasks());   // asked for, not dropped
        assert(settle_one_frame(loop) == 1);
        assert(page.js.eval("log").to_string() == "a c ");
        loop.clear();
    }

    // Every callback in a frame is handed the frame's one time, even when
    // an earlier callback in the same frame spends time: the second
    // callback's stamp is the frame's, not the moment it ran at.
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
            var ta = -1, tb = -1;
            requestAnimationFrame(function (t) {
                ta = t;
                var end = performance.now() + 30;
                while (performance.now() < end) {}
            });
            requestAnimationFrame(function (t) { tb = t; });
        </script></body>)HTML");

        assert(settle_one_frame(loop) == 1);
        const double ta = page.js.eval("ta").to_number();
        const double tb = page.js.eval("tb").to_number();
        assert(ta >= 0 && ta == tb);
        loop.clear();
    }
}
