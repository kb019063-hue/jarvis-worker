// Phase 1576, finding 1576: service workers exchange messages with
// their clients (step 5 of
// docs/tasks/1368-service-workers-do-not-exist.md). A page postMessages
// its worker (ServiceWorker.postMessage; the worker's message event
// carries the data, the sender's origin, and the sender as a Client);
// a worker postMessages a client (Client.postMessage; the page's
// container message event carries this worker as its source);
// clients.matchAll/get enumerate the origin's window clients.

struct SWMessageServer {
    int listener = -1;
    int port = 0;
    std::thread thread;
    std::mutex mutex;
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

    ~SWMessageServer() { stop(); }

    void set_route(const std::string& path, const std::string& body) {
        std::lock_guard<std::mutex> lock(mutex);
        routes[path] = {"200 OK", "Content-Type: application/javascript\r\nCache-Control: no-store\r\n", body};
    }

    void set_html(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex);
        routes[path] = {"200 OK", "Content-Type: text/html\r\n", "<!doctype html><body>page</body>"};
    }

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
        {
            std::lock_guard<std::mutex> lock(mutex);
            const auto it = routes.find(path);
            if (it != routes.end()) {
                status = std::get<0>(it->second);
                extra = std::get<1>(it->second);
                body = std::get<2>(it->second);
            }
        }
        std::string response = "HTTP/1.1 " + status + "\r\nContent-Length: " +
                               std::to_string(body.size()) +
                               "\r\nConnection: close\r\n" + extra + "\r\n" + body;
        (void)::send(client, response.data(), response.size(), MSG_NOSIGNAL);
        ::shutdown(client, SHUT_RDWR);
        ::close(client);
    }
};

