// Phase 1797, finding 1797: URL.createObjectURL / URL.revokeObjectURL and the
// blob: the page loader resolves, so `new Worker(URL.createObjectURL(new
// Blob([script])))` starts a worker as Chromium 158 does.
//
// Every answer here was measured in Chromium 158 (docs/phases/1797-*.md): an
// object URL is `blob:` + the realm's serialised origin + `/` + a lower-case
// hyphenated version-4 UUID; a typed Blob answers its type as the response's
// content-type and an untyped one answers the empty string, which is a header
// that is there and empty rather than absent; a revoked URL and one nobody
// made are both a failed fetch, a TypeError in the promise; revoke of a string
// that names nothing does not throw; a classic worker starts from either a
// blob: URL whose response is text/javascript (with a type, any content type —
// a blob: script is exempt from the MIME check, as HTML's "fetch a classic
// worker script" says, while a module worker still refuses a non-JavaScript
// one); and URL.createObjectURL itself exists in a worker's realm.
TEST(object_urls_resolve_and_a_blob_worker_starts) {
    using namespace litebird;

    auto wait_for = [](JsInterpreter& js, const std::string& expr) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(4)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expr).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return js.eval(expr).is_truthy();
    };

    // 1. The two methods exist with the Web IDL shape, and the argument
    //    errors are Chromium's sentences.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var shape = typeof URL.createObjectURL === 'function' &&
                        typeof URL.revokeObjectURL === 'function' &&
                        URL.createObjectURL.length === 1 &&
                        URL.revokeObjectURL.length === 1 &&
                        URL.createObjectURL.name === 'createObjectURL' &&
                        URL.revokeObjectURL.name === 'revokeObjectURL';
            var badArg = '', noArg = '', revokeNoArg = '';
            try { URL.createObjectURL('x'); } catch (e) { badArg = e.name + ': ' + e.message; }
            try { URL.createObjectURL(); } catch (e) { noArg = e.name + ': ' + e.message; }
            try { URL.revokeObjectURL(); } catch (e) { revokeNoArg = e.name + ': ' + e.message; }
        )JS");
        assert(js.eval("shape").is_truthy());
        assert(js.eval("badArg").to_string() ==
               "TypeError: Failed to execute 'createObjectURL' on 'URL': Overload resolution failed.");
        assert(js.eval("noArg").to_string() ==
               "TypeError: Failed to execute 'createObjectURL' on 'URL': 1 argument required, but only 0 present.");
        assert(js.eval("revokeNoArg").to_string() ==
               "TypeError: Failed to execute 'revokeObjectURL' on 'URL': 1 argument required, but only 0 present.");
    }

    // 2. The URL's shape for a document realm: `blob:` + the page's origin +
    //    `/` + a version-4 UUID. Two calls on one Blob make two URLs. An
    //    opaque origin (a data: page) writes `null`.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var b = new Blob(['hello'], { type: 'text/plain' });
            var u1 = URL.createObjectURL(b);
            var u2 = URL.createObjectURL(b);
            var re = /^blob:https:\/\/example\.test\/[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/;
            var shapeOk = re.test(u1) && re.test(u2) && u1 !== u2;
        )JS");
        assert(js.eval("shapeOk").is_truthy());

        // An opaque origin is `null`, as Chromium 158 answers from a data: page.
        auto opaque = std::make_shared<Document>();
        opaque->set_url("data:text/html,<body></body>");
        opaque->set_opaque_origin(true);
        JsInterpreter data_js(opaque);
        data_js.load_page("<!DOCTYPE html><body></body>");
        data_js.eval("var ou = URL.createObjectURL(new Blob(['x']));");
        const std::string ou = data_js.eval("ou").to_string();
        assert(ou.rfind("blob:null/", 0) == 0);
        assert(ou.size() == std::string("blob:null/").size() + 36);

        // A worker realm answers its script's origin: a blob: worker (whose
        // own location is the page's origin) names `https://example.test`.
        JsInterpreter& wjs = page.js;
        wjs.eval(R"JS(
            var workerLine = '';
            var bw = new Worker(URL.createObjectURL(new Blob([
                "postMessage(URL.createObjectURL(new Blob(['x'])))"
            ])));
            bw.onmessage = function (e) { workerLine = String(e.data); };
            bw.onerror = function (e) { workerLine = 'err:' + e.message; };
        )JS");
        assert(wait_for(js, "workerLine !== ''"));
        const std::string line = js.eval("workerLine").to_string();
        assert(line.rfind("blob:https://example.test/", 0) == 0);
        js.eval("bw.terminate();");
    }

    // 3. What a blob: URL answers to fetch: 200, the blob's type as the
    //    content-type (the empty string for an untyped blob), the blob's
    //    bytes; one revoked or never made is a rejected fetch.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var log = {};
            var typed = URL.createObjectURL(new Blob(['hello'], { type: 'text/plain' }));
            var untyped = URL.createObjectURL(new Blob(['abc']));
            var revoked = URL.createObjectURL(new Blob(['gone']));
            URL.revokeObjectURL(revoked);
            var never = 'blob:https://example.test/00000000-0000-4000-8000-000000000000';
            fetch(typed).then(function (r) {
                log.typedStatus = r.status;
                log.typedType = r.headers.get('content-type');
                log.typedHas = r.headers.has('content-type');
                return r.text();
            }).then(function (t) {
                log.typedBody = t;
                return fetch(untyped);
            }).then(function (r) {
                log.untypedType = r.headers.get('content-type');
                log.untypedHas = r.headers.has('content-type');
                return r.text();
            }).then(function (t) {
                log.untypedBody = t;
                return fetch(revoked).then(function (r) { log.revoked = 'status:' + r.status; },
                                           function (e) { log.revoked = 'threw:' + e.name; });
            }).then(function () {
                return fetch(never).then(function (r) { log.never = 'status:' + r.status; },
                                         function (e) { log.never = 'threw:' + e.name; });
            }).then(function () {
                // Revoking a string that names no entry does not throw, and
                // revoking twice is not an error either.
                var threw = false;
                try { URL.revokeObjectURL('not-a-blob-url'); URL.revokeObjectURL(typed); URL.revokeObjectURL(typed); }
                catch (e) { threw = true; }
                log.revokeThrew = threw;
                // Fetching after revoke is a failure too.
                return fetch(typed).then(function (r) { log.afterRevoke = 'status:' + r.status; },
                                         function (e) { log.afterRevoke = 'threw:' + e.name; });
            }).then(function () { log.done = true; },
                    function (e) { log.done = true; log.crash = String(e); });
        )JS");
        assert(wait_for(js, "!!log.done"));
        assert(js.eval("log.crash === undefined").is_truthy());
        assert(js.eval("log.typedStatus").to_number() == 200.0);
        assert(js.eval("log.typedType").to_string() == "text/plain");
        assert(js.eval("log.typedHas").is_truthy());
        assert(js.eval("log.typedBody").to_string() == "hello");
        assert(js.eval("log.untypedType").to_string().empty());
        assert(js.eval("log.untypedHas").is_truthy());
        assert(js.eval("log.untypedBody").to_string() == "abc");
        assert(js.eval("log.revoked").to_string() == "threw:TypeError");
        assert(js.eval("log.never").to_string() == "threw:TypeError");
        assert(!js.eval("log.revokeThrew").is_truthy());
        assert(js.eval("log.afterRevoke").to_string() == "threw:TypeError");
    }

    // 4. A classic worker starts from a blob: URL whose blob is untyped — the
    //    hr-time shape, `new Worker(URL.createObjectURL(new Blob([script])))` —
    //    and a blob: classic script is exempt from the JavaScript MIME check
    //    (HTML "fetch a classic worker script": the check is for HTTP(S)
    //    responses). A *module* worker is not exempt: an untyped blob is
    //    refused, a text/javascript blob runs.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var classicMsg = '', classicErr = '';
            var cw = new Worker(URL.createObjectURL(new Blob(['postMessage("classic-ran")'])));
            cw.onmessage = function (e) { classicMsg = String(e.data); };
            cw.onerror = function (e) { classicErr = String(e.message); };

            var typedMsg = '';
            var tw = new Worker(URL.createObjectURL(new Blob(['postMessage("typed-ran")'], { type: 'text/javascript' })));
            tw.onmessage = function (e) { typedMsg = String(e.data); };

            var htmlMsg = '', htmlErr = '';
            var hw = new Worker(URL.createObjectURL(new Blob(['postMessage("html-ran")'], { type: 'text/html' })));
            hw.onmessage = function (e) { htmlMsg = String(e.data); };
            hw.onerror = function (e) { htmlErr = String(e.message); };

            var modUntypedMsg = '', modUntypedErr = '';
            var mu = new Worker(URL.createObjectURL(new Blob(['postMessage("must-not-run")'])), { type: 'module' });
            mu.onmessage = function (e) { modUntypedMsg = String(e.data); };
            mu.onerror = function (e) { modUntypedErr = String(e.message); };

            var modTypedMsg = '';
            var mt = new Worker(URL.createObjectURL(new Blob(['postMessage("module-ran")'], { type: 'text/javascript' })), { type: 'module' });
            mt.onmessage = function (e) { modTypedMsg = String(e.data); };
        )JS");
        assert(wait_for(js, "classicMsg !== '' && typedMsg !== '' && htmlMsg !== '' && "
                            "modTypedMsg !== '' && modUntypedErr !== ''"));
        assert(js.eval("classicErr").to_string().empty());
        assert(js.eval("classicMsg").to_string() == "classic-ran");
        assert(js.eval("typedMsg").to_string() == "typed-ran");
        assert(js.eval("htmlErr").to_string().empty());
        assert(js.eval("htmlMsg").to_string() == "html-ran");
        assert(js.eval("modUntypedMsg").to_string().empty());
        assert(!js.eval("modUntypedErr").to_string().empty()); // refused as a module
        assert(js.eval("modTypedMsg").to_string() == "module-ran");
        js.eval("cw.terminate(); tw.terminate(); hw.terminate(); mu.terminate(); mt.terminate();");
    }

    // 5. The data: and file: refusals Phase 45 pinned stay: a data:text/plain
    //    classic worker and a local .txt classic worker are still refused, as
    //    they were (the standard's exemption for them is a row of its own).
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var dpMsg = '', dpErr = '';
            var dw = new Worker('data:text/plain,postMessage("data-ran")');
            dw.onmessage = function (e) { dpMsg = String(e.data); };
            dw.onerror = function (e) { dpErr = String(e.message); };
        )JS");
        assert(wait_for(js, "dpErr !== ''"));
        assert(js.eval("dpMsg").to_string().empty());
        assert(js.eval("dpErr").to_string().find("text/plain") != std::string::npos);
        js.eval("dw.terminate();");
    }
}
