// Phase 1516, finding 1516: `navigator.serviceWorker` registers a script
// (step 2 of docs/tasks/1368-service-workers-do-not-exist.md). The script
// runs on its own thread with its own `self`, `location` and `caches`, its
// `install` and `activate` events are dispatched and waited on, and a
// registered worker that claims its clients is the page's controller.
// Registration is refused across origins, for a wider scope than the script
// is allowed, and for a script that cannot be fetched; the container exists
// only in a trustworthy context.

struct SWTestServer {
    int listener = -1;
    int port = 0;
    std::thread thread;
    // path -> {status line, extra headers, body}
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

    ~SWTestServer() { stop(); }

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

inline std::string sw_run_script(TestPage& page, const std::string& script) {
    page.js.eval("var __out = '';\n(async () => {\n  const log = [];\n  try {\n" +
                 script +
                 "\n  } catch (e) { log.push('FATAL:' + (e && e.name) + ':' + (e && e.message)); }\n"
                 "  __out = log.join('|');\n})();\n");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("__out");
        if (v.type == JsType::String && !v.to_string().empty()) return v.to_string();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return {};
}

TEST(service_workers_register_install_and_activate) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    const std::string worker_script =
        "self.addEventListener('install', (e) => {\n"
        "  e.waitUntil(caches.open('b1').then(c => c.put('https://marker.test/installed', new Response('yes'))));\n"
        "});\n"
        "self.addEventListener('activate', (e) => {\n"
        "  e.waitUntil(clients.claim());\n"
        "});\n";
    const std::string sub_worker_script =
        "self.addEventListener('install', (e) => { e.waitUntil(Promise.resolve()); });\n";

    SWTestServer server;
    server.routes["/page.html"] = {"200 OK", "Content-Type: text/html\r\n", "<!doctype html><body></body>"};
    server.routes["/sw.js"] = {"200 OK", "Content-Type: application/javascript\r\n", worker_script};
    server.routes["/sub/sw2.js"] = {"200 OK", "Content-Type: application/javascript\r\n", sub_worker_script};
    server.routes["/wide.js"] = {"200 OK", "Content-Type: application/javascript\r\nService-Worker-Allowed: /\r\n", sub_worker_script};
    server.routes["/fail.js"] = {"200 OK", "Content-Type: application/javascript\r\n", "throw new Error('boom');\n"};
    server.start();
    const std::string origin = "http://127.0.0.1:" + std::to_string(server.port);
    const std::string page_url = origin + "/page.html";

    // Built, not WithUrl: the build runs before the interpreter is made, so
    // the realm's caches are keyed to this origin from the start (a realm's
    // cache origin is fixed when it is made).
    auto fresh_page = [&](TestPage& page) {
        page.load("<!doctype html><body></body>");
    };

