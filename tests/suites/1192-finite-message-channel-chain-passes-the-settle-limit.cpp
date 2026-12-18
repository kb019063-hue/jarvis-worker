// Phase 1192, finding 1192: with the old 400,000-callback page-settle cap,
// a finite MessageChannel chain that Chromium completes was cut off. The
// higher shared page limit must let this chain finish, while a small explicit
// run_until_idle cap still leaves work pending for the caller to report.
TEST(a_finite_message_channel_chain_passes_the_settle_limit) {
    using namespace litebird;
    using namespace std::chrono_literals;

    EventLoop& previous = EventLoop::default_loop();
    EventLoop loop;
    EventLoop::set_current(&loop);
    struct RestoreLoop {
        EventLoop& previous;
        ~RestoreLoop() { EventLoop::set_current(&previous); }
    } restore{previous};

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var channelSteps = 0;
        var channel = new MessageChannel();
        channel.port1.onmessage = function () {
            if (++channelSteps < 500001) channel.port2.postMessage(0);
        };
        channel.port2.postMessage(0);
    )JS");

    const size_t callbacks = loop.run_until_idle(0ms, kPageSettleCallbackLimit, 10s);
    assert(js.eval("channelSteps === 500001").is_truthy());
    assert(callbacks > 400000 && callbacks <= kPageSettleCallbackLimit);
    assert(!loop.has_pending_tasks());

    // The count is still a backstop: an always-ready chain remains pending
    // when a caller supplies a deliberately small cap.
    js.eval(R"JS(
        var endlessSteps = 0;
        var endless = new MessageChannel();
        endless.port1.onmessage = function () {
            ++endlessSteps;
            endless.port2.postMessage(0);
        };
        endless.port2.postMessage(0);
    )JS");
    const size_t bounded = loop.run_until_idle(0ms, 100, 5s);
    assert(bounded >= 100);
    assert(js.eval("endlessSteps > 0").is_truthy());
    assert(loop.has_pending_tasks());
    loop.clear();
}
