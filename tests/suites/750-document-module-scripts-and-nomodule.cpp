// Phase 750, finding 750: document `<script type="module">` and `<script nomodule>`
// across HTML, XHTML/XML, `<iframe>`, and dynamically inserted DOM scripts,
// cross-checked against Headless Chromium 158.0.0.

namespace {

struct LoopbackHttpServer {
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

    explicit LoopbackHttpServer(Handler handler) {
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
                    const std::size_t sp2 = sp1 == std::string::npos ? std::string::npos : req_line.find(' ', sp1 + 1);
                    const std::string method = sp1 == std::string::npos ? "GET" : req_line.substr(0, sp1);
                    const std::string path = (sp1 != std::string::npos && sp2 != std::string::npos)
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
                            while (!val.empty() && (val.front() == ' ' || val.front() == '\t')) val.erase(val.begin());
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

    ~LoopbackHttpServer() {
        stop.store(true, std::memory_order_release);
        if (listen_fd >= 0) {
            ::shutdown(listen_fd, SHUT_RDWR);
            ::close(listen_fd);
            listen_fd = -1;
        }
        if (worker.joinable()) worker.join();
    }
};

} // namespace

TEST(document_module_scripts_and_nomodule_semantics) {
    using namespace litebird;
    namespace fs = std::filesystem;

    const fs::path root = fs::temp_directory_path() /
        ("litebird_doc_modules_750_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root / "assets");

    // 1. Static module graph on disk: shared live bindings, default class &
    //    function declarations without trailing semicolons, cyclic imports,
    //    namespace exotic invariants, and `import.meta.url`.
    {
        std::ofstream f(root / "assets" / "shared.js");
        f << "export let count = 0;\n"
             "export function bump() { count += 1; return count; }\n"
             "export default class CounterBox {\n"
             "  constructor(step) { this.step = step; }\n"
             "  read() { return count + this.step; }\n"
             "}\n"
             "export const selfConstructed = new CounterBox(10).read();\n";
    }
    {
        std::ofstream f(root / "assets" / "default_fn.js");
        f << "export default function greet(who) { return 'hi-' + who; }\n"
             "export const preview = greet('self');\n";
    }
    {
        std::ofstream f(root / "assets" / "even.js");
        f << "import { isOdd } from './odd.js';\n"
             "export function isEven(n) { return n === 0 ? true : isOdd(n - 1); }\n";
    }
    {
        std::ofstream f(root / "assets" / "odd.js");
        f << "import { isEven } from './even.js';\n"
             "export function isOdd(n) { return n === 0 ? false : isEven(n - 1); }\n";
    }
    {
        std::ofstream f(root / "assets" / "classic_defer.js");
        f << "window.order.push('classic-defer:' + (document.currentScript !== null));\n";
    }
    {
        std::ofstream f(root / "assets" / "entry.js");
        f << "import CounterBox, { count, bump, selfConstructed } from './shared.js';\n"
             "import * as ns from './shared.js';\n"
             "import greet, { preview } from './default_fn.js';\n"
             "import { isEven } from './even.js';\n"
             "bump();\n"
             "let nsReadonly = false;\n"
             "try { ns = 123; } catch (e) { nsReadonly = e instanceof TypeError; }\n"
             "const nsChecks = [\n"
             "  Object.getPrototypeOf(ns) === null,\n"
             "  Object.prototype.toString.call(ns) === '[object Module]',\n"
             "  !Object.isExtensible(ns),\n"
             "  Object.keys(ns).join(',') === 'bump,count,default,selfConstructed',\n"
             "  nsReadonly,\n"
             "  toString === window.toString\n"
             "].every(Boolean);\n"
             "window.order.push('entry:' + count + ':' + selfConstructed + ':' + new CounterBox(5).read() + ':' +\n"
             "                  greet('doc') + ':' + preview + ':' + isEven(6) + ':' + nsChecks + ':' +\n"
             "                  (import.meta.url === 'https://docmod750.test/assets/entry.js'));\n"
             "Promise.resolve().then(() => window.order.push('mt:after-entry'));\n";
    }
    {
        std::ofstream f(root / "assets" / "async_mod.js");
        f << "import { count, bump } from './shared.js';\n"
             "bump();\n"
             "window.order.push('async-mod:' + count + ':' + (document.currentScript === null));\n";
    }

    ResourceLoader::set_origin_root_for_testing("https://docmod750.test", root.string());

    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://docmod750.test/pages/index.html");
        JsInterpreter js(doc);

        js.load_page(
            "<!DOCTYPE html><html><head>"
            "<base href=\"https://docmod750.test/assets/\">"
            "<script>"
            "window.order = [];"
            "document.addEventListener('readystatechange', () => order.push('rs:' + document.readyState));"
            "document.addEventListener('DOMContentLoaded', () => order.push('dcl'));"
            "window.addEventListener('load', () => order.push('load'));"
            "</script>"
            "<script nomodule>order.push('BAD:inline-nomodule');</script>"
            "<script nomodule src=\"classic_defer.js\" onload=\"order.push('BAD:nm-load')\" onerror=\"order.push('BAD:nm-err')\"></script>"
            "<script type=\" module \">order.push('BAD:padded-module');</script>"
            "<script language=\"module\">order.push('BAD:language-module');</script>"
            "<script type=\"MODULE\">"
            "  var leakedVar = 1;"
            "  let leakedLet = 2;"
            "  const leakedConst = 3;"
            "  function leakedFn() {}"
            "  let strictOk = false;"
            "  try { undeclaredAssign750 = 1; } catch (e) { strictOk = e instanceof ReferenceError; }"
            "  order.push('inline-upper:' + (this === undefined) + ':' + (document.currentScript === null) + ':' +"
            "             strictOk + ':' + (import.meta.url === 'https://docmod750.test/assets/'));"
            "  Promise.resolve().then(() => order.push('mt:after-inline-upper'));"
            "</script>"
            "<script defer src=\"classic_defer.js\"></script>"
            "<script type=\"module\" nomodule src=\"entry.js\" onload=\"order.push('onload:entry')\"></script>"
            "<script type=\"module\">"
            "  import { count, bump } from './shared.js';"
            "  bump();"
            "  order.push('inline-second:' + count + ':' + (typeof window.leakedVar === 'undefined'));"
            "</script>"
            "<script type=\"module\" async src=\"async_mod.js\" onload=\"order.push('onload:async')\"></script>"
            "</head><body><p id=\"tail\">parsed-tail</p>"
            "<script>order.push('sync-classic:' + document.getElementById('tail').textContent);</script>"
            "</body></html>");

        // Trigger a full GC mid-lifecycle to ensure the document module map
        // roots live namespaces and bindings across deferred/async execution.
        Heap::default_heap().collect_garbage();

        assert(js.eval("order.join('|')").to_string() ==
               "sync-classic:parsed-tail|"
               "rs:interactive|"
               "inline-upper:true:true:true:true|"
               "mt:after-inline-upper|"
               "classic-defer:true|"
               "entry:1:10:6:hi-doc:hi-self:true:true:true|"
               "mt:after-entry|"
               "onload:entry|"
               "inline-second:2:true");

        js.notify_document_loaded();
        // Because `async_mod.js` is pending on EventLoop, DCL has fired while
        // `window` `load` is held back until the async module finishes.
        assert(js.eval("order.slice(9).join('|')").to_string() == "dcl");

        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
        assert(js.eval("order.slice(9).join('|')").to_string() ==
               "dcl|async-mod:3:true|onload:async|rs:complete|load");

        // Dynamically inserted inline and external module scripts queue tasks
        // asynchronously rather than running inside appendChild, while sharing
        // the document module map (`count` advances to 4) and ignoring dynamic
        // classic `nomodule` scripts.
        js.eval(R"js(
            window.dynLog = [];
            const nm = document.createElement('script');
            nm.noModule = true;
            nm.textContent = "window.dynLog.push('BAD:dyn-nomodule');";
            document.body.appendChild(nm);

            const nmExt = document.createElement('script');
            nmExt.noModule = true;
            nmExt.src = 'classic_defer.js';
            nmExt.onload = () => window.dynLog.push('BAD:dyn-nm-onload');
            nmExt.onerror = () => window.dynLog.push('BAD:dyn-nm-onerror');
            document.body.appendChild(nmExt);

            const dm = document.createElement('script');
            dm.type = 'module';
            dm.textContent = "import { count, bump } from './shared.js'; bump(); window.dynLog.push('dyn-mod:' + count + ':' + (document.currentScript === null));";
            document.body.appendChild(dm);
            window.dynLog.push('after-append');
        )js");
        assert(js.eval("dynLog.join('|')").to_string() == "after-append");
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
        assert(js.eval("dynLog.join('|')").to_string() == "after-append|dyn-mod:4:true");
    }

    // 2. XHTML (`application/xhtml+xml`) + `<iframe srcdoc>` module scripts.
    {
        auto xdoc = std::make_shared<Document>();
        xdoc->set_url("https://docmod750.test/pages/page.xhtml");
        JsInterpreter xjs(xdoc);
        const std::string xhtml =
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
            "<html xmlns=\"http://www.w3.org/1999/xhtml\"><head>"
            "<script>window.xlog = [];</script>"
            "<script nomodule=\"nomodule\">window.xlog.push('BAD:xhtml-nomodule');</script>"
            "<script type=\"module\">"
            "  import { count, bump } from '../assets/shared.js';"
            "  bump();"
            "  window.xlog.push('xhtml-mod:' + count);"
            "</script>"
            "<script defer=\"defer\" src=\"../assets/classic_defer.js\"></script>"
            "</head><body>"
            "<script>window.order = window.xlog; window.xlog.push('xhtml-sync');</script>"
            "<iframe id=\"sub\" srcdoc=\"&lt;script nomodule&gt;parent.xlog.push('BAD:iframe-nm');&lt;/script&gt;"
            "&lt;script type='module'&gt;import { count, bump } from 'https://docmod750.test/assets/shared.js';"
            "bump(); parent.xlog.push('iframe-mod:' + count);&lt;/script&gt;\"></iframe>"
            "</body></html>";

        assert(xjs.load_xml_page(xhtml, "application/xhtml+xml"));
        xjs.notify_document_loaded();
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(150));
        // Notice each Document (`xdoc` and `iframe` `srcdoc`) owns its own isolated
        // module map, so `shared.js` starts fresh at `count == 1` in both!
        assert(xjs.eval("xlog.join('|')").to_string() ==
               "xhtml-sync|xhtml-mod:1|classic-defer:true|iframe-mod:1");
    }

