// Phase 1049, finding 1049: a page is painted after a counted number of
// animation frames, and the settle budget is spent only by time the loop
// skipped waiting, never by time a callback took. Nothing a page that ends is
// cut: a chain of fifteen hundred turns finishes, a poll of the clock in
// zero-delay timeouts finishes, a queue of twenty-five thousand small pieces
// of work finishes -- all of them below main's own 100,000 callbacks, which is
// the only count that stops work that never yields. An animation frame is every
// callback a page asked for before it, not one callback: ten of them in one
// turn are one frame and all ten run.
TEST(a_page_that_animates_is_painted_at_its_first_frame) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    const auto spin_for = [](int ms) {
        const auto until = Clock::now() + std::chrono::milliseconds(ms);
        while (Clock::now() < until) {}
    };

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
                                size_t{1});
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

    // A frame is every callback the page asked for before it, not one
    // callback: `requestAnimationFrame` twice is one frame and both run, as in
    // a browser and on `main` (Lander's settle4, `two-frame-callbacks-asked-in-
    // one-turn` and the ten in a loop).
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
            for (var i = 0; i < 10; i++) (function (i) {
                requestAnimationFrame(function () { log += 'f' + i + ' '; });
            })(i);
        </script></body>)HTML");

        const size_t before = loop.animation_frames_run();
        // Settle by frames, not by one wall window: beside three other
        // sanitizer processes the 5 s wall can end before the frame's tick
        // runs its callbacks, and the log then reads as a behaviour break
        // (eleven stopped lots, 19-27 December 2026; Lanner's census on
        // #1378). The frame is counted when its tick runs, so asking again
        // cannot count it twice, and the asserts below still decide.
        const auto settle_deadline = Clock::now() + std::chrono::seconds(30);
        while (loop.animation_frames_run() - before < 1 && Clock::now() < settle_deadline)
            loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                std::chrono::seconds(5), size_t{1});
        assert(page.js.eval("log").to_string() == "f0 f1 f2 f3 f4 f5 f6 f7 f8 f9 ");
        assert(loop.animation_frames_run() - before == 1);      // ten callbacks, one frame
        loop.clear();
    }

    // ...and what a callback asks for during its frame is the next frame, which
    // the budget of one leaves out — `main` and the browser differ here
    // (`f1` on `main`, `f1 f2a f2b` in Chromium), and this follows `main`.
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
                log += 'f1 ';
                requestAnimationFrame(function () { log += 'f2a '; });
                requestAnimationFrame(function () { log += 'f2b '; });
            });
        </script></body>)HTML");

        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            size_t{1});
        assert(page.js.eval("log").to_string() == "f1 ");
        loop.clear();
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
                            size_t{1});
        assert(page.js.eval("log").to_string() == "frame done");
    }

    // A finite chain of fifteen hundred turns finishes. It used to be cut at
    // 1024, and the page painted with nothing of it -- the browser ends it in
    // a few milliseconds, so a count alone cannot be the limit.
    {
        EventLoop loop;
        int seen = 0;
        std::function<void()> again;
        again = [&loop, &seen, &again] {
            if (++seen < 1500) loop.set_timeout(again, 0);
        };
        loop.set_timeout(again, 0);
        const auto began = Clock::now();
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt);
        assert(seen == 1500);
        assert(!loop.has_pending_tasks());
        assert(Clock::now() - began < std::chrono::seconds(2));
    }

    // A page that waits for the clock in a loop of zero-delay timeouts is
    // finite too, and however many turns the machine takes to wait 20 ms, none
    // of them is skipped time, so the budget does not stop it.
    {
        EventLoop loop;
        const auto began = Clock::now();
        bool done = false;
        std::function<void()> poll;
        poll = [&loop, &poll, &done, began] {
            if (Clock::now() - began < std::chrono::milliseconds(20)) {
                loop.set_timeout(poll, 0);
            } else {
                done = true;
            }
        };
        loop.set_timeout(poll, 0);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt);
        assert(done);
        assert(!loop.has_pending_tasks());
    }

    // The same page as the landing session's "setImmediate": a queue of
    // twenty-five thousand small pieces of work, one a turn. It ends, and the
    // 100,000 callbacks main gives it are not reached.
    {
        EventLoop loop;
        int seen = 0;
        long total = 0;
        std::function<void()> again;
        again = [&loop, &seen, &total, &again] {
            for (int i = 0; i < 30; ++i) total += i % 7;
            if (++seen < 25000) loop.set_timeout(again, 0);
        };
        loop.set_timeout(again, 0);
        const size_t ran = loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                               std::chrono::seconds(10), std::nullopt);
        assert(seen == 25000);
        assert(ran < 100000);                     // not main's count, so nothing was cut
        assert(!loop.has_pending_tasks());
    }

    // A page that never yields is stopped by main's own 100,000 callbacks, and
    // the count the loop returns says so. Two thousand here, so the test is
    // quick; the number is the one the host passed.
    {
        EventLoop loop;
        int rounds = 0;
        std::function<void()> again;
        again = [&loop, &rounds, &again] {
            ++rounds;
            loop.set_timeout(again, 0);
        };
        loop.set_timeout(again, 0);
        const auto began = Clock::now();
        const size_t ran = loop.run_until_idle(std::chrono::milliseconds(16), 2000,
                                               std::chrono::seconds(10), std::nullopt);
        const auto spent = Clock::now() - began;
        assert(ran >= 2000);                                // the callbacks it was given
        assert(spent < std::chrono::seconds(3));            // not the 10 s wall limit
        assert(loop.has_pending_tasks());                   // it was still running
        assert(rounds >= 2000);
    }

    // The budget is main's: a timer beyond it is not run, so a page that waits
    // is painted before its 100 ms callback.
    {
        EventLoop loop;
        int late = 0;
        loop.set_timeout([&late] { ++late; }, 100);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            size_t{1});
        assert(late == 0);
        assert(loop.has_pending_tasks());
    }

    // A timer set before slow work runs before a later timer whose due time is
    // after it: setTimeout(a5, 5); burn(30); setTimeout(b1, 1) is `a5 b1`, as
    // in a browser. The timers' clock moves with the script's real time, which
    // is what keeps a5 ahead of b1.
    {
        EventLoop loop;
        std::string order;
        loop.set_timeout([&order] { order += "a5 "; }, 5);
        spin_for(30);
        loop.set_timeout([&order] { order += "b1 "; }, 1);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt);
        assert(order == "a5 b1 ");
    }

    // ...and a zero-delay timeout that is already queued is still ahead of a
    // delayed one that has come due, which is the order the browser gives:
    // setTimeout(a10, 10); burn(30); setTimeout(b0, 0) is `b0 a10`.
    {
        EventLoop loop;
        std::string order;
        loop.set_timeout([&order] { order += "a10 "; }, 10);
        spin_for(30);
        loop.set_timeout([&order] { order += "b0 "; }, 0);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt);
        assert(order == "b0 a10 ");
    }

    // Equal delays across a slow script: the zero timer goes first, and the two
    // 4 ms timers keep the order they were set in: `c a b`.
    {
        EventLoop loop;
        std::string order;
        loop.set_timeout([&order] { order += "a "; }, 4);
        spin_for(20);
        loop.set_timeout([&order] { order += "b "; }, 4);
        loop.set_timeout([&order] { order += "c "; }, 0);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            std::nullopt);
        assert(order == "c a b ");
    }
}
