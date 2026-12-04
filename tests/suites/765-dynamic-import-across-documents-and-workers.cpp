// Phase 765, finding 765: dynamic `import(specifier)` across HTML/XHTML
// Documents, `<iframe>` realms, and classic + module `Worker`s, cross-checked
// against Headless Chromium 158.0.0.

namespace phase765 {

struct DynImportHttpServer {
    using Handler = std::function<void(const std::string& method,
                                       const std::string& path,
                                       const std::unordered_map<std::string, std::string>& headers,
                                       int& status,
                                       std::vector<std::pair<std::string, std::string>>& resp_headers,
                                       std::string& body)>;

    int listen_fd{-1};
    uint16_t port{0};
    std::atomic<bool> stop{false};
    std::thread worker;

    explicit DynImportHttpServer(Handler handler) {
        listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
        assert(listen_fd >= 0);
        int one = 1;
        ::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        assert(::bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
        assert(::listen(listen_fd, 32) == 0);

        socklen_t len = sizeof(addr);
        assert(::getsockname(listen_fd, reinterpret_cast<sockaddr*>(&addr), &len) == 0);
        port = ntohs(addr.sin_port);

        worker = std::thread([this, h = std::move(handler)]() {
            while (!stop.load(std::memory_order_acquire)) {
                sockaddr_in client_addr{};
                socklen_t client_len = sizeof(client_addr);
                int client = ::accept(listen_fd, reinterpret_cast<sockaddr*>(&client_addr), &client_len);
                if (client < 0) {
                    if (stop.load(std::memory_order_acquire)) break;
                    continue;
                }
                std::string raw;
                char buf[2048];
                while (raw.find("\r\n\r\n") == std::string::npos) {
                    ssize_t n = ::recv(client, buf, sizeof(buf), 0);
                    if (n <= 0) break;
                    raw.append(buf, static_cast<std::size_t>(n));
                    if (raw.size() > 65536) break;
                }
                const std::size_t line_end = raw.find("\r\n");
                if (line_end != std::string::npos) {
                    const std::string req_line = raw.substr(0, line_end);
                    const std::size_t sp1 = req_line.find(' ');
                    const std::size_t sp2 =
                        sp1 == std::string::npos ? std::string::npos : req_line.find(' ', sp1 + 1);
                    const std::string method = sp1 == std::string::npos ? "GET" : req_line.substr(0, sp1);
                    const std::string path =
                        (sp1 != std::string::npos && sp2 != std::string::npos)
                            ? req_line.substr(sp1 + 1, sp2 - sp1 - 1)
                            : "/";

                    std::unordered_map<std::string, std::string> headers;
                    std::size_t pos = line_end + 2;
                    while (pos < raw.size()) {
                        const std::size_t next = raw.find("\r\n", pos);
                        if (next == std::string::npos || next == pos) break;
                        const std::string line = raw.substr(pos, next - pos);
                        const std::size_t colon = line.find(':');
                        if (colon != std::string::npos) {
                            std::string key = line.substr(0, colon);
                            for (char& c : key) {
                                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                            }
                            std::string val = line.substr(colon + 1);
                            while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) {
                                val.erase(val.begin());
                            }
                            headers[key] = val;
                        }
                        pos = next + 2;
                    }

                    int status = 404;
                    std::vector<std::pair<std::string, std::string>> resp_headers;
                    std::string body = "not found";
                    h(method, path, headers, status, resp_headers, body);

                    const char* reason = (status == 200) ? "OK" : (status == 404 ? "Not Found" : "Status");
                    std::string wire = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
                    for (const auto& [hk, hv] : resp_headers) {
                        wire += hk + ": " + hv + "\r\n";
                    }
                    wire += "Content-Length: " + std::to_string(body.size()) + "\r\n";
                    wire += "Connection: close\r\n\r\n";
                    wire += body;

                    std::size_t sent = 0;
                    while (sent < wire.size()) {
                        ssize_t n = ::send(client, wire.data() + sent, wire.size() - sent, 0);
                        if (n <= 0) break;
                        sent += static_cast<std::size_t>(n);
                    }
                }
                ::close(client);
            }
        });
    }

    ~DynImportHttpServer() {
        stop.store(true, std::memory_order_release);
        if (listen_fd >= 0) {
            ::shutdown(listen_fd, SHUT_RDWR);
            ::close(listen_fd);
            listen_fd = -1;
        }
        if (worker.joinable()) worker.join();
    }
};

void write_text_file(const std::filesystem::path& p, const std::string& content) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    assert(out.good());
    out << content;
}

