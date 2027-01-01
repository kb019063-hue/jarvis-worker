#include "litebird/net/WebSocket.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomEventDispatch.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Storage.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/net/Deflate.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/net/UrlParser.hpp"

#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <fcntl.h>
#include <initializer_list>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <random>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

namespace litebird {

namespace {

constexpr size_t kMaxHandshakeBytes = 65536;
constexpr size_t kMaxMessageBytes = 16u * 1024u * 1024u; // 16 MiB per frame/message
constexpr int kConnectTimeoutMs = 5000;
constexpr int kHandshakeTimeoutMs = 5000;
constexpr int kCloseHandshakeTimeoutMs = 1500;

void ensure_sigpipe_ignored() {
#ifdef SIGPIPE
    static const bool installed = []() {
        struct sigaction old_sa{};
        if (::sigaction(SIGPIPE, nullptr, &old_sa) == 0 && old_sa.sa_handler == SIG_DFL) {
            struct sigaction sa{};
            sa.sa_handler = SIG_IGN;
            sigemptyset(&sa.sa_mask);
            (void)::sigaction(SIGPIPE, &sa, nullptr);
        }
        return true;
    }();
    (void)installed;
#endif
}

std::mutex& ca_bundle_mutex() {
    static auto* m = new std::mutex();
    return *m;
}

std::string& ca_bundle_storage() {
    static auto* s = new std::string();
    return *s;
}

std::string effective_ca_bundle() {
    {
        std::lock_guard<std::mutex> lock(ca_bundle_mutex());
        if (!ca_bundle_storage().empty()) return ca_bundle_storage();
    }
    if (const char* env = std::getenv("LITEBIRD_SSL_CA_FILE"); env && *env) {
        return std::string(env);
    }
    return {};
}

// Runtime-loaded OpenSSL 3 / 1.1 client bindings (no -dev headers needed).
struct WsOpenSslApi {
    using SSL_METHOD = void;
    using SSL_CTX = void;
    using SSL = void;
    using BIO = void;
    using X509_VERIFY_PARAM = void;

    void* ssl_handle{nullptr};
    void* crypto_handle{nullptr};
    bool available{false};

    const SSL_METHOD* (*TLS_client_method_fn)() = nullptr;
    SSL_CTX* (*SSL_CTX_new_fn)(const SSL_METHOD*) = nullptr;
    void (*SSL_CTX_free_fn)(SSL_CTX*) = nullptr;
    long (*SSL_CTX_ctrl_fn)(SSL_CTX*, int, long, void*) = nullptr;
    int (*SSL_CTX_set_default_verify_paths_fn)(SSL_CTX*) = nullptr;
    int (*SSL_CTX_load_verify_locations_fn)(SSL_CTX*, const char*, const char*) = nullptr;
    void (*SSL_CTX_set_verify_fn)(SSL_CTX*, int, void*) = nullptr;
    SSL* (*SSL_new_fn)(SSL_CTX*) = nullptr;
    void (*SSL_free_fn)(SSL*) = nullptr;
    int (*SSL_set_fd_fn)(SSL*, int) = nullptr;
    long (*SSL_ctrl_fn)(SSL*, int, long, void*) = nullptr;
    int (*SSL_set1_host_fn)(SSL*, const char*) = nullptr;
    X509_VERIFY_PARAM* (*SSL_get0_param_fn)(SSL*) = nullptr;
    int (*X509_VERIFY_PARAM_set1_ip_asc_fn)(X509_VERIFY_PARAM*, const char*) = nullptr;
    int (*X509_VERIFY_PARAM_set_flags_fn)(X509_VERIFY_PARAM*, unsigned long) = nullptr;
    int (*SSL_connect_fn)(SSL*) = nullptr;
    void (*SSL_set_bio_fn)(SSL*, BIO*, BIO*) = nullptr;
    const BIO* (*BIO_s_mem_fn)() = nullptr;
    BIO* (*BIO_new_fn)(const BIO*) = nullptr;
    int (*BIO_read_fn)(BIO*, void*, int) = nullptr;
    int (*BIO_write_fn)(BIO*, const void*, int) = nullptr;
    long (*BIO_ctrl_pending_fn)(BIO*) = nullptr;
    int (*BIO_free_fn)(BIO*) = nullptr;
    int (*SSL_read_fn)(SSL*, void*, int) = nullptr;
    int (*SSL_write_fn)(SSL*, const void*, int) = nullptr;
    int (*SSL_pending_fn)(const SSL*) = nullptr;
    int (*SSL_shutdown_fn)(SSL*) = nullptr;
    int (*SSL_get_error_fn)(const SSL*, int) = nullptr;
    long (*SSL_get_verify_result_fn)(const SSL*) = nullptr;
    // Optional, as in the loader: without it the message keeps the code but
    // loses the words. It never takes the socket's TLS layer with it.
    const char* (*X509_verify_cert_error_string_fn)(long) = nullptr;
    int (*RAND_bytes_fn)(unsigned char*, int) = nullptr;

    static const WsOpenSslApi& instance() {
        static const WsOpenSslApi* api = []() {
            auto* out = new WsOpenSslApi();
            static constexpr const char* kSslCandidates[] = {
                "libssl.so.3",
                "libssl.so.1.1",
                "libssl.so",
                "/usr/lib/x86_64-linux-gnu/libssl.so.3",
                "/lib/x86_64-linux-gnu/libssl.so.3",
                "/usr/lib/aarch64-linux-gnu/libssl.so.3"
            };
            static constexpr const char* kCryptoCandidates[] = {
                "libcrypto.so.3",
                "libcrypto.so.1.1",
                "libcrypto.so",
                "/usr/lib/x86_64-linux-gnu/libcrypto.so.3",
                "/lib/x86_64-linux-gnu/libcrypto.so.3",
                "/usr/lib/aarch64-linux-gnu/libcrypto.so.3"
            };
            for (const char* name : kSslCandidates) {
                out->ssl_handle = ::dlopen(name, RTLD_LAZY | RTLD_LOCAL);
                if (out->ssl_handle) break;
            }
            for (const char* name : kCryptoCandidates) {
                out->crypto_handle = ::dlopen(name, RTLD_LAZY | RTLD_LOCAL);
                if (out->crypto_handle) break;
            }
            if (!out->ssl_handle) return out;

            auto load_ssl = [&](auto& fn, const char* sym) -> bool {
                void* p = ::dlsym(out->ssl_handle, sym);
                if (!p && out->crypto_handle) p = ::dlsym(out->crypto_handle, sym);
                if (!p) return false;
                std::memcpy(&fn, &p, sizeof(p));
                return true;
            };

            const bool ok =
                load_ssl(out->TLS_client_method_fn, "TLS_client_method") &&
                load_ssl(out->SSL_CTX_new_fn, "SSL_CTX_new") &&
                load_ssl(out->SSL_CTX_free_fn, "SSL_CTX_free") &&
                load_ssl(out->SSL_CTX_set_default_verify_paths_fn, "SSL_CTX_set_default_verify_paths") &&
                load_ssl(out->SSL_CTX_load_verify_locations_fn, "SSL_CTX_load_verify_locations") &&
                load_ssl(out->SSL_CTX_set_verify_fn, "SSL_CTX_set_verify") &&
                load_ssl(out->SSL_new_fn, "SSL_new") &&
                load_ssl(out->SSL_free_fn, "SSL_free") &&
                load_ssl(out->SSL_set_fd_fn, "SSL_set_fd") &&
                load_ssl(out->SSL_ctrl_fn, "SSL_ctrl") &&
                load_ssl(out->SSL_set1_host_fn, "SSL_set1_host") &&
                load_ssl(out->SSL_get0_param_fn, "SSL_get0_param") &&
                load_ssl(out->X509_VERIFY_PARAM_set1_ip_asc_fn, "X509_VERIFY_PARAM_set1_ip_asc") &&
                load_ssl(out->X509_VERIFY_PARAM_set_flags_fn, "X509_VERIFY_PARAM_set_flags") &&
                load_ssl(out->SSL_connect_fn, "SSL_connect") &&
                load_ssl(out->SSL_set_bio_fn, "SSL_set_bio") &&
                load_ssl(out->BIO_s_mem_fn, "BIO_s_mem") &&
                load_ssl(out->BIO_new_fn, "BIO_new") &&
                load_ssl(out->BIO_read_fn, "BIO_read") &&
                load_ssl(out->BIO_write_fn, "BIO_write") &&
                load_ssl(out->BIO_ctrl_pending_fn, "BIO_ctrl_pending") &&
                load_ssl(out->BIO_free_fn, "BIO_free") &&
                load_ssl(out->SSL_read_fn, "SSL_read") &&
                load_ssl(out->SSL_write_fn, "SSL_write") &&
                load_ssl(out->SSL_shutdown_fn, "SSL_shutdown") &&
                load_ssl(out->SSL_get_error_fn, "SSL_get_error") &&
                load_ssl(out->SSL_get_verify_result_fn, "SSL_get_verify_result");

            (void)load_ssl(out->SSL_CTX_ctrl_fn, "SSL_CTX_ctrl");
            (void)load_ssl(out->SSL_pending_fn, "SSL_pending");
            (void)load_ssl(out->X509_verify_cert_error_string_fn, "X509_verify_cert_error_string");
            (void)load_ssl(out->RAND_bytes_fn, "RAND_bytes");
            out->available = ok;
            return out;
        }();
        return *api;
    }
};

// ---------------------------------------------------------------------------
// Process-wide exit safety & active WebSocket registry
// ---------------------------------------------------------------------------

std::atomic<bool> g_ws_shutting_down{false};

std::shared_ptr<WebSocketEventSink> main_ws_event_sink() {
    static auto* holder = new std::shared_ptr<WebSocketEventSink>([]() {
        auto s = std::make_shared<WebSocketEventSink>();
        s->loop = &EventLoop::default_loop();
        s->alive = true;
        return s;
    }());
    return *holder;
}

struct WebSocketRegistry {
    std::mutex mutex;
    std::vector<std::weak_ptr<WebSocketObject>> sockets;

    static WebSocketRegistry& instance() {
        static auto* reg = new WebSocketRegistry();
        return *reg;
    }

    void add(const std::shared_ptr<WebSocketObject>& ws) {
        std::lock_guard<std::mutex> lock(mutex);
        sockets.erase(
            std::remove_if(sockets.begin(), sockets.end(),
                           [](const std::weak_ptr<WebSocketObject>& w) { return w.expired(); }),
            sockets.end());
        sockets.push_back(ws);
    }

