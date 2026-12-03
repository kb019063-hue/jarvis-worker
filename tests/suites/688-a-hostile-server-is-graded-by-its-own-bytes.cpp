// Phase 688, finding 688: the wire side is graded by its own bytes.
//
// tools/fuzz/fuzz_network.py fuzzes what a hostile HTTP server sends back
// through the real CLI (--dump-dom against a mock server on an ephemeral
// port). This suite holds the same verdicts at the loader level, in process:
// every refusal the corpus pins names its reason exactly, every accepted
// response decodes to the bytes the server wrote, and the two documented
// leniences — an informational status treated as final, and a status line
// that is not HTTP/1.x — are pinned as the engine measures them today, each
// with the open row or finding that says what the standard wants instead.
//
// The server is this file's own: a loopback listener on port 0, one thread,
// a deadline on every accept and every recv, so a loader that never answers
// cannot hang the suite (the pattern of 434-proxy-authorization.cpp).
TEST(a_hostile_server_is_graded_by_its_own_bytes) {
    using namespace litebird;

    const std::string kMark = "NETFUZZ-MARKER";

    auto serve = [](const std::string& response, int rounds) {
        const int listener = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(listener >= 0);
        int reuse = 1;
        ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
        assert(::listen(listener, rounds) == 0);
        socklen_t size = sizeof(address);
        assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);
        const int port = ntohs(address.sin_port);
        std::thread server([listener, rounds, response] {
            for (int round = 0; round < rounds; ++round) {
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
                    if (request.size() >= 4 &&
                        request.compare(request.size() - 4, 4, "\r\n\r\n") == 0) break;
                }
                // An empty `response` sends nothing and closes: the "Empty
                // HTTP response" fixture.
                (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
                ::close(client);
            }
            ::close(listener);
        });
        server.detach();
        return "127.0.0.1:" + std::to_string(port);
    };

    // gzip("NETFUZZ-MARKER"), written with mtime 0 so the bytes are stable.
    auto unhex = [](const char* text) {
        std::string out;
        for (size_t i = 0; text[2 * i] && text[2 * i + 1]; ++i) {
            auto digit = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
            out.push_back(static_cast<char>(digit(text[2 * i]) * 16 + digit(text[2 * i + 1])));
        }
        return out;
    };
    const std::string kGzip = unhex(
        "1f8b0800000000000203f3730d710b8d8ad2f5750cf2760d0200bc3c83eb0e000000");

    auto fresh = [] {
        ResourceLoader::clear_http_cache();
        ResourceLoader::clear_http_connection_pool();
    };

    // ---- what a well-formed server sends back is decoded -------------------
    {
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 14\r\n"
            "Connection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.network_ok);
        assert(r.status_code == 200);
        assert(r.body == kMark);
        assert(r.content_type.find("text/plain") != std::string::npos);
        assert(r.error_message.empty());
    }
    {   // HTTP/1.0 answers the same way.
        fresh();
        const std::string host = serve(
            "HTTP/1.0 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.status_code == 200 && r.body == kMark);
    }
    {   // A valid chunked body is decoded to the same bytes; TE beats a CL.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nContent-Length: 14\r\n"
            "Connection: close\r\n\r\ne\r\n" + kMark + "\r\n0\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.body == kMark);
    }
    {   // gzip decodes; identity passes its bytes through untouched.
        fresh();
        std::string gz = "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: "
            + std::to_string(kGzip.size()) + "\r\nConnection: close\r\n\r\n" + kGzip;
        const std::string host = serve(gz, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.body == kMark);
        fresh();
        const std::string host2 = serve(
            "HTTP/1.1 200 OK\r\nContent-Encoding: identity\r\nContent-Length: 14\r\n"
            "Connection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r2 = ResourceLoader::load_http("http://" + host2 + "/page");
        assert(r2.success && r2.body == kMark);
    }
    {   // Two identical Content-Length headers agree, so the response is read.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Length: 14\r\nContent-Length: 14\r\n"
            "Connection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.body == kMark);
    }
    {   // A declared length shorter than the body sent truncates to the
        // declared length: the declared bytes are the message (RFC 9110 §6.3).
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Length: 11\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.body == kMark.substr(0, 11));
    }
    {   // 204 and 404 keep their statuses: 2xx is a success, 4xx is a valid
        // network answer that is not one (network_ok without success).
        fresh();
        const std::string host = serve("HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.network_ok && r.status_code == 204 && r.body.empty());
        fresh();
        const std::string host2 = serve(
            "HTTP/1.1 404 Not Found\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r2 = ResourceLoader::load_http("http://" + host2 + "/page");
        assert(!r2.success && r2.network_ok && r2.status_code == 404);
    }

    // ---- what a hostile server sends back is refused, by name --------------
    {
        fresh();
        const std::string host = serve("GARBAGE\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && !r.network_ok);
        assert(r.error_message == "Malformed HTTP status line");
    }
    {
        fresh();
        const std::string host = serve("", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Empty HTTP response");
    }
    {   // A body that stops before its declared length.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\nNETFUZ", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Truncated HTTP response body");
    }
    {   // Two Content-Length headers that disagree.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Length: 5\r\nContent-Length: 6\r\n"
            "Connection: close\r\n\r\nAB", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Conflicting HTTP Content-Length headers");
    }
    {   // A Transfer-Encoding the engine does not decode.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: compress\r\nConnection: close\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Unsupported HTTP Transfer-Encoding: compress");
    }
    {   // Chunked bodies that are not: a bad size, no terminator, a size that
        // overflows. All three refuse the same way, and none of them hang.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
            "ZZ\r\n" + kMark + "\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Malformed or oversized HTTP chunked response body");
        fresh();
        const std::string host2 = serve(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
            "e\r\n" + kMark + "\r\n", 1);
        const ResourceResponse r2 = ResourceLoader::load_http("http://" + host2 + "/page");
        assert(!r2.success && r2.error_message == "Malformed or oversized HTTP chunked response body");
        fresh();
        const std::string host3 = serve(
            "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n"
            "7FFFFFFFFFFFFFFF\r\n" + kMark + "\r\n", 1);
        const ResourceResponse r3 = ResourceLoader::load_http("http://" + host3 + "/page");
        assert(!r3.success && r3.error_message == "Malformed or oversized HTTP chunked response body");
    }
    {   // Corrupt encodings refuse with their own names.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\nContent-Length: 4\r\n"
            "Connection: close\r\n\r\n\x1f\x8b\xff\xff", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Malformed or oversized gzip HTTP response body");
        fresh();
        const std::string host2 = serve(
            "HTTP/1.1 200 OK\r\nContent-Encoding: deflate\r\nContent-Length: 4\r\n"
            "Connection: close\r\n\r\n\x78\x9c\xff\xff", 1);
        const ResourceResponse r2 = ResourceLoader::load_http("http://" + host2 + "/page");
        assert(!r2.success && r2.error_message == "Malformed or oversized deflate HTTP response body");
        fresh();
        const std::string host3 = serve(
            "HTTP/1.1 200 OK\r\nContent-Encoding: br\r\nContent-Length: 4\r\n"
            "Connection: close\r\n\r\n\x1f\x8b\xff\xff", 1);
        const ResourceResponse r3 = ResourceLoader::load_http("http://" + host3 + "/page");
        assert(!r3.success && r3.error_message == "Malformed or oversized Brotli HTTP response body");
    }
    {   // Headers past the 64 KiB cap refuse before the body is read.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 200 OK\r\nX-Pad: " + std::string(70000, 'P')
            + "\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "HTTP response headers exceed 64 KiB size limit");
    }
    {   // A redirect that never ends stops at MaxRedirects, by name.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 302 Found\r\nLocation: /page\r\nContent-Length: 0\r\n"
            "Connection: close\r\n\r\n", 12);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Too many HTTP redirects");
    }
    {   // A redirect out of http(s) is refused before anything is fetched.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 302 Found\r\nLocation: file:///etc/hosts\r\nContent-Length: 0\r\n"
            "Connection: close\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success && r.error_message == "Redirect to non-HTTP(S) scheme refused");
    }

    // ---- the two documented leniences, pinned as measured ------------------
    {   // RFC 9110 §15: an informational response precedes the final one —
        // the load ends at the final response, not at the 100. Phase 696 made
        // the read loop skip 1xx; these blocks hold the behaviour the row's
        // three KNOWN corpus cases gate on.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 100 Continue\r\n\r\n"
            "HTTP/1.1 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.network_ok);
        assert(r.status_code == 200);
        assert(r.body == kMark);
    }
    {   // An informational response with a framed body: the body is consumed
        // and discarded, and the bytes behind it are the final head.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 100 Continue\r\nContent-Length: 5\r\n\r\nhello"
            "HTTP/1.1 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.status_code == 200 && r.body == kMark);
    }
    {   // A connection that ends after informational responses never answered:
        // the load fails with a stated reason, not with silence.
        fresh();
        const std::string host = serve("HTTP/1.1 100 Continue\r\n\r\n", 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(!r.success);
        assert(r.error_message == "Missing final HTTP response");
    }
    {   // A run of informational responses: each one consumes an attempt
        // round on the same connection without resending the request, and
        // the final response answers. The cap — eleven 100s refuse with
        // "Too many HTTP informational responses" — is pinned by the
        // corpus case nav-informational-cap.
        fresh();
        const std::string host = serve(
            "HTTP/1.1 100 Continue\r\n\r\nHTTP/1.1 100 Continue\r\n\r\n"
            "HTTP/1.1 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.status_code == 200 && r.body == kMark);
    }
    {   // A status line that is not HTTP/1.x is accepted: "HTTP/2 200 OK"
        // loads like a 200. RFC 9110 §4 / RFC 9112 §4.1 allow only HTTP/1.x
        // status lines on this wire; docs/findings/688-the-wire-side-was-
        // never-fuzzed.md records the measurement. Pinned so that tightening
        // it is a decision that changes this suite on purpose.
        fresh();
        const std::string host = serve(
            "HTTP/2 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n" + kMark, 1);
        const ResourceResponse r = ResourceLoader::load_http("http://" + host + "/page");
        assert(r.success && r.status_code == 200 && r.body == kMark);
    }
}
