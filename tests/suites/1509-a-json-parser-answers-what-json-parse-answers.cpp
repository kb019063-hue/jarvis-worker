// Phase 1509, finding 1509: the private JSON parser answered a different
// language from `JSON.parse`, and it is the one `fetch().json()`, a
// `type: "json"` module and an import map use.
//
// Measured in Chromium 158.0.8127.0 on 27 December 2026, on the thirty-four
// texts below: each is served from a socket of its own and read with
// `fetch().json()`, and the answer must be the one `JSON.parse` gives on the
// same text. Before this phase twelve of them differed — `01`, `1.`, `1e`,
// `1e+`, `\q`, a raw newline in a string, `nulll`, `1 2`, `[1]x`, `{"a":1}x`,
// `1e400` (a number too large for a double is the infinity, not a refusal) and
// `{"__proto__":1}` (a key like any other, not the prototype).
TEST(a_json_parser_answers_what_json_parse_answers) {
    using namespace litebird;

    // One body per case, in the order the script asks for them.
    const std::vector<std::string> bodies = {
        "1e400",   // infinity
        "-1e400",   // negInfinity
        "{\"__proto__\":1}",   // protoNumber
        "{\"__proto__\":{\"x\":1}}",   // protoObject
        "01",   // leadingZero
        "1.",   // dotEnd
        "1e",   // expEnd
        "1e+",   // expSign
        "1.e3",   // dotExp
        "\"\\q\"",   // badEscape
        "\"a\nb\"",   // rawNewline
        "nulll",   // nullTrail
        "1 2",   // twoValues
        "[1]x",   // arrJunk
        "{\"a\":1}x",   // objJunk
        "{\"a\":1,\"a\":2}",   // dup
        "-0",   // negZero
        "123456789012345678901234567890",   // bigNumber
        "1e-400",   // underflow
        "5e-324",   // denormal
        "[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]]",   // deep1000
        "{\"b\":1,\"a\":2,\"c\":3}",   // keyOrder
        "{\"a\":1,\"\\u0061\":2}",   // dupEscaped
        "{\"\":1}",   // emptyKey
        "\302\240 1",   // nbsp
        "\357\273\2771",   // bom
        "\"\\ud83d\"",   // loneSurrogate
        "[ ]",   // spacedEmpty
        "\"a\\u0000b\"",   // escapedNul
        "\"\\u001f\"",   // escapedUnitSep
        "+1",   // plus
        "[1,]",   // arrTrailComma
        "{\"a\":1,}",   // objTrailComma
        "\"a",   // unterminated
    };

    const int listener = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(listener >= 0);
    int reuse = 1;
    ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    assert(::listen(listener, static_cast<int>(bodies.size()) + 2) == 0);
    socklen_t size = sizeof(address);
    assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);
    const int port = ntohs(address.sin_port);
    std::thread server([listener, bodies] {
        for (int round = 0; round < static_cast<int>(bodies.size()) + 2; ++round) {
            pollfd waiting{listener, POLLIN, 0};
            if (::poll(&waiting, 1, 5000) <= 0) return;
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
            // The path names the case: `/case12.json`.
            std::size_t index = 0;
            const std::size_t slash = request.find("/case");
            if (slash != std::string::npos) index = std::strtoul(request.c_str() + slash + 5, nullptr, 10);
            assert(index < bodies.size());
            const std::string& body = bodies[index];
            const std::string response = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                                         std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
            (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
            ::close(client);
        }
        ::close(listener);
    });
    server.detach();

    TestPage page(TestPage::WithUrl{});
    page.document().set_url("http://127.0.0.1:" + std::to_string(port) + "/page.html");
    page.load("<!doctype html><body></body>");

    page.js.eval(R"JS(
        var want = {
            "infinity": "ok null",
            "negInfinity": "ok null",
            "protoNumber": "ok {\"__proto__\":1}",
            "protoObject": "ok {\"__proto__\":{\"x\":1}}",
            "leadingZero": "throw SyntaxError",
            "dotEnd": "throw SyntaxError",
            "expEnd": "throw SyntaxError",
            "expSign": "throw SyntaxError",
            "dotExp": "throw SyntaxError",
            "badEscape": "throw SyntaxError",
            "rawNewline": "throw SyntaxError",
            "nullTrail": "throw SyntaxError",
            "twoValues": "throw SyntaxError",
            "arrJunk": "throw SyntaxError",
            "objJunk": "throw SyntaxError",
            "dup": "ok {\"a\":2}",
            "negZero": "ok 0",
            "bigNumber": "ok 1.2345678901234568e+29",
            "underflow": "ok 0",
            "denormal": "ok 5e-324",
            "deep1000": "ok len=2000",
            "keyOrder": "ok {\"b\":1,\"a\":2,\"c\":3}",
            "dupEscaped": "ok {\"a\":2}",
            "emptyKey": "ok {\"\":1}",
            "nbsp": "throw SyntaxError",
            "bom": "throw SyntaxError",
            "loneSurrogate": "ok \"\\ud83d\"",
            "spacedEmpty": "ok []",
            "escapedNul": "ok \"a\\u0000b\"",
            "escapedUnitSep": "ok \"\\u001f\"",
            "plus": "throw SyntaxError",
            "arrTrailComma": "throw SyntaxError",
            "objTrailComma": "throw SyntaxError",
            "unterminated": "throw SyntaxError",
        };
        var order = Object.keys(want);
        var failures = [], checks = 0;
        function ask(i) {
            if (i >= order.length) {
                window.__failures = failures.join('; ');
                window.__checks = checks;
                return;
            }
            var name = order[i];
            fetch('case' + i + '.json').then(function (r) { return r.json(); }).then(function (v) {
                var text = JSON.stringify(v);
                var got = name === 'deep1000' ? 'ok len=' + text.length : 'ok ' + text;
                checks++;
                if (got !== want[name]) failures.push(name + ': ' + got + ' not ' + want[name]);
                ask(i + 1);
            }, function (e) {
                checks++;
                var got = 'throw ' + (e && e.name);
                if (got !== want[name]) failures.push(name + ': ' + got + ' not ' + want[name]);
                ask(i + 1);
            });
        }
        ask(0);
    )JS");

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    std::string failures;
    int checks = 0;
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue seen = page.js.eval("window.__checks");
        if (!seen.is_nullish() && seen.type == JsType::Number) {
            checks = static_cast<int>(seen.to_number());
            failures = page.js.eval("window.__failures").to_string();
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
    assert(checks == 34);
}
