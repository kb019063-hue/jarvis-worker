// Phase 1813, finding 1813: eight workers started at once, posting one number
// each and closing themselves, must all arrive — and must keep arriving when
// the same interpreter-shaped page does it over and over in one process.
//
// The row this phase was taken from
// (docs/tasks/1638-worker-startup-fails-after-the-full-suite.md) is a failure of
// `worker_concurrent_startup_nested_and_clean_shutdown` at `wait_for(js,
// "done === 8")` in a *whole* `make test` run, which passes alone. Nothing in
// this suite reproduces that: it is the control, not the reproduction. What it
// pins is the part of the row's ground that was measurable here — that worker
// startup and teardown repeated in one process do not lose a message, so a
// later diagnosis may say the cause is not the repetition itself.
//
// Measured on 1 January 2027 in an exclusive 2-core, 3.9 GiB sandbox: the
// suite's own case passes 20 of 20 alone, 15 of 15 under four spinners on the
// two cores, and 40 of 40 rounds of this loop in one process, while the whole
// run could not be taken to the row at all — it stops at suite 1,033 of 1,434
// on the container-rule timing assertion (`taken <= allowed`, 221 ms and 259 ms
// of the 200 a scale of 1 allows) that
// [task 1638](../tasks/1638-container-rule-timing-exceeds-budget-late-in-unit-ci.md)
// records, and a second attempt died of memory at suite 422. See the finding
// for what that does and does not rule out.
TEST(eight_workers_start_and_close_repeatedly) {
    using namespace litebird;

    auto wait_for = [](JsInterpreter& js, const std::string& expr) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expr).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return js.eval(expr).is_truthy();
    };

    // Eight rounds, each a page of its own: every worker posts its number and
    // closes, the page adds the numbers as they arrive. A message lost to a
    // stale owner-loop state, a worker slot left occupied by the round before,
    // or a heap that outlives its interpreter shows as `done` below eight.
    constexpr int kRounds = 8;
    for (int round = 0; round < kRounds; ++round) {
        JsInterpreter js(nullptr);
        js.eval(
            "var sum = 0, done = 0;"
            "for (var i = 1; i <= 8; i++) {"
            "  (function(n) {"
            "    var w = new Worker('data:text/javascript,postMessage(' + n + '); self.close();');"
            "    w.onmessage = function(e) { sum += e.data; done++; };"
            "  })(i);"
            "}");
        const bool arrived = wait_for(js, "done === 8");
        if (!arrived) {
            std::cout << "  round " << round << " reached done="
                      << js.eval("String(done)").to_string() << " sum="
                      << js.eval("String(sum)").to_string() << "\n";
            assert(false && "every worker's message arrives in every round");
        }
        assert(js.eval("sum").to_number() == 36.0);
    }
}
