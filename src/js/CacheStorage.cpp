// The Cache Storage API (Service Workers §3): `caches`, `CacheStorage` and
// `Cache`, in memory, one store per origin. Phase 1491 is step 1 of
// docs/tasks/1368-service-workers-do-not-exist.md: the cache itself, usable
// in a page and in a worker before any service worker exists to ask it
// anything. Registrations, fetch events and persistence are later steps.
//
// A stored entry is the stored request and response as plain data: the
// method, URL and headers the page asked with (the request's headers are
// what `Vary` is matched against), and the response's status, headers and
// bytes. Matching follows the spec's own steps: method, URL (with the
// query ignored or the URL a prefix, as asked), then `Vary`.

#include "litebird/js/CacheStorage.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Streams.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <cctype>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace litebird {

namespace {

std::string to_lower(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

std::string trim_ows(std::string_view s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return std::string(s.substr(b, e - b));
}

std::string strip_fragment(const std::string& url) {
    const size_t hash = url.find('#');
    return hash == std::string::npos ? url : url.substr(0, hash);
}

std::string strip_search(const std::string& url) {
    const std::string no_frag = strip_fragment(url);
    const size_t q = no_frag.find('?');
    return q == std::string::npos ? no_frag : no_frag.substr(0, q);
}

const std::string* header_get(const std::unordered_map<std::string, std::string>& headers,
                               const std::string& lower_name) {
    const auto it = headers.find(lower_name);
    return it == headers.end() ? nullptr : &it->second;
}

bool vary_has_star(const std::unordered_map<std::string, std::string>& headers) {
    const std::string* vary = header_get(headers, "vary");
    if (!vary) return false;
    size_t pos = 0;
    while (pos <= vary->size()) {
        const size_t comma = vary->find(',', pos);
        const std::string token = trim_ows(std::string_view(*vary).substr(
            pos, comma == std::string::npos ? std::string_view::npos : comma - pos));
        if (token == "*") return true;
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return false;
}

struct CacheEntryData {
    std::string method;
    std::string url;                                            // no fragment
    std::unordered_map<std::string, std::string> request_headers;
    int status{200};
    std::string status_text{"OK"};
    std::string response_url;
    std::string type{"default"};
    std::unordered_map<std::string, std::string> headers;       // lower-case names
    std::string body;
    bool body_present{true};
};

struct OriginCaches {
    std::vector<std::string> order;                             // creation order
    std::unordered_map<std::string, std::vector<CacheEntryData>> caches;
};

std::mutex& registry_mutex() {
    static std::mutex mu;
    return mu;
}

std::unordered_map<std::string, std::shared_ptr<OriginCaches>>& registry() {
    static std::unordered_map<std::string, std::shared_ptr<OriginCaches>> map;
    return map;
}

std::shared_ptr<OriginCaches> origin_caches(const std::string& key) {
    std::lock_guard<std::mutex> lock(registry_mutex());
    auto& slot = registry()[key];
    if (!slot) slot = std::make_shared<OriginCaches>();
    return slot;
}


// ---- persistence (step 6) -------------------------------------------------
// One directory per origin under the host's root, one caches.bin in
// it, written on every change (atomically: a .tmp sibling renamed
// over) and read back when the root is set or reloaded. The file is
// the plain data of OriginCaches: a magic, the origin key, then
// length-prefixed strings and little-endian counts.
std::string& cache_persist_dir() {
    static std::string dir;
    return dir;
}

uint64_t& cache_origin_limit_bytes() {
    static uint64_t limit = 16ull << 20;   // per origin, entries counted below
    return limit;
}

uint64_t cache_entry_cost(const CacheEntryData& e) {
    uint64_t cost = 64 + e.method.size() + e.url.size() + e.status_text.size() +
                    e.response_url.size() + e.type.size() + e.body.size();
    for (const auto& [k, v] : e.request_headers) cost += k.size() + v.size();
    for (const auto& [k, v] : e.headers) cost += k.size() + v.size();
    return cost;
}

uint64_t origin_caches_cost(const OriginCaches& store) {
    uint64_t total = 0;
    for (const auto& [name, entries] : store.caches)
        for (const auto& e : entries) total += cache_entry_cost(e);
    return total;
}

std::string cache_origin_dir_name(const std::string& key) {
    std::string out;
    for (const unsigned char c : key)
        out += (std::isalnum(c) || c == '.' || c == '-' || c == '_') ? static_cast<char>(c) : '_';
    return out.empty() ? std::string("_") : out;
}

struct CacheBinWriter {
    std::string out;
    void u64(uint64_t v) { for (int i = 0; i < 8; ++i) out += static_cast<char>((v >> (8 * i)) & 0xff); }
    void u32(uint32_t v) { for (int i = 0; i < 4; ++i) out += static_cast<char>((v >> (8 * i)) & 0xff); }
    void u8(uint8_t v) { out += static_cast<char>(v); }
    void str(const std::string& s) { u64(s.size()); out += s; }
    void headers(const std::unordered_map<std::string, std::string>& h) {
        u64(h.size());
        for (const auto& [k, v] : h) { str(k); str(v); }
    }
};

struct CacheBinReader {
    const std::string& data;
    size_t pos = 0;
    bool ok = true;
    uint64_t u64() {
        if (pos + 8 > data.size()) { ok = false; return 0; }
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(static_cast<unsigned char>(data[pos + i])) << (8 * i);
        pos += 8;
        return v;
    }
    uint32_t u32() {
        if (pos + 4 > data.size()) { ok = false; return 0; }
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(static_cast<unsigned char>(data[pos + i])) << (8 * i);
        pos += 4;
        return v;
    }
    uint8_t u8() {
        if (pos + 1 > data.size()) { ok = false; return 0; }
        return static_cast<unsigned char>(data[pos++]);
    }
    std::string str() {
        const uint64_t n = u64();
        if (!ok || n > data.size() - pos) { ok = false; return {}; }
        std::string s = data.substr(pos, static_cast<size_t>(n));
        pos += static_cast<size_t>(n);
        return s;
    }
    bool headers(std::unordered_map<std::string, std::string>& h) {
        const uint64_t n = u64();
        for (uint64_t i = 0; i < n && ok; ++i) {
            std::string k = str();
            std::string v = str();
            if (ok) h[k] = std::move(v);
        }
        return ok;
    }
};

std::string serialize_origin_caches(const std::string& key, const OriginCaches& store) {
    CacheBinWriter w;
    w.out = "LBC1";
    w.str(key);
    w.u64(store.order.size());
    const std::vector<CacheEntryData> empty;
    for (const std::string& name : store.order) {
        w.str(name);
        const auto it = store.caches.find(name);
        const auto& entries = it != store.caches.end() ? it->second : empty;
        w.u64(entries.size());
        for (const auto& e : entries) {
            w.str(e.method);
            w.str(e.url);
            w.u32(static_cast<uint32_t>(e.status));
            w.str(e.status_text);
            w.str(e.response_url);
            w.str(e.type);
            w.u8(e.body_present ? 1 : 0);
            w.str(e.body);
            w.headers(e.request_headers);
            w.headers(e.headers);
        }
    }
    return w.out;
}

bool parse_origin_caches(const std::string& bytes, std::string& key_out, OriginCaches& store_out) {
    if (bytes.size() < 4 || bytes.compare(0, 4, "LBC1") != 0) return false;
    CacheBinReader r{bytes};
    r.pos = 4;
    key_out = r.str();
    const uint64_t caches = r.u64();
    for (uint64_t c = 0; c < caches && r.ok; ++c) {
        std::string name = r.str();
        const uint64_t n = r.u64();
        std::vector<CacheEntryData> entries;
        for (uint64_t i = 0; i < n && r.ok; ++i) {
            CacheEntryData e;
            e.method = r.str();
            e.url = r.str();
            e.status = static_cast<int>(r.u32());
            e.status_text = r.str();
            e.response_url = r.str();
            e.type = r.str();
            e.body_present = r.u8() != 0;
            e.body = r.str();
            r.headers(e.request_headers);
            r.headers(e.headers);
            if (r.ok) entries.push_back(std::move(e));
        }
        if (r.ok) {
            store_out.order.push_back(name);
            store_out.caches[name] = std::move(entries);
        }
    }
    return r.ok;
}

void persist_origin_caches_snapshot(const std::string& key, const OriginCaches& snapshot) {
    const std::string& dir = cache_persist_dir();
    if (dir.empty()) return;
    std::error_code ec;
    const std::filesystem::path origin_dir =
        std::filesystem::path(dir) / cache_origin_dir_name(key);
    std::filesystem::create_directories(origin_dir, ec);
    const std::string contents = serialize_origin_caches(key, snapshot);
    const std::filesystem::path target = origin_dir / "caches.bin";
    const std::filesystem::path tmp = origin_dir / "caches.bin.tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }
    std::filesystem::rename(tmp, target, ec);
}

void persist_origin_caches(const std::string& key) {
    if (cache_persist_dir().empty()) return;
    OriginCaches snapshot;
    {
        std::lock_guard<std::mutex> lock(registry_mutex());
        const auto it = registry().find(key);
        if (it != registry().end() && it->second) snapshot = *it->second;
    }
    persist_origin_caches_snapshot(key, snapshot);
}

void restore_origin_caches_snapshot(const std::string& origin, const OriginCaches& snapshot) {
    const auto store = origin_caches(origin);
    {
        std::lock_guard<std::mutex> lock(registry_mutex());
        *store = snapshot;
    }
    persist_origin_caches_snapshot(origin, snapshot);
}

void load_persisted_origin_caches(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return;
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string key;
    OriginCaches store;
    if (!parse_origin_caches(bytes, key, store)) return;
    std::lock_guard<std::mutex> lock(registry_mutex());
    registry()[key] = std::make_shared<OriginCaches>(std::move(store));
}

void load_all_persisted_caches() {
    const std::string& dir = cache_persist_dir();
    if (dir.empty()) return;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_directory(ec)) load_persisted_origin_caches(entry.path() / "caches.bin");
    }
}

JsValue cache_quota_error() {
    return make_dom_exception(dom::current_realm(), "QuotaExceededError",
                              "The origin's cache storage quota has been exceeded.");
}

struct Query {
    std::string method{"GET"};
    std::string url;
    std::unordered_map<std::string, std::string> headers;
    bool ignore_search{false};
    bool ignore_method{false};
    bool ignore_vary{false};
    bool prefix_match{false};
};

bool vary_matches(const CacheEntryData& entry, const Query& query) {
    const std::string* vary = header_get(entry.headers, "vary");
    if (!vary) return true;
    size_t pos = 0;
    while (pos <= vary->size()) {
        const size_t comma = vary->find(',', pos);
        const std::string field = to_lower(trim_ows(std::string_view(*vary).substr(
            pos, comma == std::string::npos ? std::string_view::npos : comma - pos)));
        if (!field.empty()) {
            if (field == "*") return false;
            const std::string* stored = header_get(entry.request_headers, field);
            const std::string* asked = header_get(query.headers, field);
            if ((stored ? *stored : std::string()) != (asked ? *asked : std::string()))
                return false;
        }
        if (comma == std::string::npos) break;
        pos = comma + 1;
    }
    return true;
}

bool entry_matches(const CacheEntryData& entry, const Query& query) {
    if (!query.ignore_method && entry.method != query.method) return false;
    std::string entry_url = entry.url;
    std::string query_url = query.url;
    if (query.ignore_search) {
        entry_url = strip_search(entry_url);
        query_url = strip_search(query_url);
    }
    if (query.prefix_match) {
        if (entry_url.size() < query_url.size() ||
            entry_url.compare(0, query_url.size(), query_url) != 0)
            return false;
    } else if (entry_url != query_url) {
        return false;
    }
    if (!query.ignore_vary && !vary_matches(entry, query)) return false;
    return true;
}

std::vector<CacheEntryData> entries_snapshot(const std::string& origin, const std::string& name) {
    const auto store = origin_caches(origin);
    std::lock_guard<std::mutex> lock(registry_mutex());
    const auto it = store->caches.find(name);
    return it == store->caches.end() ? std::vector<CacheEntryData>{} : it->second;
}

std::vector<std::string> cache_names(const std::string& origin) {
    const auto store = origin_caches(origin);
    std::lock_guard<std::mutex> lock(registry_mutex());
    return store->order;
}

bool store_entry(const std::string& origin, const std::string& name, CacheEntryData entry) {
    const auto store = origin_caches(origin);
    const uint64_t incoming = cache_entry_cost(entry);
    OriginCaches snapshot;
    {
        std::lock_guard<std::mutex> lock(registry_mutex());
        auto& entries = store->caches[name];
        uint64_t replaced = 0;
        for (const auto& e : entries)
            if (e.method == entry.method && e.url == entry.url) replaced += cache_entry_cost(e);
        if (origin_caches_cost(*store) - replaced + incoming > cache_origin_limit_bytes())
            return false;
        // Putting replaces the entry with the same method and URL (the
        // spec's first step), and the replacement goes at the end.
        entries.erase(std::remove_if(entries.begin(), entries.end(),
                                     [&](const CacheEntryData& e) {
                                         return e.method == entry.method && e.url == entry.url;
                                     }),
                      entries.end());
        entries.push_back(std::move(entry));
        snapshot = *store;
    }
    persist_origin_caches_snapshot(origin, snapshot);
    return true;
}

JsValue type_error_value(const std::string& message) {
    return js_make_error(JsErrorKind::TypeError, message);
}

JsValue rejected_type(const std::string& message) {
    return Promise::make_rejected(type_error_value(message));
}

JsValue rejected_throw(const JsThrow& err) {
    return Promise::make_rejected(err.value);
}

bool option_bool(const JsValue& options, const char* name) {
    if (!options.is_object()) return false;
    return options.get_property(name).is_truthy();
}

Query parse_options(const JsValue& options) {
    Query q;
    q.ignore_search = option_bool(options, "ignoreSearch");
    q.ignore_method = option_bool(options, "ignoreMethod");
    q.ignore_vary = option_bool(options, "ignoreVary");
    q.prefix_match = option_bool(options, "prefixMatch");
    return q;
}

std::shared_ptr<RequestObject> normalize_request(const JsValue& input,
                                                 const ResourceRequestContext& context) {
    auto req = RequestObject::construct({input}, context);
    req->url = strip_fragment(req->url);
    return req;
}

Query query_from(const std::shared_ptr<RequestObject>& req, const JsValue& options) {
    Query q = parse_options(options);
    q.method = req->method;
    q.url = req->url;
    if (req->headers) q.headers = req->headers->map;
    return q;
}

JsValue response_js(const CacheEntryData& entry) {
    return ResponseObject::create_js_instance(
        entry.body_present ? entry.body : std::string(), entry.status, entry.status_text,
        entry.headers, entry.response_url, entry.type);
}

JsValue request_js(const CacheEntryData& entry) {
    auto req = std::make_shared<RequestObject>();
    req->url = entry.url;
    req->method = entry.method;
    req->headers = std::make_shared<HeadersObject>();
    req->headers->map = entry.request_headers;
    return RequestObject::create_js_instance(std::move(req));
}

struct ResponseParts {
    int status{200};
    std::string status_text{"OK"};
    std::string url;
    std::string type{"default"};
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    bool body_present{true};
};

// The checks `put` and `add` share, in the spec's order. Returns the
// TypeError message, or empty when the response may be stored.
std::string response_rejection(const ResponseObject& response) {
    if (response.status == 206)
        return "Failed to execute 'put' on 'Cache': response status is 206 (Partial Content).";
    if (!response.body || response.body->unusable())
        return "Failed to execute 'put' on 'Cache': Response body is already used.";
    if (response.headers && vary_has_star(response.headers->map))
        return "Failed to execute 'put' on 'Cache': Response with Vary header * cannot be put in cache.";
    return {};
}

ResponseParts parts_of(const ResponseObject& response, std::string body) {
    ResponseParts parts;
    parts.status = response.status;
    parts.status_text = response.status_text;
    parts.url = response.url;
    parts.type = response.type;
    if (response.headers) parts.headers = response.headers->map;
    parts.body = std::move(body);
    parts.body_present = response.body && response.body->present;
    return parts;
}

// Hands back the response's parts: at once from its bytes, or once its
// stream has been read to the end. `keep` holds what the read captured.
void extract_parts(const JsValue& response_value, const std::shared_ptr<ResponseObject>& response,
                   std::function<void(bool stored, ResponseParts parts, JsValue reason)> done) {
    if (response->body->present && !response->body->stream.is_undefined()) {
        dom::read_all_bytes(response->body->stream, js_roots({response_value}),
                       [response, done](bool failed, const std::string& bytes, const JsValue& reason) {
                           if (failed) {
                               done(false, {}, reason);
                               return;
                           }
                           done(true, parts_of(*response, bytes), JsValue::make_undefined());
                       });
        return;
    }
    std::string bytes = response->body->present ? response->body->bytes : std::string();
    if (response->body->present) response->body->used = true;   // put reads it
    done(true, parts_of(*response, std::move(bytes)), JsValue::make_undefined());
}

CacheEntryData entry_from(const std::shared_ptr<RequestObject>& req, ResponseParts parts) {
    CacheEntryData entry;
    entry.method = req->method;
    entry.url = req->url;
    if (req->headers) entry.request_headers = req->headers->map;
    entry.status = parts.status;
    entry.status_text = std::move(parts.status_text);
    entry.response_url = std::move(parts.url);
    entry.type = std::move(parts.type);
    entry.headers = std::move(parts.headers);
    entry.body = std::move(parts.body);
    entry.body_present = parts.body_present;
    return entry;
}

class CacheExotic final : public JsExotic {
public:
    CacheExotic(std::string origin, std::string name)
        : origin(std::move(origin)), name(std::move(name)) {}
    std::string origin;
    std::string name;
};

class CacheStorageExotic final : public JsExotic {
public:
    explicit CacheStorageExotic(std::string origin) : origin(std::move(origin)) {}
    std::string origin;
};

std::shared_ptr<CacheExotic> cache_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<CacheExotic>(value.object_val->exotic);
}