inline std::string sw_msg_run(TestPage& page, const std::string& script) {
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

inline bool sw_msg_wait(TestPage& page, const std::string& condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("String(" + condition + ")");
        if (v.type == JsType::String && v.to_string() == "true") return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

TEST(service_workers_exchange_messages) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    SWMessageServer server;
    server.set_html("/m2/a.html");
    server.set_html("/m2/b.html");
    server.set_html("/m2/c.html");
    server.set_html("/m3/page.html");
    server.start();
    const std::string origin = "http://127.0.0.1:" + std::to_string(server.port);

    // 1. Page -> worker -> page: the worker's message event carries
    // cloned data, the sender's origin, and the sender as a Client;
    // its reply carries this worker as the container event's source.
    {
        server.set_route("/m1/sw.js",
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('message', (e) => {\n"
            "  const src = e.source;\n"
            "  src.postMessage({echo: e.data, origin: e.origin, srcUrl: src && src.url,\n"
            "                   srcType: src && src.type, srcId: src && src.id, ports: e.ports.length});\n"
            "});\n");
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m1/page.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_msg_run(page,
            "const reg = await navigator.serviceWorker.register('/m1/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "let onReply;\n"
            "const reply = new Promise((res) => { onReply = (e) => res(e); });\n"
            "navigator.serviceWorker.addEventListener('message', onReply);\n"
            "navigator.serviceWorker.controller.postMessage({hello: 'world', n: 42});\n"
            "const e = await reply;\n"
            "log.push('data=' + e.data.echo.hello + ':' + e.data.echo.n);\n"
            "log.push('originHere=' + (e.origin.indexOf('127.0.0.1') >= 0));\n"
            "log.push('originThere=' + (e.data.origin.indexOf('127.0.0.1') >= 0));\n"
            "log.push('srcUrlEnds=' + e.data.srcUrl.endsWith('/m1/page.html'));\n"
            "log.push('srcType=' + e.data.srcType);\n"
            "log.push('srcIdSet=' + (typeof e.data.srcId === 'string' && e.data.srcId.length > 0));\n"
            "log.push('ports=' + e.data.ports);\n"
            "log.push('sourceIsWorker=' + (e.source === reg.active));\n"
            "navigator.serviceWorker.removeEventListener('message', onReply);\n"
            "log.push('unreg=' + (await reg.unregister()) + ':' + reg.active);\n");
        assert(out.find("data=world:42") != std::string::npos);
        assert(out.find("originHere=true") != std::string::npos);
        assert(out.find("originThere=true") != std::string::npos);
        assert(out.find("srcUrlEnds=true") != std::string::npos);
        assert(out.find("srcType=window") != std::string::npos);
        assert(out.find("srcIdSet=true") != std::string::npos);
        assert(out.find("ports=0") != std::string::npos);
        assert(out.find("sourceIsWorker=true") != std::string::npos);
        assert(out.find("unreg=true:null") != std::string::npos);
    }

    // 2. clients.matchAll: controlled clients by default (broadcast
    // reaches both), every window client with includeUncontrolled.
    {
        server.set_route("/m2/sw.js",
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('fetch', (e) => {\n"
            "  const url = e.request.url;\n"
            "  if (url.endsWith('/broadcast')) {\n"
            "    e.respondWith((async () => {\n"
            "      const cs = await clients.matchAll({type: 'window'});\n"
            "      for (const c of cs) c.postMessage('bcast');\n"
            "      return new Response(cs.map((c) => c.url).join(','));\n"
            "    })());\n"
            "  } else if (url.endsWith('/listall')) {\n"
            "    e.respondWith((async () => {\n"
            "      const cs = await clients.matchAll({type: 'window', includeUncontrolled: true});\n"
            "      return new Response(cs.map((c) => c.url).join(','));\n"
            "    })());\n"
            "  }\n"
            "});\n");

        TestPage page_a(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m2/a.html"); }));
        page_a.load("<!doctype html><body></body>");
        std::string out = sw_msg_run(page_a,
            "const reg = await navigator.serviceWorker.register('/m2/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__bcast = 0;\n"
            "window.__onBcast = (e) => { if (e.data === 'bcast') window.__bcast++; };\n"
            "navigator.serviceWorker.addEventListener('message', window.__onBcast);\n"
            "log.push('controlled=' + (navigator.serviceWorker.controller === reg.active));\n");
        assert(out.find("controlled=true") != std::string::npos);

        // B is controlled by its navigation, as in Phase 1516's suite.
        // Its container record outlives the page object (that record
        // is what matchAll reads), so the page is scoped away before
        // C is built: never three pages alive at once.
        {
            const ResourceResponse nav = ResourceLoader::load_navigation(origin + "/m2/b.html");
            assert(nav.success);
            TestPage page_b(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m2/b.html"); }));
            page_b.load("<!doctype html><body></body>");
            page_b.js.eval(
                "window.__bcast = 0;\n"
                "window.__onBcast = (e) => { if (e.data === 'bcast') window.__bcast++; };\n"
                "navigator.serviceWorker.addEventListener('message', window.__onBcast);\n");

            out = sw_msg_run(page_a,
                "let r = await fetch('/m2/broadcast');\n"
                "log.push('urls=' + (await r.text()));\n");
            assert(out.find("FATAL") == std::string::npos);
            assert(out.find("/m2/a.html") != std::string::npos);
            assert(out.find("/m2/b.html") != std::string::npos);
            assert(out.find("/m2/c.html") == std::string::npos);
            assert(sw_msg_wait(page_a, "window.__bcast === 1"));
            assert(sw_msg_wait(page_b, "window.__bcast === 1"));
            page_b.js.eval("navigator.serviceWorker.removeEventListener('message', window.__onBcast);");
        }

        // C exists as a client of this origin but is not controlled:
        // touching its container is enough for the record to exist.
        {
            TestPage page_c(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m2/c.html"); }));
            page_c.load("<!doctype html><body></body>");
            (void)page_c.js.eval("navigator.serviceWorker.controller");

            out = sw_msg_run(page_a,
                "let r = await fetch('/m2/listall');\n"
                "log.push('urls=' + (await r.text()));\n"
                "navigator.serviceWorker.removeEventListener('message', window.__onBcast);\n"
                "await window.__reg.unregister();\n");
            assert(out.find("/m2/a.html") != std::string::npos);
            assert(out.find("/m2/b.html") != std::string::npos);
            assert(out.find("/m2/c.html") != std::string::npos);
        }
    }

    // 3. clients.get returns the matchAll object; a client's fields
    // read as a browser's; focus() lands; FetchEvent.clientId is the
    // client's id; navigate() re-targets the client record.
    {
        server.set_route("/m3/sw.js",
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('fetch', (e) => {\n"
            "  const url = e.request.url;\n"
            "  if (url.endsWith('/inspect')) {\n"
            "    e.respondWith((async () => {\n"
            "      const cs = await clients.matchAll({type: 'window'});\n"
            "      const c = cs.find((x) => x.url.endsWith('/m3/page.html'));\n"
            "      const got = await clients.get(c.id);\n"
            "      const no = await clients.get('no-such-client');\n"
            "      await got.focus();\n"
            "      return new Response(c.id + '|' + (got === c) + '|' + got.type + '|' +\n"
            "        got.frameType + '|' + got.visibilityState + '|' + got.focused + '|' +\n"
            "        String(no) + '|' + e.clientId);\n"
            "    })());\n"
            "  } else if (url.endsWith('/nav')) {\n"
            "    e.respondWith((async () => {\n"
            "      const cs = await clients.matchAll({type: 'window'});\n"
            "      const c = cs.find((x) => x.url.endsWith('/m3/page.html'));\n"
            "      const w = await c.navigate('/m3/elsewhere.html');\n"
            "      return new Response(w.url + '|' + (w === c) + '|' + c.url);\n"
            "    })());\n"
            "  }\n"
            "});\n");
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m3/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_msg_run(page,
            "const reg3 = await navigator.serviceWorker.register('/m3/sw.js');\n"
            "window.__reg = reg3;\n"
            "await navigator.serviceWorker.ready;\n"
            "let r = await fetch('/m3/inspect');\n"
            "log.push('insp=' + (await r.text()));\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(out.find("|true|window|top-level|visible|true|undefined|client-") != std::string::npos);
        {
            // The FetchEvent's clientId is the client's id.
            const std::size_t begin = out.find("insp=");
            assert(begin != std::string::npos);
            const std::string insp = out.substr(begin + 5);
            const std::size_t first_bar = insp.find('|');
            const std::size_t last_bar = insp.rfind('|');
            assert(first_bar != std::string::npos && last_bar != std::string::npos && last_bar > first_bar);
            assert(insp.substr(0, first_bar) == insp.substr(last_bar + 1));
        }
        out = sw_msg_run(page,
            "let r = await fetch('/m3/nav');\n"
            "log.push('nav=' + (await r.text()));\n"
            "await window.__reg.unregister();\n");
        assert(out.find("nav=") != std::string::npos);
        assert(out.find("/m3/elsewhere.html|true|") != std::string::npos);
        {
            std::size_t count = 0;
            for (std::size_t pos = 0; (pos = out.find("/m3/elsewhere.html", pos)) != std::string::npos; ++pos)
                ++count;
            assert(count >= 2);
        }
    }

    // 4. A transferred MessagePort arrives in the worker's message
    // event and carries a message back to the page.
    {
        server.set_route("/m4/sw.js",
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('message', (e) => {\n"
            "  const p = e.ports[0];\n"
            "  e.source.postMessage('ports=' + e.ports.length);\n"
            "  if (p) p.postMessage('port-reply');\n"
            "});\n");
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m4/page.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_msg_run(page,
            "const reg4 = await navigator.serviceWorker.register('/m4/sw.js');\n"
            "window.__reg = reg4;\n"
            "await navigator.serviceWorker.ready;\n"
            "const ch = new MessageChannel();\n"
            "const seen = [];\n"
            "const done = new Promise((res) => {\n"
            "  const check = () => { if (seen.length === 2) res(); };\n"
            "  window.__onData = (e) => { seen.push('data:' + e.data); check(); };\n"
            "  navigator.serviceWorker.addEventListener('message', window.__onData);\n"
            "  ch.port2.onmessage = (e) => { seen.push('port:' + e.data); check(); };\n"
            "});\n"
            "navigator.serviceWorker.controller.postMessage('x', {transfer: [ch.port1]});\n"
            "await done;\n"
            "log.push('seen=' + seen.sort().join(','));\n"
            "navigator.serviceWorker.removeEventListener('message', window.__onData);\n"
            "ch.port2.onmessage = null;\n"
            "await window.__reg.unregister();\n");
        assert(out.find("seen=data:ports=1,port:port-reply") != std::string::npos);
    }

    // 5. After an update takes over, the redundant worker drops its
    // messages silently and the new worker answers instead.
    {
        auto versioned = [](const std::string& v) {
            return std::string(
                       "self.addEventListener('install', () => { self.skipWaiting(); });\n"
                       "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
                       "self.addEventListener('message', (e) => { e.source.postMessage('" +
                       v +
                       ":' + e.data); });\n"
                       "self.addEventListener('fetch', (e) => {\n"
                       "  if (e.request.url.endsWith('/api')) e.respondWith(new Response('" +
                       v +
                       "'));\n});\n");
        };
        server.set_route("/m5/sw.js", versioned("v1"));
        server.set_route("/m5/api", "network-m5");
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/m5/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_msg_run(page,
            "const reg = await navigator.serviceWorker.register('/m5/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "const first = new Promise((res) => { window.__onFirst = (e) => res(e.data); });\n"
            "navigator.serviceWorker.addEventListener('message', window.__onFirst);\n"
            "navigator.serviceWorker.controller.postMessage('a');\n"
            "log.push('reply1=' + (await first));\n");
        assert(out.find("reply1=v1:a") != std::string::npos);

        server.set_route("/m5/sw.js", versioned("v2"));
        out = sw_msg_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_msg_wait(page, "window.__v1 && window.__v1.state === 'redundant'"));

        out = sw_msg_run(page,
            "try { window.__v1.postMessage('b'); log.push('v1post=ok'); }\n"
            "catch (e) { log.push('v1post=' + e.name); }\n"
            "const second = new Promise((res) => { window.__onSecond = (e) => res(e.data); });\n"
            "navigator.serviceWorker.addEventListener('message', window.__onSecond);\n"
            "navigator.serviceWorker.controller.postMessage('c');\n"
            "log.push('reply2=' + (await second));\n"
            "let r = await fetch('/m5/api');\n"
            "log.push('api=' + (await r.text()));\n"
            "navigator.serviceWorker.removeEventListener('message', window.__onFirst);\n"
            "navigator.serviceWorker.removeEventListener('message', window.__onSecond);\n"
            "await window.__reg.unregister();\n");
        assert(out.find("v1post=ok") != std::string::npos);
        assert(out.find("reply2=v2:c") != std::string::npos);
        assert(out.find("api=v2") != std::string::npos);
    }

    server.stop();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
