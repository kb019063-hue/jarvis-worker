// Phase 1280, finding 1280: `X-Content-Type-Options: nosniff`, and what
// the reference browser refuses without it. Chromium 158.0.0 answered all
// 64 cases of tools/nosniff/matrix.py (classic scripts, module scripts and
// stylesheets, each Content-Type with and without the header, the header
// value's case, a value that is not `nosniff`, no Content-Type at all, and
// a refused script's error event); this suite holds the engine to those
// answers. Before the change the engine ran every classic script and
// applied every stylesheet whatever the headers said; now a classic script
// under nosniff that is not a JavaScript MIME type does not run, a
// blockable type (image/, audio/, video/, text/csv) does not run with or
// without the header, a stylesheet whose Content-Type is present and not
// `text/css` does not apply whatever the origin (this used to be asked of
// cross-origin responses only), and under the header one with no
// Content-Type at all does not apply either. Module scripts refused
// non-JavaScript types before this phase and still do: the header changes
// nothing for them.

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

// One row of the matrix: `id` names the case in the page and in the
// answers, `kind` is c(lassic), m(odule), s(tyle) or an e(vent) probe,
// `slug` is the Content-Type's name as the page's URLs carry it (0 means
// the response has no Content-Type header at all), and `n` is the
// X-Content-Type-Options value's case: 0 none, 1 `nosniff`, 2 `NOSNIFF`,
// 3 a value that is not `nosniff`.
struct NosniffCase {
    std::string id;
    char kind;
    std::string slug;
    int n;
};

const char* content_type_for(const std::string& slug) {
    if (slug == "js") return "text/javascript";
    if (slug == "html") return "text/html";
    if (slug == "plain") return "text/plain";
    if (slug == "json") return "application/json";
    if (slug == "png") return "image/png";
    if (slug == "css") return "text/css";
    if (slug == "audio") return "audio/mpeg";
    if (slug == "video") return "video/mp4";
    if (slug == "csv") return "text/csv";
    return nullptr;  // "none"
}

const char* nosniff_value_for(int n) {
    if (n == 1) return "nosniff";
    if (n == 2) return "NOSNIFF";
    if (n == 3) return "nonsense";
    return nullptr;
}

// Chromium 158.0.0's answer for the case: 1 when the script ran, the
// stylesheet applied, or the event fired. The rules are the measurement's,
// one line each (tools/nosniff/matrix.py, 20 December 2026).
int want_for(const NosniffCase& c) {
    if (c.kind == 'e') return 1;  // both probes fired: load on a script that ran, error on one refused
    if (c.kind == 'm') return c.slug == "js" ? 1 : 0;  // modules: JavaScript MIME or nothing, header or no
    if (c.kind == 's') {
        if (c.slug == "css") return 1;                       // text/css applies, with or without the header
        if (c.slug == "none") return c.n == 0 ? 1 : 0;       // no Content-Type applies unless nosniff says no
        return 0;                                            // any other present Content-Type never applies
    }
    // classic
    if (c.slug == "js") return 1;  // a JavaScript MIME type runs, whatever the headers say
    if (c.slug == "png" || c.slug == "audio" || c.slug == "video" || c.slug == "csv") return 0;  // blockable, header or no
    if (c.slug == "none") return c.n == 1 ? 0 : 1;  // no Content-Type runs unless nosniff says no
    return (c.n == 0 || c.n == 3) ? 1 : 0;          // html, plain, json, css: refused only under the header's token
}

std::vector<NosniffCase> nosniff_cases() {
    std::vector<NosniffCase> cases;
    const std::vector<std::string> slugs = {"js", "html", "plain", "json", "png", "css",
                                            "audio", "video", "csv", "none"};
    for (const std::string& slug : slugs) {
        for (char kind : {'c', 'm', 's'}) {
            for (int n : {0, 1}) {
                cases.push_back(NosniffCase{std::string(1, kind) + "_" + slug + "_" + std::to_string(n),
                                            kind, slug, n});
            }
        }
    }
    cases.push_back(NosniffCase{"c_html_2", 'c', "html", 2});
    cases.push_back(NosniffCase{"c_html_3", 'c', "html", 3});
    // The event probes: an inert body, so the answer is the event itself.
    cases.push_back(NosniffCase{"e_c_html_0", 'e', "html", 0});  // a script that runs: load
    cases.push_back(NosniffCase{"e_c_html_1", 'e', "html", 1});  // a script refused under nosniff: error
    return cases;
}