std::shared_ptr<CacheStorageExotic> storage_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<CacheStorageExotic>(value.object_val->exotic);
}

void set_to_string_tag(JsValue& proto, const char* tag) {
    if (!proto.object_val) return;
    auto& slot = proto.object_val->properties.entry("@@\x01toStringTag");
    slot.second = JsValue::make_string(tag);
    slot.flags = PropertyMap::Configurable;
}

JsValue make_cache_js(const std::string& origin, const std::string& name, JsObject* proto) {
    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        inst.object_val->prototype = proto;
        inst.object_val->exotic = std::make_shared<CacheExotic>(origin, name);
    }
    return inst;
}

JsValue make_storage_js(const std::string& origin, JsObject* proto) {
    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        inst.object_val->prototype = proto;
        inst.object_val->exotic = std::make_shared<CacheStorageExotic>(origin);
    }
    return inst;
}

// The sequence<RequestInfo> of addAll: an array, or an array-like by
// length when there is one. Anything else is a TypeError, as the
// conversion in the spec's WebIDL says.
std::vector<JsValue> request_sequence(const JsValue& value) {
    if (value.is_array()) {
        std::vector<JsValue> out;
        for (const JsValue& element : value.array_elements()) out.push_back(element);
        return out;
    }
    if (value.is_object()) {
        JsValue length = value.get_property("length");
        if (length.type == JsType::Number && length.number_val >= 0 &&
            length.number_val == static_cast<double>(static_cast<size_t>(length.number_val))) {
            std::vector<JsValue> out;
            for (size_t i = 0; i < static_cast<size_t>(length.number_val); ++i)
                out.push_back(value.get_property(std::to_string(i)));
            return out;
        }
    }
    js_throw_type_error("Failed to execute 'addAll' on 'Cache': The provided value is not of type '(sequence<RequestInfo>)'.");
    return {};
}

} // namespace

