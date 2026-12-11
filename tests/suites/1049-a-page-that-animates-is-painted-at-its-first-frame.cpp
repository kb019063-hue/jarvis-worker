// Phase 1049, finding 1049: a page is painted after a counted number of
// animation frames, and the settle budget is spent only by time the loop
// skipped waiting, never by time a callback took. Nothing a finite page does
// is cut: a chain of fifteen hundred turns finishes, and a page that waits for
// the clock in a loop of zero-delay timeouts finishes too. What stops work
// that would never yield is two limits, and it takes both of them -- many
// turns is a page that waits by polling the clock, real time is a page that
// waits on a slow fetch, and either alone cuts a page that ends.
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
                            std::nullopt, size_t{20000}, std::chrono::milliseconds(250));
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
                            std::nullopt, size_t{20000}, std::chrono::milliseconds(250));
        assert(done);
        assert(!loop.has_pending_tasks());
    }

    // A page that never yields is stopped at the turn it was given, long
    // before the wall limit. The time half of the pair is met at once here (a
    // limit of zero), so what this holds is the count: the same turn every
    // run, whatever the machine's clock does.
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
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(10),
                            std::nullopt, size_t{2000}, std::chrono::milliseconds(0));
        const auto spent = Clock::now() - began;
        assert(spent < std::chrono::seconds(3));            // not the 10 s wall limit
        assert(loop.has_pending_tasks());                   // it was still running
        assert(rounds == 2001);                             // the turn it was given, exactly
    }

    // The budget is main's: a timer beyond it is not run, so a page that waits
    // is painted before its 100 ms callback.
    {
        EventLoop loop;
        int late = 0;
        loop.set_timeout([&late] { ++late; }, 100);
        loop.run_until_idle(std::chrono::milliseconds(16), 100000, std::chrono::seconds(5),
                            size_t{1}, std::nullopt);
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
                            std::nullopt, std::nullopt);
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
                            std::nullopt, std::nullopt);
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
                            std::nullopt, std::nullopt);
        assert(order == "c a b ");
    }
}
