// Phase 1488, finding 1488: the private JSON parser behind `fetch().json()`,
// a JSON module and an import map wrote `?` for every `\uXXXX` above U+007F.
// `JSON.parse` on the same text was right, and so was `.text()` followed by
// `JSON.parse` — only the parser's escape decode was wrong, and it turned a
// `\u200b` into a question mark, which in a URL opens a query.
//
// JSON.parse's string grammar names a code point: the four digits are read, a
// high surrogate is joined to the low one written after it, and the result is
// UTF-8. A lone surrogate stays the code point it names, as it does in a JS
// string.
//
// Every code point below was measured in Chromium 158.0.8127.0 on 27 December
// 2026 by parsing the same JSON text with `JSON.parse`, which is the one path
// the engine already got right.
TEST(a_json_escape_above_u007f_is_the_character_it_names) {
    using namespace litebird;

    const std::string body =
        "{\"ascii\":\"\\u0041\",\"del\":\"\\u007f\",\"c1\":\"\\u0080\",\"eacute\":\"\\u00e9\","
        "\"russian\":\"\\u0416\",\"d7ff\":\"\\u07ff\",\"d800_08\":\"\\u0800\",\"zwsp\":\"\\u200b\","
        "\"cjk\":\"\\u4e2d\",\"fffd\":\"\\ufffd\",\"ffff\":\"\\uffff\",\"pair\":\"\\ud83d\\ude00\","
        "\"lone_high\":\"\\ud83d\",\"lone_low\":\"\\ude00\",\"high_then_a\":\"\\ud83d\\u0041\","
        "\"reversed\":\"\\ude00\\ud83d\",\"nul\":\"\\u0000\",\"unit_sep\":\"\\u001f\","
        "\"quote\":\"\\\"\\\\\\/\\b\\f\\n\\r\\t\",\"plus_bmp\":\"a\\u200bb\"}";

    const int listener = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(listener >= 0);
    int reuse = 1;
    ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    assert(::listen(listener, 4) == 0);
    socklen_t size = sizeof(address);
    assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);
    const int port = ntohs(address.sin_port);
    const std::string response = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " +
                                 std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
    std::thread server([listener, response] {
        for (int round = 0; round < 3; ++round) {
            pollfd waiting{listener, POLLIN, 0};
            if (::poll(&waiting, 1, 3000) <= 0) return;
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
            (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
            ::close(client);
        }
        ::close(listener);
    });
    server.detach();

    const std::string page_url = "http://127.0.0.1:" + std::to_string(port) + "/page.html";
    TestPage page(TestPage::WithUrl{});
    page.document().set_url(page_url);
    page.load("<!doctype html><body></body>");

    page.js.eval(R"JS(
        var failures = [];
        var checks = 0;
        function ok(name, got, want, why) {
            checks++;
            if (got !== want) failures.push(name + ': ' + got + ' not ' + want + ' (' + why + ')');
        }
        function cp(s) { return Array.from(s).map(function (c) { return c.codePointAt(0).toString(16); }).join(','); }
        var want = {
            ascii: '41', del: '7f', c1: '80', eacute: 'e9', russian: '416', d7ff: '7ff',
            d800_08: '800', zwsp: '200b', cjk: '4e2d', fffd: 'fffd', ffff: 'ffff',
            pair: '1f600', lone_high: 'd83d', lone_low: 'de00', high_then_a: 'd83d,41',
            reversed: 'de00,d83d', nul: '0', unit_sep: '1f', quote: '22,5c,2f,8,c,a,d,9',
            plus_bmp: '61,200b,62'
        };
        var json = null, parsed = null;
        var url = location.href.replace(/page\.html$/, 'esc.json');
        fetch(url).then(function (r) { return r.json(); }).then(function (v) {
            json = v;
            return fetch(url);
        }).then(function (r) { return r.text(); }).then(function (text) {
            parsed = JSON.parse(text);
            for (var key in want) ok('json ' + key, cp(json[key]), want[key], 'the escape names a code point');
            for (var k in want) ok('same ' + k, cp(json[k]), cp(parsed[k]), 'and JSON.parse on the same text agrees');
            window.__failures = failures.join('; ');
            window.__checks = checks;
        }, function (err) {
            window.__failures = 'rejected: ' + err;
            window.__checks = checks;
        });
    )JS");

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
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
    assert(checks == 40);
}
