// Phase 1261, finding 1261: a finite 800,001-turn task chain was still cut
// by the 750,000-callback settlement ceiling. Keep a chain beyond that former
// ceiling completing under the shared page-settlement limit.
TEST(a_finite_800001_callback_chain_passes_the_settlement_limit) {
    using namespace litebird;
    using namespace std::chrono_literals;

    constexpr size_t expected_callbacks = 800001;
    EventLoop loop;
    size_t steps = 0;
    std::function<void()> step;
    step = [&] {
        if (++steps < expected_callbacks) loop.post_task(step);
    };
    loop.post_task(step);

    const size_t callbacks = loop.run_until_idle(0ms, kPageSettleCallbackLimit, 30s);
    assert(steps == expected_callbacks);
    assert(callbacks == expected_callbacks);
    assert(!loop.has_pending_tasks());
}