void cache_storage_set_persistence_dir(std::string dir) {
    cache_persist_dir() = std::move(dir);
    if (cache_persist_dir().empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(cache_persist_dir(), ec);
    load_all_persisted_caches();
}

void cache_storage_reload_from_disk() {
    {
        std::lock_guard<std::mutex> lock(registry_mutex());
        registry().clear();
    }
    load_all_persisted_caches();
}

void cache_storage_set_origin_limit(uint64_t bytes) {
    cache_origin_limit_bytes() = bytes;
}

uint64_t cache_storage_origin_limit() {
    return cache_origin_limit_bytes();
}

std::string cache_origin_key(const std::string& url) {
    Url parsed;
    if (Url::parse(url, nullptr, parsed)) {
        const std::string origin = parsed.origin();
        if (origin != "null") return origin;
    }
    return url;
}

CacheStorageGlobals make_cache_storage_globals(
    std::string origin_key,
    std::function<ResourceRequestContext()> context_fn) {
    CacheStorageGlobals globals;

    JsValue cache_proto = JsValue::make_object();
    set_to_string_tag(cache_proto, "Cache");
    JsValue storage_proto = JsValue::make_object();
    set_to_string_tag(storage_proto, "CacheStorage");
    JsObject* cache_proto_obj = cache_proto.object_val;
    JsObject* storage_proto_obj = storage_proto.object_val;

    auto context = [context_fn]() { return context_fn ? context_fn() : ResourceRequestContext{}; };

    // ------------------------------------------------------------- Cache
    if (cache_proto_obj) {
        js_define_method(cache_proto_obj, "put", 2,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.put requires a Cache receiver.");
            if (args.size() < 2)
                return rejected_type("Failed to execute 'put' on 'Cache': 2 arguments required, but only " +
                                     std::to_string(args.size()) + " present.");
            std::shared_ptr<RequestObject> req;
            std::shared_ptr<ResponseObject> response;
            try {
                req = normalize_request(args[0], context());
                if (req->method != "GET")
                    return rejected_type("Failed to execute 'put' on 'Cache': Request method '" +
                                         req->method + "' is not supported.");
                response = ResponseObject::from_js_value(args[1]);
                if (!response)
                    return rejected_type("Failed to execute 'put' on 'Cache': parameter 2 is not of type 'Response'.");
                if (const std::string why = response_rejection(*response); !why.empty())
                    return rejected_type(why);
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
            auto pdata = std::make_shared<PromiseData>();
            JsValue promise = Promise::create_promise_instance(pdata);
            const std::string origin = self->origin, name = self->name;
            extract_parts(args[1], response,
                          [pdata, origin, name, req](bool stored, ResponseParts parts, const JsValue& reason) {
                              if (!stored) {
                                  Promise::reject(pdata, reason);
                                  return;
                              }
                              if (!store_entry(origin, name, entry_from(req, std::move(parts)))) {
                                  Promise::reject(pdata, cache_quota_error());
                                  return;
                              }
                              Promise::resolve(pdata, JsValue::make_undefined());
                          });
            return promise;
        });

        js_define_method(cache_proto_obj, "add", 1,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.add requires a Cache receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'add' on 'Cache': 1 argument required, but only 0 present.");
            std::shared_ptr<RequestObject> req;
            try {
                req = normalize_request(args[0], context());
                if (req->method != "GET")
                    return rejected_type("Failed to execute 'add' on 'Cache': Request method '" +
                                         req->method + "' is not supported.");
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
            auto pdata = std::make_shared<PromiseData>();
            JsValue promise = Promise::create_promise_instance(pdata);
            JsValue fetched = FetchAPI::fetch({args[0]}, context());
            const std::string origin = self->origin, name = self->name;
            Promise::subscribe(Promise::state_of(fetched),
                               [pdata, origin, name, req](bool rejected, const JsValue& value) {
                                   if (rejected) {
                                       Promise::reject(pdata, value);
                                       return;
                                   }
                                   const auto response = ResponseObject::from_js_value(value);
                                   if (!response) {
                                       Promise::reject(pdata, type_error_value(
                                           "Failed to execute 'add' on 'Cache': parameter 2 is not of type 'Response'."));
                                       return;
                                   }
                                   if (!response->ok) {
                                       Promise::reject(pdata, type_error_value(
                                           "Failed to execute 'add' on 'Cache': '" + req->url +
                                           "' failed with status " + std::to_string(response->status) + "."));
                                       return;
                                   }
                                   if (const std::string why = response_rejection(*response); !why.empty()) {
                                       Promise::reject(pdata, type_error_value(why));
                                       return;
                                   }
                                   extract_parts(value, response,
                                                 [pdata, origin, name, req](bool stored, ResponseParts parts, const JsValue& reason) {
                                                     if (!stored) {
                                                         Promise::reject(pdata, reason);
                                                         return;
                                                     }
                                                     if (!store_entry(origin, name, entry_from(req, std::move(parts)))) {
                                                         Promise::reject(pdata, cache_quota_error());
                                                         return;
                                                     }
                                                     Promise::resolve(pdata, JsValue::make_undefined());
                                                 });
                               },
                               js_roots({args[0]}));
            return promise;
        });

        js_define_method(cache_proto_obj, "addAll", 1,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.addAll requires a Cache receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'addAll' on 'Cache': 1 argument required, but only 0 present.");
            struct State {
                std::vector<JsValue> inputs;
                std::vector<std::shared_ptr<RequestObject>> requests;
                std::vector<std::pair<std::shared_ptr<RequestObject>, ResponseParts>> fetched;
                size_t next{0};
            };
            auto state = std::make_shared<State>();
            const ResourceRequestContext ctx = context();
            try {
                state->inputs = request_sequence(args[0]);
                for (const JsValue& input : state->inputs) {
                    auto req = normalize_request(input, ctx);
                    if (req->method != "GET")
                        return rejected_type("Failed to execute 'addAll' on 'Cache': Request method '" +
                                             req->method + "' is not supported.");
                    state->requests.push_back(std::move(req));
                }
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
            auto pdata = std::make_shared<PromiseData>();
            JsValue promise = Promise::create_promise_instance(pdata);
            const std::string origin = self->origin, name = self->name;
            // Fetch each in turn, store nothing yet: an addAll that fails
            // anywhere has put nothing, as the spec's fetch-all-first does.
            // The reactions outlive this call, so the step and the state
            // are shared, never captured by reference.
            auto step = std::make_shared<std::function<void()>>();
            *step = [state, pdata, origin, name, ctx, step]() {
                if (state->next >= state->inputs.size()) {
                    OriginCaches before;
                    const auto before_store = origin_caches(origin);
                    {
                        std::lock_guard<std::mutex> lock(registry_mutex());
                        before = *before_store;
                    }
                    bool stored_all = true;
                    for (auto& [req, parts] : state->fetched) {
                        if (!store_entry(origin, name, entry_from(req, std::move(parts)))) {
                            stored_all = false;
                            break;
                        }
                    }
                    if (!stored_all) {
                        restore_origin_caches_snapshot(origin, before);
                        Promise::reject(pdata, cache_quota_error());
                        return;
                    }
                    Promise::resolve(pdata, JsValue::make_undefined());
                    return;
                }
                const size_t index = state->next++;
                JsValue fetched = FetchAPI::fetch({state->inputs[index]}, ctx);
                Promise::subscribe(Promise::state_of(fetched),
                                   [state, pdata, index, step](bool rejected, const JsValue& value) {
                                       if (rejected) {
                                           Promise::reject(pdata, value);
                                           return;
                                       }
                                       const auto response = ResponseObject::from_js_value(value);
                                       const auto& req = state->requests[index];
                                       if (!response || !response->ok) {
                                           Promise::reject(pdata, type_error_value(
                                               "Failed to execute 'addAll' on 'Cache': '" + req->url +
                                               "' failed" +
                                               (response ? " with status " + std::to_string(response->status) : "") +
                                               "."));
                                           return;
                                       }
                                       if (const std::string why = response_rejection(*response); !why.empty()) {
                                           Promise::reject(pdata, type_error_value(why));
                                           return;
                                       }
                                       extract_parts(value, response,
                                                     [state, pdata, index, step, req](bool stored, ResponseParts parts, const JsValue& reason) {
                                                         if (!stored) {
                                                             Promise::reject(pdata, reason);
                                                             return;
                                                         }
                                                         state->fetched.emplace_back(req, std::move(parts));
                                                         (*step)();
                                                     });
                                   },
                                   js_roots({state->inputs[index]}));
            };
            (*step)();
            return promise;
        });

        js_define_method(cache_proto_obj, "match", 1,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.match requires a Cache receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'match' on 'Cache': 1 argument required, but only 0 present.");
            try {
                const auto req = normalize_request(args[0], context());
                const Query query = query_from(req, args.size() > 1 ? args[1] : JsValue::make_undefined());
                for (const CacheEntryData& entry : entries_snapshot(self->origin, self->name)) {
                    if (entry_matches(entry, query))
                        return Promise::make_resolved(response_js(entry));
                }
                return Promise::make_resolved(JsValue::make_undefined());
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
        });

        js_define_method(cache_proto_obj, "matchAll", 0,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.matchAll requires a Cache receiver.");
            const bool has_request = !args.empty() && !args[0].is_undefined();
            try {
                Query query;
                if (has_request) {
                    const auto req = normalize_request(args[0], context());
                    query = query_from(req, args.size() > 1 ? args[1] : JsValue::make_undefined());
                } else {
                    // No request: every entry, as if matched by an empty
                    // query -- URL and Vary both ignored, any method.
                    query.ignore_method = true;
                    query.ignore_vary = true;
                    query.prefix_match = true;
                    query.url = "";
                }
                std::vector<JsValue> out;
                for (const CacheEntryData& entry : entries_snapshot(self->origin, self->name)) {
                    if (entry_matches(entry, query)) out.push_back(response_js(entry));
                }
                return Promise::make_resolved(JsValue::make_array(out));
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
        });

        js_define_method(cache_proto_obj, "delete", 1,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.delete requires a Cache receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'delete' on 'Cache': 1 argument required, but only 0 present.");
            try {
                const auto req = normalize_request(args[0], context());
                const Query query = query_from(req, args.size() > 1 ? args[1] : JsValue::make_undefined());
                const auto store = origin_caches(self->origin);
                bool removed = false;
                OriginCaches snapshot;
                {
                    std::lock_guard<std::mutex> lock(registry_mutex());
                    const auto it = store->caches.find(self->name);
                    if (it != store->caches.end()) {
                        auto& entries = it->second;
                        for (auto e = entries.begin(); e != entries.end(); ++e) {
                            if (entry_matches(*e, query)) {
                                entries.erase(e);
                                removed = true;
                                break;
                            }
                        }
                    }
                    if (removed) snapshot = *store;
                }
                if (removed) persist_origin_caches_snapshot(self->origin, snapshot);
                return Promise::make_resolved(JsValue::make_boolean(removed));
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
        });

        js_define_method(cache_proto_obj, "keys", 0,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = cache_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: Cache.prototype.keys requires a Cache receiver.");
            const bool has_request = !args.empty() && !args[0].is_undefined();
            try {
                Query query;
                if (has_request) {
                    const auto req = normalize_request(args[0], context());
                    query = query_from(req, args.size() > 1 ? args[1] : JsValue::make_undefined());
                } else {
                    query.ignore_method = true;
                    query.ignore_vary = true;
                    query.prefix_match = true;
                    query.url = "";
                }
                std::vector<JsValue> out;
                for (const CacheEntryData& entry : entries_snapshot(self->origin, self->name)) {
                    if (entry_matches(entry, query)) out.push_back(request_js(entry));
                }
                return Promise::make_resolved(JsValue::make_array(out));
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
        });
    }

    // --------------------------------------------------------- CacheStorage
    if (storage_proto_obj) {
        js_define_method(storage_proto_obj, "open", 1,
                         [cache_proto_obj](const std::vector<JsValue>& args) -> JsValue {
            const auto self = storage_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: CacheStorage.prototype.open requires a CacheStorage receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'open' on 'CacheStorage': 1 argument required, but only 0 present.");
            const std::string name = js_to_string(args[0]);
            const auto store = origin_caches(self->origin);
            bool created = false;
            {
                std::lock_guard<std::mutex> lock(registry_mutex());
                if (!store->caches.count(name)) {
                    store->caches.emplace(name, std::vector<CacheEntryData>{});
                    store->order.push_back(name);
                    created = true;
                }
            }
            if (created) persist_origin_caches(self->origin);
            return Promise::make_resolved(make_cache_js(self->origin, name, cache_proto_obj));
        });

        js_define_method(storage_proto_obj, "has", 1, [](const std::vector<JsValue>& args) -> JsValue {
            const auto self = storage_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: CacheStorage.prototype.has requires a CacheStorage receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'has' on 'CacheStorage': 1 argument required, but only 0 present.");
            const std::string name = js_to_string(args[0]);
            const auto store = origin_caches(self->origin);
            std::lock_guard<std::mutex> lock(registry_mutex());
            return Promise::make_resolved(JsValue::make_boolean(store->caches.count(name) != 0));
        });

        js_define_method(storage_proto_obj, "delete", 1, [](const std::vector<JsValue>& args) -> JsValue {
            const auto self = storage_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: CacheStorage.prototype.delete requires a CacheStorage receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'delete' on 'CacheStorage': 1 argument required, but only 0 present.");
            const std::string name = js_to_string(args[0]);
            const auto store = origin_caches(self->origin);
            bool existed = false;
            {
                std::lock_guard<std::mutex> lock(registry_mutex());
                existed = store->caches.erase(name) != 0;
                if (existed) {
                    auto& order = store->order;
                    order.erase(std::remove(order.begin(), order.end(), name), order.end());
                }
            }
            if (existed) persist_origin_caches(self->origin);
            return Promise::make_resolved(JsValue::make_boolean(existed));
        });

        js_define_method(storage_proto_obj, "keys", 0, [](const std::vector<JsValue>&) -> JsValue {
            const auto self = storage_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: CacheStorage.prototype.keys requires a CacheStorage receiver.");
            std::vector<JsValue> out;
            for (const std::string& name : cache_names(self->origin))
                out.push_back(JsValue::make_string(name));
            return Promise::make_resolved(JsValue::make_array(out));
        });

        js_define_method(storage_proto_obj, "match", 1,
                         [context](const std::vector<JsValue>& args) -> JsValue {
            const auto self = storage_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: CacheStorage.prototype.match requires a CacheStorage receiver.");
            if (args.empty())
                return rejected_type("Failed to execute 'match' on 'CacheStorage': 1 argument required, but only 0 present.");
            try {
                const auto req = normalize_request(args[0], context());
                const Query query = query_from(req, args.size() > 1 ? args[1] : JsValue::make_undefined());
                for (const std::string& name : cache_names(self->origin)) {
                    for (const CacheEntryData& entry : entries_snapshot(self->origin, name)) {
                        if (entry_matches(entry, query))
                            return Promise::make_resolved(response_js(entry));
                    }
                }
                return Promise::make_resolved(JsValue::make_undefined());
            } catch (const JsThrow& err) {
                return rejected_throw(err);
            }
        });
    }

    // Constructors: illegal, as in a browser.
    JsValue storage_ctor = js_make_native("CacheStorage", 0, [](const std::vector<JsValue>&) -> JsValue {
        js_throw_type_error("Illegal constructor");
        return JsValue::make_undefined();
    });
    storage_ctor.set_property("prototype", storage_proto);
    storage_ctor.set_payload_captured({storage_proto, cache_proto});
    if (storage_proto_obj) js_define_hidden(storage_proto_obj, "constructor", storage_ctor);

    JsValue cache_ctor = js_make_native("Cache", 0, [](const std::vector<JsValue>&) -> JsValue {
        js_throw_type_error("Illegal constructor");
        return JsValue::make_undefined();
    });
    cache_ctor.set_property("prototype", cache_proto);
    cache_ctor.set_payload_captured({cache_proto, storage_proto});
    if (cache_proto_obj) js_define_hidden(cache_proto_obj, "constructor", cache_ctor);

    globals.caches = make_storage_js(origin_key, storage_proto_obj);
    globals.storage_ctor = storage_ctor;
    globals.cache_ctor = cache_ctor;
    return globals;
}

} // namespace litebird
