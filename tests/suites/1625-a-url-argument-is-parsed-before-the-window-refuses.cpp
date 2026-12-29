// Phase 1625, finding 1625: a window API that is handed a URL string parses it before it
// decides anything, and a URL that does not parse is the caller's mistake.
//
// `window.open()` and `navigator.sendBeacon()` both took a URL argument and looked at none
// of it: the first answered `null` to every call, the second `false`, whatever the string
// was. That conflates two things the standard keeps apart. Refusing to open a window is the
// user agent's decision, and the engine is entitled to make it — it has no chrome to put a
// top-level browsing context in, so `null` is HTML §7.3's own answer for a request it will
// not satisfy. An unparsable URL is not a decision at all: HTML encoding-parses the argument
// against the incumbent settings object's API base URL first, and failure is thrown — a
// `SyntaxError` DOMException for `open()`, a `TypeError` for `sendBeacon()`, which are the
// two shapes the two interfaces report a bad argument in. 392 lines and 450 subtests of
// `url/failure.html` said so, listed as `no-window-open` and `send-beacon-no-url-check`.
//
// The parse had to be *that* parse, too: the file's other helper, the one a navigation uses,
// resolves a relative path where `new URL()` fails, and using it made the two APIs disagree
// with the URL constructor about the same string. So both now parse against the document's
// base URL, the way the constructor does, and the suite holds that agreement in front of the
// refusal — the ordering is the finding.
//
// What sends: HTML builds the body from `data` (a `USVString` becomes a
// `text/plain;charset=UTF-8` blob, and a blob of no bytes is not worth a request — that is
// `false`, not an exception), runs the fetch as POST with `keepalive` under `connect-src`,
// and answers `true` because the request was queued. The result of that fetch belongs to
// nobody: a beacon has no observable response, so its promise is taken here and marked
// handled rather than left to raise an unhandled rejection the page cannot see.

