#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace litebird {

/// A parsed W3C Content-Security-Policy (CSP Level 3) source expression.
struct CspSource {
    enum class Kind {
        None,
        Self,
        Wildcard,
        UnsafeInline,
        UnsafeEval,
        Nonce,
        Hash,
        Scheme,
        Host
    };

    Kind kind{Kind::None};
    std::string scheme;   ///< lowercase, no colon (empty if omitted on Host)
    std::string host;     ///< lowercase; may be "*" or start with "*."
    int port{-1};         ///< -1 omitted, -2 wildcard "*", or 0..65535
    std::string path;     ///< empty if omitted; trailing "/" means directory prefix
    std::string token;    ///< nonce value (case-sensitive) or hash token
};

/// One parsed CSP policy (a map of directive name -> source list).
/// Per CSP3 §2.2.1, when a directive appears more than once in a policy,
/// the first occurrence wins.
struct CspPolicy {
    std::vector<std::pair<std::string, std::vector<CspSource>>> directives;

    const std::vector<CspSource>* find(std::string_view name) const;
};

/// A list of enforced Content-Security-Policy policies (from HTTP
/// `Content-Security-Policy` headers and `<meta http-equiv=...>` elements).
/// Per CSP3 §3.1 / §6.7, every policy in the list must allow a request or
/// inline execution; an empty list allows everything.
class ContentSecurityPolicy {
public:
    /// Parses a `Content-Security-Policy` HTTP header value (comma-separated
    /// policy list) and appends each non-empty policy to this list.
    void add_header(std::string_view header_value);

    /// Parses all `content-security-policy` headers from `header_list`
    /// (falling back to `headers` when `header_list` is empty).
    void add_headers(const std::vector<std::pair<std::string, std::string>>& header_list,
                     const std::unordered_map<std::string, std::string>& headers);

    /// Parses a `<meta http-equiv="Content-Security-Policy" content="...">`
    /// value. Per CSP3 §4.2, `frame-ancestors`, `report-uri`, and `sandbox`
    /// directives are ignored in `<meta>` policies.
    void add_meta(std::string_view content);

    /// Clears all policies (e.g., on document reset).
    void clear() { m_policies.clear(); }

    /// True when no CSP policy is enforced.
    bool empty() const { return m_policies.empty(); }

    /// Number of enforced policies.
    std::size_t size() const { return m_policies.size(); }

    /// Checks whether every enforced policy allows loading `target_url` for
    /// `directive` (e.g. `"script-src-elem"`, `"style-src-elem"`, `"img-src"`,
    /// `"connect-src"`, `"frame-src"`, `"base-uri"`), evaluated against
    /// `document_url` and an optional element `nonce` attribute.
    bool allows_url(std::string_view directive,
                    std::string_view target_url,
                    std::string_view document_url,
                    std::string_view nonce = {}) const;

    /// Checks whether every enforced policy allows executing an inline
    /// `<script>` (`"script-src-elem"`) or inline `<style>`
    /// (`"style-src-elem"`) with an optional element `nonce` attribute.
    bool allows_inline(std::string_view directive,
                       std::string_view nonce = {}) const;

    /// Checks whether every enforced policy allows `eval()` / `new Function()`
    /// (checks `script-src` -> `default-src` for `'unsafe-eval'`).
    bool allows_eval() const;

private:
    std::vector<CspPolicy> m_policies;
};

}  // namespace litebird
