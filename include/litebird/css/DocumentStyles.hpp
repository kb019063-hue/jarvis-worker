#pragma once

#include "litebird/css/StyleResolver.hpp"
#include "litebird/css/StyleSheet.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <cstddef>
#include <string>
#include <unordered_map>

namespace litebird {

/// Per-document cache of fetched external stylesheets (keyed by resolved URL)
/// so repeated reflows (`getBoundingClientRect()`, resize, hover/click) do not
/// re-download external CSS over the network.
struct StyleSheetCache {
    struct Entry {
        bool ok{false};
        std::string final_url;
        std::string css_text;
        std::string referrer_url;
        std::string referrer_policy;
        std::string charset{"UTF-8"};
    };
    std::unordered_map<std::string, Entry> by_url;
    std::size_t external_fetches{0};
    static constexpr std::size_t kMaxExternalFetches = 128;

    void clear() {
        by_url.clear();
        external_fetches = 0;
    }
};

class DocumentStyles {
public:
    /// Computes the document base URL (`<base href>` if present and valid,
    /// otherwise `doc.url()`) and builds an origin-aware request context.
    static ResourceRequestContext request_context(
        const Document& doc,
        RequestMode mode = RequestMode::NoCors,
        bool include_credentials = false
    );

    /// The text of the stylesheet a `<link rel="stylesheet">` points at, loaded
    /// through the same request context, cache and `@import` expansion the
    /// layout uses, so that a script asking `getComputedStyle` sees exactly the
    /// rules that were painted. Answers false for anything that is not a
    /// stylesheet link or could not be read; `css_out` is then empty.
    static bool load_linked_stylesheet(
        const Element& link,
        const Document& doc,
        StyleSheetCache* cache,
        std::string& css_out
    );

    /// The text of the sheet a `<style>` or a `<link rel="stylesheet">` element
    /// is, *as written*: its `@import` rules kept, not expanded, so that the
    /// object model reads the rules the text held, and `base_out` the URL those
    /// rules resolve against — the document base URL for a `<style>`, and the
    /// sheet's own address (after redirects) for a `<link>`. Phase 1166: the
    /// cascade expands each `@import` through its own rule, so this one text
    /// serves both the object model and the cascade.
    static bool load_stylesheet_text(
        const Element& element,
        const Document& doc,
        StyleSheetCache* cache,
        std::string& css_out,
        std::string& base_out
    );

    /// The text an `@import` points at, loaded as the sheet it stands in would
    /// load it (its base URL the importing sheet's), with the address it
    /// finally came from. Answers false when the load failed, which is an
    /// import with no rules rather than an error to a page.
    static bool load_import_text(
        const Document& doc,
        const std::string& base_url,
        const std::string& href,
        StyleSheetCache* cache,
        std::string& css_out,
        std::string& final_url_out
    );

    /// The document base URL (`<base href>` if one is valid, else `doc.url()`),
    /// which a `<style>` element's `@import` rules resolve against.
    static std::string document_base(const Document& doc);

    /// True when `rel` names a stylesheet (and not an alternate one), which is
    /// the same test `build_resolver` makes before it loads a `<link>`.
    static bool is_stylesheet_rel(std::string_view rel);
    static bool is_css_type_attr(std::string_view raw_type);

    /// Extracts the plain URL and optional external stylesheet origin from a
    /// `BackgroundImageLayer::url` value produced by `build_resolver`. Untagged
    /// values (inline `<style>`, `style=""` attributes, adopted sheets, or
    /// mismatched nonces) leave `origin_out` null and copy `url_spec` unchanged.
    static void untag_sheet_url(
        const Document& doc,
        const std::string& url_spec,
        std::string& url_out,
        const CssUrlOrigin*& origin_out
    );

    /// Collects all `<style>`, `<link rel="stylesheet" href="...">`, and
    /// `<?xml-stylesheet ...?>` rules in exact document tree order (including
    /// `@import` rules up to depth 4) into a `StyleResolver`.
    static StyleResolver build_resolver(
        const Document& doc,
        StyleSheetCache* cache = nullptr,
        float viewport_width = 1024.0f,
        float viewport_height = 768.0f
    );
};

} // namespace litebird
