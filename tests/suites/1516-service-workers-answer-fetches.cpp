// Phase 1516 (step 3), finding 1516: a controlled client's fetches are asked of its
// service worker first (step 3 of
// docs/tasks/1368-service-workers-do-not-exist.md). fetch() calls,
// subresources and navigations dispatch a FetchEvent to the active
// worker; respondWith answers, a promise may answer, a rejection is a
// network error, and no answer falls through to the network.

struct SWFetchServer {
    int listener = -1;
    int port = 0;
    std::thread thread;
    std::map<std::string, std::tuple<std::string, std::string, std::string>> routes;

    void start() {
        listener = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(listener >= 0);
        int reuse = 1;
        ::setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        assert(::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
        assert(::listen(listener, 32) == 0);
        socklen_t size = sizeof(address);
        assert(::getsockname(listener, reinterpret_cast<sockaddr*>(&address), &size) == 0);
        port = ntohs(address.sin_port);
        thread = std::thread([this] { serve_loop(); });
    }

    void stop() {
        if (listener >= 0) {
            ::shutdown(listener, SHUT_RDWR);
            ::close(listener);
            listener = -1;
        }
        if (thread.joinable()) thread.join();
    }

    ~SWFetchServer() { stop(); }

    void serve_loop() {
        for (;;) {
            pollfd waiting{listener, POLLIN, 500};
            const int ready = ::poll(&waiting, 1, 500);
            if (ready < 0) return;
            if (ready == 0) {
                if (listener < 0) return;
                continue;
            }
            const int client = ::accept(listener, nullptr, nullptr);
            if (client < 0) continue;
            std::thread([this, client] { handle(client); }).detach();
        }
    }

    void handle(int client) {
        timeval deadline{5, 0};
        ::setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &deadline, sizeof(deadline));
        std::string request;
        char one = 0;
        while (request.size() < 16384 && ::recv(client, &one, 1, 0) == 1) {
            request += one;
            if (request.size() >= 4 && request.compare(request.size() - 4, 4, "\r\n\r\n") == 0) break;
        }
        std::string path = "/missing";
        {
            const auto line_end = request.find("\r\n");
            const std::string line = request.substr(0, line_end);
            const auto sp1 = line.find(' ');
            const auto sp2 = line.find(' ', sp1 + 1);
            if (sp1 != std::string::npos && sp2 != std::string::npos)
                path = line.substr(sp1 + 1, sp2 - sp1 - 1);
            const auto q = path.find('?');
            if (q != std::string::npos) path.resize(q);
        }
        std::string status = "404 Not Found";
        std::string extra;
        std::string body = "nope";
        const auto it = routes.find(path);
        if (it != routes.end()) {
            status = std::get<0>(it->second);
            extra = std::get<1>(it->second);
            body = std::get<2>(it->second);
        }
        std::string response = "HTTP/1.1 " + status + "\r\nContent-Length: " +
                               std::to_string(body.size()) +
                               "\r\nConnection: close\r\n" + extra + "\r\n" + body;
        (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
        ::shutdown(client, SHUT_RDWR);
        ::close(client);
    }
};

inline std::string sw_fetch_run(TestPage& page, const std::string& script) {
    page.js.eval("var __out = '';\n(async () => {\n  const log = [];\n  try {\n" +
                 script +
                 "\n  } catch (e) { log.push('FATAL:' + (e && e.name) + ':' + (e && e.message)); }\n"
                 "  __out = log.join('|');\n})();\n");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("__out");
        if (v.type == JsType::String && !v.to_string().empty()) return v.to_string();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return {};
}

TEST(service_workers_answer_fetches) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    const std::string worker_script =
        "self.addEventListener('install', (e) => { e.waitUntil(Promise.resolve()); });\n"
        "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
        "self.addEventListener('fetch', (e) => {\n"
        "  const url = e.request.url;\n"
        "  if (url.endsWith('/echo')) {\n"
        "    e.respondWith((async () => {\n"
        "      const text = await e.request.text();\n"
        "      return new Response(e.request.method + ':' + text);\n"
        "    })());\n"
        "  } else if (url.endsWith('/api/data')) {\n"
        "    e.respondWith(new Response('from-sw', {status: 201, headers: {'x-sw': 'yes'}}));\n"
        "  } else if (url.endsWith('/sub.js')) {\n"
        "    e.respondWith(new Response(\"window.__sub = 'sw';\"));\n"
        "  } else if (url.endsWith('/boom')) {\n"
        "    e.respondWith(Promise.reject(new Error('nope')));\n"
        "  } else if (url.endsWith('/real')) {\n"
        "    e.respondWith(fetch('/real'));\n"
        "  } else if (url.endsWith('/twice')) {\n"
        "    let second = 'none';\n"
        "    const p = (async () => { await Promise.resolve(); return new Response('second=' + second); })();\n"
        "    e.respondWith(p);\n"
        "    try { e.respondWith(new Response('x')); } catch (err) { second = err.name; }\n"
        "  } else if (url.endsWith('/late')) {\n"
        "    (async () => {\n"
        "      await Promise.resolve();\n"
        "      try { e.respondWith(new Response('late')); } catch (err) {}\n"
        "    })();\n"
        "  } else if (url.endsWith('/nav.html')) {\n"
        "    e.respondWith(new Response('<html><body>sw-nav</body></html>', {headers: {'content-type': 'text/html'}}));\n"
        "  }\n"
        "});\n";