    // 2b. GC zero-pinning check: module namespace getters and import-environment
    //     getters store their captured `JsValue` targets in `Extra::captured`
    //     rather than inside `std::function`, so dead cyclic module documents do
    //     not pin their realms or module namespaces across collections.
    {
        auto run_cyclic_module_doc = []() {
            auto gdoc = std::make_shared<Document>();
            gdoc->set_url("https://docmod750.test/pages/gc.html");
            JsInterpreter gjs(gdoc);
            gjs.load_page(
                "<!DOCTYPE html><script type=\"module\">"
                "import * as cyc from '../assets/even.js';"
                "import { count, bump } from '../assets/shared.js';"
                "bump();"
                "window.gcAns = (cyc.isEven(6) ? 10 : 0) + count;"
                "</script>");
            assert(gjs.eval("window.gcAns").to_number() == 11.0);
        };
        run_cyclic_module_doc();
        Heap::default_heap().collect_garbage();
        const std::size_t settled_cells = Heap::default_heap().stats().alive_cells;
        for (int i = 0; i < 8; ++i) {
            run_cyclic_module_doc();
        }
        Heap::default_heap().collect_garbage();
        assert(Heap::default_heap().stats().alive_cells <= settled_cells + 32);
    }

    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);

    // 3. HTTP loopback verification: CORS enforcement, `crossorigin` credential
    //    modes, strict JavaScript MIME check, 404 fetch failure caching,
    //    bare-specifier TypeError / parse SyntaxError / runtime EvaluationError
    //    identity caching (`e1 === e2`), and UTF-8 decoding ignoring
    //    `<script charset>` and a `windows-1252` document encoding.
    std::mutex req_mu;
    std::unordered_map<std::string, int> req_counts;
    std::unordered_map<std::string, std::string> seen_cookies;

    uint16_t cross_port = 0;
    LoopbackHttpServer cross_srv([&](const std::string& method,
                                     const std::string& path,
                                     const std::unordered_map<std::string, std::string>& headers,
                                     int& status,
                                     std::vector<std::pair<std::string, std::string>>& resp_headers,
                                     std::string& body) {
        (void)method;
        std::string origin;
        if (auto it = headers.find("origin"); it != headers.end()) origin = it->second;
        std::string cookie;
        if (auto it = headers.find("cookie"); it != headers.end()) cookie = it->second;
        {
            std::lock_guard<std::mutex> lock(req_mu);
            ++req_counts["cross:" + path];
            seen_cookies["cross:" + path] = cookie;
        }
        if (path == "/no-acao.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "window.httpLog.push('BAD:no-acao');";
            return;
        }
        if (path == "/cors-default.js" || path == "/cors-anon.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            resp_headers.push_back({"Access-Control-Allow-Origin", "*"});
            body = std::string("window.httpLog.push('") +
                   (path == "/cors-default.js" ? "cors-default-ok" : "cors-anon-ok") + "');";
            return;
        }
        if (path == "/cors-cred.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            resp_headers.push_back({"Access-Control-Allow-Origin", origin});
            resp_headers.push_back({"Access-Control-Allow-Credentials", "true"});
            body = "window.httpLog.push('cors-cred-ok');";
            return;
        }
        status = 404;
        resp_headers.push_back({"Content-Type", "text/javascript"});
        body = "";
    });
    cross_port = cross_srv.port;

    uint16_t main_port = 0;
    LoopbackHttpServer main_srv([&](const std::string& method,
                                    const std::string& path,
                                    const std::unordered_map<std::string, std::string>& headers,
                                    int& status,
                                    std::vector<std::pair<std::string, std::string>>& resp_headers,
                                    std::string& body) {
        (void)method;
        std::string cookie;
        if (auto it = headers.find("cookie"); it != headers.end()) cookie = it->second;
        {
            std::lock_guard<std::mutex> lock(req_mu);
            ++req_counts["main:" + path];
            seen_cookies["main:" + path] = cookie;
        }
        if (path == "/utf8-bom-euro.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            // UTF-8 BOM + UTF-8 Euro sign U+20AC (\xE2\x82\xAC).
            body = "\xEF\xBB\xBF"
                   "export const symbolCode = '\xE2\x82\xAC'.codePointAt(0);\n";
            return;
        }
        if (path == "/utf8-entry.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "import { symbolCode } from './utf8-bom-euro.js';\n"
                   "window.httpLog.push('utf8:' + symbolCode);\n";
            return;
        }
        if (path == "/bad-mime.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/plain"});
            body = "window.httpLog.push('BAD:mime');";
            return;
        }
        if (path == "/missing-404.js") {
            status = 404;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "window.httpLog.push('BAD:404');";
            return;
        }
        if (path == "/bare.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "import 'unscoped-pkg';\nwindow.httpLog.push('BAD:bare');\n";
            return;
        }
        if (path == "/bad-export.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "export { missingBinding };\n";
            return;
        }
        if (path == "/top-return.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "return 42;\n";
            return;
        }
        if (path == "/redecl-import.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "import { symbolCode } from './utf8-bom-euro.js';\nlet symbolCode = 0;\n";
            return;
        }
        if (path == "/runtime-throw.js") {
            status = 200;
            resp_headers.push_back({"Content-Type", "text/javascript"});
            body = "window.httpLog.push('throw-once');\nthrow new URIError('boom750');\n";
            return;
        }
        status = 404;
        resp_headers.push_back({"Content-Type", "text/plain"});
        body = "not found";
    });
    main_port = main_srv.port;

    // Different ports on `127.0.0.1` are cross-origin for Fetch/CORS while
    // sharing host cookies under RFC 6265, isolating `same-origin` vs
    // `use-credentials` credential gating cleanly over HTTP.
    const std::string main_origin = "http://127.0.0.1:" + std::to_string(main_port);
    const std::string cross_origin = "http://127.0.0.1:" + std::to_string(cross_port);

    {
        auto hdoc = std::make_shared<Document>();
        hdoc->set_url(main_origin + "/page.html");
        hdoc->set_character_set("windows-1252");
        JsInterpreter hjs(hdoc);

        hjs.eval("document.cookie = 'mod_cred_tok=ok; path=/';");

        const std::string html =
            "<!DOCTYPE html><html><head>"
            "<script>"
            "window.httpLog = [];"
            "window.errRecords = [];"
            "window.addEventListener('error', (e) => {"
            "  e.preventDefault();"
            "  const sameAsPrev = window.prevErr === e.error;"
            "  window.prevErr = e.error;"
            "  window.errRecords.push((e.error ? e.error.name : 'null') + ':' + sameAsPrev);"
            "});"
            "</script>"
            "<script nomodule src=\"/nomodule-never.js\"></script>"
            "<script type=\"module\" charset=\"windows-1252\" src=\"/utf8-entry.js\" onload=\"httpLog.push('load:utf8')\"></script>"
            "<script type=\"module\" src=\"/bad-mime.js\" onload=\"httpLog.push('BAD:load-mime')\" onerror=\"httpLog.push('err:mime-1')\"></script>"
            "<script type=\"module\" onerror=\"httpLog.push('err:mime-2')\">import '/bad-mime.js';</script>"
            "<script type=\"module\" src=\"/missing-404.js\" onload=\"httpLog.push('BAD:load-404')\" onerror=\"httpLog.push('err:404-1')\"></script>"
            "<script type=\"module\" onerror=\"httpLog.push('err:404-2')\">import '/missing-404.js';</script>"
            "<script type=\"module\" src=\"/bare.js\" onload=\"httpLog.push('load:bare')\"></script>"
            "<script type=\"module\">import '/bare.js';</script>"
            "<script type=\"module\" src=\"/bad-export.js\" onload=\"httpLog.push('load:bad-export')\"></script>"
            "<script type=\"module\">import '/bad-export.js';</script>"
            "<script type=\"module\" src=\"/top-return.js\" onload=\"httpLog.push('load:top-return')\"></script>"
            "<script type=\"module\" src=\"/redecl-import.js\" onload=\"httpLog.push('load:redecl')\"></script>"
            "<script type=\"module\" src=\"/runtime-throw.js\" onload=\"httpLog.push('load:throw')\"></script>"
            "<script type=\"module\">import '/runtime-throw.js'; httpLog.push('BAD:after-throw');</script>"
            "<script type=\"module\" src=\"" + cross_origin + "/no-acao.js\" onload=\"httpLog.push('BAD:no-acao-load')\" onerror=\"httpLog.push('err:no-acao')\"></script>"
            "<script type=\"module\" src=\"" + cross_origin + "/cors-default.js\" onload=\"httpLog.push('load:cors-default')\"></script>"
            "<script type=\"module\" crossorigin=\"anonymous\" src=\"" + cross_origin + "/cors-anon.js\" onload=\"httpLog.push('load:cors-anon')\"></script>"
            "<script type=\"module\" crossorigin=\"use-credentials\" src=\"" + cross_origin + "/cors-cred.js\" onload=\"httpLog.push('load:cors-cred')\"></script>"
            "</head><body></body></html>";

        hjs.load_page(html);
        Heap::default_heap().collect_garbage();
        hjs.notify_document_loaded();

        assert(hjs.eval("httpLog.join('|')").to_string() ==
               "utf8:8364|load:utf8|"
               "err:mime-1|err:mime-2|"
               "err:404-1|err:404-2|"
               "load:bare|"
               "load:bad-export|"
               "load:top-return|"
               "load:redecl|"
               "throw-once|load:throw|"
               "err:no-acao|"
               "cors-default-ok|load:cors-default|"
               "cors-anon-ok|load:cors-anon|"
               "cors-cred-ok|load:cors-cred");

        assert(hjs.eval("errRecords.join('|')").to_string() ==
               "TypeError:false|TypeError:true|"
               "SyntaxError:false|SyntaxError:true|"
               "SyntaxError:false|"
               "SyntaxError:false|"
               "URIError:false|URIError:true");

        {
            std::lock_guard<std::mutex> lock(req_mu);
            assert(req_counts["main:/nomodule-never.js"] == 0);
            assert(req_counts["main:/bad-mime.js"] == 1);
            assert(req_counts["main:/missing-404.js"] == 1);
            assert(req_counts["main:/bare.js"] == 1);
            assert(req_counts["main:/bad-export.js"] == 1);
            assert(req_counts["main:/runtime-throw.js"] == 1);
            // Default `"same-origin"` and `crossorigin="anonymous"` send
            // cookies to `main_origin` and omit them to `cross_origin`;
            // `crossorigin="use-credentials"` includes cookies cross-origin.
            assert(seen_cookies["main:/utf8-entry.js"].find("mod_cred_tok=ok") != std::string::npos);
            assert(seen_cookies["cross:/cors-default.js"].find("mod_cred_tok=ok") == std::string::npos);
            assert(seen_cookies["cross:/cors-anon.js"].find("mod_cred_tok=ok") == std::string::npos);
            assert(seen_cookies["cross:/cors-cred.js"].find("mod_cred_tok=ok") != std::string::npos);
        }

        // Navigating to a fresh page resets the document module map so
        // `/runtime-throw.js` is fetched afresh for the new document.
        hjs.load_page(
            "<!DOCTYPE html><script>window.navLog = [];</script>"
            "<script type=\"module\" src=\"/runtime-throw.js\" onload=\"navLog.push('reloaded')\"></script>");
        assert(hjs.eval("navLog.join('|')").to_string() == "reloaded");
        {
            std::lock_guard<std::mutex> lock(req_mu);
            assert(req_counts["main:/runtime-throw.js"] == 2);
        }
    }

    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(20));
    Heap::default_heap().collect_garbage();
}
