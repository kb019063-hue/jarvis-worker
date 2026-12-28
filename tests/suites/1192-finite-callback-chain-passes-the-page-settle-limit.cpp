// Phase 1192, finding 1192: the old 400,000-callback page-settle cap cut a
// finite chain of ready work that Chromium completed. The page limit is shared
// with the host loop; a caller-supplied smaller cap must still leave work
// pending so the host can report that settlement ended early.
TEST(a_finite_callback_chain_passes_the_page_settle_limit) {
    using namespace litebird;
    using namespace std::chrono_literals;

    EventLoop loop;
    size_t steps = 0;
    std::function<void()> step;
    step = [&] {
        if (++steps < 500001) loop.post_task(step);
    };
    loop.post_task(step);

    const size_t callbacks = loop.run_until_idle(0ms, kPageSettleCallbackLimit, 30s);
    assert(steps == 500001);
    assert(callbacks > 400000 && callbacks <= kPageSettleCallbackLimit);
    assert(!loop.has_pending_tasks());

    // The count remains a safety bound for an always-ready chain.
    size_t endless_steps = 0;
    std::function<void()> endless;
    endless = [&] {
        ++endless_steps;
        loop.post_task(endless);
    };
    loop.post_task(endless);
    const size_t bounded = loop.run_until_idle(0ms, 100, 5s);
    assert(bounded >= 100);
    assert(endless_steps > 0);
    assert(loop.has_pending_tasks());
    loop.clear();
}
