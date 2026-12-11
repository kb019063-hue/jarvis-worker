// Phase 1049, finding 1049: the settle budget is spent by the callbacks
// themselves, not only by the waits between them. A page whose frame takes
// longer than the interval it re-arms on used to leave every next frame
// already due, so the loop never skipped, never spent its budget, and ran to
// the wall limit (Hextris: 10,303 ms, finding 1030). It is now painted at the
// frame it reached, in the budget's time.
TEST(a_page_that_animates_is_painted_at_its_first_frame) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    // A callback slower than the delay it is scheduled with: every turn finds
    // the next one already due. While only skipping spent the budget, this ran
    // until the callback cap or the wall limit, and a page like it could not be
    // timed at all.
    {
        EventLoop loop;
        loop.set_time_skipping(true);
        int runs = 0;
        std::function<void()> again;
        // Re-armed first, like a frame callback that asks for the next frame
        // before it draws: the next one is due while this one is still running.
        again = [&loop, &runs, &again] {
            ++runs;
            loop.set_timeout(again, 16);
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        };
        loop.set_timeout(again, 16);

        const auto began = Clock::now();
        const size_t executed = loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                                    std::chrono::seconds(5));
        const auto spent = Clock::now() - began;

        // The first frame ran and the loop stopped: not the cap (1 callback of
        // 100,000), and not the wall limit (5 s), which is what it used to take.
        assert(executed >= 1 && executed <= 3);
        assert(runs >= 1 && runs <= 3);
        assert(spent < std::chrono::milliseconds(500));
        // The page was still animating; what ended it was the budget, so its
        // frame is the one to paint.
        assert(loop.has_pending_tasks());
    }

    // The same through the page: a requestAnimationFrame loop whose frame
    // outlives the 16 ms it asks for. Its first frame is the page's first
    // paint, and the loop has to come back with it.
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
            var frames = 0;
            function frame() {
                requestAnimationFrame(frame);
                frames++;
                var until = Date.now() + 25;
                while (Date.now() < until) {}
            }
            requestAnimationFrame(frame);
        </script></body>)HTML");

        const auto began = Clock::now();
        loop.run_until_idle(std::chrono::milliseconds(16));
        const auto spent = Clock::now() - began;
        const double frames = page.js.eval("frames").to_number();

        assert(frames >= 1 && frames <= 3);
        assert(spent < std::chrono::seconds(2));
        assert(loop.has_pending_tasks());
    }
}
