// Phase 1508, finding 1508: follow-up to Phase 1470 Content-Security-Policy.
// Verifies Content-Security-Policy-Report-Only parsing and non-blocking
// violation reporting, violatedDirective vs effectiveDirective and
// originalPolicy fields, form-action (with no default-src fallback), frame-src
// (with child-src -> default-src fallback), WebSocket connect-src enforcement
// (throwing SecurityError), and securitypolicyviolation DOM event dispatch on
// document.
TEST(csp_report_only_violations_and_navigation) {
    using namespace litebird;

    // 1. Report-Only policies never block, record disposition="report", and
    //    preserve originalPolicy + violatedDirective vs effectiveDirective.
    {
        ContentSecurityPolicy csp;
        csp.add_headers(
            {
                {"Content-Security-Policy-Report-Only", "default-src 'self'"},
                {"Content-Security-Policy", "img-src 'self'"},
            },
            {});
        assert(csp.has_enforced());
        assert(csp.has_report_only());
        assert(csp.size() == 1);
        assert(csp.report_only_size() == 1);

        // Blocked by both enforced img-src and report-only default-src.
        std::vector<CspViolation> v;
        assert(!csp.allows_url("img-src", "https://evil.example/a.png", "https://app.example/", {}, &v));
        assert(v.size() == 2);
        assert(v[0].disposition == "enforce");
        assert(v[0].effective_directive == "img-src");
        assert(v[0].violated_directive == "img-src");
        assert(v[0].original_policy == "img-src 'self'");
        assert(v[0].document_uri == "https://app.example/");
        assert(v[0].blocked_uri == "https://evil.example/a.png");
        assert(v[1].disposition == "report");
        assert(v[1].effective_directive == "img-src");
        assert(v[1].violated_directive == "default-src");
        assert(v[1].original_policy == "default-src 'self'");

        // Allowed by enforced (no script-src/default-src), violated by report-only default-src.
        v.clear();
        assert(csp.allows_url("script-src-elem", "https://cdn.example/a.js", "https://app.example/", {}, &v));
        assert(v.size() == 1);
        assert(v[0].disposition == "report");
        assert(v[0].effective_directive == "script-src-elem");
        assert(v[0].violated_directive == "default-src");

        // Inline and eval violations under report-only never block.
        v.clear();
        assert(csp.allows_inline("script-src-elem", "", &v));
        assert(v.size() == 1);
        assert(v[0].disposition == "report");
        assert(v[0].blocked_uri == "inline");
        assert(v[0].violated_directive == "default-src");

        v.clear();
        assert(csp.allows_eval(&v));
        assert(v.size() == 1);
        assert(v[0].disposition == "report");
        assert(v[0].blocked_uri == "eval");
        assert(v[0].violated_directive == "default-src");
    }

    // 2. form-action does NOT fall back to default-src (CSP3 §6.1.1);
    //    frame-src falls back to child-src -> default-src.
    {
        ContentSecurityPolicy csp;
        csp.add_header("default-src 'none'; child-src https://frames.example");
        assert(csp.allows_url("form-action", "https://other.example/submit", "https://app.example/"));
        assert(csp.allows_url("frame-src", "https://frames.example/embed", "https://app.example/"));
        std::vector<CspViolation> v;
        assert(!csp.allows_url("frame-src", "https://blocked.example/embed", "https://app.example/", {}, &v));
        assert(v.size() == 1);
        assert(v[0].effective_directive == "frame-src");
        assert(v[0].violated_directive == "child-src");
    }
    {
        ContentSecurityPolicy csp;
        csp.add_header("form-action 'self'");
        assert(csp.allows_url("form-action", "https://app.example/save", "https://app.example/"));
        std::vector<CspViolation> v;
        assert(!csp.allows_url("form-action", "https://evil.example/steal", "https://app.example/", {}, &v));
        assert(v.size() == 1);
        assert(v[0].effective_directive == "form-action");
        assert(v[0].violated_directive == "form-action");
    }

    // 3. <meta http-equiv="Content-Security-Policy-Report-Only"> is ignored (CSP3 §4.2).
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/");
        JsInterpreter js(doc);
        js.load_page("<!doctype html><html><head>"
                     "<meta http-equiv=\"Content-Security-Policy-Report-Only\" content=\"default-src 'none'\">"
                     "</head><body></body></html>");
        assert(doc->csp().empty());
    }

    // 4. WebSocket connect-src throws SecurityError and dispatches
    //    securitypolicyviolation on document; report-only dispatches with
    //    disposition="report" without throwing.
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/page.html");
        doc->add_csp_header("default-src 'none'; script-src 'unsafe-inline'; connect-src 'self'");
        JsInterpreter js(doc);
        js.load_page(R"HTML(<!doctype html><html><head><script>
window.events = [];
document.addEventListener('securitypolicyviolation', function(e) {
    window.events.push({
        blocked: e.blockedURI,
        violated: e.violatedDirective,
        effective: e.effectiveDirective,
        disposition: e.disposition,
        policy: e.originalPolicy,
        doc: e.documentURI
    });
});
window.wsErr = '';
try {
    new WebSocket('wss://evil.example/socket');
} catch (err) {
    window.wsErr = err.name;
}
</script></head><body></body></html>)HTML");

        assert(js.eval("window.wsErr").to_string() == "SecurityError");
        assert(js.eval("window.events.length").to_number() == 1);
        assert(js.eval("window.events[0].effective").to_string() == "connect-src");
        assert(js.eval("window.events[0].violated").to_string() == "connect-src");
        assert(js.eval("window.events[0].disposition").to_string() == "enforce");
        assert(js.eval("window.events[0].blocked").to_string() == "wss://evil.example/socket");
        assert(js.eval("window.events[0].doc").to_string() == "https://app.example/page.html");
    }

    // 5. XHR connect-src fires securitypolicyviolation on document, and
    //    report-only allows data: XHR to succeed while firing disposition="report".
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/page.html");
        doc->add_csp_report_only_header("connect-src 'self'");
        JsInterpreter js(doc);
        js.load_page(R"HTML(<!doctype html><html><head><script>
window.xhrDispositions = [];
document.addEventListener('securitypolicyviolation', function(e) {
    window.xhrDispositions.push(e.disposition + ':' + e.effectiveDirective + ':' + e.violatedDirective);
});
var x = new XMLHttpRequest();
x.open('GET', 'data:text/plain,ok', false);
x.send();
window.xhrStatus = x.status;
window.xhrBody = x.responseText;
</script></head><body></body></html>)HTML");

        assert(js.eval("window.xhrStatus").to_number() == 200);
        assert(js.eval("window.xhrBody").to_string() == "ok");
        assert(js.eval("window.xhrDispositions.join(',')").to_string() == "report:connect-src:connect-src");
    }

    // 6. form-action blocks form submission (requestSubmit) and dispatches securitypolicyviolation,
    //    while allowing same-origin form submission.
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/form.html");
        doc->add_csp_header("form-action 'self'");
        JsInterpreter js(doc);
        js.load_page(R"HTML(<!doctype html><html><body>
<form id="bad" action="https://evil.example/steal" method="GET"><input name="a" value="1"></form>
<form id="ok" action="https://app.example/save" method="GET"><input name="a" value="1"></form>
<script>
window.formEvents = [];
document.addEventListener('securitypolicyviolation', function(e) {
    window.formEvents.push(e.disposition + ':' + e.effectiveDirective + ':' + e.blockedURI);
});
document.getElementById('bad').requestSubmit();
window.badSubmitted = Boolean(window.__lastFormSubmission);
document.getElementById('ok').requestSubmit();
window.okSubmitted = Boolean(window.__lastFormSubmission);
</script></body></html>)HTML");

        assert(js.eval("window.badSubmitted").to_string() == "false");
        assert(js.eval("window.okSubmitted").to_string() == "true");
        assert(js.eval("window.formEvents.length").to_number() == 1);
        assert(js.eval("window.formEvents[0]").to_string().find("enforce:form-action:https://evil.example/steal") == 0);
    }

    // 7. frame-src blocks <iframe> navigation and dispatches securitypolicyviolation.
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://app.example/host.html");
        doc->add_csp_header("default-src 'none'; script-src 'unsafe-inline'; frame-src 'self'");
        JsInterpreter js(doc);
        js.load_page(R"HTML(<!doctype html><html><body>
<iframe id="fr" src="https://evil.example/frame.html"></iframe>
<script>
window.frameEvents = [];
document.addEventListener('securitypolicyviolation', function(e) {
    window.frameEvents.push(e.disposition + ':' + e.effectiveDirective + ':' + e.blockedURI);
});
</script></body></html>)HTML");
        EventLoop::default_loop().run_until_idle(std::chrono::seconds(1));

        assert(js.eval("window.frameEvents.length").to_number() == 1);
        assert(js.eval("window.frameEvents[0]").to_string() == "enforce:frame-src:https://evil.example/frame.html");
    }
}
