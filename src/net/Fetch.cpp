#include "litebird/net/Fetch.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Json.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Streams.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/net/AbortController.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <cctype>
#include <mutex>
#include <optional>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace litebird {

namespace {

std::string to_lower_str(std::string_view s) {
    std::string res(s);
    for (char& c : res) {
        const auto u = static_cast<unsigned char>(c);
        if (u >= 'A' && u <= 'Z') c = static_cast<char>(u + ('a' - 'A'));
    }
    return res;
}

std::string trim_fetch_ows(std::string_view sv) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t')) sv.remove_suffix(1);
    return std::string(sv);
}

std::string normalize_header_value(std::string_view sv) {
    while (!sv.empty() &&
           (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n')) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() &&
           (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n')) {
        sv.remove_suffix(1);
    }
    return std::string(sv);
}

bool is_http_token_char(unsigned char c) {
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
    switch (c) {
        case '!': case '#': case '$': case '%': case '&': case '\'': case '*':
        case '+': case '-': case '.': case '^': case '_': case '`': case '|': case '~':
            return true;
        default:
            return false;
    }
}

bool is_valid_http_token(std::string_view s) {
    if (s.empty()) return false;
    for (char ch : s) {
        if (!is_http_token_char(static_cast<unsigned char>(ch))) return false;
    }
    return true;
}

// Fetch §2.2 "header value": a byte sequence with no NUL, LF or CR in it (the
// observable part of the rule -- a form feed inside a value survives, which
// tests/wpt's headers-normalize.any.js asks for by name). The check is made on
// the *normalised* value, because normalising strips the leading and trailing
// HTTP whitespace first: that is why appending "\rtrace" is not an invalid
// value but a value that normalises to "trace", and then a forbidden method.
bool is_valid_header_value(std::string_view s) {
    for (char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c == 0x00 || c == '\r' || c == '\n') return false;
    }
    return true;
}

bool is_forbidden_fetch_method(std::string_view method) {
    const std::string lower = to_lower_str(method);
    return lower == "connect" || lower == "trace" || lower == "track";
}

std::string normalize_fetch_method(std::string method) {
    const std::string lower = to_lower_str(method);
    if (lower == "delete") return "DELETE";
    if (lower == "get") return "GET";
    if (lower == "head") return "HEAD";
    if (lower == "options") return "OPTIONS";
    if (lower == "post") return "POST";
    if (lower == "put") return "PUT";
    return method;
}

bool is_no_cors_safelisted_method(std::string_view method) {
    return method == "GET" || method == "HEAD" || method == "POST";
}

bool contains_forbidden_method_token(std::string_view value) {
    std::string_view rem = value;
    while (!rem.empty()) {
        const size_t comma = rem.find(',');
        const std::string tok = trim_fetch_ows(comma == std::string_view::npos ? rem : rem.substr(0, comma));
        if (is_forbidden_fetch_method(tok)) return true;
        if (comma == std::string_view::npos) break;
        rem.remove_prefix(comma + 1);
    }
    return false;
}

// Per-realm prototype registry (non-owning pointers rooted by each realm's
// constructor.prototype in the global environment).
struct FetchRealmProtos {
    JsObject* headers_proto{nullptr};
    JsObject* headers_iterator_proto{nullptr};
    JsObject* response_proto{nullptr};
    JsObject* request_proto{nullptr};
};

std::mutex& fetch_protos_mutex() {
    static std::mutex mu;
    return mu;
}

std::unordered_map<const JsIntrinsics*, FetchRealmProtos>& fetch_protos_map() {
    static std::unordered_map<const JsIntrinsics*, FetchRealmProtos> map;
    return map;
}

FetchRealmProtos current_fetch_protos() {
    const JsIntrinsics* intr = &JsIntrinsics::get();
    std::lock_guard<std::mutex> lock(fetch_protos_mutex());
    auto it = fetch_protos_map().find(intr);
    return it != fetch_protos_map().end() ? it->second : FetchRealmProtos{};
}

void register_fetch_proto(JsObject* FetchRealmProtos::* member, JsObject* proto) {
    const JsIntrinsics* intr = &JsIntrinsics::get();
    std::lock_guard<std::mutex> lock(fetch_protos_mutex());
    fetch_protos_map()[intr].*member = proto;
}

void set_to_string_tag(JsValue& proto, const char* tag) {
    if (!proto.object_val) return;
    auto& slot = proto.object_val->properties.entry("@@toStringTag");
    slot.second = JsValue::make_string(tag);
    slot.flags = PropertyMap::Configurable;
}

void define_proto_getter(JsObject* proto, const char* name, JsValue::NativeFn getter) {
    const std::string gname = std::string("get ") + name;
    JsValue fn = js_make_native(gname.c_str(), 0, std::move(getter));
    if (JsObject* cell = fn.function_cell()) cell->not_constructor = true;
    JsValue::make_object(proto).define_accessor(
        name, std::move(fn), JsValue::make_undefined(),
        PropertyMap::Configurable | PropertyMap::Enumerable
    );
}

JsValue make_type_error_value(const std::string& msg) {
    return js_make_error(JsErrorKind::TypeError, msg);
}

JsValue make_syntax_error_value(const std::string& msg) {
    return js_make_error(JsErrorKind::SyntaxError, msg);
}

class HeadersExotic final : public JsExotic {
public:
    explicit HeadersExotic(std::shared_ptr<HeadersObject> h) : headers(std::move(h)) {}
    std::shared_ptr<HeadersObject> headers;
};

class RequestExotic final : public JsExotic {
public:
    explicit RequestExotic(std::shared_ptr<RequestObject> r) : request(std::move(r)) {}
    void trace(Heap& heap) override {
        if (!request) return;
        heap.mark_value(request->headers_js);
        heap.mark_value(request->signal_js);
        heap.mark_value(request->body->stream);
    }
    std::shared_ptr<RequestObject> request;
};

class ResponseExotic final : public JsExotic {
public:
    explicit ResponseExotic(std::shared_ptr<ResponseObject> r) : response(std::move(r)) {}
    void trace(Heap& heap) override { heap.mark_value(response->body->stream); }
    std::shared_ptr<ResponseObject> response;
};

// The values a walk over a list holds while script runs beside it (the same
// shape DomElementBindings' conversion uses): the addresses are taken when the
// collector asks, so a vector that grew is rooted as it stands then.
struct WalkRoots {
    WalkRoots(std::initializer_list<const JsValue*> values) {
        for (const JsValue* value : values) this->values.push_back(const_cast<JsValue*>(value));
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            for (JsValue* value : this->values) roots.push_back(value);
        });
    }
    ~WalkRoots() { Heap::default_heap().remove_root_provider(this); }
    WalkRoots(const WalkRoots&) = delete;
    WalkRoots& operator=(const WalkRoots&) = delete;
    std::vector<JsValue*> values;
};

bool is_abort_signal_js(const JsValue& val) {
    if (!val.is_object()) return false;
    bool aborted = false;
    if (dom::on_abort(val, nullptr, aborted)) return true;
    return val.has_own_property("__get_aborted__") &&
           val.has_own_property("throwIfAborted") &&
           val.get_property("addEventListener").is_callable();
}

void link_legacy_abort_signal(const std::shared_ptr<AbortSignal>& dst, const JsValue& src_signal_js) {
    if (!dst || !src_signal_js.is_object()) return;
    if (src_signal_js.get_property("aborted").is_truthy()) {
        dst->signal_abort(src_signal_js.get_property("reason"));
        return;
    }
    JsValue add_el = src_signal_js.get_property("addEventListener");
    if (!add_el.is_callable()) return;
    std::weak_ptr<AbortSignal> weak_dst = dst;
    JsValue cb = JsValue::make_native_function([weak_dst](const std::vector<JsValue>&) {
        auto locked = weak_dst.lock();
        if (!locked) return JsValue::make_undefined();
        const auto& caps = JsValue::current_captured();
        JsValue reason = (!caps.empty() && caps[0].is_object())
            ? caps[0].get_property("reason")
            : JsValue::make_undefined();
        locked->signal_abort(reason);
        return JsValue::make_undefined();
    });
    cb.set_payload_captured({src_signal_js});
    add_el.call_with_this(src_signal_js, {JsValue::make_string("abort"), cb});
}

void create_dependent_signal(RequestObject& req, const JsValue& source_signal) {
    // Prefer the DOM realm's AbortSignal.any() so `req.signal instanceof AbortSignal`
    // is true and abort propagation follows the DOM standard.
    bool src_is_dom = false;
    if (source_signal.is_object()) {
        bool dummy = false;
        src_is_dom = dom::on_abort(source_signal, nullptr, dummy);
    }

    JsValue abort_sig_ctor = dom::current_realm().ctor("AbortSignal");
    JsValue any_fn = abort_sig_ctor.is_object_like()
        ? abort_sig_ctor.get_property("any")
        : JsValue::make_undefined();

    if (any_fn.is_callable() && (!source_signal.is_object() || src_is_dom)) {
        std::vector<JsValue> sources;
        if (src_is_dom) sources.push_back(source_signal);
        req.signal_js = any_fn.call_with_this(abort_sig_ctor, {JsValue::make_array(sources)});
        req.signal = nullptr;
        return;
    }

    // Fallback for document-less interpreters using legacy AbortSignal.
    req.signal = std::make_shared<AbortSignal>();
    if (source_signal.is_object()) {
        link_legacy_abort_signal(req.signal, source_signal);
    }
    req.signal_js = req.signal->to_js_value();
}