// The page tools/nosniff/matrix.py serves, built here instead: classic
// scripts first (they run in order during the parse), then modules, then
// the stylesheets and their probe divs, and the two inert event probes.
// `cross` is a second origin's stylesheet for the cross-origin case.
std::string page_for(const std::vector<NosniffCase>& cases, const std::string& cross) {
    std::string ids = "[";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        if (i) ids += ",";
        ids += "\"" + cases[i].id + "\"";
    }
    ids += "]";
    std::string page =
        "<!DOCTYPE html><meta charset=utf-8><title>nosniff matrix</title>"
        "<script>window.__R = {}; window.__IDS = " + ids + ";</script>";
    auto src_url = [](const NosniffCase& c) {
        std::string url = "/s?id=" + c.id + "&mime=" + c.slug + "&n=" + std::to_string(c.n);
        if (c.kind == 'e') url += "&inert=1";
        return url;
    };
    auto link_url = [](const NosniffCase& c) {
        return "/c?id=" + c.id + "&mime=" + c.slug + "&n=" + std::to_string(c.n);
    };
    for (const NosniffCase& c : cases) {
        if (c.kind == 'c') {
            page += "<script src=\"" + src_url(c) + "\"></script>";
        }
    }
    for (const NosniffCase& c : cases) {
        if (c.kind == 'm') {
            page += "<script type=module src=\"" + src_url(c) + "\"></script>";
        }
    }
    for (const NosniffCase& c : cases) {
        if (c.kind == 's') {
            page += "<link rel=stylesheet href=\"" + link_url(c) + "\">";
        }
    }
    for (const NosniffCase& c : cases) {
        if (c.kind == 's') {
            page += "<div id=\"" + c.id + "\"></div>";
        }
    }
    for (const NosniffCase& c : cases) {
        if (c.kind == 'e') {
            const char* event = (c.id == "e_c_html_0") ? "onload" : "onerror";
            page += "<script src=\"" + src_url(c) + "\" " + event +
                    "='window.__R[\"" + c.id + "\"] = 1'></script>";
        }
    }
    // The cross-origin stylesheet: a second loopback port is a second
    // origin, and its text/html body must not apply there either.
    page += "<link rel=stylesheet href=\"" + cross + "/c?id=x_cross&mime=html&n=0\">"
            "<div id=\"x_cross\"></div>";
    return page;
}

std::string query_of(const std::string& path, const std::string& key) {
    // The parameter after `?` or `&`, never a stretch of another word.
    std::size_t at = std::string::npos;
    if (const std::size_t first = path.find("?" + key + "="); first != std::string::npos) at = first;
    if (const std::size_t next = path.find("&" + key + "="); next != std::string::npos &&
        (at == std::string::npos || next < at)) {
        at = next;
    }
    if (at == std::string::npos) return "";
    std::string value = path.substr(at + key.size() + 2);  // past `?key=` / `&key=`
    const std::size_t stop = value.find('&');
    if (stop != std::string::npos) value.erase(stop);
    return value;
}

void expect_answers(const std::string& label, const std::string& got, const std::string& want) {
    if (got == want) return;
    std::cerr << "Phase 1280 " << label << ":\n  got:  " << got << "\n  want: " << want << "\n";
    assert(got == want);
}

}  // namespace

