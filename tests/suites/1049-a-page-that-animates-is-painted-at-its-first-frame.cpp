// Phase 1049, finding 1049: a page is painted after a counted number of
// animation frames and counted turns of work that is due at once, never after
// an amount of real time. An animation that never ends is painted where it
// got to; work that is due at once -- a chain of zero-delay timeouts, a
// MessageChannel slice -- still runs, as it does in a browser; and the place a
// page stops is the same on a slow machine and a fast one.
TEST(a_page_that_animates_is_painted_at_its_first_frame) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    // A frame that takes longer than the 16 ms it re-arms for. The loop used
    // to leave through the wall limit here, because the next frame was always
    // already due; now one frame is the frame the page was given, and the loop
    // comes back with it.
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
            var drawn = 0;
            function frame() {
                var until = performance.now() + 25;
                while (performance.now() < until) {}
                drawn++;
                requestAnimationFrame(frame);
            }
            requestAnimationFrame(frame);
        </script></body>)HTML");

        std::vector<double> seen;
        for (int run = 0; run < 3; ++run) {
            const auto began = Clock::now();
            loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                                size_t{1}, std::nullopt);
            const auto spent = Clock::now() - began;
            seen.push_back(page.js.eval("drawn").to_number());
            assert(spent < std::chrono::milliseconds(500));   // not the 5 s wall limit
            // The page has had its frame; what it re-armed is not run, by the
            // rule this test is about. Clear it so the next run starts clean.
            loop.clear();
        }
        // One frame, and the same answer every run: a count, not a clock.
        assert(seen.size() == 3 && seen[0] == 1.0 && seen[1] == 1.0 && seen[2] == 1.0);
    }

    // Work that is due at once is not cut by the frame limit: a zero-delay
    // timeout set inside the page's only frame runs before the page is
    // painted, which is what a browser does with it.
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
                log += 'frame ';
                setTimeout(function () { log += 'done'; }, 0);
            });
        </script></body>)HTML");

        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            size_t{1}, std::nullopt);
        assert(page.js.eval("log").to_string() == "frame done");
    }

    // A finite chain of zero-delay timeouts finishes, however many turns it
    // takes: the round limit is a limit on a page that never yields, not on a
    // page whose scheduler yields 40 times.
    {
        EventLoop loop;
        int rounds = 0;
        int seen = 0;
        std::function<void()> again;
        again = [&loop, &rounds, &seen, &again] {
            ++rounds;
            ++seen;
            if (rounds < 40) loop.set_timeout(again, 0);
        };
        loop.set_timeout(again, 0);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt, size_t{1024});
        assert(seen == 40);
        assert(!loop.has_pending_tasks());
    }

    // A page that never yields stops at the same turn every run, and says so
    // rather than running to the wall limit.
    {
        std::vector<size_t> stopped_at;
        for (int run = 0; run < 2; ++run) {
            EventLoop loop;
            int rounds = 0;
            std::function<void()> again;
            again = [&loop, &rounds, &again] {
                ++rounds;
                loop.set_timeout(again, 0);
            };
            loop.set_timeout(again, 0);
            const auto began = Clock::now();
            loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(10),
                                std::nullopt, size_t{1024});
            assert(Clock::now() - began < std::chrono::seconds(5));    // not the wall limit
            assert(loop.has_pending_tasks());                          // it was still running
            stopped_at.push_back(static_cast<size_t>(rounds));
        }
        assert(stopped_at[0] == stopped_at[1]);
        assert(stopped_at[0] > 1024 && stopped_at[0] < 1024 + 8);      // the limit, not the clock
    }

    // The budget is main's: a timer beyond it is not run, so a page that waits
    // is painted before its 100 ms callback.
    {
        EventLoop loop;
        int late = 0;
        loop.set_timeout([&late] { ++late; }, 100);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            size_t{1}, size_t{1024});
        assert(late == 0);
        assert(loop.has_pending_tasks());
    }
}