bool parse_url_with_optional_base(std::string_view raw, std::string_view base_str, Url& out) {
    if (!base_str.empty() && base_str != "about:blank") {
        Url base_url;
        if (Url::parse(base_str, nullptr, base_url)) {
            return Url::parse(raw, &base_url, out);
        }
    }
    return Url::parse(raw, nullptr, out);
}

bool is_valid_referrer_policy(std::string_view p) {
    return p.empty() ||
           p == "no-referrer" ||
           p == "no-referrer-when-downgrade" ||
           p == "same-origin" ||
           p == "origin" ||
           p == "strict-origin" ||
           p == "origin-when-cross-origin" ||
           p == "strict-origin-when-cross-origin" ||
           p == "unsafe-url";
}

bool is_url_search_params_js(const JsValue& val) {
    if (!val.is_object()) return false;
    JsValue tag = val.get_property("@@toStringTag");
    return tag.type == JsType::String && tag.to_string() == "URLSearchParams";
}

void extract_body_init(const JsValue& body_val, std::string& bytes_out, std::string& mime_out) {
    bytes_out.clear();
    mime_out.clear();

    // A stream has no bytes yet and no type: see set_body_stream.
    if (dom::is_readable_stream(body_val)) return;

    if (is_buffer_source(body_val)) {
        if (!typed_array_bytes(body_val, bytes_out)) {
            js_throw_type_error("Failed to read Request body: ArrayBufferView or ArrayBuffer is detached or out of bounds.");
        }
        return;
    }

    if (dom::blob_bytes(body_val, bytes_out)) {
        JsValue type_val = body_val.get_property("type");
        if (type_val.type == JsType::String) {
            mime_out = type_val.to_string();
        }
        return;
    }

    if (dom::is_form_data(body_val)) {
        if (!dom::form_data_body_init(body_val, bytes_out, mime_out)) {
            js_throw_type_error("Failed to read Request body: failed to serialize FormData.");
        }
        return;
    }

    if (is_url_search_params_js(body_val)) {
        bytes_out = js_to_string(body_val);
        mime_out = "application/x-www-form-urlencoded;charset=UTF-8";
        return;
    }

    bytes_out = js_to_string(body_val);
    mime_out = "text/plain;charset=UTF-8";
}

std::unordered_map<std::string, std::string> filter_response_headers_for_script(
    const ResourceResponse& resp,
    RequestMode mode,
    bool include_credentials
) {
    std::unordered_map<std::string, std::string> out;
    if (!resp.cross_origin || mode != RequestMode::Cors) {
        for (const auto& [k, v] : resp.headers) {
            const std::string lower = to_lower_str(k);
            if (lower == "set-cookie" || lower == "set-cookie2") continue;
            out[lower] = v;
        }
        return out;
    }

    static const std::unordered_set<std::string> kCorsSafelistedResponseHeaders = {
        "cache-control",
        "content-language",
        "content-length",
        "content-type",
        "expires",
        "last-modified",
        "pragma"
    };

    std::unordered_set<std::string> exposed;
    bool expose_wildcard = false;
    if (auto it = resp.headers.find("access-control-expose-headers"); it != resp.headers.end()) {
        std::string_view rem(it->second);
        while (!rem.empty()) {
            const auto comma = rem.find(',');
            const std::string token = to_lower_str(trim_fetch_ows(
                comma == std::string_view::npos ? rem : rem.substr(0, comma)
            ));
            if (!token.empty()) {
                if (token == "*" && !include_credentials) expose_wildcard = true;
                else exposed.insert(token);
            }
            if (comma == std::string_view::npos) break;
            rem.remove_prefix(comma + 1);
        }
    }

    for (const auto& [k, v] : resp.headers) {
        const std::string lower = to_lower_str(k);
        if (lower == "set-cookie" || lower == "set-cookie2") continue;
        if (expose_wildcard || kCorsSafelistedResponseHeaders.count(lower) > 0 || exposed.count(lower) > 0) {
            out[lower] = v;
        }
    }
    return out;
}

std::shared_ptr<RequestObject> require_request_this(const char* what) {
    auto req = RequestObject::from_js_value(JsValue::current_this());
    if (!req) {
        js_throw_type_error(std::string("Illegal invocation: ") + what + " requires a Request receiver.");
    }
    return req;
}

/// Gives `body` the stream a script passed as its body.
void set_body_stream(FetchBody& body, const JsValue& stream) {
    if (dom::readable_stream_disturbed(stream) || dom::readable_stream_locked(stream))
        js_throw_type_error("The body's ReadableStream is disturbed or locked.");
    body.stream = stream;
}

/// A status whose response has no body, whatever was sent.
bool is_null_body_status(int status) {
    return status == 101 || status == 103 || status == 204 || status == 205 || status == 304;
}

/// "Consume body": a promise for what `convert` makes of the bytes.
JsValue consume_body(const std::shared_ptr<FetchBody>& body, std::function<JsValue(const std::string&)> convert) {
    if (body->unusable()) return Promise::make_rejected(make_type_error_value("Body is unusable: Body has already been read."));
    auto data = std::make_shared<PromiseData>();
    const JsValue promise = Promise::create_promise_instance(data);
    const auto finish = [data, convert](const std::string& bytes) {
        JsValue result;
        JsValue thrown;
        if (js_capture_throw([&] { result = convert(bytes); }, thrown)) Promise::resolve(data, result);
        else Promise::reject(data, thrown);
    };
    if (body->stream.is_undefined()) {
        body->used = body->present;
        const std::string bytes = std::move(body->bytes);
        body->bytes.clear();
        finish(bytes);
        return promise;
    }
    dom::read_all_bytes(body->stream, js_roots({promise}),
                        [data, finish](bool failed, const std::string& bytes, const JsValue& reason) {
                            if (failed) Promise::reject(data, reason);
                            else finish(bytes);
                        });
    return promise;
}

struct BodyOwner {
    std::shared_ptr<FetchBody> body;
    std::shared_ptr<HeadersObject> headers;
};

/// Body's members on a prototype, for the interface whose objects `owner_of`
/// answers a body for (a null `body` is a wrong receiver).
void define_body_members(JsObject* proto, const char* iface, BodyOwner (*owner_of)(const JsValue&)) {
    const std::string wrong = std::string("Illegal invocation: receiver is not a ") + iface + ".";
    define_proto_getter(proto, "body", [owner_of, wrong](const std::vector<JsValue>&) {
        const BodyOwner owner = owner_of(JsValue::current_this());
        if (!owner.body) js_throw_type_error(wrong);
        return owner.body->stream_value();
    });
    define_proto_getter(proto, "bodyUsed", [owner_of, wrong](const std::vector<JsValue>&) {
        const BodyOwner owner = owner_of(JsValue::current_this());
        if (!owner.body) js_throw_type_error(wrong);
        return JsValue::make_boolean(owner.body->disturbed());
    });
    const auto define = [&](const char* name, JsValue (*convert)(const std::string&)) {
        js_define_method(proto, name, 0, [owner_of, wrong, convert](const std::vector<JsValue>&) {
            const BodyOwner owner = owner_of(JsValue::current_this());
            if (!owner.body) return Promise::make_rejected(make_type_error_value(wrong));
            return consume_body(owner.body, convert);
        });
    };
    define("text", [](const std::string& bytes) { return JsValue::make_string(bytes); });
    define("arrayBuffer", [](const std::string& bytes) { return array_buffer_from_bytes(bytes); });
    define("bytes", [](const std::string& bytes) { return typed_array_from_bytes(bytes); });
    define("json", [](const std::string& bytes) {
        try {
            return Json::parse(bytes);
        } catch (const std::exception& ex) {
            js_throw(make_syntax_error_value(ex.what()));
        }
    });
    // formData() reads the body back by its content type: the two types the
    // browser reads (`multipart/form-data` and
    // `application/x-www-form-urlencoded`), and a TypeError with the browser's
    // sentence for anything else or for a body that does not parse. A body
    // that is not there at all is worded differently, so it is passed on.
    js_define_method(proto, "formData", 0, [owner_of, wrong](const std::vector<JsValue>&) {
        const BodyOwner owner = owner_of(JsValue::current_this());
        if (!owner.body) return Promise::make_rejected(make_type_error_value(wrong));
        const std::string mime = owner.headers && owner.headers->has("content-type")
                                     ? owner.headers->get("content-type")
                                     : owner.body->mime_type;
        const bool present = owner.body->present;
        return consume_body(owner.body, [mime, present](const std::string& bytes) {
            JsValue form_data;
            std::string error;
            if (!dom::form_data_from_body(dom::current_realm(), mime, bytes, present, form_data, error)) {
                js_throw(make_type_error_value(error));
            }
            return form_data;
        });
    });
    js_define_method(proto, "blob", 0, [owner_of, wrong](const std::vector<JsValue>&) {
        const BodyOwner owner = owner_of(JsValue::current_this());
        if (!owner.body) return Promise::make_rejected(make_type_error_value(wrong));
        const std::string mime = to_lower_str(owner.headers && owner.headers->has("content-type")
                                                  ? owner.headers->get("content-type") : owner.body->mime_type);
        return consume_body(owner.body, [mime](const std::string& bytes) {
            return dom::make_blob(dom::current_realm(), bytes, mime);
        });
    });
}

} // namespace

