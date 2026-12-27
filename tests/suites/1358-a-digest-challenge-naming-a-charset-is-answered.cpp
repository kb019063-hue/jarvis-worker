// Phase 1358, finding 1358: a Digest challenge naming a charset is answered,
// in UTF-8, not refused.
//
// RFC 7616 §3.3 allows only "UTF-8" as the charset value, and this loader
// took that literally: a challenge naming any other charset was refused
// outright, on the stored-credential path and at the prompt. The reference
// implementations measured for this phase do not refuse it. Chromium's
// digest handler drops the charset parameter unrecognised and digests
// UTF-8 octets always; libcurl 7.88 measured against a loopback server
// answers absent, UTF-8, ISO-8859-1 and Shift_JIS challenges identically,
// in UTF-8 down to the username field. The credential here carries
// characters whose UTF-8 and Latin-1 octets differ (u-umlaut, a-umlaut,
// euro sign), so the server can tell which encoding answered: it recomputes
// the expected response over the UTF-8 bytes itself.
TEST(net_digest_challenge_naming_a_charset_is_answered_in_utf8) {
    using namespace litebird;

    struct ScopedProxyEnvironment {
        struct Saved { std::string name; bool existed{false}; std::string value; };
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

    // u-umlaut "ser" / "p" a-umlaut "ss" euro sign, as UTF-8 octets.
    const std::string kUser = "\xC3\xBCser";
    const std::string kPass = "p\xC3\xA4ss\xE2\x82\xAC";
    const std::string kRealm = "testrealm";
    const std::string kNonce = "abc123nonce";

    struct Seen {
        int requests{0};
        bool answered{false};
        bool right_response{false};
        bool right_username{false};
    };

    // A loopback origin: `401` with a Digest challenge carrying `suffix`
    // until an `Authorization` arrives whose response recomputes over the
    // UTF-8 credential, then `200`. Two rounds at most, each with a
    // deadline, so a loader that refuses the challenge cannot hang the suite.
    auto serve = [&](const std::string& suffix, Seen& seen) {
        const int listener = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(listener >= 0);
        int reuse = 1;
        ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
        assert(::listen(listener, 2) == 0);
        socklen_t size = sizeof(address);
        assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);
        const int port = ntohs(address.sin_port);
        const std::string challenge =
            "Digest realm=\"" + kRealm + "\", nonce=\"" + kNonce +
            "\", qop=auth, algorithm=MD5" + suffix;

        std::thread server([listener, challenge, &seen, kRealm, kNonce] {
            auto field = [](const std::string& header, const std::string& key) {
                const std::string needle = key + "=\"";
                const std::size_t at = header.find(needle);
                if (at == std::string::npos) return std::string();
                const std::size_t begin = at + needle.size();
                const std::size_t end = header.find('"', begin);
                return end == std::string::npos ? std::string() : header.substr(begin, end - begin);
            };
            for (int round = 0; round < 2; ++round) {
                pollfd waiting{listener, POLLIN, 0};
                if (::poll(&waiting, 1, 2000) <= 0) return;
                const int client = ::accept(listener, nullptr, nullptr);
                if (client < 0) return;
                timeval deadline{2, 0};
                ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &deadline, sizeof(deadline));
                std::string request;
                char one = 0;
                while (request.size() < 8192 && ::recv(client, &one, 1, 0) == 1) {
                    request += one;
                    if (request.size() >= 4 && request.compare(request.size() - 4, 4, "\r\n\r\n") == 0) break;
                }
                seen.requests += 1;
                bool accept = false;
                const std::size_t at = request.find("Authorization: Digest ");
                if (at != std::string::npos) {
                    seen.answered = true;
                    const std::string header = request.substr(at);
                    const std::string cnonce = field(header, "cnonce");
                    std::string nc;
                    if (const std::size_t ncat = header.find("nc="); ncat != std::string::npos) {
                        const std::size_t begin = ncat + 3;
                        nc = header.substr(begin, header.find_first_of(", ", begin) - begin);
                    }
                    const std::string ha1 = ResourceLoader::auth_md5_hex(
                        std::string("\xC3\xBCser") + ":" + kRealm + ":" + "p\xC3\xA4ss\xE2\x82\xAC");
                    const std::string ha2 = ResourceLoader::auth_md5_hex("GET:/page");
                    const std::string expected = ResourceLoader::auth_md5_hex(
                        ha1 + ":" + kNonce + ":" + nc + ":" + cnonce + ":auth:" + ha2);
                    seen.right_response = !expected.empty() && field(header, "response") == expected;
                    seen.right_username =
                        header.find(std::string("username=\"\xC3\xBCser\"")) != std::string::npos;
                    accept = seen.right_response && seen.right_username;
                }
                const std::string reply = accept
                    ? "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nhi"
                    : "HTTP/1.1 401 Unauthorized\r\n"
                      "WWW-Authenticate: " + challenge + "\r\n"
                      "Content-Length: 0\r\nConnection: close\r\n\r\n";
                (void)::send(client, reply.data(), reply.size(), MSG_NOSIGNAL);
                ::close(client);
            }
        });
        server.detach();
        return "127.0.0.1:" + std::to_string(port);
    };

    ResourceLoader::clear_http_cache();

    // Stored credentials answer every charset spelling, in UTF-8: absent
    // (the control the loader already handled), the one value RFC 7616
    // allows, a lower-case spelling of it, and two values it refused.
    for (const char* suffix : {"", ", charset=UTF-8", ", charset=utf-8",
                               ", charset=ISO-8859-1", ", charset=Shift_JIS"}) {
        Seen seen;
        const std::string authority = serve(suffix, seen);
        ResourceLoader::clear_auth_credentials();
        ResourceLoader::clear_proxy_credentials();
        ResourceLoader::set_auth_credentials("http://" + authority, kRealm, kUser, kPass);

        const ResourceResponse resp =
            ResourceLoader::load_http("http://" + authority + "/page", "GET", {}, "");
        assert(resp.status_code == 200);
        assert(resp.body == "hi");
        assert(seen.answered);
        assert(seen.right_response);
        assert(seen.right_username);
    }

    // The prompt path offers a challenge naming another charset too: it was
    // filtered out before the callback ever saw it.
    {
        Seen seen;
        const std::string authority = serve(", charset=ISO-8859-1", seen);
        ResourceLoader::clear_auth_credentials();
        ResourceLoader::clear_proxy_credentials();
        bool prompted = false;
        bool offered_digest = false;
        ResourceLoader::set_auth_prompt_callback(
            [&](const std::string&, const std::vector<HttpAuthChallengeInfo>& challenges,
                std::string& out_realm, std::string& out_username, std::string& out_password) {
                prompted = true;
                for (const HttpAuthChallengeInfo& offered : challenges) {
                    if (offered.realm == kRealm) offered_digest = true;
                }
                out_realm = kRealm;
                out_username = kUser;
                out_password = kPass;
                return true;
            });

        const ResourceResponse resp =
            ResourceLoader::load_http("http://" + authority + "/page", "GET", {}, "");
        ResourceLoader::set_auth_prompt_callback({});
        assert(resp.status_code == 200);
        assert(prompted);
        assert(offered_digest);
        assert(seen.right_response);
        assert(seen.right_username);
    }
}
