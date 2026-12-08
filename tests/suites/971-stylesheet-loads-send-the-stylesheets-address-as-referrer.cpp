// Phase 971, finding 971: what a stylesheet itself loads — `@import`,
// `background-image: url(...)` / `background: url(...)`, and `@font-face`
// `src: url(...)` — carries the declaring stylesheet's address as its
// `Referer` rather than nothing (what `expand_css_imports` did before) or the
// page's address (what `load_background_image_for_element` and
// `register_font_faces` did before).
//
// Matches Referrer Policy §7.3, WHATWG Fetch `#main-fetch` step 2.7, and
// Chromium 158 (`CSSStyleSheetResource::GetReferrer`,
// `StyleRuleImport::RequestStyleSheet` -> `SetReferrer`,
// `CSSImageValue::PrepareFetch`, `CSSFontFaceSrcValue`):
//   - An external stylesheet's own HTTP `Referrer-Policy` header (canonical
//     eight tokens only, comma-list last-valid-wins) governs its subresources.
//   - When an external sheet carries no `Referrer-Policy` header, `url()`
//     image and font loads resolve the empty policy to
//     `strict-origin-when-cross-origin` (independent of the document's policy),
//     while `@import` falls back to the document's effective policy.
//   - Inline `<style>`, `style=""` attributes, and adopted sheets carry the
//     document's URL (not `<base href>`) under the document's effective policy.
//   - `<link referrerpolicy="...">` governs only the fetch for the `<link>`
//     itself, never the sheet's own `@import` or `url()` loads.
//   - An opaque cross-origin `no-cors` redirect exposes the initial request
//     URL, not the post-redirect target URL, as its subresources' referrer.
TEST(stylesheet_loads_send_the_stylesheets_address_as_referrer) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    CookieJar::default_jar().clear();

    // ----------------------------------------------------------------
    // 1. All eight canonical referrer policies parse (including
    //    `strict-origin-when-cross-origin`), overriding an earlier token
    //    in a comma list or a stricter document policy on an element.
    // ----------------------------------------------------------------
    {
        assert(Document::parse_referrer_policy("strict-origin-when-cross-origin") ==
               "strict-origin-when-cross-origin");
        assert(Document::parse_referrer_policy("  STRICT-ORIGIN-WHEN-CROSS-ORIGIN ") ==
               "strict-origin-when-cross-origin");
        assert(Document::parse_referrer_policy("no-referrer, strict-origin-when-cross-origin") ==
               "strict-origin-when-cross-origin");
        assert(Document::parse_referrer_policy("strict-origin-when-cross-origin, bogus") ==
               "strict-origin-when-cross-origin");

        auto doc = std::make_shared<Document>();
        doc->set_header_referrer_policy("no-referrer");
        auto link = std::make_shared<Element>("link");
        link->set_attribute("referrerpolicy", "strict-origin-when-cross-origin");
        assert(Document::element_referrer_policy(*link, *doc) ==
               "strict-origin-when-cross-origin");
    }

    // Minimal valid 1x1 RGBA PNG for background-image responses.
    static const unsigned char kPng1x1[] = {
        0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
        0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
        0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4, 0x89, 0x00, 0x00, 0x00,
        0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0xf0,
        0x1f, 0x00, 0x05, 0x00, 0x01, 0xff, 0x89, 0x99, 0x3d, 0x1d, 0x00, 0x00,
        0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
    };
    const std::string png_body(reinterpret_cast<const char*>(kPng1x1), sizeof(kPng1x1));

    struct RecordedReq {
        std::string server;
        std::string target; // path + query
        std::string referer; // "-" when header absent
    };
    auto log_mtx = std::make_shared<std::mutex>();
    auto log = std::make_shared<std::vector<RecordedReq>>();
    auto record = [log_mtx, log](const char* srv, const HttpServerRequest& req) {
        std::lock_guard<std::mutex> lk(*log_mtx);
        const auto it = req.headers.find("referer");
        const std::string target = req.query.empty() ? req.path : (req.path + "?" + req.query);
        log->push_back(RecordedReq{srv, target, it == req.headers.end() ? "-" : it->second});
    };
    auto find_referer = [log_mtx, log](const std::string& srv, const std::string& target) -> std::string {
        std::lock_guard<std::mutex> lk(*log_mtx);
        for (const auto& r : *log) {
            if (r.server == srv && r.target == target) return r.referer;
        }
        return "<missing>";
    };
    auto clear_log = [log_mtx, log]() {
        std::lock_guard<std::mutex> lk(*log_mtx);
        log->clear();
    };

    std::string origin_a;
    std::string origin_b;

    LoopbackHttpTestServer server_b([&](const HttpServerRequest& req, HttpServerResponse& resp) {
        record("B", req);
        resp.headers.push_back({"Cache-Control", "no-store"});
        if (req.path == "/sheet.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import url(\"" + origin_b + "/imp-from-b-to-b.css?" + req.query + "\");\n"
                "@import \"" + origin_a + "/imp-from-b-to-a.css?" + req.query + "\";\n"
                ".from-b-same { background-image: url(\"" + origin_b + "/bg-b-to-b.png?" + req.query + "\"); }\n"
                ".from-b-cross { background-image: url(\"" + origin_a + "/bg-b-to-a.png?" + req.query + "\"); }\n"
                ".from-b-rel { background: #fff url(sub/rel-b.png?" + req.query + ") no-repeat; }\n";
            return;
        }
        if (req.path == "/policy-none.css") {
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "no-referrer"});
            resp.body =
                "@import \"" + origin_b + "/imp-pnone.css\";\n"
                ".pnone { background-image: url(\"" + origin_b + "/bg-pnone.png\"); }\n";
            return;
        }
        if (req.path == "/policy-unsafe.css") {
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "no-referrer"});
            resp.headers.push_back({"Referrer-Policy", "unsafe-url, bogus"});
            resp.body =
                "@import \"" + origin_a + "/imp-punsafe.css\";\n"
                ".punsafe { background-image: url(\"" + origin_a + "/bg-punsafe.png\"); }\n";
            return;
        }
        if (req.path == "/policy-origin.css") {
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "origin"});
            resp.body =
                "@import \"" + origin_b + "/imp-porigin.css\";\n"
                ".porigin { background-image: url(\"" + origin_b + "/bg-porigin.png\"); }\n";
            return;
        }
        if (req.path == "/policy-sowco.css") {
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "strict-origin-when-cross-origin"});
            resp.body = "@import \"" + origin_b + "/imp-psowco.css\";\n";
            return;
        }
        if (req.path == "/policy-legacy.css") {
            // HTTP Referrer-Policy headers ignore legacy meta keywords (`never`).
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "never"});
            resp.body = ".plegacy { background-image: url(\"" + origin_b + "/bg-plegacy.png\"); }\n";
            return;
        }
        if (req.path == "/mid.css") {
            resp.content_type = "text/css";
            resp.headers.push_back({"Referrer-Policy", "unsafe-url"});
            resp.body =
                "@import \"" + origin_a + "/inner.css\";\n"
                ".mid { background-image: url(mid.png); }\n";
            return;
        }
        if (req.path == "/redir-opaque.css") {
            resp.status = 302;
            resp.headers.push_back({"Location", origin_b + "/secret/target.css"});
            return;
        }
        if (req.path == "/redir-cors.css") {
            resp.status = 302;
            resp.headers.push_back({"Access-Control-Allow-Origin", "*"});
            resp.headers.push_back({"Location", origin_b + "/cors/target.css"});
            return;
        }
        if (req.path == "/secret/target.css" || req.path == "/cors/target.css") {
            resp.content_type = "text/css";
            if (req.path == "/cors/target.css") {
                resp.headers.push_back({"Access-Control-Allow-Origin", "*"});
            }
            const std::string tag = (req.path == "/cors/target.css") ? "cors" : "opaque";
            resp.body =
                "@import \"imp-" + tag + ".css\";\n"
                ".redir-" + tag + " { background-image: url(bg-" + tag + ".png); }\n";
            return;
        }
        if (req.path == "/pi.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import \"pi-imp.css\";\n"
                ".pi { background-image: url(pi-bg.png); }\n";
            return;
        }
        if (req.path == "/shared-b.css") {
            resp.content_type = "text/css";
            resp.body =
                ".win-b { background-image: url(\"" + origin_b + "/shared1.png\"); }\n"
                ".override-inline { background-image: url(\"" + origin_b + "/shared2.png\"); }\n";
            return;
        }
        if (req.path == "/link-rp.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import \"link-rp-imp.css\";\n"
                ".lrp { background-image: url(link-rp-bg.png); }\n";
            return;
        }
        if (req.path == "/multi.css") {
            resp.content_type = "text/css";
            resp.body =
                ".multi { background-image: linear-gradient(red, blue), URL( 'm1.png' ); }\n"
                ".parent-bg { background-image: url(parent.png); }\n"
                ".child-bg { background-image: inherit; }\n";
            return;
        }
        if (req.path == "/font.css") {
            resp.content_type = "text/css";
            resp.body =
                "@font-face { font-family: 'RefTestFont971'; src: url('" + origin_b + "/f971.ttf') format('truetype'); }\n"
                ".ft { font-family: 'RefTestFont971'; }\n";
            return;
        }
        if (req.path.size() >= 4 && req.path.compare(req.path.size() - 4, 4, ".css") == 0) {
            resp.content_type = "text/css";
            resp.body = "/* empty */\n";
            return;
        }
        if (req.path.size() >= 4 && req.path.compare(req.path.size() - 4, 4, ".ttf") == 0) {
            resp.headers.push_back({"Access-Control-Allow-Origin", "*"});
            resp.content_type = "font/ttf";
            resp.body = "not-a-real-ttf";
            return;
        }
        resp.content_type = "image/png";
        resp.body = png_body;
    });

    LoopbackHttpTestServer server_a([&](const HttpServerRequest& req, HttpServerResponse& resp) {
        record("A", req);
        resp.headers.push_back({"Cache-Control", "no-store"});
        if (req.path == "/dir/sheet.css") {
            resp.content_type = "text/css";
            resp.body =
                "@IMPORT \"" + origin_b + "/imp-from-a-to-b.css?" + req.query + "\";\n"
                "@import \"imp-from-a-to-a.css?" + req.query + "\";\n"
                ".from-a-rel { background-image: url(sub/rel-a.png?" + req.query + "); }\n"
                ".from-a-cross { background-image: url(\"" + origin_b + "/bg-a-to-b.png?" + req.query + "\"); }\n";
            return;
        }
        if (req.path == "/outer.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import \"" + origin_b + "/mid.css\";\n"
                ".outer { background-image: url(outer.png); }\n";
            return;
        }
        if (req.path == "/inner.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import \"" + origin_b + "/leaf.css\";\n"
                ".inner { background-image: url(inner.png); }\n";
            return;
        }
        if (req.path == "/shared-a-unused.css") {
            resp.content_type = "text/css";
            resp.body = ".does-not-match { background-image: url(\"" + origin_b + "/shared1.png\"); }\n";
            return;
        }
        if (req.path == "/redir-same.css") {
            resp.status = 302;
            resp.headers.push_back({"Location", origin_a + "/same/final.css"});
            return;
        }
        if (req.path == "/same/final.css") {
            resp.content_type = "text/css";
            resp.body =
                "@import \"imp-same.css\";\n"
                ".redir-same { background-image: url(bg-same.png); }\n";
            return;
        }
        if (req.path.size() >= 4 && req.path.compare(req.path.size() - 4, 4, ".css") == 0) {
            resp.content_type = "text/css";
            resp.body = ".ok { color: green; }\n";
            return;
        }
        resp.content_type = "image/png";
        resp.body = png_body;
    });

    origin_a = "http://127.0.0.1:" + std::to_string(server_a.port);
    origin_b = "http://127.0.0.1:" + std::to_string(server_b.port);

    // ----------------------------------------------------------------
    // 2. Full 12-policy matrix (none, all 8 standard policies, 2 <meta>
    //    policies, and a bogus header) across `@import` and
    //    `background-image: url(...)` in both origins' stylesheets and
    //    inline `<style>` / `style=""`.
    // ----------------------------------------------------------------
    struct PolicyCase {
        const char* id;
        const char* header; // "" = none
        const char* meta;   // "" = none
        const char* effective;
    };
    const PolicyCase policies[12] = {
        {"none",   "",                                  "",       ""},
        {"nr",     "no-referrer",                       "",       "no-referrer"},
        {"nrwd",   "no-referrer-when-downgrade",        "",       "no-referrer-when-downgrade"},
        {"so",     "same-origin",                       "",       "same-origin"},
        {"orig",   "origin",                            "",       "origin"},
        {"sorig",  "strict-origin",                     "",       "strict-origin"},
        {"owco",   "origin-when-cross-origin",          "",       "origin-when-cross-origin"},
        {"sowco",  "strict-origin-when-cross-origin",   "",       "strict-origin-when-cross-origin"},
        {"unsafe", "unsafe-url",                        "",       "unsafe-url"},
        {"mnever", "unsafe-url",                        "never",  "no-referrer"},
        {"malw",   "no-referrer",                       "always", "unsafe-url"},
        {"bogus",  "not-a-real-policy",                 "",       ""},
    };

    auto expect_ref = [](const std::string& label, const std::string& got, const std::string& want) {
        const std::string w = want.empty() ? "-" : want;
        if (got != w) {
            std::cerr << "FAIL " << label << ": got='" << got << "' want='" << w << "'\n";
            assert(got == w);
        }
    };

    for (const PolicyCase& pc : policies) {
        clear_log();
        const std::string q = std::string("p=") + pc.id;
        const std::string page_url = origin_a + "/page?" + q;
        const std::string sheet_a_url = origin_a + "/dir/sheet.css?" + q;
        const std::string sheet_b_url = origin_b + "/sheet.css?" + q;

        std::string html = "<!DOCTYPE html><html><head>";
        if (pc.meta[0] != '\0') {
            html += std::string("<meta name=\"referrer\" content=\"") + pc.meta + "\">";
        }
        html += "<link rel=\"stylesheet\" href=\"" + sheet_a_url + "\">";
        html += "<link rel=\"stylesheet\" href=\"" + sheet_b_url + "\">";
        html += "<style>@import \"" + origin_b + "/imp-inline.css?" + q + "\";"
                ".inl { background-image: url(\"" + origin_b + "/bg-inline.png?" + q + "\"); }</style>";
        html += "</head><body>"
                "<div class=\"from-a-rel\"></div>"
                "<div class=\"from-a-cross\"></div>"
                "<div class=\"from-b-same\"></div>"
                "<div class=\"from-b-cross\"></div>"
                "<div class=\"from-b-rel\"></div>"
                "<div class=\"inl\"></div>"
                "<div style=\"background-image: url('" + origin_b + "/bg-attr.png?" + q + "')\"></div>"
                "</body></html>";

        auto doc = HtmlParser::parse(html);
        doc->set_url(page_url);
        doc->set_header_referrer_policy(Document::parse_referrer_policy(pc.header));
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, resolver, 800, 600);

        const std::string ep = pc.effective;
        // `@import` inside headerless external sheet: sheet URL under doc effective policy.
        expect_ref(std::string(pc.id) + " A->B @import",
                   find_referer("B", "/imp-from-a-to-b.css?" + q),
                   ResourceLoader::referrer_for_request(sheet_a_url, origin_b + "/imp-from-a-to-b.css?" + q, ep));
        expect_ref(std::string(pc.id) + " A->A @import",
                   find_referer("A", "/dir/imp-from-a-to-a.css?" + q),
                   ResourceLoader::referrer_for_request(sheet_a_url, origin_a + "/dir/imp-from-a-to-a.css?" + q, ep));
        expect_ref(std::string(pc.id) + " B->B @import",
                   find_referer("B", "/imp-from-b-to-b.css?" + q),
                   ResourceLoader::referrer_for_request(sheet_b_url, origin_b + "/imp-from-b-to-b.css?" + q, ep));
        expect_ref(std::string(pc.id) + " B->A @import",
                   find_referer("A", "/imp-from-b-to-a.css?" + q),
                   ResourceLoader::referrer_for_request(sheet_b_url, origin_a + "/imp-from-b-to-a.css?" + q, ep));
        // `@import` inside inline `<style>`: document URL under doc effective policy.
        expect_ref(std::string(pc.id) + " inline @import",
                   find_referer("B", "/imp-inline.css?" + q),
                   ResourceLoader::referrer_for_request(page_url, origin_b + "/imp-inline.css?" + q, ep));

        // `background-image` inside headerless external sheet: sheet URL under
        // strict-origin-when-cross-origin (independent of the document's policy).
        expect_ref(std::string(pc.id) + " B->B bg",
                   find_referer("B", "/bg-b-to-b.png?" + q),
                   sheet_b_url);
        expect_ref(std::string(pc.id) + " B->B rel shorthand bg",
                   find_referer("B", "/sub/rel-b.png?" + q),
                   sheet_b_url);
        expect_ref(std::string(pc.id) + " B->A bg",
                   find_referer("A", "/bg-b-to-a.png?" + q),
                   origin_b + "/");
        expect_ref(std::string(pc.id) + " A->A rel bg",
                   find_referer("A", "/dir/sub/rel-a.png?" + q),
                   sheet_a_url);
        expect_ref(std::string(pc.id) + " A->B bg",
                   find_referer("B", "/bg-a-to-b.png?" + q),
                   origin_a + "/");

        // Inline `<style>` and `style=""` `background-image`: document URL under doc policy.
        expect_ref(std::string(pc.id) + " inline style bg",
                   find_referer("B", "/bg-inline.png?" + q),
                   ResourceLoader::referrer_for_request(page_url, origin_b + "/bg-inline.png?" + q, ep));
        expect_ref(std::string(pc.id) + " style attr bg",
                   find_referer("B", "/bg-attr.png?" + q),
                   ResourceLoader::referrer_for_request(page_url, origin_b + "/bg-attr.png?" + q, ep));
    }

    // ----------------------------------------------------------------
    // 3. Inline `<style>` `@import` with `<base href>` uses the document
    //    URL as `Referer`, not `<base href>` (while resolving relative
    //    URLs against `<base href>`).
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<base href=\"" + origin_b + "/base/\">"
            "<style>@import \"rel-from-base.css\";</style>"
            "</head><body></body></html>");
        doc->set_url(origin_a + "/doc.html");
        doc->set_header_referrer_policy("unsafe-url");
        (void)DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        expect_ref("base href inline @import",
                   find_referer("B", "/base/rel-from-base.css"),
                   origin_a + "/doc.html");
    }

    // ----------------------------------------------------------------
    // 4. External stylesheet `Referrer-Policy` response headers override
    //    both the document's policy and the default policy; legacy meta
    //    keywords (`never`) are ignored in HTTP headers.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/policy-none.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/policy-origin.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/policy-legacy.css\">"
            "</head><body><div class=\"pnone\"></div><div class=\"porigin\"></div>"
            "<div class=\"plegacy\"></div></body></html>");
        doc->set_url(origin_a + "/p.html");
        doc->set_header_referrer_policy("unsafe-url");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("sheet no-referrer @import", find_referer("B", "/imp-pnone.css"), "");
        expect_ref("sheet no-referrer bg", find_referer("B", "/bg-pnone.png"), "");
        expect_ref("sheet origin @import", find_referer("B", "/imp-porigin.css"), origin_b + "/");
        expect_ref("sheet origin bg", find_referer("B", "/bg-porigin.png"), origin_b + "/");
        expect_ref("sheet legacy never ignored", find_referer("B", "/bg-plegacy.png"), origin_b + "/policy-legacy.css");
    }
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/policy-unsafe.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/policy-sowco.css\">"
            "</head><body><div class=\"punsafe\"></div></body></html>");
        doc->set_url(origin_a + "/p.html");
        doc->set_header_referrer_policy("no-referrer");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("sheet unsafe-url multi-header @import",
                   find_referer("A", "/imp-punsafe.css"),
                   origin_b + "/policy-unsafe.css");
        expect_ref("sheet unsafe-url multi-header bg",
                   find_referer("A", "/bg-punsafe.png"),
                   origin_b + "/policy-unsafe.css");
        expect_ref("sheet explicit strict-origin-when-cross-origin @import on no-referrer page",
                   find_referer("B", "/imp-psowco.css"),
                   origin_b + "/policy-sowco.css");
    }

    // ----------------------------------------------------------------
    // 5. `<link referrerpolicy="no-referrer">` applies only to the fetch
    //    for the `<link>` itself, not to the stylesheet's own loads.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" referrerpolicy=\"no-referrer\" href=\"" + origin_b + "/link-rp.css\">"
            "</head><body><div class=\"lrp\"></div></body></html>");
        doc->set_url(origin_a + "/p.html");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("link fetch itself honors referrerpolicy", find_referer("B", "/link-rp.css"), "");
        expect_ref("link @import uses sheet URL", find_referer("B", "/link-rp-imp.css"), origin_b + "/link-rp.css");
        expect_ref("link bg uses sheet URL", find_referer("B", "/link-rp-bg.png"), origin_b + "/link-rp.css");
    }

    // ----------------------------------------------------------------
    // 6. Nested `@import` chain (`outer.css` -> `mid.css` -> `inner.css`
    //    -> `leaf.css`): each sheet's `@import` and `background-image`
    //    carries its own immediate URL and header policy.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" href=\"" + origin_a + "/outer.css\">"
            "</head><body>"
            "<div class=\"outer\"></div>"
            "<div class=\"mid\"></div>"
            "<div class=\"inner\"></div>"
            "</body></html>");
        doc->set_url(origin_a + "/chain.html");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("outer -> mid", find_referer("B", "/mid.css"), origin_a + "/");
        expect_ref("mid(unsafe-url) -> inner", find_referer("A", "/inner.css"), origin_b + "/mid.css");
        expect_ref("inner(no header) -> leaf", find_referer("B", "/leaf.css"), origin_a + "/");
        expect_ref("outer bg", find_referer("A", "/outer.png"), origin_a + "/outer.css");
        expect_ref("mid bg", find_referer("B", "/mid.png"), origin_b + "/mid.css");
        expect_ref("inner bg", find_referer("A", "/inner.png"), origin_a + "/inner.css");
    }

    // ----------------------------------------------------------------
    // 7. Redirected external stylesheets: opaque cross-origin `no-cors`
    //    uses initial request URL; CORS and same-origin use final URL.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/redir-opaque.css\">"
            "<link rel=\"stylesheet\" crossorigin=\"anonymous\" href=\"" + origin_b + "/redir-cors.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_a + "/redir-same.css\">"
            "</head><body>"
            "<div class=\"redir-opaque\"></div>"
            "<div class=\"redir-cors\"></div>"
            "<div class=\"redir-same\"></div>"
            "</body></html>");
        doc->set_url(origin_a + "/redir.html");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("opaque redir @import", find_referer("B", "/secret/imp-opaque.css"), origin_b + "/redir-opaque.css");
        expect_ref("opaque redir bg", find_referer("B", "/secret/bg-opaque.png"), origin_b + "/redir-opaque.css");
        expect_ref("cors redir @import", find_referer("B", "/cors/imp-cors.css"), origin_b + "/cors/target.css");
        expect_ref("cors redir bg", find_referer("B", "/cors/bg-cors.png"), origin_b + "/cors/target.css");
        expect_ref("same-origin redir @import", find_referer("A", "/same/imp-same.css"), origin_a + "/same/final.css");
        expect_ref("same-origin redir bg", find_referer("A", "/same/bg-same.png"), origin_a + "/same/final.css");
    }

    // ----------------------------------------------------------------
    // 8. `<?xml-stylesheet?>` processing instruction.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse("<!DOCTYPE html><html><body><div class=\"pi\"></div></body></html>");
        doc->set_url(origin_a + "/doc.xml");
        JsInterpreter js(doc);
        js.eval("document.insertBefore(document.createProcessingInstruction("
                "'xml-stylesheet', 'type=\"text/css\" href=\"" + origin_b + "/pi.css\"'), "
                "document.firstChild);");
        StyleResolver r = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("pi @import", find_referer("B", "/pi-imp.css"), origin_b + "/pi.css");
        expect_ref("pi bg (null cache)", find_referer("B", "/pi-bg.png"), origin_b + "/pi.css");
    }

    // ----------------------------------------------------------------
    // 9. Exact cascade attribution (duplicate URL across sheets & inline
    //    override), multi-layer + `inherit`, and nonce spoofing guard.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/shared-b.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_a + "/shared-a-unused.css\">"
            "<link rel=\"stylesheet\" href=\"" + origin_b + "/multi.css\">"
            "</head><body>"
            "<div class=\"win-b\"></div>"
            "<div class=\"override-inline\" style=\"background-image: url('" + origin_b + "/shared2.png')\"></div>"
            "<div class=\"multi\"></div>"
            "<div class=\"parent-bg\"><div class=\"child-bg\"></div></div>"
            "</body></html>");
        doc->set_url(origin_a + "/cascade.html");
        doc->set_header_referrer_policy("no-referrer");
        StyleResolver r = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("winning sheet url not clobbered by unused rule",
                   find_referer("B", "/shared1.png"),
                   origin_b + "/shared-b.css");
        expect_ref("inline override uses document policy (no-referrer)",
                   find_referer("B", "/shared2.png"),
                   "");
        expect_ref("multi-layer gradient + uppercase URL()",
                   find_referer("B", "/m1.png"),
                   origin_b + "/multi.css");
        expect_ref("inherited background-image keeps sheet origin",
                   find_referer("B", "/parent.png"),
                   origin_b + "/multi.css");

        // Spoofed control-byte tag with wrong nonce is ignored.
        std::string plain;
        const CssUrlOrigin* origin_ptr = nullptr;
        const std::string spoof = "\x01""999999999:0\x01" + origin_b + "/spoof.png";
        DocumentStyles::untag_sheet_url(*doc, spoof, plain, origin_ptr);
        assert(origin_ptr == nullptr);
        assert(plain == spoof);
    }

    // ----------------------------------------------------------------
    // 10. `load_linked_stylesheet` sends the sheet's referrer on `@import`,
    //     returns untagged CSS text, and caches metadata for `build_resolver`.
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link id=\"lnk\" rel=\"stylesheet\" referrerpolicy=\"no-referrer\" href=\"" + origin_b + "/policy-origin.css\">"
            "</head><body><div class=\"porigin\"></div></body></html>");
        doc->set_url(origin_a + "/cssom.html");
        doc->set_header_referrer_policy("unsafe-url");
        auto link = doc->get_element_by_id("lnk");
        assert(link != nullptr);
        std::string raw_css;
        assert(DocumentStyles::load_linked_stylesheet(*link, *doc, &doc->stylesheet_cache(), raw_css));
        assert(raw_css.find('\x01') == std::string::npos);
        expect_ref("load_linked_stylesheet link fetch", find_referer("B", "/policy-origin.css"), "");
        expect_ref("load_linked_stylesheet @import honors sheet header",
                   find_referer("B", "/imp-porigin.css"),
                   origin_b + "/");

        // Subsequent build_resolver hits cache and still enforces sheet's `origin` policy on bg.
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 800, 600);
        (void)LayoutTree::build(doc, r, 800, 600);
        expect_ref("cached sheet bg honors sheet header",
                   find_referer("B", "/bg-porigin.png"),
                   origin_b + "/");
    }

    // ----------------------------------------------------------------
    // 11. `@font-face src: url(...)` inside an external stylesheet sends
    //     the stylesheet's URL under its policy (not `<link referrerpolicy>`
    //     or the document's URL / `no-referrer`).
    // ----------------------------------------------------------------
    {
        clear_log();
        auto doc = HtmlParser::parse(
            "<!DOCTYPE html><html><head>"
            "<link rel=\"stylesheet\" referrerpolicy=\"no-referrer\" href=\"" + origin_b + "/font.css\">"
            "</head><body><div class=\"ft\">Hello</div></body></html>");
        doc->set_url(origin_a + "/font.html");
        doc->set_header_referrer_policy("no-referrer");
        StyleResolver r = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), 400, 100);
        (void)LayoutTree::build(doc, r, 400, 100);
        expect_ref("external @font-face font fetch",
                   find_referer("B", "/f971.ttf"),
                   origin_b + "/font.css");
    }

    ResourceLoader::clear_http_cache();
    CookieJar::default_jar().clear();
}