// -------------------------------------------------------------
// FetchBody
// -------------------------------------------------------------

bool FetchBody::disturbed() const {
    return used || (!stream.is_undefined() && dom::readable_stream_disturbed(stream));
}

bool FetchBody::unusable() const {
    return disturbed() || (!stream.is_undefined() && dom::readable_stream_locked(stream));
}

JsValue FetchBody::stream_value() {
    if (!present) return JsValue::make_null();
    if (stream.is_undefined()) {
        stream = dom::make_byte_stream(dom::current_realm(), std::move(bytes));
        bytes.clear();
        // The bytes are gone already: a stream that was read to its end.
        if (used) dom::read_all_bytes(stream, nullptr, [](bool, const std::string&, const JsValue&) {});
    }
    return stream;
}

FetchBody FetchBody::clone() {
    FetchBody copy = *this;
    if (!stream.is_undefined()) std::tie(stream, copy.stream) = dom::tee_readable_stream(stream);
    return copy;
}

FetchBody FetchBody::take() {
    FetchBody taken = *this;
    if (!stream.is_undefined()) taken.stream = dom::proxy_readable_stream(stream);
    bytes.clear();
    used = present;
    return taken;
}

// -------------------------------------------------------------
// HeadersObject implementation
// -------------------------------------------------------------

bool HeadersObject::is_valid_header_name(std::string_view name) {
    return is_valid_http_token(name);
}

bool HeadersObject::is_forbidden_request_header(std::string_view name, std::string_view value) {
    const std::string lower = to_lower_str(name);
    if (lower.rfind("proxy-", 0) == 0 || lower.rfind("sec-", 0) == 0) return true;
    static const std::unordered_set<std::string> kForbidden = {
        "accept-charset",
        "available-dictionary",
        "dictionary-id",
        "accept-encoding",
        "access-control-request-headers",
        "access-control-request-method",
        "connection",
        "content-length",
        "cookie",
        "cookie2",
        "date",
        "dnt",
        "expect",
        "host",
        "keep-alive",
        "origin",
        "referer",
        "set-cookie",
        "set-cookie2",
        "te",
        "trailer",
        "transfer-encoding",
        "upgrade",
        "via"
    };
    if (kForbidden.count(lower) > 0) return true;
    if ((lower == "x-http-method" || lower == "x-http-method-override" || lower == "x-method-override") &&
        contains_forbidden_method_token(value)) {
        return true;
    }
    return false;
}

bool is_forbidden_response_header(std::string_view name) {
    // Fetch §2.2.2: the names a script may not write into a response's own
    // header list -- a page cannot set a cookie that way.
    const std::string lower = to_lower_str(name);
    return lower == "set-cookie" || lower == "set-cookie2";
}

bool HeadersObject::is_no_cors_safelisted_request_header(std::string_view name, std::string_view value) {
    const std::string lower = to_lower_str(name);
    if (value.size() > 128) return false;
    for (char ch : value) {
        const auto c = static_cast<unsigned char>(ch);
        if ((c < 0x20 && c != '\t') || c == 0x7F) return false;
    }
    if (lower == "accept" || lower == "accept-language" || lower == "content-language") {
        return true;
    }
    if (lower == "content-type") {
        const size_t semi = value.find(';');
        const std::string essence = to_lower_str(trim_fetch_ows(
            semi == std::string_view::npos ? value : value.substr(0, semi)
        ));
        return essence == "application/x-www-form-urlencoded" ||
               essence == "multipart/form-data" ||
               essence == "text/plain";
    }
    return false;
}

std::unordered_map<std::string, std::string> HeadersObject::to_map() const {
    std::unordered_map<std::string, std::string> combined;
    for (const auto& [name, value] : list) {
        auto it = combined.find(name);
        if (it == combined.end()) {
            combined.emplace(name, value);
        } else {
            it->second += ", " + value;
        }
    }
    return combined;
}

void HeadersObject::assign_from_map(const std::unordered_map<std::string, std::string>& entries) {
    list.clear();
    std::vector<std::string> names;
    names.reserve(entries.size());
    for (const auto& [name, _] : entries) names.push_back(name);
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) list.emplace_back(name, entries.at(name));
}

void HeadersObject::set(std::string name, std::string val) {
    const std::string key = to_lower_str(name);
    std::string norm = normalize_header_value(val);
    if (guard == HeadersGuard::Request && is_forbidden_request_header(key, norm)) return;
    if (guard == HeadersGuard::RequestNoCors && !is_no_cors_safelisted_request_header(key, norm)) return;
    if (guard == HeadersGuard::Response && is_forbidden_response_header(key)) return;
    remove(key);
    list.emplace_back(std::move(key), std::move(norm));
}

void HeadersObject::append(std::string name, std::string val) {
    const std::string key = to_lower_str(name);
    std::string norm = normalize_header_value(val);
    if (guard == HeadersGuard::Request && is_forbidden_request_header(key, norm)) return;
    if (guard == HeadersGuard::Response && is_forbidden_response_header(key)) return;
    if (guard == HeadersGuard::RequestNoCors) {
        const std::string combined = has(key) ? get(key) + ", " + norm : norm;
        if (!is_no_cors_safelisted_request_header(key, combined)) return;
    }
    list.emplace_back(std::move(key), std::move(norm));
}

bool HeadersObject::has(std::string_view name) const {
    const std::string key = to_lower_str(name);
    for (const auto& [entry_name, _] : list) {
        if (entry_name == key) return true;
    }
    return false;
}

std::string HeadersObject::get(std::string_view name) const {
    const std::string key = to_lower_str(name);
    std::string joined;
    for (const auto& [entry_name, value] : list) {
        if (entry_name != key) continue;
        if (!joined.empty()) joined += ", ";
        joined += value;
    }
    return joined;
}

std::vector<std::string> HeadersObject::get_set_cookie() const {
    std::vector<std::string> values;
    for (const auto& [name, value] : list) {
        if (name == "set-cookie") values.push_back(value);
    }
    return values;
}

void HeadersObject::remove(std::string_view name) {
    const std::string key = to_lower_str(name);
    if (guard == HeadersGuard::Request && is_forbidden_request_header(key)) return;
    if (guard == HeadersGuard::Response && is_forbidden_response_header(key)) return;
    if (guard == HeadersGuard::RequestNoCors &&
        key != "accept" && key != "accept-language" && key != "content-language" && key != "content-type") {
        return;
    }
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const auto& entry) { return entry.first == key; }),
               list.end());
}

