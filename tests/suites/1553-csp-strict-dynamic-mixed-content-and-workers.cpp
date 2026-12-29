// Phase 1553, finding 1553: follow-up to Phases 1470, 1508, and 1527 (CSP Level 3).
// Verifies 'strict-dynamic' (ignoring host/scheme/'self'/* and 'unsafe-inline'
// on script directives), upgrade-insecure-requests (http->https and ws->wss,
// including port 80 normalization and report-only non-upgrade),
// block-all-mixed-content (enforced blocking + report-only violation emission,
// ordered after upgrade-insecure-requests), worker-src fallback chain
// (worker-src -> child-src -> script-src -> default-src), navigate-to
// no-fallback, WebSocket upgrade/mixed-content enforcement, and end-to-end
// HTML <script src> / inline <script> enforcement under 'strict-dynamic'.
TEST(csp_strict_dynamic_mixed_content_and_workers) {
    using namespace litebird;

    // 1. 'strict-dynamic' ignores host, scheme, 'self', '*', and 'unsafe-inline'
    //    on script directives, allowing only matching nonces or hashes.
    {
        ContentSecurityPolicy csp;
        csp.add_header("script-src 'strict-dynamic' 'unsafe-inline' 'self' https: * https://cdn.example 'nonce-n1'");

        assert(!csp.allows_url("script-src-elem", "https://app.example/a.js", "https://app.example/"));
        assert(!csp.allows_url("script-src-elem", "https://cdn.example/b.js", "https://app.example/"));
        assert(!csp.allows_url("script-src-elem", "https://cdn.example/c.js", "https://app.example/", "wrong"));
        assert(csp.allows_url("script-src-elem", "https://cdn.example/d.js", "https://app.example/", "n1"));
        // Non-parser-inserted (dynamically created) script requests are allowed
        // under 'strict-dynamic' without a nonce (CSP3 §6.7.2.3).
        assert(csp.allows_url("script-src-elem", "https://cdn.example/dyn.js", "https://app.example/", "", nullptr,
                              /*parser_inserted=*/false));
        // 'strict-dynamic' does not apply to worker-src (even when falling back
        // to script-src), so 'self' continues to allow same-origin workers and
        // still blocks cross-origin workers.
        ContentSecurityPolicy worker_sd;
        worker_sd.add_header("script-src 'self' 'nonce-abc' 'strict-dynamic'");
        assert(worker_sd.allows_url("worker-src", "https://app.example/worker_ok.js", "https://app.example/"));
        assert(!worker_sd.allows_url("worker-src", "https://evil.example/worker_bad.js", "https://app.example/"));

        assert(!csp.allows_inline("script-src-elem"));
        assert(!csp.allows_inline("script-src-elem", "wrong"));
        assert(csp.allows_inline("script-src-elem", "n1"));

        // 'strict-dynamic' does not apply to style directives.
        ContentSecurityPolicy style_csp;
        style_csp.add_header("style-src 'strict-dynamic' 'self' 'unsafe-inline'");
        assert(style_csp.allows_url("style-src-elem", "https://app.example/a.css", "https://app.example/"));
        assert(style_csp.allows_inline("style-src-elem"));
    }

    // 2. 'strict-dynamic' with hash allows matching inline script while still
    //    blocking non-matching inline and host-allowlisted external scripts.
    {
        constexpr const char* kOk = "window.sdOk = true;";
        constexpr const char* kHash = "'sha256-xYztp3ergrsP+c5ctagtPcThdDTv5+MTraujfxPtFj8='";
        ContentSecurityPolicy csp;
        csp.add_header(std::string("script-src 'strict-dynamic' 'unsafe-inline' https://cdn.example ") + kHash);
        assert(csp.allows_inline_content("script-src-elem", kOk));
        assert(!csp.allows_inline_content("script-src-elem", "window.bad = true;"));
        assert(!csp.allows_url("script-src-elem", "https://cdn.example/a.js", "https://app.example/"));
    }

    // 3. upgrade-insecure-requests upgrades http:// -> https:// and ws:// -> wss://
    //    (with default port 80 normalization) only for enforced policies.
    {
        ContentSecurityPolicy ro;
        ro.add_report_only_header("upgrade-insecure-requests");
        assert(!ro.upgrades_insecure_requests());
        assert(ro.upgrade_insecure_url("http://example.com/a.js") == "http://example.com/a.js");

        ContentSecurityPolicy csp;
        csp.add_header("upgrade-insecure-requests; img-src https://example.com; connect-src wss://ws.example");
        assert(csp.upgrades_insecure_requests());
        assert(csp.upgrade_insecure_url("http://example.com/a.png") == "https://example.com/a.png");
        assert(csp.upgrade_insecure_url("http://example.com:80/a.png") == "https://example.com/a.png");
        assert(csp.upgrade_insecure_url("http://example.com:8080/a.png") == "https://example.com:8080/a.png");
        assert(csp.upgrade_insecure_url("ws://ws.example/sock") == "wss://ws.example/sock");
        assert(csp.upgrade_insecure_url("ws://ws.example:80/sock") == "wss://ws.example/sock");
        assert(csp.upgrade_insecure_url("data:text/plain,hi") == "data:text/plain,hi");

        // Evaluation uses the upgraded URL, so https:-only img-src/connect-src allow it.
        assert(csp.allows_url("img-src", "http://example.com/a.png", "https://example.com/"));
        assert(csp.allows_url("connect-src", "ws://ws.example/sock", "https://example.com/"));
    }

    // 4. block-all-mixed-content blocks http/ws/ftp on https pages, emits
    //    violatedDirective="block-all-mixed-content", never blocks in report-only,
    //    and runs AFTER upgrade-insecure-requests.
    {
        ContentSecurityPolicy csp;
        csp.add_header("block-all-mixed-content; default-src *");
        assert(csp.blocks_all_mixed_content());

        std::vector<CspViolation> v;
        assert(!csp.allows_url("img-src", "http://cdn.example/a.png", "https://app.example/", {}, &v));
        assert(v.size() == 1);
        assert(v[0].disposition == "enforce");
        assert(v[0].violated_directive == "block-all-mixed-content");
        assert(v[0].effective_directive == "img-src");

        v.clear();
        assert(!csp.allows_url("connect-src", "ws://api.example/ws", "https://app.example/", {}, &v));
        assert(v.size() == 1 && v[0].violated_directive == "block-all-mixed-content");

        // HTTPS subresources and HTTP top-level pages are allowed.
        assert(csp.allows_url("img-src", "https://cdn.example/a.png", "https://app.example/"));
        assert(csp.allows_url("img-src", "http://cdn.example/a.png", "http://app.example/"));

        // Report-only emits disposition="report" without blocking.
        ContentSecurityPolicy ro;
        ro.add_report_only_header("block-all-mixed-content");
        v.clear();
        assert(ro.allows_url("img-src", "http://cdn.example/a.png", "https://app.example/", {}, &v));
        assert(v.size() == 1 && v[0].disposition == "report" &&
               v[0].violated_directive == "block-all-mixed-content");

        // upgrade-insecure-requests + block-all-mixed-content: upgrade happens first.
        ContentSecurityPolicy both;
        both.add_header("upgrade-insecure-requests; block-all-mixed-content; default-src https:");
        v.clear();
        assert(both.allows_url("img-src", "http://cdn.example/a.png", "https://app.example/", {}, &v));
        assert(v.empty());
    }

    // 5. worker-src fallback chain (worker-src -> child-src -> script-src -> default-src)
    //    and navigate-to no-fallback.
    {
        ContentSecurityPolicy w_own;
        w_own.add_header("worker-src https://w.example; child-src 'none'; script-src 'none'; default-src 'none'");
        assert(w_own.allows_url("worker-src", "https://w.example/sw.js", "https://app.example/"));
        assert(!w_own.allows_url("worker-src", "https://c.example/sw.js", "https://app.example/"));

        ContentSecurityPolicy w_child;
        w_child.add_header("child-src https://c.example; script-src 'none'; default-src 'none'");
        std::vector<CspViolation> v;
        assert(w_child.allows_url("worker-src", "https://c.example/sw.js", "https://app.example/"));
        assert(!w_child.allows_url("worker-src", "https://s.example/sw.js", "https://app.example/", {}, &v));
        assert(v.size() == 1 && v[0].violated_directive == "child-src" && v[0].effective_directive == "worker-src");

        ContentSecurityPolicy w_script;
        w_script.add_header("script-src https://s.example; default-src 'none'");
        v.clear();
        assert(w_script.allows_url("worker-src", "https://s.example/sw.js", "https://app.example/"));
        assert(!w_script.allows_url("worker-src", "https://d.example/sw.js", "https://app.example/", {}, &v));
        assert(v.size() == 1 && v[0].violated_directive == "script-src" && v[0].effective_directive == "worker-src");

        ContentSecurityPolicy w_default;
        w_default.add_header("default-src https://d.example");
        v.clear();
        assert(w_default.allows_url("worker-src", "https://d.example/sw.js", "https://app.example/"));
        assert(!w_default.allows_url("worker-src", "https://bad.example/sw.js", "https://app.example/", {}, &v));
        assert(v.size() == 1 && v[0].violated_directive == "default-src" && v[0].effective_directive == "worker-src");

        // navigate-to never falls back to default-src.
        ContentSecurityPolicy nav;
        nav.add_header("default-src 'none'");
        assert(nav.allows_url("navigate-to", "https://other.example/", "https://app.example/"));
        nav.add_header("navigate-to 'self'");
        assert(!nav.allows_url("navigate-to", "https://other.example/", "https://app.example/"));
    }

    // 6. End-to-end HTML page: 'strict-dynamic' blocks inline & data: scripts
    //    without matching nonce, allows nonce-bearing script; WebSocket on an
    //    https: page with block-all-mixed-content throws SecurityError and
    //    fires securitypolicyviolation with violatedDirective="block-all-mixed-content".
    {
        const char* html = R"HTML(<!doctype html>
<html><head>
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'strict-dynamic' 'unsafe-inline' https: 'nonce-ok1'; block-all-mixed-content; connect-src *">
<script>window.blockedInline = true;</script>
<script src="data:text/javascript,window.blockedSrc=true;"></script>
<script nonce="ok1">
window.ranNonce = true;
window.violations = [];
document.addEventListener('securitypolicyviolation', function(e) {
    window.violations.push(e.violatedDirective + ':' + e.effectiveDirective + ':' + e.disposition);
});
window.wsErr = 'none';
try {
    new WebSocket('ws://insecure.example/socket');
} catch (err) {
    window.wsErr = err.name;
}
var ds = document.createElement('script');
ds.src = 'data:text/javascript,window.dynRan=true;';
document.head.appendChild(ds);
</script>
</head><body></body></html>)HTML";

        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/page.html");
        JsInterpreter js(doc);
        js.load_page(html);
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

        assert(js.eval("window.blockedInline === undefined").to_string() == "true");
        assert(js.eval("window.blockedSrc === undefined").to_string() == "true");
        assert(js.eval("window.ranNonce === true").to_string() == "true");
        assert(js.eval("window.dynRan === true").to_string() == "true");
        assert(js.eval("window.wsErr").to_string() == "SecurityError");
        assert(js.eval("window.violations[0]").to_string() == "block-all-mixed-content:connect-src:enforce");
    }
}