    std::vector<std::shared_ptr<WebSocketObject>> take_live() {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::shared_ptr<WebSocketObject>> live;
        for (const auto& w : sockets) {
            if (auto s = w.lock()) live.push_back(std::move(s));
        }
        sockets.clear();
        return live;
    }
};

void atexit_shutdown_websockets() {
    g_ws_shutting_down.store(true, std::memory_order_release);
    main_ws_event_sink()->shutdown();
    while (true) {
        auto live = WebSocketRegistry::instance().take_live();
        if (live.empty()) break;
        for (const auto& ws : live) {
            ws->request_stop();
        }
        for (const auto& ws : live) {
            ws->join_for_shutdown();
        }
    }
}

void ensure_ws_atexit_registered() {
    static std::once_flag once;
    std::call_once(once, []() {
        // Warm up singletons and OpenSSL (so OPENSSL_cleanup is registered via
        // atexit() BEFORE atexit_shutdown_websockets and therefore runs AFTER
        // all WebSocket threads have been stopped and joined).
        (void)Heap::default_heap();
        (void)main_ws_event_sink();
        (void)ca_bundle_mutex();
        (void)ca_bundle_storage();
        const WsOpenSslApi& ssl_api = WsOpenSslApi::instance();
        if (ssl_api.available && ssl_api.TLS_client_method_fn &&
            ssl_api.SSL_CTX_new_fn && ssl_api.SSL_CTX_free_fn) {
            void* warm_ctx = ssl_api.SSL_CTX_new_fn(ssl_api.TLS_client_method_fn());
            if (warm_ctx) ssl_api.SSL_CTX_free_fn(warm_ctx);
        }
        if (ssl_api.RAND_bytes_fn) {
            uint8_t seed_probe = 0;
            (void)ssl_api.RAND_bytes_fn(&seed_probe, 1);
        }
        std::atexit(atexit_shutdown_websockets);
    });
}

// ---------------------------------------------------------------------------
// Parsing, HTTP token, origin, mixed-content, and UTF-8 helpers
// ---------------------------------------------------------------------------

std::string ascii_lower(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string trim_ows(std::string_view sv) {
    size_t b = 0;
    size_t e = sv.size();
    while (b < e && (sv[b] == ' ' || sv[b] == '\t')) ++b;
    while (e > b && (sv[e - 1] == ' ' || sv[e - 1] == '\t')) --e;
    return std::string(sv.substr(b, e - b));
}

bool contains_control_chars(std::string_view sv) {
    for (unsigned char c : sv) {
        if (c < 0x20 || c == 0x7f) return true;
    }
    return false;
}

bool is_http_token_char(unsigned char c) {
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return true;
    switch (c) {
        case '!': case '#': case '$': case '%': case '&': case '\'': case '*':
        case '+': case '-': case '.': case '^': case '_': case '`': case '|': case '~':
            return true;
        default:
            return false;
    }
}

bool is_http_token(std::string_view sv) {
    if (sv.empty()) return false;
    for (unsigned char c : sv) {
        if (!is_http_token_char(c)) return false;
    }
    return true;
}

bool has_explicit_scheme(std::string_view sv) {
    if (sv.empty()) return false;
    unsigned char first = static_cast<unsigned char>(sv[0]);
    if (!((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'))) return false;
    for (size_t i = 1; i < sv.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(sv[i]);
        if (c == ':') return true;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.') {
            continue;
        }
        return false;
    }
    return false;
}

bool header_has_token(std::string_view header_val, std::string_view token_lower) {
    size_t pos = 0;
    while (pos <= header_val.size()) {
        size_t comma = header_val.find(',', pos);
        std::string_view part = comma == std::string_view::npos
            ? header_val.substr(pos)
            : header_val.substr(pos, comma - pos);
        if (ascii_lower(trim_ows(part)) == token_lower) return true;
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return false;
}

struct PermessageDeflateConfig {
    bool enabled{false};
    bool server_no_context_takeover{false};
    bool client_no_context_takeover{false};
    int server_max_window_bits{15};
    int client_max_window_bits{15};
};

// RFC 7692 §7.1.2: integer in [8, 15] in decimal with no leading zeroes.
bool parse_window_bits_value(std::string_view sv, int& out_bits) {
    if (sv.size() == 1) {
        if (sv[0] == '8' || sv[0] == '9') {
            out_bits = sv[0] - '0';
            return true;
        }
        return false;
    }
    if (sv.size() == 2 && sv[0] == '1' && sv[1] >= '0' && sv[1] <= '5') {
        out_bits = 10 + (sv[1] - '0');
        return true;
    }
    return false;
}

// Strict RFC 6455 §9.1 + RFC 7692 §7.1 parser for Sec-WebSocket-Extensions
// response header(s) when the client offered `permessage-deflate; client_max_window_bits`.
bool parse_permessage_deflate_response(const std::vector<std::string>& ext_headers,
                                       PermessageDeflateConfig& cfg,
                                       std::string& canonical_extensions) {
    cfg = PermessageDeflateConfig{};
    canonical_extensions.clear();
    if (ext_headers.empty()) {
        return true;
    }

    std::string joined;
    for (size_t i = 0; i < ext_headers.size(); ++i) {
        std::string part = trim_ows(ext_headers[i]);
        if (part.empty()) return false;
        if (i > 0) joined += ", ";
        joined += part;
    }

    size_t pos = 0;
    const size_t n = joined.size();
    auto skip_ows = [&]() {
        while (pos < n && (joined[pos] == ' ' || joined[pos] == '\t')) ++pos;
    };
    auto read_token = [&](std::string& tok) -> bool {
        const size_t start = pos;
        while (pos < n && is_http_token_char(static_cast<unsigned char>(joined[pos]))) ++pos;
        if (pos == start) return false;
        tok.assign(joined.data() + start, pos - start);
        return true;
    };
    auto read_quoted_string = [&](std::string& val) -> bool {
        if (pos >= n || joined[pos] != '"') return false;
        ++pos;
        val.clear();
        while (pos < n) {
            const unsigned char c = static_cast<unsigned char>(joined[pos++]);
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (pos >= n) return false;
                const unsigned char esc = static_cast<unsigned char>(joined[pos++]);
                if (esc < 0x20u && esc != '\t') return false;
                if (esc == 0x7Fu) return false;
                val.push_back(static_cast<char>(esc));
                continue;
            }
            if ((c < 0x20u && c != '\t') || c == 0x7Fu) return false;
            val.push_back(static_cast<char>(c));
        }
        return false; // unclosed quote
    };

    skip_ows();
    std::string ext_name;
    if (!read_token(ext_name)) return false;
    if (ext_name != "permessage-deflate") return false;

    bool seen_server_nct = false;
    bool seen_client_nct = false;
    bool seen_server_mwb = false;
    bool seen_client_mwb = false;

    skip_ows();
    while (pos < n && joined[pos] == ';') {
        ++pos;
        skip_ows();
        std::string param_name;
        if (!read_token(param_name)) return false;
        skip_ows();

        bool has_value = false;
        std::string param_val;
        if (pos < n && joined[pos] == '=') {
            has_value = true;
            ++pos;
            skip_ows();
            if (pos >= n) return false;
            if (joined[pos] == '"') {
                if (!read_quoted_string(param_val)) return false;
            } else {
                if (!read_token(param_val)) return false;
            }
            skip_ows();
        }

        if (param_name == "server_no_context_takeover") {
            if (seen_server_nct || has_value) return false;
            seen_server_nct = true;
            cfg.server_no_context_takeover = true;
        } else if (param_name == "client_no_context_takeover") {
            if (seen_client_nct || has_value) return false;
            seen_client_nct = true;
            cfg.client_no_context_takeover = true;
        } else if (param_name == "server_max_window_bits") {
            int bits = 15;
            if (seen_server_mwb || !has_value || !parse_window_bits_value(param_val, bits)) {
                return false;
            }
            seen_server_mwb = true;
            cfg.server_max_window_bits = bits;
        } else if (param_name == "client_max_window_bits") {
            int bits = 15;
            if (seen_client_mwb || !has_value || !parse_window_bits_value(param_val, bits)) {
                return false;
            }
            seen_client_mwb = true;
            cfg.client_max_window_bits = bits;
        } else {
            return false;
        }
    }

    skip_ows();
    if (pos != n) return false; // trailing characters or second unoffered extension

    cfg.enabled = true;
    canonical_extensions = std::move(joined);
    return true;
}

bool is_ip_literal(const std::string& host_unbracketed) {
    struct in_addr v4{};
    struct in6_addr v6{};
    return ::inet_pton(AF_INET, host_unbracketed.c_str(), &v4) == 1 ||
           ::inet_pton(AF_INET6, host_unbracketed.c_str(), &v6) == 1;
}

bool is_loopback_ip(const std::string& host_unbracketed) {
    struct in_addr v4{};
    if (::inet_pton(AF_INET, host_unbracketed.c_str(), &v4) == 1) {
        const uint32_t addr = ntohl(v4.s_addr);
        return (addr & 0xFF000000u) == 0x7F000000u; // 127.0.0.0/8
    }
    struct in6_addr v6{};
    if (::inet_pton(AF_INET6, host_unbracketed.c_str(), &v6) == 1) {
        static constexpr uint8_t kLoopback6[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
        return std::memcmp(v6.s6_addr, kLoopback6, 16) == 0;
    }
    return false;
}

bool is_potentially_trustworthy_ws_url(const Url& url, const std::string& connect_host) {
    if (url.scheme == "wss") return true;
    if (url.scheme != "ws") return false;
    const std::string host = ascii_lower(connect_host);
    if (host == "localhost" || host == "localhost.") return true;
    if (host.size() > 10 && host.compare(host.size() - 10, 10, ".localhost") == 0) return true;
    if (host.size() > 11 && host.compare(host.size() - 11, 11, ".localhost.") == 0) return true;
    return is_loopback_ip(connect_host);
}

bool is_reserved_nonexistent_domain(const std::string& host) {
    const std::string h = ascii_lower(host);
    auto ends_with = [&](std::string_view suffix) {
        return h.size() > suffix.size() && h.compare(h.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    return h == "test" || ends_with(".test") ||
           h == "invalid" || ends_with(".invalid");
}

bool is_valid_close_code(int code) {
    if (code == 1000) return true;
    if (code >= 1001 && code <= 1003) return true;
    if (code >= 1007 && code <= 1014) return true;
    if (code >= 3000 && code <= 4999) return true;
    return false;
}

bool parse_protocol_list_string(std::string_view raw, std::vector<std::string>& out, std::string& err) {
    out.clear();
    if (raw.empty()) return true;
    if (contains_control_chars(raw)) {
        err = "Subprotocol header contains control characters";
        return false;
    }
    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t comma = raw.find(',', pos);
        std::string_view part = comma == std::string_view::npos
            ? raw.substr(pos)
            : raw.substr(pos, comma - pos);
        std::string token = trim_ows(part);
        if (!is_http_token(token)) {
            err = "Subprotocol must be a valid non-empty HTTP token";
            return false;
        }
        for (const auto& existing : out) {
            if (existing == token) {
                err = "Duplicate subprotocol '" + token + "'";
                return false;
            }
        }
        out.push_back(std::move(token));
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return true;
}

bool parse_js_protocols_arg(const JsValue& arg, std::vector<std::string>& out, std::string& err) {
    out.clear();
    if (arg.is_undefined()) return true;

    auto push_token = [&](std::string token) -> bool {
        if (contains_control_chars(token) || !is_http_token(token)) {
            err = "Subprotocol '" + token + "' is invalid";
            return false;
        }
        for (const auto& existing : out) {
            if (existing == token) {
                err = "Duplicate subprotocol '" + token + "'";
                return false;
            }
        }
        out.push_back(std::move(token));
        return true;
    };

    if (arg.is_object_like() && arg.object_val && arg.object_val->is_array) {
        const size_t n = arg.object_val->array_elements.size();
        for (size_t i = 0; i < n; ++i) {
            if (!push_token(arg.object_val->array_elements[i].to_string())) return false;
        }
        return true;
    }
    return push_token(arg.to_string());
}

bool set_nonblocking(int fd) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0) return false;
    return ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

// Returns > 0 if sock is ready for desired event (or error/hangup), 0 if timeout, -1 if stop_requested/wake.
int poll_sock_or_wake(int sock,
                      int wake_rd,
                      bool want_write,
                      std::chrono::steady_clock::time_point deadline,
                      const std::atomic<bool>& stop_requested) {
    while (!stop_requested.load(std::memory_order_acquire)) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) return 0;
        const int timeout_ms = static_cast<int>(
            std::min<int64_t>(500, std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count() + 1));

        struct pollfd pfds[2]{};
        nfds_t nfds = 1;
        pfds[0].fd = sock;
        pfds[0].events = want_write ? (POLLIN | POLLOUT) : POLLIN;
        if (wake_rd >= 0) {
            pfds[1].fd = wake_rd;
            pfds[1].events = POLLIN;
            nfds = 2;
        }
        int rc = ::poll(pfds, nfds, timeout_ms);
        if (rc < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (rc == 0) continue;
        if (nfds == 2 && (pfds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            char drain[64];
            while (::read(wake_rd, drain, sizeof(drain)) > 0) {}
            if (stop_requested.load(std::memory_order_acquire)) return -1;
        }
        if (pfds[0].revents & (POLLERR | POLLHUP | POLLNVAL | (want_write ? POLLOUT : POLLIN))) {
            return 1;
        }
        if (pfds[0].revents & POLLIN) return 1;
    }
    return -1;
}

bool configure_ws_tls(const WsOpenSslApi& api,
                      std::string_view peer_host,
                      std::string_view ca_bundle,
                      int sock,
                      WsOpenSslApi::BIO* rbio,
                      WsOpenSslApi::BIO* wbio,
                      WsOpenSslApi::SSL_CTX*& ctx_out,
                      WsOpenSslApi::SSL*& ssl_out,
                      std::string& error) {
    if (!api.available) {
        error = "TLS library (libssl.so.3) is unavailable on this host";
        return false;
    }
    ctx_out = api.SSL_CTX_new_fn(api.TLS_client_method_fn());
    if (!ctx_out) {
        error = "Failed to initialize TLS context";
        return false;
    }
    if (api.SSL_CTX_ctrl_fn) {
        // SSL_CTRL_SET_MIN_PROTO_VERSION = 123, TLS1_2_VERSION = 0x0303.
        (void)api.SSL_CTX_ctrl_fn(ctx_out, 123, 0x0303, nullptr);
    }
    if (!ca_bundle.empty()) {
        const std::string path(ca_bundle);
        if (api.SSL_CTX_load_verify_locations_fn(ctx_out, path.c_str(), nullptr) != 1) {
            error = "Failed to load configured TLS CA bundle";
            return false;
        }
    } else {
        (void)api.SSL_CTX_set_default_verify_paths_fn(ctx_out);
    }
    api.SSL_CTX_set_verify_fn(ctx_out, 1, nullptr); // SSL_VERIFY_PEER
    ssl_out = api.SSL_new_fn(ctx_out);
    if (!ssl_out) {
        error = "Failed to create TLS session";
        return false;
    }
    if (sock >= 0) {
        if (api.SSL_set_fd_fn(ssl_out, sock) != 1) {
            error = "Failed to attach TLS session to socket";
            return false;
        }
    } else {
        api.SSL_set_bio_fn(ssl_out, rbio, wbio);
    }

    constexpr unsigned long kPartialChain = 0x80000UL;
    auto* verify_param = api.SSL_get0_param_fn(ssl_out);
    if (!verify_param || api.X509_VERIFY_PARAM_set_flags_fn(verify_param, kPartialChain) != 1) {
        error = "Failed to configure TLS certificate verification";
        return false;
    }
    const std::string host(peer_host);
    if (is_ip_literal(host)) {
        auto* param = api.SSL_get0_param_fn(ssl_out);
        if (!param || api.X509_VERIFY_PARAM_set1_ip_asc_fn(param, host.c_str()) != 1) {
            error = "Failed to configure TLS IP SAN check";
            return false;
        }
    } else {
        // SSL_CTRL_SET_TLSEXT_HOSTNAME = 55, TLSEXT_NAMETYPE_host_name = 0.
        (void)api.SSL_ctrl_fn(ssl_out, 55, 0, const_cast<char*>(host.c_str()));
        if (api.SSL_set1_host_fn(ssl_out, host.c_str()) != 1) {
            error = "Failed to configure TLS hostname check";
            return false;
        }
    }
    return true;
}

std::string ws_tls_verify_error(const WsOpenSslApi& api, WsOpenSslApi::SSL* ssl,
                                std::string_view peer_host) {
    const long verify_code = api.SSL_get_verify_result_fn(ssl);
    if (verify_code != 0) {
        std::string message = "TLS certificate verification failed (code " +
                              std::to_string(verify_code);
        if (api.X509_verify_cert_error_string_fn) {
            message += ", ";
            message += api.X509_verify_cert_error_string_fn(verify_code);
        }
        message += ") for " + std::string(peer_host);
        return message;
    }
    return "TLS handshake failed for a reason other than a certificate for " +
           std::string(peer_host);
}

bool handshake_ws_tls_socket(const WsOpenSslApi& api,
                             WsOpenSslApi::SSL* ssl,
                             int sock,
                             int wake_rd,
                             const std::atomic<bool>& stop_requested,
                             std::string_view peer_host,
                             std::string& error) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(kHandshakeTimeoutMs);
    while (!stop_requested.load(std::memory_order_acquire)) {
        const int rc = api.SSL_connect_fn(ssl);
        if (rc == 1) {
            if (api.SSL_get_verify_result_fn(ssl) == 0) return true;
            error = ws_tls_verify_error(api, ssl, peer_host);
            return false;
        }
        const int ssl_error = api.SSL_get_error_fn(ssl, rc);
        if (ssl_error == 2 || ssl_error == 3) {
            const int ready = poll_sock_or_wake(sock, wake_rd, ssl_error == 3,
                                                 deadline, stop_requested);
            if (ready > 0) continue;
            error = ready == 0 ? "TLS handshake timed out for " + std::string(peer_host)
                               : "TLS handshake interrupted for " + std::string(peer_host);
            return false;
        }
        error = ws_tls_verify_error(api, ssl, peer_host);
        return false;
    }
    error = "TLS handshake interrupted for " + std::string(peer_host);
    return false;
}

struct WsTlsBridge {
    WsOpenSslApi::SSL* proxy_ssl{nullptr};
    WsOpenSslApi::BIO* inner_rbio{nullptr};
    WsOpenSslApi::BIO* inner_wbio{nullptr};
    std::vector<char> ciphertext;
    std::size_t ciphertext_offset{0};
    short poll_events{POLLIN};
    bool failed{false};
    std::string error;

    bool has_pending_ciphertext(const WsOpenSslApi& api) const {
        return ciphertext_offset < ciphertext.size() ||
               (inner_wbio && api.BIO_ctrl_pending_fn(inner_wbio) > 0);
    }
};

int flush_ws_tls_bridge(const WsOpenSslApi& api, WsTlsBridge& bridge) {
    if (!bridge.proxy_ssl || !bridge.inner_wbio) return -1;
    for (;;) {
        if (bridge.ciphertext_offset >= bridge.ciphertext.size()) {
            bridge.ciphertext.clear();
            bridge.ciphertext_offset = 0;
            const long pending = api.BIO_ctrl_pending_fn(bridge.inner_wbio);
            if (pending <= 0) {
                bridge.poll_events = POLLIN;
                return 1;
            }
            bridge.ciphertext.resize(static_cast<std::size_t>(std::min<long>(pending, 8192)));
            const int count = api.BIO_read_fn(bridge.inner_wbio, bridge.ciphertext.data(),
                                               static_cast<int>(bridge.ciphertext.size()));
            if (count <= 0) {
                bridge.failed = true;
                bridge.error = "Failed to read nested TLS output";
                return -1;
            }
            bridge.ciphertext.resize(static_cast<std::size_t>(count));
        }
        const int remaining = static_cast<int>(bridge.ciphertext.size() - bridge.ciphertext_offset);
        const int written = api.SSL_write_fn(bridge.proxy_ssl,
            bridge.ciphertext.data() + bridge.ciphertext_offset, remaining);
        if (written > 0) {
            bridge.ciphertext_offset += static_cast<std::size_t>(written);
            continue;
        }
        const int ssl_error = api.SSL_get_error_fn(bridge.proxy_ssl, written);
        if (ssl_error == 2 || ssl_error == 3) {
            bridge.poll_events = ssl_error == 3 ? POLLOUT : POLLIN;
            return 0;
        }
        bridge.failed = true;
        bridge.error = "TLS write to HTTPS proxy failed";
        return -1;
    }
}

int feed_ws_tls_bridge(const WsOpenSslApi& api, WsTlsBridge& bridge) {
    if (!bridge.proxy_ssl || !bridge.inner_rbio) return -1;
    char buffer[8192];
    const int count = api.SSL_read_fn(bridge.proxy_ssl, buffer, sizeof(buffer));
    if (count > 0) {
        const int written = api.BIO_write_fn(bridge.inner_rbio, buffer, count);
        if (written != count) {
            bridge.failed = true;
            bridge.error = "Failed to feed nested TLS input";
            return -1;
        }
        bridge.poll_events = POLLIN;
        return 1;
    }
    const int ssl_error = api.SSL_get_error_fn(bridge.proxy_ssl, count);
    if (ssl_error == 2 || ssl_error == 3) {
        bridge.poll_events = ssl_error == 3 ? POLLOUT : POLLIN;
        return 0;
    }
    bridge.failed = true;
    bridge.error = "TLS read from HTTPS proxy failed";
    return -1;
}

int wait_ws_tls_bridge(int sock, int wake_rd, short events,
                       std::chrono::steady_clock::time_point deadline,
                       const std::atomic<bool>& stop_requested) {
    while (!stop_requested.load(std::memory_order_acquire)) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= deadline) return 0;
        const int timeout_ms = static_cast<int>(std::min<int64_t>(500,
            std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count() + 1));
        pollfd pfds[2]{};
        nfds_t count = 1;
        pfds[0].fd = sock;
        pfds[0].events = events;
        if (wake_rd >= 0) {
            pfds[1].fd = wake_rd;
            pfds[1].events = POLLIN;
            count = 2;
        }
        const int rc = ::poll(pfds, count, timeout_ms);
        if (rc < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (rc == 0) continue;
        if (count == 2 && (pfds[1].revents & (POLLIN | POLLHUP | POLLERR))) {
            char drain[64];
            while (::read(wake_rd, drain, sizeof(drain)) > 0) {}
            if (stop_requested.load(std::memory_order_acquire)) return -1;
        }
        if (pfds[0].revents & (events | POLLERR | POLLHUP | POLLNVAL)) return 1;
    }
    return -1;
}

bool handshake_ws_tls_nested(const WsOpenSslApi& api,
                             WsOpenSslApi::SSL* ssl,
                             WsTlsBridge& bridge,
                             int sock,
                             int wake_rd,
                             const std::atomic<bool>& stop_requested,
                             std::string_view peer_host,
                             std::string& error) {
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(kHandshakeTimeoutMs);
    while (!stop_requested.load(std::memory_order_acquire)) {
        const int rc = api.SSL_connect_fn(ssl);
        if (rc == 1) {
            if (api.SSL_get_verify_result_fn(ssl) != 0) {
                error = ws_tls_verify_error(api, ssl, peer_host);
                return false;
            }
            for (;;) {
                const int flushed = flush_ws_tls_bridge(api, bridge);
                if (flushed > 0) return true;
                if (flushed < 0) {
                    error = bridge.error;
                    return false;
                }
                const int ready = wait_ws_tls_bridge(sock, wake_rd, bridge.poll_events,
                                                     deadline, stop_requested);
                if (ready > 0) continue;
                error = ready == 0 ? "TLS tunnel handshake timed out for " + std::string(peer_host)
                                   : "TLS tunnel handshake interrupted for " + std::string(peer_host);
                return false;
            }
        }
        const int ssl_error = api.SSL_get_error_fn(ssl, rc);
        const int flushed = flush_ws_tls_bridge(api, bridge);
        if (flushed < 0) {
            error = bridge.error;
            return false;
        }
        if (ssl_error == 2) {
            const int fed = feed_ws_tls_bridge(api, bridge);
            if (fed > 0) continue;
            if (fed < 0) {
                error = bridge.error;
                return false;
            }
        } else if (ssl_error != 3) {
            error = ws_tls_verify_error(api, ssl, peer_host);
            return false;
        }
        if (flushed == 0 || ssl_error == 2) {
            const int ready = wait_ws_tls_bridge(sock, wake_rd, bridge.poll_events,
                                                 deadline, stop_requested);
            if (ready > 0) continue;
            error = ready == 0 ? "TLS tunnel handshake timed out for " + std::string(peer_host)
                               : "TLS tunnel handshake interrupted for " + std::string(peer_host);
            return false;
        }
    }
    error = "TLS tunnel handshake interrupted for " + std::string(peer_host);
    return false;
}

struct WsTlsIoResult {
    int count{-1};
    int ssl_error{0};
    bool failed{false};
};

WsTlsIoResult nested_ws_tls_io(const WsOpenSslApi& api,
                               WsTlsBridge& bridge,
                               WsOpenSslApi::SSL* inner_ssl,
                               void* buffer,
                               int size,
                               bool writing) {
    auto* bytes = static_cast<unsigned char*>(buffer);
    for (int attempt = 0; attempt < 16; ++attempt) {
        const int flushed = flush_ws_tls_bridge(api, bridge);
        if (flushed < 0) return {-1, 0, true};
        if (flushed == 0) return {-1, 2, false};
        const int count = writing
            ? api.SSL_write_fn(inner_ssl, bytes, size)
            : api.SSL_read_fn(inner_ssl, bytes, size);
        if (count > 0) {
            const int out_flushed = flush_ws_tls_bridge(api, bridge);
            if (out_flushed < 0) return {-1, 0, true};
            return {count, 0, false};
        }
        const int ssl_error = api.SSL_get_error_fn(inner_ssl, count);
        if (ssl_error == 2) {
            const int fed = feed_ws_tls_bridge(api, bridge);
            if (fed > 0) continue;
            if (fed < 0) return {-1, 0, true};
            return {count, 2, false};
        }
        if (ssl_error == 3) {
            const int out_flushed = flush_ws_tls_bridge(api, bridge);
            if (out_flushed < 0) return {-1, 0, true};
            if (out_flushed > 0) continue;
            return {count, 3, false};
        }
        return {count, ssl_error, false};
    }
    bridge.poll_events = POLLIN;
    return {-1, 2, false};
}

struct WebSocketProxy {
    bool enabled{false};
    bool invalid{false};
    bool tls{false};
    std::string host;
    uint16_t port{0};
    std::string error;
};

bool read_nonempty_env(std::initializer_list<const char*> names, std::string& value) {
    for (const char* name : names) {
        const char* raw = std::getenv(name);
        if (raw && *raw) {
            value = raw;
            return true;
        }
    }
    value.clear();
    return false;
}

std::string normalized_proxy_host(std::string host) {
    host = ascii_lower(host);
    if (host.size() > 1 && host.back() == '.') host.pop_back();
    return host;
}

bool parse_proxy_port(std::string_view text, uint16_t& port) {
    if (text.empty()) return false;
    unsigned value = 0;
    for (unsigned char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10u + static_cast<unsigned>(c - '0');
        if (value > 65535u) return false;
    }
    if (value == 0) return false;
    port = static_cast<uint16_t>(value);
    return true;
}

bool split_no_proxy_entry(std::string_view entry,
                          std::string& host,
                          bool& has_port,
                          uint16_t& port) {
    has_port = false;
    if (entry.empty()) return false;
    if (entry.front() == '[') {
        const std::size_t close = entry.find(']');
        if (close == std::string_view::npos || close == 1) return false;
        host.assign(entry.substr(1, close - 1));
        const std::string_view suffix = entry.substr(close + 1);
        if (!suffix.empty()) {
            if (suffix.front() != ':' || !parse_proxy_port(suffix.substr(1), port)) return false;
            has_port = true;
        }
        return true;
    }

    const std::size_t first_colon = entry.find(':');
    const std::size_t last_colon = entry.rfind(':');
    if (first_colon != std::string_view::npos && first_colon == last_colon) {
        host.assign(entry.substr(0, first_colon));
        if (!parse_proxy_port(entry.substr(first_colon + 1), port)) return false;
        has_port = true;
    } else {
        // An unbracketed IPv6 literal has several colons and no port suffix.
        host.assign(entry);
    }
    return !host.empty();
}

bool no_proxy_matches(std::string_view list, const std::string& target_host, uint16_t target_port) {
    const std::string target = normalized_proxy_host(target_host);
    std::size_t pos = 0;
    while (pos <= list.size()) {
        const std::size_t comma = list.find(',', pos);
        const std::size_t end = comma == std::string_view::npos ? list.size() : comma;
        const std::string entry = trim_ows(list.substr(pos, end - pos));
        if (entry == "*") return true;

        std::string candidate;
        bool has_port = false;
        uint16_t port = 0;
        if (split_no_proxy_entry(entry, candidate, has_port, port) &&
            (!has_port || port == target_port)) {
            if (candidate.rfind("*.", 0) == 0) {
                candidate.erase(0, 2);
            } else if (!candidate.empty() && candidate.front() == '.') {
                candidate.erase(0, 1);
            }
            candidate = normalized_proxy_host(std::move(candidate));
            if (candidate == "*") return true;
            if (candidate == target) return true;
            if (!is_ip_literal(candidate) && !is_ip_literal(target) &&
                target.size() > candidate.size() &&
                target.compare(target.size() - candidate.size(), candidate.size(), candidate) == 0 &&
                target[target.size() - candidate.size() - 1] == '.') {
                return true;
            }
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return false;
}

WebSocketProxy websocket_proxy_for(bool secure, const std::string& target_host, uint16_t target_port) {
    WebSocketProxy out;

    std::string raw_proxy;
    if (secure) {
        if (!read_nonempty_env({"HTTPS_PROXY", "https_proxy"}, raw_proxy) &&
            !read_nonempty_env({"ALL_PROXY", "all_proxy"}, raw_proxy)) {
            return out;
        }
    } else {
        if (!read_nonempty_env({"HTTP_PROXY", "http_proxy"}, raw_proxy) &&
            !read_nonempty_env({"ALL_PROXY", "all_proxy"}, raw_proxy)) {
            return out;
        }
    }

    std::string no_proxy;
    (void)read_nonempty_env({"NO_PROXY", "no_proxy"}, no_proxy);
    if (no_proxy_matches(no_proxy, target_host, target_port)) return out;

    out.enabled = true;
    Url parsed;
    if (!Url::parse(raw_proxy, nullptr, parsed) ||
        (parsed.scheme != "http" && parsed.scheme != "https") ||
        !parsed.has_host || parsed.host.empty() || parsed.port == 0 || parsed.port > 65535 ||
        raw_proxy.find('@') != std::string::npos || !parsed.username.empty() || !parsed.password.empty() ||
        parsed.has_query || parsed.has_fragment ||
        (!parsed.pathname().empty() && parsed.pathname() != "/")) {
        out.invalid = true;
        out.error = "Invalid WebSocket HTTP proxy URL";
        return out;
    }

    out.host = parsed.host;
    if (out.host.size() >= 2 && out.host.front() == '[' && out.host.back() == ']') {
        out.host = out.host.substr(1, out.host.size() - 2);
    }
    out.tls = parsed.scheme == "https";
    out.port = parsed.port > 0 ? static_cast<uint16_t>(parsed.port)
                               : static_cast<uint16_t>(out.tls ? 443 : 80);
    return out;
}

std::string websocket_connect_authority(const std::string& host, uint16_t port) {
    const std::string authority_host = host.find(':') == std::string::npos ? host : "[" + host + "]";
    return authority_host + ":" + std::to_string(port);
}

bool validate_connect_response(std::string_view response,
                               int& status_code,
                               std::vector<std::pair<std::string, std::string>>& out_headers) {
    out_headers.clear();
    const std::size_t line_end = response.find("\r\n");
    const std::string_view status_line = line_end == std::string_view::npos
        ? response
        : response.substr(0, line_end);
    if (status_line.size() < 12 ||
        (status_line.substr(0, 9) != "HTTP/1.0 " && status_line.substr(0, 9) != "HTTP/1.1 ") ||
        status_line[9] < '0' || status_line[9] > '9' ||
        status_line[10] < '0' || status_line[10] > '9' ||
        status_line[11] < '0' || status_line[11] > '9' ||
        (status_line.size() > 12 && status_line[12] != ' ')) {
        return false;
    }
    status_code = (status_line[9] - '0') * 100 + (status_line[10] - '0') * 10 +
                  (status_line[11] - '0');
    for (unsigned char c : status_line.substr(12)) {
        if ((c < 0x20 && c != '\t') || c == 0x7f) return false;
    }

    if (line_end == std::string_view::npos) return true;
    std::size_t pos = line_end + 2;
    while (pos < response.size()) {
        const std::size_t next = response.find("\r\n", pos);
        const std::string_view line = next == std::string_view::npos
            ? response.substr(pos)
            : response.substr(pos, next - pos);
        const std::size_t colon = line.find(':');
        if (colon == std::string_view::npos || !is_http_token(line.substr(0, colon))) return false;
        const std::string_view val_sv = line.substr(colon + 1);
        for (unsigned char c : val_sv) {
            if ((c < 0x20 && c != '\t') || c == 0x7f) return false;
        }
        out_headers.emplace_back(ascii_lower(line.substr(0, colon)), trim_ows(val_sv));
        if (next == std::string_view::npos) break;
        pos = next + 2;
    }
    return true;
}

bool establish_http_connect_tunnel(int sock,
                                  int wake_rd,
                                  const WsOpenSslApi& ssl_api,
                                  WsOpenSslApi::SSL* proxy_ssl,
                                  const std::string& target_authority,
                                  std::string_view proxy_authorization,
                                  const std::atomic<bool>& stop_requested,
                                  int& status_code_out,
                                  std::vector<std::pair<std::string, std::string>>& headers_out,
                                  std::string& error) {
    status_code_out = 0;
    headers_out.clear();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kHandshakeTimeoutMs);
    std::string request = "CONNECT " + target_authority + " HTTP/1.1\r\n" +
                          "Host: " + target_authority + "\r\n";
    if (!proxy_authorization.empty()) {
        request += "Proxy-Authorization: ";
        request.append(proxy_authorization);
        request += "\r\n";
    }
    request += "\r\n";
    std::size_t sent = 0;
    while (sent < request.size() && !stop_requested.load(std::memory_order_acquire)) {
        if (proxy_ssl) {
            const int n = ssl_api.SSL_write_fn(proxy_ssl, request.data() + sent,
                                                static_cast<int>(request.size() - sent));
            if (n > 0) {
                sent += static_cast<std::size_t>(n);
                continue;
            }
            const int ssl_error = ssl_api.SSL_get_error_fn(proxy_ssl, n);
            if (ssl_error == 2 || ssl_error == 3) {
                const int ready = poll_sock_or_wake(sock, wake_rd, ssl_error == 3,
                                                     deadline, stop_requested);
                if (ready > 0) continue;
                error = ready == 0 ? "WebSocket HTTPS proxy CONNECT timed out"
                                   : "WebSocket HTTPS proxy CONNECT interrupted";
                return false;
            }
            error = "WebSocket HTTPS proxy CONNECT write failed";
            return false;
        }
        const ssize_t n = ::send(sock, request.data() + sent, request.size() - sent, MSG_NOSIGNAL);
        if (n > 0) {
            sent += static_cast<std::size_t>(n);
            continue;
        }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            const int ready = poll_sock_or_wake(sock, wake_rd, true, deadline, stop_requested);
            if (ready > 0) continue;
            error = ready == 0 ? "WebSocket HTTP proxy CONNECT timed out"
                               : "WebSocket HTTP proxy CONNECT interrupted";
            return false;
        }
        error = "WebSocket HTTP proxy CONNECT write failed";
        return false;
    }
    if (sent != request.size()) {
        error = "WebSocket HTTP proxy CONNECT interrupted";
        return false;
    }

    std::string response;
    std::size_t header_end = std::string::npos;
    while (header_end == std::string::npos && response.size() < kMaxHandshakeBytes &&
           !stop_requested.load(std::memory_order_acquire)) {
        char byte = 0;
        if (proxy_ssl) {
            const int n = ssl_api.SSL_read_fn(proxy_ssl, &byte, 1);
            if (n == 1) {
                response.push_back(byte);
                if (response.size() >= 4 &&
                    response.compare(response.size() - 4, 4, "\r\n\r\n") == 0) {
                    header_end = response.size() - 4;
                }
                continue;
            }
            const int ssl_error = ssl_api.SSL_get_error_fn(proxy_ssl, n);
            if (ssl_error == 2 || ssl_error == 3) {
                const int ready = poll_sock_or_wake(sock, wake_rd, ssl_error == 3,
                                                     deadline, stop_requested);
                if (ready > 0) continue;
                error = ready == 0 ? "WebSocket HTTPS proxy CONNECT timed out"
                                   : "WebSocket HTTPS proxy CONNECT interrupted";
                return false;
            }
            error = n == 0 ? "WebSocket HTTPS proxy closed during CONNECT"
                           : "WebSocket HTTPS proxy CONNECT read failed";
            return false;
        }
        const ssize_t n = ::recv(sock, &byte, 1, 0);
        if (n == 1) {
            response.push_back(byte);
            if (response.size() >= 4 &&
                response.compare(response.size() - 4, 4, "\r\n\r\n") == 0) {
                header_end = response.size() - 4;
            }
            continue;
        }
        if (n == 0) {
            error = "WebSocket HTTP proxy closed during CONNECT";
            return false;
        }
        if (errno == EINTR) continue;
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            const int ready = poll_sock_or_wake(sock, wake_rd, false, deadline, stop_requested);
            if (ready > 0) continue;
            error = ready == 0 ? "WebSocket HTTP proxy CONNECT timed out"
                               : "WebSocket HTTP proxy CONNECT interrupted";
            return false;
        }
        error = "WebSocket HTTP proxy CONNECT read failed";
        return false;
    }
    if (header_end == std::string::npos || header_end >= kMaxHandshakeBytes) {
        error = "WebSocket HTTP proxy CONNECT response exceeded its size limit";
        return false;
    }

    int status_code = 0;
    const std::string_view header_block(response.data(), header_end);
    if (!validate_connect_response(header_block, status_code, headers_out)) {
        error = "Malformed WebSocket HTTP proxy CONNECT response";
        return false;
    }
    status_code_out = status_code;
    if (status_code < 200 || status_code >= 300) {
        error = "WebSocket HTTP proxy CONNECT failed (" + std::to_string(status_code) + ")";
        return false;
    }
    return true;
}

} // namespace

// ---------------------------------------------------------------------------
// WebSocketEventSink & JsOwnerState
// ---------------------------------------------------------------------------

void WebSocketEventSink::shutdown() {
    std::vector<std::shared_ptr<WebSocketObject>> to_stop;
    {
        std::lock_guard<std::mutex> lock(mutex);
        alive = false;
        loop = nullptr;
        wake = nullptr;
        for (const auto& w : attached) {
            if (auto s = w.lock()) to_stop.push_back(std::move(s));
        }
        attached.clear();
    }
    for (const auto& s : to_stop) {
        s->request_stop();
    }
}

struct WebSocketObject::JsOwnerState {
    JsValue inst{JsValue::make_undefined()};
    uint64_t realm_id{0};
    std::shared_ptr<WebSocketEventSink> sink;
    bool gc_registered{false};

    // The script object, for as long as the connection is not closed: an open
    // WebSocket is not garbage (WebSockets §"the WebSocket object is kept
    // alive while the connection is open"). Its listeners and `on…` handlers
    // are reachable from the object itself, so they need no root of their own.
    void register_gc_roots() {
        if (!sink || gc_registered) return;
        std::lock_guard<std::mutex> lock(sink->mutex);
        if (!sink->alive || !sink->loop) return;
        // Called under Heap's lock during GC.
        sink->loop->add_gc_root_provider(this, [this](std::vector<JsValue*>& roots) {
            if (!inst.is_undefined()) roots.push_back(&inst);
        });
        gc_registered = true;
    }

    void unregister_gc_roots() {
        if (!sink || !gc_registered) return;
        std::lock_guard<std::mutex> lock(sink->mutex);
        if (sink->alive && sink->loop) {
            sink->loop->remove_gc_root_provider(this);
        }
        gc_registered = false;
    }

    void clear_on_owner() {
        unregister_gc_roots();
        inst = JsValue::make_undefined();
    }
};

// ---------------------------------------------------------------------------
// Static utilities
// ---------------------------------------------------------------------------

void WebSocketObject::set_ca_bundle_for_testing(std::string ca_file_path) {
    std::lock_guard<std::mutex> lock(ca_bundle_mutex());
    ca_bundle_storage() = std::move(ca_file_path);
}

std::string WebSocketObject::ca_bundle_for_testing() {
    std::lock_guard<std::mutex> lock(ca_bundle_mutex());
    return ca_bundle_storage();
}

void WebSocketObject::random_bytes(uint8_t* dst, size_t len) {
    if (!dst || len == 0) return;
    const auto& ssl_api = WsOpenSslApi::instance();
    if (ssl_api.RAND_bytes_fn && ssl_api.RAND_bytes_fn(dst, static_cast<int>(len)) == 1) {
        return;
    }
    int fd = ::open("/dev/urandom", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        size_t got = 0;
        while (got < len) {
            ssize_t r = ::read(fd, dst + got, len - got);
            if (r < 0 && errno == EINTR) continue;
            if (r <= 0) break;
            got += static_cast<size_t>(r);
        }
        ::close(fd);
        if (got == len) return;
    }
    static auto* rd_mutex = new std::mutex();
    static auto* rng = new std::mt19937_64(std::random_device{}());
    std::lock_guard<std::mutex> lock(*rd_mutex);
    for (size_t i = 0; i < len; ++i) {
        dst[i] = static_cast<uint8_t>((*rng)() & 0xFFu);
    }
}

bool WebSocketObject::is_valid_utf8(std::string_view bytes) {
    const auto* s = reinterpret_cast<const uint8_t*>(bytes.data());
    const size_t n = bytes.size();
    size_t i = 0;
    while (i < n) {
        uint8_t b0 = s[i];
        if (b0 <= 0x7Fu) {
            ++i;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (i + 1 >= n) return false;
            uint8_t b1 = s[i + 1];
            if ((b1 & 0xC0u) != 0x80u) return false;
            i += 2;
        } else if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (i + 2 >= n) return false;
            uint8_t b1 = s[i + 1];
            uint8_t b2 = s[i + 2];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xE0u && b1 < 0xA0u) return false; // overlong
            if (b0 == 0xEDu && b1 > 0x9Fu) return false; // UTF-16 surrogates U+D800..U+DFFF
            i += 3;
        } else if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (i + 3 >= n) return false;
            uint8_t b1 = s[i + 1];
            uint8_t b2 = s[i + 2];
            uint8_t b3 = s[i + 3];
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) return false;
            if (b0 == 0xF0u && b1 < 0x90u) return false; // overlong
            if (b0 == 0xF4u && b1 > 0x8Fu) return false; // > U+10FFFF
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

std::string WebSocketObject::sha1_digest(const std::string& input) {
    uint32_t h0 = 0x67452301;
    uint32_t h1 = 0xEFCDAB89;
    uint32_t h2 = 0x98BADCFE;
    uint32_t h3 = 0x10325476;
    uint32_t h4 = 0xC3D2E1F0;

    std::vector<uint8_t> data(input.begin(), input.end());
    uint64_t original_bits = static_cast<uint64_t>(data.size()) * 8;
    data.push_back(0x80);
    while ((data.size() % 64) != 56) data.push_back(0x00);
    for (int i = 7; i >= 0; --i) {
        data.push_back(static_cast<uint8_t>((original_bits >> (i * 8)) & 0xFF));
    }

    auto rol = [](uint32_t v, int bits) { return (v << bits) | (v >> (32 - bits)); };

    for (size_t chunk = 0; chunk < data.size(); chunk += 64) {
        uint32_t w[80]{};
        for (int i = 0; i < 16; ++i) {
            size_t idx = chunk + i * 4;
            w[i] = (static_cast<uint32_t>(data[idx]) << 24) |
                   (static_cast<uint32_t>(data[idx + 1]) << 16) |
                   (static_cast<uint32_t>(data[idx + 2]) << 8) |
                   static_cast<uint32_t>(data[idx + 3]);
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; ++i) {
            uint32_t f = 0, k = 0;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            uint32_t temp = rol(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rol(b, 30);
            b = a;
            a = temp;
        }
        h0 += a;
        h1 += b;
        h2 += c;
        h3 += d;
        h4 += e;
    }

    std::string digest(20, '\0');
    uint32_t hs[5] = {h0, h1, h2, h3, h4};
    for (int i = 0; i < 5; ++i) {
        digest[i * 4 + 0] = static_cast<char>((hs[i] >> 24) & 0xFF);
        digest[i * 4 + 1] = static_cast<char>((hs[i] >> 16) & 0xFF);
        digest[i * 4 + 2] = static_cast<char>((hs[i] >> 8) & 0xFF);
        digest[i * 4 + 3] = static_cast<char>(hs[i] & 0xFF);
    }
    return digest;
}

std::string WebSocketObject::base64_encode(const std::string& input) {
    static const char* kTable = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, valb = -6;
    for (uint8_t c : input) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(kTable[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) out.push_back(kTable[((val << 8) >> (valb + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}

std::string WebSocketObject::calculate_accept_key(const std::string& client_key) {
    return base64_encode(sha1_digest(client_key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
}

// ---------------------------------------------------------------------------
// WebSocketObject lifecycle & URL/Origin/Mixed-Content/Subprotocol parsing
// ---------------------------------------------------------------------------

WebSocketObject::WebSocketObject(std::string url,
                                 std::string protocols,
                                 WebSocketContext context,
                                 std::shared_ptr<WebSocketEventSink> event_sink)
    : m_raw_url(std::move(url)),
      m_url(m_raw_url),
      m_owner_thread_id(std::this_thread::get_id()),
      m_event_sink(event_sink ? std::move(event_sink) : main_ws_event_sink()),
      m_owner_js(std::make_shared<JsOwnerState>()) {
    m_owner_js->sink = m_event_sink;
    std::vector<std::string> parsed_protocols;
    std::string proto_err;
    if (!parse_protocol_list_string(protocols, parsed_protocols, proto_err)) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = proto_err;
        return;
    }
    init_parsed_request(std::move(parsed_protocols), context);
}

WebSocketObject::WebSocketObject(std::string url,
                                 std::vector<std::string> protocols,
                                 WebSocketContext context,
                                 std::shared_ptr<WebSocketEventSink> event_sink)
    : m_raw_url(std::move(url)),
      m_url(m_raw_url),
      m_owner_thread_id(std::this_thread::get_id()),
      m_event_sink(event_sink ? std::move(event_sink) : main_ws_event_sink()),
      m_owner_js(std::make_shared<JsOwnerState>()) {
    m_owner_js->sink = m_event_sink;
    init_parsed_request(std::move(protocols), context);
}

void WebSocketObject::init_parsed_request(std::vector<std::string> protocols,
                                          const WebSocketContext& context) {
    m_offered_protocols = std::move(protocols);

    if (m_raw_url.empty() || m_raw_url.size() > 16384 || contains_control_chars(m_raw_url)) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL '" + m_raw_url + "' is invalid.";
        return;
    }

    // Validate offered subprotocols again (defensive for direct C++ vector callers).
    for (size_t i = 0; i < m_offered_protocols.size(); ++i) {
        if (!is_http_token(m_offered_protocols[i]) || contains_control_chars(m_offered_protocols[i])) {
            m_request_valid = false;
            m_validation_dom_error = "SyntaxError";
            m_validation_error = "Invalid WebSocket subprotocol '" + m_offered_protocols[i] + "'.";
            return;
        }
        for (size_t j = 0; j < i; ++j) {
            if (m_offered_protocols[j] == m_offered_protocols[i]) {
                m_request_valid = false;
                m_validation_dom_error = "SyntaxError";
                m_validation_error = "Duplicate WebSocket subprotocol '" + m_offered_protocols[i] + "'.";
                return;
            }
        }
    }

    Url doc_url;
    const bool have_doc = !context.document_url.empty() && Url::parse(context.document_url, nullptr, doc_url);
    if (!context.opaque_origin && have_doc && (doc_url.scheme == "http" || doc_url.scheme == "https")) {
        m_origin_header = doc_url.origin();
    } else {
        m_origin_header = "null";
    }

    Url base_url;
    const Url* base_ptr = nullptr;
    const bool explicit_scheme = has_explicit_scheme(m_raw_url);
    if (!explicit_scheme) {
        const std::string& base_str = context.base_url.empty() ? context.document_url : context.base_url;
        if (!base_str.empty() && Url::parse(base_str, nullptr, base_url) &&
            (base_url.scheme == "http" || base_url.scheme == "https" ||
             base_url.scheme == "ws" || base_url.scheme == "wss")) {
            base_ptr = &base_url;
        }
    }

    Url parsed;
    if (!Url::parse(m_raw_url, base_ptr, parsed)) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL '" + m_raw_url + "' is invalid.";
        return;
    }

    if (!explicit_scheme) {
        if (parsed.scheme == "http") parsed.scheme = "ws";
        else if (parsed.scheme == "https") parsed.scheme = "wss";
    }

    if (parsed.scheme != "ws" && parsed.scheme != "wss") {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL's scheme must be either 'ws' or 'wss'. '" + parsed.scheme + "' is not allowed.";
        return;
    }
    if (parsed.has_fragment) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL contains a fragment identifier ('#" + parsed.fragment + "'). Fragment identifiers are not allowed in WebSocket URLs.";
        return;
    }
    if (!parsed.has_host || parsed.host.empty()) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL '" + m_raw_url + "' has no host.";
        return;
    }
    if (!parsed.username.empty() || !parsed.password.empty()) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "WebSocket URLs must not contain embedded credentials.";
        return;
    }
    if (parsed.port == 0 || parsed.port > 65535) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL's port is invalid.";
        return;
    }

    m_secure = (parsed.scheme == "wss");
    m_port = parsed.port > 0 ? static_cast<uint16_t>(parsed.port) : static_cast<uint16_t>(m_secure ? 443 : 80);

    m_connect_host = parsed.host;
    if (m_connect_host.size() >= 2 && m_connect_host.front() == '[' && m_connect_host.back() == ']') {
        m_connect_host = m_connect_host.substr(1, m_connect_host.size() - 2);
    }
    m_host_is_ip = is_ip_literal(m_connect_host);

    if (parsed.port > 0 && parsed.port != (m_secure ? 443 : 80)) {
        m_host_header = parsed.host + ":" + std::to_string(parsed.port);
    } else {
        m_host_header = parsed.host;
    }

    m_path = parsed.pathname();
    if (m_path.empty()) m_path = "/";
    if (parsed.has_query) m_path += "?" + parsed.query;
    if (contains_control_chars(m_path) || contains_control_chars(m_host_header)) {
        m_request_valid = false;
        m_validation_dom_error = "SyntaxError";
        m_validation_error = "The URL contains invalid control characters.";
        return;
    }

    // Cookies for the upgrade. The jar only understands http(s) URLs, and a
    // `ws` request carries the same cookies as the `http` one, `wss` as `https`.
    m_cookie_url = (m_secure ? "https://" : "http://") + m_host_header + m_path;
    if (!context.opaque_origin && have_doc && (doc_url.scheme == "http" || doc_url.scheme == "https")) {
        m_cookie_site = context.document_url;
    }

    m_url = parsed.href(true);
    m_event_origin = parsed.origin();

    // W3C Mixed Content: HTTPS documents cannot connect to insecure ws:// unless potentially trustworthy.
    if (have_doc && doc_url.scheme == "https" && !m_secure &&
        !is_potentially_trustworthy_ws_url(parsed, m_connect_host)) {
        m_request_valid = false;
        m_mixed_content_blocked = true;
        m_validation_dom_error = "SecurityError";
        m_validation_error = "An insecure WebSocket connection may not be initiated from a page loaded over HTTPS.";
        return;
    }

    m_request_valid = true;
}

WebSocketObject::~WebSocketObject() {
    request_stop();
    std::thread to_join;
    {
        std::lock_guard<std::mutex> lock(m_thread_mutex);
        if (m_receiver_thread.joinable()) {
            if (std::this_thread::get_id() == m_receiver_thread.get_id()) {
                m_receiver_thread.detach();
            } else {
                to_join = std::move(m_receiver_thread);
            }
        }
    }
    if (to_join.joinable()) {
        to_join.join();
    }

    if (m_wake_fds[0] >= 0) {
        ::close(m_wake_fds[0]);
        m_wake_fds[0] = -1;
    }
    if (m_wake_fds[1] >= 0) {
        ::close(m_wake_fds[1]);
        m_wake_fds[1] = -1;
    }

    if (m_owner_js) {
        if (std::this_thread::get_id() == m_owner_thread_id) {
            m_owner_js->clear_on_owner();
            m_owner_js.reset();
        } else {
            // Never decrement non-atomic owner-thread JsObject handles from the I/O thread.
            auto orphan = std::move(m_owner_js);
            bool posted = false;
            if (m_event_sink) {
                std::lock_guard<std::mutex> lock(m_event_sink->mutex);
                if (m_event_sink->alive && m_event_sink->loop) {
                    m_event_sink->loop->post_task([orphan]() mutable {
                        orphan->clear_on_owner();
                        orphan.reset();
                    });
                    if (m_event_sink->wake) m_event_sink->wake();
                    posted = true;
                }
            }
            if (!posted) {
                new std::shared_ptr<JsOwnerState>(std::move(orphan));
            }
        }
    }
}

void WebSocketObject::wake_io_thread() {
    if (m_wake_fds[1] >= 0) {
        const char b = 1;
        ssize_t ignored = ::write(m_wake_fds[1], &b, 1);
        (void)ignored;
    }
}

void WebSocketObject::request_stop() {
    m_stop_requested.store(true, std::memory_order_release);
    wake_io_thread();
}

void WebSocketObject::join_for_shutdown() {
    request_stop();
    std::thread to_join;
    {
        std::lock_guard<std::mutex> lock(m_thread_mutex);
        if (m_receiver_thread.joinable() &&
            std::this_thread::get_id() != m_receiver_thread.get_id()) {
            to_join = std::move(m_receiver_thread);
        }
    }
    if (to_join.joinable()) {
        to_join.join();
    }
}

void WebSocketObject::post_to_owner(std::function<void()> task) {
    if (!task || !m_event_sink || g_ws_shutting_down.load(std::memory_order_acquire)) return;
    std::function<void()> wake;
    {
        std::lock_guard<std::mutex> lock(m_event_sink->mutex);
        if (!m_event_sink->is_owner_alive() || !m_event_sink->loop) return;
        m_event_sink->loop->post_task(std::move(task));
        wake = m_event_sink->wake;
    }
    if (wake) wake();
}

std::string WebSocketObject::protocol() const {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    return m_selected_protocol;
}

std::string WebSocketObject::js_protocol() const {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    return m_js_selected_protocol;
}

std::string WebSocketObject::extensions() const {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    return m_selected_extensions;
}

std::string WebSocketObject::js_extensions() const {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    return m_js_selected_extensions;
}

std::string WebSocketObject::binary_type() const {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    return m_binary_type;
}

void WebSocketObject::set_binary_type(std::string_view type) {
    if (type == "blob" || type == "arraybuffer") {
        std::lock_guard<std::mutex> lock(m_state_mutex);
        m_binary_type = std::string(type);
    }
}

std::string WebSocketObject::origin_for_event() const {
    return m_event_origin;
}

void WebSocketObject::release_owner_js_on_owner() {
    if (std::this_thread::get_id() == m_owner_thread_id && m_owner_js) {
        m_owner_js->clear_on_owner();
    }
}


void WebSocketObject::dispatch_open_on_owner(const std::string& selected_protocol,
                                             const std::string& selected_extensions) {
    post_to_owner([self = shared_from_this(), selected_protocol, selected_extensions]() {
        if (self->m_event_sink && self->m_event_sink->owner_alive &&
            !self->m_event_sink->owner_alive->load(std::memory_order_acquire)) {
            self->release_owner_js_on_owner();
            self->request_stop();
            return;
        }
        if (self->m_js_ready_state.load(std::memory_order_acquire) == WebSocketReadyState::Connecting) {
            self->m_js_ready_state.store(WebSocketReadyState::Open, std::memory_order_release);
        }
        {
            std::lock_guard<std::mutex> lock(self->m_state_mutex);
            self->m_js_selected_protocol = selected_protocol;
            self->m_js_selected_extensions = selected_extensions;
        }
        if (!self->m_owner_js || self->m_owner_js->inst.is_undefined()) return;

        dom::Realm* realm = self->m_owner_js->realm_id ? dom::find_realm(self->m_owner_js->realm_id) : nullptr;
        JsIntrinsics* previous_intrinsics = &JsIntrinsics::get();
        const bool switched_realm = realm && realm->intrinsics && realm->intrinsics != previous_intrinsics;
        if (switched_realm) JsIntrinsics::set_current(realm->intrinsics);
        struct RestoreIntrinsics {
            JsIntrinsics* previous;
            bool active;
            ~RestoreIntrinsics() {
                if (active) JsIntrinsics::set_current(previous);
            }
        } restore_guard{previous_intrinsics, switched_realm};

        JsValue target = self->m_owner_js->inst;
        dom::Realm& event_realm = realm ? *realm : dom::current_realm();
        // The EventTarget dispatch: `onopen` and every listener registered
        // with `addEventListener`, in the order and with the flags the DOM
        // gives every other target.
        dom::dispatch(event_realm, target, dom::make_event(event_realm, "Event", "open", false, false),
                      /*trusted=*/true);
    });
}

void WebSocketObject::dispatch_message_on_owner(const std::string& payload, bool is_binary) {
    post_to_owner([self = shared_from_this(), payload, is_binary]() {
        if (self->m_event_sink && self->m_event_sink->owner_alive &&
            !self->m_event_sink->owner_alive->load(std::memory_order_acquire)) {
            self->release_owner_js_on_owner();
            self->request_stop();
            return;
        }
        if (!self->m_owner_js || self->m_owner_js->inst.is_undefined()) return;

        dom::Realm* realm = self->m_owner_js->realm_id ? dom::find_realm(self->m_owner_js->realm_id) : nullptr;
        JsIntrinsics* previous_intrinsics = &JsIntrinsics::get();
        const bool switched_realm = realm && realm->intrinsics && realm->intrinsics != previous_intrinsics;
        if (switched_realm) JsIntrinsics::set_current(realm->intrinsics);
        struct RestoreIntrinsics {
            JsIntrinsics* previous;
            bool active;
            ~RestoreIntrinsics() {
                if (active) JsIntrinsics::set_current(previous);
            }
        } restore_guard{previous_intrinsics, switched_realm};

        JsValue data_val;
        if (!is_binary) {
            data_val = JsValue::make_string(payload);
        } else if (self->binary_type() == "arraybuffer") {
            data_val = array_buffer_from_bytes(payload);
        } else {
            dom::Realm& target_realm = realm ? *realm : dom::current_realm();
            data_val = dom::make_blob(target_realm, payload, "");
        }

        JsValue target = self->m_owner_js->inst;
        dom::Realm& event_realm = realm ? *realm : dom::current_realm();
        JsValue ev = dom::make_event(event_realm, "MessageEvent", "message", false, false,
                                     {{"data", data_val},
                                      {"origin", JsValue::make_string(self->m_event_origin)}});
        dom::dispatch(event_realm, target, ev, /*trusted=*/true);
    });
}

void WebSocketObject::dispatch_error_and_close_on_owner(const std::string& err_msg,
                                                        int close_code,
                                                        const std::string& close_reason,
                                                        bool was_clean,
                                                        bool emit_error) {
    post_to_owner([self = shared_from_this(), err_msg, close_code, close_reason, was_clean, emit_error]() {
        self->m_js_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        dom::Realm* realm = self->m_owner_js && self->m_owner_js->realm_id
                                ? dom::find_realm(self->m_owner_js->realm_id)
                                : nullptr;
        JsIntrinsics* previous_intrinsics = &JsIntrinsics::get();
        const bool switched_realm = realm && realm->intrinsics && realm->intrinsics != previous_intrinsics;
        if (switched_realm) JsIntrinsics::set_current(realm->intrinsics);
        struct RestoreIntrinsics {
            JsIntrinsics* previous;
            bool active;
            ~RestoreIntrinsics() {
                if (active) JsIntrinsics::set_current(previous);
            }
        } restore_guard{previous_intrinsics, switched_realm};

        const bool realm_alive = !self->m_event_sink || !self->m_event_sink->owner_alive ||
                                 self->m_event_sink->owner_alive->load(std::memory_order_acquire);
        if (realm_alive && self->m_owner_js && !self->m_owner_js->inst.is_undefined()) {
            JsValue target = self->m_owner_js->inst;
            dom::Realm& event_realm = realm ? *realm : dom::current_realm();

            if (emit_error) {
                JsValue err_ev = dom::make_event(event_realm, "Event", "error", false, false);
                // Keep the existing diagnostic expando for callers while
                // giving the event its proper Event interface and state.
                err_ev.set_property("message", JsValue::make_string(err_msg));
                dom::dispatch(event_realm, target, err_ev, /*trusted=*/true);
            }

            JsValue close_ev = dom::make_event(event_realm, "CloseEvent", "close", false, false,
                                               {{"wasClean", JsValue::make_boolean(was_clean)},
                                                {"code", JsValue::make_number(close_code)},
                                                {"reason", JsValue::make_string(close_reason)}});
            dom::dispatch(event_realm, target, close_ev, /*trusted=*/true);
        }
        // Break inst <-> WebSocketObject reference cycle once close completes.
        self->release_owner_js_on_owner();
    });
}

void WebSocketObject::enqueue_frame(uint8_t opcode,
                                    const uint8_t* data,
                                    size_t len,
                                    bool is_data,
                                    bool is_close) {
    OutboundMessage msg;
    msg.opcode = opcode;
    if (len > 0 && data) {
        msg.payload.assign(data, data + len);
    }
    msg.is_data = is_data;
    msg.is_close = is_close;

    if (is_data) {
        m_buffered_amount.fetch_add(len, std::memory_order_acq_rel);
    }

    {
        std::lock_guard<std::mutex> lock(m_outbox_mutex);
        m_outbox.push_back(std::move(msg));
    }
    wake_io_thread();
}

void WebSocketObject::connect() {
    ensure_sigpipe_ignored();
    ensure_ws_atexit_registered();

    if (g_ws_shutting_down.load(std::memory_order_acquire)) {
        m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        m_js_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        return;
    }

    if (m_owner_js) {
        m_owner_js->register_gc_roots();
    }

    if (!m_request_valid) {
        m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        dispatch_error_and_close_on_owner(m_validation_error, 1006, "", false, true);
        return;
    }

    if (::pipe2(m_wake_fds, O_NONBLOCK | O_CLOEXEC) != 0) {
        m_wake_fds[0] = -1;
        m_wake_fds[1] = -1;
    }

    auto self = shared_from_this();
    WebSocketRegistry::instance().add(self);
    if (m_event_sink) {
        std::lock_guard<std::mutex> lock(m_event_sink->mutex);
        if (m_event_sink->alive) {
            m_event_sink->attached.push_back(self);
        } else {
            m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
            return;
        }
    }

    std::lock_guard<std::mutex> lock(m_thread_mutex);
    if (g_ws_shutting_down.load(std::memory_order_acquire)) {
        m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        return;
    }
    m_receiver_thread = std::thread([self = std::move(self)]() {
        self->receiver_thread_loop();
    });
}

void WebSocketObject::send(const std::string& message) {
    if (m_ready_state.load(std::memory_order_acquire) != WebSocketReadyState::Open) return;
    if (message.size() > kMaxMessageBytes) return;
    enqueue_frame(0x01u, reinterpret_cast<const uint8_t*>(message.data()), message.size(), true);
}

void WebSocketObject::send_binary(const uint8_t* data, size_t len) {
    if (m_ready_state.load(std::memory_order_acquire) != WebSocketReadyState::Open) return;
    if (len > kMaxMessageBytes) return;
    enqueue_frame(0x02u, data, len, true);
}

void WebSocketObject::send_binary(const std::vector<uint8_t>& data) {
    send_binary(data.data(), data.size());
}

void WebSocketObject::close(int code, const std::string& reason) {
    if (code != 1005 && !is_valid_close_code(code)) code = 1000;
    std::string trimmed_reason = reason;
    if (trimmed_reason.size() > 123) trimmed_reason.resize(123);

    WebSocketReadyState cur = m_ready_state.load(std::memory_order_acquire);
    if (cur == WebSocketReadyState::Closing || cur == WebSocketReadyState::Closed) {
        return;
    }

    m_js_ready_state.store(WebSocketReadyState::Closing, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lock(m_state_mutex);
        m_pending_close_code = code;
        m_pending_close_reason = trimmed_reason;
    }

    if (cur == WebSocketReadyState::Connecting) {
        m_ready_state.store(WebSocketReadyState::Closing, std::memory_order_release);
        m_close_initiated.store(true, std::memory_order_release);
        request_stop();
        return;
    }

    if (m_ready_state.compare_exchange_strong(cur, WebSocketReadyState::Closing, std::memory_order_acq_rel)) {
        m_close_initiated.store(true, std::memory_order_release);
        wake_io_thread();
    }
}

void WebSocketObject::receiver_thread_loop() {
    auto finish_abnormal = [&](const char* msg, int close_code = 1006, bool emit_error = true) {
        m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);
        dispatch_error_and_close_on_owner(msg, close_code, "", false, emit_error);
    };

    if (is_reserved_nonexistent_domain(m_connect_host)) {
        finish_abnormal("Refused resolution of reserved nonexistent domain");
        return;
    }

    const WebSocketProxy proxy = websocket_proxy_for(m_secure, m_connect_host, m_port);
    if (proxy.invalid) {
        finish_abnormal(proxy.error.c_str());
        return;
    }

    // 1. Thread-safe address resolution + non-blocking TCP connect with timeout
    auto connect_tcp = [&](const std::string& host, uint16_t port, bool is_proxy,
                           int& out_sock, std::string& out_err) -> bool {
        out_sock = -1;
        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo* res = nullptr;
        const std::string port_str = std::to_string(port);
        if (::getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
            out_err = is_proxy ? "WebSocket proxy address resolution failed"
                               : "WebSocket address resolution failed";
            return false;
        }

        const auto connect_deadline =
            std::chrono::steady_clock::now() + std::chrono::milliseconds(kConnectTimeoutMs);
        for (struct addrinfo* rp = res; rp != nullptr && !m_stop_requested.load(std::memory_order_acquire); rp = rp->ai_next) {
            int fd = ::socket(rp->ai_family, rp->ai_socktype | SOCK_CLOEXEC, rp->ai_protocol);
            if (fd < 0) continue;
            if (!set_nonblocking(fd)) {
                ::close(fd);
                continue;
            }
            int cr = ::connect(fd, rp->ai_addr, rp->ai_addrlen);
            if (cr == 0) {
                out_sock = fd;
                break;
            }
            if (errno == EINPROGRESS) {
                int pr = poll_sock_or_wake(fd, m_wake_fds[0], true, connect_deadline, m_stop_requested);
                if (pr > 0) {
                    int err = 0;
                    socklen_t len = sizeof(err);
                    if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err == 0) {
                        out_sock = fd;
                        break;
                    }
                }
            }
            ::close(fd);
        }
        ::freeaddrinfo(res);
        if (out_sock < 0) {
            out_err = "WebSocket connection failed";
            return false;
        }
        return true;
    };