TEST(nosniff_refuses_what_the_reference_browser_refuses) {
    using namespace litebird;

    LoopbackHttpServer server([](const std::string&, const std::string& path,
                                 const std::unordered_map<std::string, std::string>&,
                                 int& status, std::vector<std::pair<std::string, std::string>>& resp_headers,
                                 std::string& body) {
        status = 200;
        if (path.rfind("/s?", 0) != 0 && path.rfind("/c?", 0) != 0) {
            status = 404;
            body = "not found";
            return;
        }
        const std::string id = query_of(path, "id");
        const std::string slug = query_of(path, "mime");
        const int n = std::atoi(query_of(path, "n").c_str());
        if (const char* ctype = content_type_for(slug)) {
            resp_headers.emplace_back("Content-Type", ctype);
        }
        if (const char* value = nosniff_value_for(n)) {
            resp_headers.emplace_back("X-Content-Type-Options", value);
        }
        if (path.rfind("/s?", 0) == 0) {
            body = query_of(path, "inert") == "1"
                       ? "/* an inert body: the answer is the event, not this */"
                       : "window.__R[\"" + id + "\"] = 1;";
        } else {
            body = "#" + id + " { color: rgb(1, 2, 3); }";
        }
    });
    // The second origin, for the stylesheet that crosses it.
    LoopbackHttpServer cross_server([](const std::string&, const std::string&,
                                       const std::unordered_map<std::string, std::string>&,
                                       int& status, std::vector<std::pair<std::string, std::string>>& resp_headers,
                                       std::string& body) {
        status = 200;
        resp_headers.emplace_back("Content-Type", "text/html");
        body = "<p>an error page a stylesheet must not adopt</p>";
    });

    const std::string base = "http://127.0.0.1:" + std::to_string(server.port);
    const std::string cross = "http://127.0.0.1:" + std::to_string(cross_server.port);
    const std::vector<NosniffCase> cases = nosniff_cases();

    auto doc = std::make_shared<Document>();
    doc->set_url(base + "/index.html");
    JsInterpreter js(doc);
    js.load_page(page_for(cases, cross));

    // The classic scripts, the two event probes and the stylesheets have
    // all settled by the end of the parse: the scripts ran or were refused
    // in order, the stylesheets were fetched as their links were seen.
    std::string want_scripts;
    std::string want_modules;
    // The answers of one half of the matrix: the module scripts, or
    // everything else, in the page's order.
    auto answers_js = [&](bool modules) {
        return js.eval(
                   "(function () {"
                   "  var out = [];"
                   "  for (var i = 0; i < window.__IDS.length; i++) {"
                   "    var id = window.__IDS[i];"
                   "    if ((id.charAt(0) === 'm') !== " + std::string(modules ? "true" : "false") + ") continue;"
                   "    if (id.charAt(0) === 's') {"
                   "      var el = document.getElementById(id);"
                   "      out.push(id + '=' + (el && getComputedStyle(el).color === 'rgb(1, 2, 3)' ? 1 : 0));"
                   "    } else {"
                   "      out.push(id + '=' + (window.__R && window.__R[id] ? 1 : 0));"
                   "    }"
                   "  }"
                   "  return out.join('|');"
                   "})()")
               .to_string();
    };
    std::string got = answers_js(false);
    for (const NosniffCase& c : cases) {
        if (c.kind == 'm') continue;
        const std::string entry = c.id + "=" + std::to_string(want_for(c));
        want_scripts += want_scripts.empty() ? entry : "|" + entry;
    }
    expect_answers("classic scripts, events and stylesheets", got, want_scripts);

    // The module scripts run after the document is told it loaded, on the
    // event loop's clock, and refuse their non-JavaScript types as they
    // did before this phase: the header changes nothing for them.
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
    for (const NosniffCase& c : cases) {
        if (c.kind != 'm') continue;
        const std::string entry = c.id + "=" + std::to_string(want_for(c));
        want_modules += want_modules.empty() ? entry : "|" + entry;
    }
    expect_answers("module scripts", answers_js(true), want_modules);

    // The cross-origin stylesheet: text/html from another origin does not
    // apply, as it did before this phase and as the same-origin cases now
    // do too.
    const std::string cross_got =
        js.eval("(function () {"
                "  var el = document.getElementById('x_cross');"
                "  return 'x_cross=' + (el && getComputedStyle(el).color === 'rgb(1, 2, 3)' ? 1 : 0);"
                "})()")
            .to_string();
    expect_answers("cross-origin stylesheet", cross_got, "x_cross=0");

    CookieJar::default_jar().clear();
    ResourceLoader::clear_http_cache();
}