    // 1. The full lifecycle: register resolves with the registration while
    // installing, `ready` waits for the active worker, the install handler's
    // cache write is visible to the page afterwards, and `claim()` makes
    // the worker the page's controller without a reload.
    {
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(page_url); }));
        fresh_page(page);
        const std::string out = sw_run_script(page,
            "log.push('secure=' + isSecureContext);\n"
            "log.push('container=' + typeof navigator.serviceWorker);\n"
            "log.push('ctor=' + typeof ServiceWorker + '/' + typeof ServiceWorkerRegistration);\n"
            "log.push('illegal=' + (() => { try { new ServiceWorker(); return 'no'; } catch (e) { return e.name; } })());\n"
            "if (!navigator.serviceWorker) throw new Error('no container');\n"
            "const reg = await navigator.serviceWorker.register('/sw.js');\n"
            "log.push('scope=' + reg.scope);\n"
            "log.push('states0=' + (reg.installing && reg.installing.state) + '/' + (reg.active && reg.active.state) + '/' + (reg.waiting && reg.waiting.state));\n"
            "const ready = await navigator.serviceWorker.ready;\n"
            "log.push('readySame=' + (ready === reg));\n"
            "log.push('states1=' + (reg.installing && reg.installing.state) + '/' + (reg.active && reg.active.state) + '/' + (reg.waiting && reg.waiting.state));\n"
            "log.push('scriptURL=' + (reg.active && reg.active.scriptURL));\n"
            "log.push('controller=' + (navigator.serviceWorker.controller && navigator.serviceWorker.controller.state));\n"
            "const c = await caches.open('b1');\n"
            "const m = await c.match('https://marker.test/installed');\n"
            "log.push('installed=' + (m && await m.text()));\n"
            "const got = await navigator.serviceWorker.getRegistration();\n"
            "log.push('getReg=' + (got === reg));\n"
            "const all = await navigator.serviceWorker.getRegistrations();\n"
            "log.push('all=' + all.length);\n");
        assert(out.find("secure=true") != std::string::npos);
        assert(out.find("container=object") != std::string::npos);
        assert(out.find("ctor=function/function") != std::string::npos);
        assert(out.find("illegal=TypeError") != std::string::npos);
        assert(out.find("scope=" + origin + "/") != std::string::npos);
        // At register-resolution the worker is on its own thread, racing
        // this page, and the three slot reads and the state read above
        // are separate JS reads, each truthful at its instant: under
        // load they can tear across the activation publish, so the
        // installing worker's state may already read "activated" while
        // the active slot still reads empty, or the active slot may
        // fill while the installing read still holds the worker. What
        // must hold regardless: waiting is never set here, the active
        // slot is empty or holds the activated worker (never a worker
        // still installing/activating, never redundant), and the
        // installing slot is empty only once the active slot holds the
        // worker. states1 below, after `ready`, is the strict check.
        assert(out.find("states0=installing/null/null") != std::string::npos ||
               out.find("states0=activating/null/null") != std::string::npos ||
               out.find("states0=activated/null/null") != std::string::npos ||
               out.find("states0=installing/activated/null") != std::string::npos ||
               out.find("states0=activating/activated/null") != std::string::npos ||
               out.find("states0=activated/activated/null") != std::string::npos ||
               out.find("states0=null/activated/null") != std::string::npos);
        assert(out.find("readySame=true") != std::string::npos);
        assert(out.find("states1=null/activated/null") != std::string::npos);
        assert(out.find("scriptURL=" + origin + "/sw.js") != std::string::npos);
        assert(out.find("controller=activated") != std::string::npos);
        assert(out.find("installed=yes") != std::string::npos);
        assert(out.find("getReg=true") != std::string::npos);
        assert(out.find("all=1") != std::string::npos);
    }

    // 2. Scopes: a script may widen its scope with the header, and a scope
    // wider than the maximum allowed path is refused.
    {
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(page_url); }));
        fresh_page(page);
        const std::string out = sw_run_script(page,
            "const reg = await navigator.serviceWorker.register('/wide.js', { scope: '/' });\n"
            "log.push('wide=' + reg.scope);\n"
            "try {\n"
            "  await navigator.serviceWorker.register('/sub/sw2.js', { scope: '/' });\n"
            "  log.push('esc=no');\n"
            "} catch (e) { log.push('esc=' + e.name + ':' + e.message); }\n");
        assert(out.find("wide=" + origin + "/") != std::string::npos);
        assert(out.find("esc=TypeError:") != std::string::npos);
        assert(out.find("not under the maximum scope allowed") != std::string::npos);
    }

    // 3. Refusals: a script that cannot be fetched, one that throws while
    // running, and a cross-origin script URL.
    {
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(page_url); }));
        fresh_page(page);
        const std::string out = sw_run_script(page,
            "try {\n"
            "  await navigator.serviceWorker.register('/missing.js');\n"
            "  log.push('a=no');\n"
            "} catch (e) { log.push('a=' + e.name + ':' + e.message); }\n"
            "try {\n"
            "  await navigator.serviceWorker.register('/fail.js');\n"
            "  log.push('b=no');\n"
            "} catch (e) { log.push('b=' + e.name + ':' + e.message); }\n"
            "try {\n"
            "  await navigator.serviceWorker.register('https://other.example/sw.js');\n"
            "  log.push('c=no');\n"
            "} catch (e) { log.push('c=' + e.name + ':' + e.message); }\n");
        assert(out.find("a=TypeError:") != std::string::npos);
        assert(out.find("bad script") != std::string::npos);
        assert(out.find("b=TypeError:") != std::string::npos);
        assert(out.find("evaluating the script") != std::string::npos);
        assert(out.find("c=TypeError:") != std::string::npos);
        assert(out.find("must be same-origin") != std::string::npos);
    }

    server.stop();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