    const WsOpenSslApi& ssl_api = WsOpenSslApi::instance();
    int sock = -1;
    WsOpenSslApi::SSL_CTX* proxy_ssl_ctx = nullptr;
    WsOpenSslApi::SSL* proxy_ssl = nullptr;
    if (proxy.enabled) {
        const std::string proxy_authority = websocket_connect_authority(proxy.host, proxy.port);
        const std::string target_authority = websocket_connect_authority(m_connect_host, m_port);
        std::string proxy_authorization;
        std::string attempted_realm;
        std::string attempted_scheme;
        std::string matched_authority;
        std::string connect_err;

        for (int attempt = 0; attempt < 3; ++attempt) {
            if (!connect_tcp(proxy.host, proxy.port, /*is_proxy=*/true, sock, connect_err)) {
                finish_abnormal(connect_err.c_str());
                return;
            }
            WsOpenSslApi::SSL_CTX* attempt_ctx = nullptr;
            WsOpenSslApi::SSL* attempt_ssl = nullptr;
            if (proxy.tls) {
                std::string tls_error;
                const std::string trust = effective_ca_bundle();
                if (!configure_ws_tls(ssl_api, proxy.host, trust, sock, nullptr, nullptr,
                                      attempt_ctx, attempt_ssl, tls_error) ||
                    !handshake_ws_tls_socket(ssl_api, attempt_ssl, sock, m_wake_fds[0],
                                             m_stop_requested, proxy.host, tls_error)) {
                    if (attempt_ssl) ssl_api.SSL_free_fn(attempt_ssl);
                    if (attempt_ctx) ssl_api.SSL_CTX_free_fn(attempt_ctx);
                    ::close(sock);
                    sock = -1;
                    finish_abnormal(tls_error.c_str());
                    return;
                }
            }

            int status_code = 0;
            std::vector<std::pair<std::string, std::string>> connect_headers;
            std::string proxy_error;
            if (establish_http_connect_tunnel(sock, m_wake_fds[0], ssl_api, attempt_ssl,
                                              target_authority, proxy_authorization,
                                              m_stop_requested, status_code, connect_headers,
                                              proxy_error)) {
                proxy_ssl_ctx = attempt_ctx;
                proxy_ssl = attempt_ssl;
                if (!attempted_realm.empty() && ascii_lower(attempted_scheme) == "digest") {
                    ResourceLoader::note_proxy_connect_success(
                        matched_authority, attempted_realm, connect_headers);
                }
                break;
            }

            if (attempt_ssl) ssl_api.SSL_free_fn(attempt_ssl);
            if (attempt_ctx) ssl_api.SSL_CTX_free_fn(attempt_ctx);
            ::close(sock);
            sock = -1;
            if (status_code == 407 &&
                ResourceLoader::resolve_proxy_connect_407(
                    proxy_authority, target_authority, connect_headers, attempt,
                    attempted_realm, attempted_scheme, matched_authority,
                    proxy_authorization)) {
                continue;
            }
            if (status_code == 407) {
                proxy_error = "WebSocket HTTP proxy CONNECT failed (407)";
            }
            finish_abnormal(proxy_error.c_str());
            return;
        }
        if (sock < 0) {
            finish_abnormal("WebSocket HTTP proxy CONNECT failed (407)");
            return;
        }
    } else {
        std::string connect_err;
        if (!connect_tcp(m_connect_host, m_port, /*is_proxy=*/false, sock, connect_err)) {
            finish_abnormal(connect_err.c_str());
            return;
        }
    }

