// Phase 878, finding 878: fetch() and XMLHttpRequest send a Referer worked out
// by the Referrer Policy (§8.1, §8.4), and each redirect hop works it out again.
//
// Before this, nothing sent a Referer: a request from a page to another origin
// carried no referrer at all, and a redirect carried none either. The default
// policy is strict-origin-when-cross-origin: the full stripped document URL for
// a same-origin request, its origin for a cross-origin one, nothing for an
// https-to-http downgrade.
//
// The oracle is the specification's table, not Node: Node's fetch() ignores
// `referrerPolicy: "no-referrer"` and sends the origin anyway, so it cannot
// grade this (checked, and recorded in the finding).
TEST(a_request_carries_a_referer_per_the_referrer_policy) {
    using namespace litebird;

    // ---- the policy table, with no network -------------------------------
    struct Case {
        const char* referrer;
        const char* request;
        const char* policy;
        const char* expected;
    };
    const Case table[] = {
        // default policy: same origin is the full URL, stripped; cross origin is the origin
        {"http://a.test:8080/p/x?q=1#f", "http://a.test:8080/y", "", "http://a.test:8080/p/x?q=1"},
        {"http://a.test:8080/p/x?q=1#f", "http://b.test/y", "", "http://a.test:8080/"},
        {"https://a.test/p", "http://a.test/y", "", ""},             // downgrade
        {"https://a.test/p", "https://b.test/y", "", "https://a.test/"},
        {"https://u:pw@a.test/p?q", "https://a.test/y", "", "https://a.test/p?q"}, // userinfo stripped
        // every named policy
        {"http://a.test/p", "http://b.test/", "no-referrer", ""},
        {"http://a.test/p?q", "http://b.test/", "origin", "http://a.test/"},
        {"https://a.test/p", "http://b.test/", "origin-when-cross-origin", "https://a.test/"},
        {"http://a.test/p", "http://b.test/", "origin-when-cross-origin", "http://a.test/"},
        {"http://a.test/p", "http://a.test/y", "origin-when-cross-origin", "http://a.test/p"},
        {"https://a.test/p", "http://a.test/y", "no-referrer-when-downgrade", ""},
        {"http://a.test/p", "https://a.test/y", "no-referrer-when-downgrade", "http://a.test/p"},
        {"https://a.test/p", "https://b.test/y", "no-referrer-when-downgrade", "https://a.test/p"},
        {"https://a.test/p", "http://a.test/y", "same-origin", ""},  // scheme differs: not same origin
        {"http://a.test/p", "http://a.test/y", "same-origin", "http://a.test/p"},
        {"http://a.test/p", "http://b.test/y", "same-origin", ""},
        {"https://a.test/p", "https://a.test/y", "strict-origin", "https://a.test/"},
        {"https://a.test/p", "http://a.test/y", "strict-origin", ""},
        {"http://a.test/p", "http://b.test/y", "strict-origin", "http://a.test/"},
        {"https://a.test/p", "http://a.test/y", "unsafe-url", "https://a.test/p"},
        // no referrer is sent from a document that is not http(s)
        {"file:///etc/x", "http://a.test/", "", ""},
        {"about:blank", "http://a.test/", "unsafe-url", ""},
    };
    for (const Case& c : table) {
        const std::string got = ResourceLoader::referrer_for_request(c.referrer, c.request, c.policy);
        if (got != c.expected) {
            std::fprintf(stderr, "referrer %s -> %s under '%s': got '%s', want '%s'\n",
                         c.referrer, c.request, c.policy, got.c_str(), c.expected);
        }
        assert(got == c.expected);
    }

    // ---- on the wire ------------------------------------------------------
    struct ScopedProxyEnvironment {
        struct Saved {
            std::string name;
            bool existed{false};
            std::string value;
        };
        std::vector<Saved> saved;
        ScopedProxyEnvironment() {
            for (const char* name : {"HTTP_PROXY", "http_proxy", "HTTPS_PROXY", "https_proxy",
                                     "ALL_PROXY", "all_proxy", "NO_PROXY", "no_proxy"}) {
                const char* value = std::getenv(name);
                saved.push_back({name, value != nullptr, value ? value : ""});
                ::setenv(name, "", 1);
            }
            ::setenv("NO_PROXY", "*", 1);
            ::setenv("no_proxy", "*", 1);
        }
        ~ScopedProxyEnvironment() {
            for (const Saved& item : saved) {
                if (item.existed) ::setenv(item.name.c_str(), item.value.c_str(), 1);
                else ::unsetenv(item.name.c_str());
            }
        }
    } proxy_environment;

    // A loopback server that answers /r with a redirect to `redirect_to` and
    // every other path with 200, and records each request's Referer header.
    struct RefererServer {
        int listener{-1};
        uint16_t port{0};
        std::string redirect_to;
        int expected_requests{0};
        std::thread worker;
        std::vector<std::string> referers;   // "-" when the request had none

        RefererServer(std::string redirect, int request_count)
            : redirect_to(std::move(redirect)), expected_requests(request_count) {
            listener = ::socket(AF_INET, SOCK_STREAM, 0);
            assert(listener >= 0);
            int reuse = 1;
            assert(::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == 0);
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            address.sin_port = 0;
            assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
            assert(::listen(listener, request_count) == 0);
            socklen_t address_size = sizeof(address);
            assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &address_size) == 0);
            port = ntohs(address.sin_port);
            worker = std::thread([this] { serve(); });
        }
        ~RefererServer() {
            if (worker.joinable()) worker.join();
            if (listener >= 0) ::close(listener);
        }
        std::string origin() const { return "http://127.0.0.1:" + std::to_string(port); }

        void serve() {
            for (int i = 0; i < expected_requests; ++i) {
                pollfd waiting{listener, POLLIN, 0};
                if (::poll(&waiting, 1, 3000) <= 0) return;
                const int client = ::accept(listener, nullptr, nullptr);
                if (client < 0) return;
                timeval deadline{2, 0};
                (void)::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &deadline, sizeof(deadline));
                std::string request;
                char buffer[1024];
                while (request.size() < 32768 && request.find("\r\n\r\n") == std::string::npos) {
                    const ssize_t count = ::recv(client, buffer, sizeof(buffer), 0);
                    if (count <= 0) break;
                    request.append(buffer, static_cast<std::size_t>(count));
                }
                std::string referer = "-";
                const std::string key = "\r\nReferer: ";
                const std::size_t at = request.find(key);
                if (at != std::string::npos) {
                    const std::size_t end = request.find("\r\n", at + 2);
                    referer = request.substr(at + key.size(), end - at - key.size());
                }
                referers.push_back(referer);
                std::string response;
                if (request.rfind("GET /r ", 0) == 0 && !redirect_to.empty()) {
                    response = "HTTP/1.1 302 Found\r\nLocation: " + redirect_to +
                               "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
                } else {
                    response = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
                }
                (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
                ::close(client);
            }
        }
    };

    auto context_for = [](const std::string& document, const std::string& policy) {
        ResourceRequestContext context;
        context.document_url = document;
        context.base_url = document;
        context.mode = RequestMode::NoCors;
        context.allow_local_files = false;
        context.send_referrer = true;
        context.referrer_url = document;
        context.referrer_policy = policy;
        return context;
    };

    // Same origin, default policy: the full stripped document URL.
    {
        RefererServer server("", 1);
        const std::string document = server.origin() + "/page?q=1#frag";
        (void)ResourceLoader::load_for_page(server.origin() + "/x", context_for(document, ""));
        server.worker.join();
        assert(server.referers.size() == 1);
        assert(server.referers[0] == server.origin() + "/page?q=1");
    }

    // Cross origin by host (the document is never contacted, so 127.0.0.2 is
    // only a name here): the origin of the document, with a trailing slash.
    {
        RefererServer server("", 1);
        const std::string document = "http://127.0.0.2:" + std::to_string(server.port) + "/page?q=1#frag";
        (void)ResourceLoader::load_for_page(server.origin() + "/x", context_for(document, ""));
        server.worker.join();
        assert(server.referers.size() == 1);
        assert(server.referers[0] == "http://127.0.0.2:" + std::to_string(server.port) + "/");
    }

    // The request's own policy wins: no-referrer sends no header at all.
    {
        RefererServer server("", 1);
        const std::string document = "http://127.0.0.2:" + std::to_string(server.port) + "/page";
        (void)ResourceLoader::load_for_page(server.origin() + "/x", context_for(document, "no-referrer"));
        server.worker.join();
        assert(server.referers.size() == 1);
        assert(server.referers[0] == "-");
    }

    // Page loads that are not fetch() or XMLHttpRequest send no Referer.
    {
        RefererServer server("", 1);
        ResourceRequestContext context = context_for(server.origin() + "/page", "");
        context.send_referrer = false;
        (void)ResourceLoader::load_for_page(server.origin() + "/x", context);
        server.worker.join();
        assert(server.referers.size() == 1);
        assert(server.referers[0] == "-");
    }

    // A redirect to another origin is a new hop: the second hop carries the
    // origin of the document, not the first hop's full URL.
    {
        RefererServer target("", 1);
        RefererServer redirector(target.origin() + "/x", 1);
        const std::string document = redirector.origin() + "/page?q=1#frag";
        const ResourceResponse resp = ResourceLoader::load_for_page(
            redirector.origin() + "/r", context_for(document, ""));
        redirector.worker.join();
        target.worker.join();
        assert(resp.status_code == 200);
        assert(redirector.referers.size() == 1 && target.referers.size() == 1);
        assert(redirector.referers[0] == redirector.origin() + "/page?q=1");
        assert(target.referers[0] == redirector.origin() + "/");
    }

    // ---- a script names its Request's referrer, and another origin is refused --
    // Fetch §5.4 step 20: a referrer whose origin is not the environment's is
    // replaced by "client", so the request carries the page's own URL and not
    // a forged Referer. The page here is https://example.test/ (TestPage).
    {
        TestPage page;
        const std::string out = page.js.eval(R"JS(
            [
                new Request('https://example.test/x', { referrer: 'https://other.test/a' }).referrer,
                new Request('https://example.test/x', { referrer: 'https://example.test/p?q' }).referrer,
                new Request('https://example.test/x', { referrer: 'http://example.test/a' }).referrer,
                new Request('https://example.test/x', { referrer: '' }).referrer === '',
                new Request('https://example.test/x', { referrer: 'about:client' }).referrer
            ].join('|')
        )JS").to_string();
        assert(out == "about:client|https://example.test/p?q|about:client|true|about:client");
    }
}
