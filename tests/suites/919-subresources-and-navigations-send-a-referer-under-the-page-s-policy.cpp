// Phase 919, finding 919: the referrer policy reaches the page's own
// subresource loads, its navigations and its `document.referrer`. After
// Phase 896 the document knows its policy (the response header, else the
// `<meta>`), but only `fetch()` and XMLHttpRequest used it: an `<img>`, a
// stylesheet, a script or a module sent no `Referer` at all, a navigation
// sent none, and `document.referrer` always answered "" — the row's four
// remaining items. Now every page-originated load works its `Referer` out
// from the document under the policy container's policy, an element's own
// `referrerpolicy` attribute overrides it for that element's request (the
// seven canonical names; the meta's legacy keywords are not the
// attribute's), an anchor's or area's `noreferrer` keyword sends nothing at
// all, and the page a navigation builds answers `document.referrer` with
// what its navigation carried — the origin alone for a cross-origin one
// under the default policy, "" where the policy said none.
//
// The oracle is the Referrer Policy specification's table (the same one
// Phase 878 pinned, `ResourceLoader::referrer_for_request`), not Node: Node
// cannot grade a page's own loads.
TEST(subresources_and_navigations_send_a_referer_under_the_page_s_policy) {
    using namespace litebird;

    // ----------------------------------------------------------------
    // 1. The element's `referrerpolicy` attribute: one of the seven
    //    canonical names wins — case-insensitively, ASCII whitespace
    //    trimmed — and an absent or unknown one is the document's
    //    effective policy. The meta's legacy keywords are not the
    //    attribute's.
    // ----------------------------------------------------------------
    {
        auto doc = std::make_shared<Document>();
        doc->set_meta_referrer_policy("origin");
        auto img = std::make_shared<Element>("img");
        assert(Document::element_referrer_policy(*img, *doc) == "origin");
        img->set_attribute("referrerpolicy", "no-referrer");
        assert(Document::element_referrer_policy(*img, *doc) == "no-referrer");
        img->set_attribute("referrerpolicy", "  UNSAFE-URL ");
        assert(Document::element_referrer_policy(*img, *doc) == "unsafe-url");
        img->set_attribute("referrerpolicy", "never");
        assert(Document::element_referrer_policy(*img, *doc) == "origin");
        img->set_attribute("referrerpolicy", "junk");
        assert(Document::element_referrer_policy(*img, *doc) == "origin");
        img->remove_attribute("referrerpolicy");
        assert(Document::element_referrer_policy(*img, *doc) == "origin");
    }

    // ----------------------------------------------------------------
    // 2. The `noreferrer` keyword: a token of the whitespace-separated
    //    `rel` list, case-insensitive, and not a substring match.
    // ----------------------------------------------------------------
    {
        auto a = std::make_shared<Element>("a");
        assert(!Document::element_sends_no_referrer(*a));
        a->set_attribute("rel", "noopener");
        assert(!Document::element_sends_no_referrer(*a));
        a->set_attribute("rel", "noreferrer");
        assert(Document::element_sends_no_referrer(*a));
        a->set_attribute("rel", "NOREFERRER");
        assert(Document::element_sends_no_referrer(*a));
        a->set_attribute("rel", "noopener noreferrer");
        assert(Document::element_sends_no_referrer(*a));
        a->set_attribute("rel", "noreferrerp");
        assert(!Document::element_sends_no_referrer(*a));
    }

    CookieJar::default_jar().clear();
    ResourceLoader::clear_http_cache();

    // Records each request's Referer ("-" when there was none).
    auto recorded = std::make_shared<std::vector<std::string>>();
    auto guard = std::make_shared<std::mutex>();

    // The shared server: a tiny stylesheet, a tiny script, a payload for
    // images, and every request's Referer written down.
    LoopbackHttpTestServer server([recorded, guard](const HttpServerRequest& req,
                                                    HttpServerResponse& resp) {
        {
            std::lock_guard<std::mutex> keep(*guard);
            const auto it = req.headers.find("referer");
            recorded->push_back(it == req.headers.end() ? "-" : it->second);
        }
        if (req.path == "/s.css") {
            resp.status = 200;
            resp.content_type = "text/css";
            resp.body = "body { color: #000; }";
            return;
        }
        if (req.path == "/s.js") {
            resp.status = 200;
            resp.content_type = "application/javascript";
            resp.body = "1";
            return;
        }
        resp.status = 200;
        resp.content_type = "application/octet-stream";
        resp.body = "not-an-image";
    });
    const std::string base = "http://127.0.0.1:" + std::to_string(server.port);
    // A second origin: another loopback server on another port is another
    // origin, and it shares the one `recorded`.
    LoopbackHttpTestServer cross_server([recorded, guard](const HttpServerRequest& req,
                                                          HttpServerResponse& resp) {
        {
            std::lock_guard<std::mutex> keep(*guard);
            const auto it = req.headers.find("referer");
            recorded->push_back(it == req.headers.end() ? "-" : it->second);
        }
        resp.status = 200;
        resp.content_type = "application/octet-stream";
        resp.body = "not-an-image";
    });
    const std::string cross = "http://127.0.0.1:" + std::to_string(cross_server.port);

    recorded->clear();
    auto referer_of_last = [&]() {
        std::lock_guard<std::mutex> keep(*guard);
        assert(!recorded->empty());
        return recorded->back();
    };
    auto origin_of = [](const LoopbackHttpTestServer& server) {
        return "http://127.0.0.1:" + std::to_string(server.port);
    };

    // Loads the first `<img>` of `markup` in a document at the server, the
    // way layout does, and answers the Referer its request carried.
    auto img_referer = [&](const std::string& markup) {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        JsInterpreter js(page);
        js.load_page(markup);
        const auto imgs = page->get_elements_by_tag_name("img");
        assert(!imgs.empty());
        recorded->clear();
        (void)load_image_for_element(*imgs.front());
        return referer_of_last();
    };

    // ----------------------------------------------------------------
    // 3. An `<img>` sends its `Referer`: the full document URL for a
    //    same-origin load, the origin alone for a cross-origin one, and
    //    the image's own `referrerpolicy` attribute overriding the
    //    document's.
    // ----------------------------------------------------------------
    {
        const std::string got = img_referer("<!DOCTYPE html><body><img src=\"/i.png\"></body>");
        if (got != base + "/index.html") std::cerr << "img same-origin: " << got << "\n";
        assert(got == base + "/index.html");
    }
    {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        JsInterpreter js(page);
        js.load_page("<!DOCTYPE html><body></body>");
        auto el = std::make_shared<Element>("img");
        el->set_attribute("src", cross + "/i.png");
        page->document_element()->append_child(el);
        recorded->clear();
        (void)load_image_for_element(*el);
        const std::string got = referer_of_last();
        if (got != base + "/") std::cerr << "img cross-origin: " << got << "\n";
        assert(got == base + "/");
    }
    {
        const std::string got =
            img_referer("<!DOCTYPE html><body><img src=\"/i.png\" referrerpolicy=\"no-referrer\"></body>");
        if (got != "-") std::cerr << "img no-referrer: " << got << "\n";
        assert(got == "-");
    }
    {
        // The attribute wins over a policy of the document's: a no-referrer
        // document whose img asks for unsafe-url sends the whole URL.
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        page->set_header_referrer_policy("no-referrer");
        JsInterpreter js(page);
        js.load_page("<!DOCTYPE html><body></body>");
        auto el = std::make_shared<Element>("img");
        el->set_attribute("src", "/i.png");
        el->set_attribute("referrerpolicy", "unsafe-url");
        page->document_element()->append_child(el);
        recorded->clear();
        (void)load_image_for_element(*el);
        const std::string got = referer_of_last();
        if (got != base + "/index.html") std::cerr << "img unsafe-url: " << got << "\n";
        assert(got == base + "/index.html");
    }

    // ----------------------------------------------------------------
    // 4. A stylesheet `<link>` sends its `Referer`, under the link's own
    //    `referrerpolicy` attribute when it names one. (Fonts and
    //    `@import`s ride the same `request_context`.)
    // ----------------------------------------------------------------
    {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        page->set_header_referrer_policy("origin");
        JsInterpreter js(page);
        js.load_page("<!DOCTYPE html><html><head><link rel=\"stylesheet\" href=\"/s.css\"></head>"
                     "<body></body></html>");
        recorded->clear();
        (void)DocumentStyles::build_resolver(*page, &page->stylesheet_cache(), 800.0f, 600.0f);
        const std::string got = referer_of_last();
        if (got != base + "/") std::cerr << "link origin: " << got << "\n";
        assert(got == base + "/");
    }
    {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        page->set_header_referrer_policy("origin");
        JsInterpreter js(page);
        js.load_page("<!DOCTYPE html><html><head>"
                     "<link rel=\"stylesheet\" href=\"/s.css\" referrerpolicy=\"no-referrer\">"
                     "</head><body></body></html>");
        recorded->clear();
        (void)DocumentStyles::build_resolver(*page, &page->stylesheet_cache(), 800.0f, 600.0f);
        const std::string got = referer_of_last();
        if (got != "-") std::cerr << "link no-referrer: " << got << "\n";
        assert(got == "-");
    }

    // ----------------------------------------------------------------
    // 5. A classic `<script src>` sends its `Referer` as the parse
    //    reaches it, under the script's `referrerpolicy` attribute when
    //    it names one. (A module rides the same context builder.)
    // ----------------------------------------------------------------
    {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        JsInterpreter js(page);
        recorded->clear();
        js.load_page("<!DOCTYPE html><body><script src=\"/s.js\"></script></body>", true);
        const std::string got = referer_of_last();
        if (got != base + "/index.html") std::cerr << "script: " << got << "\n";
        assert(got == base + "/index.html");
    }
    {
        auto page = std::make_shared<Document>();
        page->set_url(base + "/index.html");
        JsInterpreter js(page);
        recorded->clear();
        js.load_page("<!DOCTYPE html><body>"
                     "<script src=\"/s.js\" referrerpolicy=\"no-referrer\"></script></body>", true);
        const std::string got = referer_of_last();
        if (got != "-") std::cerr << "script no-referrer: " << got << "\n";
        assert(got == "-");
    }

    // ----------------------------------------------------------------
    // 6. A navigation from an anchor click carries the policy's answer as
    //    its `Referer`, and the page built from the response answers
    //    `document.referrer` with the same string. Same origin under the
    //    default policy: the full URL. An anchor to the other origin: the
    //    origin alone, here and on `document.referrer`.
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == nav_base + "/start.html");
        }
        assert(shell.document()->referrer_url() == nav_base + "/start.html");
        assert(shell.js_engine()->eval("document.referrer").to_string() == nav_base + "/start.html");
    }
    {
        LoopbackHttpTestServer target_server([recorded, guard](const HttpServerRequest& req,
                                                               HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body>cross</body></html>";
        });
        LoopbackHttpTestServer page_server([&target_server, &origin_of](const HttpServerRequest&,
                                                                        HttpServerResponse& resp) {
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"" + origin_of(target_server) + "/target\">go</a></body></html>";
        });
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(origin_of(page_server) + "/start.html"));
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            // Cross origin under the default policy: the origin alone.
            assert(recorded->back() == origin_of(page_server) + "/");
        }
        assert(shell.document()->referrer_url() == origin_of(page_server) + "/");
    }

    // ----------------------------------------------------------------
    // 7. The anchor's `noreferrer` keyword sends nothing at all — no
    //    header, and the target page's `document.referrer` answers "" —
    //    and its `referrerpolicy` attribute names the policy for that
    //    one navigation.
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\" rel=\"noopener noreferrer\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == "-");
        }
        assert(shell.document()->referrer_url() == "");
        assert(shell.js_engine()->eval("document.referrer").to_string() == "");
    }
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\" referrerpolicy=\"no-referrer\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == "-");
        }
        assert(shell.document()->referrer_url() == "");
    }
    {
        // The attribute over the document: the navigating page is under
        // no-referrer, and its anchor asks for unsafe-url — the whole URL
        // goes, here and on the target's `document.referrer`.
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\" referrerpolicy=\"unsafe-url\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        assert(shell.document()->header_referrer_policy() == "");
        shell.document()->set_header_referrer_policy("no-referrer");
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == nav_base + "/start.html");
        }
        assert(shell.document()->referrer_url() == nav_base + "/start.html");
    }

    // ----------------------------------------------------------------
    // 8. A typed address — `navigate_to` with no referrer behind it —
    //    sends no `Referer`, and `document.referrer` answers "".
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body>typed</body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        recorded->clear();
        assert(shell.navigate_to(nav_base + "/typed.html"));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == "-");
        }
        assert(shell.document()->referrer_url() == "");
        assert(shell.js_engine()->eval("document.referrer").to_string() == "");
    }

    // ----------------------------------------------------------------
    // 9. Keyboard activation of a focused link carries the referrer a
    //    click carries — the full URL here — and the anchor's
    //    `noreferrer` sends nothing on Enter either.
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        recorded->clear();
        assert(shell.activate_focused());
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == nav_base + "/start.html");
        }
        assert(shell.document()->referrer_url() == nav_base + "/start.html");
    }
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body style=\"margin:0\">"
                        "<a href=\"/target\" rel=\"noreferrer\">go</a></body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        assert(shell.navigate_to(nav_base + "/start.html"));
        recorded->clear();
        assert(shell.activate_focused());
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == "-");
        }
        assert(shell.document()->referrer_url() == "");
    }

    // ----------------------------------------------------------------
    // 10. A form submission is a navigation too: its wire request
    //     carries the `Referer` the submitting document's policy works
    //     out — the full URL for a same-origin GET under the default
    //     policy.
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = "<!DOCTYPE html><body>ok</body></html>";
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        auto page = std::make_shared<Document>();
        page->set_url(nav_base + "/form.html");
        JsInterpreter js(page);
        js.load_page("<!DOCTYPE html><body><form action=\"/submit\" method=\"get\">"
                     "<input name=\"q\" value=\"tea\">"
                     "<button type=\"submit\">go</button></form></body>");
        js.eval("document.querySelector('form').requestSubmit()");
        recorded->clear();
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(20));
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->size() >= 1);
            assert(recorded->back() == nav_base + "/form.html");
        }
    }

    // ----------------------------------------------------------------
    // 11. A back or forward re-sends the entry's referrer: the page a
    //     traversal builds answers `document.referrer` with what its
    //     original navigation carried, and the traversal request sends
    //     the same `Referer`. An entry a typed address made carries
    //     none.
    // ----------------------------------------------------------------
    {
        LoopbackHttpTestServer nav_server([recorded, guard](const HttpServerRequest& req,
                                                            HttpServerResponse& resp) {
            {
                std::lock_guard<std::mutex> keep(*guard);
                const auto it = req.headers.find("referer");
                recorded->push_back(it == req.headers.end() ? "-" : it->second);
            }
            resp.status = 200;
            resp.content_type = "text/html";
            resp.body = req.path == "/target"
                ? std::string("<!DOCTYPE html><body>target</body></html>")
                : std::string("<!DOCTYPE html><body style=\"margin:0\">"
                              "<a href=\"/target\">go</a></body></html>");
        });
        const std::string nav_base = "http://127.0.0.1:" + std::to_string(nav_server.port);
        BrowserShell shell(200.0f, 150.0f, 20, 10);
        // A typed address: no referrer behind the entry.
        assert(shell.navigate_to(nav_base + "/start.html"));
        assert(shell.document()->referrer_url() == "");
        recorded->clear();
        assert(shell.click_at(5.0f, 5.0f));
        assert(shell.current_url() == nav_base + "/target");
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->back() == nav_base + "/start.html");
        }
        assert(shell.document()->referrer_url() == nav_base + "/start.html");
        // Back to the typed entry: it carries none.
        recorded->clear();
        assert(shell.back());
        assert(shell.current_url() == nav_base + "/start.html");
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->back() == "-");
        }
        assert(shell.document()->referrer_url() == "");
        // Forward to the clicked entry: it carries the start page again.
        recorded->clear();
        assert(shell.forward());
        assert(shell.current_url() == nav_base + "/target");
        {
            std::lock_guard<std::mutex> keep(*guard);
            assert(recorded->back() == nav_base + "/start.html");
        }
        assert(shell.document()->referrer_url() == nav_base + "/start.html");
    }

    CookieJar::default_jar().clear();
    ResourceLoader::clear_http_cache();
}
