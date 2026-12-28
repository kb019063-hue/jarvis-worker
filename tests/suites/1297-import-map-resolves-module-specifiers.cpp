// Phase 1297, finding 1297: `<script type="importmap">` parsing, storage,
// and specifier resolution, each case cross-checked against Chromium
// 158.0.0 (tools/importmap/probe.py answers chrome's column; this suite
// holds the engine to the same values).

namespace {

// The cross-origin address needs a real response header: the mapped
// origin directory serves files without `Access-Control-Allow-Origin`,
// and a module fetch from another origin is refused without it. This is
// the loopback server of suites 750/1280, answering every GET with the
// one module the absolute-address case fetches.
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
                    const std::size_t sp2 = sp1 == std::string::npos ? std::string::npos
                                                                    : req_line.find(' ', sp1 + 1);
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

// The probe's pages in one line each: a page path, the import map JSON
// tags (or a raw tag), an optional module placed before the map, the
// main module, and the value Chromium 158 answers — `err` when the
// module never sets `window.__R`.
struct ImportMapCase {
    const char* page;
    std::vector<std::string> maps;
    std::string early;
    std::string main;
    const char* want;
};

std::string import_map_answer(const std::string& page_path, const std::string& html) {
    auto cdoc = std::make_shared<Document>();
    cdoc->set_url("https://imap1297.test" + page_path);
    JsInterpreter cjs(cdoc);
    cjs.load_page("<!DOCTYPE html><meta charset=utf-8>" + html);
    cjs.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
    return cjs.eval("typeof window.__R === 'undefined' ? 'err' : String(window.__R)")
        .to_string();
}

void write_import_map_module(const std::filesystem::path& root, const std::string& rel,
                             const std::string& stem) {
    std::filesystem::path file = root / rel;
    std::filesystem::create_directories(file.parent_path());
    std::ofstream f(file);
    f << "export const v = '" << stem << "';\n";
}

}  // namespace

