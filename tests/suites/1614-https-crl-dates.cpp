// Phase 1614, finding 1614: a CRL carries a validity window of its own, and
// the two ways that window can be wrong are the engine's to refuse the same
// way OpenSSL refuses them — 12 for a CRL that has expired, 11 for one that
// is not yet valid. The control is the same chain under a CRL that is good
// for the next two days, which must still be accepted, so that a CRL whose
// dates are unreadable cannot pass by refusing everything.
//
// The dates are written by `openssl ca -gencrl -crl_lastupdate -crl_nextupdate`,
// which is OpenSSL 3.0's way of signing a CRL with a window of its own: a
// CRL whose dates were patched afterwards would fail the signature check
// instead, which is a different code and a different fault. An openssl
// without those options cannot build the two fixtures, and the suite says
// so and leaves them out rather than pretending they were run; the control
// is still held.
TEST(https_refuses_a_crl_that_has_expired_and_one_that_is_not_yet_valid) {
    using namespace litebird;
    namespace fs = std::filesystem;

    struct EnvGuard {
        std::vector<std::pair<std::string, std::string>> prior;
        std::vector<std::string> absent;
        EnvGuard() {
            for (const char* key : {"HTTP_PROXY", "http_proxy", "HTTPS_PROXY", "https_proxy",
                                    "ALL_PROXY", "all_proxy", "NO_PROXY", "no_proxy",
                                    "LITEBIRD_SSL_CA_FILE", "LITEBIRD_SSL_CRL_CHECK"}) {
                if (const char* value = std::getenv(key)) prior.emplace_back(key, value);
                else absent.emplace_back(key);
                ::unsetenv(key);
            }
            // The CRL check is opt-in: the system trust store carries no
            // current CRLs, so it is asked for here and nowhere else.
            ::setenv("LITEBIRD_SSL_CRL_CHECK", "1", 1);
        }
        ~EnvGuard() {
            for (const auto& [key, value] : prior) ::setenv(key.c_str(), value.c_str(), 1);
            for (const auto& key : absent) ::unsetenv(key.c_str());
        }
    } env_guard;
    struct LoaderGuard {
        ~LoaderGuard() {
            ResourceLoader::clear_http_connection_pool();
            ResourceLoader::clear_http_cache();
            ResourceLoader::set_ca_bundle_for_testing("");
        }
    } loader_guard;

    const fs::path root = fs::temp_directory_path() /
        ("litebird_phase1614_crl_dates_" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root / "newcerts");
    auto quote = [](const fs::path& path) { return "\"" + path.string() + "\""; };
    auto run = [](const std::string& command) { assert(std::system(command.c_str()) == 0); };
    // The two dated CRLs are the only fixtures here an older openssl cannot
    // build, so they are the only ones whose failure is not the suite's.
    auto try_run = [](const std::string& command) {
        return std::system(command.c_str()) == 0;
    };

    const fs::path ca_key = root / "ca.key";
    const fs::path ca_cert = root / "ca.crt";
    run("openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
        "-keyout " + quote(ca_key) + " -out " + quote(ca_cert) + " -days 2 "
        "-subj /CN=phase1614-root -addext basicConstraints=critical,CA:TRUE "
        "-addext keyUsage=critical,keyCertSign,cRLSign >/dev/null 2>&1");

    const fs::path index = root / "index.txt";
    const fs::path serial = root / "serial";
    const fs::path config = root / "ca.cnf";
    const fs::path new_certs = root / "newcerts";
    std::ofstream(index).close();
    std::ofstream(serial) << "1000\n";
    std::ofstream(root / "index.txt.attr") << "unique_subject = no\n";
    {
        std::ofstream out(config);
        out << "[ ca ]\n"
            << "default_ca = CA_default\n"
            << "[ CA_default ]\n"
            << "dir = " << root.string() << "\n"
            << "database = " << index.string() << "\n"
            << "serial = " << serial.string() + "\n"
            << "new_certs_dir = " << new_certs.string() + "\n"
            << "certificate = " << ca_cert.string() + "\n"
            << "private_key = " + ca_key.string() + "\n"
            << "default_md = sha256\n"
            << "policy = policy_any\n"
            << "email_in_dn = no\n"
            << "unique_subject = no\n"
            << "[ policy_any ]\n"
            << "commonName = supplied\n";
    }

    const fs::path ext = root / "leaf.ext";
    {
        std::ofstream out(ext);
        out << "basicConstraints = critical,CA:FALSE\n"
            << "keyUsage = critical,digitalSignature\n"
            << "extendedKeyUsage = serverAuth\n"
            << "subjectAltName = DNS:localhost,IP:127.0.0.1\n";
    }
    const fs::path leaf_key = root / "leaf.key";
    const fs::path leaf_csr = root / "leaf.csr";
    const fs::path leaf_cert = root / "leaf.crt";
    run("openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
        "-keyout " + quote(leaf_key) + " -out " + quote(leaf_csr) + " -subj /CN=localhost "
        ">/dev/null 2>&1");
    run("openssl ca -batch -config " + quote(config) + " -in " + quote(leaf_csr) +
        " -out " + quote(leaf_cert) + " -extfile " + quote(ext) +
        " -notext -days 2 >/dev/null 2>&1");

    // The control's CRL: good for the next two days, as every CRL in this
    // repository's HTTPS fixtures was before this phase.
    const fs::path fresh_crl = root / "fresh.crl.pem";
    run("openssl ca -batch -config " + quote(config) + " -gencrl -crldays 2 -out " +
        quote(fresh_crl) + " >/dev/null 2>&1");

    // The two dated CRLs. `date` writes the stamps rather than the suite
    // computing a calendar: the window is "two days ago" and "two days from
    // now", and the clock that counts them is the clock the check uses.
    const fs::path stamp_file = root / "stamp.txt";
    auto stamp = [&](const std::string& when) {
        run("date -u -d '" + when + "' +%Y%m%d%H%M%SZ > " + quote(stamp_file));
        std::ifstream in(stamp_file);
        std::string text;
        in >> text;
        assert(text.size() == 15);
        return text;
    };
    auto dated_crl = [&](const std::string& name, const std::string& last,
                         const std::string& next) {
        const fs::path crl = root / name;
        const bool built = try_run("openssl ca -batch -config " + quote(config) +
                                   " -gencrl -crl_lastupdate " + last +
                                   " -crl_nextupdate " + next + " -out " + quote(crl) +
                                   " >/dev/null 2>&1");
        return built ? crl : fs::path();
    };
    const fs::path expired_crl = dated_crl("expired.crl.pem", stamp("3 days ago"),
                                            stamp("2 days ago"));
    const fs::path future_crl = dated_crl("future.crl.pem", stamp("2 days"),
                                           stamp("3 days"));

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

    struct ServerResult { bool request_seen{false}; };
    auto request_once = [&]() {
        auto make_listener = [](uint16_t& port) {
            int fd = ::socket(AF_INET, SOCK_STREAM, 0);
            assert(fd >= 0);
            int yes = 1;
            (void)::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            addr.sin_port = 0;
            assert(::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
            assert(::listen(fd, 4) == 0);
            socklen_t size = sizeof(addr);
            assert(::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &size) == 0);
            port = ntohs(addr.sin_port);
            return fd;
        };
        uint16_t port = 0;
        const int listener = make_listener(port);
        void* server_ctx = ctx_new(server_method());
        assert(server_ctx != nullptr);
        assert(ctx_use_cert(server_ctx, leaf_cert.string().c_str(), 1) == 1);
        assert(ctx_use_key(server_ctx, leaf_key.string().c_str(), 1) == 1);
        ServerResult served;
        std::thread server([&]() {
            pollfd ready{listener, POLLIN, 0};
            if (::poll(&ready, 1, 7000) <= 0) return;
            const int fd = ::accept(listener, nullptr, nullptr);
            if (fd < 0) return;
            timeval timeout{3, 0};
            (void)::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
            void* session = ssl_new(server_ctx);
            assert(session != nullptr);
            assert(ssl_set_fd(session, fd) == 1);
            if (ssl_accept(session) == 1) {
                std::string request;
                char buffer[2048];
                while (request.find("\r\n\r\n") == std::string::npos && request.size() < 32768) {
                    const int count = ssl_read(session, buffer, sizeof(buffer));
                    if (count <= 0) break;
                    request.append(buffer, static_cast<std::size_t>(count));
                }
                served.request_seen = !request.empty();
                if (served.request_seen) {
                    const std::string response =
                        "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
                    (void)ssl_write(session, response.data(), static_cast<int>(response.size()));
                }
                (void)ssl_shutdown(session);
            }
            ssl_free(session);
            ::close(fd);
        });

        ResourceLoader::clear_http_connection_pool();
        const ResourceResponse response = ResourceLoader::load_http(
            "https://127.0.0.1:" + std::to_string(port) + "/crl-dates", "GET", {}, "");
        server.join();
        ::close(listener);
        ctx_free(server_ctx);
        return std::pair<ResourceResponse, ServerResult>{response, served};
    };

    auto bundle_with = [&](const fs::path& crl) {
        const fs::path bundle = root / (crl.stem().string() + "-trust.pem");
        std::ofstream out(bundle, std::ios::binary);
        std::ifstream ca_in(ca_cert, std::ios::binary);
        std::ifstream crl_in(crl, std::ios::binary);
        out << ca_in.rdbuf() << crl_in.rdbuf();
        return bundle;
    };

    // The control: a CRL that is good for the next two days must leave the
    // chain acceptable, so that the two refusals below are the dates' doing
    // and not the CRL check's doing in general.
    ResourceLoader::set_ca_bundle_for_testing(bundle_with(fresh_crl).string());
    {
        const auto [accepted, accepted_server] = request_once();
        assert(accepted.network_ok && accepted.status_code == 200 && accepted.body == "ok");
        assert(accepted_server.request_seen);
    }

    // A CRL whose window closed before the check: refused with 12, and no
    // HTTP byte is sent.
    if (!expired_crl.empty()) {
        ResourceLoader::set_ca_bundle_for_testing(bundle_with(expired_crl).string());
        const auto [refused, refused_server] = request_once();
        assert(!refused.network_ok);
        assert(refused.error_message.find("certificate verification failed (code 12") !=
               std::string::npos);
        assert(!refused_server.request_seen);
    } else {
        std::fprintf(stderr, "phase1614: this openssl cannot write a CRL's dates; "
                             "the expired-CRL case was not run\n");
    }

    // A CRL whose window has not opened yet: refused with 11.
    if (!future_crl.empty()) {
        ResourceLoader::set_ca_bundle_for_testing(bundle_with(future_crl).string());
        const auto [refused, refused_server] = request_once();
        assert(!refused.network_ok);
        assert(refused.error_message.find("certificate verification failed (code 11") !=
               std::string::npos);
        assert(!refused_server.request_seen);
    } else {
        std::fprintf(stderr, "phase1614: this openssl cannot write a CRL's dates; "
                             "the not-yet-valid-CRL case was not run\n");
    }

    ::dlclose(ssl_lib);
    fs::remove_all(root);
}
