// Phase 769, finding 769: page-initiated requests can answer an origin 401
// through the same isolated callback as navigations.
TEST(net_origin_auth_prompt_callback_applies_to_page_requests) {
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

    struct AuthServer {
        int listener{-1};
        uint16_t port{0};
        std::string accepted_authorization;
        std::string cors_origin;
        int expected_requests{0};
        std::thread worker;
        std::vector<std::string> requests;

        AuthServer(std::string accepted, std::string cors, int request_count)
            : accepted_authorization(std::move(accepted)), cors_origin(std::move(cors)),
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
                const bool authorized = !accepted_authorization.empty() &&
                    request.find("\r\nAuthorization: " + accepted_authorization) != std::string::npos;
                std::string response = authorized
                    ? "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n"
                    : "HTTP/1.1 401 Unauthorized\r\nWWW-Authenticate: Basic realm=\"vault\"\r\n"
                      "Content-Length: 0\r\nConnection: close\r\n";
                if (!cors_origin.empty()) {
                    response += "Access-Control-Allow-Origin: " + cors_origin + "\r\n"
                                "Access-Control-Allow-Credentials: true\r\n";
                }
                response += "\r\n";
                if (authorized) response += "ok";
                (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
                ::close(client);
            }
        }
    };

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    // An included cross-origin subresource gets a prompt for the challenged
    // server's origin, not for its document's origin. Authorization appears
    // only on the retry, and the result stays in the origin credential store.
    {
        constexpr const char* document_origin = "http://document-auth-769.test";
        AuthServer server("Basic dXNlcjpwYXNz", document_origin, 2);
        ResourceRequestContext context;
        context.document_url = std::string(document_origin) + "/page";
        context.include_credentials = true;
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
        const ResourceResponse response = ResourceLoader::load_for_page(
            server.origin() + "/image", context);
        if (server.worker.joinable()) server.worker.join();
        assert(response.network_ok);
        assert(response.status_code == 200);
        assert(response.body == "ok");
        assert(callback_calls == 1);
        assert(server.requests.size() == 2);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(server.requests[1].find("\r\nAuthorization: Basic dXNlcjpwYXNz") != std::string::npos);
        assert(ResourceLoader::has_credentials(server.origin(), "vault"));
    }

    // A stored origin credential is tried before the callback on a page load.
    {
        ResourceLoader::clear_http_cache();
        AuthServer server("Basic dTpw", "", 2);
        ResourceLoader::clear_auth_credentials();
        ResourceLoader::set_auth_credentials(server.origin(), "vault", "u", "p");
        ResourceRequestContext context;
        context.document_url = server.origin() + "/page";
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++callback_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_for_page(
            server.origin() + "/saved", context);
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 200);
        assert(callback_calls == 0);
        assert(server.requests.size() == 2);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(server.requests[1].find("\r\nAuthorization: Basic dTpw") != std::string::npos);
    }

    // Fetch credentials: "omit" prevents both the stored-credential retry and
    // the embedder prompt, even for a same-origin page subresource.
    {
        ResourceLoader::clear_auth_credentials();
        ResourceLoader::clear_http_cache();
        AuthServer server("", "", 1);
        ResourceRequestContext context;
        context.document_url = server.origin() + "/page";
        context.omit_credentials = true;
        int callback_calls = 0;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>&,
                std::string&, std::string&, std::string&) {
                ++callback_calls;
                return false;
            });
        const ResourceResponse response = ResourceLoader::load_for_page(
            server.origin() + "/omit", context);
        if (server.worker.joinable()) server.worker.join();
        assert(response.status_code == 401);
        assert(callback_calls == 0);
        assert(server.requests.size() == 1);
        assert(server.requests[0].find("\r\nAuthorization:") == std::string::npos);
        assert(ResourceLoader::auth_credential_count() == 0);
    }

    ResourceLoader::set_auth_prompt_callback({});
    ResourceLoader::clear_auth_credentials();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
