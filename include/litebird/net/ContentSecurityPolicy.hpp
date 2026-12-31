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
        UnsafeHashes,
        StrictDynamic,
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

/// A CSP3 violation record emitted for enforced blocks and report-only checks.
struct CspViolation {
    std::string document_uri;
    std::string blocked_uri;
    std::string violated_directive;
    std::string effective_directive;
    std::string original_policy;
    std::string disposition;  ///< "enforce" or "report"
};

/// One parsed CSP policy (a map of directive name -> source list).
/// Per CSP3 §2.2.1, when a directive appears more than once in a policy,
/// the first occurrence wins.
struct CspPolicy {
    std::string original_policy;
    std::vector<std::pair<std::string, std::vector<CspSource>>> directives;
    std::vector<std::string> report_uris;
    std::vector<std::string> report_to_groups;
    std::vector<std::string> sandbox_tokens;
    bool has_sandbox{false};

    const std::vector<CspSource>* find(std::string_view name) const;
};

/// A list of enforced and report-only Content-Security-Policy policies (from
/// HTTP `Content-Security-Policy` / `Content-Security-Policy-Report-Only`
/// headers and `<meta http-equiv="Content-Security-Policy">` elements).
/// Per CSP3 §3.1 / §6.7, every enforced policy in the list must allow a
/// request or inline execution; report-only policies never block and only
/// emit violations with `disposition == "report"`.
class ContentSecurityPolicy {
public:
    /// Parses a `Content-Security-Policy` HTTP header value (comma-separated
    /// policy list) and appends each non-empty enforced policy to this list.
    void add_header(std::string_view header_value);

    /// Parses a `Content-Security-Policy-Report-Only` HTTP header value
    /// (comma-separated policy list) and appends each non-empty report-only
    /// policy to this list.
    void add_report_only_header(std::string_view header_value);

    /// Parses all `content-security-policy` and
    /// `content-security-policy-report-only` headers from `header_list`
    /// (falling back to `headers` when `header_list` is empty).
    void add_headers(const std::vector<std::pair<std::string, std::string>>& header_list,
                     const std::unordered_map<std::string, std::string>& headers);

    /// Parses a `<meta http-equiv="Content-Security-Policy" content="...">`
    /// value. Per CSP3 §4.2, `frame-ancestors`, `report-uri`, and `sandbox`
    /// directives are ignored in `<meta>` policies.
    void add_meta(std::string_view content);

    /// Clears all enforced and report-only policies (e.g., on document reset).
    void clear() {
        m_policies.clear();
        m_report_only_policies.clear();
    }

    /// True when neither enforced nor report-only policies are present.
    bool empty() const { return m_policies.empty() && m_report_only_policies.empty(); }

    /// True when at least one enforced policy is present.
    bool has_enforced() const { return !m_policies.empty(); }

    /// True when at least one report-only policy is present.
    bool has_report_only() const { return !m_report_only_policies.empty(); }

    /// Number of enforced policies.
    std::size_t size() const { return m_policies.size(); }

    /// Number of report-only policies.
    std::size_t report_only_size() const { return m_report_only_policies.size(); }

    /// Checks whether every enforced policy allows loading `target_url` for
    /// `directive` (e.g. `"script-src-elem"`, `"style-src-elem"`, `"img-src"`,
    /// `"connect-src"`, `"frame-src"`, `"form-action"`, `"base-uri"`),
    /// evaluated against `document_url` and an optional element `nonce`.
    /// When `violations` is non-null, appends one `CspViolation` for each
    /// violated enforced policy (`"enforce"`) and each violated report-only
    /// policy (`"report"`). Report-only violations never cause `false`.
    /// When `parser_inserted` is `false` on a script directive, CSP3 §6.7.2.3
    /// `'strict-dynamic'` allows the dynamically created script request without
    /// a nonce.
    bool allows_url(std::string_view directive,
                    std::string_view target_url,
                    std::string_view document_url,
                    std::string_view nonce = {},
                    std::vector<CspViolation>* violations = nullptr,
                    bool parser_inserted = true) const;