std::vector<std::pair<std::string, std::string>> HeadersObject::sorted_combined() const {
    std::vector<std::pair<std::string, std::string>> pairs = list;
    std::stable_sort(pairs.begin(), pairs.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<std::pair<std::string, std::string>> combined;
    combined.reserve(pairs.size());
    for (const auto& entry : pairs) {
        if (entry.first == "set-cookie") {
            // The one name that is not combined: each cookie is its own pair.
            combined.push_back(entry);
        } else if (!combined.empty() && combined.back().first == entry.first) {
            combined.back().second += ", " + entry.second;
        } else {
            combined.push_back(entry);
        }
    }
    return combined;
}

// Web IDL's ByteString: every code unit must fit a byte, and the failure is the
// one V8 gives ("the character at index 7 has a value of 256"), because a test
// that reads a message should read the browser's.
std::string to_byte_string(const JsValue& value, const char* what) {
    (void)what;
    const JsString text = js_to_js_string(value);
    const Utf16View view(text);
    std::string bytes;
    bytes.reserve(view.size());
    for (std::size_t i = 0; i < view.size(); ++i) {
        const char16_t unit = view[i];
        if (unit > 0xFF) {
            js_throw_type_error(std::string("Cannot convert argument to a ByteString because the character at index ") +
                                std::to_string(i) + " has a value of " + std::to_string(unit) +
                                " which is greater than 255.");
        }
        bytes.push_back(static_cast<char>(unit));
    }
    return bytes;
}

// A header value is *bytes*; a JS string is UTF-16. The conversion is
// Latin-1 both ways -- one byte, one code unit -- so a value the page wrote as
// "newLine\u00a0" comes back with U+00A0 and not with a replacement character.
JsValue bytes_to_js_string(const std::string& bytes) {
    std::u16string units;
    units.reserve(bytes.size());
    for (char ch : bytes) units.push_back(static_cast<char16_t>(static_cast<unsigned char>(ch)));
    return JsValue::make_string(JsString::from_utf16(units));
}

// The header name of an argument: ByteString, then lowercase.
std::string header_name_argument(const JsValue& value, const char* method) {
    const std::string name = to_byte_string(value, method);
    if (!HeadersObject::is_valid_header_name(name)) {
        js_throw_type_error(std::string("Failed to execute '") + method + "' on 'Headers': Invalid header name.");
    }
    return name;
}

// The header value of an argument: ByteString, trimmed, then checked.
std::string header_value_argument(const JsValue& value, const char* method) {
    const std::string normalised = normalize_header_value(to_byte_string(value, method));
    if (!is_valid_header_value(normalised)) {
        js_throw_type_error(std::string("Failed to execute '") + method + "' on 'Headers': Invalid header value.");
    }
    return normalised;
}

// The entries of a `sequence<sequence<ByteString>>` initialiser.
void fill_headers_from_sequence(const JsValue& init, HeadersObject& target) {
    JsValue method, iterator, next, step, item;
    WalkRoots roots({&init, &method, &iterator, &next, &step, &item});
    if (!js_iterator_method(init, method)) {
        js_throw_type_error("Headers constructor: Argument 1 could not be converted to one of: "
                            "sequence<sequence<ByteString>>, record<ByteString, ByteString>.");
    }
    iterator = method.call_with_this(init, {});
    if (!iterator.is_object_like()) js_throw_type_error("Iterator result must be an object.");
    next = iterator.get_property("next");
    if (!next.is_callable()) js_throw_type_error("Iterator next must be callable.");
    for (;;) {
        step = next.call_with_this(iterator, {});
        if (!step.is_object_like()) js_throw_type_error("Iterator result must be an object.");
        if (step.get_property("done").is_truthy()) break;
        item = step.get_property("value");
        if (!item.is_object_like()) {
            js_throw_type_error("Headers constructor: expected name/value pair to be length 2, found 1.");
        }
        // The pair is itself an iterable of two entries; a pair that yields
        // more or fewer is refused, with the count V8 reports.
        JsValue pair_method, pair_iterator, pair_next, pair_step, entry;
        WalkRoots pair_roots({&item, &pair_method, &pair_iterator, &pair_next, &pair_step, &entry});
        if (!js_iterator_method(item, pair_method)) {
            js_throw_type_error("Headers constructor: expected name/value pair to be length 2, found 1.");
        }
        pair_iterator = pair_method.call_with_this(item, {});
        pair_next = pair_iterator.get_property("next");
        if (!pair_next.is_callable()) js_throw_type_error("Iterator next must be callable.");
        std::vector<std::string> parts;
        for (;;) {
            pair_step = pair_next.call_with_this(pair_iterator, {});
            if (!pair_step.is_object_like()) js_throw_type_error("Iterator result must be an object.");
            if (pair_step.get_property("done").is_truthy()) break;
            entry = pair_step.get_property("value");
            parts.push_back(to_byte_string(entry, "Headers constructor"));
            if (parts.size() > 2) break;
        }
        if (parts.size() != 2) {
            js_throw_type_error("Headers constructor: expected name/value pair to be length 2, found " +
                                std::to_string(parts.size()) + ".");
        }
        if (!HeadersObject::is_valid_header_name(parts[0])) {
            js_throw_type_error("Failed to execute 'Headers' on 'Headers': Invalid header name.");
        }
        if (!is_valid_header_value(parts[1])) {
            js_throw_type_error("Failed to execute 'Headers' on 'Headers': Invalid header value.");
        }
        target.append(parts[0], parts[1]);
    }
}

// The entries of a `record<ByteString, ByteString>` initialiser, in Web IDL's
// order (§3.2.21): the own property keys (`[[OwnPropertyKeys]]`, symbol keys
// dropped), then for each key an own-property check (`[[GetOwnProperty]]`,
// which is where a non-enumerable one is dropped), and only then the value
// (`[[Get]]`). A Proxy sees the three traps in that order, one key at a time,
// and headers-record.any.js logs exactly that.
void fill_headers_from_record(const JsValue& init, HeadersObject& target) {
    const bool proxy = js_value_is_proxy(init);
    const std::vector<std::string> keys = proxy ? js_proxy_own_keys(init) : init.own_keys(true);
    for (const std::string& key : keys) {
        const JsValue descriptor = proxy ? js_proxy_get_own_property_descriptor(init, key)
                                         : js_target_descriptor(init, key);
        if (descriptor.is_undefined()) continue;
        if (!descriptor.get_property("enumerable").is_truthy()) continue;
        if (key.rfind("@@", 0) == 0) {
            // A symbol key: Web IDL converts it to a ByteString after the
            // own-property check and before the `Get`, and that conversion is
            // what refuses a symbol.
            js_throw_type_error("Cannot convert a Symbol value to a string");
        }
        const std::string name = to_byte_string(JsValue::make_string(key), "Headers constructor");
        const std::string value = to_byte_string(init.get_property(key), "Headers constructor");
        const std::string normalised = normalize_header_value(value);
        if (!HeadersObject::is_valid_header_name(name)) {
            js_throw_type_error("Failed to execute 'Headers' on 'Headers': Invalid header name.");
        }
        if (!is_valid_header_value(normalised)) {
            js_throw_type_error("Failed to execute 'Headers' on 'Headers': Invalid header value.");
        }
        target.append(name, normalised);
    }
}

void HeadersObject::extract_headers_init(
    const JsValue& init,
    std::unordered_map<std::string, std::string>& out
) {
    HeadersObject filled;
    fill_headers_init(init, filled);
    out = filled.to_map();
}

void HeadersObject::fill_headers_init(const JsValue& init, HeadersObject& target) {
    if (init.is_undefined()) return;
    if (!init.is_object_like()) {
        js_throw_type_error("Headers constructor: Argument 1 could not be converted to one of: "
                            "sequence<sequence<ByteString>>, record<ByteString, ByteString>.");
    }
    // Web IDL's overload resolution first asks for `@@iterator`: an object that
    // has one is a sequence, and that includes a Headers -- `new Headers(other)`
    // copies the pairs it iterates, not the list it holds. Only an object with
    // no iterator at all falls through to the record or to the list copy.
    JsValue probe;
    if (js_iterator_method(init, probe)) {
        fill_headers_from_sequence(init, target);
        return;
    }
    if (auto* hex = dynamic_cast<HeadersExotic*>(init.object_val->exotic.get())) {
        if (hex->headers) {
            for (const auto& entry : hex->headers->list) target.append(entry.first, entry.second);
        }
        return;
    }
    fill_headers_from_record(init, target);
}

// The iterator a Headers hands out. The standard makes the pairs it walks a
// *recomputed* sort-and-combine of the live list, with a counter that only ever
// goes up: a header removed before its turn is skipped, one removed after its
// turn makes the next pair slip past, and one appended lands in the walk where
// its name sorts. That is not a defect to tidy away -- the tests browsers share
// ask for it by name, and `tests/suites/1635` records Node's answers to those
// shapes.
JsValue make_headers_iterator(std::shared_ptr<HeadersObject> self, const std::string& kind) {
    auto index = std::make_shared<std::size_t>(0);
    return js_make_iterator(
        [self, kind, index](const std::vector<JsValue>&, JsValue& value) {
            const std::vector<std::pair<std::string, std::string>> pairs = self->sorted_combined();
            if (*index >= pairs.size()) return false;
            const std::pair<std::string, std::string> pair = pairs[(*index)++];
            if (kind == "keys") {
                value = bytes_to_js_string(pair.first);
            } else if (kind == "values") {
                value = bytes_to_js_string(pair.second);
            } else {
                value = JsValue::make_array({bytes_to_js_string(pair.first), bytes_to_js_string(pair.second)});
            }
            return true;
        },
        {}, current_fetch_protos().headers_iterator_proto);
}

JsValue HeadersObject::create_js_instance(std::shared_ptr<HeadersObject> self) {
    if (!self) self = std::make_shared<HeadersObject>();

    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        inst.object_val->exotic = std::make_shared<HeadersExotic>(self);
        if (JsObject* proto = current_fetch_protos().headers_proto) {
            inst.object_val->prototype = proto;
        }
    }
    inst.set_property("get", js_make_native("get", 1, [self](const std::vector<JsValue>& args) {
        const std::string name = header_name_argument(args.empty() ? JsValue::make_undefined() : args[0], "get");
        if (!self->has(name)) return JsValue::make_null();
        return bytes_to_js_string(self->get(name));
    }));

    inst.set_property("getSetCookie", js_make_native("getSetCookie", 0, [self](const std::vector<JsValue>&) {
        std::vector<JsValue> values;
        for (const std::string& value : self->get_set_cookie()) values.push_back(bytes_to_js_string(value));
        return JsValue::make_array(values);
    }));

    inst.set_property("has", js_make_native("has", 1, [self](const std::vector<JsValue>& args) {
        const std::string name = header_name_argument(args.empty() ? JsValue::make_undefined() : args[0], "has");
        return JsValue::make_boolean(self->has(name));
    }));

    // A guard of "immutable" (Response.error() and Response.redirect(), Phase
    // 1627) refuses every change with a TypeError, after the arguments have been
    // converted the way the standard converts them.
    inst.set_property("set", js_make_native("set", 2, [self](const std::vector<JsValue>& args) {
        const std::string name = header_name_argument(args.empty() ? JsValue::make_undefined() : args[0], "set");
        const std::string value = header_value_argument(args.size() < 2 ? JsValue::make_undefined() : args[1], "set");
        if (self->guard == HeadersGuard::Immutable) {
            js_throw_type_error("Failed to execute 'set' on 'Headers': Headers are immutable.");
        }
        self->set(name, value);
        return JsValue::make_undefined();
    }));

    inst.set_property("append", js_make_native("append", 2, [self](const std::vector<JsValue>& args) {
        const std::string name = header_name_argument(args.empty() ? JsValue::make_undefined() : args[0], "append");
        const std::string value = header_value_argument(args.size() < 2 ? JsValue::make_undefined() : args[1], "append");
        if (self->guard == HeadersGuard::Immutable) {
            js_throw_type_error("Failed to execute 'append' on 'Headers': Headers are immutable.");
        }
        self->append(name, value);
        return JsValue::make_undefined();
    }));

    inst.set_property("delete", js_make_native("delete", 1, [self](const std::vector<JsValue>& args) {
        const std::string name = header_name_argument(args.empty() ? JsValue::make_undefined() : args[0], "delete");
        if (self->guard == HeadersGuard::Immutable) {
            js_throw_type_error("Failed to execute 'delete' on 'Headers': Headers are immutable.");
        }
        self->remove(name);
        return JsValue::make_undefined();
    }));

    inst.set_property("entries", js_make_native("entries", 0, [self](const std::vector<JsValue>&) {
        return make_headers_iterator(self, "entries");
    }));

    inst.set_property("keys", js_make_native("keys", 0, [self](const std::vector<JsValue>&) {
        return make_headers_iterator(self, "keys");
    }));

    inst.set_property("values", js_make_native("values", 0, [self](const std::vector<JsValue>&) {
        return make_headers_iterator(self, "values");
    }));

    inst.set_property("@@iterator", js_make_native("[Symbol.iterator]", 0, [self](const std::vector<JsValue>&) {
        return make_headers_iterator(self, "entries");
    }));

    // `container` is `this`, not a captured instance: a closure holding the
    // object it is a property of is a cycle the collector cannot see.
    inst.set_property("forEach", js_make_native("forEach", 1, [self](const std::vector<JsValue>& args) {
        const JsValue container = JsValue::current_this();
        if (args.empty() || !args[0].is_callable()) {
            js_throw_type_error("Failed to execute 'forEach' on 'Headers': parameter 1 is not of type 'Function'.");
        }
        JsValue callback = args[0];
        JsValue this_arg = args.size() >= 2 ? args[1] : JsValue::make_undefined();
        WalkRoots call_roots({&callback, &this_arg});
        std::size_t count = 0;
        // The walk the iterator makes, so a removal during the callback is seen
        // exactly as it is seen there.
        for (;;) {
            const std::vector<std::pair<std::string, std::string>> pairs = self->sorted_combined();
            if (count >= pairs.size()) break;
            const std::pair<std::string, std::string> pair = pairs[count++];
            callback.call_with_this(this_arg,
                                    {bytes_to_js_string(pair.second), bytes_to_js_string(pair.first), container});
        }
        return JsValue::make_undefined();
    }));

    return inst;
}