    // RAII cleanup for socket + optional TLS sessions. When proxy_ssl exists,
    // `ssl` is the independently verified origin session over memory BIOs.
    WsOpenSslApi::SSL_CTX* ssl_ctx = nullptr;
    WsOpenSslApi::SSL* ssl = nullptr;
    WsTlsBridge tls_bridge;
    tls_bridge.proxy_ssl = proxy_ssl;
    bool tls_fatal_error = false;
    auto cleanup_transport = [&]() {
        if (ssl) {
            if (!tls_fatal_error) (void)ssl_api.SSL_shutdown_fn(ssl);
            ssl_api.SSL_free_fn(ssl);
            ssl = nullptr;
        } else {
            if (tls_bridge.inner_rbio) ssl_api.BIO_free_fn(tls_bridge.inner_rbio);
            if (tls_bridge.inner_wbio) ssl_api.BIO_free_fn(tls_bridge.inner_wbio);
        }
        tls_bridge.inner_rbio = nullptr;
        tls_bridge.inner_wbio = nullptr;
        if (ssl_ctx) {
            ssl_api.SSL_CTX_free_fn(ssl_ctx);
            ssl_ctx = nullptr;
        }
        if (proxy_ssl) {
            if (!tls_fatal_error) (void)ssl_api.SSL_shutdown_fn(proxy_ssl);
            ssl_api.SSL_free_fn(proxy_ssl);
            proxy_ssl = nullptr;
            tls_bridge.proxy_ssl = nullptr;
        }
        if (proxy_ssl_ctx) {
            ssl_api.SSL_CTX_free_fn(proxy_ssl_ctx);
            proxy_ssl_ctx = nullptr;
        }
        if (sock >= 0) {
            ::close(sock);
            sock = -1;
        }
    };

