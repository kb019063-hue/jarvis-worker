// Phase 1470, finding 1470: Content-Security-Policy (W3C CSP Level 3)
// headers and <meta http-equiv="Content-Security-Policy"> elements were
// completely ignored. This suite verifies parsing, source matching,
// multi-policy intersection, fallback chains, <meta> directive filtering,
// and enforcement across scripts, stylesheets, @import, images, XHR, and
// fetch().
TEST(csp_enforces_directives) {
    using namespace litebird;

    // 1. Parser, source matching, fallback chains, multi-policy intersection, <meta> filtering.
    {
        ContentSecurityPolicy empty;
        assert(empty.empty());
        assert(empty.allows_url("script-src-elem", "https://evil.example/a.js", "https://app.example/"));
        assert(empty.allows_inline("script-src-elem"));
        assert(empty.allows_inline("style-src-elem"));
        assert(empty.allows_eval());

        // 'none' blocks alone; 'none' alongside another source is ignored (CSP3 §6.7.2.4).
        {
            ContentSecurityPolicy csp;
            csp.add_header("default-src 'none'");
            assert(!csp.allows_url("img-src", "https://app.example/a.png", "https://app.example/"));
            assert(!csp.allows_inline("script-src-elem"));
            assert(!csp.allows_inline("style-src-elem"));
            assert(!csp.allows_eval());

            // base-uri does not fall back to default-src (CSP3 §6.1.1).
            assert(csp.allows_url("base-uri", "https://other.example/", "https://app.example/"));
        }
        {
            ContentSecurityPolicy csp;
            csp.add_header("img-src 'none' https://cdn.example");
            assert(csp.allows_url("img-src", "https://cdn.example/x.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "https://evil.example/x.png", "https://app.example/"));
        }

        // Wildcard '*' matches network schemes only (not data:, blob:, javascript:).
        {
            ContentSecurityPolicy csp;
            csp.add_header("img-src *");
            assert(csp.allows_url("img-src", "http://a.example/x.png", "https://app.example/"));
            assert(csp.allows_url("img-src", "https://a.example/x.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "data:image/png;base64,AAAA", "https://app.example/"));
            assert(!csp.allows_url("img-src", "blob:https://app.example/123", "https://app.example/"));
            assert(!csp.allows_url("img-src", "javascript:alert(1)", "https://app.example/"));
        }

        // 'self', scheme upgrades, and WebSocket upgrade for connect-src.
        {
            ContentSecurityPolicy csp;
            csp.add_header("default-src 'self'");
            assert(csp.allows_url("img-src", "https://app.example/a.png", "https://app.example/page"));
            assert(csp.allows_url("img-src", "https://app.example:443/a.png", "https://app.example/page"));
            assert(!csp.allows_url("img-src", "https://app.example:8443/a.png", "https://app.example/page"));
            assert(!csp.allows_url("img-src", "http://app.example/a.png", "https://app.example/page"));
            assert(csp.allows_url("img-src", "https://app.example/a.png", "http://app.example/page"));
            assert(csp.allows_url("connect-src", "wss://app.example/ws", "https://app.example/page"));
            assert(csp.allows_url("connect-src", "ws://app.example/ws", "http://app.example/page"));
            assert(csp.allows_url("connect-src", "wss://app.example/ws", "http://app.example/page"));
            assert(!csp.allows_url("connect-src", "ws://app.example/ws", "https://app.example/page"));
            assert(!csp.allows_url("img-src", "wss://app.example/ws", "https://app.example/page"));
        }

        // Host wildcards, ports, paths, and percent-decoding.
        {
            ContentSecurityPolicy csp;
            csp.add_header("script-src *.example.com https://cdn.other:8443/js/ https://exact.other/app.js https://anyport.other:*/");
            assert(csp.allows_url("script-src-elem", "https://sub.example.com/a.js", "https://app.example/"));
            assert(csp.allows_url("script-src-elem", "https://a.b.example.com/a.js", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://example.com/a.js", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://evil-example.com/a.js", "https://app.example/"));

            assert(csp.allows_url("script-src-elem", "https://cdn.other:8443/js/lib/a.js?v=1", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://cdn.other:8443/js2/a.js", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://cdn.other:9000/js/a.js", "https://app.example/"));

            assert(csp.allows_url("script-src-elem", "https://exact.other/app.js?v=2#frag", "https://app.example/"));
            assert(csp.allows_url("script-src-elem", "https://exact.other/app%2Ejs", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://exact.other/app.js/extra", "https://app.example/"));

            assert(csp.allows_url("script-src-elem", "https://anyport.other:1234/x.js", "https://app.example/"));
            assert(csp.allows_url("script-src-elem", "https://anyport.other/x.js", "https://app.example/"));
        }

        // Fallback chain: script-src-elem -> script-src -> default-src.
        {
            ContentSecurityPolicy csp;
            csp.add_header("default-src 'none'; script-src https://s.example; script-src-elem https://e.example");
            assert(csp.allows_url("script-src-elem", "https://e.example/a.js", "https://app.example/"));
            assert(!csp.allows_url("script-src-elem", "https://s.example/a.js", "https://app.example/"));
        }

        // First duplicate directive wins (CSP3 §2.2.1).
        {
            ContentSecurityPolicy csp;
            csp.add_header("img-src https://first.example; img-src https://second.example");
            assert(csp.allows_url("img-src", "https://first.example/a.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "https://second.example/a.png", "https://app.example/"));
        }

        // Multiple policies intersect (comma-separated + separate headers).
        {
            ContentSecurityPolicy csp;
            csp.add_header("default-src https://a.example https://b.example, img-src https://b.example https://c.example");
            csp.add_header("default-src 'self' https://b.example");
            assert(csp.size() == 3);
            assert(csp.allows_url("img-src", "https://b.example/x.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "https://a.example/x.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "https://c.example/x.png", "https://app.example/"));
        }

        // 'unsafe-inline' is ignored when a nonce or hash is present (CSP3 §6.7.2.3).
        {
            ContentSecurityPolicy csp;
            csp.add_header("script-src 'unsafe-inline' 'nonce-AbC123'");
            assert(!csp.allows_inline("script-src-elem"));
            assert(!csp.allows_inline("script-src-elem", "abc123"));  // case-sensitive
            assert(csp.allows_inline("script-src-elem", "AbC123"));
        }
        {
            ContentSecurityPolicy csp;
            csp.add_header("style-src 'unsafe-inline' 'sha256-abcdef123456'");
            assert(!csp.allows_inline("style-src-elem"));
        }
        {
            ContentSecurityPolicy csp;
            csp.add_header("script-src 'unsafe-inline' 'unsafe-eval'");
            assert(csp.allows_inline("script-src-elem"));
            assert(csp.allows_eval());
        }

        // <meta> ignores frame-ancestors, report-uri, and sandbox (CSP3 §4.2).
        {
            ContentSecurityPolicy csp;
            csp.add_meta("frame-ancestors 'none'; report-uri /r; sandbox; img-src https://ok.example");
            assert(csp.allows_url("frame-ancestors", "https://other.example/", "https://app.example/"));
            assert(csp.allows_url("img-src", "https://ok.example/a.png", "https://app.example/"));
            assert(!csp.allows_url("img-src", "https://bad.example/a.png", "https://app.example/"));
        }
    }

    // 2. <meta http-equiv="Content-Security-Policy"> enforces inline scripts and styles
    //    in parse order (script before <meta> runs; nonces match case-sensitively).
    {
        const char* html = R"HTML(<!doctype html>
<html><head>
<script>window.log = ['before'];</script>
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'nonce-s1'; style-src 'nonce-c1'">
<script>window.log.push('blocked-inline');</script>
<script nonce="wrong">window.log.push('wrong-nonce');</script>
<script nonce="s1">window.log.push('allowed-nonce');</script>
<style>#blocked { color: rgb(255, 0, 0); }</style>
<style nonce="c1">#allowed { color: rgb(0, 128, 0); }</style>
</head><body>
<div id="blocked">b</div>
<div id="allowed">a</div>
<script nonce="s1">
window.blockedColor = getComputedStyle(document.getElementById('blocked')).color;
window.allowedColor = getComputedStyle(document.getElementById('allowed')).color;
</script>
</body></html>)HTML";

        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/page.html");
        JsInterpreter js(doc);
        js.load_page(html);

        assert(js.eval("window.log.join(',')").to_string() == "before,allowed-nonce");
        assert(js.eval("window.blockedColor").to_string() == "rgb(0, 0, 0)");
        assert(js.eval("window.allowedColor").to_string() == "rgb(0, 128, 0)");
    }

    // 3. Header policy enforces connect-src on XHR/fetch() and img-src on <img>.
    {
        const char* html = R"HTML(<!doctype html>
<html><head></head><body>
<img id="pic" src="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' width='1' height='1'/>">
<script>
window.xhrStatus = -1;
try {
    var x = new XMLHttpRequest();
    x.open('GET', 'data:text/plain,hello', false);
    x.send();
    window.xhrStatus = x.status;
} catch (e) {
    window.xhrStatus = -2;
}
window.fetchRejected = 'pending';
fetch('data:text/plain,hi').then(
    function() { window.fetchRejected = 'resolved'; },
    function(e) { window.fetchRejected = String(e); }
);
</script>
</body></html>)HTML";

        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/index.html");
        doc->add_csp_header("default-src 'none'; script-src 'unsafe-inline'; connect-src 'self'; img-src 'self'");
        JsInterpreter js(doc);
        js.load_page(html);
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

        // Blocked synchronous XHR does not return 200.
        assert(js.eval("window.xhrStatus").to_number() != 200);
        // Blocked img fails to load.
        assert(js.eval("document.getElementById('pic').complete").to_string() == "true");
        assert(js.eval("document.getElementById('pic').naturalWidth").to_number() == 0);
        // Blocked fetch rejects with a CSP TypeError.
        const std::string fetch_msg = js.eval("window.fetchRejected").to_string();
        assert(fetch_msg.find("Content-Security-Policy") != std::string::npos);
    }
}