TEST(import_map_resolves_module_specifiers_like_chromium_158) {
    using namespace litebird;
    namespace fs = std::filesystem;

    const fs::path root =
        fs::temp_directory_path() /
        ("litebird_import_map_1297_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root);

    // Every target module answers with its file's stem, the way the probe's
    // server does: `window.__R` then reads which address was fetched.
    const std::vector<std::pair<std::string, std::string>> targets = {
        {"/m/exact/real.js", "real"},
        {"/m/bare/real.js", "real"},
        {"/m/prefix/dir/deep/x.js", "x"},
        {"/m/lp/a/y.js", "y"},
        {"/m/lp/b/x.js", "x"},
        {"/m/scope/root.js", "root"},
        {"/m/scope/feat.js", "feat"},
        {"/m/sl/root.js", "root"},
        {"/m/sl/a.js", "a"},
        {"/m/sl/b.js", "b"},
        {"/case/real.js", "real"},
        {"/m/absolute/real.js", "real"},
        {"/m/ans/ok/x.js", "x"},
        {"/m/sm1/one.js", "one"},
        {"/m/am/early.js", "early"},
        {"/m/am/late.js", "late"},
        {"/m/dyn/real.js", "real"},
        {"/m/sf/root.js", "root"},
        {"/m/if/real.js", "real"},
        {"/m/sr/root.js", "root"},
        {"/m/sr/feat.js", "feat"},
        {"/m/pns/real.js", "real"},
    };
    for (const auto& [rel, stem] : targets) {
        write_import_map_module(root, rel.substr(1), stem);
    }

    ResourceLoader::set_origin_root_for_testing("https://imap1297.test", root.string());

    LoopbackHttpServer cross_srv([&](const std::string& method, const std::string& path,
                                     const std::unordered_map<std::string, std::string>& headers,
                                     int& status,
                                     std::vector<std::pair<std::string, std::string>>& resp_headers,
                                     std::string& body) {
        (void)method;
        (void)path;
        (void)headers;
        status = 200;
        resp_headers.push_back({"Content-Type", "text/javascript"});
        resp_headers.push_back({"Access-Control-Allow-Origin", "*"});
        body = "export const v = 'real';\n";
    });
    const std::string cross = "http://127.0.0.1:" + std::to_string(cross_srv.port);
    const std::vector<ImportMapCase> cases = {
        // --- The imports table: exact keys, prefix keys, longest wins. ---
        {"/case/exact",
         {R"({"imports": {"./alias.js": "/m/exact/real.js"}})"},
         "",
         "import {v} from './alias.js'; window.__R = v;",
         "real"},
        {"/case/bare",
         {R"({"imports": {"pkg": "/m/bare/real.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "real"},
        {"/case/prefix",
         {R"({"imports": {"lib/": "/m/prefix/dir/"}})"},
         "",
         "import {v} from 'lib/deep/x.js'; window.__R = v;",
         "x"},
        {"/case/longest-prefix",
         {R"({"imports": {"lib/": "/m/lp/a/", "lib/deep/": "/m/lp/b/"}})"},
         "",
         "import {v} from 'lib/deep/x.js';\n"
         "import {v as w} from 'lib/y.js';\n"
         "window.__R = v + ',' + w;",
         "x,y"},

        // --- Scopes: the referrer's URL prefix picks the table. ---
        {"/features/scope1",
         {R"({"imports": {"pkg": "/m/scope/root.js"},)"
          R"( "scopes": {"/features/": {"pkg": "/m/scope/feat.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "feat"},
        {"/case/scope1",
         {R"({"imports": {"pkg": "/m/scope/root.js"},)"
          R"( "scopes": {"/features/": {"pkg": "/m/scope/feat.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "root"},
        {"/features/deep/sl",
         {R"({"imports": {"pkg": "/m/sl/root.js"},)"
          R"( "scopes": {"/features/": {"pkg": "/m/sl/a.js"},)"
          R"(            "/features/deep/": {"pkg": "/m/sl/b.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "b"},
        {"/features/sl",
         {R"({"imports": {"pkg": "/m/sl/root.js"},)"
          R"( "scopes": {"/features/": {"pkg": "/m/sl/a.js"},)"
          R"(            "/features/deep/": {"pkg": "/m/sl/b.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "a"},
        {"/features/sf",
         {R"({"imports": {"pkg": "/m/sf/root.js"},)"
          R"( "scopes": {"/features/": {"other": "/m/sf/other.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "root"},
        {"/features/rs",
         {R"({"imports": {"pkg": "/m/sr/root.js"},)"
          R"( "scopes": {"./": {"pkg": "/m/sr/feat.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "feat"},

        // --- Addresses: relative, cross-origin absolute, page-relative
        //     specifiers with and without a map. ---
        {"/case/rel",
         {R"({"imports": {"pkg": "./real.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "real"},
        {"/case/absolute",
         {R"({"imports": {"pkg": ")" + cross + R"(/m/absolute/real.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "real"},
        {"/case/mpr",
         {R"({"imports": {"pkg": "/m/mpr/real.js"}})"},
         "",
         "import {v} from './real.js'; window.__R = v;",
         "real"},
        {"/case/relative-no-map",
         {},
         "",
         "import {v} from './real.js'; window.__R = v;",
         "real"},

        // --- What is not a map: broken JSON, a top-level array, `imports`
        //     that is not an object — the whole map is refused. ---
        {"/case/invalid-json",
         {"not json {"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "err"},
        {"/case/array-json",
         {"[1, 2]"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "err"},
        {"/case/imports-not-object",
         {R"({"imports": 5, "scopes": {"/": {"pkg": "/m/ino/real.js"}}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "err"},

        // --- One bad entry is skipped; the map stands. ---
        {"/case/address-not-string",
         {R"({"imports": {"pkg": 5, "ok/": "/m/ans/ok/"}})"},
         "",
         "import {v} from 'ok/x.js'; window.__R = v;",
         "x"},
        {"/case/pns-lib",
         {R"({"imports": {"lib/": "/m/pns/dir", "pkg": "/m/pns/real.js"}})"},
         "",
         "import {v} from 'lib/x.js'; window.__R = v;",
         "err"},
        {"/case/pns-pkg",
         {R"({"imports": {"lib/": "/m/pns/dir", "pkg": "/m/pns/real.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "real"},

        // --- Which map is the document's: the first that parses, even a
        //     map that comes after a module has already been fetched. ---
        {"/case/second-map",
         {R"({"imports": {"pkg": "/m/sm1/one.js"}})",
          R"({"imports": {"pkg": "/m/sm1/two.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "one"},
        {"/case/invalid-first",
         {"not json {", R"({"imports": {"pkg": "/m/if/real.js"}})"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "real"},
        {"/case/map-after-module",
         {R"({"imports": {"pkg": "/m/am/late.js"}})"},
         "<script type=\"module\">import \"/m/am/early.js\";</script>",
         "import {v} from 'pkg'; window.__R = v;",
         "late"},

        // --- No map, or a map that never loads: a bare specifier fails. ---
        {"/case/no-map-bare",
         {},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "err"},
        {"/case/external-src",
         {"<script type=\"importmap\" src=\"/im/ext.json\"></script>"},
         "",
         "import {v} from 'pkg'; window.__R = v;",
         "err"},

        // --- `import()` consults the map too. ---
        {"/case/dynamic",
         {R"({"imports": {"pkg": "/m/dyn/real.js"}})"},
         "",
         "import('pkg').then(function (m) { window.__R = m.v; });",
         "real"},
    };

    for (const auto& c : cases) {
        std::string html = c.early;
        for (const std::string& map : c.maps) {
            html += map.starts_with("<") ? map
                                         : "<script type=\"importmap\">" + map +
                                               "</script>";
        }
        html += "<script type=\"module\">" + c.main + "</script>";
        const std::string got = import_map_answer(c.page, html);
        assert(got == c.want);
    }

    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);
}