    // 2. Verify the origin TLS session. Through an HTTPS proxy the origin
    //    session uses memory BIOs and its TLS records traverse proxy_ssl.
    if (m_secure) {
        WsOpenSslApi::BIO* inner_rbio = nullptr;
        WsOpenSslApi::BIO* inner_wbio = nullptr;
        if (proxy_ssl) {
            inner_rbio = ssl_api.BIO_new_fn(ssl_api.BIO_s_mem_fn());
            inner_wbio = ssl_api.BIO_new_fn(ssl_api.BIO_s_mem_fn());
            if (!inner_rbio || !inner_wbio) {
                if (inner_rbio) ssl_api.BIO_free_fn(inner_rbio);
                if (inner_wbio) ssl_api.BIO_free_fn(inner_wbio);
                cleanup_transport();
                finish_abnormal("Failed to initialize nested TLS buffers");
                return;
            }
            tls_bridge.inner_rbio = inner_rbio;
            tls_bridge.inner_wbio = inner_wbio;
        }
        std::string tls_error;
        const std::string trust = effective_ca_bundle();
        if (!configure_ws_tls(ssl_api, m_connect_host, trust,
                              proxy_ssl ? -1 : sock, inner_rbio, inner_wbio,
                              ssl_ctx, ssl, tls_error)) {
            cleanup_transport();
            finish_abnormal(tls_error.c_str());
            return;
        }
        bool tls_ok = false;
        if (proxy_ssl) {
            tls_ok = handshake_ws_tls_nested(ssl_api, ssl, tls_bridge, sock,
                                             m_wake_fds[0], m_stop_requested,
                                             m_connect_host, tls_error);
        } else {
            tls_ok = handshake_ws_tls_socket(ssl_api, ssl, sock, m_wake_fds[0],
                                             m_stop_requested, m_connect_host,
                                             tls_error);
        }
        if (!tls_ok) {
            tls_fatal_error = true;
            cleanup_transport();
            finish_abnormal(tls_error.c_str());
            return;
        }
    }
    WsOpenSslApi::SSL* app_ssl = m_secure ? ssl : proxy_ssl;
    const bool tls_transport = app_ssl != nullptr;
    auto write_app_tls = [&](const void* data, int size) -> WsTlsIoResult {
        if (m_secure && proxy_ssl) {
            return nested_ws_tls_io(ssl_api, tls_bridge, ssl,
                                    const_cast<void*>(data), size, true);
        }
        const int count = ssl_api.SSL_write_fn(app_ssl, data, size);
        return {count, count > 0 ? 0 : ssl_api.SSL_get_error_fn(app_ssl, count), false};
    };
    auto read_app_tls = [&](void* data, int size) -> WsTlsIoResult {
        if (m_secure && proxy_ssl) {
            return nested_ws_tls_io(ssl_api, tls_bridge, ssl, data, size, false);
        }
        const int count = ssl_api.SSL_read_fn(app_ssl, data, size);
        return {count, count > 0 ? 0 : ssl_api.SSL_get_error_fn(app_ssl, count), false};
    };

