// Phase 1781, finding 1781: an `XMLHttpRequest` whose document has left the
// window's tree neither sends nor delivers, and Chromium 158 says so in words
// this engine now uses.
//
// The oracle is the reference browser through one page and one script (the
// table is in docs/findings/1781-*.md), and every line of it matches:
//
//   send() from a document that has left the tree -> NetworkError,
//       "Failed to execute 'send' on 'XMLHttpRequest': Failed to load '<url>':
//        Document is already detached.", and the object is DONE afterwards;
//   a request in flight when the frame went    -> no load, no error, no
//       readystatechange, and readyState stays OPENED (1) with status 0.
//
// Two controls hold that it is the document and not the request: an XHR in the
// page and an XHR in a frame that stays both load 200 with their bodies.
TEST(an_xmlhttprequest_of_a_document_that_left_the_tree_sends_nothing) {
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

        // 1. In flight when the frame goes.
        var inFlight = null;
        try {
            inFlight = new gone.XMLHttpRequest();
            inFlight.open('GET', 'data:text/plain,a');
            inFlight.onload = function () { note('a', 'load:' + inFlight.status); };
            inFlight.onerror = function () { note('a', 'error'); };
            inFlight.send();
        } catch (e) { note('a', 'threw:' + e.name + ':' + e.message); }

        // 2. Opened before the frame goes, sent after it.
        var opened = null;
        try {
            opened = new gone.XMLHttpRequest();
            opened.open('GET', 'data:text/plain,b');
            opened.onload = function () { note('b', 'load:' + opened.status); };
            opened.onerror = function () { note('b', 'error'); };
        } catch (e) { note('b', 'open-threw:' + e.name + ':' + e.message); }

        // 3. The controls: the page's own XHR, and one in the frame that stays.
        try {
            var pageXhr = new XMLHttpRequest();
            pageXhr.open('GET', 'data:text/plain,page');
            pageXhr.onload = function () { note('page', 'load:' + pageXhr.status + ':' + pageXhr.responseText); };
            pageXhr.onerror = function () { note('page', 'error'); };
            pageXhr.send();
        } catch (e) { note('page', 'threw:' + e.name); }
        try {
            var staysXhr = new staysFrame.contentWindow.XMLHttpRequest();
            staysXhr.open('GET', 'data:text/plain,stay');
            staysXhr.onload = function () { note('stays', 'load:' + staysXhr.status + ':' + staysXhr.responseText); };
            staysXhr.onerror = function () { note('stays', 'error'); };
            staysXhr.send();
        } catch (e) { note('stays', 'threw:' + e.name); }

        frame.remove();

        if (opened) {
            try { opened.send(); note('b', 'send:ok'); }
            catch (e) { note('b', 'send-threw:' + e.name + ':' + e.message); }
        }

        // 4. Constructed, opened and sent from the retained realm afterwards.
        var after = null;
        try { after = new gone.XMLHttpRequest(); note('c', 'ctor:ok'); }
        catch (e) { note('c', 'ctor-threw:' + e.name + ':' + e.message); }
        if (after) {
            try { after.open('GET', 'data:text/plain,c'); note('c', 'open:ok'); }
            catch (e) { note('c', 'open-threw:' + e.name + ':' + e.message); }
            try {
                after.onload = function () { note('c', 'load:' + after.status); };
                after.onerror = function () { note('c', 'error'); };
                after.send();
                note('c', 'send:ok');
            } catch (e) { note('c', 'send-threw:' + e.name + ':' + e.message); }
        }

        window.__report = '';
        setTimeout(function () {
            if (inFlight) note('a', 'readyState:' + inFlight.readyState + ':' + inFlight.status);
            if (after) note('c', 'readyState:' + after.readyState);
            window.__report = report.slice().sort().join('|');
        }, 100);
    )js");
    // One turn at a time, every 10 ms, until the report is written: the loads
    // are posted tasks and the handlers are microtasks, and nothing needs the
    // clock moved. Not `run_until_idle`, which charges the loop for the time it
    // skips (Phase 1688's page says what that costs the suites after it).
    EventLoop& loop = EventLoop::default_loop();
    std::string out;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        loop.tick(loop.now() + std::chrono::milliseconds(10));
        out = js.eval("window.__report").to_string();
        if (!out.empty()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // The frame's request in flight answers nothing and stays OPENED; the two
    // sends after the removal are NetworkError with the browser's words and
    // leave the object DONE; the page's request and the staying frame's load
    // their bodies.
    assert(out == "a:readyState:1:0"
                  "|b:send-threw:NetworkError:Failed to execute 'send' on 'XMLHttpRequest': Failed to load 'data:text/plain,b': Document is already detached."
                  "|c:ctor:ok"
                  "|c:open:ok"
                  "|c:readyState:4"
                  "|c:send-threw:NetworkError:Failed to execute 'send' on 'XMLHttpRequest': Failed to load 'data:text/plain,c': Document is already detached."
                  "|page:load:200:page"
                  "|stays:load:200:stay");
}
