#include "litebird/css/DocumentStyles.hpp"
#include "litebird/css/CssParser.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/ProcessingInstruction.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/net/UrlParser.hpp"
#include "litebird/render/FontRenderer.hpp"

#include <cctype>
#include <cstdint>
#include <limits>
#include <optional>
#include <unordered_set>
#include <vector>

namespace litebird {

namespace {

std::string ascii_lower_str(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string_view trim_ascii(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r' || s.front() == '\n' || s.front() == '\f')) {
        s.remove_prefix(1);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r' || s.back() == '\n' || s.back() == '\f')) {
        s.remove_suffix(1);
    }
    return s;
}

bool is_css_type_attr(std::string_view raw_type) {
    raw_type = trim_ascii(raw_type);
    if (raw_type.empty()) return true;
    auto semi = raw_type.find(';');
    if (semi != std::string_view::npos) raw_type = trim_ascii(raw_type.substr(0, semi));
    return ascii_lower_str(raw_type) == "text/css";
}

bool is_stylesheet_rel(std::string_view rel) {
    bool has_stylesheet = false;
    bool has_alternate = false;
    std::size_t i = 0;
    while (i < rel.size()) {
        while (i < rel.size() && std::isspace(static_cast<unsigned char>(rel[i]))) ++i;
        std::size_t start = i;
        while (i < rel.size() && !std::isspace(static_cast<unsigned char>(rel[i]))) ++i;
        if (i > start) {
            std::string tok = ascii_lower_str(rel.substr(start, i - start));
            if (tok == "stylesheet") has_stylesheet = true;
            else if (tok == "alternate") has_alternate = true;
        }
    }
    return has_stylesheet && !has_alternate;
}

bool media_matches_or_needs_wrapper(std::string_view raw_media, std::string& wrapped_media_out) {
    wrapped_media_out.clear();
    raw_media = trim_ascii(raw_media);
    if (raw_media.empty()) return true;
    const std::string lower = ascii_lower_str(raw_media);
    if (lower == "all" || lower == "screen" || lower == "screen, all" || lower == "all, screen") {
        return true;
    }
    if (lower == "print" || lower == "speech" || lower == "tty" || lower == "braille") {
        return false;
    }
    wrapped_media_out = std::string(raw_media);
    return true;
}

// CSS Syntax Level 3 §3.2: exact `@charset "<label>";` byte prefix within the first 1024 bytes.
std::string sniff_css_at_charset(std::string_view bytes) {
    static constexpr std::string_view kPrefix = "@charset \"";
    const std::string_view head = bytes.substr(0, std::min<std::size_t>(bytes.size(), 1024));
    if (head.size() < kPrefix.size() + 2 || head.compare(0, kPrefix.size(), kPrefix) != 0) {
        return {};
    }
    const std::size_t end = head.find("\";", kPrefix.size());
    if (end == std::string_view::npos) {
        return {};
    }
    std::string canon = encoding_name_for_label(head.substr(kPrefix.size(), end - kPrefix.size()));
    if (canon == "UTF-16BE" || canon == "UTF-16LE") {
        canon = "UTF-8";
    }
    return canon;
}

/// How many `@font-face` rules one document may register. A page that declares
/// more is not refused its fonts one by one; the cap is what stops a hostile
/// sheet from filling the registry, and the number is far above what a real
/// page uses (a handful of weights of one or two families).
constexpr std::size_t kMaxFontFacesPerDocument = 64;

/// Whether the engine can read the format a source claims. The known hints
/// are CSS Fonts 4's own keywords -- `woff2`, `woff`, `truetype`,
/// `opentype`, `collection` -- the set a browser accepts; a hint outside it
/// (`otf`, `ttf` and the rest are not keywords any browser knows) skips the
/// source without fetching it, as CSS Fonts 4 asks. A hint that is present
/// but empty -- `format('')`, a whitespace-only argument, bare `format()` --
/// names no format either and skips the source the same way (the CFF2
/// slice's trial: an empty hint let the first source through where the
/// browser fell through to the next). Invalid-as-syntax sources are skipped
/// whole: the hint text must match a keyword exactly as written (quoted
/// `' opentype '` is different text than `opentype`), a second `format(`
/// in one source spoils it, and a `tech(` the engine has none of
/// (`tech(bogus)`) spoils it -- all three the trial's hints3 losses. A
/// source that names no `format()` at
/// all is fetched and judged by its bytes, as before. WOFF 1 is unpacked
/// to SFNT before the outline layer; WOFF 2 is reconstructed to SFNT the same
/// way; since Phase 995 an OTTO flavor reaches the CFF interpreter instead of
/// being refused.
bool font_format_is_readable(const FontFaceSrc& src) {
    if (!src.valid_format) return false;
    if (src.has_format && src.format.empty()) return false;
    return src.format.empty() || src.format == "woff" || src.format == "woff2" ||
           src.format == "truetype" || src.format == "opentype" ||
           src.format == "collection";
}

/// Registers a document's `@font-face` rules with the rasterizer.
///
/// Nothing is fetched here. Each source becomes a closure that knows its URL
/// and the origin policy to fetch it under, and the rasterizer calls the
/// closures only when a face is first wanted -- a sheet that declares twenty
/// families has usually drawn in one of them by the time layout is over, and a
/// webfont is a network round trip.
void register_font_faces(const StyleSheet& sheet, const std::string& base_url,
                         const ResourceRequestContext& ctx, std::size_t& count) {
    FontRenderer& fr = FontRenderer::instance();
    for (const FontFaceRule& rule : sheet.font_faces) {
        if (count >= kMaxFontFacesPerDocument) return;
        if (rule.sources.empty()) continue;

        std::vector<FontRenderer::WebfontFetcher> sources;
        for (const FontFaceSrc& src : rule.sources) {
            if (!font_format_is_readable(src)) continue;

            if (!src.local.empty()) {
                // A font already on the host: `local()` is answered out of the
                // registry, and a name with no face behind it is simply a
                // source that was not available, not an error.
                const std::string path = fr.face_path(src.local);
                if (path.empty()) continue;
                sources.push_back([path]() -> std::vector<std::uint8_t> {
                    const ResourceResponse r = ResourceLoader::load_file(path);
                    if (!r.success) return {};
                    return std::vector<std::uint8_t>(r.body.begin(), r.body.end());
                });
                continue;
            }

            const std::string url = ResourceLoader::resolve_url(base_url, src.url);
            if (url.empty()) continue;

            ResourceRequestContext font_ctx = ctx;
            // CSS Fonts asks for fonts in CORS mode even where an image would
            // not be: a font is read by the page that fetched it, its bytes
            // end up in a texture the document can sample, so a cross-origin
            // font has to say so. Nothing is loosened -- a sheet that already
            // asked for stricter handling keeps it.
            if (font_ctx.mode == RequestMode::NoCors) font_ctx.mode = RequestMode::Cors;

            sources.push_back([url, font_ctx]() -> std::vector<std::uint8_t> {
                const ResourceResponse r = ResourceLoader::load_for_page(url, font_ctx);
                if (!r.success) return {};
                return std::vector<std::uint8_t>(r.body.begin(), r.body.end());
            });
        }

        if (sources.empty()) continue;
        fr.register_webfont(rule.family, std::move(sources), rule.weight_min,
                            rule.weight_max, rule.italic, rule.unicode_ranges,
                            rule.width_min, rule.width_max);
        ++count;
    }
}

std::string strip_url_fragment(std::string_view url) {
    const std::size_t hash = url.find('#');
    return std::string(hash == std::string_view::npos ? url : url.substr(0, hash));
}

std::string extract_referrer_policy_header(const ResourceResponse& resp) {
    std::string best;
    if (!resp.header_list.empty()) {
        for (const auto& [hname, hval] : resp.header_list) {
            if (ascii_lower_str(hname) == "referrer-policy") {
                const std::string parsed = Document::parse_referrer_policy(hval, /*legacy=*/false);
                if (!parsed.empty()) best = parsed;
            }
        }
        return best;
    }
    const auto it = resp.headers.find("referrer-policy");
    if (it != resp.headers.end()) {
        best = Document::parse_referrer_policy(it->second, /*legacy=*/false);
    }
    return best;
}

/// Referrer and base URL metadata for one parsed CSS chunk (either an inline
/// `<style>` / adopted sheet or one fetched external stylesheet).
struct SheetOrigin {
    std::string base_url;
    std::string referrer_url;
    /// Parsed `Referrer-Policy` header for an external sheet (empty when the
    /// response carried none), or the document's effective policy for inline CSS.
    std::string referrer_policy;
    bool is_external{false};
};

struct SheetChunk {
    std::string css_text;
    SheetOrigin origin;
};

/// Effective referrer policy for `url()` image/font loads in an external sheet
/// (Referrer Policy §7.3; matches Chromium `CSSImageValue::PrepareFetch` and
/// `CSSFontFaceSrcValue`, which resolve an absent stylesheet header to the
/// default `strict-origin-when-cross-origin` rather than inheriting the
/// embedding document's policy).
std::string external_subresource_policy(const SheetOrigin& origin) {
    return origin.referrer_policy.empty()
               ? std::string("strict-origin-when-cross-origin")
               : origin.referrer_policy;
}

ResourceRequestContext make_external_subresource_ctx(const ResourceRequestContext& doc_ctx,
                                                     const SheetOrigin& origin) {
    ResourceRequestContext out = doc_ctx;
    out.base_url = origin.base_url;
    out.send_referrer = true;
    out.referrer_url = origin.referrer_url;
    out.referrer_policy = external_subresource_policy(origin);
    return out;
}

bool starts_with_data_scheme_ci(std::string_view s) {
    if (s.size() < 5) return false;
    return (s[0] == 'd' || s[0] == 'D') &&
           (s[1] == 'a' || s[1] == 'A') &&
           (s[2] == 't' || s[2] == 'T') &&
           (s[3] == 'a' || s[3] == 'A') &&
           s[4] == ':';
}

bool is_css_ident_char(char c) {
    const unsigned char u = static_cast<unsigned char>(c);
    return std::isalnum(u) != 0 || c == '_' || c == '-';
}

/// Rewrites every non-empty, non-`data:` `url(...)` inside a `background` or
/// `background-image` declaration from an external stylesheet into an absolute
/// URL tagged with the sheet's `CssUrlOrigin` index and the document's nonce.
std::string rewrite_external_background_urls(const std::string& val,
                                             const Document& doc,
                                             const SheetOrigin& origin,
                                             std::optional<std::size_t>& origin_idx) {
    const std::size_t n = val.size();
    std::string out;
    bool changed = false;
    std::size_t i = 0;

    auto ensure_out = [&]() {
        if (!changed) {
            out.reserve(n + 64);
            out.append(val, 0, i);
            changed = true;
        }
    };

    while (i < n) {
        // Copy quoted strings outside `url(...)` verbatim.
        if (val[i] == '"' || val[i] == '\'') {
            const char q = val[i];
            const std::size_t start = i++;
            while (i < n && val[i] != q) {
                if (val[i] == '\\' && i + 1 < n) i += 2;
                else ++i;
            }
            if (i < n) ++i;
            if (changed) out.append(val, start, i - start);
            continue;
        }

        const bool at_ident_start = (i == 0 || !is_css_ident_char(val[i - 1]));
        if (at_ident_start && i + 4 <= n &&
            (val[i] == 'u' || val[i] == 'U') &&
            (val[i + 1] == 'r' || val[i + 1] == 'R') &&
            (val[i + 2] == 'l' || val[i + 2] == 'L') &&
            val[i + 3] == '(') {
            std::size_t j = i + 4;
            while (j < n && (val[j] == ' ' || val[j] == '\t' || val[j] == '\r' || val[j] == '\n' || val[j] == '\f')) {
                ++j;
            }
            std::string raw_url;
            bool ok = false;
            if (j < n && (val[j] == '"' || val[j] == '\'')) {
                const char q = val[j++];
                while (j < n && val[j] != q) {
                    if (val[j] == '\\' && j + 1 < n) {
                        raw_url.push_back(val[j + 1]);
                        j += 2;
                    } else {
                        raw_url.push_back(val[j++]);
                    }
                }
                if (j < n && val[j] == q) {
                    ++j;
                    while (j < n && (val[j] == ' ' || val[j] == '\t' || val[j] == '\r' || val[j] == '\n' || val[j] == '\f')) {
                        ++j;
                    }
                    if (j < n && val[j] == ')') {
                        ++j;
                        ok = true;
                    }
                }
            } else {
                const std::size_t ustart = j;
                while (j < n && val[j] != ')' &&
                       val[j] != ' ' && val[j] != '\t' && val[j] != '\r' && val[j] != '\n' && val[j] != '\f') {
                    ++j;
                }
                raw_url = val.substr(ustart, j - ustart);
                while (j < n && (val[j] == ' ' || val[j] == '\t' || val[j] == '\r' || val[j] == '\n' || val[j] == '\f')) {
                    ++j;
                }
                if (j < n && val[j] == ')') {
                    ++j;
                    ok = true;
                }
            }

            if (ok && !raw_url.empty() && !starts_with_data_scheme_ci(raw_url)) {
                const std::string resolved = ResourceLoader::resolve_url(origin.base_url, raw_url);
                if (!resolved.empty() &&
                    resolved.find('"') == std::string::npos &&
                    resolved.find('\x01') == std::string::npos) {
                    if (!origin_idx.has_value()) {
                        origin_idx = doc.register_css_url_origin(CssUrlOrigin{
                            origin.base_url,
                            origin.referrer_url,
                            external_subresource_policy(origin)
                        });
                    }
                    ensure_out();
                    out += "url(\"\x01";
                    out += std::to_string(doc.css_url_origin_nonce());
                    out.push_back(':');
                    out += std::to_string(*origin_idx);
                    out.push_back('\x01');
                    out += resolved;
                    out += "\")";
                    i = j;
                    continue;
                }
            }
            if (ok) {
                if (changed) out.append(val, i, j - i);
                i = j;
                continue;
            }
        }

        if (changed) out.push_back(val[i]);
        ++i;
    }

    return changed ? out : val;
}

void tag_external_background_urls(StyleSheet& sheet, const Document& doc, const SheetOrigin& origin) {
    if (!origin.is_external) return;
    std::optional<std::size_t> origin_idx;
    for (Rule& rule : sheet.rules) {
        for (Declaration& decl : rule.declarations) {
            const std::string prop = ascii_lower_str(decl.property);
            if (prop != "background-image" && prop != "background") continue;
            decl.value = rewrite_external_background_urls(decl.value, doc, origin, origin_idx);
        }
    }
}

bool parse_u64_strict(std::string_view sv, std::uint64_t& out) {
    if (sv.empty()) return false;
    std::uint64_t v = 0;
    for (char c : sv) {
        if (c < '0' || c > '9') return false;
        const std::uint64_t d = static_cast<std::uint64_t>(c - '0');
        if (v > (std::numeric_limits<std::uint64_t>::max() - d) / 10) return false;
        v = v * 10 + d;
    }
    out = v;
    return true;
}

bool load_css_resource(
    const std::string& raw_href,
    const ResourceRequestContext& ctx,
    const std::string& env_charset,
    StyleSheetCache* cache,
    std::string& css_out,
    std::string& final_url_out,
    std::string& referrer_url_out,
    std::string& referrer_policy_out,
    std::string& sheet_charset_out
) {
    css_out.clear();
    final_url_out.clear();
    referrer_url_out.clear();
    referrer_policy_out.clear();
    sheet_charset_out = "UTF-8";
    const std::string resolved_key = ResourceLoader::resolve_url(ctx.base_url, raw_href);
    if (resolved_key.empty()) return false;

    if (cache) {
        auto it = cache->by_url.find(resolved_key);
        if (it != cache->by_url.end()) {
            if (!it->second.ok) return false;
            css_out = it->second.css_text;
            final_url_out = it->second.final_url;
            referrer_url_out = it->second.referrer_url;
            referrer_policy_out = it->second.referrer_policy;
            sheet_charset_out = it->second.charset.empty() ? "UTF-8" : it->second.charset;
            return true;
        }
        if (cache->external_fetches >= StyleSheetCache::kMaxExternalFetches) {
            return false;
        }
        ++cache->external_fetches;
    }

    ResourceResponse resp = ResourceLoader::load_for_page(raw_href, ctx);
    if (!resp.success) {
        if (cache) {
            cache->by_url[resolved_key] = StyleSheetCache::Entry{false, {}, {}, {}, {}, {}};
        }
        return false;
    }

    // What Chromium 158 refuses to apply as a stylesheet, measured case by
    // case in tools/nosniff/matrix.py: a response whose Content-Type is
    // present and is not `text/css` never applies, whatever the origin --
    // this used to be asked of cross-origin responses only (CSS2.1's
    // CSS-scary-data) -- and under X-Content-Type-Options: nosniff one with
    // no Content-Type at all does not apply either. `text/css` applies with
    // or without the header, and a missing Content-Type without the header
    // applies. A refusal caches as a failure, as a 404's does.
    if (!resp.content_type.empty()) {
        MimeType mime;
        const bool is_css = MimeType::parse(resp.content_type, mime) &&
                            mime.type == "text" && mime.subtype == "css";
        if (!is_css) {
            if (cache) cache->by_url[resolved_key] = StyleSheetCache::Entry{false, {}, {}, {}, {}, {}};
            return false;
        }
    } else if (ResourceLoader::has_nosniff(resp)) {
        if (cache) cache->by_url[resolved_key] = StyleSheetCache::Entry{false, {}, {}, {}, {}, {}};
        return false;
    }

    std::string chosen_charset;
    MimeType mime;
    if (MimeType::parse(resp.content_type, mime)) {
        if (const std::string* cs = mime.parameter("charset")) {
            chosen_charset = encoding_name_for_label(*cs);
        }
    }
    if (chosen_charset.empty()) {
        chosen_charset = sniff_css_at_charset(resp.body);
    }
    if (chosen_charset.empty() && !env_charset.empty()) {
        chosen_charset = encoding_name_for_label(env_charset);
    }
    if (chosen_charset.empty()) {
        chosen_charset = "UTF-8";
    }
    sheet_charset_out = chosen_charset;
    css_out = decode_text(resp.body, chosen_charset);
    final_url_out = resp.url.empty() ? resolved_key : resp.url;
    // Do not expose the post-redirect response URL of an opaque cross-origin
    // no-cors stylesheet as the referrer of its subresources; use the initial
    // request URL instead (matching Chromium `CSSStyleSheetResource::GetReferrer`).
    const bool opaque = (ctx.mode == RequestMode::NoCors && resp.cross_origin);
    referrer_url_out = opaque ? strip_url_fragment(resolved_key) : final_url_out;
    referrer_policy_out = extract_referrer_policy_header(resp);
    if (cache) {
        cache->by_url[resolved_key] = StyleSheetCache::Entry{
            true, final_url_out, css_out, referrer_url_out, referrer_policy_out, sheet_charset_out
        };
    }
    return true;
}

// Expands leading `@import "..."` / `@import url(...)` statements (up to depth 4)
// relative to `origin.base_url`, preserving exact cascade order (imported chunks
// precede the importing stylesheet's own rules) and keeping each stylesheet's
// own base URL, referrer URL, and `Referrer-Policy` header intact.
void collect_css_chunks(
    const std::string& css,
    const std::string& document_url,
    const std::string& doc_referrer_policy,
    const SheetOrigin& origin,
    const std::string& sheet_charset,
    StyleSheetCache* cache,
    std::unordered_set<std::string>& visited,
    int depth,
    std::vector<SheetChunk>& chunks_out,
    const ContentSecurityPolicy* csp = nullptr
) {
    if (depth >= 4 || css.find('@') == std::string::npos) {
        if (!css.empty()) chunks_out.push_back(SheetChunk{css, origin});
        return;
    }

    std::size_t i = 0;
    const std::size_t n = css.size();

    auto skip_ws_and_comments = [&]() {
        while (i < n) {
            if (std::isspace(static_cast<unsigned char>(css[i]))) {
                ++i;
            } else if (i + 1 < n && css[i] == '/' && css[i + 1] == '*') {
                i += 2;
                while (i + 1 < n && !(css[i] == '*' && css[i + 1] == '/')) ++i;
                if (i + 1 < n) i += 2;
                else i = n;
            } else {
                break;
            }
        }
    };

    skip_ws_and_comments();
    // Optional @charset "...";
    if (i + 8 <= n && ascii_lower_str(std::string_view(css).substr(i, 8)) == "@charset") {
        auto semi = css.find(';', i);
        if (semi != std::string::npos) {
            i = semi + 1;
            skip_ws_and_comments();
        }
    }

    std::size_t body_start = i;
    bool consumed_any_import = false;
    while (i + 7 <= n && ascii_lower_str(std::string_view(css).substr(i, 7)) == "@import") {
        std::size_t import_pos = i;
        i += 7;
        skip_ws_and_comments();
        std::string href;
        if (i + 4 <= n && ascii_lower_str(std::string_view(css).substr(i, 4)) == "url(") {
            i += 4;
            skip_ws_and_comments();
            char quote = 0;
            if (i < n && (css[i] == '\'' || css[i] == '"')) quote = css[i++];
            std::size_t start = i;
            if (quote) {
                while (i < n && css[i] != quote) ++i;
                href = css.substr(start, i - start);
                if (i < n && css[i] == quote) ++i;
                skip_ws_and_comments();
                if (i < n && css[i] == ')') ++i;
            } else {
                while (i < n && css[i] != ')' && !std::isspace(static_cast<unsigned char>(css[i]))) ++i;
                href = css.substr(start, i - start);
                skip_ws_and_comments();
                if (i < n && css[i] == ')') ++i;
            }
        } else if (i < n && (css[i] == '\'' || css[i] == '"')) {
            char quote = css[i++];
            std::size_t start = i;
            while (i < n && css[i] != quote) ++i;
            href = css.substr(start, i - start);
            if (i < n && css[i] == quote) ++i;
        } else {
            i = import_pos;
            break;
        }

        std::size_t media_start = i;
        while (i < n && css[i] != ';' && css[i] != '{') ++i;
        // `layer`, `layer(name)`, `supports(...)` and then the media list
        // (CSS Cascading 5 §4.1). A prelude the grammar refuses loads nothing.
        CssParser::ImportConditions conditions;
        const bool conditions_ok = CssParser::parse_import_conditions(
            std::string_view(css).substr(media_start, i - media_start), conditions);
        if (i < n && css[i] == ';') ++i;
        skip_ws_and_comments();
        body_start = i;
        consumed_any_import = true;

        if (!href.empty() && conditions_ok) {
            std::string wrapped_media;
            // An import whose `supports()` does not hold loads nothing that
            // applies, as one whose media does not match; the cascade keeps
            // none of its rules either way.
            const bool supports_holds = !conditions.supported ||
                CssParser::supports_condition_holds(CssParser::import_supports_condition(conditions.supports));
            if (supports_holds && media_matches_or_needs_wrapper(conditions.media, wrapped_media)) {
                // Referrer Policy §7.3 + Fetch `#main-fetch` step 2.7 (and
                // Chromium `StyleRuleImport::RequestStyleSheet` -> `SetReferrer`):
                // an `@import` carries its importing sheet's URL (or the
                // document's URL for an inline `<style>`) under that sheet's
                // `Referrer-Policy` header, falling back to the document's
                // effective policy when the sheet sent none.
                ResourceRequestContext sub_ctx;
                sub_ctx.document_url = document_url;
                sub_ctx.base_url = origin.base_url;
                sub_ctx.mode = RequestMode::NoCors;
                sub_ctx.send_referrer = true;
                sub_ctx.referrer_url = origin.referrer_url;
                sub_ctx.referrer_policy = origin.referrer_policy.empty()
                                              ? doc_referrer_policy
                                              : origin.referrer_policy;
                const std::string resolved = ResourceLoader::resolve_url(origin.base_url, href);
                if (csp && !resolved.empty() && !csp->allows_url("style-src-elem", resolved, document_url)) {
                    // Blocked by CSP style-src-elem / style-src / default-src.
                } else if (!resolved.empty() && visited.insert(resolved).second) {
                    std::string sub_css;
                    std::string sub_final_url;
                    std::string sub_referrer_url;
                    std::string sub_referrer_policy;
                    std::string sub_charset;
                    if (load_css_resource(href, sub_ctx, sheet_charset, cache,
                                          sub_css, sub_final_url, sub_referrer_url,
                                          sub_referrer_policy, sub_charset)) {
                        const bool inserted_final =
                            (!sub_final_url.empty() && sub_final_url != resolved)
                                ? visited.insert(sub_final_url).second
                                : false;
                        const SheetOrigin sub_origin{
                            sub_final_url,
                            sub_referrer_url,
                            sub_referrer_policy,
                            /*is_external=*/true
                        };
                        const std::size_t before = chunks_out.size();
                        collect_css_chunks(sub_css, document_url, doc_referrer_policy,
                                           sub_origin, sub_charset, cache, visited,
                                           depth + 1, chunks_out, csp);
                        if (!wrapped_media.empty()) {
                            for (std::size_t k = before; k < chunks_out.size(); ++k) {
                                chunks_out[k].css_text =
                                    "@media " + wrapped_media + " {\n" + chunks_out[k].css_text + "\n}";
                            }
                        }
                        // `layer` and `layer(name)` put the sheet in a layer of its own:
                        // an anonymous one for the bare keyword, as `@layer { }` is.
                        if (conditions.layered) {
                            const std::string layer_prelude =
                                conditions.layer.empty() ? std::string("@layer") : "@layer " + conditions.layer;
                            for (std::size_t k = before; k < chunks_out.size(); ++k) {
                                chunks_out[k].css_text =
                                    layer_prelude + " {\n" + chunks_out[k].css_text + "\n}";
                            }
                        }
                        if (inserted_final) visited.erase(sub_final_url);
                    }
                    visited.erase(resolved);
                }
            }
        }
    }

    if (!consumed_any_import) {
        if (!css.empty()) chunks_out.push_back(SheetChunk{css, origin});
        return;
    }
    if (body_start < n) {
        chunks_out.push_back(SheetChunk{css.substr(body_start), origin});
    }
}

std::string extract_pi_attr(std::string_view data, std::string_view name) {
    std::size_t pos = 0;
    while (pos < data.size()) {
        while (pos < data.size() && std::isspace(static_cast<unsigned char>(data[pos]))) ++pos;
        std::size_t kstart = pos;
        while (pos < data.size() && data[pos] != '=' && !std::isspace(static_cast<unsigned char>(data[pos]))) ++pos;
        std::string_view key = data.substr(kstart, pos - kstart);
        while (pos < data.size() && std::isspace(static_cast<unsigned char>(data[pos]))) ++pos;
        if (pos >= data.size() || data[pos] != '=') {
            while (pos < data.size() && !std::isspace(static_cast<unsigned char>(data[pos]))) ++pos;
            continue;
        }
        ++pos;
        while (pos < data.size() && std::isspace(static_cast<unsigned char>(data[pos]))) ++pos;
        if (pos >= data.size() || (data[pos] != '"' && data[pos] != '\'')) continue;
        char q = data[pos++];
        std::size_t vstart = pos;
        while (pos < data.size() && data[pos] != q) ++pos;
        std::string_view val = data.substr(vstart, pos - vstart);
        if (pos < data.size()) ++pos;
        if (key == name) return std::string(val);
    }
    return {};
}

} // namespace

ResourceRequestContext DocumentStyles::request_context(
    const Document& doc,
    RequestMode mode,
    bool include_credentials
) {
    ResourceRequestContext ctx;
    ctx.document_url = doc.url();
    ctx.base_url = ctx.document_url;
    ctx.mode = mode;
    ctx.include_credentials = include_credentials;
    // A page's subresources — its images, its background layers, its
    // stylesheets, its fonts — send a `Referer` the way its fetch() and
    // XMLHttpRequest have since Phase 878: from the document, worked out by
    // the policy container's policy (Phase 919; the policy itself is read
    // since Phase 896). The element sites override it with their own
    // `referrerpolicy` attribute where one is given.
    ctx.send_referrer = true;
    ctx.referrer_url = ctx.document_url;
    ctx.referrer_policy = doc.effective_referrer_policy();

    // HTML Standard §4.2.3: first `<base href>` in tree order sets document base URL.
    Url doc_url;
    const bool have_doc_url = Url::parse(ctx.document_url, nullptr, doc_url);
    for_each_descendant(doc, [&](const Node& node) {
        if (!node.is_element()) return true;
        const auto& el = static_cast<const Element&>(node);
        if (!el.is_foreign() && el.tag_name() == "base" && el.has_attribute("href")) {
            const std::string raw_href = std::string(trim_ascii(el.get_attribute("href")));
            Url resolved_base;
            if (Url::parse(raw_href, have_doc_url ? &doc_url : nullptr, resolved_base)) {
                ctx.base_url = resolved_base.href();
            }
            return false; // stop walk after first <base href>
        }
        return true;
    });

    return ctx;
}

void DocumentStyles::untag_sheet_url(
    const Document& doc,
    const std::string& url_spec,
    std::string& url_out,
    const CssUrlOrigin*& origin_out
) {
    origin_out = nullptr;
    url_out = url_spec;
    if (url_spec.size() < 4 || url_spec[0] != '\x01') return;
    const std::size_t end = url_spec.find('\x01', 1);
    if (end == std::string::npos) return;
    const std::string_view header(url_spec.data() + 1, end - 1);
    const std::size_t colon = header.find(':');
    if (colon == std::string_view::npos) return;
    std::uint64_t nonce = 0;
    std::uint64_t idx64 = 0;
    if (!parse_u64_strict(header.substr(0, colon), nonce)) return;
    if (!parse_u64_strict(header.substr(colon + 1), idx64)) return;
    if (idx64 > std::numeric_limits<std::size_t>::max()) return;
    const CssUrlOrigin* found = doc.css_url_origin(static_cast<std::size_t>(idx64));
    if (!found) return;
    if (nonce != doc.css_url_origin_nonce()) return;
    url_out = url_spec.substr(end + 1);
    origin_out = found;
}

StyleResolver DocumentStyles::build_resolver(
    const Document& doc,
    StyleSheetCache* cache,
    float viewport_width,
    float viewport_height
) {
    StyleResolver resolver;
    resolver.set_viewport(viewport_width, viewport_height);
    resolver.set_device_viewport(doc.device_width(), doc.device_height());

    const ResourceRequestContext base_ctx = request_context(doc, RequestMode::NoCors, false);
    const std::string doc_policy = base_ctx.referrer_policy;
    std::size_t font_face_count = 0;
    // A document may have any number of stylesheets, and the walk reads them
    // all, as Chromium does. The 256-sheet bound that stood here since
    // Phase 36 dropped every sheet after the 256th, so a page of 300 `<style>`
    // elements had no rule, and no generated box, after its 255th (row 113).
    // The script-facing cascade (`DomStyleBindings.cpp`) never had the bound,
    // so the two cascades disagreed about a page of this shape.

    auto add_chunks = [&](std::vector<SheetChunk>& chunks, const std::string& wrapped_media) {
        for (SheetChunk& chunk : chunks) {
            if (!wrapped_media.empty()) {
                chunk.css_text = "@media " + wrapped_media + " {\n" + chunk.css_text + "\n}";
            }
            StyleSheet parsed = CssParser::parse(chunk.css_text);
            if (chunk.origin.is_external) {
                tag_external_background_urls(parsed, doc, chunk.origin);
            }
            resolver.add_stylesheet(parsed);
            const ResourceRequestContext font_ctx = chunk.origin.is_external
                                                        ? make_external_subresource_ctx(base_ctx, chunk.origin)
                                                        : base_ctx;
            register_font_faces(parsed, chunk.origin.base_url, font_ctx, font_face_count);
        }
    };

    for_each_descendant(doc, [&](const Node& node) {
        if (node.is_processing_instruction()) {
            const auto& pi = static_cast<const ProcessingInstruction&>(node);
            if (pi.target() == "xml-stylesheet") {
                const std::string type = extract_pi_attr(pi.data(), "type");
                const std::string href = std::string(trim_ascii(extract_pi_attr(pi.data(), "href")));
                const std::string alternate = ascii_lower_str(extract_pi_attr(pi.data(), "alternate"));
                const std::string media = extract_pi_attr(pi.data(), "media");
                std::string pi_env_cs = encoding_name_for_label(extract_pi_attr(pi.data(), "charset"));
                if (pi_env_cs.empty()) pi_env_cs = doc.character_set();
                std::string wrapped_media;
                if (!href.empty() && alternate != "yes" && is_css_type_attr(type) &&
                    media_matches_or_needs_wrapper(media, wrapped_media)) {
                    std::string css_text;
                    std::string final_url;
                    std::string referrer_url;
                    std::string referrer_policy;
                    std::string sheet_cs;
                    if (load_css_resource(href, base_ctx, pi_env_cs, cache,
                                          css_text, final_url, referrer_url,
                                          referrer_policy, sheet_cs)) {
                        std::unordered_set<std::string> visited{final_url};
                        const std::string resolved_href = ResourceLoader::resolve_url(base_ctx.base_url, href);
                        if (!resolved_href.empty()) visited.insert(resolved_href);
                        const SheetOrigin origin{final_url, referrer_url, referrer_policy, /*is_external=*/true};
                        std::vector<SheetChunk> chunks;
                        collect_css_chunks(css_text, base_ctx.document_url, doc_policy,
                                           origin, sheet_cs, cache, visited, 0, chunks, &doc.csp());
                        add_chunks(chunks, wrapped_media);
                    }
                }
            }
            return true;
        }

        if (!node.is_element()) return true;
        const auto& el = static_cast<const Element&>(node);
        const std::string& tag = el.tag_name();

        if (tag == "style") {
            // A `<style>` element has no `disabled` content attribute (HTML
            // §4.2.6): the sheet's own disabled flag -- the one `sheet.disabled`
            // and `styleEl.disabled` write -- is what takes it out of the
            // cascade, and `<style disabled>` / `setAttribute("disabled", "")`
            // leave the sheet applied (Chromium 158).
            if (!is_css_type_attr(el.get_attribute("type"))) return true;
            std::string css_text = el.text_content();
            const auto* cssom = doc.cssom_sheet(el, css_text);
            if (cssom && cssom->disabled) return true;
            if (!doc.csp().allows_inline_content("style-src-elem", css_text, el.get_attribute("nonce"))) return true;
            const std::string media = cssom && cssom->media_attribute == el.get_attribute("media")
                ? cssom->media : el.get_attribute("media");
            std::string wrapped_media;
            if (!media_matches_or_needs_wrapper(media, wrapped_media)) return true;
            std::unordered_set<std::string> visited;
            const SheetOrigin origin{base_ctx.base_url, base_ctx.document_url, doc_policy, /*is_external=*/false};
            std::vector<SheetChunk> chunks;
            if (cssom && cssom->serialize) css_text = cssom->serialize();
            collect_css_chunks(css_text, base_ctx.document_url, doc_policy,
                               origin, doc.character_set(), cache, visited, 0, chunks, &doc.csp());
            add_chunks(chunks, wrapped_media);
            return true;
        }

        if (tag == "link") {
            if (el.has_attribute("disabled")) return true;
            if (!is_stylesheet_rel(el.get_attribute("rel"))) return true;
            if (!is_css_type_attr(el.get_attribute("type"))) return true;
            const std::string href = std::string(trim_ascii(el.get_attribute("href")));
            if (href.empty()) return true;
            const std::string csp_href = ResourceLoader::resolve_url(base_ctx.base_url, href);
            if (!csp_href.empty() &&
                !doc.csp().allows_url("style-src-elem", csp_href, doc.url(), el.get_attribute("nonce"))) {
                return true;
            }
            std::string wrapped_media;
            if (!media_matches_or_needs_wrapper(el.get_attribute("media"), wrapped_media)) return true;

            ResourceRequestContext link_ctx = base_ctx;
            if (el.has_attribute("crossorigin")) {
                link_ctx.mode = RequestMode::Cors;
                if (ascii_lower_str(trim_ascii(el.get_attribute("crossorigin"))) == "use-credentials") {
                    link_ctx.include_credentials = true;
                }
            }
            // The link's own `referrerpolicy` attribute overrides the
            // document's for this one request (Phase 919); it does not apply
            // to the stylesheet's own `@import` or `url()` loads.
            link_ctx.referrer_policy = Document::element_referrer_policy(el, doc);

            std::string link_env_cs = encoding_name_for_label(el.get_attribute("charset"));
            if (link_env_cs.empty()) link_env_cs = doc.character_set();

            std::string css_text;
            std::string final_url;
            std::string referrer_url;
            std::string referrer_policy;
            std::string sheet_cs;
            if (load_css_resource(href, link_ctx, link_env_cs, cache,
                                  css_text, final_url, referrer_url,
                                  referrer_policy, sheet_cs)) {
                std::unordered_set<std::string> visited{final_url};
                const std::string resolved_href = ResourceLoader::resolve_url(link_ctx.base_url, href);
                if (!resolved_href.empty()) visited.insert(resolved_href);
                const SheetOrigin origin{final_url, referrer_url, referrer_policy, /*is_external=*/true};
                std::vector<SheetChunk> chunks;
                collect_css_chunks(css_text, link_ctx.document_url, doc_policy,
                                   origin, sheet_cs, cache, visited, 0, chunks, &doc.csp());
                add_chunks(chunks, wrapped_media);
            }
            return true;
        }

        return true;
    });

    // What a script built and the document adopted (`document.adoptedStyleSheets`),
    // in adoption order, after the document's own sheets -- the order CSSOM
    // gives them, so a later adopted rule wins over an earlier one at equal
    // specificity and both win over the document's.
    //
    // The CSSOM keeps its own model of a sheet, which this file cannot see: the
    // two models are different types, and the text a sheet was written from is
    // not kept after `insertRule`. So the record carries the sheet written back
    // to CSS, and it is parsed here exactly as a `<style>`'s text is. An
    // `@media` rule inside it needs no wrapper: `add_stylesheet` reads the
    // media rules the parser found.
    for (const auto& adopted : doc.adopted_sheets()) {
        if (!adopted || adopted->text.empty()) continue;
        const StyleSheet parsed = CssParser::parse(adopted->text);
        resolver.add_stylesheet(parsed);
        register_font_faces(parsed, doc.url(), base_ctx, font_face_count);
    }

    return resolver;
}

// --- The linked stylesheet, for the script-facing cascade --------------------
//
// `build_resolver` walks the tree and loads every `<style>` and
// `<link rel=stylesheet>` into a StyleResolver, which is what the layout
// paints. A script asking `getComputedStyle` reads a second cascade of its own
// (DomStyleBindings.cpp), and that one only ever collected `<style>` elements:
// a `<link>` has no text content, so the sheet a page actually links came out
// empty and every rule in it was missing from what script was told. The two
// cascades must agree, so this is the same fetch under the same rules.

bool DocumentStyles::load_stylesheet_text(
    const Element& element,
    const Document& doc,
    StyleSheetCache* cache,
    std::string& css_out,
    std::string& base_out
) {
    css_out.clear();
    base_out.clear();
    if (element.tag_name() == "style") {
        std::string text = element.text_content();
        if (!doc.csp().allows_inline_content("style-src-elem", text, element.get_attribute("nonce"))) return false;
        css_out = std::move(text);
        base_out = document_base(doc);
        return true;
    }
    if (element.tag_name() != "link") return false;
    if (element.has_attribute("disabled")) return false;
    if (!is_stylesheet_rel(element.get_attribute("rel"))) return false;
    if (!is_css_type_attr(element.get_attribute("type"))) return false;
    const std::string href = std::string(trim_ascii(element.get_attribute("href")));
    if (href.empty()) return false;
    // The `media` attribute is not consulted here: a sheet whose list does not
    // match is still a sheet with its rules (`cssRules` reads them), and only
    // the cascade skips it — the sheet's own MediaList decides there, Phase
    // 857. Filtering here answered `rules=0` for a `media="print"` link where
    // Chromium 158 answers the sheet's rule.

    ResourceRequestContext ctx = request_context(doc, RequestMode::NoCors, false);
    const std::string csp_href = ResourceLoader::resolve_url(ctx.base_url, href);
    if (!csp_href.empty() &&
        !doc.csp().allows_url("style-src-elem", csp_href, doc.url(), element.get_attribute("nonce"))) {
        return false;
    }
    if (element.has_attribute("crossorigin")) {
        ctx.mode = RequestMode::Cors;
        if (ascii_lower_str(trim_ascii(element.get_attribute("crossorigin"))) == "use-credentials") {
            ctx.include_credentials = true;
        }
    }
    ctx.referrer_policy = Document::element_referrer_policy(element, doc);
    std::string env_cs = encoding_name_for_label(element.get_attribute("charset"));
    if (env_cs.empty()) env_cs = doc.character_set();

    std::string final_url, referrer_url, referrer_policy, sheet_cs;
    if (!load_css_resource(href, ctx, env_cs, cache, css_out, final_url, referrer_url,
                           referrer_policy, sheet_cs)) {
        css_out.clear();
        return false;
    }
    base_out = final_url.empty() ? ResourceLoader::resolve_url(ctx.base_url, href) : final_url;
    return true;
}

bool DocumentStyles::load_import_text(
    const Document& doc,
    const std::string& base_url,
    const std::string& href,
    StyleSheetCache* cache,
    std::string& css_out,
    std::string& final_url_out
) {
    css_out.clear();
    final_url_out.clear();
    ResourceRequestContext ctx = request_context(doc, RequestMode::NoCors, false);
    if (!base_url.empty()) ctx.base_url = base_url;
    const std::string resolved = ResourceLoader::resolve_url(ctx.base_url, href);
    if (!resolved.empty() && !doc.csp().allows_url("style-src-elem", resolved, doc.url())) {
        return false;
    }
    std::string referrer_url, referrer_policy, sheet_cs;
    return load_css_resource(href, ctx, doc.character_set(), cache, css_out, final_url_out,
                             referrer_url, referrer_policy, sheet_cs);
}

std::string DocumentStyles::document_base(const Document& doc) {
    return request_context(doc, RequestMode::NoCors, false).base_url;
}

bool DocumentStyles::is_stylesheet_rel(std::string_view rel) {
    bool has_stylesheet = false;
    bool has_alternate = false;
    std::size_t i = 0;
    while (i < rel.size()) {
        while (i < rel.size() && std::isspace(static_cast<unsigned char>(rel[i]))) ++i;
        const std::size_t start = i;
        while (i < rel.size() && !std::isspace(static_cast<unsigned char>(rel[i]))) ++i;
        if (i > start) {
            const std::string tok = ascii_lower_str(rel.substr(start, i - start));
            if (tok == "stylesheet") has_stylesheet = true;
            else if (tok == "alternate") has_alternate = true;
        }
    }
    return has_stylesheet && !has_alternate;
}

bool DocumentStyles::is_css_type_attr(std::string_view raw_type) {
    raw_type = trim_ascii(raw_type);
    if (raw_type.empty()) return true;
    auto semi = raw_type.find(';');
    if (semi != std::string_view::npos) raw_type = trim_ascii(raw_type.substr(0, semi));
    return ascii_lower_str(raw_type) == "text/css";
}

bool DocumentStyles::load_linked_stylesheet(
    const Element& link,
    const Document& doc,
    StyleSheetCache* cache,
    std::string& css_out
) {
    css_out.clear();
    if (link.tag_name() != "link") return false;
    if (link.has_attribute("disabled")) return false;
    if (!is_stylesheet_rel(link.get_attribute("rel"))) return false;
    if (!is_css_type_attr(link.get_attribute("type"))) return false;
    const std::string href = std::string(trim_ascii(link.get_attribute("href")));
    if (href.empty()) return false;
    std::string wrapped_media;
    if (!media_matches_or_needs_wrapper(link.get_attribute("media"), wrapped_media)) return false;

    ResourceRequestContext ctx = request_context(doc, RequestMode::NoCors, false);
    if (link.has_attribute("crossorigin")) {
        ctx.mode = RequestMode::Cors;
        if (ascii_lower_str(trim_ascii(link.get_attribute("crossorigin"))) == "use-credentials") {
            ctx.include_credentials = true;
        }
    }
    const std::string doc_policy = ctx.referrer_policy;
    // The link's own `referrerpolicy` attribute overrides the document's
    // for this one request (Phase 919); it does not apply to `@import` loads
    // initiated by the stylesheet itself.
    ctx.referrer_policy = Document::element_referrer_policy(link, doc);
    std::string env_cs = encoding_name_for_label(link.get_attribute("charset"));
    if (env_cs.empty()) env_cs = doc.character_set();

    std::string css_text;
    std::string final_url;
    std::string referrer_url;
    std::string referrer_policy;
    std::string sheet_cs;
    if (!load_css_resource(href, ctx, env_cs, cache,
                           css_text, final_url, referrer_url,
                           referrer_policy, sheet_cs)) return false;
    std::unordered_set<std::string> visited{final_url};
    const std::string resolved_href = ResourceLoader::resolve_url(ctx.base_url, href);
    if (!resolved_href.empty()) visited.insert(resolved_href);
    const SheetOrigin origin{final_url, referrer_url, referrer_policy, /*is_external=*/true};
    std::vector<SheetChunk> chunks;
    collect_css_chunks(css_text, ctx.document_url, doc_policy,
                       origin, sheet_cs, cache, visited, 0, chunks, &doc.csp());
    std::string expanded;
    for (std::size_t i = 0; i < chunks.size(); ++i) {
        if (i > 0) expanded.push_back('\n');
        expanded += chunks[i].css_text;
    }
    if (!wrapped_media.empty()) expanded = "@media " + wrapped_media + " {\n" + expanded + "\n}";
    css_out = std::move(expanded);
    return true;
}

} // namespace litebird