JsValue HeadersObject::create_js_instance(
    const std::unordered_map<std::string, std::string>& init,
    HeadersGuard guard
) {
    auto self = std::make_shared<HeadersObject>();
    self->guard = guard;
    for (const auto& [k, v] : init) {
        self->set(k, v);
    }
    return create_js_instance(std::move(self));
}

JsValue HeadersObject::create_constructor() {
    JsValue proto = JsValue::make_object();
    set_to_string_tag(proto, "Headers");

    // The iterator's prototype: `next` and the tag on it, its own [[Prototype]]
    // the engine's %IteratorPrototype%, which is the shape the tests read with
    // Object.getPrototypeOf(Object.getPrototypeOf(headers.keys())).
    // A fresh one for every realm, and registered over whatever was there: the
    // map holds raw pointers and is keyed by an intrinsics address a torn-down
    // realm can hand to its successor, so a pointer left in it is not a pointer
    // that is still alive.
    JsValue iterator_proto = JsValue::make_undefined();
    {
        iterator_proto = JsValue::make_object();
        if (JsObject* cell = iterator_proto.object_val) {
            cell->prototype = JsIntrinsics::get().iterator_proto;
            js_install_iterator_prototype(cell, "Headers Iterator");
            // The tests browsers share read this descriptor: `next` is
            // enumerable on a Headers iterator's prototype (Blink builds it so,
            // and the standard's own tests say so), where the engine's other
            // iterator prototypes keep it hidden.
            cell->properties.entry("next").flags |= PropertyMap::Enumerable;
            auto& self_slot = cell->properties.entry("@@iterator");
            self_slot.second = js_make_native("[Symbol.iterator]", 0, [](const std::vector<JsValue>&) {
                return JsValue::current_this();
            });
            self_slot.flags = PropertyMap::Configurable | PropertyMap::Writable;
            register_fetch_proto(&FetchRealmProtos::headers_iterator_proto, cell);
        }
    }

    JsValue ctor = js_make_native("Headers", 0, [](const std::vector<JsValue>& args) {
        auto self = std::make_shared<HeadersObject>();
        HeadersObject::fill_headers_init(args.empty() ? JsValue::make_undefined() : args[0], *self);
        return HeadersObject::create_js_instance(std::move(self));
    });
    ctor.set_property("prototype", proto);
    // Both prototypes are kept alive by the constructor's captured payload: the
    // map that hands them out holds raw pointers the collector does not see.
    ctor.set_payload_captured({proto, iterator_proto});
    if (proto.object_val) {
        js_define_hidden(proto.object_val, "constructor", ctor);
        register_fetch_proto(&FetchRealmProtos::headers_proto, proto.object_val);
    }
    return ctor;
}

// -------------------------------------------------------------
// ResponseObject implementation
// -------------------------------------------------------------

JsValue ResponseObject::create_js_instance(
    const std::string& body,
    int status,
    const std::string& status_text,
    const std::unordered_map<std::string, std::string>& headers,
    const std::string& url,
    const std::string& type
) {
    auto self = std::make_shared<ResponseObject>();
    self->body = std::make_shared<FetchBody>();
    self->body->present = !is_null_body_status(status) && type != "opaque";
    if (self->body->present) self->body->bytes = body;
    self->status = status;
    self->status_text = status_text;
    self->url = url;
    self->type = type;
    self->headers = std::make_shared<HeadersObject>();
    // A response's own header list has the response guard: script may read it
    // but not write `set-cookie` into it (guards are cleared for the headers a
    // fetch produced, below, where the list is handed over whole).
    self->headers->guard = HeadersGuard::Response;
    for (const auto& [k, v] : headers) {
        self->headers->list.emplace_back(to_lower_str(k), v);
    }
    return create_js_instance(std::move(self));
}

JsValue ResponseObject::create_js_instance(std::shared_ptr<ResponseObject> self) {
    self->ok = (self->status >= 200 && self->status < 300);
    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        if (JsObject* proto = current_fetch_protos().response_proto) {
            inst.object_val->prototype = proto;
        }
    }
    inst.set_property("status", JsValue::make_number(self->status));
    inst.set_property("statusText", JsValue::make_string(self->status_text));
    inst.set_property("ok", JsValue::make_boolean(self->ok));
    inst.set_property("url", JsValue::make_string(self->url));
    inst.set_property("type", JsValue::make_string(self->type));
    inst.set_property("headers", HeadersObject::create_js_instance(self->headers));
    if (inst.object_val) inst.object_val->exotic = std::make_shared<ResponseExotic>(std::move(self));
    return inst;
}

std::shared_ptr<ResponseObject> ResponseObject::from_js_value(const JsValue& val) {
    if (val.type != JsType::Object || !val.object_val) return nullptr;
    auto* exotic = dynamic_cast<ResponseExotic*>(val.object_val->exotic.get());
    return exotic ? exotic->response : nullptr;
}

namespace {

// The `status`, `statusText` and `headers` of a Response init dictionary
// (Fetch §5.5), read the same way by the constructor and the static methods.
void read_response_init(const JsValue& init, int& status, std::string& status_text,
                        std::unordered_map<std::string, std::string>& headers) {
    if (init.type != JsType::Object) return;
    JsValue st = init.get_property("status");
    if (st.type == JsType::Number) status = static_cast<int>(st.number_val);
    JsValue st_txt = init.get_property("statusText");
    if (st_txt.type == JsType::String) status_text = st_txt.string_val.str();
    JsValue h = init.get_property("headers");
    HeadersObject::extract_headers_init(h, headers);
}

bool has_header_named(const std::unordered_map<std::string, std::string>& headers, const std::string& name) {
    for (const auto& [key, _] : headers) {
        if (to_lower_str(key) == name) return true;
    }
    return false;
}

// `JSON.stringify` as the page's own `JSON` answers it (Fetch §5.5,
// `Response.json`): undefined for nothing to write, a TypeError for a cycle.
// A document-less interpreter has no page `JSON`, and the engine's writer answers.
std::optional<std::string> json_text_of(const JsValue& value) {
    dom::Realm& realm = dom::current_realm();
    JsValue json_obj = realm.window.is_object() ? realm.window.get_property("JSON") : JsValue();
    if (!json_obj.is_object()) return Json::stringify(value);
    const JsValue out = js_call(json_obj.get_property("stringify"), json_obj, {value});
    if (out.is_undefined()) return std::nullopt;
    return out.to_string();
}

} // namespace

