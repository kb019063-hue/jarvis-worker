// Phase 896, finding 896: the page's own referrer policy is read. Since
// Phase 878 a fetch() and an XMLHttpRequest send a Referer worked out by the
// Referrer Policy, but always under the default policy, because nothing read
// the page's own: a page that sends `Referrer-Policy: no-referrer` had its
// URL sent on its requests anyway. Now the response's `Referrer-Policy`
// header is read onto the document at navigation, `<meta name="\"referrer\"">`
// is read as the parse inserts it, the header wins where both are present,
// and a fetch or an XHR with no `referrerPolicy` of its own works it out
// from the document's policy. A request's own `referrerPolicy` still wins,
// and a page with neither header nor meta keeps Phase 878's default answers.
//
// The oracle is the Referrer Policy specification's own parse and table, not
// Node: Node's fetch() ignores `referrerPolicy` on the wire (recorded in
// finding 878), so it cannot grade this.
TEST(the_page_s_referrer_policy_is_read) {
    using namespace litebird;

    // ----------------------------------------------------------------
    // 1. The policy-list parse, which the Referrer Policy gives a
    //    `Referrer-Policy` header and HTML §6.5 gives the meta's
    //    content: split on commas, trim the ASCII whitespace, keep
    //    the last piece that names one of the seven policies — an
    //    unknown name is ignored, not kept, and a list with no known
    //    name answers "" so the default policy stands.
    // ----------------------------------------------------------------
    assert(Document::parse_referrer_policy("") == "");
    assert(Document::parse_referrer_policy("no-referrer") == "no-referrer");
    assert(Document::parse_referrer_policy("origin") == "origin");
    assert(Document::parse_referrer_policy("origin-when-cross-origin") == "origin-when-cross-origin");
    assert(Document::parse_referrer_policy("same-origin") == "same-origin");
    assert(Document::parse_referrer_policy("strict-origin") == "strict-origin");
    assert(Document::parse_referrer_policy("no-referrer-when-downgrade") == "no-referrer-when-downgrade");
    assert(Document::parse_referrer_policy("unsafe-url") == "unsafe-url");
    // Case-insensitive, and the ASCII whitespace around a piece goes.
    assert(Document::parse_referrer_policy("  UNSAFE-URL  ") == "unsafe-url");
    assert(Document::parse_referrer_policy("\tNo-Referrer\r\n") == "no-referrer");
    // The last valid directive wins; an unknown one is ignored.
    assert(Document::parse_referrer_policy("origin, no-referrer") == "no-referrer");
    assert(Document::parse_referrer_policy("no-referrer, origin") == "origin");
    assert(Document::parse_referrer_policy("bogus, origin") == "origin");
    assert(Document::parse_referrer_policy("origin, bogus, no-referrer") == "no-referrer");
    assert(Document::parse_referrer_policy("no-referrer,") == "no-referrer");
    assert(Document::parse_referrer_policy("bogus") == "");
    assert(Document::parse_referrer_policy("bogus, junk") == "");

    // ----------------------------------------------------------------
    // 2. `<meta name="\"referrer\"">` is read as the parse inserts it, and
    //    a later meta replaces an earlier one's answer. A meta whose
    //    content names no policy leaves the document without one.
    // ----------------------------------------------------------------
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=\"referrer\" content=\"no-referrer\">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "no-referrer");
        assert(doc->effective_referrer_policy() == "no-referrer");
    }
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=\"referrer\" content=\"origin\">"
                     "<meta name=\"referrer\" content=\"no-referrer\">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "no-referrer");
    }
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=REFERRER content=\" unsafe-url , junk \">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "unsafe-url");
    }
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=\"referrer\" content=\"bogus\">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "");
        assert(doc->effective_referrer_policy() == "");
    }
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head></head><body></body></html>");
        assert(doc->meta_referrer_policy() == "");
        assert(doc->effective_referrer_policy() == "");
    }

    // ----------------------------------------------------------------
    // 3. The meta outranks the header where both are present, in
    //    whatever order the page wrote them: the policy container is
    //    the response header's first and the meta updates it as the
    //    parse goes, which is what Chromium 158 answers (the landing
    //    watch measured both orders on 7 December 2026 — the row's
    //    "the header takes precedence" was wrong there). With no meta
    //    the header stands; with neither, the default.
    // ----------------------------------------------------------------
    {
        auto doc = std::make_shared<Document>();
        doc->set_meta_referrer_policy("no-referrer");
        assert(doc->effective_referrer_policy() == "no-referrer");
        doc->set_header_referrer_policy(Document::parse_referrer_policy("origin, bogus"));
        assert(doc->effective_referrer_policy() == "no-referrer");
        doc->set_meta_referrer_policy("origin");
        assert(doc->effective_referrer_policy() == "origin");
        doc->set_meta_referrer_policy("");
        assert(doc->effective_referrer_policy() == "origin");
        doc->set_header_referrer_policy("");
        assert(doc->effective_referrer_policy() == "");
    }

    // ----------------------------------------------------------------
    // 3b. HTML §4.2.5's legacy meta keywords, which Chromium maps:
    //     `never` is `no-referrer`, `default` is
    //     `no-referrer-when-downgrade`, `always` is `unsafe-url`. The
    //     header parse does not take them. And a meta whose list
    //     names no policy leaves the policy an earlier meta set — an
    //     invalid meta is not an update of the policy container.
    // ----------------------------------------------------------------
    assert(Document::parse_referrer_policy("never") == "");
    assert(Document::parse_referrer_policy("never", true) == "no-referrer");
    assert(Document::parse_referrer_policy("default", true) == "no-referrer-when-downgrade");
    assert(Document::parse_referrer_policy("always", true) == "unsafe-url");
    assert(Document::parse_referrer_policy("ALWAYS", true) == "unsafe-url");
    assert(Document::parse_referrer_policy("never, origin", true) == "origin");
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=\"referrer\" content=\"never\">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "no-referrer");
    }
    {
        auto doc = std::make_shared<Document>();
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<meta name=\"referrer\" content=\"origin\">"
                     "<meta name=\"referrer\" content=\"bogus\">"
                     "</head><body></body></html>");
        assert(doc->meta_referrer_policy() == "origin");
    }

    CookieJar::default_jar().clear();
    ResourceLoader::clear_http_cache();

    // Records each request's Referer ("-" when there was none).
    auto recorded = std::make_shared<std::vector<std::string>>();
    auto guard = std::make_shared<std::mutex>();

    // ---- on the wire ------------------------------------------------------
    // A page whose navigation carried `Referrer-Policy`, modelled the way
    // `BrowserShell` stores it, with fetch() from that document.
    auto fetch_referer = [&](const std::string& document_url,
                             const std::string& header_policy,
                             const char* page_html,
                             const char* init) {
        LoopbackHttpTestServer server([recorded, guard](const HttpServerRequest& req,
                                                        HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/plain";
            resp.body = "ok";
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(server.port);
        auto doc = std::make_shared<Document>();
        doc->set_url(base + "/index.html");
        if (!header_policy.empty()) {
            doc->set_header_referrer_policy(Document::parse_referrer_policy(header_policy));
        }
        JsInterpreter js(doc);
        js.load_page(page_html ? page_html : "<!DOCTYPE html><body></body>");
        js.notify_document_loaded();
        recorded->clear();
        js.eval(std::string("var done = false; fetch('") + "/api/f', " +
                (init ? init : "undefined") +
                ").then(function(r) { return r.text(); })"
                ".then(function(t) { done = true; });");
        for (int i = 0; i < 250; ++i) {
            EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(20));
            if (js.eval("done").is_truthy()) break;
        }
        assert(js.eval("done").is_truthy());
        std::lock_guard<std::mutex> keep(*guard);
        assert(recorded->size() == 1);
        return recorded->at(0);
    };

    // 4. A document whose navigation said `Referrer-Policy: no-referrer`:
    //    its fetch sends no Referer, where on main the page's URL went.
    {
        const std::string got = fetch_referer("", "no-referrer", nullptr, nullptr);
        if (got != "-") std::cerr << "no-referrer document: " << got << "\n";
        assert(got == "-");
    }

    // 5. `Referrer-Policy: origin`: the origin alone, where the default
    //    policy sends the same-origin request the full stripped URL —
    //    Phase 878's answer, still true of a page with no policy.
    {
        const std::string got = fetch_referer("", "origin", nullptr, nullptr);
        if (got.empty() || got.back() != '/' || got.find("index") != std::string::npos) {
            std::cerr << "origin document: " << got << "\n";
        }
        assert(!got.empty() && got.back() == '/');
        assert(got.find("index") == std::string::npos);
    }

    // 6. The request's own referrerPolicy still wins over the document's:
    //    a fetch asked for `unsafe-url` from a no-referrer document sends
    //    the full URL, and one asked for `no-referrer` from an origin
    //    document sends nothing.
    {
        const std::string got =
            fetch_referer("", "no-referrer", nullptr, "{ referrerPolicy: 'unsafe-url' }");
        if (got.find("index.html") == std::string::npos) std::cerr << "override unsafe-url: " << got << "\n";
        assert(got.find("index.html") != std::string::npos);
        const std::string gone =
            fetch_referer("", "origin", nullptr, "{ referrerPolicy: 'no-referrer' }");
        if (gone != "-") std::cerr << "override no-referrer: " << gone << "\n";
        assert(gone == "-");
    }

    // 7. The meta alone (no header): the parse's policy is what the
    //    request uses.
    {
        const char* page = "<!DOCTYPE html><html><head>"
                           "<meta name=\"referrer\" content=\"origin\">"
                           "</head><body></body></html>";
        const std::string got = fetch_referer("", "", page, nullptr);
        if (got.empty() || got.back() != '/') std::cerr << "meta origin: " << got << "\n";
        assert(!got.empty() && got.back() == '/');
    }

    // 8. A page with neither a header nor a meta keeps Phase 878's default:
    //    the same-origin request carries the full stripped URL.
    {
        const std::string got = fetch_referer("", "", nullptr, nullptr);
        if (got.find("index.html") == std::string::npos) std::cerr << "default: " << got << "\n";
        assert(got.find("index.html") != std::string::npos);
    }

    // 9. XMLHttpRequest under the document's policy: an XHR has no
    //    referrerPolicy of its own, so its request's policy is the policy
    //    container's.
    {
        LoopbackHttpTestServer server([recorded, guard](const HttpServerRequest& req,
                                                        HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/plain";
            resp.body = "ok";
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(server.port);
        auto doc = std::make_shared<Document>();
        doc->set_url(base + "/index.html");
        doc->set_header_referrer_policy("no-referrer");
        JsInterpreter js(doc);
        js.load_page("<!DOCTYPE html><body></body>");
        js.notify_document_loaded();
        recorded->clear();
        js.eval("var done = false; var x = new XMLHttpRequest();"
                "x.open('GET', '/api/x');"
                "x.onload = function() { done = true; };"
                "x.onerror = function() { done = true; };"
                "x.send();");
        for (int i = 0; i < 250; ++i) {
            EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(20));
            if (js.eval("done").is_truthy()) break;
        }
        assert(js.eval("done").is_truthy());
        std::lock_guard<std::mutex> keep(*guard);
        assert(recorded->size() == 1);
        if (recorded->at(0) != "-") std::cerr << "xhr no-referrer: " << recorded->at(0) << "\n";
        assert(recorded->at(0) == "-");
    }

    // 10. The navigation itself: the response's header reaches the
    //     document, and where the response has none the meta stands.
    {
        LoopbackHttpTestServer server([](const HttpServerRequest& req,
                                         HttpServerResponse& resp) {
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><html><head>"
                        "<meta name=\"referrer\" content=\"no-referrer\">"
                        "</head><body>page</body></html>";
            if (req.path == "/with-header") {
                resp.headers.push_back({"Referrer-Policy", "origin, bogus"});
            }
        });
        const std::string base = "http://127.0.0.1:" + std::to_string(server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        // The page carries meta no-referrer; the response header's list
        // answers origin, and the meta wins where both are present.
        assert(shell.navigate_to(base + "/with-header"));
        assert(shell.document()->header_referrer_policy() == "origin");
        assert(shell.document()->effective_referrer_policy() == "no-referrer");
        // Without a header the meta stands alone.
        assert(shell.navigate_to(base + "/headerless"));
        assert(shell.document()->header_referrer_policy() == "");
        assert(shell.document()->effective_referrer_policy() == "no-referrer");
    }

    CookieJar::default_jar().clear();
    ResourceLoader::clear_http_cache();
}
