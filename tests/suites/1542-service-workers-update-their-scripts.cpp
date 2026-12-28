// Phase 1542, finding 1542: a service worker updates from the network
// (step 4 of docs/tasks/1368-service-workers-do-not-exist.md).
// registration.update() (and a re-register) fetch the script -- and
// what the newest worker imported -- and byte-compare with it:
// unchanged bytes are a no-op (no updatefound, same workers), changed
// bytes install a new worker (updatefound, statechanges), which
// activates at once when the active worker controls no client and
// otherwise waits behind it (a newer update replaces the waiting
// worker); a claimed takeover fires controllerchange. A failed fetch
// rejects update(); a changed script that throws leaves the old
// worker active.

struct SWUpdateServer {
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

    ~SWUpdateServer() { stop(); }

    // Routes change between an update's fetches, on the test thread
    // while handlers read them on theirs. Script routes are no-store
    // so a changed script is never answered from the HTTP cache.
    void set_route(const std::string& path, const std::string& body) {
        std::lock_guard<std::mutex> lock(mutex);
        routes[path] = {"200 OK", "Content-Type: application/javascript\r\nCache-Control: no-store\r\n", body};
    }

    void erase_route(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex);
        routes.erase(path);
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

inline std::string sw_update_run(TestPage& page, const std::string& script) {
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

// Poll a JS condition (which must evaluate to the string "true") while
// worker threads settle their lifecycle on their own loops.
inline bool sw_update_wait(TestPage& page, const std::string& condition) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (std::chrono::steady_clock::now() < deadline) {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        JsValue v = page.js.eval("String(" + condition + ")");
        if (v.type == JsType::String && v.to_string() == "true") return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

TEST(service_workers_update_their_scripts) {
    using namespace litebird;

    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();

    // A worker answering /api with `answer`. skipWaiting: install calls
    // it. claim: activate takes control of in-scope clients.
    auto sw_script = [](const std::string& answer, bool skip, bool claim) {
        std::string script;
        if (skip)
            script += "self.addEventListener('install', () => { self.skipWaiting(); });\n";
        if (claim)
            script += "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n";
        script += "self.addEventListener('fetch', (e) => {\n"
                  "  if (e.request.url.endsWith('/api')) e.respondWith(new Response('" +
                  answer + "'));\n});\n";
        return script;
    };

    SWUpdateServer server;
    server.set_route("/b1/api", "network-b1");
    server.set_route("/b2/api", "network-b2");
    server.set_route("/b3/api", "network-b3");
    server.set_route("/b4/api", "network-b4");
    server.set_route("/b5/api", "network-b5");
    server.set_route("/b6/api", "network-b6");
    server.start();
    const std::string origin = "http://127.0.0.1:" + std::to_string(server.port);

    // 1. Unchanged bytes: update() and a re-register are no-ops -- no
    // updatefound, the same active worker, nothing installing.
    {
        server.set_route("/b1/sw.js", sw_script("one", true, true));
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b1/page.html"); }));
        page.load("<!doctype html><body></body>");
        const std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b1/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "log.push('updateType=' + typeof reg.update);\n"
            "let found = 0;\n"
            "reg.addEventListener('updatefound', () => { found++; });\n"
            "const v1 = reg.active;\n"
            "log.push('active1=' + (v1 && v1.state));\n"
            "await reg.update();\n"
            "log.push('found=' + found);\n"
            "log.push('activeSame=' + (reg.active === v1));\n"
            "log.push('installing=' + reg.installing);\n"
            "const reg2 = await navigator.serviceWorker.register('/b1/sw.js');\n"
            "log.push('reregSame=' + (reg2 === reg) + ':found=' + found);\n");
        assert(out.find("updateType=function") != std::string::npos);
        assert(out.find("active1=activated") != std::string::npos);
        assert(out.find("found=0") != std::string::npos);
        assert(out.find("activeSame=true") != std::string::npos);
        assert(out.find("installing=null") != std::string::npos);
        assert(out.find("reregSame=true:found=0") != std::string::npos);
    }

    // 2. Changed bytes with skipWaiting + claim: updatefound fires,
    // the old worker goes redundant, the page is told (controller-
    // change), and the new worker answers.
    {
        server.set_route("/b2/sw.js", sw_script("one", true, true));
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b2/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b2/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "window.__found = 0;\n"
            "window.__cc = 0;\n"
            "reg.addEventListener('updatefound', () => { window.__found++; window.__lastInstalling = reg.installing; });\n"
            "navigator.serviceWorker.addEventListener('controllerchange', () => { window.__cc++; });\n"
            "let r = await fetch('/b2/api');\n"
            "log.push('before=' + (await r.text()));\n");
        assert(out.find("before=one") != std::string::npos);

        server.set_route("/b2/sw.js", sw_script("two", true, true));
        out = sw_update_run(page,
            "await window.__reg.update();\n"
            "log.push('installing=' + String(window.__reg.installing));\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(out.find("installing=[object ServiceWorker]") != std::string::npos);
        // The listener runs as a task on this loop, after update()'s
        // own continuation: wait for it rather than reading it at once.
        assert(sw_update_wait(page, "String(window.__found) === '1'"));

        assert(sw_update_wait(page, "window.__v1 && window.__v1.state === 'redundant'"));
        out = sw_update_run(page,
            "log.push('activeState=' + (window.__reg.active && window.__reg.active.state));\n"
            "log.push('controllerIsActive=' + (navigator.serviceWorker.controller === window.__reg.active));\n"
            "log.push('cc=' + window.__cc);\n"
            "let r = await fetch('/b2/api');\n"
            "log.push('after=' + (await r.text()));\n");
        assert(out.find("activeState=activated") != std::string::npos);
        assert(out.find("controllerIsActive=true") != std::string::npos);
        assert(out.find("cc=1") != std::string::npos);
        assert(out.find("after=two") != std::string::npos);
    }

    // 3. Without skipWaiting, a changed script waits behind the active
    // worker while it still controls this page; a second update
    // replaces the waiting worker (which goes redundant).
    {
        server.set_route("/b3/sw.js", sw_script("one", false, true));
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b3/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b3/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "let r = await fetch('/b3/api');\n"
            "log.push('before=' + (await r.text()));\n");
        assert(out.find("before=one") != std::string::npos);

        server.set_route("/b3/sw.js", sw_script("two", false, true));
        out = sw_update_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_update_wait(page,
            "window.__reg.waiting && window.__reg.waiting.state === 'installed' && "
            "window.__reg.active === window.__v1"));
        out = sw_update_run(page,
            "window.__v2 = window.__reg.waiting;\n"
            "let r = await fetch('/b3/api');\n"
            "log.push('whileWaiting=' + (await r.text()));\n");
        assert(out.find("whileWaiting=one") != std::string::npos);

        server.set_route("/b3/sw.js", sw_script("three", false, true));
        out = sw_update_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_update_wait(page,
            "window.__v2 && window.__v2.state === 'redundant' && "
            "window.__reg.waiting && window.__reg.waiting !== window.__v2 && "
            "window.__reg.waiting.state === 'installed' && window.__reg.active === window.__v1"));
        out = sw_update_run(page,
            "let r = await fetch('/b3/api');\n"
            "log.push('still=' + (await r.text()));\n");
        assert(out.find("still=one") != std::string::npos);
    }

    // 4. No client controlled by the active worker: the update
    // activates at once, skipWaiting or not.
    {
        server.set_route("/b4/sw.js", sw_script("one", false, false));
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b4/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b4/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "log.push('controller=' + String(navigator.serviceWorker.controller));\n"
            "log.push('active1=' + (window.__v1 && window.__v1.state));\n");
        assert(out.find("controller=null") != std::string::npos);
        assert(out.find("active1=activated") != std::string::npos);

        server.set_route("/b4/sw.js", sw_script("two", false, false));
        out = sw_update_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_update_wait(page,
            "window.__v1 && window.__v1.state === 'redundant' && "
            "window.__reg.active && window.__reg.active !== window.__v1 && "
            "window.__reg.active.state === 'activated' && window.__reg.waiting === null"));
    }

    // 5. A failed update fetch rejects update() and changes nothing; a
    // changed script that throws while evaluating makes only the new
    // worker redundant -- the old one keeps answering.
    {
        server.set_route("/b5/sw.js", sw_script("one", true, true));
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b5/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b5/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "window.__lastInstalling = null;\n"
            "reg.addEventListener('updatefound', () => { window.__lastInstalling = reg.installing; });\n"
            "let r = await fetch('/b5/api');\n"
            "log.push('before=' + (await r.text()));\n");
        assert(out.find("before=one") != std::string::npos);

        server.erase_route("/b5/sw.js");
        out = sw_update_run(page,
            "try { await window.__reg.update(); log.push('upd=no-throw'); }\n"
            "catch (e) { log.push('upd=' + e.name); }\n"
            "log.push('activeSame=' + (window.__reg.active === window.__v1));\n");
        assert(out.find("upd=TypeError") != std::string::npos);
        assert(out.find("activeSame=true") != std::string::npos);

        server.set_route("/b5/sw.js", "throw new Error('boom');\n");
        out = sw_update_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_update_wait(page, "window.__lastInstalling && window.__lastInstalling.state === 'redundant'"));
        out = sw_update_run(page,
            "log.push('activeSame=' + (window.__reg.active === window.__v1));\n"
            "let r = await fetch('/b5/api');\n"
            "log.push('after=' + (await r.text()));\n");
        assert(out.find("activeSame=true") != std::string::npos);
        assert(out.find("after=one") != std::string::npos);
    }

    // 6. What the worker imported is part of its bytes: the main
    // script is unchanged, only lib.js changes, and update() still
    // finds an update (updatefound fires; the new worker answers
    // with the new import's value).
    {
        server.set_route("/b6/lib.js", "var ANSWER = 'one';\n");
        server.set_route("/b6/sw.js",
            "importScripts('/b6/lib.js');\n"
            "self.addEventListener('install', () => { self.skipWaiting(); });\n"
            "self.addEventListener('activate', (e) => { e.waitUntil(clients.claim()); });\n"
            "self.addEventListener('fetch', (e) => {\n"
            "  if (e.request.url.endsWith('/api')) e.respondWith(new Response(ANSWER));\n});\n");
        TestPage page(TestPage::Built([&](litebird::Document& d) { d.set_url(origin + "/b6/page.html"); }));
        page.load("<!doctype html><body></body>");
        std::string out = sw_update_run(page,
            "const reg = await navigator.serviceWorker.register('/b6/sw.js');\n"
            "await navigator.serviceWorker.ready;\n"
            "window.__reg = reg;\n"
            "window.__v1 = reg.active;\n"
            "window.__found = 0;\n"
            "reg.addEventListener('updatefound', () => { window.__found++; });\n"
            "let r = await fetch('/b6/api');\n"
            "log.push('before=' + (await r.text()));\n");
        assert(out.find("before=one") != std::string::npos);

        server.set_route("/b6/lib.js", "var ANSWER = 'two';\n");
        out = sw_update_run(page, "await window.__reg.update();\n");
        assert(out.find("FATAL") == std::string::npos);
        assert(sw_update_wait(page,
            "String(window.__found) === '1' && window.__reg.active && "
            "window.__reg.active !== window.__v1 && window.__reg.active.state === 'activated'"));
        out = sw_update_run(page,
            "let r = await fetch('/b6/api');\n"
            "log.push('after=' + (await r.text()));\n");
        assert(out.find("after=two") != std::string::npos);
    }

    server.stop();
    ResourceLoader::clear_http_cache();
    ResourceLoader::clear_http_connection_pool();
}