    // 3. RFC 6455 HTTP/1.1 101 Upgrade Handshake
    uint8_t key_bytes[16]{};
    random_bytes(key_bytes, sizeof(key_bytes));
    const std::string sec_key = base64_encode(std::string(reinterpret_cast<const char*>(key_bytes), sizeof(key_bytes)));
    const std::string expected_accept = calculate_accept_key(sec_key);

    std::string handshake_req =
        "GET " + m_path + " HTTP/1.1\r\n"
        "Host: " + m_host_header + "\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Origin: " + m_origin_header + "\r\n"
        "Sec-WebSocket-Key: " + sec_key + "\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Extensions: permessage-deflate; client_max_window_bits\r\n";
    if (!m_cookie_url.empty()) {
        const std::string cookie_val =
            CookieJar::default_jar().get_cookie_header(m_cookie_url, m_cookie_site, false, "GET");
        if (!cookie_val.empty() && cookie_val.find_first_of("\r\n") == std::string::npos) {
            handshake_req += "Cookie: " + cookie_val + "\r\n";
        }
    }
    if (!m_offered_protocols.empty()) {
        handshake_req += "Sec-WebSocket-Protocol: ";
        for (size_t i = 0; i < m_offered_protocols.size(); ++i) {
            if (i > 0) handshake_req += ", ";
            handshake_req += m_offered_protocols[i];
        }
        handshake_req += "\r\n";
    }
    handshake_req += "\r\n";

