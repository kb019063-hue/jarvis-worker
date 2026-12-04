// Phase 760, finding 760: a proxy 407 can ask its own embedder callback for
// credentials, without exposing origin authentication's prompt or credential store.
TEST(net_proxy_auth_prompt_callback_is_optional_and_proxy_scoped) {
    using namespace litebird;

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

    struct AuthProxy {
        int listener{-1};
        uint16_t port{0};
        std::string challenge;
        std::string accepted_authorization;
        int expected_requests{0};
        bool origin_challenge{false};
        std::thread worker;
        std::vector<std::string> requests;

        AuthProxy(std::string challenge_value, std::string accepted, int request_count,
                  bool challenge_origin = false)
            : challenge(std::move(challenge_value)),
              accepted_authorization(std::move(accepted)), expected_requests(request_count),
              origin_challenge(challenge_origin) {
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

        ~AuthProxy() {
            if (worker.joinable()) worker.join();
            if (listener >= 0) ::close(listener);
        }

        std::string authority() const { return "127.0.0.1:" + std::to_string(port); }
        std::string url() const { return "http://" + authority() + "/resource"; }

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
                requests.push_back(request);
                const std::string auth_header = origin_challenge
                    ? "Authorization: " : "Proxy-Authorization: ";
                const bool authorized = !accepted_authorization.empty() &&
                    request.find("\r\n" + auth_header + accepted_authorization) != std::string::npos;
                const std::string response = authorized
                    ? "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok"
                    : origin_challenge
                        ? "HTTP/1.1 401 Unauthorized\r\n"
                          "WWW-Authenticate: " + challenge + "\r\n"
                          "Content-Length: 0\r\nConnection: close\r\n\r\n"
                        : "HTTP/1.1 407 Proxy Authentication Required\r\n"
                          "Proxy-Authenticate: " + challenge + "\r\n"
                          "Content-Length: 0\r\nConnection: close\r\n\r\n";
                (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
                ::close(client);
            }
        }
    };

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::set_proxy_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_proxy_credentials();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    int origin_prompt_calls = 0;
    ResourceLoader::set_auth_prompt_callback(
        [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
            std::string&, std::string&, std::string&) {
            ++origin_prompt_calls;
            return true;
        });

    // Without a proxy hook, a 407 remains fail-closed. An origin callback is
    // never given the proxy's challenge, even when the realm names match.
    {
        AuthProxy proxy("Basic realm=\"gateway\"", "", 1);
        ResourceLoader::set_auth_credentials("http://" + proxy.authority(), "gateway",
                                             "origin-user", "origin-pass");
        const ResourceResponse response = ResourceLoader::load_http(proxy.url());
        if (proxy.worker.joinable()) proxy.worker.join();
        assert(response.status_code == 407);
        assert(proxy.requests.size() == 1);
        assert(proxy.requests[0].find("\r\nProxy-Authorization:") == std::string::npos);
        assert(proxy.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(origin_prompt_calls == 0);
        assert(ResourceLoader::has_credentials("http://" + proxy.authority(), "gateway"));
        assert(ResourceLoader::proxy_credential_count() == 0);
    }

    // An origin 401 reaches only the origin hook, never the proxy hook.
    {
        int proxy_prompt_calls = 0;
        ResourceLoader::set_proxy_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++proxy_prompt_calls;
                return false;
            });
        AuthProxy origin("Basic realm=\"origin\"", "", 1, true);
        const ResourceResponse response = ResourceLoader::load_http(origin.url());
        if (origin.worker.joinable()) origin.worker.join();
        assert(response.status_code == 401);
        assert(proxy_prompt_calls == 0);
        assert(origin_prompt_calls == 1);
        assert(origin.requests.size() == 1);
        assert(origin.requests[0].find("\r\nAuthorization:") == std::string::npos);
    }

    // The proxy hook sees only the authority and supported Proxy-Authenticate
    // choices, then its credentials are used for a challenge-triggered retry.
    {
        AuthProxy proxy("Basic realm=\"gateway\"", "Basic QWxhZGRpbjpvcGVuIHNlc2FtZQ==", 2);
        bool saw_proxy_challenge = false;
        ResourceLoader::set_proxy_auth_prompt_callback(
            [&](const std::string& authority, const std::vector<HttpAuthChallengeInfo>& choices,
                std::string& realm, std::string& username, std::string& password) {
                saw_proxy_challenge = authority == proxy.authority() && choices.size() == 1 &&
                    choices[0].scheme == "Basic" && choices[0].realm == "gateway";
                realm = "gateway";
                username = "Aladdin";
                password = "open sesame";
                return true;
            });
        const ResourceResponse response = ResourceLoader::load_http(proxy.url());
        if (proxy.worker.joinable()) proxy.worker.join();
        assert(response.status_code == 200);
        assert(response.body == "ok");
        assert(saw_proxy_challenge);
        assert(proxy.requests.size() == 2);
        assert(proxy.requests[0].find("\r\nProxy-Authorization:") == std::string::npos);
        assert(proxy.requests[1].find("\r\nProxy-Authorization: Basic QWxhZGRpbjpvcGVuIHNlc2FtZQ==") != std::string::npos);
        assert(proxy.requests[1].find("\r\nAuthorization:") == std::string::npos);
        assert(origin_prompt_calls == 1);
        assert(ResourceLoader::has_proxy_credentials(proxy.authority(), "gateway"));
        assert(ResourceLoader::proxy_credential_count() == 1);
    }

    // Stored proxy credentials keep precedence and do not invoke the hook.
    {
        ResourceLoader::clear_proxy_credentials();
        AuthProxy proxy("Basic realm=\"gateway\"", "Basic QWxhZGRpbjpvcGVuIHNlc2FtZQ==", 2);
        ResourceLoader::set_proxy_credentials(proxy.authority(), "gateway", "Aladdin", "open sesame");
        int prompt_calls = 0;
        ResourceLoader::set_proxy_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++prompt_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_http(proxy.url());
        if (proxy.worker.joinable()) proxy.worker.join();
        assert(response.status_code == 200);
        assert(prompt_calls == 0);
        assert(proxy.requests.size() == 2);
    }

    // Cancellation, an unoffered realm, and a throwing callback all leave a
    // single anonymous attempt and do not persist unusable credentials.
    for (int mode = 0; mode < 4; ++mode) {
        ResourceLoader::clear_proxy_credentials();
        AuthProxy proxy("Basic realm=\"gateway\"", "", 1);
        ResourceLoader::set_proxy_auth_prompt_callback(
            [mode](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                   std::string& realm, std::string& username, std::string& password) {
                if (mode == 0) return false;
                realm = mode == 1 ? "not-offered" : "gateway";
                username = "user";
                password = mode == 3 ? "bad\r\nInjected: yes" : "pass";
                if (mode == 2) throw std::runtime_error("prompt failed");
                return true;
            });
        const ResourceResponse response = ResourceLoader::load_http(proxy.url());
        if (proxy.worker.joinable()) proxy.worker.join();
        assert(response.status_code == 407);
        assert(proxy.requests.size() == 1);
        assert(proxy.requests[0].find("\r\nProxy-Authorization:") == std::string::npos);
        assert(ResourceLoader::proxy_credential_count() == 0);
    }

    // A challenge with no supported mechanism is not exposed to the callback.
    {
        ResourceLoader::clear_proxy_credentials();
        AuthProxy proxy("Bearer realm=\"gateway\"", "", 1);
        int prompt_calls = 0;
        ResourceLoader::set_proxy_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++prompt_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_http(proxy.url());
        if (proxy.worker.joinable()) proxy.worker.join();
        assert(response.status_code == 407);
        assert(prompt_calls == 0);
        assert(proxy.requests.size() == 1);
    }

    // HTTPS and WebSocket CONNECT users call the same proxy resolver: its
    // callback can answer Digest without touching the origin callback/store.
    {
        ResourceLoader::clear_proxy_credentials();
        const std::string authority = "proxy.example:8080";
        ResourceLoader::set_proxy_auth_prompt_callback(
            [&](const std::string& proxy_authority, const std::vector<HttpAuthChallengeInfo>& choices,
                std::string& realm, std::string& username, std::string& password) {
                assert(proxy_authority == authority);
                assert(choices.size() == 1);
                assert(choices[0].scheme == "Digest" && choices[0].realm == "tunnel");
                realm = "tunnel";
                username = "tunnel-user";
                password = "tunnel-pass";
                return true;
            });
        const std::vector<std::pair<std::string, std::string>> headers{
            {"proxy-authenticate", "Digest realm=\"tunnel\", nonce=\"nonce\", algorithm=SHA-256, qop=\"auth\""}
        };
        std::string attempted_realm;
        std::string attempted_scheme;
        std::string matched_authority;
        std::string authorization;
        assert(ResourceLoader::resolve_proxy_connect_407(
            authority, "origin.example:443", headers, 0, attempted_realm,
            attempted_scheme, matched_authority, authorization));
        assert(attempted_realm == "tunnel");
        assert(attempted_scheme == "Digest");
        assert(matched_authority == authority);
        assert(authorization.rfind("Digest ", 0) == 0);
        assert(ResourceLoader::has_proxy_credentials(authority, "tunnel"));
        assert(origin_prompt_calls == 1);
    }

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::set_proxy_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_proxy_credentials();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
