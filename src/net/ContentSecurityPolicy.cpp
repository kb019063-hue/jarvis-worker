#include "litebird/net/ContentSecurityPolicy.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <cctype>
#include <limits>

namespace litebird {
namespace {

bool is_ascii_ws(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

std::string_view trim_ws(std::string_view s) {
    while (!s.empty() && is_ascii_ws(s.front())) s.remove_prefix(1);
    while (!s.empty() && is_ascii_ws(s.back())) s.remove_suffix(1);
    return s;
}

std::string to_lower_ascii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

bool starts_with_icase(std::string_view s, std::string_view prefix) {
    if (s.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        char a = s[i];
        char b = prefix[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
        if (a != b) return false;
    }
    return true;
}

int default_port_for(std::string_view scheme) {
    if (scheme == "http" || scheme == "ws") return 80;
    if (scheme == "https" || scheme == "wss") return 443;
    if (scheme == "ftp") return 21;
    return -1;
}

int effective_port(const Url& u) {
    return u.port >= 0 ? u.port : default_port_for(u.scheme);
}

bool is_network_scheme(std::string_view scheme) {
    return scheme == "http" || scheme == "https" || scheme == "ws" || scheme == "wss" || scheme == "ftp";
}

bool scheme_matches(std::string_view expr_scheme, std::string_view target_scheme, bool allow_ws_upgrade) {
    if (expr_scheme == target_scheme) return true;
    // CSP3 §6.7.2.2 / §6.7.2.5: secure/websocket upgrades.
    if (expr_scheme == "http" && target_scheme == "https") return true;
    if (expr_scheme == "ws" && target_scheme == "wss") return true;
    if (allow_ws_upgrade) {
        if (expr_scheme == "http" && (target_scheme == "ws" || target_scheme == "wss")) return true;
        if (expr_scheme == "https" && target_scheme == "wss") return true;
    }
    return false;
}

bool host_matches(std::string_view expr_host, std::string_view target_host) {
    if (expr_host == "*") return true;
    if (expr_host.size() >= 2 && expr_host[0] == '*' && expr_host[1] == '.') {
        const std::string_view suffix = expr_host.substr(1);  // ".example.com"
        if (target_host.size() <= suffix.size()) return false;
        return target_host.compare(target_host.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    return expr_host == target_host;
}

int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

std::string percent_decode(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            const int hi = hex_digit(s[i + 1]);
            const int lo = hex_digit(s[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

std::string target_path_of(const Url& u) {
    if (u.opaque_path) return u.opaque;
    if (u.path.empty()) return "/";
    std::string out;
    for (const auto& seg : u.path) {
        out.push_back('/');
        out += seg;
    }
    return out;
}

bool path_matches(std::string_view expr_path, const Url& target) {
    if (expr_path.empty() || expr_path == "/") return true;
    const std::string decoded_expr = percent_decode(expr_path);
    const std::string decoded_target = percent_decode(target_path_of(target));
    if (decoded_expr.back() == '/') {
        return decoded_target.size() >= decoded_expr.size() &&
               decoded_target.compare(0, decoded_expr.size(), decoded_expr) == 0;
    }
    return decoded_target == decoded_expr;
}

bool is_valid_scheme_name(std::string_view s) {
    if (s.empty() || !std::isalpha(static_cast<unsigned char>(s[0]))) return false;
    for (char c : s) {
        const unsigned char uc = static_cast<unsigned char>(c);
        if (!std::isalnum(uc) && c != '+' && c != '-' && c != '.') return false;
    }
    return true;
}

bool parse_port_number(std::string_view s, int& out) {
    if (s.empty()) return false;
    if (s == "*") {
        out = -2;
        return true;
    }
    long val = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        val = val * 10 + (c - '0');
        if (val > 65535) return false;
    }
    out = static_cast<int>(val);
    return true;
}

bool parse_source(std::string_view raw, CspSource& out) {
    raw = trim_ws(raw);
    if (raw.empty()) return false;
    out = {};

    if (raw == "*") {
        out.kind = CspSource::Kind::Wildcard;
        return true;
    }

    if (raw.size() >= 2 && raw.front() == '\'' && raw.back() == '\'') {
        const std::string_view inner = raw.substr(1, raw.size() - 2);
        const std::string lower = to_lower_ascii(inner);
        if (lower == "none") {
            out.kind = CspSource::Kind::None;
            return true;
        }
        if (lower == "self") {
            out.kind = CspSource::Kind::Self;
            return true;
        }
        if (lower == "unsafe-inline") {
            out.kind = CspSource::Kind::UnsafeInline;
            return true;
        }
        if (lower == "unsafe-eval") {
            out.kind = CspSource::Kind::UnsafeEval;
            return true;
        }
        if (starts_with_icase(inner, "nonce-") && inner.size() > 6) {
            out.kind = CspSource::Kind::Nonce;
            out.token = std::string(inner.substr(6));  // case-sensitive
            return true;
        }
        if ((starts_with_icase(inner, "sha256-") && inner.size() > 7) ||
            (starts_with_icase(inner, "sha384-") && inner.size() > 7) ||
            (starts_with_icase(inner, "sha512-") && inner.size() > 7)) {
            out.kind = CspSource::Kind::Hash;
            out.token = std::string(inner);
            return true;
        }
        return false;
    }

    // Scheme source: e.g. "https:", "data:", "blob:".
    if (raw.back() == ':' && is_valid_scheme_name(raw.substr(0, raw.size() - 1))) {
        out.kind = CspSource::Kind::Scheme;
        out.scheme = to_lower_ascii(raw.substr(0, raw.size() - 1));
        return true;
    }

    // Host source: [scheme://]host[:port][/path]
    std::string_view rest = raw;
    if (const std::size_t sep = rest.find("://"); sep != std::string_view::npos) {
        const std::string_view sch = rest.substr(0, sep);
        if (!is_valid_scheme_name(sch)) return false;
        out.scheme = to_lower_ascii(sch);
        rest = rest.substr(sep + 3);
    }

    std::string_view authority = rest;
    if (const std::size_t slash = rest.find('/'); slash != std::string_view::npos) {
        authority = rest.substr(0, slash);
        out.path = std::string(rest.substr(slash));
        if (const std::size_t q = out.path.find_first_of("?#"); q != std::string::npos) {
            out.path.resize(q);
        }
    }
    if (authority.empty()) return false;

    std::string_view host_part = authority;
    if (authority.front() == '[') {
        const std::size_t close = authority.find(']');
        if (close == std::string_view::npos) return false;
        host_part = authority.substr(0, close + 1);
        if (close + 1 < authority.size()) {
            if (authority[close + 1] != ':') return false;
            if (!parse_port_number(authority.substr(close + 2), out.port)) return false;
        }
    } else if (const std::size_t colon = authority.rfind(':'); colon != std::string_view::npos) {
        int port = -1;
        if (!parse_port_number(authority.substr(colon + 1), port)) return false;
        host_part = authority.substr(0, colon);
        out.port = port;
    }
    if (host_part.empty()) return false;

    out.kind = CspSource::Kind::Host;
    out.host = to_lower_ascii(host_part);
    return true;
}

CspPolicy parse_single_policy(std::string_view serialized, bool from_meta) {
    CspPolicy policy;
    policy.original_policy = std::string(trim_ws(serialized));
    std::size_t pos = 0;
    while (pos <= serialized.size()) {
        const std::size_t semi = serialized.find(';', pos);
        const std::string_view raw_dir =
            semi == std::string_view::npos ? serialized.substr(pos) : serialized.substr(pos, semi - pos);
        const std::string_view dir = trim_ws(raw_dir);
        if (!dir.empty()) {
            std::size_t i = 0;
            while (i < dir.size() && !is_ascii_ws(dir[i])) ++i;
            const std::string name = to_lower_ascii(dir.substr(0, i));
            // Per CSP3 §4.2, these directives are ignored in <meta> policies.
            const bool meta_ignored =
                from_meta && (name == "frame-ancestors" || name == "report-uri" || name == "sandbox");
            // Per CSP3 §2.2.1, the first occurrence of a directive wins.
            if (!meta_ignored && !policy.find(name)) {
                std::vector<CspSource> sources;
                while (i < dir.size()) {
                    while (i < dir.size() && is_ascii_ws(dir[i])) ++i;
                    if (i >= dir.size()) break;
                    const std::size_t start = i;
                    while (i < dir.size() && !is_ascii_ws(dir[i])) ++i;
                    CspSource src;
                    if (parse_source(dir.substr(start, i - start), src)) {
                        sources.push_back(std::move(src));
                    }
                }
                policy.directives.emplace_back(name, std::move(sources));
            }
        }
        if (semi == std::string_view::npos) break;
        pos = semi + 1;
    }
    return policy;
}

struct EffectiveDirective {
    std::string_view name;
    const std::vector<CspSource>* sources{nullptr};
};

EffectiveDirective find_named(const CspPolicy& policy, std::string_view name) {
    if (const auto* list = policy.find(name)) return {name, list};
    return {};
}

EffectiveDirective effective_directive(const CspPolicy& policy, std::string_view directive) {
    const std::string name = to_lower_ascii(directive);
    if (const auto* list = policy.find(name)) {
        // Keep a stable view into the policy's stored directive name.
        for (const auto& [dir_name, sources] : policy.directives) {
            if (dir_name == name) return {dir_name, &sources};
        }
        return {directive, list};
    }

    if (name == "script-src-elem" || name == "script-src-attr") {
        if (auto found = find_named(policy, "script-src"); found.sources) return found;
        return find_named(policy, "default-src");
    }
    if (name == "style-src-elem" || name == "style-src-attr") {
        if (auto found = find_named(policy, "style-src"); found.sources) return found;
        return find_named(policy, "default-src");
    }
    if (name == "frame-src") {
        if (auto found = find_named(policy, "child-src"); found.sources) return found;
        return find_named(policy, "default-src");
    }
    if (name == "base-uri" || name == "form-action") {
        // Per CSP3 §6.1.1, base-uri and form-action do not fall back to default-src.
        return {};
    }
    if (name == "default-src") {
        return {};
    }
    return find_named(policy, "default-src");
}

void push_violation(std::vector<CspViolation>* out,
                    std::string_view document_uri,
                    std::string_view blocked_uri,
                    std::string_view violated_directive,
                    std::string_view effective_dir,
                    const CspPolicy& policy,
                    std::string_view disposition) {
    if (!out) return;
    CspViolation v;
    v.document_uri = std::string(document_uri);
    v.blocked_uri = std::string(blocked_uri);
    v.violated_directive = std::string(violated_directive);
    v.effective_directive = std::string(effective_dir);
    v.original_policy = policy.original_policy;
    v.disposition = std::string(disposition);
    out->push_back(std::move(v));
}

bool has_nonce_or_hash(const std::vector<CspSource>& sources) {
    for (const auto& s : sources) {
        if (s.kind == CspSource::Kind::Nonce || s.kind == CspSource::Kind::Hash) {
            return true;
        }
    }
    return false;
}

bool source_list_allows_url(const std::vector<CspSource>& sources,
                            std::string_view directive,
                            const Url& target,
                            bool has_doc,
                            const Url& doc,
                            std::string_view nonce) {
    const bool allow_ws_upgrade = to_lower_ascii(directive) == "connect-src";
    const int t_port = effective_port(target);
    const int d_port = has_doc ? effective_port(doc) : -1;

    // Nonce match allows external script/style elements (CSP3 §6.7.2.3).
    if (!nonce.empty()) {
        for (const auto& src : sources) {
            if (src.kind == CspSource::Kind::Nonce && src.token == nonce) {
                return true;
            }
        }
    }

    for (const auto& src : sources) {
        switch (src.kind) {
            case CspSource::Kind::None:
                // Per CSP3 §6.7.2.4, 'none' blocks only when it is the sole entry.
                break;
            case CspSource::Kind::Wildcard:
                if (is_network_scheme(target.scheme)) return true;
                break;
            case CspSource::Kind::Self:
                if (!has_doc || !doc.has_host || !target.has_host) break;
                if (!scheme_matches(doc.scheme, target.scheme, allow_ws_upgrade)) break;
                if (to_lower_ascii(doc.host) != to_lower_ascii(target.host)) break;
                if (d_port == t_port ||
                    (doc.scheme == "http" && target.scheme == "https" && d_port == 80 && t_port == 443) ||
                    (doc.scheme == "ws" && target.scheme == "wss" && d_port == 80 && t_port == 443) ||
                    (allow_ws_upgrade && doc.scheme == "http" &&
                     ((target.scheme == "ws" && d_port == t_port) ||
                      (target.scheme == "wss" && d_port == 80 && t_port == 443))) ||
                    (allow_ws_upgrade && doc.scheme == "https" && target.scheme == "wss" && d_port == t_port)) {
                    return true;
                }
                break;
            case CspSource::Kind::Scheme:
                if (scheme_matches(src.scheme, target.scheme, allow_ws_upgrade)) return true;
                break;
            case CspSource::Kind::Host: {
                if (!target.has_host) break;
                const std::string t_host = to_lower_ascii(target.host);
                if (!host_matches(src.host, t_host)) break;

                if (!src.scheme.empty()) {
                    if (!scheme_matches(src.scheme, target.scheme, allow_ws_upgrade)) break;
                } else if (has_doc) {
                    if (!scheme_matches(doc.scheme, target.scheme, allow_ws_upgrade)) break;
                }

                if (src.port == -2) {
                    // Wildcard port matches any port.
                } else if (src.port >= 0) {
                    if (t_port != src.port) break;
                } else {
                    const int expected = !src.scheme.empty() ? default_port_for(src.scheme)
                                                             : (has_doc ? d_port : default_port_for(target.scheme));
                    const bool upgrade_default =
                        (expected == 80 && t_port == 443 &&
                         (target.scheme == "https" || target.scheme == "wss"));
                    if (expected >= 0 && t_port != expected && !upgrade_default) break;
                }

                if (path_matches(src.path, target)) return true;
                break;
            }
            case CspSource::Kind::UnsafeInline:
            case CspSource::Kind::UnsafeEval:
            case CspSource::Kind::Nonce:
            case CspSource::Kind::Hash:
                break;
        }
    }
    return false;
}

}  // namespace

const std::vector<CspSource>* CspPolicy::find(std::string_view name) const {
    for (const auto& [dir_name, sources] : directives) {
        if (dir_name == name) return &sources;
    }
    return nullptr;
}

void ContentSecurityPolicy::add_header(std::string_view header_value) {
    std::size_t pos = 0;
    while (pos <= header_value.size()) {
        const std::size_t comma = header_value.find(',', pos);
        const std::string_view piece =
            comma == std::string_view::npos ? header_value.substr(pos) : header_value.substr(pos, comma - pos);
        CspPolicy policy = parse_single_policy(piece, /*from_meta=*/false);
        if (!policy.directives.empty()) {
            m_policies.push_back(std::move(policy));
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
}

void ContentSecurityPolicy::add_report_only_header(std::string_view header_value) {
    std::size_t pos = 0;
    while (pos <= header_value.size()) {
        const std::size_t comma = header_value.find(',', pos);
        const std::string_view piece =
            comma == std::string_view::npos ? header_value.substr(pos) : header_value.substr(pos, comma - pos);
        CspPolicy policy = parse_single_policy(piece, /*from_meta=*/false);
        if (!policy.directives.empty()) {
            m_report_only_policies.push_back(std::move(policy));
        }
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
}

void ContentSecurityPolicy::add_headers(
    const std::vector<std::pair<std::string, std::string>>& header_list,
    const std::unordered_map<std::string, std::string>& headers) {
    if (!header_list.empty()) {
        for (const auto& [name, value] : header_list) {
            const std::string lower = to_lower_ascii(name);
            if (lower == "content-security-policy") {
                add_header(value);
            } else if (lower == "content-security-policy-report-only") {
                add_report_only_header(value);
            }
        }
        return;
    }
    for (const auto& [name, value] : headers) {
        const std::string lower = to_lower_ascii(name);
        if (lower == "content-security-policy") {
            add_header(value);
        } else if (lower == "content-security-policy-report-only") {
            add_report_only_header(value);
        }
    }
}

void ContentSecurityPolicy::add_meta(std::string_view content) {
    CspPolicy policy = parse_single_policy(content, /*from_meta=*/true);
    if (!policy.directives.empty()) {
        m_policies.push_back(std::move(policy));
    }
}

bool ContentSecurityPolicy::allows_url(std::string_view directive,
                                       std::string_view target_url,
                                       std::string_view document_url,
                                       std::string_view nonce,
                                       std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    Url doc;
    const bool has_doc = !document_url.empty() && Url::parse(document_url, "", doc);
    Url target;
    if (!Url::parse(target_url, has_doc ? &doc : nullptr, target)) {
        if (!m_policies.empty()) {
            const auto eff = effective_directive(m_policies.front(), directive);
            if (eff.sources) {
                push_violation(violations, document_url, target_url, eff.name, directive, m_policies.front(),
                               "enforce");
            }
            return false;
        }
        return true;
    }

    const std::string blocked_uri = target.href();
    bool allowed = true;
    for (const auto& policy : m_policies) {
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, directive, target, has_doc, doc, nonce)) {
            allowed = false;
            push_violation(violations, document_url, blocked_uri, eff.name, directive, policy, "enforce");
        }
    }
    for (const auto& policy : m_report_only_policies) {
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, directive, target, has_doc, doc, nonce)) {
            push_violation(violations, document_url, blocked_uri, eff.name, directive, policy, "report");
        }
    }
    return allowed;
}

bool ContentSecurityPolicy::allows_inline(std::string_view directive,
                                          std::string_view nonce,
                                          std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    auto check_policy = [&](const CspPolicy& policy) -> std::string_view {
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) return {};

        if (has_nonce_or_hash(*eff.sources)) {
            // Per CSP3 §6.7.2.3, 'unsafe-inline' is ignored when a nonce or hash is present.
            if (!nonce.empty()) {
                for (const auto& src : *eff.sources) {
                    if (src.kind == CspSource::Kind::Nonce && src.token == nonce) {
                        return {};
                    }
                }
            }
            return eff.name;
        }

        for (const auto& src : *eff.sources) {
            if (src.kind == CspSource::Kind::UnsafeInline) {
                return {};
            }
        }
        return eff.name;
    };

    bool allowed = true;
    for (const auto& policy : m_policies) {
        const std::string_view violated = check_policy(policy);
        if (!violated.empty()) {
            allowed = false;
            push_violation(violations, "", "inline", violated, directive, policy, "enforce");
        }
    }
    for (const auto& policy : m_report_only_policies) {
        const std::string_view violated = check_policy(policy);
        if (!violated.empty()) {
            push_violation(violations, "", "inline", violated, directive, policy, "report");
        }
    }
    return allowed;
}

bool ContentSecurityPolicy::allows_eval(std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    auto check_policy = [&](const CspPolicy& policy) -> std::string_view {
        const auto eff = effective_directive(policy, "script-src");
        if (!eff.sources) return {};
        for (const auto& src : *eff.sources) {
            if (src.kind == CspSource::Kind::UnsafeEval) {
                return {};
            }
        }
        return eff.name;
    };

    bool allowed = true;
    for (const auto& policy : m_policies) {
        const std::string_view violated = check_policy(policy);
        if (!violated.empty()) {
            allowed = false;
            push_violation(violations, "", "eval", violated, "script-src", policy, "enforce");
        }
    }
    for (const auto& policy : m_report_only_policies) {
        const std::string_view violated = check_policy(policy);
        if (!violated.empty()) {
            push_violation(violations, "", "eval", violated, "script-src", policy, "report");
        }
    }
    return allowed;
}

}  // namespace litebird
