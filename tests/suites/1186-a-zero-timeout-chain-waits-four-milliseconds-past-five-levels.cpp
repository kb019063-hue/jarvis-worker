// Phase 1186, finding 1186: a timer created more than five timers deep waits
// at least 4 ms (HTML's timer initialisation steps), so a chain of zero
// timeouts costs a browser's turn rather than a few microseconds of it. The
// floor is the cost of a turn and not a wait the page asked for, so the settle
// budget is not charged for it: finding 1049's rule -- a chain of zero
// timeouts finishes inside the settle however many turns it takes -- holds,
// and a page that polls the clock now reaches its deadline in about sixty
// turns instead of a hundred thousand.
TEST(a_zero_timeout_chain_waits_four_milliseconds_past_five_levels) {
    using namespace litebird;
    using Ms = std::chrono::milliseconds;

    // (1) Six turns of a chain are free; the seventh is the 4 ms floor, and
    // the clock a script reads moves with it.
    {
        EventLoop& previous = EventLoop::default_loop();
        EventLoop loop;
        EventLoop::set_current(&loop);
        struct Restore {
            EventLoop& previous;
            ~Restore() { EventLoop::set_current(&previous); }
        } restore{previous};

        int turns = 0;
        std::function<void()> again;
        again = [&] {
            ++turns;
            if (turns < 7) loop.set_timeout(again, 0);
        };
        loop.set_timeout(again, 0);
        const double began = js_current_time_ms();

        // Turns one to five are free: each timer they leave behind is at most
        // five levels deep.
        for (int i = 0; i < 5; ++i) {
            loop.tick();
            assert(turns == i + 1);
            assert(loop.time_until_next()->count() == 0);
        }
        // The sixth turn ran a timer five levels deep, and the timer it left
        // behind is one past that: 4 ms away.
        loop.tick();
        assert(turns == 6);
        assert(loop.time_until_next()->count() == 4);

        // The floor does not spend the settle budget: with none at all the
        // seventh turn still runs, and the clock has moved 4 ms, as it does in
        // a browser (finding 1049's rule kept, finding 1186's added).
        loop.run_until_idle(Ms(0), 10, std::chrono::seconds(5));
        assert(turns == 7);
        assert(!loop.has_pending_tasks());
        assert(js_current_time_ms() - began >= 4.0);
    }

    // (2) A wait the page asked for is still charged to the budget: only the
    // floor is free.
    {
        EventLoop loop;
        bool ran = false;
        loop.set_timeout([&] { ran = true; }, 100);
        loop.run_until_idle(Ms(16), 10, std::chrono::seconds(1));
        assert(!ran);
        assert(loop.has_pending_tasks());
    }

    // (3) An interval's repetition raises its nesting level too. The first
    // five repetitions are the 1 ms the page asked for and spend the budget;
    // the ninety-five after them take the 4 ms floor, which spends none of
    // it -- so a hundred repetitions run against a 5 ms budget, and the clock
    // a script reads has moved about 385 ms, as it would in a browser.
    {
        EventLoop& previous = EventLoop::default_loop();
        EventLoop loop;
        EventLoop::set_current(&loop);
        struct Restore {
            EventLoop& previous;
            ~Restore() { EventLoop::set_current(&previous); }
        } restore{previous};

        int runs = 0;
        loop.set_interval([&] { ++runs; }, 1);
        const double began = js_current_time_ms();
        loop.run_until_idle(Ms(5), 100, std::chrono::seconds(5));
        assert(runs == 100);
        const double moved = js_current_time_ms() - began;
        assert(moved >= 380.0 && moved < 400.0);
    }
}
