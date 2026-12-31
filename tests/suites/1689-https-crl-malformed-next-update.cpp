// Phase 1689, finding 1689: a CRL's third date is a malformed `nextUpdate`
// field. OpenSSL's `ca -gencrl` validates `-crl_nextupdate` before signing,
// and a date patched into the DER afterwards would break the signature (code
// 8) instead, so no CLI option can build this fixture. Here the `nextUpdate`
// UTCTime inside `tbsCertList` is given a month of 39 — still a 13-byte DER
// string — and `tbsCertList` is signed afresh with the issuer's key. The
// signature is intact; the only fault is the field, which OpenSSL 3.0 reports
// as code 16, "format error in CRL's nextUpdate field" (the engine's comment
// still said 13, from an older OpenSSL numbering). The control is the same
// chain with a signed CRL whose dates are good, so a general CRL refusal
// cannot pass this suite.
TEST(https_refuses_a_crl_with_a_malformed_next_update) {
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
        ("litebird_phase1689_crl_next_update_" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root / "newcerts");
    auto quote = [](const fs::path& path) { return "\"" + path.string() + "\""; };
    auto run = [](const std::string& command) { assert(std::system(command.c_str()) == 0); };

    const fs::path ca_key = root / "ca.key";
    const fs::path ca_cert = root / "ca.crt";
    run("openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes "
        "-keyout " + quote(ca_key) + " -out " + quote(ca_cert) + " -days 2 "
        "-subj /CN=phase1689-root -addext basicConstraints=critical,CA:TRUE "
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
            << "certificate = " << ca_cert.string() << "\n"
            << "private_key = " << ca_key.string() + "\n"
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

    const fs::path fresh_crl = root / "fresh.crl.pem";
    run("openssl ca -batch -config " + quote(config) + " -gencrl -crldays 2 -out " +
        quote(fresh_crl) + " >/dev/null 2>&1");

    // A DER TLV's length and the offset just past that length.
    auto der_length = [](const std::string& data, std::size_t at)
        -> std::pair<std::size_t, std::size_t> {
        const unsigned char first = static_cast<unsigned char>(data[at]);
        if ((first & 0x80) == 0) return {first, at + 1};
        const std::size_t count = first & 0x7F;
        std::size_t length = 0;
        for (std::size_t i = 0; i < count; ++i)
            length = (length << 8) | static_cast<unsigned char>(data[at + 1 + i]);
        return {length, at + 1 + count};
    };
    auto encode_length = [](std::size_t length) -> std::string {
        if (length < 128) return std::string(1, static_cast<char>(length));
        std::string bytes;
        while (length > 0) {
            bytes.insert(bytes.begin(), static_cast<char>(length & 0xFF));
            length >>= 8;
        }
        return std::string(1, static_cast<char>(0x80 | bytes.size())) + bytes;
    };

    const fs::path der_path = root / "fresh.crl.der";
    run("openssl crl -in " + quote(fresh_crl) + " -outform DER -out " + quote(der_path));
    std::ifstream der_in(der_path, std::ios::binary);
    const std::string der((std::istreambuf_iterator<char>(der_in)),
                          std::istreambuf_iterator<char>());
    assert(!der.empty() && static_cast<unsigned char>(der[0]) == 0x30);
    const auto [outer_len, body] = der_length(der, 1);
    assert(outer_len > 0 && body >= 2 && body <= 5);
    assert(static_cast<unsigned char>(der[body]) == 0x30);
    const auto [tbs_len, tbs_header] = der_length(der, body + 1);
    const std::size_t tbs_end = tbs_header + tbs_len;
    // der_length starts at a TLV's length byte, not its tag.
    const auto [alg_len, alg_header] = der_length(der, tbs_end + 1);
    const std::size_t alg_end = alg_header + alg_len;

    // The UTCTimes among tbsCertList's immediate fields are lastUpdate and
    // nextUpdate. Month 39 is a valid 13-byte DER string and an impossible
    // ASN.1 time: the structure parses, so verification reaches the date.
    std::string patched = der;
    std::size_t pos = tbs_header;
    int time_index = 0;
    while (pos < tbs_end) {
        const unsigned char tag = static_cast<unsigned char>(der[pos]);
        const auto [length, header] = der_length(der, pos + 1);
        if (tag == 0x17) {
            assert(length == 13);
            if (time_index == 1) {
                // YYMMDDHHMMSSZ: the month is the third and fourth characters.
                patched[header + 2] = '3';
                patched[header + 3] = '9';
            }
            ++time_index;
        }
        pos = header + length;
    }
    assert(time_index == 2);
    const std::string tbs = patched.substr(body, tbs_end - body);
    const fs::path tbs_path = root / "malformed.tbs";
    const fs::path sig_path = root / "malformed.sig";
    {
        std::ofstream out(tbs_path, std::ios::binary);
        out << tbs;
    }
    run("openssl dgst -sha256 -sign " + quote(ca_key) + " -out " + quote(sig_path) +
        " " + quote(tbs_path));
    std::ifstream sig_in(sig_path, std::ios::binary);
    const std::string signature = std::string(1, '\0') +
        std::string((std::istreambuf_iterator<char>(sig_in)),
                    std::istreambuf_iterator<char>());
    const std::string rebuilt = tbs + der.substr(tbs_end, alg_end - tbs_end) +
        std::string(1, '\x03') + encode_length(signature.size()) + signature;
    const std::string crl_der = std::string(1, '\x30') + encode_length(rebuilt.size()) + rebuilt;

    static const char kBase64[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string base64;
    for (std::size_t i = 0; i < crl_der.size(); i += 3) {
        const unsigned char a = static_cast<unsigned char>(crl_der[i]);
        const unsigned char b = i + 1 < crl_der.size() ? static_cast<unsigned char>(crl_der[i + 1]) : 0;
        const unsigned char c = i + 2 < crl_der.size() ? static_cast<unsigned char>(crl_der[i + 2]) : 0;
        base64 += kBase64[a >> 2];
        base64 += kBase64[((a & 0x03) << 4) | (b >> 4)];
        base64 += i + 1 < crl_der.size() ? kBase64[((b & 0x0F) << 2) | (c >> 6)] : '=';
        base64 += i + 2 < crl_der.size() ? kBase64[c & 0x3F] : '=';
    }
    const fs::path malformed_crl = root / "malformed.crl.pem";
    {
        std::ofstream out(malformed_crl);
        out << "-----BEGIN X509 CRL-----\n";
        for (std::size_t i = 0; i < base64.size(); i += 64)
            out << base64.substr(i, 64) << "\n";
        out << "-----END X509 CRL-----\n";
    }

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

    auto request_once = [&]() {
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
        const uint16_t port = ntohs(addr.sin_port);
        void* server_ctx = ctx_new(server_method());
        assert(server_ctx != nullptr);
        assert(ctx_use_cert(server_ctx, leaf_cert.string().c_str(), 1) == 1);
        assert(ctx_use_key(server_ctx, leaf_key.string().c_str(), 1) == 1);
        bool request_seen = false;
        std::thread server([&]() {
            pollfd ready{fd, POLLIN, 0};
            if (::poll(&ready, 1, 7000) <= 0) return;
            const int client = ::accept(fd, nullptr, nullptr);
            if (client < 0) return;
            timeval timeout{3, 0};
            (void)::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
            void* session = ssl_new(server_ctx);
            assert(session != nullptr);
            assert(ssl_set_fd(session, client) == 1);
            if (ssl_accept(session) == 1) {
                std::string request;
                char buffer[2048];
                while (request.find("\r\n\r\n") == std::string::npos && request.size() < 32768) {
                    const int count = ssl_read(session, buffer, sizeof(buffer));
                    if (count <= 0) break;
                    request.append(buffer, static_cast<std::size_t>(count));
                }
                request_seen = !request.empty();
                if (request_seen) {
                    const std::string response =
                        "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
                    (void)ssl_write(session, response.data(), static_cast<int>(response.size()));
                }
                (void)ssl_shutdown(session);
            }
            ssl_free(session);
            ::close(client);
        });

        ResourceLoader::clear_http_connection_pool();
        const ResourceResponse response = ResourceLoader::load_http(
            "https://127.0.0.1:" + std::to_string(port) + "/crl-next-update", "GET", {}, "");
        server.join();
        ::close(fd);
        ctx_free(server_ctx);
        return std::pair<ResourceResponse, bool>{response, request_seen};
    };

    auto bundle_with = [&](const fs::path& crl) {
        const fs::path bundle = root / (crl.stem().string() + "-trust.pem");
        std::ofstream out(bundle, std::ios::binary);
        std::ifstream ca_in(ca_cert, std::ios::binary);
        std::ifstream crl_in(crl, std::ios::binary);
        out << ca_in.rdbuf() << crl_in.rdbuf();
        return bundle;
    };

    ResourceLoader::set_ca_bundle_for_testing(bundle_with(fresh_crl).string());
    {
        const auto [accepted, accepted_seen] = request_once();
        assert(accepted.network_ok && accepted.status_code == 200 && accepted.body == "ok");
        assert(accepted_seen);
    }

    ResourceLoader::set_ca_bundle_for_testing(bundle_with(malformed_crl).string());
    {
        const auto [refused, refused_seen] = request_once();
        assert(!refused.network_ok);
        assert(refused.error_message.find(
            "certificate verification failed (code 16") != std::string::npos);
        assert(!refused_seen);
    }

    ::dlclose(ssl_lib);
    fs::remove_all(root);
}
