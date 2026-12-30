// Phase 1634, finding 1634: service workers and their caches survive
// a restart (step 6 of docs/tasks/1368-service-workers-do-not-exist.md).
// With a persistence directory set, registrations (active and waiting
// workers, from their saved bytes) and caches are written under one
// directory per origin and read back by restart_service_worker_storage
// -- this suite's simulated restart, which terminates every worker
// thread, drops the in-memory registries and reloads from disk. The
// per-origin quota is measured too.

struct SWRestartServer {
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

    ~SWRestartServer() { stop(); }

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

inline std::string sw_restart_run(TestPage& page, const std::string& script) {
    page.js.eval("var __out = '';\n(async () => {\n  const log = [];\n  try {\n" +
                 script +
                 "\n  } catch (e) { log.push('FATAL:' + (e && e.name) + ':' + (e && e.message)); }\n"
                 "  __out = log.join('|');\n})();\n");
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(90);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("__out");
        if (v.type == JsType::String && !v.to_string().empty()) return v.to_string();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return {};
}

inline bool sw_restart_wait(TestPage& page, const std::string& condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("String(" + condition + ")");
        if (v.type == JsType::String && v.to_string() == "true") return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

TEST(service_workers_survive_a_restart) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    SWRestartServer server;
    server.set_html("/d1/page.html");
    server.set_html("/d2/page.html");
    server.start();
    const std::string origin = "http://127.0.0.1:" + std::to_string(server.port);

    const uint64_t saved_limit = cache_storage_origin_limit();
    const std::filesystem::path persist_dir =
        std::filesystem::temp_directory_path() / ("litebird-sw1634-" + std::to_string(server.port));
    std::filesystem::remove_all(persist_dir);
    enable_service_worker_persistence(persist_dir.string());

    // 1. A registration and its caches survive: after the restart a
    // fresh page finds the registration (no re-register), the
    // restored active worker answers fetches, the caches hold what
    // the worker and the page put in them, and update() against the
    // saved bytes is a no-op.
    {
        server.set_route("/d1/sw.js",
            "self.addEventListener('activate', (e) => {\n"
            "  e.waitUntil((async () => {\n"
            "    const c = await caches.open('v1');\n"
            "    await c.put('/from-worker', new Response('worker-cached'));\n"
            "    await clients.claim();\n"
            "  })());\n"
            "});\n"
            "self.addEventListener('fetch', (e) => {\n"
            "  if (e.request.url.endsWith('/data')) e.respondWith(new Response('sw-answer'));\n"
            "});\n");
        std::string out;
        {
            TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d1/page.html"); }));
            page.load("<!doctype html><body></body>");
            out = sw_restart_run(page,
                "const reg = await navigator.serviceWorker.register('/d1/sw.js');\n"
                "await navigator.serviceWorker.ready;\n"
                "log.push('controlled=' + (navigator.serviceWorker.controller === reg.active));\n"
                "let answer = '';\n"
                "for (let i = 0; i < 10 && answer !== 'sw-answer'; i++) {\n"
                "  const rr = await fetch('/d1/data');\n"
                "  answer = await rr.text();\n"
                "}\n"
                "log.push('fetch=' + answer);\n"
                "const c = await caches.open('v1');\n"
                "await c.put('/from-page', new Response('page-cached'));\n");
            assert(out.find("FATAL") == std::string::npos);
            assert(out.find("controlled=true") != std::string::npos);
            assert(out.find("fetch=sw-answer") != std::string::npos);
        }
        // On disk: one origin directory holding both files.
        int origin_dirs = 0;
        bool saw_registration = false, saw_caches = false;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(persist_dir)) {
            if (entry.is_directory()) ++origin_dirs;
            if (entry.path().filename() == "registration.bin") saw_registration = true;
            if (entry.path().filename() == "caches.bin") saw_caches = true;
        }
        assert(origin_dirs == 1);
        assert(saw_registration && saw_caches);

        restart_service_worker_storage();

        const ResourceResponse nav = ResourceLoader::load_navigation(origin + "/d1/page.html");
        assert(nav.success);
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d1/page.html"); }));
        page.load("<!doctype html><body></body>");
        assert(sw_restart_wait(page,
            "navigator.serviceWorker.controller && navigator.serviceWorker.controller.state === 'activated'"));
        out = sw_restart_run(page,
            "const regs = await navigator.serviceWorker.getRegistrations();\n"
            "log.push('regs=' + regs.length + ':' + (regs[0] && regs[0].scope) + ':' +\n"
            "  (regs[0] && regs[0].active && regs[0].active.state) + ':' +\n"
            "  (regs[0] && regs[0].active && regs[0].active.scriptURL.endsWith('/d1/sw.js')));\n"
            "let answer = '';\n"
            "for (let i = 0; i < 10 && answer !== 'sw-answer'; i++) {\n"
            "  const rr = await fetch('/d1/data');\n"
            "  answer = await rr.text();\n"
            "}\n"
            "log.push('fetch=' + answer);\n"
            "const names = await caches.keys();\n"
            "log.push('caches=' + names.join(','));\n"
            "const c = await caches.open('v1');\n"
            "log.push('w=' + (await (await c.match('/from-worker')).text()));\n"
            "log.push('p=' + (await (await c.match('/from-page')).text()));\n"
            "await regs[0].update();\n"
            "log.push('updated=' + regs[0].active.state + ':' + regs[0].waiting);\n"
            "await regs[0].unregister();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(out.find("regs=1:") != std::string::npos);
        assert(out.find("/d1/") != std::string::npos);
        assert(out.find(":activated:true") != std::string::npos);
        assert(out.find("fetch=sw-answer") != std::string::npos);
        assert(out.find("caches=v1") != std::string::npos);
        assert(out.find("w=worker-cached") != std::string::npos);
        assert(out.find("p=page-cached") != std::string::npos);
        assert(out.find("updated=activated:null") != std::string::npos);
    }

    // 2. A waiting worker survives too, in its slot: after the
    // restart the registration still has its v1 active and its v2
    // waiting, both from their saved bytes.
    {
        server.set_route("/d2/sw.js",
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('fetch', (e) => {\n"
            "  if (e.request.url.endsWith('/data')) e.respondWith(new Response('v1'));\n"
            "});\n");
        {
            TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d2/page.html"); }));
            page.load("<!doctype html><body></body>");
            std::string out = sw_restart_run(page,
                "const reg = await navigator.serviceWorker.register('/d2/sw.js');\n"
                "await navigator.serviceWorker.ready;\n"
                "window.__reg = reg;\n"
                "log.push('controlled=' + (navigator.serviceWorker.controller === reg.active));\n");
            assert(out.find("controlled=true") != std::string::npos);
            server.set_route("/d2/sw.js",
                "self.addEventListener('fetch', (e) => {\n"
                "  if (e.request.url.endsWith('/data')) e.respondWith(new Response('v2'));\n"
                "});\n");
            out = sw_restart_run(page,
                "await window.__reg.update();\n"
                "log.push('updated=true');\n");
            assert(out.find("updated=true") != std::string::npos);
            // The new worker installs after update()'s promise: poll
            // for the waiting slot, as Phase 1542's suite does.
            assert(sw_restart_wait(page,
                "window.__reg.waiting && window.__reg.waiting.state === 'installed'"));
        }

        restart_service_worker_storage();

        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d2/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_restart_run(page,
            "window.__regs = await navigator.serviceWorker.getRegistrations();\n"
            "log.push('regs=' + window.__regs.length);\n");
        assert(out.find("regs=1") != std::string::npos);
        assert(sw_restart_wait(page,
            "__regs[0].active && __regs[0].active.state === 'activated' &&"
            " __regs[0].waiting && __regs[0].waiting.state === 'installed'"));
        out = sw_restart_run(page,
            "log.push('slots=' + __regs[0].active.state + ':' + __regs[0].waiting.state + ':' +\n"
            "  __regs[0].waiting.scriptURL.endsWith('/d2/sw.js'));\n"
            "await __regs[0].unregister();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(out.find("slots=activated:installed:true") != std::string::npos);
    }

    // 3. The quota: a put past the per-origin limit rejects with
    // QuotaExceededError and stores nothing; a small one fits; a
    // second that would cross the limit does not. Its own origin
    // (its own server), so the counts are this block's alone.
    {
        SWRestartServer fresh;
        fresh.start();
        const std::string fresh_origin = "http://127.0.0.1:" + std::to_string(fresh.port);
        set_service_worker_storage_limit(256);
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(fresh_origin + "/q/page.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_restart_run(page,
            "const c = await caches.open('quota');\n"
            "try { await c.put('/big', new Response('x'.repeat(200))); log.push('big=stored'); }\n"
            "catch (e) { log.push('big=' + e.name); }\n"
            "try { await c.put('/small', new Response('ok')); log.push('small=stored'); }\n"
            "catch (e) { log.push('small=' + e.name); }\n"
            "try { await c.put('/small2', new Response('y'.repeat(100))); log.push('small2=stored'); }\n"
            "catch (e) { log.push('small2=' + e.name); }\n"
            "const m = await c.match('/small');\n"
            "const b = await c.match('/big');\n"
            "log.push('match=' + (m ? await m.text() : 'none') + ':' + (b ? 'present' : 'none'));\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(out.find("big=QuotaExceededError") != std::string::npos);
        assert(out.find("small=stored") != std::string::npos);
        assert(out.find("small2=QuotaExceededError") != std::string::npos);
        assert(out.find("match=ok:none") != std::string::npos);
        set_service_worker_storage_limit(saved_limit);
    }

    // 4. Caches persist with no registration at all, and a deletion
    // persists too.
    {
        {
            TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d1/page.html"); }));
            page.load("<!doctype html><body></body>");
            const std::string out = sw_restart_run(page,
                "const c = await caches.open('keep');\n"
                "await c.put('/persisted', new Response('kept'));\n"
                "log.push('put=done');\n");
            assert(out.find("put=done") != std::string::npos);
        }
        restart_service_worker_storage();
        {
            TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d1/page.html"); }));
            std::string out = sw_restart_run(page,
                "const c = await caches.open('keep');\n"
                "const m = await c.match('/persisted');\n"
                "log.push('match=' + (m ? await m.text() : 'none'));\n"
                "log.push('del=' + (await caches.delete('keep')));\n");
            assert(out.find("match=kept") != std::string::npos);
            assert(out.find("del=true") != std::string::npos);
        }
        restart_service_worker_storage();
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/d1/page.html"); }));
        const std::string out = sw_restart_run(page,
            "log.push('has=' + (await caches.has('keep')));\n");
        assert(out.find("has=false") != std::string::npos);
    }

    enable_service_worker_persistence("");
    std::filesystem::remove_all(persist_dir);
}