bool pump_until(litebird::JsInterpreter& js, const std::string& expr, int timeout_ms = 5000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        litebird::EventLoop::default_loop().tick();
        litebird::EventLoop::default_loop().run_microtasks();
        if (js.eval(expr).is_truthy()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    litebird::EventLoop::default_loop().tick();
    litebird::EventLoop::default_loop().run_microtasks();
    return js.eval(expr).is_truthy();
}

} // namespace phase765

TEST(dynamic_import_across_documents_and_workers) {
    // 1. Referrer resolution (`GetActiveScriptOrModule()`) and `<base href>` inheritance
    {
        using namespace litebird;
        namespace fs = std::filesystem;

    const fs::path root = fs::temp_directory_path() /
        ("litebird_dyn_import_ref_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);

    phase765::write_text_file(root / "classic-dir/classic.js", R"js(
        window.classicLoad = function() { return import('./chunk.js'); };
        window.classicDirectEval = eval("() => import('./chunk.js')");
        window.classicIndirectEval = (0, eval)("() => import('./chunk.js')");
        window.classicNewFn = new Function("return import('./chunk.js');");
        window.classicBound = window.classicLoad.bind(null);
        window.classicAsyncTwo = async function() {
            const first = await import('./chunk.js');
            await new Promise(r => setTimeout(r, 0));
            const second = await import('./chunk2.js');
            return first.where + '|' + second.where;
        };
        window.classicGen = function*() {
            yield import('./chunk.js');
        };
    )js");
    phase765::write_text_file(root / "classic-dir/chunk.js",
                              "export const where = 'classic-dir:' + (document.currentScript === null);\n");
    phase765::write_text_file(root / "classic-dir/chunk2.js",
                              "export const where = 'classic-dir-2';\n");

    phase765::write_text_file(root / "defer-dir/def.js",
                              "window.deferLoad = () => import('./chunk.js');\n");
    phase765::write_text_file(root / "defer-dir/chunk.js",
                              "export const where = 'defer-dir';\n");

    phase765::write_text_file(root / "dyn-dir/dyn.js",
                              "window.dynScriptLoad = () => import('./chunk.js');\n");
    phase765::write_text_file(root / "dyn-dir/chunk.js",
                              "export const where = 'dyn-dir';\n");

    phase765::write_text_file(root / "mod-dir/entry.js", R"js(
        window.modLoad = () => import('./chunk.js');
        window.modDirectEval = eval("() => import('./chunk.js')");
        window.modIndirectEval = (0, eval)("() => import('./chunk.js')");
        window.modNewFn = new Function("return import('./chunk.js');");
        window.modAsyncAfterAwait = async () => {
            await Promise.resolve();
            const m = await import('./chunk.js');
            return m.where;
        };
    )js");
    phase765::write_text_file(root / "mod-dir/chunk.js",
                              "export const where = 'mod-dir:' + import.meta.url;\n");

    phase765::write_text_file(root / "other-dir/caller.js", R"js(
        window.invokeFromOther = async function(fn) {
            const ns = await fn();
            return ns.where;
        };
    )js");
    phase765::write_text_file(root / "other-dir/chunk.js",
                              "export const where = 'WRONG-other-dir';\n");

    phase765::write_text_file(root / "base-dir/chunk.js",
                              "export const where = 'base-dir';\n");

    ResourceLoader::set_origin_root_for_testing("https://ref.test", root.string());

    auto doc = std::make_shared<Document>();
    doc->set_url("https://ref.test/pages/app.html");
    JsInterpreter js(doc);
    js.load_page(R"html(<!DOCTYPE html>
<html>
<head>
  <base href="/base-dir/">
  <script src="/classic-dir/classic.js"></script>
  <script defer src="/defer-dir/def.js"></script>
  <script type="module" src="/mod-dir/entry.js"></script>
  <script src="/other-dir/caller.js"></script>
</head>
<body>
  <script>
    window.inlineLoad = () => import('./chunk.js');
    var s = document.createElement('script');
    s.src = '/dyn-dir/dyn.js';
    document.body.appendChild(s);
  </script>
</body>
</html>)html");
    js.notify_document_loaded();
    assert(phase765::pump_until(js, "typeof window.dynScriptLoad === 'function'"));

    js.eval(R"js(
        window.refSummary = null;
        window.refErr = '';
        (async () => {
            const genIt = window.classicGen();
            const genMod = await genIt.next().value;
            window.refSummary = {
                classicDirectCall: (await window.classicLoad()).where,
                classicViaOther: await window.invokeFromOther(window.classicLoad),
                classicDirectEval: await window.invokeFromOther(window.classicDirectEval),
                classicIndirectEval: await window.invokeFromOther(window.classicIndirectEval),
                classicNewFn: await window.invokeFromOther(window.classicNewFn),
                classicBound: await window.invokeFromOther(window.classicBound),
                classicAsyncTwo: await window.classicAsyncTwo(),
                classicGen: genMod.where,
                deferWhere: await window.invokeFromOther(window.deferLoad),
                dynScriptWhere: await window.invokeFromOther(window.dynScriptLoad),
                modDirectCall: (await window.modLoad()).where,
                modViaOther: await window.invokeFromOther(window.modLoad),
                modDirectEval: await window.invokeFromOther(window.modDirectEval),
                modIndirectEval: await window.invokeFromOther(window.modIndirectEval),
                modNewFn: await window.invokeFromOther(window.modNewFn),
                modAsyncAfterAwait: await window.modAsyncAfterAwait(),
                inlineWhere: await window.invokeFromOther(window.inlineLoad),
                hostEvalWhere: (await import('./chunk.js')).where
            };
        })().catch(e => { window.refErr = String(e && (e.stack || e.message || e)); });
    )js");

    assert(phase765::pump_until(js, "window.refSummary !== null || window.refErr !== ''"));
    assert(js.eval("window.refErr").to_string().empty());
    assert(js.eval("window.refSummary.classicDirectCall").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicViaOther").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicDirectEval").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicIndirectEval").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicNewFn").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicBound").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.classicAsyncTwo").to_string() == "classic-dir:true|classic-dir-2");
    assert(js.eval("window.refSummary.classicGen").to_string() == "classic-dir:true");
    assert(js.eval("window.refSummary.deferWhere").to_string() == "defer-dir");
    assert(js.eval("window.refSummary.dynScriptWhere").to_string() == "dyn-dir");
    const std::string expected_mod = "mod-dir:https://ref.test/mod-dir/chunk.js";
    assert(js.eval("window.refSummary.modDirectCall").to_string() == expected_mod);
    assert(js.eval("window.refSummary.modViaOther").to_string() == expected_mod);
    assert(js.eval("window.refSummary.modDirectEval").to_string() == expected_mod);
    assert(js.eval("window.refSummary.modIndirectEval").to_string() == expected_mod);
    assert(js.eval("window.refSummary.modNewFn").to_string() == expected_mod);
    assert(js.eval("window.refSummary.modAsyncAfterAwait").to_string() == expected_mod);
    assert(js.eval("window.refSummary.inlineWhere").to_string() == "base-dir");
    assert(js.eval("window.refSummary.hostEvalWhere").to_string() == "base-dir");

        ResourceLoader::clear_origin_roots_for_testing();
        fs::remove_all(root);
    }
    // 2. Module map sharing, `#fragment` / `?query` URL keys, microtask timing, and live namespaces
    {
        using namespace litebird;
        namespace fs = std::filesystem;

    const fs::path root = fs::temp_directory_path() /
        ("litebird_dyn_import_map_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);

    phase765::write_text_file(root / "mod/shared.js", R"js(
        window.sharedEvalLog = (window.sharedEvalLog || []);
        window.sharedEvalLog.push(import.meta.url);
        export default 'def-val';
        export let counter = 1;
        export function bump() { counter += 10; }
        export const metaUrl = import.meta.url;
    )js");
    phase765::write_text_file(root / "mod/self.js", R"js(
        export let stage = 1;
        window.selfImportPromise = import('./self.js').then(ns => ns.stage);
        stage = 42;
    )js");
    phase765::write_text_file(root / "mod/thenable.js", R"js(
        export function then(onFulfilled) { onFulfilled('thenable-assimilated'); }
    )js");

    ResourceLoader::set_origin_root_for_testing("https://map.test", root.string());

    auto doc = std::make_shared<Document>();
    doc->set_url("https://map.test/index.html");
    JsInterpreter js(doc);
    js.load_page(R"html(<!DOCTYPE html>
<script type="module">
  import * as staticNs from '/mod/shared.js';
  window.staticSharedNs = staticNs;
</script>
<script type="module" src="/mod/self.js"></script>)html");
    js.notify_document_loaded();

    js.eval(R"js(
        window.mapOut = null;
        window.mapErr = '';
        (async () => {
            const order = [];
            const pCached = import('/mod/shared.js').then(() => order.push('cached'));
            const pBare = import('bare-spec').catch(() => order.push('bare'));
            Promise.resolve().then(() => order.push('micro'));
            await new Promise(resolve => setTimeout(() => { order.push('timer'); resolve(); }, 0));
            await pCached;
            await pBare;

            const plain1 = await import('/mod/shared.js');
            const plain2 = await import('./mod/shared.js');
            const hashA1 = await import('/mod/shared.js#a');
            const hashA2 = await import('/mod/shared.js#a');
            const hashB = await import('/mod/shared.js#b');
            const query1 = await import('/mod/shared.js?v=1');

            const before = plain1.counter;
            plain1.bump();
            const afterStatic = window.staticSharedNs.counter;
            const hashAUnchanged = hashA1.counter;

            const selfStage = await window.selfImportPromise;
            const assimilated = await import('/mod/thenable.js');

            window.mapOut = {
                eqStatic: plain1 === window.staticSharedNs,
                eqPlain2: plain1 === plain2,
                hashDiffPlain: hashA1 !== plain1,
                hashASame: hashA1 === hashA2,
                hashADiffB: hashA1 !== hashB,
                queryDiffPlain: query1 !== plain1,
                hashAUrl: hashA1.metaUrl,
                hashBUrl: hashB.metaUrl,
                queryUrl: query1.metaUrl,
                evalCount: window.sharedEvalLog.length,
                protoNull: Object.getPrototypeOf(plain1) === null,
                tag: Object.prototype.toString.call(plain1),
                extensible: Object.isExtensible(plain1),
                keys: Object.keys(plain1).join(','),
                defVal: plain1.default,
                before,
                afterStatic,
                hashAUnchanged,
                selfStage,
                assimilated,
                order: order.join(',')
            };
        })().catch(e => { window.mapErr = String(e && (e.message || e)); });
    )js");

    assert(phase765::pump_until(js, "window.mapOut !== null || window.mapErr !== ''"));
    assert(js.eval("window.mapErr").to_string().empty());
    assert(js.eval("window.mapOut.eqStatic").is_truthy());
    assert(js.eval("window.mapOut.eqPlain2").is_truthy());
    assert(js.eval("window.mapOut.hashDiffPlain").is_truthy());
    assert(js.eval("window.mapOut.hashASame").is_truthy());
    assert(js.eval("window.mapOut.hashADiffB").is_truthy());
    assert(js.eval("window.mapOut.queryDiffPlain").is_truthy());
    assert(js.eval("window.mapOut.hashAUrl").to_string() == "https://map.test/mod/shared.js#a");
    assert(js.eval("window.mapOut.hashBUrl").to_string() == "https://map.test/mod/shared.js#b");
    assert(js.eval("window.mapOut.queryUrl").to_string() == "https://map.test/mod/shared.js?v=1");
    assert(js.eval("window.mapOut.evalCount").to_number() == 4.0);
    assert(js.eval("window.mapOut.protoNull").is_truthy());
    assert(js.eval("window.mapOut.tag").to_string() == "[object Module]");
    assert(!js.eval("window.mapOut.extensible").is_truthy());
    assert(js.eval("window.mapOut.keys").to_string() == "bump,counter,default,metaUrl");
    assert(js.eval("window.mapOut.defVal").to_string() == "def-val");
    assert(js.eval("window.mapOut.before").to_number() == 1.0);
    assert(js.eval("window.mapOut.afterStatic").to_number() == 11.0);
    assert(js.eval("window.mapOut.hashAUnchanged").to_number() == 1.0);
    assert(js.eval("window.mapOut.selfStage").to_number() == 42.0);
    assert(js.eval("window.mapOut.assimilated").to_string() == "thenable-assimilated");
    // Both bare rejection and cached-module resolution settle as microtasks before setTimeout(0).
    const std::string order = js.eval("window.mapOut.order").to_string();
    assert(order.rfind(",timer") == order.size() - 6);

        ResourceLoader::clear_origin_roots_for_testing();
        fs::remove_all(root);
    }
    // 3. Error types, dynamic fetch retry, cached ParseError/EvaluationError, and CORS credentials
    {
        using namespace litebird;

    std::mutex mu;
    std::unordered_map<std::string, int> counts;
    std::unordered_map<std::string, std::string> cookies_seen;
    std::atomic<bool> flaky_online{false};
    uint16_t port2 = 0;

    phase765::DynImportHttpServer cross_srv(
        [&](const std::string&,
            const std::string& path,
            const std::unordered_map<std::string, std::string>& headers,
            int& status,
            std::vector<std::pair<std::string, std::string>>& resp_headers,
            std::string& body) {
            {
                std::lock_guard<std::mutex> lock(mu);
                counts["cross:" + path]++;
                auto ck = headers.find("cookie");
                cookies_seen["cross:" + path] = (ck != headers.end()) ? ck->second : "";
            }
            if (path == "/no-cors.js") {
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "export const x = 1;";
                return;
            }
            if (path.rfind("/wildcard-", 0) == 0) {
                status = 200;
                resp_headers = {
                    {"Content-Type", "text/javascript"},
                    {"Access-Control-Allow-Origin", "*"}
                };
                body = "export const ok = true;";
                return;
            }
            if (path.rfind("/cred-", 0) == 0) {
                auto orig = headers.find("origin");
                status = 200;
                resp_headers = {
                    {"Content-Type", "text/javascript"},
                    {"Access-Control-Allow-Origin", orig != headers.end() ? orig->second : "*"},
                    {"Access-Control-Allow-Credentials", "true"}
                };
                body = "export const ok = true;";
                return;
            }
            status = 404;
            body = "nf";
        });
    port2 = cross_srv.port;

    phase765::DynImportHttpServer main_srv(
        [&](const std::string&,
            const std::string& path,
            const std::unordered_map<std::string, std::string>& headers,
            int& status,
            std::vector<std::pair<std::string, std::string>>& resp_headers,
            std::string& body) {
            {
                std::lock_guard<std::mutex> lock(mu);
                counts["main:" + path]++;
                auto ck = headers.find("cookie");
                cookies_seen["main:" + path] = (ck != headers.end()) ? ck->second : "";
            }
            const std::string target = "http://127.0.0.1:" + std::to_string(port2);
            if (path == "/page.html") {
                status = 200;
                resp_headers = {
                    {"Content-Type", "text/html"},
                    {"Set-Cookie", "sess=1; Path=/"}
                };
                body = R"html(<!DOCTYPE html>
<script>
  window.staticModErrors = [];
  window.dynWindowErrors = [];
  window.phase = 'static';
  window.addEventListener('error', function(e) {
    e.preventDefault();
    if (window.phase === 'static') window.staticModErrors.push(e.error);
    else window.dynWindowErrors.push(e.message || 'err');
  });
</script>
<script type="module" src="/syn.js"></script>
<script type="module" src="/thr.js"></script>
<script src="/c1.js"></script>
<script crossorigin="anonymous" src="/c2.js"></script>
<script crossorigin="use-credentials" src="/c3.js"></script>
<script type="module" src="/m1.js"></script>
<script type="module" crossorigin="anonymous" src="/m2.js"></script>
<script type="module" crossorigin="use-credentials" src="/m3.js"></script>)html";
                return;
            }
            if (path == "/syn.js") {
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "export default ;";
                return;
            }
            if (path == "/thr.js") {
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "window.thrCount = (window.thrCount || 0) + 1; throw new RangeError('boom');";
                return;
            }
            if (path == "/has-bare.js") {
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "import 'unmapped-pkg'; export const x = 1;";
                return;
            }
            if (path == "/bad-mime.js") {
                status = 200;
                resp_headers = {{"Content-Type", "text/plain"}};
                body = "export const x = 1;";
                return;
            }
            if (path == "/flaky.js") {
                if (!flaky_online.load(std::memory_order_acquire)) {
                    status = 404;
                    resp_headers = {{"Content-Type", "text/plain"}};
                    body = "offline";
                } else {
                    status = 200;
                    resp_headers = {{"Content-Type", "text/javascript"}};
                    body = "export const recovered = 'online-ok';";
                }
                return;
            }
            if (path.rfind("/same-", 0) == 0) {
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "export const ok = true;";
                return;
            }
            if (path.size() == 6 && (path[1] == 'c' || path[1] == 'm')) {
                const std::string tag = path.substr(1, 2);
                status = 200;
                resp_headers = {{"Content-Type", "text/javascript"}};
                body = "window['wild_' + '" + tag + "'] = () => import('" + target + "/wildcard-" + tag +
                       ".js').then(() => 'ok', e => 'err:' + e.name);\n" +
                       "window['cred_' + '" + tag + "'] = async () => { await import('/same-" + tag +
                       ".js'); await import('" + target + "/cred-" + tag + ".js'); return 'done'; };\n";
                return;
            }
            status = 404;
            body = "nf";
        });

    // Seed cookie jar on cross_srv too so cross-origin `credentials: "include"` has a cookie to send.
    {
        auto seed_nav = ResourceLoader::load_navigation(
            "http://127.0.0.1:" + std::to_string(main_srv.port) + "/page.html");
        assert(seed_nav.success);
        ResourceRequestContext seed_cross;
        seed_cross.document_url = "http://127.0.0.1:" + std::to_string(port2) + "/";
        seed_cross.base_url = seed_cross.document_url;
        seed_cross.mode = RequestMode::SameOrigin;
        // Set cookie directly via a small endpoint or CookieJar: use document.cookie on a temp doc!
        auto cross_doc = std::make_shared<Document>();
        cross_doc->set_url("http://127.0.0.1:" + std::to_string(port2) + "/");
        JsInterpreter cross_js(cross_doc);
        cross_js.load_page("<!DOCTYPE html><script>document.cookie = 'cross_tok=yes; path=/';</script>");
    }

    const std::string page_url = "http://127.0.0.1:" + std::to_string(main_srv.port) + "/page.html";
    auto nav = ResourceLoader::load_navigation(page_url);
    assert(nav.success);

    auto doc = std::make_shared<Document>();
    doc->set_url(page_url);
    JsInterpreter js(doc);
    js.load_page(nav.body);
    js.notify_document_loaded();
    EventLoop::default_loop().tick();
    EventLoop::default_loop().run_microtasks();

    js.eval(R"js(
        window.phase = 'dynamic';
        window.errSuite = null;
        window.errSuiteFail = '';
        (async () => {
            const capture = async p => {
                try { await p; return { ok: true }; }
                catch (e) { return { ok: false, name: e.name, ref: e }; }
            };
            const bare1 = await capture(import('bare-pkg'));
            const bare2 = await capture(import('bare-pkg'));
            const e404_1 = await capture(import('/missing.js'));
            const e404_2 = await capture(import('/missing.js'));
            const eMime = await capture(import('/bad-mime.js'));
            const eNoCors = await capture(import('http://127.0.0.1:)js" + std::to_string(port2) + R"js(/no-cors.js'));

            const dSyn = await capture(import('/syn.js'));
            const dThr = await capture(import('/thr.js'));
            const dHasBare1 = await capture(import('/has-bare.js'));
            const dHasBare2 = await capture(import('/has-bare.js'));

            const flaky1 = await capture(import('/flaky.js'));

            const wild = {};
            for (const k of ['c1', 'c2', 'c3', 'm1', 'm2', 'm3']) {
                wild[k] = await window['wild_' + k]();
                await window['cred_' + k]();
            }

            window.errSuite = {
                bareNames: bare1.name + ',' + bare2.name,
                bareFresh: bare1.ref !== bare2.ref,
                e404Names: e404_1.name + ',' + e404_2.name,
                e404Fresh: e404_1.ref !== e404_2.ref,
                eMimeName: eMime.name,
                eNoCorsName: eNoCors.name,
                synCachedEqStatic: dSyn.ref === window.staticModErrors[0],
                thrCachedEqStatic: dThr.ref === window.staticModErrors[1],
                thrCount: window.thrCount,
                hasBareType: dHasBare1.name,
                hasBareCached: dHasBare1.ref === dHasBare2.ref,
                flaky1Name: flaky1.name,
                wild
            };
        })().catch(e => { window.errSuiteFail = String(e && (e.message || e)); });
    )js");

    assert(phase765::pump_until(js, "window.errSuite !== null || window.errSuiteFail !== ''"));
    assert(js.eval("window.errSuiteFail").to_string().empty());
    assert(js.eval("window.dynWindowErrors.length").to_number() == 0.0);
    assert(js.eval("window.errSuite.bareNames").to_string() == "TypeError,TypeError");
    assert(js.eval("window.errSuite.bareFresh").is_truthy());
    assert(js.eval("window.errSuite.e404Names").to_string() == "TypeError,TypeError");
    assert(js.eval("window.errSuite.e404Fresh").is_truthy());
    assert(js.eval("window.errSuite.eMimeName").to_string() == "TypeError");
    assert(js.eval("window.errSuite.eNoCorsName").to_string() == "TypeError");
    assert(js.eval("window.errSuite.synCachedEqStatic").is_truthy());
    assert(js.eval("window.errSuite.thrCachedEqStatic").is_truthy());
    assert(js.eval("window.errSuite.thrCount").to_number() == 1.0);
    assert(js.eval("window.errSuite.hasBareType").to_string() == "TypeError");
    assert(js.eval("window.errSuite.hasBareCached").is_truthy());
    assert(js.eval("window.errSuite.flaky1Name").to_string() == "TypeError");

    // Flip `/flaky.js` online and verify dynamic `import('/flaky.js')` retries and succeeds.
    flaky_online.store(true, std::memory_order_release);
    js.eval("window.flaky2 = ''; import('/flaky.js').then(m => { window.flaky2 = m.recovered; });");
    assert(phase765::pump_until(js, "window.flaky2 !== ''"));
    assert(js.eval("window.flaky2").to_string() == "online-ok");
    assert(js.eval("window.dynWindowErrors.length").to_number() == 0.0);

    // Verify wildcard ACAO vs credentials mode across all 6 classic & module referrer types.
    assert(js.eval("window.errSuite.wild.c1").to_string() == "ok");
    assert(js.eval("window.errSuite.wild.c2").to_string() == "ok");
    assert(js.eval("window.errSuite.wild.c3").to_string() == "err:TypeError");
    assert(js.eval("window.errSuite.wild.m1").to_string() == "ok");
    assert(js.eval("window.errSuite.wild.m2").to_string() == "ok");
    assert(js.eval("window.errSuite.wild.m3").to_string() == "err:TypeError");

    {
        std::lock_guard<std::mutex> lock(mu);
        assert(counts["main:/syn.js"] == 1);
        assert(counts["main:/thr.js"] == 1);
        assert(counts["main:/has-bare.js"] == 1);
        for (const char* k : {"c1", "c2", "c3", "m1", "m2", "m3"}) {
            assert(cookies_seen[std::string("main:/same-") + k + ".js"].find("sess=1") != std::string::npos);
        }
        assert(cookies_seen["cross:/cred-c1.js"].empty());
        assert(cookies_seen["cross:/cred-c2.js"].empty());
        assert(cookies_seen["cross:/cred-c3.js"].find("cross_tok=yes") != std::string::npos);
        assert(cookies_seen["cross:/cred-m1.js"].empty());
        assert(cookies_seen["cross:/cred-m2.js"].empty());
            assert(cookies_seen["cross:/cred-m3.js"].find("cross_tok=yes") != std::string::npos);
        }
    }
    // 4. XHTML documents, `<iframe>` realm isolation + detach safety, and classic + module `Worker`s
    {
        using namespace litebird;
        namespace fs = std::filesystem;

    const fs::path root = fs::temp_directory_path() /
        ("litebird_dyn_import_workers_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);

    phase765::write_text_file(root / "shared.js", "export const tag = 'root-shared';\n");
    phase765::write_text_file(root / "sub/frame.html", R"html(<!DOCTYPE html>
<script>
  window.framePromise = import('../shared.js').then(ns => {
    window.frameShared = ns;
    return import('./local.js');
  }).then(loc => {
    window.frameLocal = loc.name;
  });
</script>)html");
    phase765::write_text_file(root / "sub/local.js", "export const name = 'iframe-local';\n");
    phase765::write_text_file(root / "sub/detach.html", R"html(<!DOCTYPE html>
<script>
  import('./local.js').then(() => { parent.detachedRan = true; });
</script>)html");

    // Classic worker + importScripts + dynamic import()
    phase765::write_text_file(root / "workers/cw.js", R"js(
        importScripts('/sub/whelper.js');
        onmessage = async function() {
            const fromHelper = await self.helperImport();
            const fromWorker = await import('./wleaf.js');
            let caught = '';
            try { await import('bare-in-worker'); } catch (e) { caught = e.name; }
            postMessage({
                helper: fromHelper.loc,
                worker: fromWorker.loc,
                caught
            });
        };
    )js");
    phase765::write_text_file(root / "sub/whelper.js",
                              "self.helperImport = () => import('./wleaf.js');\n");
    phase765::write_text_file(root / "sub/wleaf.js",
                              "export const loc = 'sub-wleaf';\n");
    phase765::write_text_file(root / "workers/wleaf.js",
                              "export const loc = 'workers-wleaf';\n");

    // Module worker sharing module map between static `import` and chained dynamic `import()`
    phase765::write_text_file(root / "workers/mw.js", R"js(
        import * as st from './wmod-shared.js';
        (async () => {
            const dyn1 = await import('./wmod-shared.js');
            const dyn2 = await import('./wmod-next.js');
            let missingErr = '';
            try { await import('./does-not-exist.js'); } catch (e) { missingErr = e.name; }
            postMessage({
                sameNs: dyn1 === st,
                chained: dyn2.chainedVal,
                metaUrl: dyn1.url,
                missingErr
            });
        })();
    )js");
    phase765::write_text_file(root / "workers/wmod-shared.js",
                              "export const url = import.meta.url;\nexport const n = 7;\n");
    phase765::write_text_file(root / "workers/wmod-next.js", R"js(
        export const chainedVal = 'next-ok';
    )js");

    ResourceLoader::set_origin_root_for_testing("https://wk.test", root.string());

    // 1. XHTML document dynamic import()
    {
        auto xdoc = std::make_shared<Document>();
        xdoc->set_url("https://wk.test/doc.xhtml");
        JsInterpreter xjs(xdoc);
        const bool xml_ok = xjs.load_xml_page(R"xml(<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
<body>
  <script>
    window.xhtmlVal = '';
    import('./shared.js').then(function(m) { window.xhtmlVal = m.tag; });
  </script>
</body>
</html>)xml", "application/xhtml+xml");
        assert(xml_ok);
        xjs.notify_document_loaded();
        assert(phase765::pump_until(xjs, "window.xhtmlVal !== ''"));
        assert(xjs.eval("window.xhtmlVal").to_string() == "root-shared");
    }

    // 2. HTML page with `<iframe>`, detached `<iframe>`, classic `Worker`, and module `Worker`
    auto doc = std::make_shared<Document>();
    doc->set_url("https://wk.test/index.html");
    JsInterpreter js(doc);
    js.load_page(R"html(<!DOCTYPE html>
<body>
  <iframe id="f1" src="/sub/frame.html"></iframe>
  <iframe id="f2" src="/sub/detach.html"></iframe>
  <script>
    window.detachedRan = false;
    window.parentShared = null;
    import('/shared.js').then(ns => { window.parentShared = ns; });

    // Remove f2 immediately after it loads before any follow-up dynamic task settles
    const f2 = document.getElementById('f2');
    f2.remove();

    window.cwReply = null;
    window.cwErr = '';
    window.cw = new Worker('/workers/cw.js');
    window.cw.onmessage = e => { window.cwReply = e.data; };
    window.cw.onerror = e => { window.cwErr = e.message; };
    window.cw.postMessage('start');

    window.mwReply = null;
    window.mwErr = '';
    window.mw = new Worker('/workers/mw.js', { type: 'module' });
    window.mw.onmessage = e => { window.mwReply = e.data; };
    window.mw.onerror = e => { window.mwErr = e.message; };
  </script>
</body>)html");
    js.notify_document_loaded();

    assert(phase765::pump_until(
        js,
        "window.parentShared !== null && "
        "document.getElementById('f1').contentWindow.frameLocal === 'iframe-local' && "
        "window.cwReply !== null && window.mwReply !== null"));

    // Separate module maps per browsing-context realm (`iframe` vs parent `Window`).
    assert(js.eval("window.parentShared !== document.getElementById('f1').contentWindow.frameShared").is_truthy());
    assert(!js.eval("window.detachedRan").is_truthy());

    assert(js.eval("window.cwErr").to_string().empty());
    assert(js.eval("window.cwReply.helper").to_string() == "sub-wleaf");
    assert(js.eval("window.cwReply.worker").to_string() == "workers-wleaf");
    assert(js.eval("window.cwReply.caught").to_string() == "TypeError");

    assert(js.eval("window.mwErr").to_string().empty());
    assert(js.eval("window.mwReply.sameNs").is_truthy());
    assert(js.eval("window.mwReply.chained").to_string() == "next-ok");
    assert(js.eval("window.mwReply.metaUrl").to_string() == "https://wk.test/workers/wmod-shared.js");
    assert(js.eval("window.mwReply.missingErr").to_string() == "TypeError");

        js.eval("window.cw.terminate(); window.mw.terminate();");
        WorkerObject::shutdown_all_workers();
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        ResourceLoader::clear_origin_roots_for_testing();
        fs::remove_all(root);
    }
}