JsValue ResponseObject::create_constructor(std::function<ResourceRequestContext()> context_fn) {
    JsValue proto = JsValue::make_object();
    set_to_string_tag(proto, "Response");
    if (JsObject* p = proto.object_val) {
        define_body_members(p, "Response", [](const JsValue& value) {
            const auto response = ResponseObject::from_js_value(value);
            return response ? BodyOwner{response->body, response->headers} : BodyOwner{};
        });
        js_define_method(p, "clone", 0, [](const std::vector<JsValue>&) {
            const auto response = ResponseObject::from_js_value(JsValue::current_this());
            if (!response) js_throw_type_error("Illegal invocation: Response.prototype.clone requires a Response receiver.");
            if (response->body->unusable())
                js_throw_type_error("Failed to execute 'clone' on 'Response': Response body is already used.");
            auto copy = std::make_shared<ResponseObject>(*response);
            copy->headers = std::make_shared<HeadersObject>(*response->headers);
            copy->body = std::make_shared<FetchBody>(response->body->clone());
            return ResponseObject::create_js_instance(std::move(copy));
        });
    }

    JsValue ctor = js_make_native("Response", 0, [](const std::vector<JsValue>& args) {
        std::string body;
        std::string form_mime;
        if (!args.empty() && !args[0].is_nullish()) {
            extract_body_init(args[0], body, form_mime);
        }
        int status = 200;
        std::string status_text = "OK";
        std::unordered_map<std::string, std::string> headers;

        if (args.size() > 1) read_response_init(args[1], status, status_text, headers);
        if (!form_mime.empty()) {
            bool has_content_type = false;
            for (const auto& [name, _] : headers) {
                if (to_lower_str(name) == "content-type") { has_content_type = true; break; }
            }
            if (!has_content_type) headers["content-type"] = form_mime;
        }

        const JsValue instance = ResponseObject::create_js_instance(body, status, status_text, headers, "");
        FetchBody& made = *ResponseObject::from_js_value(instance)->body;
        made.present = !args.empty() && !args[0].is_nullish();
        made.mime_type = form_mime;
        if (made.present && is_null_body_status(status))
            js_throw_type_error("Failed to construct 'Response': Response with null body status cannot have body.");
        if (made.present && dom::is_readable_stream(args[0])) set_body_stream(made, args[0]);
        return instance;
    });
    ctor.set_property("prototype", proto);
    ctor.set_payload_captured({proto});
    if (proto.object_val) {
        js_define_hidden(proto.object_val, "constructor", ctor);
        register_fetch_proto(&FetchRealmProtos::response_proto, proto.object_val);
    }

    // §5.5: `Response.error()`, a network error: type "error", status 0, no body,
    // immutable headers.
    js_define_method(ctor, "error", 0, [](const std::vector<JsValue>&) {
        const JsValue made = ResponseObject::create_js_instance("", 0, "", {}, "", "error");
        const auto response = ResponseObject::from_js_value(made);
        response->body->present = false;
        response->headers->guard = HeadersGuard::Immutable;
        return made;
    });

    // §5.5: `Response.redirect(url, status)`: the URL resolved against the page,
    // a 301, 302, 303, 307 or 308 status (302 by default), a Location header and
    // immutable headers. A URL that does not parse is a TypeError, and the status
    // is checked after it.
    js_define_method(ctor, "redirect", 1, [context_fn](const std::vector<JsValue>& args) {
        if (args.empty()) js_throw_type_error("Failed to execute 'redirect' on 'Response': 1 argument required, but only 0 present.");
        const std::string raw = args[0].to_string();
        const ResourceRequestContext context = context_fn ? context_fn() : ResourceRequestContext{};
        Url parsed;
        if (!parse_url_with_optional_base(raw, context.base_url, parsed)) {
            js_throw_type_error("Failed to execute 'redirect' on 'Response': Invalid URL.");
        }
        double status = 302;
        if (args.size() > 1 && !args[1].is_undefined()) status = args[1].to_number();
        if (status != 301 && status != 302 && status != 303 && status != 307 && status != 308) {
            js_throw_range_error("Failed to execute 'redirect' on 'Response': Invalid status code");
        }
        const std::unordered_map<std::string, std::string> headers{{"location", parsed.href()}};
        const JsValue made = ResponseObject::create_js_instance("", static_cast<int>(status), "", headers, "", "default");
        const auto response = ResponseObject::from_js_value(made);
        response->body->present = false;
        response->headers->guard = HeadersGuard::Immutable;
        return made;
    });

    // §5.5: `Response.json(data, init)`: the data as JSON text, a JSON
    // content type unless the init gave one, and the init's status and headers.
    js_define_method(ctor, "json", 1, [](const std::vector<JsValue>& args) {
        if (args.empty()) js_throw_type_error("Failed to execute 'json' on 'Response': 1 argument required, but only 0 present.");
        const std::optional<std::string> text = json_text_of(args[0]);
        if (!text) js_throw_type_error("Failed to execute 'json' on 'Response': Value is not JSON serializable.");
        int status = 200;
        std::string status_text;
        std::unordered_map<std::string, std::string> headers;
        if (args.size() > 1) read_response_init(args[1], status, status_text, headers);
        if (!has_header_named(headers, "content-type")) headers["content-type"] = "application/json";
        return ResponseObject::create_js_instance(*text, status, status_text, headers, "", "default");
    });
    return ctor;
}

// -------------------------------------------------------------
// RequestObject implementation (WHATWG Fetch Standard §5.4)
// -------------------------------------------------------------

std::shared_ptr<RequestObject> RequestObject::from_js_value(const JsValue& val) {
    if (val.type != JsType::Object || !val.object_val || !val.object_val->exotic) {
        return nullptr;
    }
    if (auto* rex = dynamic_cast<RequestExotic*>(val.object_val->exotic.get())) {
        return rex->request;
    }
    return nullptr;
}

