#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace litebird {

class AbortSignal;

enum class HeadersGuard {
    None,
    Request,
    RequestNoCors,
    Response,  // a response's own headers: `set-cookie` is forbidden to script
    /// Response.error() and Response.redirect(): every change throws a TypeError
    /// (Fetch §5.5, the headers guard "immutable").
    Immutable
};

class HeadersObject {
public:
    /// The header list (Fetch §2.2.2): lowercase name and value, in the order
    /// they were appended. A list and not a map because `set-cookie` keeps one
    /// entry per value -- iteration is the only door that sees them apart, and
    /// `get` joins them with the others, as the standard says.
    std::vector<std::pair<std::string, std::string>> list;
    HeadersGuard guard{HeadersGuard::None};

    /// The combined view the network layer wants: one entry per name, values
    /// joined with ", " (which is also what `get` answers).
    std::unordered_map<std::string, std::string> to_map() const;
    /// The reverse, for the paths that hand a map in (a cache entry, a worker's
    /// message): one entry per name, read back as one value.
    void assign_from_map(const std::unordered_map<std::string, std::string>& entries);

    void set(std::string name, std::string val);
    void append(std::string name, std::string val);
    bool has(std::string_view name) const;
    std::string get(std::string_view name) const;
    /// `getSetCookie()`: the `set-cookie` values, one per entry, in order.
    std::vector<std::string> get_set_cookie() const;
    void remove(std::string_view name);
    /// Sort and combine (§2.2.2): names sorted, values joined with ", " --
    /// except `set-cookie`, whose entries stay apart. This is the list an
    /// iterator walks, and it is recomputed on every step so that a header
    /// added or removed while a script iterates is seen as the standard's
    /// iterator sees it.
    std::vector<std::pair<std::string, std::string>> sorted_combined() const;

    static bool is_valid_header_name(std::string_view name);
    static bool is_forbidden_request_header(std::string_view name, std::string_view value = "");
    static bool is_no_cors_safelisted_request_header(std::string_view name, std::string_view value);

    static void extract_headers_init(
        const JsValue& init,
        std::unordered_map<std::string, std::string>& out
    );
    static void fill_headers_init(const JsValue& init, HeadersObject& target);
    static JsValue create_js_instance(
        const std::unordered_map<std::string, std::string>& init = {},
        HeadersGuard guard = HeadersGuard::None
    );
    static JsValue create_js_instance(std::shared_ptr<HeadersObject> existing);
    static JsValue create_constructor();
};

/// The body of a Request or a Response (Fetch §2.2.4, §5.3). It is a string
/// until a script asks for `body`, or is given a stream to begin with; from
/// then on the stream is the body and `bytes` is not read again.
struct FetchBody {
    bool present{false};        // false: a null body
    std::string bytes;
    std::string mime_type;
    JsValue stream;             // undefined until there is one
    bool used{false};           // the bytes were taken

    /// `bodyUsed`: something was read from it.
    bool disturbed() const;
    /// Disturbed or locked: it can be neither read nor cloned.
    bool unusable() const;
    /// `body`: null, or the stream, the same one every time.
    JsValue stream_value();
    /// Another body with the same content; this one stays readable.
    FetchBody clone();
    /// Takes the content away into another body, for `new Request(request)`.
    FetchBody take();
};

class ResponseObject {
public:
    int status{200};
    std::string status_text{"OK"};
    bool ok{true};
    std::string url;
    std::shared_ptr<FetchBody> body;
    std::shared_ptr<HeadersObject> headers;
    std::string type{"default"};

    static std::shared_ptr<ResponseObject> from_js_value(const JsValue& val);
    /// The script object of a response that is complete but for `ok`.
    static JsValue create_js_instance(std::shared_ptr<ResponseObject> response);

    static JsValue create_js_instance(
        const std::string& body = "",
        int status = 200,
        const std::string& status_text = "OK",
        const std::unordered_map<std::string, std::string>& headers = {},
        const std::string& url = "",
        const std::string& type = "default"
    );
    /// `context_fn` gives the page's base URL, which `Response.redirect` resolves
    /// its URL against (the same context a `Request` is made in).
    static JsValue create_constructor(std::function<ResourceRequestContext()> context_fn = {});
};

class RequestObject {
public:
    std::string url;
    std::string method{"GET"};
    std::shared_ptr<HeadersObject> headers;
    JsValue headers_js;
    std::shared_ptr<FetchBody> body{std::make_shared<FetchBody>()};
    std::string mode{"cors"};
    std::string credentials{"same-origin"};
    std::string cache{"default"};
    std::string redirect{"follow"};
    std::string referrer{"about:client"};
    std::string referrer_policy;
    std::string integrity;
    bool keepalive{false};
    std::string destination;
    std::shared_ptr<AbortSignal> signal;
    JsValue signal_js;

    static std::shared_ptr<RequestObject> from_js_value(const JsValue& val);
    static std::shared_ptr<RequestObject> construct(
        const std::vector<JsValue>& args,
        const ResourceRequestContext& context
    );
    static JsValue create_js_instance(
        std::shared_ptr<RequestObject> req,
        JsObject* proto_override = nullptr
    );
    static JsValue create_constructor(
        std::function<ResourceRequestContext()> context_fn = {}
    );
};

class FetchAPI {
public:
    /// The context is the document's, supplied by the host when the global
    /// fetch is installed. There is no default that reads local paths.
    static JsValue fetch(const std::vector<JsValue>& args,
                         const ResourceRequestContext& context);
};

} // namespace litebird