    const auto hs_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kHandshakeTimeoutMs);
    size_t hs_sent = 0;
    while (hs_sent < handshake_req.size() && !m_stop_requested.load(std::memory_order_acquire)) {
        if (tls_transport) {
            int chunk = static_cast<int>(std::min<size_t>(handshake_req.size() - hs_sent, 16384u));
            const WsTlsIoResult io = write_app_tls(handshake_req.data() + hs_sent, chunk);
            const int n = io.count;
            if (io.failed) {
                tls_fatal_error = true;
                break;
            }
            if (n > 0) {
                hs_sent += static_cast<size_t>(n);
                continue;
            }
            const int serr = io.ssl_error;
            if (serr == 2 || serr == 3) {
                const int ready = (m_secure && proxy_ssl)
                    ? wait_ws_tls_bridge(sock, m_wake_fds[0], tls_bridge.poll_events,
                                         hs_deadline, m_stop_requested)
                    : poll_sock_or_wake(sock, m_wake_fds[0], serr == 3,
                                        hs_deadline, m_stop_requested);
                if (ready <= 0) {
                    tls_fatal_error = true;
                    break;
                }
                continue;
            }
            tls_fatal_error = true;
            break;
        } else {
            ssize_t n = ::send(sock, handshake_req.data() + hs_sent, handshake_req.size() - hs_sent, MSG_NOSIGNAL);
            if (n > 0) {
                hs_sent += static_cast<size_t>(n);
                continue;
            }
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                if (poll_sock_or_wake(sock, m_wake_fds[0], true, hs_deadline, m_stop_requested) <= 0) break;
                continue;
            }
            break;
        }
    }

    if (hs_sent < handshake_req.size()) {
        cleanup_transport();
        finish_abnormal("Failed to transmit WebSocket handshake");
        return;
    }

    std::string rx_raw;
    size_t header_end = std::string::npos;
    while (header_end == std::string::npos &&
           rx_raw.size() < kMaxHandshakeBytes &&
           !m_stop_requested.load(std::memory_order_acquire)) {
        char buf[4096];
        if (tls_transport) {
            const WsTlsIoResult io = read_app_tls(buf, sizeof(buf));
            const int n = io.count;
            if (io.failed) {
                tls_fatal_error = true;
                break;
            }
            if (n > 0) {
                rx_raw.append(buf, static_cast<size_t>(n));
                header_end = rx_raw.find("\r\n\r\n");
                continue;
            }
            const int serr = io.ssl_error;
            if (serr == 2 || serr == 3) {
                const int ready = (m_secure && proxy_ssl)
                    ? wait_ws_tls_bridge(sock, m_wake_fds[0], tls_bridge.poll_events,
                                         hs_deadline, m_stop_requested)
                    : poll_sock_or_wake(sock, m_wake_fds[0], serr == 3,
                                        hs_deadline, m_stop_requested);
                if (ready <= 0) {
                    tls_fatal_error = true;
                    break;
                }
                continue;
            }
            break;
        } else {
            ssize_t n = ::recv(sock, buf, sizeof(buf), 0);
            if (n > 0) {
                rx_raw.append(buf, static_cast<size_t>(n));
                header_end = rx_raw.find("\r\n\r\n");
                continue;
            }
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                if (poll_sock_or_wake(sock, m_wake_fds[0], false, hs_deadline, m_stop_requested) <= 0) break;
                continue;
            }
            break;
        }
    }

    if (header_end == std::string::npos || header_end >= kMaxHandshakeBytes) {
        cleanup_transport();
        finish_abnormal("WebSocket handshake timed out or exceeded size limit");
        return;
    }

    const std::string header_block = rx_raw.substr(0, header_end);
    std::vector<uint8_t> frame_buf(rx_raw.begin() + static_cast<ptrdiff_t>(header_end + 4), rx_raw.end());

    // Validate 101 response status + headers per RFC 6455 §4.1/§4.2.2
    size_t line_end = header_block.find("\r\n");
    std::string_view status_line(header_block.data(), line_end == std::string::npos ? header_block.size() : line_end);
    if (status_line.size() < 12 || status_line.rfind("HTTP/1.1 101", 0) != 0 ||
        (status_line.size() > 12 && status_line[12] != ' ')) {
        cleanup_transport();
        finish_abnormal("WebSocket upgrade failed: non-101 response");
        return;
    }

    bool saw_upgrade = false;
    bool saw_connection = false;
    int accept_count = 0;
    std::string accept_val;
    int protocol_count = 0;
    std::string selected_protocol;
    std::vector<std::string> ext_headers;
    std::vector<std::string> set_cookies;

    if (line_end != std::string::npos) {
        size_t pos = line_end + 2;
        while (pos < header_block.size()) {
            size_t next = header_block.find("\r\n", pos);
            std::string_view line = next == std::string::npos
                ? std::string_view(header_block).substr(pos)
                : std::string_view(header_block).substr(pos, next - pos);
            size_t colon = line.find(':');
            if (colon == std::string_view::npos) {
                cleanup_transport();
                finish_abnormal("Malformed handshake response header");
                return;
            }
            std::string name = ascii_lower(trim_ows(line.substr(0, colon)));
            std::string val = trim_ows(line.substr(colon + 1));
            if (name == "upgrade" && header_has_token(val, "websocket")) {
                saw_upgrade = true;
            } else if (name == "connection" && header_has_token(val, "upgrade")) {
                saw_connection = true;
            } else if (name == "sec-websocket-accept") {
                ++accept_count;
                accept_val = std::move(val);
            } else if (name == "sec-websocket-protocol") {
                ++protocol_count;
                selected_protocol = std::move(val);
            } else if (name == "sec-websocket-extensions") {
                ext_headers.push_back(std::move(val));
            } else if (name == "set-cookie") {
                set_cookies.push_back(std::move(val));
            }
            if (next == std::string::npos) break;
            pos = next + 2;
        }
    }

    // Cookies the server set on the upgrade. They arrive on an ordinary HTTP
    // response and are stored whether or not the upgrade itself is accepted,
    // as an HTTP client would do with any other response.
    if (!set_cookies.empty() && !m_cookie_url.empty()) {
        for (const std::string& set_cookie : set_cookies) {
            CookieJar::default_jar().set_cookie_from_header(set_cookie, m_cookie_url);
        }
    }

    PermessageDeflateConfig pmd_cfg;
    std::string selected_extensions;
    if (!saw_upgrade || !saw_connection || accept_count != 1 || accept_val != expected_accept) {
        cleanup_transport();
        finish_abnormal("WebSocket handshake validation failed");
        return;
    }
    if (!parse_permessage_deflate_response(ext_headers, pmd_cfg, selected_extensions)) {
        cleanup_transport();
        finish_abnormal("Server returned invalid or unoffered Sec-WebSocket-Extensions");
        return;
    }

    if (m_offered_protocols.empty()) {
        if (protocol_count > 0) {
            cleanup_transport();
            finish_abnormal("Server returned unexpected Sec-WebSocket-Protocol");
            return;
        }
    } else {
        if (protocol_count != 1 || !is_http_token(selected_protocol)) {
            cleanup_transport();
            finish_abnormal("Server returned missing or invalid Sec-WebSocket-Protocol");
            return;
        }
        bool matched = false;
        for (const auto& offered : m_offered_protocols) {
            if (offered == selected_protocol) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            cleanup_transport();
            finish_abnormal("Server selected unoffered WebSocket subprotocol");
            return;
        }
    }

    if (m_stop_requested.load(std::memory_order_acquire)) {
        cleanup_transport();
        finish_abnormal("Connection aborted during close", 1006, true);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(m_state_mutex);
        m_selected_protocol = selected_protocol;
        m_selected_extensions = selected_extensions;
    }
    m_ready_state.store(WebSocketReadyState::Open, std::memory_order_release);
    dispatch_open_on_owner(selected_protocol, selected_extensions);

    // 4. Single-I/O-thread multiplexed frame & socket loop
    bool client_close_queued = false;
    bool client_close_sent = false;
    bool received_peer_close = false;
    int peer_close_code = 1005;
    std::string peer_close_reason;
    bool fatal_error = false;
    std::string fatal_msg;
    int fatal_close_code = 1006;

    bool has_close_deadline = false;
    std::chrono::steady_clock::time_point close_deadline;

    bool frag_active = false;
    bool frag_compressed = false;
    uint8_t frag_opcode = 0;
    std::vector<uint8_t> frag_buf;

    Deflate::DeflateStream deflate_stream(pmd_cfg.client_max_window_bits);
    Deflate::InflateStream inflate_stream(pmd_cfg.server_max_window_bits);

    size_t write_offset = 0;
    std::vector<OutboundFrame> pending_write;
    bool ssl_want_write = false;
    bool peer_eof = false;

    auto build_wire_frame = [](uint8_t opcode, bool rsv1, const uint8_t* data, size_t len) -> std::vector<uint8_t> {
        std::vector<uint8_t> frame;
        frame.reserve(len + 14);
        frame.push_back(static_cast<uint8_t>(0x80u | (rsv1 ? 0x40u : 0x00u) | (opcode & 0x0Fu)));

        if (len <= 125) {
            frame.push_back(static_cast<uint8_t>(0x80u | len));
        } else if (len <= 65535) {
            frame.push_back(static_cast<uint8_t>(0x80u | 126u));
            frame.push_back(static_cast<uint8_t>((len >> 8) & 0xFFu));
            frame.push_back(static_cast<uint8_t>(len & 0xFFu));
        } else {
            frame.push_back(static_cast<uint8_t>(0x80u | 127u));
            uint64_t ulen = static_cast<uint64_t>(len);
            for (int i = 7; i >= 0; --i) {
                frame.push_back(static_cast<uint8_t>((ulen >> (i * 8)) & 0xFFu));
            }
        }

        uint8_t mask[4]{};
        random_bytes(mask, 4);
        frame.insert(frame.end(), mask, mask + 4);
        for (size_t i = 0; i < len; ++i) {
            frame.push_back(static_cast<uint8_t>(data[i] ^ mask[i % 4]));
        }
        return frame;
    };

    auto queue_client_close = [&](int code, const std::string& reason) {
        if (client_close_queued) return;
        client_close_queued = true;
        std::vector<uint8_t> payload;
        if (code != 1005) {
            payload.push_back(static_cast<uint8_t>((code >> 8) & 0xFFu));
            payload.push_back(static_cast<uint8_t>(code & 0xFFu));
            payload.insert(payload.end(), reason.begin(), reason.end());
        }
        enqueue_frame(0x08u, payload.data(), payload.size(), false, true);
        if (!has_close_deadline) {
            has_close_deadline = true;
            close_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kCloseHandshakeTimeoutMs);
        }
    };

    auto trigger_protocol_fail = [&](int close_code, const char* msg) {
        fatal_error = true;
        fatal_close_code = close_code;
        fatal_msg = msg;
        if (!received_peer_close && !client_close_queued) {
            queue_client_close(close_code, "");
        }
    };

    auto deliver_data_message = [&](uint8_t msg_opcode, bool is_compressed,
                                    const uint8_t* ptr, size_t len) -> bool {
        if (is_compressed) {
            std::vector<uint8_t> inflated;
            const Deflate::InflateStatus status =
                inflate_stream.inflate_message(ptr, len, inflated, kMaxMessageBytes);
            if (status == Deflate::InflateStatus::OutputLimitExceeded) {
                trigger_protocol_fail(1009, "Compressed WebSocket message exceeded size limit");
                return false;
            }
            if (status != Deflate::InflateStatus::Ok) {
                trigger_protocol_fail(1002, "Failed to decompress permessage-deflate WebSocket message");
                return false;
            }
            if (pmd_cfg.server_no_context_takeover) {
                inflate_stream.reset();
            }
            std::string_view sv(reinterpret_cast<const char*>(inflated.data()), inflated.size());
            if (msg_opcode == 0x01u && !is_valid_utf8(sv)) {
                trigger_protocol_fail(1007, "Text frame contains invalid UTF-8");
                return false;
            }
            dispatch_message_on_owner(std::string(sv), msg_opcode == 0x02u);
            return true;
        }
        std::string_view sv(reinterpret_cast<const char*>(ptr), len);
        if (msg_opcode == 0x01u && !is_valid_utf8(sv)) {
            trigger_protocol_fail(1007, "Text frame contains invalid UTF-8");
            return false;
        }
        dispatch_message_on_owner(std::string(sv), msg_opcode == 0x02u);
        return true;
    };

    while (!m_stop_requested.load(std::memory_order_acquire)) {
        if (m_wake_fds[0] >= 0) {
            char drain[64];
            while (::read(m_wake_fds[0], drain, sizeof(drain)) > 0) {}
        }

        if (m_close_initiated.load(std::memory_order_acquire) && !client_close_queued) {
            int ccode = 1000;
            std::string creason;
            {
                std::lock_guard<std::mutex> lock(m_state_mutex);
                ccode = m_pending_close_code;
                creason = m_pending_close_reason;
            }
            queue_client_close(ccode, creason);
        }

        // Drain outbound messages into masked wire frames in strict FIFO order.
        {
            std::vector<OutboundMessage> drained;
            {
                std::lock_guard<std::mutex> lock(m_outbox_mutex);
                if (!m_outbox.empty()) {
                    drained.swap(m_outbox);
                }
            }
            for (const auto& msg : drained) {
                if (msg.is_data && pmd_cfg.enabled) {
                    std::vector<uint8_t> compressed;
                    deflate_stream.compress_message(msg.payload.data(), msg.payload.size(), compressed);
                    if (pmd_cfg.client_no_context_takeover) {
                        deflate_stream.reset();
                    }
                    pending_write.push_back(OutboundFrame{
                        build_wire_frame(msg.opcode, true, compressed.data(), compressed.size()),
                        msg.payload.size(),
                        true,
                        false
                    });
                } else {
                    pending_write.push_back(OutboundFrame{
                        build_wire_frame(msg.opcode, false, msg.payload.data(), msg.payload.size()),
                        msg.payload.size(),
                        msg.is_data,
                        msg.is_close
                    });
                }
            }
        }

        // Flush pending outbound frames
        ssl_want_write = false;
        while (!pending_write.empty()) {
            const auto& front = pending_write.front();
            const size_t rem = front.bytes.size() - write_offset;
            if (rem == 0) {
                if (front.is_data) {
                    m_buffered_amount.fetch_sub(front.payload_bytes, std::memory_order_acq_rel);
                }
                if (front.is_close) client_close_sent = true;
                pending_write.erase(pending_write.begin());
                write_offset = 0;
                continue;
            }
            if (tls_transport) {
                int chunk = static_cast<int>(std::min<size_t>(rem, 16384u));
                const WsTlsIoResult io = write_app_tls(front.bytes.data() + write_offset, chunk);
                const int n = io.count;
                if (io.failed) {
                    tls_fatal_error = true;
                    if (!received_peer_close) {
                        fatal_error = true;
                        fatal_msg = "WebSocket TLS write error";
                    }
                    pending_write.clear();
                    client_close_sent = true;
                    break;
                }
                if (n > 0) {
                    write_offset += static_cast<size_t>(n);
                    continue;
                }
                const int serr = io.ssl_error;
                if (serr == 3 || serr == 2) {
                    ssl_want_write = (m_secure && proxy_ssl)
                        ? (tls_bridge.poll_events & POLLOUT) != 0
                        : (serr == 3);
                    break;
                }
                if (!received_peer_close) {
                    tls_fatal_error = true;
                    fatal_error = true;
                    fatal_msg = "WebSocket TLS write error";
                }
                pending_write.clear();
                client_close_sent = true;
                break;
            } else {
                ssize_t n = ::send(sock, front.bytes.data() + write_offset, rem, MSG_NOSIGNAL);
                if (n > 0) {
                    write_offset += static_cast<size_t>(n);
                    continue;
                }
                if (n < 0 && errno == EINTR) continue;
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                    ssl_want_write = true;
                    break;
                }
                if (!received_peer_close) {
                    fatal_error = true;
                    fatal_msg = "WebSocket socket write error";
                }
                pending_write.clear();
                client_close_sent = true;
                break;
            }
        }

        if (fatal_error && (pending_write.empty() || client_close_sent)) {
            break;
        }
        if (received_peer_close && client_close_sent && pending_write.empty()) {
            break;
        }

        // Read available inbound data without blocking
        bool transport_read_err = false;
        std::string transport_err_msg;
        if (!received_peer_close && !fatal_error && !peer_eof) {
            while (frame_buf.size() < kMaxMessageBytes + 128) {
                uint8_t buf[8192];
                if (tls_transport) {
                    const WsTlsIoResult io = read_app_tls(buf, sizeof(buf));
                    const int n = io.count;
                    if (io.failed) {
                        tls_fatal_error = true;
                        transport_read_err = true;
                        transport_err_msg = "WebSocket TLS read error";
                        break;
                    }
                    if (n > 0) {
                        frame_buf.insert(frame_buf.end(), buf, buf + n);
                        if (ssl_api.SSL_pending_fn && ssl_api.SSL_pending_fn(app_ssl) > 0) continue;
                        break;
                    }
                    const int serr = io.ssl_error;
                    if (serr == 2) break; // WANT_READ
                    if (serr == 3) {
                        ssl_want_write = (m_secure && proxy_ssl)
                            ? (tls_bridge.poll_events & POLLOUT) != 0
                            : true;
                        break;
                    }
                    if (serr == 6) {
                        peer_eof = true;
                        break;
                    }
                    tls_fatal_error = true;
                    transport_read_err = true;
                    transport_err_msg = "WebSocket TLS read error";
                    break;
                } else {
                    ssize_t n = ::recv(sock, buf, sizeof(buf), 0);
                    if (n > 0) {
                        frame_buf.insert(frame_buf.end(), buf, buf + n);
                        continue;
                    }
                    if (n == 0) {
                        peer_eof = true;
                        break;
                    }
                    if (errno == EINTR) continue;
                    if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                    transport_read_err = true;
                    transport_err_msg = "WebSocket socket read error";
                    break;
                }
            }
        }

        // Parse complete RFC 6455 frames from frame_buf
        size_t consumed = 0;
        while (!fatal_error && !received_peer_close && frame_buf.size() - consumed >= 2) {
            const uint8_t b0 = frame_buf[consumed];
            const uint8_t b1 = frame_buf[consumed + 1];

            const bool fin = (b0 & 0x80u) != 0;
            const bool rsv1 = (b0 & 0x40u) != 0;
            const uint8_t rsv23 = b0 & 0x30u;
            const uint8_t opcode = b0 & 0x0Fu;
            const bool masked = (b1 & 0x80u) != 0;
            uint64_t payload_len = b1 & 0x7Fu;
            size_t header_len = 2;

            if (rsv23 != 0 || (rsv1 && !pmd_cfg.enabled)) {
                trigger_protocol_fail(1002, "Unexpected reserved WebSocket frame bits");
                break;
            }
            if (rsv1 && (opcode >= 0x08u || opcode == 0x00u)) {
                // RFC 7692 §6: RSV1 MUST NOT be set on control or continuation frames.
                trigger_protocol_fail(1002, "Invalid RSV1 bit on WebSocket control or continuation frame");
                break;
            }
            if (masked) {
                // RFC 6455 §5.1: Server MUST NOT mask frames sent to client.
                trigger_protocol_fail(1002, "Server sent masked WebSocket frame");
                break;
            }

            if (payload_len == 126) {
                if (frame_buf.size() - consumed < 4) break;
                payload_len = (static_cast<uint64_t>(frame_buf[consumed + 2]) << 8) |
                              static_cast<uint64_t>(frame_buf[consumed + 3]);
                header_len = 4;
            } else if (payload_len == 127) {
                if (frame_buf.size() - consumed < 10) break;
                if ((frame_buf[consumed + 2] & 0x80u) != 0) {
                    trigger_protocol_fail(1002, "Invalid 64-bit WebSocket payload length");
                    break;
                }
                payload_len = 0;
                for (int i = 0; i < 8; ++i) {
                    payload_len = (payload_len << 8) | frame_buf[consumed + 2 + i];
                }
                header_len = 10;
            }

            if (opcode >= 0x08u) {
                if (!fin || payload_len > 125) {
                    trigger_protocol_fail(1002, "Invalid WebSocket control frame");
                    break;
                }
            }
            if (payload_len > kMaxMessageBytes) {
                trigger_protocol_fail(1009, "WebSocket message exceeded size limit");
                break;
            }

            const size_t total_frame_len = header_len + static_cast<size_t>(payload_len);
            if (frame_buf.size() - consumed < total_frame_len) break;

            const uint8_t* payload_ptr = frame_buf.data() + consumed + header_len;
            const size_t plen = static_cast<size_t>(payload_len);
            consumed += total_frame_len;

            if (opcode == 0x08u) { // Close
                if (plen == 1) {
                    trigger_protocol_fail(1002, "Invalid 1-byte close frame");
                    break;
                }
                int code = 1005;
                std::string reason;
                if (plen >= 2) {
                    code = (static_cast<int>(payload_ptr[0]) << 8) | static_cast<int>(payload_ptr[1]);
                    if (!is_valid_close_code(code)) {
                        trigger_protocol_fail(1002, "Invalid WebSocket close status code");
                        break;
                    }
                    reason.assign(reinterpret_cast<const char*>(payload_ptr + 2), plen - 2);
                    if (!is_valid_utf8(reason)) {
                        trigger_protocol_fail(1007, "Close reason is not valid UTF-8");
                        break;
                    }
                }
                received_peer_close = true;
                peer_close_code = code;
                peer_close_reason = std::move(reason);
                m_ready_state.store(WebSocketReadyState::Closing, std::memory_order_release);
                if (!client_close_queued) {
                    queue_client_close(code == 1005 ? 1000 : code, peer_close_reason);
                }
            } else if (opcode == 0x09u) { // Ping
                enqueue_frame(0x0Au, payload_ptr, plen, false, false);
            } else if (opcode == 0x0Au) { // Pong
                // Ignore unsolicited/solicited Pong
            } else if (opcode >= 0x0Bu || (opcode >= 0x03u && opcode <= 0x07u)) {
                trigger_protocol_fail(1002, "Unsupported WebSocket frame opcode");
                break;
            } else if (opcode == 0x01u || opcode == 0x02u) {
                if (frag_active) {
                    trigger_protocol_fail(1002, "Received new data frame before previous fragmented message ended");
                    break;
                }
                if (fin) {
                    if (!deliver_data_message(opcode, rsv1, payload_ptr, plen)) {
                        break;
                    }
                } else {
                    frag_active = true;
                    frag_compressed = rsv1;
                    frag_opcode = opcode;
                    frag_buf.assign(payload_ptr, payload_ptr + plen);
                }
            } else if (opcode == 0x00u) { // Continuation
                if (!frag_active) {
                    trigger_protocol_fail(1002, "Unexpected WebSocket continuation frame");
                    break;
                }
                if (frag_buf.size() + plen > kMaxMessageBytes) {
                    trigger_protocol_fail(1009, "Fragmented WebSocket message exceeded size limit");
                    break;
                }
                frag_buf.insert(frag_buf.end(), payload_ptr, payload_ptr + plen);
                if (fin) {
                    if (!deliver_data_message(frag_opcode, frag_compressed, frag_buf.data(), frag_buf.size())) {
                        break;
                    }
                    frag_active = false;
                    frag_compressed = false;
                    frag_buf.clear();
                }
            }
        }
        if (consumed > 0) {
            frame_buf.erase(frame_buf.begin(), frame_buf.begin() + static_cast<ptrdiff_t>(consumed));
        }

        if (!received_peer_close && transport_read_err && !fatal_error) {
            fatal_error = true;
            fatal_msg = std::move(transport_err_msg);
        }
        if (received_peer_close && transport_read_err) {
            // Peer closed the TLS/TCP stream immediately after sending its Close frame.
            peer_eof = true;
        }
        if (transport_read_err && fatal_error) break;

        // If we need to flush a freshly queued Pong / Close / Error-Close right now, loop once before polling.
        {
            std::lock_guard<std::mutex> lock(m_outbox_mutex);
            if (!m_outbox.empty() && !ssl_want_write) continue;
        }
        if (tls_transport && ssl_api.SSL_pending_fn && ssl_api.SSL_pending_fn(app_ssl) > 0 &&
            !received_peer_close && !fatal_error) {
            continue;
        }
        if (fatal_error && client_close_sent) break;
        if (received_peer_close && client_close_sent && pending_write.empty()) break;
        if (peer_eof && pending_write.empty()) break;

        if (has_close_deadline && std::chrono::steady_clock::now() >= close_deadline) {
            break;
        }

        int poll_timeout_ms = (m_event_sink && m_event_sink->owner_alive) ? 250 : -1;
        if (has_close_deadline) {
            auto rem_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                close_deadline - std::chrono::steady_clock::now()).count();
            int clamped = static_cast<int>(std::max<int64_t>(1, rem_ms));
            poll_timeout_ms = (poll_timeout_ms < 0) ? clamped : std::min(poll_timeout_ms, clamped);
        }

        struct pollfd pfds[2]{};
        nfds_t nfds = 1;
        pfds[0].fd = sock;
        pfds[0].events = (m_secure && proxy_ssl)
            ? tls_bridge.poll_events
            : ((!pending_write.empty() || ssl_want_write) ? (POLLIN | POLLOUT) : POLLIN);
        if (m_wake_fds[0] >= 0) {
            pfds[1].fd = m_wake_fds[0];
            pfds[1].events = POLLIN;
            nfds = 2;
        }
        int pr = ::poll(pfds, nfds, poll_timeout_ms);
        if (pr < 0 && errno != EINTR) break;
        if (m_event_sink && m_event_sink->owner_alive &&
            !m_event_sink->owner_alive->load(std::memory_order_acquire)) {
            m_stop_requested.store(true, std::memory_order_release);
            break;
        }
    }

    cleanup_transport();
    m_ready_state.store(WebSocketReadyState::Closed, std::memory_order_release);

    if (received_peer_close && !fatal_error) {
        dispatch_error_and_close_on_owner("", peer_close_code, peer_close_reason, true, false);
    } else if (fatal_error) {
        dispatch_error_and_close_on_owner(fatal_msg, fatal_close_code, "", false, true);
    } else {
        dispatch_error_and_close_on_owner("WebSocket closed abnormally", 1006, "", false, !m_close_initiated.load());
    }
}

// ---------------------------------------------------------------------------
// JavaScript constructor & instance bindings
//
// WebSockets IDL: `interface WebSocket : EventTarget`. The members live on the
// interface prototype object, not on the instance: the four constants, the six
// attributes as accessors, `send` and `close` as operations, and the four
// event-handler attributes; `addEventListener`, `removeEventListener` and
// `dispatchEvent` are inherited from `EventTarget`. An instance has no own
// property at all, and what the prototype's members read `this` for is the
// socket in the instance's `WebSocketExotic`.
// ---------------------------------------------------------------------------

namespace {

/// The socket behind a script object. The object keeps the socket alive for as
/// long as script can reach it; the socket's GC root (JsOwnerState) keeps the
/// object alive while the connection is open, so neither is collected early.
class WebSocketExotic final : public JsExotic {
public:
    explicit WebSocketExotic(std::shared_ptr<WebSocketObject> socket) : socket(std::move(socket)) {}
    std::shared_ptr<WebSocketObject> socket;
};

std::shared_ptr<WebSocketObject> socket_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    if (auto* exotic = dynamic_cast<WebSocketExotic*>(value.object_val->exotic.get())) return exotic->socket;
    return nullptr;
}

/// The receiver of a prototype member, as Web IDL's brand check wants it: a
/// TypeError for anything that is not a `WebSocket`.
std::shared_ptr<WebSocketObject> require_socket_this(const char* what) {
    std::shared_ptr<WebSocketObject> socket = socket_of(JsValue::current_this());
    if (!socket) {
        js_throw_type_error(std::string("Failed to execute '") + what +
                            "' on 'WebSocket': Illegal invocation: the receiver is not a valid instance of WebSocket");
    }
    return socket;
}

// The prototype of the realm a socket is created in, so that
// `WebSocketObject::create_js_instance` answers with the object the realm's
// constructor holds. The constructor's own `prototype` property roots it. The
// key is the realm's id, which is never given out twice: an address (of the
// realm's intrinsics, as the Fetch registry is keyed) can be that of a realm
// that has ended, and a stale entry would then hand out a freed prototype.
// An entry is never erased; what it points at may be collected with its realm,
// and nothing looks it up again.
std::mutex& ws_protos_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::unordered_map<uint64_t, JsObject*>& ws_protos_map() {
    static std::unordered_map<uint64_t, JsObject*> map;
    return map;
}

void register_ws_proto(JsObject* proto) {
    const uint64_t realm_id = dom::current_realm().id;
    std::lock_guard<std::mutex> lock(ws_protos_mutex());
    ws_protos_map()[realm_id] = proto;
}