std::shared_ptr<RequestObject> RequestObject::construct(
    const std::vector<JsValue>& args,
    const ResourceRequestContext& context
) {
    if (args.empty()) {
        js_throw_type_error("Failed to construct 'Request': 1 argument required, but only 0 present.");
    }

    const bool has_init_arg = args.size() >= 2 && !args[1].is_nullish();
    if (has_init_arg && !args[1].is_object()) {
        js_throw_type_error("Failed to construct 'Request': parameter 2 is not of type 'RequestInit'.");
    }

    auto req = std::make_shared<RequestObject>();
    req->headers = std::make_shared<HeadersObject>();

    std::shared_ptr<RequestObject> input_req = from_js_value(args[0]);
    JsValue source_signal = JsValue::make_undefined();
    std::unordered_map<std::string, std::string> inherited_headers;

    if (input_req) {
        req->url = input_req->url;
        req->method = input_req->method;
        req->mode = input_req->mode;
        req->credentials = input_req->credentials;
        req->cache = input_req->cache;
        req->redirect = input_req->redirect;
        req->referrer = input_req->referrer;
        req->referrer_policy = input_req->referrer_policy;
        req->integrity = input_req->integrity;
        req->keepalive = input_req->keepalive;
        req->destination = input_req->destination;
        if (input_req->headers) {
            inherited_headers = input_req->headers->to_map();
        }
        source_signal = input_req->signal_js;
    } else {
        std::string raw_url;
        if (args[0].is_object()) {
            JsValue href = args[0].get_property("href");
            if (href.type == JsType::String) {
                raw_url = href.to_string();
            } else {
                raw_url = js_to_string(args[0]);
            }
        } else {
            raw_url = js_to_string(args[0]);
        }

        Url parsed;
        if (!parse_url_with_optional_base(raw_url, context.base_url, parsed)) {
            js_throw_type_error("Failed to construct 'Request': Failed to parse URL from " + raw_url);
        }
        if (!parsed.username.empty() || !parsed.password.empty()) {
            js_throw_type_error("Failed to construct 'Request': Request cannot be constructed from a URL that includes credentials.");
        }
        req->url = parsed.href();
    }

    JsValue init = has_init_arg ? args[1] : JsValue::make_undefined();
    bool has_init_headers = false;
    JsValue init_headers_val = JsValue::make_undefined();
    bool has_init_body = false;
    JsValue init_body_val = JsValue::make_undefined();

    if (has_init_arg) {
        // WHATWG Fetch §5.4 step 16: window must be null if present.
        JsValue win_val = init.get_property("window");
        if (!win_val.is_nullish()) {
            js_throw_type_error("Failed to construct 'Request': 'window' option must be null.");
        }

        // §5.4 step 15: non-empty init on a navigate request switches mode to same-origin.
        if (input_req && req->mode == "navigate" && !init.own_keys().empty()) {
            req->mode = "same-origin";
        }

        // §5.4 step 20: referrer
        JsValue ref_val = init.get_property("referrer");
        if (!ref_val.is_undefined()) {
            const std::string ref_str = js_to_string(ref_val);
            if (ref_str.empty()) {
                req->referrer.clear();
            } else if (ref_str == "about:client") {
                req->referrer = "about:client";
            } else {
                Url parsed_ref;
                if (!parse_url_with_optional_base(ref_str, context.base_url, parsed_ref)) {
                    js_throw_type_error("Failed to construct 'Request': Invalid referrer URL '" + ref_str + "'.");
                }
                // §5.4 step 20: a referrer from another origin than the environment's
                // is replaced by "client", so a script cannot name another origin as
                // the Referer of its request.
                Url environment_url;
                const bool have_environment = Url::parse(context.document_url, nullptr, environment_url);
                const std::string environment_origin = have_environment ? environment_url.origin() : "null";
                if (environment_origin == "null" || parsed_ref.origin() != environment_origin) {
                    req->referrer = "about:client";
                } else {
                    req->referrer = parsed_ref.href();
                }
            }
        }

        // §5.4 step 21: referrerPolicy
        JsValue rp_val = init.get_property("referrerPolicy");
        if (!rp_val.is_undefined()) {
            const std::string rp_str = js_to_string(rp_val);
            if (!is_valid_referrer_policy(rp_str)) {
                js_throw_type_error("Failed to construct 'Request': Invalid referrerPolicy '" + rp_str + "'.");
            }
            req->referrer_policy = rp_str;
        }

        // §5.4 step 22: mode
        JsValue mode_val = init.get_property("mode");
        if (!mode_val.is_undefined()) {
            const std::string mode_str = js_to_string(mode_val);
            if (mode_str == "navigate") {
                js_throw_type_error("Failed to construct 'Request': Cannot construct a Request with mode 'navigate'.");
            }
            if (mode_str != "same-origin" && mode_str != "no-cors" && mode_str != "cors") {
                js_throw_type_error("Failed to construct 'Request': Invalid request mode '" + mode_str + "'.");
            }
            req->mode = mode_str;
        }

        // §5.4 step 23: credentials
        JsValue cred_val = init.get_property("credentials");
        if (!cred_val.is_undefined()) {
            const std::string cred_str = js_to_string(cred_val);
            if (cred_str != "omit" && cred_str != "same-origin" && cred_str != "include") {
                js_throw_type_error("Failed to construct 'Request': Invalid credentials mode '" + cred_str + "'.");
            }
            req->credentials = cred_str;
        }

        // §5.4 step 24: cache
        JsValue cache_val = init.get_property("cache");
        if (!cache_val.is_undefined()) {
            const std::string cache_str = js_to_string(cache_val);
            if (cache_str != "default" && cache_str != "no-store" && cache_str != "reload" &&
                cache_str != "no-cache" && cache_str != "force-cache" && cache_str != "only-if-cached") {
                js_throw_type_error("Failed to construct 'Request': Invalid cache mode '" + cache_str + "'.");
            }
            req->cache = cache_str;
        }

        // §5.4 step 25: only-if-cached requires same-origin mode
        if (req->cache == "only-if-cached" && req->mode != "same-origin") {
            js_throw_type_error("Failed to construct 'Request': 'only-if-cached' can be set only with 'same-origin' mode.");
        }

        // §5.4 step 26: redirect
        JsValue redir_val = init.get_property("redirect");
        if (!redir_val.is_undefined()) {
            const std::string redir_str = js_to_string(redir_val);
            if (redir_str != "follow" && redir_str != "error" && redir_str != "manual") {
                js_throw_type_error("Failed to construct 'Request': Invalid redirect mode '" + redir_str + "'.");
            }
            req->redirect = redir_str;
        }

        // §5.4 step 27: integrity
        JsValue int_val = init.get_property("integrity");
        if (!int_val.is_undefined()) {
            req->integrity = js_to_string(int_val);
        }

        // §5.4 step 28: keepalive
        JsValue ka_val = init.get_property("keepalive");
        if (!ka_val.is_undefined()) {
            req->keepalive = ka_val.is_truthy();
        }

        // §5.4 step 29: method
        JsValue method_val = init.get_property("method");
        if (!method_val.is_undefined()) {
            std::string m = js_to_string(method_val);
            if (!is_valid_http_token(m)) {
                js_throw_type_error("Failed to construct 'Request': '" + m + "' is not a valid HTTP method.");
            }
            if (is_forbidden_fetch_method(m)) {
                js_throw_type_error("Failed to construct 'Request': '" + m + "' HTTP method is unsupported.");
            }
            req->method = normalize_fetch_method(std::move(m));
        }

        // §5.4 step 30: signal
        JsValue sig_val = init.get_property("signal");
        if (!sig_val.is_undefined()) {
            if (sig_val.type == JsType::Null) {
                source_signal = JsValue::make_undefined();
            } else if (is_abort_signal_js(sig_val)) {
                source_signal = sig_val;
            } else {
                js_throw_type_error("Failed to construct 'Request': member signal is not of type AbortSignal.");
            }
        }

        init_headers_val = init.get_property("headers");
        has_init_headers = !init_headers_val.is_undefined();

        init_body_val = init.get_property("body");
        has_init_body = !init_body_val.is_nullish();
    }

    // §5.4 step 25 also applies when inheriting only-if-cached with non-same-origin
    if (req->cache == "only-if-cached" && req->mode != "same-origin") {
        js_throw_type_error("Failed to construct 'Request': 'only-if-cached' can be set only with 'same-origin' mode.");
    }

    // §5.4 step 34: no-cors restricts methods to GET/HEAD/POST and uses request-no-cors guard.
    if (req->mode == "no-cors") {
        if (!is_no_cors_safelisted_method(req->method)) {
            js_throw_type_error("Failed to construct 'Request': '" + req->method + "' is unsupported in no-cors mode.");
        }
        req->headers->guard = HeadersGuard::RequestNoCors;
    } else {
        req->headers->guard = HeadersGuard::Request;
    }

    // §5.4 step 35-36: fill headers from init.headers (replacing inherited) or filter inherited.
    if (has_init_headers) {
        HeadersObject::fill_headers_init(init_headers_val, *req->headers);
    } else {
        for (const auto& [k, v] : inherited_headers) {
            req->headers->set(k, v);
        }
    }

    // §5.4 step 37-42: body handling.
    if (has_init_body) {
        if (req->method == "GET" || req->method == "HEAD") {
            js_throw_type_error("Failed to construct 'Request': Request with GET/HEAD method cannot have body.");
        }
        FetchBody& body = *req->body;
        extract_body_init(init_body_val, body.bytes, body.mime_type);
        body.present = true;
        if (dom::is_readable_stream(init_body_val)) {
            if (req->keepalive)
                js_throw_type_error("Failed to construct 'Request': a keepalive Request cannot have a ReadableStream body.");
            if (init.get_property("duplex").is_undefined())
                js_throw_type_error("Failed to construct 'Request': the `duplex` member must be specified for a request with a streaming body.");
            if (req->mode != "same-origin" && req->mode != "cors")
                js_throw_type_error("Failed to construct 'Request': a streaming body needs the mode 'same-origin' or 'cors'.");
            set_body_stream(body, init_body_val);
        }
        if (!body.mime_type.empty() && !req->headers->has("content-type")) {
            req->headers->append("content-type", body.mime_type);
        }
    } else if (input_req && input_req->body->present) {
        if (req->method == "GET" || req->method == "HEAD") {
            js_throw_type_error("Failed to construct 'Request': Request with GET/HEAD method cannot have body.");
        }
        if (input_req->body->unusable()) {
            js_throw_type_error("Failed to construct 'Request': Cannot construct a Request with a Request object that has already been used.");
        }
        *req->body = input_req->body->take();
    }

    // Create fresh linked AbortSignal and live Headers wrapper.
    create_dependent_signal(*req, source_signal);
    req->headers_js = HeadersObject::create_js_instance(req->headers);

    return req;
}

JsValue RequestObject::create_js_instance(
    std::shared_ptr<RequestObject> req,
    JsObject* proto_override
) {
    if (!req) req = std::make_shared<RequestObject>();
    if (!req->headers) req->headers = std::make_shared<HeadersObject>();
    if (!req->headers_js.is_object()) req->headers_js = HeadersObject::create_js_instance(req->headers);
    if (!req->signal_js.is_object()) create_dependent_signal(*req, JsValue::make_undefined());

    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        inst.object_val->exotic = std::make_shared<RequestExotic>(std::move(req));
        if (proto_override) {
            inst.object_val->prototype = proto_override;
        } else if (JsObject* proto = current_fetch_protos().request_proto) {
            inst.object_val->prototype = proto;
        }
    }
    return inst;
}

JsValue RequestObject::create_constructor(std::function<ResourceRequestContext()> context_fn) {
    JsValue proto = JsValue::make_object();
    set_to_string_tag(proto, "Request");

    if (JsObject* p = proto.object_val) {
        define_proto_getter(p, "url", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.url")->url);
        });
        define_proto_getter(p, "method", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.method")->method);
        });
        define_proto_getter(p, "headers", [](const std::vector<JsValue>&) {
            return require_request_this("get Request.prototype.headers")->headers_js;
        });
        define_proto_getter(p, "destination", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.destination")->destination);
        });
        define_proto_getter(p, "referrer", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.referrer")->referrer);
        });
        define_proto_getter(p, "referrerPolicy", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.referrerPolicy")->referrer_policy);
        });
        define_proto_getter(p, "mode", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.mode")->mode);
        });
        define_proto_getter(p, "credentials", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.credentials")->credentials);
        });
        define_proto_getter(p, "cache", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.cache")->cache);
        });
        define_proto_getter(p, "redirect", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.redirect")->redirect);
        });
        define_proto_getter(p, "integrity", [](const std::vector<JsValue>&) {
            return JsValue::make_string(require_request_this("get Request.prototype.integrity")->integrity);
        });
        define_proto_getter(p, "keepalive", [](const std::vector<JsValue>&) {
            return JsValue::make_boolean(require_request_this("get Request.prototype.keepalive")->keepalive);
        });
        define_proto_getter(p, "signal", [](const std::vector<JsValue>&) {
            return require_request_this("get Request.prototype.signal")->signal_js;
        });
        define_body_members(p, "Request", [](const JsValue& value) {
            const auto req = RequestObject::from_js_value(value);
            return req ? BodyOwner{req->body, req->headers} : BodyOwner{};
        });

        js_define_method(p, "clone", 0, [](const std::vector<JsValue>&) {
            JsValue this_val = JsValue::current_this();
            auto req = require_request_this("Request.prototype.clone");
            if (req->body->unusable()) {
                js_throw_type_error("Failed to execute 'clone' on 'Request': Request body is already used.");
            }
            auto copy = std::make_shared<RequestObject>();
            copy->url = req->url;
            copy->method = req->method;
            copy->headers = std::make_shared<HeadersObject>();
            copy->headers->guard = req->headers ? req->headers->guard : HeadersGuard::Request;
            if (req->headers) copy->headers->assign_from_map(req->headers->to_map());
            copy->body = std::make_shared<FetchBody>(req->body->clone());
            copy->mode = req->mode;
            copy->credentials = req->credentials;
            copy->cache = req->cache;
            copy->redirect = req->redirect;
            copy->referrer = req->referrer;
            copy->referrer_policy = req->referrer_policy;
            copy->integrity = req->integrity;
            copy->keepalive = req->keepalive;
            copy->destination = req->destination;
            create_dependent_signal(*copy, req->signal_js);
            copy->headers_js = HeadersObject::create_js_instance(copy->headers);
            JsObject* proto_ptr = this_val.object_val ? this_val.object_val->prototype : nullptr;
            return RequestObject::create_js_instance(std::move(copy), proto_ptr);
        });
    }

    JsValue ctor = js_make_native("Request", 1, [context_fn](const std::vector<JsValue>& args) {
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Failed to construct 'Request': Please use the 'new' operator, this DOM object constructor cannot be called as a function.");
        }
        ResourceRequestContext ctx = context_fn ? context_fn() : ResourceRequestContext{};
        auto req = RequestObject::construct(args, ctx);
        const auto& caps = JsValue::current_captured();
        JsObject* proto_ptr = (!caps.empty() && caps[0].object_val) ? caps[0].object_val : nullptr;
        return RequestObject::create_js_instance(std::move(req), proto_ptr);
    });
    ctor.set_property("prototype", proto);
    ctor.set_payload_captured({proto});
    if (proto.object_val) {
        js_define_hidden(proto.object_val, "constructor", ctor);
        register_fetch_proto(&FetchRealmProtos::request_proto, proto.object_val);
    }
    return ctor;
}

