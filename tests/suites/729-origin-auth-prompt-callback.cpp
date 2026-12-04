// Phase 729, finding 729: an embedder can answer an origin 401 without
// confusing it with a proxy 407 or sending credentials before a challenge.
TEST(net_origin_auth_prompt_callback_is_optional_and_scoped) {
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
        }
        ~ScopedProxyEnvironment() {
            for (const Saved& item : saved) {
                if (item.existed) ::setenv(item.name.c_str(), item.value.c_str(), 1);
                else ::unsetenv(item.name.c_str());
            }
        }
        void set(const char* name, const std::string& value) {
            ::setenv(name, value.c_str(), 1);
        }
    } proxy_environment;
    proxy_environment.set("NO_PROXY", "*");
    proxy_environment.set("no_proxy", "*");

    struct AuthServer {
        int listener{-1};
        uint16_t port{0};
        std::string challenge;
        std::string accepted_authorization;
        bool proxy{false};
        int expected_requests{0};
        std::thread worker;
        std::vector<std::string> requests;

        AuthServer(std::string challenge_value, std::string accepted, int request_count,
                   bool is_proxy = false)
            : challenge(std::move(challenge_value)),
              accepted_authorization(std::move(accepted)), proxy(is_proxy),
              expected_requests(request_count) {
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

        ~AuthServer() {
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
                requests.push_back(request);
                const std::string auth_header = proxy ? "Proxy-Authorization: " : "Authorization: ";
                const bool authorized = !accepted_authorization.empty() &&
                    request.find("\r\n" + auth_header + accepted_authorization) != std::string::npos;
                std::string response;
                if (authorized) {
                    response = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
                } else if (proxy) {
                    response = "HTTP/1.1 407 Proxy Authentication Required\r\n"
                               "Proxy-Authenticate: " + challenge + "\r\n"
                               "Content-Length: 0\r\nConnection: close\r\n\r\n";
                } else {
                    response = "HTTP/1.1 401 Unauthorized\r\n"
                               "WWW-Authenticate: " + challenge + "\r\n"
                               "Content-Length: 0\r\nConnection: close\r\n\r\n";
                }
                (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
                ::close(client);
            }
        }
    };

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    // Without a registered host hook the original fail-closed 401 behavior
    // remains, with one anonymous request and no credential stored.
    {
        AuthServer server("Basic realm=\"no-hook\"", "", 1);
        const ResourceResponse response = ResourceLoader::load_http(server.origin() + "/no-hook");
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 401);
        assert(server.requests.size() == 1);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(ResourceLoader::auth_credential_count() == 0);
    }

    // With no stored pair, the host receives only origin + supported scheme and
    // realm metadata. It selects an offered realm; the request is retried only
    // after an actual 401, and the resulting credential is stored in that realm.
    {
        AuthServer server("Basic realm=\"vault\"", "Basic dXNlcjpwYXNz", 2);
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string& origin, const std::vector<HttpAuthChallengeInfo>& challenges,
                std::string& realm, std::string& username, std::string& password) {
                ++callback_calls;
                assert(origin == server.origin());
                assert(challenges.size() == 1);
                assert(challenges[0].scheme == "Basic");
                assert(challenges[0].realm == "vault");
                realm = "vault";
                username = "user";
                password = "pass";
                return true;
            });
        const ResourceResponse response = ResourceLoader::load_http(server.origin() + "/protected");
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 200);
        assert(response.body == "ok");
        assert(callback_calls == 1);
        assert(server.requests.size() == 2);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(server.requests[1].find("\r\nAuthorization: Basic dXNlcjpwYXNz") != std::string::npos);
        assert(ResourceLoader::has_credentials(server.origin(), "vault"));
    }

    // A stored credential is preferred and never needlessly exposed to the
    // prompt callback.
    {
        ResourceLoader::clear_auth_credentials();
        AuthServer server("Basic realm=\"saved\"", "Basic dTpw", 2);
        ResourceLoader::set_auth_credentials(server.origin(), "saved", "u", "p");
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++callback_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_http(server.origin() + "/saved");
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 200);
        assert(callback_calls == 0);
        assert(server.requests.size() == 2);
        assert(server.requests[1].find("\r\nAuthorization: Basic dTpw") != std::string::npos);
    }

    // Cancellation, callback exceptions, unoffered realms and unsafe output do
    // not produce a retry or leave a credential behind.
    for (int callback_case = 0; callback_case < 4; ++callback_case) {
        ResourceLoader::clear_auth_credentials();
        AuthServer server("Basic realm=\"cancel\"", "", 1);
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string& realm, std::string& username, std::string& password) {
                ++callback_calls;
                if (callback_case == 3) throw 1;
                realm = callback_case == 2 ? "not-offered" : "cancel";
                username = callback_case == 1 ? "bad\r\nAuthorization: injected" : "user";
                password = "pass";
                return callback_case != 0;
            });
        const ResourceResponse response = ResourceLoader::load_http(server.origin() + "/cancel");
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 401);
        assert(callback_calls == 1);
        assert(server.requests.size() == 1);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(ResourceLoader::auth_credential_count() == 0);
    }

    // A proxy 407 is reported in the proxy space and must never invoke the
    // origin callback or retry with an Authorization header.
    {
        ResourceLoader::clear_auth_credentials();
        ResourceLoader::clear_proxy_credentials();
        AuthServer server("Basic realm=\"gateway\"", "", 1, true);
        proxy_environment.set("NO_PROXY", "");
        proxy_environment.set("no_proxy", "");
        proxy_environment.set("HTTP_PROXY", "http://127.0.0.1:" + std::to_string(server.port));
        proxy_environment.set("http_proxy", "");
        proxy_environment.set("ALL_PROXY", "");
        proxy_environment.set("all_proxy", "");
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++callback_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_http("http://origin.invalid/proxy-check");
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 407);
        assert(response.proxy_auth_schemes.size() == 1);
        assert(response.proxy_auth_realm == "gateway");
        assert(callback_calls == 0);
        assert(server.requests.size() == 1);
        assert(server.requests[0].find("Proxy-Authorization:") == std::string::npos);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
    }

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_proxy_credentials();
    ResourceLoader::clear_http_connection_pool();
}
