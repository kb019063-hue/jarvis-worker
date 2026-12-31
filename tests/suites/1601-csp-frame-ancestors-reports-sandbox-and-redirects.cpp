// Phase 1601, finding 1601: follow-up to Phases 1470, 1508, 1527, and 1553 (CSP Level 3).
// Verifies:
//   1. frame-ancestors ('self', 'none', wildcards, ancestor chains, no fallback
//      to default-src, ignored in <meta>, report-only emission, ignores
//      upgrade-insecure-requests and block-all-mixed-content).
//   2. report-uri and report-to parsing (multiple targets, ignored in <meta>
//      for report-uri, first directive wins).
//   3. sandbox directive (bare sandbox sets has_sandbox(), allowance tokens
//      lowercased, ignored in <meta>).
//   4. 'unsafe-hashes' on script-src-attr / style-src-attr (hash alone blocked,
//      'unsafe-hashes' + matching SHA-256 allowed, wrong hash blocked,
//      'unsafe-inline' behavior, report-only violation emission).
//   5. format_violation_report_json() CSP3 {"csp-report":{...}} schema and
//      RFC 8259 JSON escaping.
//   6. HTTP 302 redirect CSP re-checking in ResourceLoader::load_for_page()
//      for connect-src and worker-src via a real loopback TCP server.
TEST(csp_frame_ancestors_reports_sandbox_and_redirects) {
    using namespace litebird;

    // 1. frame-ancestors directive (CSP3 §6.5).
    {
        ContentSecurityPolicy none_csp;
        none_csp.add_header("frame-ancestors 'none'");
        std::vector<CspViolation> v;
        assert(!none_csp.allows_frame_ancestor("https://app.example/", "https://app.example/", &v));
        assert(v.size() == 1);
        assert(v[0].effective_directive == "frame-ancestors");
        assert(v[0].disposition == "enforce");

        // No fallback to default-src.
        ContentSecurityPolicy default_only;
        default_only.add_header("default-src 'none'");
        assert(default_only.allows_frame_ancestor("https://parent.example/", "https://app.example/"));

        // Ignored in <meta> policies (CSP3 §4.2).
        ContentSecurityPolicy meta_fa;
        meta_fa.add_meta("frame-ancestors 'none'");
        assert(meta_fa.allows_frame_ancestor("https://parent.example/", "https://app.example/"));

        // 'self', host match, wildcard, and ancestor chain check.
        ContentSecurityPolicy self_and_cdn;
        self_and_cdn.add_header("frame-ancestors 'self' https://*.trusted.example");
        assert(self_and_cdn.allows_frame_ancestor("https://app.example/page", "https://app.example/frame"));
        assert(self_and_cdn.allows_frame_ancestor("https://sub.trusted.example/", "https://app.example/frame"));
        assert(!self_and_cdn.allows_frame_ancestor("https://evil.example/", "https://app.example/frame"));
        assert(!self_and_cdn.allows_frame_ancestors(
            {"https://app.example/", "https://evil.example/"}, "https://app.example/frame"));
        assert(self_and_cdn.allows_frame_ancestors(
            {"https://app.example/", "https://a.trusted.example/"}, "https://app.example/frame"));

        // Report-only emits violation with disposition="report" without blocking.
        ContentSecurityPolicy ro_fa;
        ro_fa.add_report_only_header("frame-ancestors 'self'");
        std::vector<CspViolation> ro_v;
        assert(ro_fa.allows_frame_ancestor("https://evil.example/", "https://app.example/", &ro_v));
        assert(ro_v.size() == 1);
        assert(ro_v[0].disposition == "report");
        assert(ro_v[0].effective_directive == "frame-ancestors");

        // Does not upgrade insecure requests or trigger block-all-mixed-content.
        ContentSecurityPolicy mixed_fa;
        mixed_fa.add_header("upgrade-insecure-requests; block-all-mixed-content; frame-ancestors http://parent.example");
        assert(mixed_fa.allows_frame_ancestor("http://parent.example/", "https://app.example/"));
    }

    // 2. report-uri and report-to parsing.
    {
        ContentSecurityPolicy rep;
        rep.add_header("default-src 'self'; report-uri /csp-a https://r.example/b; report-uri /ignored; report-to csp-grp main-grp");
        const auto uris = rep.report_uris();
        assert(uris.size() == 2);
        assert(uris[0] == "/csp-a");
        assert(uris[1] == "https://r.example/b");
        const auto groups = rep.report_to_groups();
        assert(groups.size() == 2);
        assert(groups[0] == "csp-grp");
        assert(groups[1] == "main-grp");

        ContentSecurityPolicy meta_rep;
        meta_rep.add_meta("report-uri /should-ignore");
        assert(meta_rep.report_uris().empty());
    }

    // 3. sandbox directive (CSP3 §6.6).
    {
        ContentSecurityPolicy bare_sb;
        bare_sb.add_header("sandbox");
        assert(bare_sb.has_sandbox());
        assert(bare_sb.sandbox_tokens().empty());

        ContentSecurityPolicy sb;
        sb.add_header("sandbox allow-scripts ALLOW-FORMS");
        assert(sb.has_sandbox());
        const auto tokens = sb.sandbox_tokens();
        assert(tokens.size() == 2);
        assert(tokens[0] == "allow-scripts");
        assert(tokens[1] == "allow-forms");

        ContentSecurityPolicy meta_sb;
        meta_sb.add_meta("sandbox allow-scripts");
        assert(!meta_sb.has_sandbox());
        assert(meta_sb.sandbox_tokens().empty());
    }

    // 4. 'unsafe-hashes' for inline attributes (CSP3 §6.7.2.3).
    {
        const std::string click_hash = "'sha256-2rvfFrggTCtyF5WOiTri1gDS8Boibj4Njn0e+VCBmDI='";
        const std::string style_hash = "'sha256-ZBTj5RHLnrF+IxdRZM2RuLfjTJQXNSi7fLQHr09onfY='";

        // Matching hash WITHOUT 'unsafe-hashes' must still be blocked for attributes.
        ContentSecurityPolicy no_uh;
        no_uh.add_header("script-src-attr " + click_hash + "; style-src-attr " + style_hash);
        assert(!no_uh.allows_inline_attr_content("script-src-attr", "return false;"));
        assert(!no_uh.allows_inline_attr_content("style-src-attr", "color: red;"));

        // Matching hash WITH 'unsafe-hashes' is allowed; mismatched content blocked.
        ContentSecurityPolicy with_uh;
        with_uh.add_header("script-src-attr 'unsafe-hashes' " + click_hash +
                           "; style-src-attr 'unsafe-hashes' " + style_hash);
        assert(with_uh.allows_inline_attr_content("script-src-attr", "return false;"));
        assert(!with_uh.allows_inline_attr_content("script-src-attr", "alert(1);"));
        assert(with_uh.allows_inline_attr_content("style-src-attr", "color: red;"));
        assert(!with_uh.allows_inline_attr_content("style-src-attr", "color: blue;"));

        // 'unsafe-inline' allows attributes only when no nonce/hash is present.
        ContentSecurityPolicy ui_only;
        ui_only.add_header("script-src-attr 'unsafe-inline'");
        assert(ui_only.allows_inline_attr_content("script-src-attr", "return true;"));

        ContentSecurityPolicy ui_with_hash;
        ui_with_hash.add_header("script-src-attr 'unsafe-inline' " + click_hash);
        assert(!ui_with_hash.allows_inline_attr_content("script-src-attr", "return true;"));

        // Report-only emits inline violation without blocking.
        ContentSecurityPolicy ro_attr;
        ro_attr.add_report_only_header("script-src-attr 'none'");
        std::vector<CspViolation> v;
        assert(ro_attr.allows_inline_attr_content("script-src-attr", "return false;", &v));
        assert(v.size() == 1);
        assert(v[0].blocked_uri == "inline");
        assert(v[0].disposition == "report");
    }

    // 5. format_violation_report_json() escaping and CSP3 schema.
    {
        CspViolation v;
        v.document_uri = "https://app.example/a\"b\\c\n";
        v.blocked_uri = "https://evil.example/\tx";
        v.violated_directive = "connect-src";
        v.effective_directive = "connect-src";
        v.original_policy = "connect-src 'self'";
        v.disposition = "enforce";
        const std::string json =
            ContentSecurityPolicy::format_violation_report_json(v, "https://ref.example/\x01", 200);
        assert(json.find("{\"csp-report\":{") == 0);
        assert(json.find("\"document-uri\":\"https://app.example/a\\\"b\\\\c\\n\"") != std::string::npos);
        assert(json.find("\"referrer\":\"https://ref.example/\\u0001\"") != std::string::npos);
        assert(json.find("\"blocked-uri\":\"https://evil.example/\\tx\"") != std::string::npos);
        assert(json.find("\"violated-directive\":\"connect-src\"") != std::string::npos);
        assert(json.find("\"effective-directive\":\"connect-src\"") != std::string::npos);
        assert(json.find("\"original-policy\":\"connect-src 'self'\"") != std::string::npos);
        assert(json.find("\"disposition\":\"enforce\"") != std::string::npos);
        assert(json.find("\"status-code\":200") != std::string::npos);
    }

    // 6. Redirect CSP re-check inside ResourceLoader::load_for_page().
    {
        auto start_listener = [](int& port_out) -> int {
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            assert(fd >= 0);
            int yes = 1;
            ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            addr.sin_port = 0;
            assert(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
            socklen_t len = sizeof(addr);
            assert(::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
            port_out = ntohs(addr.sin_port);
            assert(::listen(fd, 8) == 0);
            return fd;
        };

        auto serve_once = [](int listen_fd, const std::string& response) {
            int cfd = ::accept(listen_fd, nullptr, nullptr);
            if (cfd < 0) return;
            char buf[2048];
            (void)::recv(cfd, buf, sizeof(buf), 0);
            (void)::send(cfd, response.data(), response.size(), 0);
            ::close(cfd);
        };

        int p1 = 0, p2 = 0;
        int l1 = start_listener(p1);
        int l2 = start_listener(p2);
        const std::string origin1 = "http://127.0.0.1:" + std::to_string(p1);
        const std::string origin2 = "http://127.0.0.1:" + std::to_string(p2);
        const std::string redir_resp =
            "HTTP/1.1 302 Found\r\nLocation: " + origin2 + "/secret\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
        const std::string ok_resp =
            "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nAccess-Control-Allow-Origin: *\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";

        // 6a. connect-src blocks redirect to disallowed origin.
        {
            std::thread t1([&] { serve_once(l1, redir_resp); });
            auto csp = std::make_shared<ContentSecurityPolicy>();
            csp->add_header("connect-src " + origin1);
            ResourceRequestContext ctx;
            ctx.document_url = origin1 + "/";
            ctx.csp = csp;
            ctx.csp_directive = "connect-src";
            ResourceResponse resp = ResourceLoader::load_for_page(origin1 + "/start", ctx);
            t1.join();
            assert(!resp.network_ok);
            assert(resp.error_message.find("Refused redirect by Content-Security-Policy connect-src") !=
                   std::string::npos);
        }

        // 6b. worker-src blocks redirect to disallowed origin.
        {
            std::thread t1([&] { serve_once(l1, redir_resp); });
            auto csp = std::make_shared<ContentSecurityPolicy>();
            csp->add_header("worker-src " + origin1);
            ResourceRequestContext ctx;
            ctx.document_url = origin1 + "/";
            ctx.csp = csp;
            ctx.csp_directive = "worker-src";
            ResourceResponse resp = ResourceLoader::load_for_page(origin1 + "/w.js", ctx);
            t1.join();
            assert(!resp.network_ok);
            assert(resp.error_message.find("Refused redirect by Content-Security-Policy worker-src") !=
                   std::string::npos);
        }

        // 6c. connect-src allowing both origins follows the redirect to 200 OK.
        {
            std::thread t1([&] { serve_once(l1, redir_resp); });
            std::thread t2([&] { serve_once(l2, ok_resp); });
            auto csp = std::make_shared<ContentSecurityPolicy>();
            csp->add_header("connect-src " + origin1 + " " + origin2);
            ResourceRequestContext ctx;
            ctx.document_url = origin1 + "/";
            ctx.csp = csp;
            ctx.csp_directive = "connect-src";
            ResourceResponse resp = ResourceLoader::load_for_page(origin1 + "/start", ctx);
            t1.join();
            t2.join();
            assert(resp.network_ok);
            assert(resp.status_code == 200);
            assert(resp.body == "ok");
        }

        ::close(l1);
        ::close(l2);
    }
}
