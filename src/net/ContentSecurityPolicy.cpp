#include "litebird/net/ContentSecurityPolicy.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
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
        if (lower == "unsafe-hashes") {
            out.kind = CspSource::Kind::UnsafeHashes;
            return true;
        }
        if (lower == "strict-dynamic") {
            out.kind = CspSource::Kind::StrictDynamic;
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
                if (name == "sandbox") policy.has_sandbox = true;
                std::vector<CspSource> sources;
                while (i < dir.size()) {
                    while (i < dir.size() && is_ascii_ws(dir[i])) ++i;
                    if (i >= dir.size()) break;
                    const std::size_t start = i;
                    while (i < dir.size() && !is_ascii_ws(dir[i])) ++i;
                    const std::string_view tok = dir.substr(start, i - start);
                    if (name == "report-uri") {
                        policy.report_uris.emplace_back(tok);
                    } else if (name == "report-to") {
                        policy.report_to_groups.emplace_back(tok);
                    } else if (name == "sandbox") {
                        policy.sandbox_tokens.push_back(to_lower_ascii(tok));
                    } else {
                        CspSource src;
                        if (parse_source(tok, src)) {
                            sources.push_back(std::move(src));
                        }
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
    if (name == "worker-src") {
        // Per CSP3 §6.1.1: worker-src -> child-src -> script-src -> default-src.
        if (auto found = find_named(policy, "child-src"); found.sources) return found;
        if (auto found = find_named(policy, "script-src"); found.sources) return found;
        return find_named(policy, "default-src");
    }
    if (name == "base-uri" || name == "form-action" || name == "navigate-to" ||
        name == "frame-ancestors") {
        // Per CSP3 §6.1.1 / §6.5, these directives do not fall back to default-src.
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

std::string base64_encode(const uint8_t* data, std::size_t len) {
    static constexpr char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2u) / 3u) * 4u);
    for (std::size_t i = 0; i < len; i += 3u) {
        const uint32_t b0 = data[i];
        const bool has1 = (i + 1u) < len;
        const bool has2 = (i + 2u) < len;
        const uint32_t b1 = has1 ? data[i + 1u] : 0u;
        const uint32_t b2 = has2 ? data[i + 2u] : 0u;
        const uint32_t triple = (b0 << 16) | (b1 << 8) | b2;
        out.push_back(kTable[(triple >> 18) & 0x3fu]);
        out.push_back(kTable[(triple >> 12) & 0x3fu]);
        out.push_back(has1 ? kTable[(triple >> 6) & 0x3fu] : '=');
        out.push_back(has2 ? kTable[triple & 0x3fu] : '=');
    }
    return out;
}

std::string normalize_csp_base64(std::string_view value) {
    std::string out(value);
    for (char& c : out) {
        if (c == '-') c = '+';
        else if (c == '_') c = '/';
    }
    return out;
}

// Self-contained FIPS 180-4 SHA-256.
std::array<uint8_t, 32> sha256_bytes(const uint8_t* data, std::size_t len) {
    static constexpr uint32_t kK[64] = {
        0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
        0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
        0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
        0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
        0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
        0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
        0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
        0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
    };
    auto rotr = [](uint32_t x, uint32_t n) { return (x >> n) | (x << (32u - n)); };
    uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                     0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    std::vector<uint8_t> msg(data, data + len);
    msg.push_back(0x80u);
    while ((msg.size() % 64u) != 56u) msg.push_back(0u);
    const uint64_t bit_len = static_cast<uint64_t>(len) * 8ull;
    for (int i = 7; i >= 0; --i) msg.push_back(static_cast<uint8_t>((bit_len >> (i * 8)) & 0xffu));

    for (std::size_t off = 0; off < msg.size(); off += 64u) {
        uint32_t w[64]{};
        for (int i = 0; i < 16; ++i) {
            const std::size_t j = off + static_cast<std::size_t>(i) * 4u;
            w[i] = (static_cast<uint32_t>(msg[j]) << 24) | (static_cast<uint32_t>(msg[j + 1]) << 16) |
                   (static_cast<uint32_t>(msg[j + 2]) << 8) | static_cast<uint32_t>(msg[j + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t ch = (e & f) ^ ((~e) & g);
            const uint32_t temp1 = hh + S1 + ch + kK[i] + w[i];
            const uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t temp2 = S0 + maj;
            hh = g; g = f; f = e; e = d + temp1; d = c; c = b; b = a; a = temp1 + temp2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    std::array<uint8_t, 32> out{};
    for (int i = 0; i < 8; ++i) {
        out[static_cast<std::size_t>(i) * 4u + 0u] = static_cast<uint8_t>((h[i] >> 24) & 0xffu);
        out[static_cast<std::size_t>(i) * 4u + 1u] = static_cast<uint8_t>((h[i] >> 16) & 0xffu);
        out[static_cast<std::size_t>(i) * 4u + 2u] = static_cast<uint8_t>((h[i] >> 8) & 0xffu);
        out[static_cast<std::size_t>(i) * 4u + 3u] = static_cast<uint8_t>(h[i] & 0xffu);
    }
    return out;
}

// Self-contained FIPS 180-4 SHA-384 / SHA-512.
std::vector<uint8_t> sha512_family_bytes(const uint8_t* data, std::size_t len, bool is_384) {
    static constexpr uint64_t kK[80] = {
        0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
        0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
        0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
        0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
        0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
        0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
        0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
        0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
        0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
        0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
        0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
        0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
        0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
        0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
        0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
        0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
        0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
        0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
        0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
        0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull,
    };
    auto rotr = [](uint64_t x, uint64_t n) { return (x >> n) | (x << (64u - n)); };
    uint64_t h[8] = {
        is_384 ? 0xcbbb9d5dc1059ed8ull : 0x6a09e667f3bcc908ull,
        is_384 ? 0x629a292a367cd507ull : 0xbb67ae8584caa73bull,
        is_384 ? 0x9159015a3070dd17ull : 0x3c6ef372fe94f82bull,
        is_384 ? 0x152fecd8f70e5939ull : 0xa54ff53a5f1d36f1ull,
        is_384 ? 0x67332667ffc00b31ull : 0x510e527fade682d1ull,
        is_384 ? 0x8eb44a8768581511ull : 0x9b05688c2b3e6c1full,
        is_384 ? 0xdb0c2e0d64f98fa7ull : 0x1f83d9abfb41bd6bull,
        is_384 ? 0x47b5481dbefa4fa4ull : 0x5be0cd19137e2179ull,
    };
    std::vector<uint8_t> msg(data, data + len);
    msg.push_back(0x80u);
    while ((msg.size() % 128u) != 112u) msg.push_back(0u);
    for (int i = 0; i < 8; ++i) msg.push_back(0u);
    const uint64_t bit_len = static_cast<uint64_t>(len) * 8ull;
    for (int i = 7; i >= 0; --i) msg.push_back(static_cast<uint8_t>((bit_len >> (i * 8)) & 0xffu));

    for (std::size_t off = 0; off < msg.size(); off += 128u) {
        uint64_t w[80]{};
        for (int i = 0; i < 16; ++i) {
            const std::size_t j = off + static_cast<std::size_t>(i) * 8u;
            w[i] = (static_cast<uint64_t>(msg[j]) << 56) | (static_cast<uint64_t>(msg[j + 1]) << 48) |
                   (static_cast<uint64_t>(msg[j + 2]) << 40) | (static_cast<uint64_t>(msg[j + 3]) << 32) |
                   (static_cast<uint64_t>(msg[j + 4]) << 24) | (static_cast<uint64_t>(msg[j + 5]) << 16) |
                   (static_cast<uint64_t>(msg[j + 6]) << 8) | static_cast<uint64_t>(msg[j + 7]);
        }
        for (int i = 16; i < 80; ++i) {
            const uint64_t s0 = rotr(w[i - 15], 1) ^ rotr(w[i - 15], 8) ^ (w[i - 15] >> 7);
            const uint64_t s1 = rotr(w[i - 2], 19) ^ rotr(w[i - 2], 61) ^ (w[i - 2] >> 6);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint64_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 80; ++i) {
            const uint64_t S1 = rotr(e, 14) ^ rotr(e, 18) ^ rotr(e, 41);
            const uint64_t ch = (e & f) ^ ((~e) & g);
            const uint64_t temp1 = hh + S1 + ch + kK[i] + w[i];
            const uint64_t S0 = rotr(a, 28) ^ rotr(a, 34) ^ rotr(a, 39);
            const uint64_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint64_t temp2 = S0 + maj;
            hh = g; g = f; f = e; e = d + temp1; d = c; c = b; b = a; a = temp1 + temp2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    const int words = is_384 ? 6 : 8;
    std::vector<uint8_t> out(static_cast<std::size_t>(words) * 8u);
    for (int i = 0; i < words; ++i) {
        for (int b = 0; b < 8; ++b) {
            out[static_cast<std::size_t>(i) * 8u + static_cast<std::size_t>(b)] =
                static_cast<uint8_t>((h[i] >> ((7 - b) * 8)) & 0xffu);
        }
    }
    return out;
}

struct InlineHashCache {
    std::string_view content;
    bool has_sha256{false};
    bool has_sha384{false};
    bool has_sha512{false};
    std::string sha256_b64;
    std::string sha384_b64;
    std::string sha512_b64;

    bool matches(std::string_view token) {
        const auto* bytes = reinterpret_cast<const uint8_t*>(content.data());
        if (starts_with_icase(token, "sha256-") && token.size() > 7) {
            if (!has_sha256) {
                const auto d = sha256_bytes(bytes, content.size());
                sha256_b64 = base64_encode(d.data(), d.size());
                has_sha256 = true;
            }
            return normalize_csp_base64(token.substr(7)) == sha256_b64;
        }
        if (starts_with_icase(token, "sha384-") && token.size() > 7) {
            if (!has_sha384) {
                const auto d = sha512_family_bytes(bytes, content.size(), /*is_384=*/true);
                sha384_b64 = base64_encode(d.data(), d.size());
                has_sha384 = true;
            }
            return normalize_csp_base64(token.substr(7)) == sha384_b64;
        }
        if (starts_with_icase(token, "sha512-") && token.size() > 7) {
            if (!has_sha512) {
                const auto d = sha512_family_bytes(bytes, content.size(), /*is_384=*/false);
                sha512_b64 = base64_encode(d.data(), d.size());
                has_sha512 = true;
            }
            return normalize_csp_base64(token.substr(7)) == sha512_b64;
        }
        return false;
    }
};

bool is_script_directive(std::string_view directive) {
    const std::string lower = to_lower_ascii(directive);
    // Per CSP3 §6.7.2.3, 'strict-dynamic' applies to script elements
    // (script-src / script-src-elem), not worker-src (workers cannot carry
    // a nonce attribute on `new Worker(url)`).
    return lower == "script-src" || lower == "script-src-elem";
}

bool has_strict_dynamic(const std::vector<CspSource>& sources) {
    for (const auto& s : sources) {
        if (s.kind == CspSource::Kind::StrictDynamic) return true;
    }
    return false;
}

bool is_mixed_content(bool has_doc, const Url& doc, const Url& target) {
    if (!has_doc || doc.scheme != "https") return false;
    return target.scheme == "http" || target.scheme == "ws" || target.scheme == "ftp";
}

std::string upgrade_url_scheme(std::string_view url) {
    if (starts_with_icase(url, "http://")) {
        Url parsed;
        if (Url::parse(url, nullptr, parsed) && parsed.scheme == "http") {
            const std::string canonical = parsed.href(true);
            if (starts_with_icase(canonical, "http://")) {
                return std::string("https://") + canonical.substr(7);
            }
        }
        return std::string("https://") + std::string(url.substr(7));
    }
    if (starts_with_icase(url, "ws://")) {
        Url parsed;
        if (Url::parse(url, nullptr, parsed) && parsed.scheme == "ws") {
            const std::string canonical = parsed.href(true);
            if (starts_with_icase(canonical, "ws://")) {
                return std::string("wss://") + canonical.substr(5);
            }
        }
        return std::string("wss://") + std::string(url.substr(5));
    }
    return std::string(url);
}

bool source_list_allows_url(const std::vector<CspSource>& sources,
                            std::string_view directive,
                            const Url& target,
                            bool has_doc,
                            const Url& doc,
                            std::string_view nonce,
                            bool parser_inserted) {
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

    // Per CSP3 §6.7.2.3, 'strict-dynamic' causes host, scheme, 'self', and '*'
    // expressions to be ignored for parser-inserted script requests, while
    // allowing non-parser-inserted (dynamically created) script requests.
    if (is_script_directive(directive) && has_strict_dynamic(sources)) {
        return !parser_inserted;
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
            case CspSource::Kind::UnsafeHashes:
            case CspSource::Kind::StrictDynamic:
            case CspSource::Kind::Nonce:
            case CspSource::Kind::Hash:
                break;
        }
    }
    return false;
}

std::string json_escape(std::string_view s) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out.push_back(kHex[(c >> 4) & 0xf]);
                    out.push_back(kHex[c & 0xf]);
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out.push_back('"');
    return out;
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
                                       std::vector<CspViolation>* violations,
                                       bool parser_inserted) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    const std::string effective_target_url =
        upgrades_insecure_requests() ? upgrade_url_scheme(target_url) : std::string(target_url);
    Url doc;
    const bool has_doc = !document_url.empty() && Url::parse(document_url, "", doc);
    Url target;
    if (!Url::parse(effective_target_url, has_doc ? &doc : nullptr, target)) {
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
    const bool mixed = is_mixed_content(has_doc, doc, target);
    bool allowed = true;
    for (const auto& policy : m_policies) {
        if (mixed && policy.find("block-all-mixed-content")) {
            allowed = false;
            push_violation(violations, document_url, blocked_uri, "block-all-mixed-content", directive, policy,
                           "enforce");
        }
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, directive, target, has_doc, doc, nonce, parser_inserted)) {
            allowed = false;
            push_violation(violations, document_url, blocked_uri, eff.name, directive, policy, "enforce");
        }
    }
    for (const auto& policy : m_report_only_policies) {
        if (mixed && policy.find("block-all-mixed-content")) {
            push_violation(violations, document_url, blocked_uri, "block-all-mixed-content", directive, policy,
                           "report");
        }
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, directive, target, has_doc, doc, nonce, parser_inserted)) {
            push_violation(violations, document_url, blocked_uri, eff.name, directive, policy, "report");
        }
    }
    return allowed;
}

bool ContentSecurityPolicy::allows_inline(std::string_view directive,
                                          std::string_view nonce,
                                          std::vector<CspViolation>* violations) const {
    return allows_inline_content(directive, /*content=*/{}, nonce, violations);
}

bool ContentSecurityPolicy::allows_inline_content(std::string_view directive,
                                                  std::string_view content,
                                                  std::string_view nonce,
                                                  std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    const bool has_content = !content.empty();
    InlineHashCache hashes{content};
    auto check_policy = [&](const CspPolicy& policy) -> std::string_view {
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) return {};

        if (has_nonce_or_hash(*eff.sources) ||
            (is_script_directive(directive) && has_strict_dynamic(*eff.sources))) {
            // Per CSP3 §6.7.2.3, 'unsafe-inline' is ignored when a nonce, hash, or
            // (for script directives) 'strict-dynamic' is present.
            if (!nonce.empty()) {
                for (const auto& src : *eff.sources) {
                    if (src.kind == CspSource::Kind::Nonce && src.token == nonce) {
                        return {};
                    }
                }
            }
            if (has_content) {
                for (const auto& src : *eff.sources) {
                    if (src.kind == CspSource::Kind::Hash && hashes.matches(src.token)) {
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

bool ContentSecurityPolicy::upgrades_insecure_requests() const {
    for (const auto& policy : m_policies) {
        if (policy.find("upgrade-insecure-requests")) return true;
    }
    return false;
}

bool ContentSecurityPolicy::blocks_all_mixed_content() const {
    for (const auto& policy : m_policies) {
        if (policy.find("block-all-mixed-content")) return true;
    }
    return false;
}

std::string ContentSecurityPolicy::upgrade_insecure_url(std::string_view url) const {
    if (!upgrades_insecure_requests()) return std::string(url);
    return upgrade_url_scheme(url);
}

bool ContentSecurityPolicy::allows_inline_attr_content(std::string_view directive,
                                                       std::string_view content,
                                                       std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    InlineHashCache hashes{content, false, false, false, {}, {}, {}};
    auto check_policy = [&](const CspPolicy& policy) -> std::string_view {
        const auto eff = effective_directive(policy, directive);
        if (!eff.sources) return {};

        bool has_unsafe_hashes = false;
        bool has_unsafe_inline = false;
        bool has_nonce_or_hash_tok = false;
        for (const auto& src : *eff.sources) {
            if (src.kind == CspSource::Kind::UnsafeHashes) has_unsafe_hashes = true;
            if (src.kind == CspSource::Kind::UnsafeInline) has_unsafe_inline = true;
            if (src.kind == CspSource::Kind::Nonce || src.kind == CspSource::Kind::Hash) {
                has_nonce_or_hash_tok = true;
            }
        }

        // Per CSP3 §6.7.2.3, matching hashes allow inline attributes only when
        // 'unsafe-hashes' is also present in the effective directive.
        if (has_unsafe_hashes && !content.empty()) {
            for (const auto& src : *eff.sources) {
                if (src.kind == CspSource::Kind::Hash && hashes.matches(src.token)) {
                    return {};
                }
            }
        }
        if (has_unsafe_inline && !has_nonce_or_hash_tok) {
            return {};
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

bool ContentSecurityPolicy::allows_frame_ancestor(std::string_view ancestor_url,
                                                  std::string_view document_url,
                                                  std::vector<CspViolation>* violations) const {
    if (m_policies.empty() && m_report_only_policies.empty()) return true;

    Url doc;
    const bool has_doc = !document_url.empty() && Url::parse(document_url, "", doc);
    Url ancestor;
    if (!Url::parse(ancestor_url, has_doc ? &doc : nullptr, ancestor)) {
        bool allowed = true;
        for (const auto& policy : m_policies) {
            const auto eff = effective_directive(policy, "frame-ancestors");
            if (!eff.sources) continue;
            allowed = false;
            push_violation(violations, document_url, ancestor_url, eff.name, "frame-ancestors", policy,
                           "enforce");
        }
        return allowed;
    }

    const std::string blocked_uri = ancestor.href();
    bool allowed = true;
    for (const auto& policy : m_policies) {
        const auto eff = effective_directive(policy, "frame-ancestors");
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, "frame-ancestors", ancestor, has_doc, doc, {}, true)) {
            allowed = false;
            push_violation(violations, document_url, blocked_uri, eff.name, "frame-ancestors", policy,
                           "enforce");
        }
    }
    for (const auto& policy : m_report_only_policies) {
        const auto eff = effective_directive(policy, "frame-ancestors");
        if (!eff.sources) continue;
        if (!source_list_allows_url(*eff.sources, "frame-ancestors", ancestor, has_doc, doc, {}, true)) {
            push_violation(violations, document_url, blocked_uri, eff.name, "frame-ancestors", policy,
                           "report");
        }
    }
    return allowed;
}

bool ContentSecurityPolicy::allows_frame_ancestors(const std::vector<std::string_view>& ancestor_urls,
                                                   std::string_view document_url,
                                                   std::vector<CspViolation>* violations) const {
    bool allowed = true;
    for (std::string_view ancestor : ancestor_urls) {
        if (!allows_frame_ancestor(ancestor, document_url, violations)) {
            allowed = false;
        }
    }
    return allowed;
}

std::vector<std::string> ContentSecurityPolicy::report_uris() const {
    std::vector<std::string> out;
    for (const auto& policy : m_policies) {
        out.insert(out.end(), policy.report_uris.begin(), policy.report_uris.end());
    }
    return out;
}

std::vector<std::string> ContentSecurityPolicy::report_to_groups() const {
    std::vector<std::string> out;
    for (const auto& policy : m_policies) {
        out.insert(out.end(), policy.report_to_groups.begin(), policy.report_to_groups.end());
    }
    return out;
}

bool ContentSecurityPolicy::has_sandbox() const {
    for (const auto& policy : m_policies) {
        if (policy.has_sandbox) return true;
    }
    return false;
}

std::vector<std::string> ContentSecurityPolicy::sandbox_tokens() const {
    std::vector<std::string> out;
    for (const auto& policy : m_policies) {
        out.insert(out.end(), policy.sandbox_tokens.begin(), policy.sandbox_tokens.end());
    }
    return out;
}

std::string ContentSecurityPolicy::format_violation_report_json(const CspViolation& v,
                                                                std::string_view referrer,
                                                                int status_code) {
    std::string out = "{\"csp-report\":{";
    out += "\"document-uri\":" + json_escape(v.document_uri);
    out += ",\"referrer\":" + json_escape(referrer);
    out += ",\"violated-directive\":" + json_escape(v.violated_directive);
    out += ",\"effective-directive\":" + json_escape(v.effective_directive);
    out += ",\"original-policy\":" + json_escape(v.original_policy);
    out += ",\"disposition\":" + json_escape(v.disposition);
    out += ",\"blocked-uri\":" + json_escape(v.blocked_uri);
    out += ",\"status-code\":" + std::to_string(status_code);
    out += "}}";
    return out;
}

}  // namespace litebird