JsObject* current_ws_proto() {
    const uint64_t realm_id = dom::current_realm().id;
    {
        std::lock_guard<std::mutex> lock(ws_protos_mutex());
        auto it = ws_protos_map().find(realm_id);
        if (it != ws_protos_map().end()) return it->second;
    }
    // A realm that never installed the global still gets a prototype: the
    // constructor that owns it is made here and kept alive by the
    // prototype's `constructor`.
    WebSocketObject::create_constructor(nullptr, nullptr);
    std::lock_guard<std::mutex> lock(ws_protos_mutex());
    auto it = ws_protos_map().find(realm_id);
    return it != ws_protos_map().end() ? it->second : nullptr;
}

// An operation and an attribute of an interface prototype object, with the
// attributes Web IDL gives them: { [[Writable]]: true, [[Enumerable]]: true,
// [[Configurable]]: true } for the first, { [[Enumerable]]: true,
// [[Configurable]]: true } for the second. The DOM's own helpers do it.
//
// The functions are made the way the DOM's interface methods are: a native
// with no heap cell of its own, and the mark that says it is not a constructor
// on the payload (`js_is_constructor` reads it there first). `js_make_method`
// would give each one a cell, and a cell is one more object for the collector
// to carry in *every* realm the engine makes: a full `make test` leaves the
// cells of every realm its suites made standing, and
// `automatic_gc_reclaims_churn_without_calling_gc` measures that heap (Phase
// 756, finding 756).
void define_ws_operation(JsObject* proto, const char* name, int length, JsValue::NativeFn fn) {
    JsValue method = js_make_native(name, length, std::move(fn));
    method.mark_not_constructor();
    dom::define_method_value(proto, name, std::move(method));
}

void define_ws_getter(JsObject* proto, const char* name, JsValue::NativeFn getter) {
    const std::string fn_name = std::string("get ") + name;
    JsValue fn = js_make_native(fn_name.c_str(), 0, std::move(getter));
    fn.mark_not_constructor();
    dom::define_accessor_value(proto, name, fn, JsValue::make_undefined());
}

void define_ws_accessor(JsObject* proto, const char* name, JsValue::NativeFn getter, JsValue::NativeFn setter) {
    const std::string getter_name = std::string("get ") + name;
    const std::string setter_name = std::string("set ") + name;
    JsValue getter_fn = js_make_native(getter_name.c_str(), 0, std::move(getter));
    JsValue setter_fn = js_make_native(setter_name.c_str(), 1, std::move(setter));
    getter_fn.mark_not_constructor();
    setter_fn.mark_not_constructor();
    dom::define_accessor_value(proto, name, getter_fn, setter_fn);
}

// A constant: { [[Writable]]: false, [[Enumerable]]: true, [[Configurable]]: false }.
void define_ws_constant(JsObject* object, const char* name, double value) {
    auto& entry = object->properties.entry(name);
    entry.second = JsValue::make_number(value);
    entry.setter.reset();
    entry.flags = PropertyMap::Enumerable;
}

/// `onopen`, `onmessage`, `onerror`, `onclose`: the event handler of `type`
/// for the receiver, kept where every other EventTarget's is.
void define_ws_event_handler(JsObject* proto, const char* name, const char* type) {
    const std::string member = name;
    const std::string event_type = type;
    define_ws_accessor(
        proto, name,
        [member, event_type](const std::vector<JsValue>&) {
            require_socket_this(member.c_str());
            return dom::get_event_handler(dom::current_realm(), JsValue::current_this(), event_type);
        },
        [member, event_type](const std::vector<JsValue>& args) {
            require_socket_this(member.c_str());
            dom::set_event_handler(dom::current_realm(), JsValue::current_this(), event_type,
                                   args.empty() ? JsValue::make_undefined() : args[0]);
            return JsValue::make_undefined();
        });
}

/// Fills `WebSocket.prototype`, built once per realm. `ctor` is its
/// `constructor`; it is taken by reference because the value must be copied
/// only after the constructor has finished being built (see
/// `create_constructor`).
void make_ws_prototype(JsObject* cell, const JsValue& ctor) {
    if (!cell) return;

    // The interface prototype object of an interface that inherits another has
    // that one's prototype as its own (Web IDL §3.7.4).
    if (dom::find_interface("EventTarget")) {
        if (JsObject* event_target = dom::current_realm().proto("EventTarget")) cell->prototype = event_target;
    }

    // `constructor` first and `@@toStringTag` last, as Web IDL §3.7.4 has
    // it; what the interface declares follows in the order of the IDL, which
    // is the order `Object.getOwnPropertyNames` answers with.
    auto& constructor = cell->properties.entry("constructor");
    constructor.second = ctor;
    constructor.setter.reset();
    constructor.flags = PropertyMap::Hidden;

    define_ws_operation(cell, "close", 0, [](const std::vector<JsValue>& cargs) {
        std::shared_ptr<WebSocketObject> ws = require_socket_this("close");
        int code = 1005;
        std::string reason;
        if (!cargs.empty() && !cargs[0].is_undefined()) {
            double num = cargs[0].to_number();
            if (!std::isfinite(num)) {
                dom::throw_dom(dom::current_realm(), "InvalidAccessError",
                               "Failed to execute 'close' on 'WebSocket': The close code is not a valid integer.");
            }
            int32_t truncated = static_cast<int32_t>(std::trunc(num));
            uint16_t ucode = static_cast<uint16_t>(truncated & 0xFFFF);
            if (ucode != 1000 && (ucode < 3000 || ucode > 4999)) {
                dom::throw_dom(dom::current_realm(), "InvalidAccessError",
                               "Failed to execute 'close' on 'WebSocket': The code must be either 1000, or between 3000 and 4999.");
            }
            code = static_cast<int>(ucode);
        }
        if (cargs.size() >= 2 && !cargs[1].is_undefined()) {
            reason = cargs[1].to_string();
            if (reason.size() > 123) {
                dom::throw_dom(dom::current_realm(), "SyntaxError",
                               "Failed to execute 'close' on 'WebSocket': The close reason must not be greater than 123 UTF-8 bytes.");
            }
            if (code == 1005) code = 1000;
        }
        ws->close(code, reason);
        return JsValue::make_undefined();
    });

    define_ws_operation(cell, "send", 1, [](const std::vector<JsValue>& sargs) {
        std::shared_ptr<WebSocketObject> ws = require_socket_this("send");
        if (sargs.empty()) {
            js_throw_type_error("Failed to execute 'send' on 'WebSocket': 1 argument required, but only 0 present.");
        }
        if (ws->js_ready_state() == WebSocketReadyState::Connecting ||
            ws->ready_state() == WebSocketReadyState::Connecting) {
            dom::throw_dom(dom::current_realm(), "InvalidStateError",
                           "Failed to execute 'send' on 'WebSocket': Still in CONNECTING state.");
        }
        const JsValue& arg = sargs[0];
        if (is_buffer_source(arg)) {
            std::string raw;
            if (!typed_array_bytes(arg, raw)) {
                js_throw_type_error(
                    "Failed to execute 'send' on 'WebSocket': Cannot send a detached or out-of-bounds buffer.");
            }
            if (ws->ready_state() == WebSocketReadyState::Open) {
                ws->send_binary(reinterpret_cast<const uint8_t*>(raw.data()), raw.size());
            }
            return JsValue::make_undefined();
        }
        std::string blob_raw;
        if (dom::blob_bytes(arg, blob_raw)) {
            if (ws->ready_state() == WebSocketReadyState::Open) {
                ws->send_binary(reinterpret_cast<const uint8_t*>(blob_raw.data()), blob_raw.size());
            }
            return JsValue::make_undefined();
        }
        std::string text = arg.to_string();
        if (ws->ready_state() == WebSocketReadyState::Open) {
            ws->send(text);
        }
        return JsValue::make_undefined();
    });

    define_ws_getter(cell, "readyState", [](const std::vector<JsValue>&) {
        return JsValue::make_number(static_cast<int>(require_socket_this("readyState")->js_ready_state()));
    });
    define_ws_getter(cell, "bufferedAmount", [](const std::vector<JsValue>&) {
        return JsValue::make_number(static_cast<double>(require_socket_this("bufferedAmount")->buffered_amount()));
    });
    define_ws_getter(cell, "url", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_socket_this("url")->url());
    });
    define_ws_getter(cell, "extensions", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_socket_this("extensions")->js_extensions());
    });
    define_ws_getter(cell, "protocol", [](const std::vector<JsValue>&) {
        return JsValue::make_string(require_socket_this("protocol")->js_protocol());
    });

    define_ws_event_handler(cell, "onopen", "open");
    define_ws_event_handler(cell, "onerror", "error");
    define_ws_event_handler(cell, "onclose", "close");
    define_ws_event_handler(cell, "onmessage", "message");

    define_ws_accessor(
        cell, "binaryType",
        [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_socket_this("binaryType")->binary_type());
        },
        [](const std::vector<JsValue>& args) {
            std::shared_ptr<WebSocketObject> ws = require_socket_this("binaryType");
            if (!args.empty()) ws->set_binary_type(args[0].to_string());
            return JsValue::make_undefined();
        });

    define_ws_constant(cell, "CONNECTING", 0);
    define_ws_constant(cell, "OPEN", 1);
    define_ws_constant(cell, "CLOSING", 2);
    define_ws_constant(cell, "CLOSED", 3);

    auto& tag = cell->properties.entry("@@\x01toStringTag");
    tag.second = JsValue::make_string("WebSocket");
    tag.setter.reset();
    tag.flags = PropertyMap::Configurable;
}

JsValue attach_ws_js_instance(const std::shared_ptr<WebSocketObject>& ws, JsObject* proto) {
    JsValue inst = JsValue::make_object(Heap::default_heap().allocate_object());
    if (!inst.object_val) return inst;
    inst.object_val->exotic = std::make_shared<WebSocketExotic>(ws);
    inst.object_val->prototype = proto;
    return inst;
}

} // namespace

JsValue WebSocketObject::create_js_instance(std::string_view url,
                                            std::string_view protocols,
                                            const WebSocketContext& context,
                                            const std::shared_ptr<WebSocketEventSink>& event_sink) {
    auto ws = std::make_shared<WebSocketObject>(std::string(url), std::string(protocols), context, event_sink);
    if (!ws->m_request_valid) {
        dom::throw_dom(dom::current_realm(), ws->m_validation_dom_error.c_str(), ws->m_validation_error);
    }
    JsValue inst = attach_ws_js_instance(ws, current_ws_proto());
    ws->m_owner_js->inst = inst;
    ws->m_owner_js->realm_id = dom::current_realm().id;
    ws->connect();
    return inst;
}

JsValue WebSocketObject::create_constructor(std::function<WebSocketContext()> context_fn,
                                            std::shared_ptr<WebSocketEventSink> event_sink) {
    JsValue ctor = js_make_native(
        "WebSocket", 1,
        [context_fn = std::move(context_fn), event_sink = std::move(event_sink)](const std::vector<JsValue>& args) {
            if (!JsValue::current_is_construct()) {
                // The wording every interface constructor of this engine uses.
                js_throw_type_error("Class constructor WebSocket cannot be invoked without 'new'");
            }
            if (args.empty()) {
                js_throw_type_error("Failed to construct 'WebSocket': 1 argument required, but only 0 present.");
            }
            std::string url = args[0].to_string();
            std::vector<std::string> protocols;
            if (args.size() >= 2 && !args[1].is_undefined()) {
                std::string proto_err;
                if (!parse_js_protocols_arg(args[1], protocols, proto_err)) {
                    dom::throw_dom(dom::current_realm(), "SyntaxError",
                                   "Failed to construct 'WebSocket': " + proto_err);
                }
            }

            WebSocketContext ctx = context_fn ? context_fn() : WebSocketContext{};
            if (auto doc = dom::current_realm().document; doc && !doc->csp().empty()) {
                const std::string base = !ctx.base_url.empty() ? ctx.base_url : doc->url();
                const std::string resolved = ResourceLoader::resolve_url(base, url);
                std::string target_url = resolved.empty() ? url : resolved;
                if (doc->csp().upgrades_insecure_requests()) {
                    const std::string upgraded = doc->csp().upgrade_insecure_url(target_url);
                    if (upgraded != target_url) {
                        target_url = upgraded;
                        url = upgraded;
                    }
                }
                std::vector<CspViolation> violations;
                const bool allowed = doc->csp().allows_url("connect-src", target_url, doc->url(), {}, &violations);
                if (!violations.empty()) {
                    dom::Realm& r = dom::current_realm();
                    JsValue doc_target = dom::wrap(r, doc);
                    if (doc_target.is_object()) {
                        for (const auto& v : violations) {
                            JsValue ev = dom::make_event(
                                r, "Event", "securitypolicyviolation",
                                /*bubbles=*/true, /*cancelable=*/false, {});
                            ev.define_property("documentURI", JsValue::make_string(v.document_uri), PropertyMap::Enumerable);
                            ev.define_property("blockedURI", JsValue::make_string(v.blocked_uri), PropertyMap::Enumerable);
                            ev.define_property("violatedDirective", JsValue::make_string(v.violated_directive), PropertyMap::Enumerable);
                            ev.define_property("effectiveDirective", JsValue::make_string(v.effective_directive), PropertyMap::Enumerable);
                            ev.define_property("originalPolicy", JsValue::make_string(v.original_policy), PropertyMap::Enumerable);
                            ev.define_property("disposition", JsValue::make_string(v.disposition), PropertyMap::Enumerable);
                            dom::dispatch(r, doc_target, ev, /*trusted=*/true);
                        }
                    }
                }
                if (!allowed) {
                    dom::throw_dom(dom::current_realm(), "SecurityError",
                                   "Failed to construct 'WebSocket': Refused to connect to '" + target_url +
                                       "' because it violates the Content-Security-Policy directive 'connect-src'.");
                }
            }
            auto ws = std::make_shared<WebSocketObject>(std::move(url), std::move(protocols), ctx, event_sink);
            if (!ws->m_request_valid) {
                dom::throw_dom(dom::current_realm(), ws->m_validation_dom_error.c_str(),
                               "Failed to construct 'WebSocket': " + ws->m_validation_error);
            }
            JsValue inst = attach_ws_js_instance(ws, current_ws_proto());
            ws->m_owner_js->inst = inst;
            ws->m_owner_js->realm_id = dom::current_realm().id;
            ws->connect();
            return inst;
        });

    // The order here is the order of the Fetch interface constructors, and it
    // is forced: `set_payload_captured` replaces the function's payload when
    // the payload is shared, and a copy made before it — the prototype's
    // `constructor` — would be a different function from the constructor
    // (`WebSocket.prototype.constructor === WebSocket` was false, Phase 756).
    JsValue proto = JsValue::make_object();
    ctor.set_payload_captured({proto});
    // The constructor's own properties stay in the table a native function
    // keeps them in until something asks for a cell, for the reason given
    // beside `define_ws_operation`. Web IDL §3.6.1: `prototype` is
    // { [[Writable]]: false, [[Enumerable]]: false, [[Configurable]]: false },
    // and a constant is { [[Enumerable]]: true }.
    ctor.define_property("prototype", proto, 0);
    ctor.define_property("CONNECTING", JsValue::make_number(0), PropertyMap::Enumerable);
    ctor.define_property("OPEN", JsValue::make_number(1), PropertyMap::Enumerable);
    ctor.define_property("CLOSING", JsValue::make_number(2), PropertyMap::Enumerable);
    ctor.define_property("CLOSED", JsValue::make_number(3), PropertyMap::Enumerable);
    register_ws_proto(proto.object_val);
    make_ws_prototype(proto.object_val, ctor);
    return ctor;
}

// ---------------------------------------------------------------------------
// Loopback server helper (for in-process tests)
// ---------------------------------------------------------------------------

WebSocketObject::LoopbackServer::~LoopbackServer() {
    running = false;
    if (listen_fd >= 0) {
        ::shutdown(listen_fd, SHUT_RDWR);
        ::close(listen_fd);
        listen_fd = -1;
    }
    if (thread.joinable()) thread.join();
}

std::shared_ptr<WebSocketObject::LoopbackServer> WebSocketObject::start_loopback_server(
    std::function<void(int client_fd)> on_client) {
    auto server = std::make_shared<LoopbackServer>();
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return nullptr;

    int opt = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;

    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || ::listen(fd, 8) != 0) {
        ::close(fd);
        return nullptr;
    }

    socklen_t len = sizeof(addr);
    ::getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len);
    server->port = ntohs(addr.sin_port);
    server->listen_fd = fd;

    server->thread = std::thread([server, on_client = std::move(on_client)]() {
        while (server->running.load()) {
            sockaddr_in caddr{};
            socklen_t clen = sizeof(caddr);
            int client_fd = ::accept(server->listen_fd, reinterpret_cast<sockaddr*>(&caddr), &clen);
            if (client_fd < 0) break;
            on_client(client_fd);
        }
    });

    return server;
}

} // namespace litebird