TEST(a_window_api_that_takes_a_url_parses_it_before_it_refuses) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><head><base href="http://example.com/dir/page.html"></head>
        <body><script>
        window.__r = [];
        function record(label, value) { window.__r.push(label + '=' + value); }
        // The inputs `url/failure.html` runs, of which these are the shapes the two APIs
        // used to swallow: a port on a scheme that forbids one, a host that is not a host,
        // a credential with no host, and tabs and newlines inside the authority.
        var bad = ['file://example:1/', 'file://example%/', 'file://[example]/', 'http://user:pass@/',
                   'http://foo:-80/', 'non-special://host\\a', 'http://\t\n x/', 'https://[::1'];
        function shape(fn) {
            try { var v = fn(); return 'returned ' + String(v); }
            catch (e) { return e.name + '/' + (e instanceof DOMException ? 'DOMException' : e.constructor.name); }
        }

        // --- both exist as functions, with the WebIDL lengths -----------------
        record('types', [typeof open, typeof navigator.sendBeacon, open.length, navigator.sendBeacon.length].join('|'));

        // --- the parse comes before the refusal ------------------------------
        var openBad = bad.map(function (u) { return shape(function () { return self.open(u); }); });
        record('openBad', openBad.join(','));
        var beaconBad = bad.map(function (u) { return shape(function () { return navigator.sendBeacon(u); }); });
        record('beaconBad', beaconBad.join(','));

        // --- and the two APIs agree with the URL constructor about them ------
        record('agreeWithUrl', bad.map(function (u) {
            var ctorThrew = false;
            try { new URL(u); } catch (e) { ctorThrew = true; }
            var openThrew = false;
            try { self.open(u); } catch (e) { openThrew = true; }
            var beaconThrew = false;
            try { navigator.sendBeacon(u); } catch (e) { beaconThrew = true; }
            return (ctorThrew === openThrew && ctorThrew === beaconThrew) ? 'y' : 'n:' + u;
        }).join(''));

        // --- a URL that parses is refused, not an error ----------------------
        record('openValid', [String(self.open('https://example.org/other')), String(self.open()),
                             String(self.open(undefined)), String(self.open('relative/x.html'))].join('|'));
        record('beaconValid', String(navigator.sendBeacon('https://example.org/beacon', 'hello')));
        record('beaconRelative', String(navigator.sendBeacon('beacon-here', 'x')));

        // --- the body rules HTML gives ---------------------------------------
        record('emptyString', String(navigator.sendBeacon('https://example.org/b', '')));
        record('emptyBlob', String(navigator.sendBeacon('https://example.org/b', new Blob([]))));
        record('blobWithBytes', String(navigator.sendBeacon('https://example.org/b', new Blob(['x']))));
        record('emptyParams', String(navigator.sendBeacon('https://example.org/b', new URLSearchParams())));
        record('paramsWithBytes', String(navigator.sendBeacon('https://example.org/b', new URLSearchParams('a=1'))));
        record('emptyBuffer', String(navigator.sendBeacon('https://example.org/b', new ArrayBuffer(0))));
        record('bufferWithBytes', String(navigator.sendBeacon('https://example.org/b', new Uint8Array([1, 2]))));
        record('noData', String(navigator.sendBeacon('https://example.org/b')));
        record('formData', String(navigator.sendBeacon('https://example.org/b', new FormData())));

        // --- the errors are the ones each interface reports ------------------
        try { self.open('file://example:1/'); } catch (e) {
            record('openError', [e.name, e.constructor.name, typeof e.message, e instanceof Error].join('|'));
        }
        try { navigator.sendBeacon('file://example:1/'); } catch (e) {
            record('beaconError', [e.name, e instanceof DOMException, /sendBeacon/.test(e.message),
                                   /could not be parsed/.test(e.message)].join('|'));
        }
        </script></body>)html");

    const std::string log = page.js.eval("window.__r.join('\\n')").to_string();
    auto find = [&log](const std::string& label) {
        const std::string head = label + "=";
        size_t at = log.find(head);
        assert(at != std::string::npos);
        size_t end = log.find('\n', at);
        return log.substr(at + head.size(), (end == std::string::npos ? log.size() : end) - at - head.size());
    };

    // Two methods, two WebIDL lengths: `open(url, target, features)` has no required
    // argument, `sendBeacon(url, data)` has one.
    assert(find("types") == "function|function|0|1");

    // Every unparsable URL is an error, and each interface reports it in its own shape:
    // `open()` a `SyntaxError` DOMException, `sendBeacon()` a plain `TypeError`.
    assert(find("openBad") == "SyntaxError/DOMException,SyntaxError/DOMException,SyntaxError/DOMException,"
                              "SyntaxError/DOMException,SyntaxError/DOMException,SyntaxError/DOMException,"
                              "SyntaxError/DOMException,SyntaxError/DOMException");
    assert(find("beaconBad") == "TypeError/TypeError,TypeError/TypeError,TypeError/TypeError,"
                                "TypeError/TypeError,TypeError/TypeError,TypeError/TypeError,"
                                "TypeError/TypeError,TypeError/TypeError");
    // The agreement with `new URL()` is the whole rule: the same string fails for all three.
    assert(find("agreeWithUrl") == "yyyyyyyy");

    // What parses is answered `null` — the engine refuses to open a window — and the
    // argument defaults are the interface's: no argument and `undefined` both mean
    // `about:blank`, and a relative URL resolves against the `<base>`, not the address.
    assert(find("openValid") == "null|null|null|null");
    assert(find("beaconValid") == "true");
    assert(find("beaconRelative") == "true");

    // An empty body is not worth a request: HTML answers false without an exception.
    // Anything with bytes, and no body at all, queues the request.
    assert(find("emptyString") == "false");
    assert(find("emptyBlob") == "false");
    assert(find("blobWithBytes") == "true");
    assert(find("emptyParams") == "false");
    assert(find("paramsWithBytes") == "true");
    assert(find("emptyBuffer") == "false");
    assert(find("bufferWithBytes") == "true");
    assert(find("noData") == "true");
    assert(find("formData") == "true");

    assert(find("openError") == "SyntaxError|DOMException|string|true");
    assert(find("beaconError") == "TypeError|false|true|true");
}