    SWFetchServer server;
    server.routes["/page.html"] = {"200 OK", "Content-Type: text/html\r\n", "<!doctype html><body>page</body>"};
    server.routes["/sw.js"] = {"200 OK", "Content-Type: application/javascript\r\n", worker_script};
    server.routes["/api/data"] = {"200 OK", "Content-Type: text/plain\r\n", "from-network"};
    server.routes["/api/data2"] = {"200 OK", "Content-Type: text/plain\r\n", "network-data2"};
    server.routes["/real"] = {"200 OK", "Content-Type: text/plain\r\n", "real-body"};
    server.routes["/sub.js"] = {"200 OK", "Content-Type: application/javascript\r\n", "window.__sub = 'network';"};
    server.routes["/boom"] = {"200 OK", "Content-Type: text/plain\r\n", "network-boom"};
    server.routes["/twice"] = {"200 OK", "Content-Type: text/plain\r\n", "network-twice"};
    server.routes["/late"] = {"200 OK", "Content-Type: text/plain\r\n", "network-late"};
    server.routes["/echo"] = {"200 OK", "Content-Type: text/plain\r\n", "network-echo"};
    server.routes["/nav.html"] = {"200 OK", "Content-Type: text/html\r\n", "<html><body>network-nav</body></html>"};
    server.routes["/nav2.html"] = {"200 OK", "Content-Type: text/html\r\n", "<html><body>network-nav2</body></html>"};
    server.routes["/subpage.html"] = {"200 OK", "Content-Type: text/html\r\n", "<!doctype html><body>subpage</body>"};
    server.start();
    const std::string origin = "http://127.0.0.1:" + std::to_string(server.port);

    // 1. fetch() from a controlled page: answered, passed through,
    // fallen through, refused, and the respondWith discipline.
    {
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/page.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_fetch_run(page,
            "const reg = await navigator.serviceWorker.register('/sw.js');\n"
            "const ready = await navigator.serviceWorker.ready;\n"
            "log.push('active=' + (ready.active && ready.active.state));\n"
            "log.push('controller=' + (navigator.serviceWorker.controller && navigator.serviceWorker.controller.state));\n"
            "let r = await fetch('/api/data');\n"
            "log.push('api=' + r.status + ':' + (await r.text()) + ':' + r.headers.get('x-sw'));\n"
            "r = await fetch('/api/data2');\n"
            "log.push('net=' + (await r.text()));\n"
            "r = await fetch('/real');\n"
            "log.push('real=' + (await r.text()));\n"
            "r = await fetch('/echo', {method: 'POST', body: 'payload'});\n"
            "log.push('echo=' + (await r.text()));\n"
            "try { await fetch('/boom'); log.push('boom=no'); } catch (e) { log.push('boom=' + e.name); }\n"
            "r = await fetch('/twice');\n"
            "log.push('twice=' + (await r.text()));\n"
            "r = await fetch('/late');\n"
            "log.push('late=' + (await r.text()));\n");
        assert(out.find("active=activated") != std::string::npos);
        assert(out.find("controller=activated") != std::string::npos);
        assert(out.find("api=201:from-sw:yes") != std::string::npos);
        assert(out.find("net=network-data2") != std::string::npos);
        assert(out.find("real=real-body") != std::string::npos);
        assert(out.find("echo=POST:payload") != std::string::npos);
        assert(out.find("boom=TypeError") != std::string::npos);
        assert(out.find("twice=second=InvalidStateError") != std::string::npos);
        assert(out.find("late=network-late") != std::string::npos);
    }

    // 2. A subresource of a controlled page is asked about too: the
    // navigation marked /subpage.html controlled, and its script came
    // from the worker, not the network.
    {
        const ResourceResponse nav = ResourceLoader::load_navigation(origin + "/subpage.html");
        assert(nav.success);
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/subpage.html"); }));
        page.load("<!doctype html><body><script src=\"/sub.js\"></script></body>");
        assert(page.js.eval("window.__sub").to_string() == "sw");
    }

    // 3. Navigations: answered by the worker whose scope covers them,
    // and a fallthrough navigation still leaves its client controlled.
    {
        const ResourceResponse nav = ResourceLoader::load_navigation(origin + "/nav.html");
        assert(nav.success);
        assert(nav.body.find("sw-nav") != std::string::npos);

        const ResourceResponse nav2 = ResourceLoader::load_navigation(origin + "/nav2.html");
        assert(nav2.success);
        assert(nav2.body.find("network-nav2") != std::string::npos);

        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/nav2.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_fetch_run(page,
            "let r = await fetch('/api/data');\n"
            "log.push('marked=' + (await r.text()));\n");
        assert(out.find("marked=from-sw") != std::string::npos);
    }

    // 4. An uncontrolled page's fetch is not asked about.
    {
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/other.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_fetch_run(page,
            "log.push('controller=' + String(navigator.serviceWorker.controller));\n"
            "let r = await fetch('/api/data');\n"
            "log.push('data=' + (await r.text()));\n");
        assert(out.find("controller=null") != std::string::npos);
        assert(out.find("data=from-network") != std::string::npos);
    }

    server.stop();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
