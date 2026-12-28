// Phase 694, finding 694: fetch network errors reject with TypeError, Response.type is basic/cors.
//
// tools/fuzz/fuzz_network.py measures fetch('/case') against a hostile server that
// answers GARBAGE or a truncated body: the rejection must be TypeError("Network
// request failed") with no internal wording, and a same-origin 200 must resolve
// with Response.type === "basic". The loader's previous rejection leaked
// resp.error_message as a bare string; Response.type was never set.
//
// This suite holds the same verdicts in-process: one server per case, TestPage
// fetch via the real ResourceLoader/fetch path, EventLoop pumped until the promise
// settles, assertions on identity and type.
TEST(fetch_network_error_is_a_type_error) {
    using namespace litebird;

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
        return std::string("127.0.0.1:") + std::to_string(port);
    };

    auto fresh = [] {
        ResourceLoader::clear_http_cache();
        ResourceLoader::clear_http_connection_pool();
    };

    auto fetch_case = [&](const std::string& server_response, std::string& out_result_json) {
        fresh();
        const std::string host = serve(server_response, 1);
        const std::string page_url = "http://" + host + "/page.html";

        TestPage page(TestPage::WithUrl{});
        page.document().set_url(page_url);
        page.load("<!doctype html><body></body>");

        // Build JS that fetches http://host/case (same origin as page)
        const std::string fetch_url = "http://" + host + "/case";
        std::string js_code =
            "var __fetchResult = null;\n"
            "fetch('" + fetch_url + "').then(function(r){\n"
            "  Promise.all([r.status, r.ok, r.type, r.url, r.headers.get('content-type'), r.text()]).then(function(vals){\n"
            "    __fetchResult = JSON.stringify({resolved:true, status:vals[0], ok:vals[1], type:vals[2], url:vals[3], ct:vals[4], text:vals[5]});\n"
            "  }, function(e){ __fetchResult = JSON.stringify({resolved:false, bodyError:String(e)}); });\n"
            "}, function(e){\n"
            "  try {\n"
            "    __fetchResult = JSON.stringify({resolved:false, isTypeError: (e instanceof TypeError), name: (e && e.name)||'', message: (e && e.message)||'', str:String(e), typeof_e: typeof e});\n"
            "  } catch(ex){ __fetchResult = JSON.stringify({resolved:false, ex:String(ex)}); }\n"
            "});\n";
        page.js.eval(js_code);

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
            JsValue v = page.js.eval("__fetchResult");
            if (!v.is_nullish() && v.type == JsType::String) {
                std::string s = v.to_string();
                if (!s.empty() && s != "null") {
                    out_result_json = s;
                    return true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    };

    // ---- garbage status line rejects with TypeError("Network request failed") ----
    {
        std::string json;
        bool ok = fetch_case("GARBAGE\r\n\r\n", json);
        assert(ok);
        // Expect rejection, isTypeError true, message exactly "Network request failed"
        assert(json.find("\"resolved\":false") != std::string::npos);
        assert(json.find("\"isTypeError\":true") != std::string::npos);
        assert(json.find("\"name\":\"TypeError\"") != std::string::npos);
        assert(json.find("\"message\":\"Network request failed\"") != std::string::npos);
        assert(json.find("\"typeof_e\":\"object\"") != std::string::npos);
        // Must not leak internal wording
        assert(json.find("Malformed") == std::string::npos);
        assert(json.find("GARBAGE") == std::string::npos);
        // String(e) should be "TypeError: Network request failed"
        assert(json.find("TypeError: Network request failed") != std::string::npos);
    }

    // ---- truncated body rejects the same way ----
    {
        std::string json;
        bool ok = fetch_case("HTTP/1.1 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\nNETFUZ", json);
        assert(ok);
        assert(json.find("\"resolved\":false") != std::string::npos);
        assert(json.find("\"isTypeError\":true") != std::string::npos);
        assert(json.find("\"message\":\"Network request failed\"") != std::string::npos);
        assert(json.find("Truncated") == std::string::npos);
        assert(json.find("Malformed") == std::string::npos);
    }

    // ---- same-origin 200 resolves with type basic ----
    {
        std::string json;
        bool ok = fetch_case("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 14\r\nConnection: close\r\n\r\nNETFUZZ-MARKER", json);
        assert(ok);
        assert(json.find("\"resolved\":true") != std::string::npos);
        assert(json.find("\"status\":200") != std::string::npos);
        assert(json.find("\"ok\":true") != std::string::npos);
        assert(json.find("\"type\":\"basic\"") != std::string::npos);
        assert(json.find("NETFUZZ-MARKER") != std::string::npos);
    }

    fresh();
}