// -------------------------------------------------------------
// FetchAPI implementation (WHATWG Fetch Standard §5.5)
// -------------------------------------------------------------

JsValue FetchAPI::fetch(const std::vector<JsValue>& args,
                        const ResourceRequestContext& context) {
    if (args.empty()) {
        return Promise::make_rejected(make_type_error_value("fetch requires at least 1 argument"));
    }

    std::shared_ptr<RequestObject> req;
    try {
        req = RequestObject::construct(args, context);
    } catch (const JsThrow& err) {
        return Promise::make_rejected(err.value);
    } catch (const std::exception& ex) {
        return Promise::make_rejected(make_type_error_value(ex.what()));
    }

    ResourceRequestContext req_context = context;
    if (req->mode == "same-origin") req_context.mode = RequestMode::SameOrigin;
    else if (req->mode == "no-cors") req_context.mode = RequestMode::NoCors;
    else req_context.mode = RequestMode::Cors;

    if (req->credentials == "include") {
        req_context.include_credentials = true;
        req_context.omit_credentials = false;
    } else if (req->credentials == "omit") {
        req_context.include_credentials = false;
        req_context.omit_credentials = true;
    } else {
        req_context.include_credentials = false;
        req_context.omit_credentials = false;
    }

    // Referrer Policy §8.1: a request's referrer is the document unless one was
    // given, and "" (`referrer: ""`) is no-referrer. The policy is the
    // request's own, or the default when it has none.
    if (req->referrer == "about:client") {
        req_context.send_referrer = true;
        req_context.referrer_url = context.document_url;
    } else if (!req->referrer.empty()) {
        req_context.send_referrer = true;
        req_context.referrer_url = req->referrer;
    }
    // A request with no `referrerPolicy` of its own uses the document's:
    // its `Referrer-Policy` response header, else the `<meta
    // name="referrer">` of the parse (Phase 896). An explicit one wins.
    req_context.referrer_policy = !req->referrer_policy.empty()
                                      ? req->referrer_policy
                                      : context.document_referrer_policy;

    if (req->cache == "default") req_context.cache_mode = CacheMode::Default;
    else if (req->cache == "no-store") req_context.cache_mode = CacheMode::NoStore;
    else if (req->cache == "reload") req_context.cache_mode = CacheMode::Reload;
    else if (req->cache == "no-cache") req_context.cache_mode = CacheMode::NoCache;
    else if (req->cache == "force-cache" || req->cache == "only-if-cached") {
        req_context.cache_mode = CacheMode::ForceCache;
    }

    auto signal = req->signal;
    JsValue signal_js = req->signal_js;
    auto abort_state = std::make_shared<std::pair<bool, JsValue>>(false, JsValue::make_undefined());

    auto current_abort_reason = [&]() -> JsValue {
        if (signal && signal->aborted()) {
            JsValue r = signal->reason();
            return r.is_truthy() ? r : JsValue::make_string("AbortError: The operation was aborted");
        }
        if (signal_js.is_object() && signal_js.get_property("aborted").is_truthy()) {
            JsValue r = signal_js.get_property("reason");
            return !r.is_undefined() ? r : JsValue::make_string("AbortError: The operation was aborted");
        }
        return JsValue::make_string("AbortError: The operation was aborted");
    };

    bool dom_aborted = false;
    const bool has_dom_signal = signal_js.is_object() && dom::on_abort(signal_js, nullptr, dom_aborted);
    if ((signal && signal->aborted()) || (has_dom_signal && dom_aborted)) {
        return Promise::make_rejected(current_abort_reason());
    }

    auto pdata = std::make_shared<PromiseData>();
    JsValue pval = Promise::create_promise_instance(pdata);

    if (has_dom_signal) {
        dom::on_abort(signal_js, [pdata, abort_state, signal_js]() {
            JsValue r = signal_js.get_property("reason");
            JsValue reason = !r.is_undefined() ? r : JsValue::make_string("AbortError: The operation was aborted");
            abort_state->first = true;
            abort_state->second = reason;
            Promise::reject(pdata, reason);
        }, dom_aborted);
    } else if (signal) {
        signal->add_event_listener("abort", [pdata, abort_state, signal](const std::shared_ptr<Event>&) {
            JsValue r = signal->reason();
            JsValue reason = r.is_truthy() ? r : JsValue::make_string("AbortError: The operation was aborted");
            abort_state->first = true;
            abort_state->second = reason;
            Promise::reject(pdata, reason);
        });
    }

    const std::string url = req->url;
    const std::string method = req->method;
    const std::unordered_map<std::string, std::string> req_headers =
        req->headers ? req->headers->to_map() : std::unordered_map<std::string, std::string>{};

    const auto send = [url, method, req_headers, pdata, abort_state, signal, req_context](const std::string& req_body) {
      EventLoop::default_loop().post_task([url, method, req_headers, req_body, pdata, abort_state, signal, req_context]() {
        if (abort_state->first || (signal && signal->aborted())) {
            JsValue reason = abort_state->first
                ? abort_state->second
                : (signal->reason().is_truthy() ? signal->reason()
                                                : JsValue::make_string("AbortError: The operation was aborted"));
            Promise::reject(pdata, reason);
            return;
        }

        if (req_context.csp && !req_context.csp->allows_url("connect-src", url, req_context.document_url)) {
            Promise::reject(pdata, make_type_error_value("Refused by Content-Security-Policy connect-src"));
            return;
        }
        ResourceRequestContext hop_context = req_context;
        if (hop_context.csp && hop_context.csp_directive.empty()) {
            hop_context.csp_directive = "connect-src";
        }
        ResourceResponse resp = ResourceLoader::load_for_page(url, hop_context, method, req_headers, req_body);
        if (abort_state->first || (signal && signal->aborted())) {
            JsValue reason = abort_state->first
                ? abort_state->second
                : (signal->reason().is_truthy() ? signal->reason()
                                                : JsValue::make_string("AbortError: The operation was aborted"));
            Promise::reject(pdata, reason);
            return;
        }

        if (resp.network_ok) {
            std::string st = !resp.status_text.empty()
                                 ? resp.status_text
                                 : ((resp.status_code == 200) ? "OK" : ("Status " + std::to_string(resp.status_code)));
            const auto visible_headers = filter_response_headers_for_script(
                resp, req_context.mode, req_context.include_credentials
            );
            // WHATWG Fetch Response type states: basic for same-origin, cors for cross-origin CORS.
            std::string response_type = "basic";
            if (resp.cross_origin) {
                if (req_context.mode == RequestMode::Cors) response_type = "cors";
                else if (req_context.mode == RequestMode::NoCors) response_type = "opaque";
                else response_type = "basic";
            }
            JsValue res_obj = ResponseObject::create_js_instance(
                resp.body, resp.status_code, st, visible_headers,
                resp.url.empty() ? url : resp.url,
                response_type
            );
            Promise::resolve(pdata, res_obj);
        } else {
            Promise::reject(pdata, make_type_error_value("Network request failed"));
        }
      });
    };

    // The loader sends a body whole, so a stream is read to its end first.
    if (req->body->stream.is_undefined()) {
        send(req->body->bytes);
    } else {
        dom::read_all_bytes(req->body->stream, js_roots({pval}),
                            [send, pdata](bool failed, const std::string& bytes, const JsValue& reason) {
                                if (failed) Promise::reject(pdata, reason);
                                else send(bytes);
                            });
    }

    return pval;
}

} // namespace litebird