    /// Checks whether every enforced policy allows executing an inline
    /// `<script>` (`"script-src-elem"`) or inline `<style>`
    /// (`"style-src-elem"`) with an optional element `nonce` attribute.
    bool allows_inline(std::string_view directive,
                       std::string_view nonce = {},
                       std::vector<CspViolation>* violations = nullptr) const;

    /// Checks whether every enforced policy allows executing an inline
    /// `<script>` (`"script-src-elem"`) or inline `<style>`
    /// (`"style-src-elem"`) with body `content` and an optional element
    /// `nonce` attribute. Matches CSP3 `'sha256-...'`, `'sha384-...'`, and
    /// `'sha512-...'` hash sources against `content` (CSP3 §6.7.2.3).
    bool allows_inline_content(std::string_view directive,
                               std::string_view content,
                               std::string_view nonce = {},
                               std::vector<CspViolation>* violations = nullptr) const;

    /// Checks whether every enforced policy allows `eval()` / `new Function()`
    /// (checks `script-src` -> `default-src` for `'unsafe-eval'`).
    bool allows_eval(std::vector<CspViolation>* violations = nullptr) const;

    /// True when any enforced policy specifies `upgrade-insecure-requests`
    /// (W3C Upgrade Insecure Requests §3). Report-only policies never trigger
    /// upgrades.
    bool upgrades_insecure_requests() const;

    /// True when any enforced policy specifies `block-all-mixed-content`
    /// (W3C Mixed Content §3).
    bool blocks_all_mixed_content() const;

    /// Upgrades `http://` -> `https://` and `ws://` -> `wss://` when
    /// `upgrades_insecure_requests()` is true; otherwise returns `url`
    /// unchanged.
    std::string upgrade_insecure_url(std::string_view url) const;

    /// Checks whether every enforced policy allows an inline event-handler
    /// (`"script-src-attr"`) or inline style attribute (`"style-src-attr"`)
    /// with body `content`. Matching CSP3 hashes allow the attribute only when
    /// `'unsafe-hashes'` is also present (CSP3 §6.7.2.3).
    bool allows_inline_attr_content(std::string_view directive,
                                    std::string_view content,
                                    std::vector<CspViolation>* violations = nullptr) const;

    /// Checks whether every enforced policy allows `document_url` to be framed
    /// by `ancestor_url` (`frame-ancestors`, CSP3 §6.5). Does not fall back to
    /// `default-src` and is ignored in `<meta>` policies.
    bool allows_frame_ancestor(std::string_view ancestor_url,
                               std::string_view document_url,
                               std::vector<CspViolation>* violations = nullptr) const;

    /// Checks every ancestor URL in `ancestor_urls` against `frame-ancestors`.
    bool allows_frame_ancestors(const std::vector<std::string_view>& ancestor_urls,
                                std::string_view document_url,
                                std::vector<CspViolation>* violations = nullptr) const;

    /// Returns all `report-uri` targets declared by enforced policies.
    std::vector<std::string> report_uris() const;

    /// Returns all `report-to` group names declared by enforced policies.
    std::vector<std::string> report_to_groups() const;

    /// True when any enforced policy specifies a `sandbox` directive (CSP3 §6.6).
    bool has_sandbox() const;

    /// Returns the lowercased `sandbox` allowance tokens from enforced policies.
    std::vector<std::string> sandbox_tokens() const;

    /// Serializes a `CspViolation` as a W3C CSP Level 3 `{"csp-report": {...}}`
    /// JSON payload (CSP3 §5.5).
    static std::string format_violation_report_json(const CspViolation& violation,
                                                    std::string_view referrer = {},
                                                    int status_code = 0);

private:
    std::vector<CspPolicy> m_policies;
    std::vector<CspPolicy> m_report_only_policies;
};

}  // namespace litebird
