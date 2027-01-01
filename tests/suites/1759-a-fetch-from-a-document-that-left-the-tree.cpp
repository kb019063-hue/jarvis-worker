// Phase 1759, finding 1759: a `fetch()` made from a document that leaves the
// window's tree is refused the way Chromium 158 refuses it.
//
// The oracle is the reference browser, through one page and one script (the
// table is in docs/findings/1759-*.md):
//
//   fetch started before the frame is removed -> rejected,
//       TypeError: Failed to fetch                      (the same words here)
//   fetch started after the frame is removed  -> rejected,
//       TypeError: Failed to execute 'fetch' on 'Window': The global scope is
//       shutting down.          (the same shape here, this engine's words)
//
// and a fetch made in a frame that stays, and in the page itself, still
// resolves with its body, so what is refused is the document that left the
// tree and not the request.
TEST(a_fetch_from_a_document_that_left_the_tree_is_refused) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;
    page.load("<!DOCTYPE html><body><iframe id=\"gone\"></iframe><iframe id=\"stays\"></iframe></body>");
    js.eval(R"js(
        var report = [];
        function note(kind, value) { try { report.push(kind + ':' + value); } catch (e) { } }
        var frame = document.getElementById('gone');
        var staysFrame = document.getElementById('stays');
        var gone = frame.contentWindow;

        // 1. In flight when the frame goes: the request is made, the frame is
        //    removed before its answer is handed over.
        gone.fetch('data:text/plain,hello').then(
            function (r) { note('gone', 'resolved:' + r.status); },
            function (e) { note('gone', 'rejected:' + e.name + ':' + e.message); });

        // 2. The controls: a frame that stays in the tree, and the page itself.
        staysFrame.contentWindow.fetch('data:text/plain,stay').then(
            function (r) { return r.text().then(function (t) { note('stays', 'resolved:' + r.status + ':' + t); }); },
            function (e) { note('stays', 'rejected:' + e.name + ':' + e.message); });
        fetch('data:text/plain,page').then(
            function (r) { return r.text().then(function (t) { note('page', 'resolved:' + r.status + ':' + t); }); },
            function (e) { note('page', 'rejected:' + e.name + ':' + e.message); });

        frame.remove();

        // 3. Started from the retained realm, after the frame is out of the tree.
        gone.fetch('data:text/plain,again').then(
            function (r) { note('after', 'resolved:' + r.status); },
            function (e) { note('after', 'rejected:' + e.name + ':' + e.message); });

        window.__report = '';
        setTimeout(function () { window.__report = report.slice().sort().join('|'); }, 100);
    )js");
    // One turn at a time, every 10 ms until the report is written: the fetches
    // are posted tasks and their handlers are microtasks, and neither needs the
    // clock moved. Not `run_until_idle`, which charges the loop for the time it
    // skips and breaks `event_loop_and_timers` for the suites after it (Phase
    // 1688's page says why).
    EventLoop& loop = EventLoop::default_loop();
    std::string out;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        loop.tick(loop.now() + std::chrono::milliseconds(10));
        out = js.eval("window.__report").to_string();
        if (!out.empty()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // The frame that left the tree is answered the browser's way -- the request
    // it had in flight is a TypeError "Failed to fetch", and the one it tried to
    // start afterwards is a TypeError that says the document is not fully
    // active. The page's own fetch and the frame that stayed resolve with their
    // bodies.
    assert(out == "after:rejected:TypeError:Failed to execute 'fetch' on 'Window': this document is not fully active"
                  "|gone:rejected:TypeError:Failed to fetch"
                  "|page:resolved:200:page"
                  "|stays:resolved:200:stay");
}
