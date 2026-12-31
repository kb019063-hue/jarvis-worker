// Phase 1711, finding 1711: a frame runs across the documents of a page.
// A frame's callbacks -- the ones a parent document asked for and the ones
// its iframes asked for -- interleave by document, in document tree order:
// the parent's callbacks run before its iframes', and the iframes' in the
// order their frame elements stand in the tree, the same order a browser's
// rendering steps take. They used to run in the order they were asked for,
// on the loop's one list: a parent's callback asked for after an iframe's
// ran behind it, and a callback of a nested iframe ran between the two of
// its ancestors. Now each frame callback carries its document, and the
// frame orders its callbacks by the place of each document in the document
// tree, keeping the asking order within one document.
//
// The reading that distinguishes the two orders is a registration order
// chosen to differ from the document order: the page's scripts ask for
// their frames so that the asking order is not the tree's order (the root
// asks last, from a zero timeout, after its frames' scripts have asked
// for theirs), so a registration-order loop produces a different sequence
// from the document tree's, and the tree's order is the one a browser
// produces.
TEST(a_frame_runs_across_documents) {
    using namespace litebird;
    using Clock = std::chrono::steady_clock;

    // Settle by counted frames, as suites 1476 and 1587 do: repeat until the
    // frame has run, so a slow machine under the sanitizers cannot end the
    // settle before the frame's tick and read as a behaviour break.
    const auto settle_one_frame = [](EventLoop& loop) {
        const size_t before = loop.animation_frames_run();
        const auto deadline = Clock::now() + std::chrono::seconds(30);
        while (loop.animation_frames_run() - before < 1 && Clock::now() < deadline)
            loop.run_until_idle(std::chrono::milliseconds(16), 100000,
                                std::chrono::seconds(5), size_t{1});
        return loop.animation_frames_run() - before;
    };

    // A parent and two of its frames, a nested one inside the other, ask
    // for frames so the asking order is not the document tree's: the outer
    // frame's script asks for its frame first (its document loads before
    // the inner one's), the root asks for its next, from a zero timeout
    // that runs before the inner frame's document loads, and the inner
    // frame's script asks for its last. The one frame takes all three --
    // they were all asked for before it began -- and runs them in document
    // tree order: the root, then its frame, then the frame within that
    // frame. Every callback of the frame is handed the frame's one time,
    // whichever document it belongs to.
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
            var log = [], stamps = [];
            window.__log = log;
            window.__stamps = stamps;
            // The frame elements: a frame inside a frame, so the document
            // tree is root -> outer -> inner. The inner frame is part of
            // the outer frame's markup, so its document is built when the
            // outer's loads. The inner frame's srcdoc attribute is single
            // quoted, so it does not close the outer frame's srcdoc.
            var outer = document.createElement('iframe');
            outer.setAttribute('srcdoc', '<!DOCTYPE html><body><script>' +
                'requestAnimationFrame(function (t) { parent.__log.push("outer"); parent.__stamps.push(t); });' +
                '<\/script><iframe srcdoc=\'<!DOCTYPE html><body><script>' +
                'requestAnimationFrame(function (t) { parent.parent.__log.push("inner"); parent.parent.__stamps.push(t); });' +
                '<\/script></body>\'><\/iframe></body>');
            document.body.appendChild(outer);
            // The root asks for its frame last: the frames' scripts run as
            // their documents load (loop tasks), the root's ask is a zero
            // timeout behind them, so the asking order is outer, inner,
            // root -- not the document tree's root, outer, inner.
            setTimeout(function () {
                requestAnimationFrame(function (t) { log.push("root"); stamps.push(t); });
            }, 0);
        </script></body>)HTML");

        // The iframe scripts run as their documents load; give them their
        // turn before the frame, so all three callbacks are waiting when it
        // begins. No frame is spent on this settle (a zero frame budget), so
        // the callbacks keep waiting for the frame the test settles below.
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50), 100000,
                                                std::chrono::seconds(5), size_t{0});

        assert(settle_one_frame(loop) == 1);
        assert(page.js.eval("__log.join(' ')").to_string() == "root outer inner");
        // Each callback of the one frame is handed the frame's time, on the
        // frame grid of its own document: each document has its own time
        // origin, so the stamps are not equal across documents, but every
        // one is a non-negative multiple of the frame interval (the frame's
        // one time, as Phase 1476's rule gives it within a document).
        for (int i = 0; i < 3; ++i) {
            const double t = page.js.eval("__stamps[" + std::to_string(i) + "]").to_number();
            assert(t >= 0 && std::fmod(t, 16.0) == 0.0);
        }
        loop.clear();
    }

    // The same frame across two sibling frames: the frame elements stand in
    // the order they were appended, and the frame's callbacks run in that
    // order even when the root asked for its frame after both of them.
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
            var log = [], stamps = [];
            window.__log = log;
            window.__stamps = stamps;
            var first = document.createElement('iframe');
            first.setAttribute('srcdoc', '<!DOCTYPE html><body><script>' +
                'requestAnimationFrame(function (t) { parent.__log.push("first"); parent.__stamps.push(t); });' +
            '<\/script></body>');
            document.body.appendChild(first);
            var second = document.createElement('iframe');
            second.setAttribute('srcdoc', '<!DOCTYPE html><body><script>' +
                'requestAnimationFrame(function (t) { parent.__log.push("second"); parent.__stamps.push(t); });' +
            '<\/script></body>');
            document.body.appendChild(second);
            // The root asks for its frame last, as above: the asking order
            // is first, second, root, and the frame's order is the tree's.
            setTimeout(function () {
                requestAnimationFrame(function (t) { log.push("root"); stamps.push(t); });
            }, 0);
        </script></body>)HTML");

        // As above: the iframe scripts run as their documents load, and no
        // frame is spent on this settle, so the callbacks keep waiting.
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50), 100000,
                                                std::chrono::seconds(5), size_t{0});

        assert(settle_one_frame(loop) == 1);
        assert(page.js.eval("__log.join(' ')").to_string() == "root first second");
        // As above: every callback of the one frame is handed the frame's
        // time on its own document's grid.
        for (int i = 0; i < 3; ++i) {
            const double t = page.js.eval("__stamps[" + std::to_string(i) + "]").to_number();
            assert(t >= 0 && std::fmod(t, 16.0) == 0.0);
        }
        loop.clear();
    }
}
