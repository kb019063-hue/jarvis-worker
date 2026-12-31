// Phase 1622, finding 1622: the value an `await` or a `return` hands over to a
// coroutine is converted in the coroutine's realm, not in the realm of the
// promise job that resumed it. The coroutine's body runs on a thread of its own
// with its own current realm, so its own steps were always right; what the
// driver does for it (drive_coroutine, run from a job) was not: PromiseResolve's
// `then` lookup on a revoked proxy, and the refusal it throws, were made in the
// page's realm. The answers are Chromium 158's, measured with the coroutine
// written in an iframe and the proxy made there.
//
// Like suite 1530, the suite drives a second realm through an iframe. Each
// check collects its answer into `failures`; the test fails if any is recorded.
TEST(a_coroutines_await_and_return_convert_in_its_own_realm) {
    using namespace litebird;
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

    auto doc = std::make_shared<Document>();
    doc->set_url("https://coroutine-realm-1622.test/");
    JsInterpreter js(doc);
    static const char* page = R"html(<!doctype html><html><body>
      <iframe id="f" src="about:blank"></iframe>
    </body></html>)html";
    js.load_page(page, true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));

    js.eval(R"JS(
        var failures = [];
        var w = document.getElementById('f').contentWindow;
        function ok(what, got, want) {
            if (String(got) !== String(want)) failures.push(what + ': got ' + got + ', wanted ' + want);
        }
        function kind(e) {
            return (e instanceof w.TypeError ? 'frame' : e instanceof TypeError ? 'page' : 'other');
        }

        // 1. An async function of the frame awaits a revoked proxy after a
        //    first await: the await's conversion is made when the body resumes
        //    from a job, and the TypeError is the frame's (Chromium 158).
        var fa = w.eval('(async function () { await null; var r = Proxy.revocable({}, {}); r.revoke();' +
                        ' try { await r.proxy; } catch (e) { return e; } return "none"; })');
        fa().then(function (e) { ok('awaitRevoked', kind(e), 'frame'); },
                  function (e) { failures.push('awaitRevoked rejected: ' + e); });

        // 2. The same, awaiting in a `return` position.
        var fb = w.eval('(async function () { await null; var r = Proxy.revocable({}, {}); r.revoke();' +
                        ' try { return await r.proxy; } catch (e) { return e; } })');
        fb().then(function (e) { ok('returnAwaitRevoked', kind(e), 'frame'); },
                  function (e) { failures.push('returnAwaitRevoked rejected: ' + e); });

        // 3. Returning a revoked proxy from the frame's async function: the
        //    resolution of its promise reads `then`, and the refusal is the
        //    frame's (Chromium 158).
        var fc = w.eval('(async function () { await null; var r = Proxy.revocable({}, {}); r.revoke();' +
                        ' return r.proxy; })');
        fc().then(function () { failures.push('returnRevoked: resolved'); },
                  function (e) { ok('returnRevoked', kind(e), 'frame'); });

        // 4. Control: the body's own revoked-proxy access after a resumption
        //    was already the frame's, and stays so.
        var fd = w.eval('(async function () { await null; var r = Proxy.revocable({}, {}); r.revoke();' +
                        ' try { r.proxy.x; } catch (e) { return e; } return "none"; })');
        fd().then(function (e) { ok('bodyGetRevoked', kind(e), 'frame'); },
                  function (e) { failures.push('bodyGetRevoked rejected: ' + e); });

        // 5. Control: the same shapes in the page's own realm stay the page's.
        async function pa() { await null; var r = Proxy.revocable({}, {}); r.revoke();
                              try { await r.proxy; } catch (e) { return e; } return 'none'; }
        pa().then(function (e) { ok('pageAwaitRevoked', kind(e), 'page'); },
                  function (e) { failures.push('pageAwaitRevoked rejected: ' + e); });
        async function pc() { await null; var r = Proxy.revocable({}, {}); r.revoke(); return r.proxy; }
        pc().then(function () { failures.push('pageReturnRevoked: resolved'); },
                  function (e) { ok('pageReturnRevoked', kind(e), 'page'); });

        // 6. An async generator of the frame: its await of a revoked proxy is
        //    the frame's already, and stays so after the driver change.
        var fg = w.eval('(async function* () { await null; var r = Proxy.revocable({}, {}); r.revoke();' +
                        ' try { await r.proxy; } catch (e) { yield e; } })()');
        fg.next().then(function (res) { ok('asyncGenAwaitRevoked', kind(res.value), 'frame'); },
                       function (e) { failures.push('asyncGenAwaitRevoked rejected: ' + e); });
    )JS");

    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));
    std::string failed = js.eval("failures.length ? failures.join('\\n') : ''").to_string();
    if (!failed.empty()) std::cerr << failed << "\n";
    assert(failed.empty());
}
