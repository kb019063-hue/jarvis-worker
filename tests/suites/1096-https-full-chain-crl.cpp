// Phase 1096, finding 1096: the CRL check is the full chain's, and the trust
// anchor is taken as given. Phase 867 checked the leaf's issuer CRL only;
// OpenSSL's X509_V_FLAG_CRL_CHECK_ALL extends the same demand to every
// certificate below the anchor, and the probed rule a missing CRL obeys is
// refusal (X509 code 3, unable to get certificate CRL), not a pass. So a
// revoked intermediate refuses before HTTP even when its leaves are clean,
// and a chain whose issuer CRL is absent from the store refuses at the depth
// that needed it. But the flag's walk does not stop below the anchor: its
// check_revocation walks into the last certificate of the built chain, where
// check_crl takes the certificate itself as the issuer of its CRL ("If not
// self-issued, can't check signature") — so a chain that ends at a trusted
// certificate which is not self-issued refused with code 3 or code 8 whatever
// the store held. The anchor is an input of the validation, not a part of it
// (RFC 5280 6.1; Chromium's verifier, read in its source): the engine's
// verify callback waives exactly the CRL errors at that depth when the
// certificate is not self-issued, and everything below keeps the full check.
// A self-signed root needs no waiver — its CRL is the one the level below it
// demands anyway, which is why Phase 867's root-issued fixtures answer as
// they did. Python's ssl cannot give the anchor rows' expected answers (it is
// the same library with the same flags); they follow from the rule as
// written. The root-anchored rows here are the ones Python's ssl with
// VERIFY_CRL_CHECK_CHAIN answers the same way
// (tools/security/verify_https.py holds the CLI differential).
TEST(https_full_chain_crl_refuses_a_revoked_intermediate) {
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
        ("litebird_phase1096_crl_" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root / "newcerts");
    auto quote = [](const fs::path& path) { return "\"" + path.string() + "\""; };
    auto run = [](const std::string& command) { assert(std::system(command.c_str()) == 0); };

    const fs::path root_key = root / "root.key";
    const fs::path root_cert = root / "root.crt";
    run("openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
        "-keyout " + quote(root_key) + " -out " + quote(root_cert) + " -days 2 "
        "-subj /CN=phase1096-root -addext basicConstraints=critical,CA:TRUE "
        "-addext keyUsage=critical,keyCertSign,cRLSign >/dev/null 2>&1");

    // A CA database per issuer, the shape tools/security/verify_https.py uses.
    std::map<std::string, fs::path> configs;
    auto ca_config = [&](const std::string& issuer) {
        // Once per issuer: a live database and its serial file are not reset
        // by the next issuance, or every certificate the root signs after the
        // first would carry serial 1000 again and `-revoke` would match the
        // wrong entry's serial ("name does not match").
        if (configs.count(issuer)) return configs[issuer];
        const fs::path index = root / ("index-" + issuer + ".txt");
        const fs::path serial = root / ("serial-" + issuer);
        const fs::path config = root / ("ca-" + issuer + ".cnf");
        std::ofstream(index).close();
        std::ofstream(serial) << "1000\n";
        std::ofstream(root / ("index-" + issuer + ".txt.attr")) << "unique_subject = no\n";
        {
            std::ofstream out(config);
            out << "[ ca ]\n"
                << "default_ca = CA_default\n"
                << "[ CA_default ]\n"
                << "dir = " << root.string() << "\n"
                << "database = " << index.string() << "\n"
                << "serial = " << serial.string() << "\n"
                << "new_certs_dir = " << (root / "newcerts").string() << "\n"
                << "certificate = " << (root / (issuer + ".crt")).string() << "\n"
                << "private_key = " << (root / (issuer + ".key")).string() << "\n"
                << "default_md = sha256\n"
                << "policy = policy_any\n"
                << "email_in_dn = no\n"
                << "unique_subject = no\n"
                << "[ policy_any ]\n"
                << "commonName = supplied\n";
        }
        configs.emplace(issuer, config);
        return config;
    };
    ca_config("root");

    const fs::path leaf_ext = root / "leaf.ext";
    {
        std::ofstream out(leaf_ext);
        out << "basicConstraints = critical,CA:FALSE\n"
            << "keyUsage = critical,digitalSignature\n"
            << "extendedKeyUsage = serverAuth\n"
            << "subjectAltName = DNS:localhost,IP:127.0.0.1\n";
    }
    const fs::path ca_ext = root / "ca.ext";
    {
        std::ofstream out(ca_ext);
        out << "basicConstraints = critical,CA:TRUE\n"
            << "keyUsage = critical,keyCertSign,cRLSign\n";
    }
    auto issue = [&](const std::string& name, const std::string& issuer, bool is_ca) {
        ca_config(issuer);
        const fs::path key = root / (name + ".key");
        const fs::path csr = root / (name + ".csr");
        const fs::path cert = root / (name + ".crt");
        run("openssl req -new -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
            "-keyout " + quote(key) + " -out " + quote(csr) + " -subj /CN=" + name +
            " >/dev/null 2>&1");
        run("openssl ca -batch -config " + quote(configs[issuer]) + " -in " + quote(csr) +
            " -out " + quote(cert) + " -extfile " + quote(is_ca ? ca_ext : leaf_ext) +
            " -notext -days 2 >/dev/null 2>&1");
        return std::pair<fs::path, fs::path>{cert, key};
    };

    const auto int_a = issue("int-a", "root", true);
    const auto int_b = issue("int-b", "root", true);
    const auto leaf_a = issue("leaf-a", "int-a", false);
    const auto leaf_b = issue("leaf-b", "int-a", false);
    const auto leaf_c = issue("leaf-c", "int-b", false);
    const auto root_leaf_control = issue("root-leaf-control", "root", false);
    const auto root_leaf_revoked = issue("root-leaf-revoked", "root", false);

    // The revocations: leaf-b in its issuer's CRL, int-b in the root's (its
    // issuer's database holds its entry), and root-leaf-revoked in the root's.
    run("openssl ca -batch -config " + quote(configs["int-a"]) + " -revoke " +
        quote(leaf_b.first) + " -crl_reason keyCompromise >/dev/null 2>&1");
    run("openssl ca -batch -config " + quote(configs["root"]) + " -revoke " +
        quote(int_b.first) + " -crl_reason keyCompromise >/dev/null 2>&1");
    run("openssl ca -batch -config " + quote(configs["root"]) + " -revoke " +
        quote(root_leaf_revoked.first) + " -crl_reason keyCompromise >/dev/null 2>&1");
    const auto gencrl = [&](const std::string& issuer, const fs::path& out) {
        run("openssl ca -batch -config " + quote(configs[issuer]) +
            " -gencrl -crldays 2 -out " + quote(out) + " >/dev/null 2>&1");
    };
    const fs::path root_crl = root / "root.crl.pem";
    const fs::path int_a_crl = root / "int-a.crl.pem";
    const fs::path int_b_crl = root / "int-b.crl.pem";
    gencrl("root", root_crl);
    gencrl("int-a", int_a_crl);
    gencrl("int-b", int_b_crl);

    auto bundle = [&](const std::string& name,
                      std::initializer_list<const fs::path*> parts) {
        const fs::path path = root / name;
        std::ofstream out(path, std::ios::binary);
        for (const fs::path* part : parts) {
            std::ifstream in(*part, std::ios::binary);
            out << in.rdbuf();
        }
        return path;
    };
    // Trust stores, each one file, the way the loader loads them. Only the
    // root is trusted in every one; the intermediates arrive from the server.
    const fs::path full = bundle("trust-full.pem", {&root_cert, &root_crl, &int_a_crl});
    const fs::path no_root_crl = bundle("trust-no-root-crl.pem", {&root_cert, &int_a_crl});
    const fs::path no_int_crl = bundle("trust-no-int-crl.pem", {&root_cert, &root_crl});
    const fs::path int_b_trust = bundle("trust-int-b.pem", {&root_cert, &root_crl, &int_b_crl});
    const fs::path root_only = bundle("trust-root-only.pem", {&root_cert, &root_crl});
    // The anchor rows: the intermediate is the only trusted certificate, so
    // the built chain ends at it and its own CRL is the one OpenSSL cannot
    // check — the callback takes the anchor as given there. The CRLs below it
    // keep their say: a missing one refuses, a revoked leaf refuses.
    const fs::path anchor_a = bundle("trust-anchor-a.pem", {&int_a.first, &int_a_crl});
    const fs::path anchor_a_wrong_crl = bundle("trust-anchor-a-wrong-crl.pem",
                                               {&int_a.first, &int_b_crl});
    const fs::path anchor_a_with_root = bundle("trust-anchor-a-with-root.pem",
                                               {&int_a.first, &root_cert, &int_a_crl, &root_crl});
    // The leaf itself as the anchor: the same rule, one certificate deep.
    const fs::path anchor_leaf = bundle("trust-anchor-leaf.pem", {&leaf_a.first, &int_a_crl});
    const fs::path anchor_leaf_no_crl = bundle("trust-anchor-leaf-no-crl.pem", {&leaf_a.first});

    auto chain_file = [&](const std::string& name, const fs::path& leaf, const fs::path* issuer) {
        const fs::path path = root / name;
        std::ofstream out(path, std::ios::binary);
        std::ifstream leaf_in(leaf, std::ios::binary);
        out << leaf_in.rdbuf();
        if (issuer) {
            std::ifstream issuer_in(*issuer, std::ios::binary);
            out << issuer_in.rdbuf();
        }
        return path;
    };
    const fs::path chain_a = chain_file("chain-a.pem", leaf_a.first, &int_a.first);
    const fs::path chain_b = chain_file("chain-b.pem", leaf_b.first, &int_a.first);
    const fs::path chain_c = chain_file("chain-c.pem", leaf_c.first, &int_b.first);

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
    int (*ctx_use_chain)(void*, const char*, int) = nullptr;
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
    load_sym(ctx_use_chain, "SSL_CTX_use_certificate_chain_file");
    load_sym(ctx_use_key, "SSL_CTX_use_PrivateKey_file");
    load_sym(ssl_new, "SSL_new");
    load_sym(ssl_free, "SSL_free");
    load_sym(ssl_set_fd, "SSL_set_fd");
    load_sym(ssl_accept, "SSL_accept");
    load_sym(ssl_read, "SSL_read");
    load_sym(ssl_write, "SSL_write");
    load_sym(ssl_shutdown, "SSL_shutdown");

    struct ServerResult { bool request_seen{false}; };
    // Serves the chain file (leaf first, its issuer behind it) on a fresh
    // loopback port, then asks the loader for the page with `trust` as the
    // store. `leaf` and `key` are the identity files.
    auto request_once = [&](const fs::path& leaf, const fs::path& key, const fs::path& chain,
                            const fs::path& trust) {
        ResourceLoader::set_ca_bundle_for_testing(trust.string());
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
        assert(ctx_use_chain(server_ctx, chain.string().c_str(), 1) == 1);
        assert(ctx_use_key(server_ctx, key.string().c_str(), 1) == 1);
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
            "https://127.0.0.1:" + std::to_string(port) + "/revocation", "GET", {}, "");
        server.join();
        ::close(listener);
        ctx_free(server_ctx);
        return std::pair<ResourceResponse, ServerResult>{response, served};
    };
    auto refuse_code = [](const ResourceResponse& response, int code) {
        assert(!response.network_ok);
        assert(response.error_message.find("certificate verification failed (code " +
               std::to_string(code)) != std::string::npos);
    };
    auto accept = [](const ResourceResponse& response, const ServerResult& served) {
        assert(response.network_ok && response.status_code == 200 && response.body == "ok");
        assert(served.request_seen);
    };

    // The whole chain's CRLs are in the store and nobody on it is revoked.
    {
        const auto [response, served] = request_once(leaf_a.first, leaf_a.second, chain_a, full);
        accept(response, served);
    }
    // The leaf is revoked in its issuer's CRL: refused at its own depth.
    {
        const auto [response, served] = request_once(leaf_b.first, leaf_b.second, chain_b, full);
        refuse_code(response, 23);
        assert(!served.request_seen);
    }
    // The intermediate is revoked in the root's CRL while its own leaf is
    // clean: refused at the intermediate's depth, and the leaf's CRL (int-b's)
    // is what let the check reach that depth at all.
    {
        const auto [response, served] =
            request_once(leaf_c.first, leaf_c.second, chain_c, int_b_trust);
        refuse_code(response, 23);
        assert(!served.request_seen);
    }
    // The root's CRL is absent from the store: the intermediate cannot be
    // checked against its issuer, and the chain refuses there (code 3).
    {
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second, chain_a, no_root_crl);
        refuse_code(response, 3);
        assert(!served.request_seen);
    }
    // The intermediate's CRL is absent: the leaf cannot be checked against
    // its issuer, and the chain refuses at the leaf (code 3).
    {
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second, chain_a, no_int_crl);
        refuse_code(response, 3);
        assert(!served.request_seen);
    }
    // Phase 867's shape keeps its answers under the full-chain flag: the
    // root-issued revoked leaf is refused (code 23) and the unrevoked
    // sibling accepted, because a self-signed root's CRL is the one the
    // level below it demands anyway.
    {
        const auto [response, served] =
            request_once(root_leaf_revoked.first, root_leaf_revoked.second,
                         chain_file("chain-root-revoked.pem", root_leaf_revoked.first, nullptr),
                         root_only);
        refuse_code(response, 23);
        assert(!served.request_seen);
    }
    {
        const auto [response, served] =
            request_once(root_leaf_control.first, root_leaf_control.second,
                         chain_file("chain-root-control.pem", root_leaf_control.first, nullptr),
                         root_only);
        accept(response, served);
    }

    // The anchor rows (Lander's 95-chain matrix, the 14 that were the loss):
    // the chain ends at a trusted certificate which is not self-issued, and
    // the anchor is taken as given there.
    {
        // An intermediate as the anchor with the CRLs below it: accepted.
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second, chain_a, anchor_a);
        accept(response, served);
    }
    {
        // The anchor beside the root in the store: accepted as well — the
        // root's CRL does not rescue the walk, the callback does.
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second, chain_a, anchor_a_with_root);
        accept(response, served);
    }
    {
        // A CRL below the anchor missing: the leaf's own rule refuses (code 3).
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second, chain_a, anchor_a_wrong_crl);
        refuse_code(response, 3);
        assert(!served.request_seen);
    }
    {
        // A certificate below the anchor revoked: code 23, the purpose of the
        // whole check, and a hole main has.
        const auto [response, served] =
            request_once(leaf_b.first, leaf_b.second, chain_b, anchor_a);
        refuse_code(response, 23);
        assert(!served.request_seen);
    }
    {
        // The leaf itself as the anchor, its issuer's CRL in the store.
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second,
                         chain_file("chain-leaf-anchor.pem", leaf_a.first, nullptr), anchor_leaf);
        accept(response, served);
    }
    {
        // The leaf itself as the anchor with no CRL at all: accepted, which
        // mends a refusal main has carried since Phase 867.
        const auto [response, served] =
            request_once(leaf_a.first, leaf_a.second,
                         chain_file("chain-leaf-anchor.pem", leaf_a.first, nullptr),
                         anchor_leaf_no_crl);
        accept(response, served);
    }

    ::dlclose(ssl_lib);
    fs::remove_all(root);
}
