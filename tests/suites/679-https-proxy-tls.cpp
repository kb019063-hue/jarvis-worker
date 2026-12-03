// Phase 679, finding 679: verify both TLS hops through an HTTPS proxy.
TEST(https_proxy_connects_an_independently_verified_tls_tunnel) {
    using namespace litebird;

    struct EnvGuard {
        std::vector<std::pair<std::string, std::string>> prior;
        std::vector<std::string> absent;
        EnvGuard() {
            for (const char* key : {"HTTP_PROXY", "http_proxy", "HTTPS_PROXY", "https_proxy",
                                    "ALL_PROXY", "all_proxy", "NO_PROXY", "no_proxy"}) {
                if (const char* value = std::getenv(key)) prior.emplace_back(key, value);
                else absent.emplace_back(key);
                ::unsetenv(key);
            }
        }
        ~EnvGuard() {
            for (const auto& [key, value] : prior) ::setenv(key.c_str(), value.c_str(), 1);
            for (const auto& key : absent) ::unsetenv(key.c_str());
        }
    } env_guard;
    struct StateGuard {
        ~StateGuard() {
            ResourceLoader::clear_http_connection_pool();
            ResourceLoader::clear_http_cache();
            ResourceLoader::clear_proxy_credentials();
            ResourceLoader::set_ca_bundle_for_testing("");
        }
    } state_guard;

    void* ssl_lib = ::dlopen("libssl.so.3", RTLD_LAZY | RTLD_LOCAL);
    assert(ssl_lib != nullptr);
    auto load_sym = [&](auto& fn, const char* name) {
        void* symbol = ::dlsym(ssl_lib, name);
        assert(symbol != nullptr);
        std::memcpy(&fn, &symbol, sizeof(symbol));
    };
    const void* (*server_method)() = nullptr;
    void* (*ctx_new)(const void*) = nullptr;
    void (*ctx_free)(void*) = nullptr;
    int (*ctx_use_cert)(void*, const char*, int) = nullptr;
    int (*ctx_use_key)(void*, const char*, int) = nullptr;
    void* (*ssl_new)(void*) = nullptr;
    void (*ssl_free)(void*) = nullptr;
    int (*ssl_set_fd)(void*, int) = nullptr;
    int (*ssl_accept)(void*) = nullptr;
    int (*ssl_read)(void*, void*, int) = nullptr;
    int (*ssl_write)(void*, const void*, int) = nullptr;
    int (*ssl_shutdown)(void*) = nullptr;
    load_sym(server_method, "TLS_server_method");
    load_sym(ctx_new, "SSL_CTX_new");
    load_sym(ctx_free, "SSL_CTX_free");
    load_sym(ctx_use_cert, "SSL_CTX_use_certificate_file");
    load_sym(ctx_use_key, "SSL_CTX_use_PrivateKey_file");
    load_sym(ssl_new, "SSL_new");
    load_sym(ssl_free, "SSL_free");
    load_sym(ssl_set_fd, "SSL_set_fd");
    load_sym(ssl_accept, "SSL_accept");
    load_sym(ssl_read, "SSL_read");
    load_sym(ssl_write, "SSL_write");
    load_sym(ssl_shutdown, "SSL_shutdown");

    namespace fs = std::filesystem;
    const fs::path cert_dir = fs::temp_directory_path() /
        ("litebird_phase679_https_proxy_" + std::to_string(::getpid()));
    fs::remove_all(cert_dir);
    fs::create_directories(cert_dir);
    const fs::path proxy_key = cert_dir / "proxy.key";
    const fs::path proxy_cert = cert_dir / "proxy.crt";
    const fs::path origin_key = cert_dir / "origin.key";
    const fs::path origin_cert = cert_dir / "origin.crt";
    const fs::path ca_bundle = cert_dir / "trusted-ca.pem";
    auto make_cert = [&](const fs::path& key, const fs::path& cert,
                         std::string_view common_name, std::string_view san) {
        const std::string command =
            "openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
            "-keyout \"" + key.string() + "\" -out \"" + cert.string() + "\" "
            "-days 2 -subj \"/CN=" + std::string(common_name) + "\" "
            "-addext \"subjectAltName=DNS:" + std::string(san) + "\" >/dev/null 2>&1";
        assert(std::system(command.c_str()) == 0);
    };
    make_cert(proxy_key, proxy_cert, "localhost", "localhost");
    make_cert(origin_key, origin_cert, "origin.test", "origin.test");
    const std::string bundle_command = "cat \"" + proxy_cert.string() + "\" \"" +
        origin_cert.string() + "\" > \"" + ca_bundle.string() + "\"";
    assert(std::system(bundle_command.c_str()) == 0);
    ResourceLoader::set_ca_bundle_for_testing(ca_bundle.string());

    void* server_ctx = ctx_new(server_method());
    void* origin_ctx = ctx_new(server_method());
    assert(server_ctx != nullptr && origin_ctx != nullptr);
    assert(ctx_use_cert(server_ctx, proxy_cert.string().c_str(), 1) == 1);
    assert(ctx_use_key(server_ctx, proxy_key.string().c_str(), 1) == 1);
    assert(ctx_use_cert(origin_ctx, origin_cert.string().c_str(), 1) == 1);
    assert(ctx_use_key(origin_ctx, origin_key.string().c_str(), 1) == 1);

    auto make_listener = [](uint16_t& port_out) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(fd >= 0);
        int yes = 1;
        (void)::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        assert(::bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
        assert(::listen(fd, 4) == 0);
        socklen_t size = sizeof(address);
        assert(::getsockname(fd, reinterpret_cast<sockaddr*>(&address), &size) == 0);
        port_out = ntohs(address.sin_port);
        return fd;
    };
    auto read_tls_head = [&](void* ssl, std::string& out) {
        out.clear();
        while (out.size() < 32768) {
            char byte = 0;
            const int count = ssl_read(ssl, &byte, 1);
            if (count != 1) return false;
            out.push_back(byte);
            if (out.size() >= 4 && out.compare(out.size() - 4, 4, "\r\n\r\n") == 0) return true;
        }
        return false;
    };
    auto write_tls = [&](void* ssl, std::string_view bytes) {
        std::size_t sent = 0;
        while (sent < bytes.size()) {
            const int count = ssl_write(ssl, bytes.data() + sent,
                                        static_cast<int>(bytes.size() - sent));
            if (count <= 0) return false;
            sent += static_cast<std::size_t>(count);
        }
        return true;
    };

    uint16_t origin_port = 0;
    uint16_t proxy_port = 0;
    uint16_t http_proxy_port = 0;
    const int origin_listener = make_listener(origin_port);
    const int proxy_listener = make_listener(proxy_port);
    const int http_proxy_listener = make_listener(http_proxy_port);
    std::atomic<bool> origin_saw_request{false};
    std::atomic<bool> origin_saw_proxy_authorization{false};
    std::atomic<bool> proxy_saw_connect{false};
    std::atomic<bool> http_proxy_saw_absolute_request{false};

    std::thread origin([&]() {
        pollfd ready{origin_listener, POLLIN, 0};
        if (::poll(&ready, 1, 7000) <= 0) return;
        const int fd = ::accept(origin_listener, nullptr, nullptr);
        if (fd < 0) return;
        timeval timeout{3, 0};
        (void)::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        void* ssl = ssl_new(origin_ctx);
        assert(ssl != nullptr);
        assert(ssl_set_fd(ssl, fd) == 1);
        if (ssl_accept(ssl) != 1) {
            ssl_free(ssl);
            ::close(fd);
            return;
        }
        std::string request;
        if (read_tls_head(ssl, request)) {
            origin_saw_request.store(request.rfind("GET /nested HTTP/1.1\r\n", 0) == 0);
            std::string lower_request = request;
            std::transform(lower_request.begin(), lower_request.end(), lower_request.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
            origin_saw_proxy_authorization.store(
                lower_request.find("proxy-authorization:") != std::string::npos);
            const std::string response =
                "HTTP/1.1 200 OK\r\nContent-Length: 13\r\nConnection: close\r\n\r\nnested TLS ok";
            (void)write_tls(ssl, response);
        }
        (void)ssl_shutdown(ssl);
        ssl_free(ssl);
        ::close(fd);
    });

    std::thread proxy([&]() {
        pollfd ready{proxy_listener, POLLIN, 0};
        if (::poll(&ready, 1, 7000) <= 0) return;
        const int client_fd = ::accept(proxy_listener, nullptr, nullptr);
        if (client_fd < 0) return;
        timeval timeout{3, 0};
        (void)::setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        void* ssl = ssl_new(server_ctx);
        assert(ssl != nullptr);
        assert(ssl_set_fd(ssl, client_fd) == 1);
        if (ssl_accept(ssl) != 1) {
            ssl_free(ssl);
            ::close(client_fd);
            return;
        }
        std::string connect_request;
        if (!read_tls_head(ssl, connect_request) ||
            connect_request.rfind("CONNECT origin.test:" + std::to_string(origin_port) + " HTTP/1.1\r\n", 0) != 0) {
            ssl_free(ssl);
            ::close(client_fd);
            return;
        }
        proxy_saw_connect.store(true);
        if (!write_tls(ssl, "HTTP/1.1 200 Connection Established\r\n\r\n")) {
            ssl_free(ssl);
            ::close(client_fd);
            return;
        }

        const int upstream = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(upstream >= 0);
        sockaddr_in target{};
        target.sin_family = AF_INET;
        target.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        target.sin_port = htons(origin_port);
        assert(::connect(upstream, reinterpret_cast<sockaddr*>(&target), sizeof(target)) == 0);
        pollfd streams[2]{{client_fd, POLLIN, 0}, {upstream, POLLIN, 0}};
        char buffer[8192];
        for (;;) {
            const int ready_count = ::poll(streams, 2, 5000);
            if (ready_count <= 0) break;
            bool stop = false;
            if (streams[0].revents & (POLLERR | POLLHUP | POLLNVAL)) stop = true;
            if (streams[1].revents & (POLLERR | POLLHUP | POLLNVAL)) stop = true;
            if (streams[0].revents & POLLIN) {
                const int count = ssl_read(ssl, buffer, sizeof(buffer));
                if (count <= 0) stop = true;
                else {
                    std::size_t sent = 0;
                    while (sent < static_cast<std::size_t>(count)) {
                        const ssize_t n = ::send(upstream, buffer + sent,
                            static_cast<std::size_t>(count) - sent, MSG_NOSIGNAL);
                        if (n <= 0) { stop = true; break; }
                        sent += static_cast<std::size_t>(n);
                    }
                }
            }
            if (streams[1].revents & POLLIN) {
                const ssize_t count = ::recv(upstream, buffer, sizeof(buffer), 0);
                if (count <= 0) stop = true;
                else if (!write_tls(ssl, std::string_view(buffer, static_cast<std::size_t>(count)))) stop = true;
            }
            if (stop) break;
        }
        ::close(upstream);
        (void)ssl_shutdown(ssl);
        ssl_free(ssl);
        ::close(client_fd);
    });

    std::thread http_proxy([&]() {
        pollfd ready{http_proxy_listener, POLLIN, 0};
        if (::poll(&ready, 1, 7000) <= 0) return;
        const int fd = ::accept(http_proxy_listener, nullptr, nullptr);
        if (fd < 0) return;
        timeval timeout{3, 0};
        (void)::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        void* ssl = ssl_new(server_ctx);
        assert(ssl != nullptr);
        assert(ssl_set_fd(ssl, fd) == 1);
        if (ssl_accept(ssl) == 1) {
            std::string request;
            if (read_tls_head(ssl, request)) {
                http_proxy_saw_absolute_request.store(
                    request.rfind("GET http://example.test/plain HTTP/1.1\r\n", 0) == 0);
                (void)write_tls(ssl,
                    "HTTP/1.1 200 OK\r\nContent-Length: 13\r\nConnection: close\r\n\r\nhttp proxy ok");
            }
            (void)ssl_shutdown(ssl);
        }
        ssl_free(ssl);
        ::close(fd);
    });

    ::setenv("HTTPS_PROXY", ("https://localhost:" + std::to_string(proxy_port)).c_str(), 1);
    ResourceRequestContext origin_context;
    origin_context.document_url = "https://origin.test:" + std::to_string(origin_port) + "/page";
    const auto response = ResourceLoader::load_for_page(
        "https://origin.test:" + std::to_string(origin_port) + "/nested", origin_context,
        "GET", {{"Proxy-Authorization", "Basic must-not-reach-origin"}}, "");
    ::setenv("HTTP_PROXY", ("https://localhost:" + std::to_string(http_proxy_port)).c_str(), 1);
    const auto http_response = ResourceLoader::load_http("http://example.test/plain");
    origin.join();
    proxy.join();
    http_proxy.join();
    ::close(origin_listener);
    ::close(proxy_listener);
    ::close(http_proxy_listener);
    ctx_free(origin_ctx);
    ctx_free(server_ctx);
    ::dlclose(ssl_lib);
    fs::remove_all(cert_dir);

    assert(proxy_saw_connect.load());
    assert(origin_saw_request.load());
    assert(!origin_saw_proxy_authorization.load());
    assert(response.network_ok);
    assert(response.status_code == 200);
    assert(response.body == "nested TLS ok");
    assert(http_proxy_saw_absolute_request.load());
    assert(http_response.network_ok);
    assert(http_response.status_code == 200);
    assert(http_response.body == "http proxy ok");
}
