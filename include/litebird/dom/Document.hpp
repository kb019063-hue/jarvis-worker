#pragma once

#include "litebird/dom/Node.hpp"
#include "litebird/dom/Element.hpp"
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <memory>
#include <optional>
#include <vector>
#include <unordered_map>

namespace litebird {

struct ImageData;
struct AnimatedImage;
struct StyleSheetCache;

/// Originating external stylesheet metadata for CSS `url()` loads
/// (Referrer Policy §7.3; Chromium `CSSStyleSheetResource::GetReferrer()`).
struct CssUrlOrigin {
    std::string base_url;        ///< Final post-redirect stylesheet URL for relative URL resolution.
    std::string referrer_url;    ///< Pre-stripping referrer URL (`final_url` if CORS-same-origin, else request URL).
    std::string referrer_policy; ///< Stylesheet `Referrer-Policy` header, or `"strict-origin-when-cross-origin"` when absent.
};

/// Document type information retained from the tokenizer.
struct Doctype {
    bool present{false};
    std::string name;
    std::string public_id;
    std::string system_id;
    /// How many children of the document come before the doctype: the
    /// comments written ahead of it. The doctype is kept here and not among
    /// the children, and this is its place among them.
    std::size_t preceding_children{0};
};

/// Document mode, which changes a handful of parser and CSS behaviours.
enum class QuirksMode {
    NoQuirks,
    Quirks,
    LimitedQuirks
};

class Document;

/// `document.doctype`: the doctype as a node. Made on demand from the
/// document's Doctype record and never one of its children(); see
/// NodeType::DocumentType.
class DocumentTypeNode : public Node {
public:
    DocumentTypeNode(std::string name, std::string public_id, std::string system_id)
        : Node(NodeType::DocumentType), m_name(std::move(name)), m_public_id(std::move(public_id)),
          m_system_id(std::move(system_id)) {}

    const std::string& name() const { return m_name; }
    const std::string& public_id() const { return m_public_id; }
    const std::string& system_id() const { return m_system_id; }

    /// The document this is the doctype of; empty once it was removed.
    std::shared_ptr<Document> document() const { return m_document.lock(); }
    void set_document(const std::shared_ptr<Document>& document) { m_document = document; }

    std::string text_content() const override { return std::string(); }

private:
    std::string m_name;
    std::string m_public_id;
    std::string m_system_id;
    std::weak_ptr<Document> m_document;
};

class Document : public Node {
public:
    using LayoutUpdater = std::function<void(Document&)>;

    Document();
    ~Document() override;

    void set_doctype(Doctype d) { m_doctype = std::move(d); m_doctype_node.reset(); }
    const Doctype& doctype() const { return m_doctype; }
    bool has_doctype() const { return m_doctype.present; }
    /// The doctype as a node, the same one every time; null without a doctype.
    std::shared_ptr<DocumentTypeNode> doctype_node();
    /// The same, only if it has been made already.
    DocumentTypeNode* existing_doctype_node() const { return m_doctype_node.get(); }
    /// Takes the doctype out of the document (`doctype.remove()`).
    void remove_doctype();
    /// Makes `node`, which a script made, the doctype: `document.doctype`
    /// is that same object from now on. `preceding` is how many of the
    /// children stand before it.
    void adopt_doctype_node(const std::shared_ptr<DocumentTypeNode>& node, std::size_t preceding);
    /// The doctype's place among the children moves with what is put in
    /// and taken out before it. Called by Node for every such change.
    void note_child_inserted(std::size_t index) {
        if (m_doctype.present && index < m_doctype.preceding_children) ++m_doctype.preceding_children;
    }
    void note_child_removed(std::size_t index) {
        if (m_doctype.present && index < m_doctype.preceding_children) --m_doctype.preceding_children;
    }
    void note_children_taken() { m_doctype.preceding_children = 0; }
    /// For a node inserted "before the doctype": it went in where the
    /// doctype stood, and the doctype now stands after it.
    void move_doctype_after(std::size_t more_children) {
        if (m_doctype.present) m_doctype.preceding_children += more_children;
    }

    // --- What a script asks a document besides its tree ------------------------
    /// The address the document was loaded from; "about:blank" for one a
    /// script made.
    const std::string& url() const { return m_url; }
    void set_url(std::string url) { m_url = std::move(url); }
    /// "loading", "interactive" or "complete".
    const std::string& ready_state() const { return m_ready_state; }
    void set_ready_state(std::string state) { m_ready_state = std::move(state); }
    /// The element that has focus; null when it is the body's by default.
    std::shared_ptr<Element> focused_element() const { return m_focused.lock(); }
    void set_focused_element(const std::shared_ptr<Element>& element) { m_focused = element; }
    /// The dialog `showModal()` opened, while it is still open. A dialog that
    /// was removed from the document stops being modal without telling anyone,
    /// which is what the weak pointer is for.
    std::shared_ptr<Element> modal_dialog() const { return m_modal_dialog.lock(); }
    void set_modal_dialog(const std::shared_ptr<Element>& dialog) { m_modal_dialog = dialog; }
    /// True for a node a modal dialog puts out of reach: the document has an
    /// open modal dialog, and this node is neither it nor inside it. (HTML
    /// calls the rest of the document "inert" while the dialog is showing.)
    /// The dialog's own descendants answer false, and so does everything when
    /// the dialog has left the document.
    bool is_inert(const Node& node) const;
    /// The <script> element being run, for `document.currentScript`.
    std::shared_ptr<Element> current_script() const { return m_current_script.lock(); }
    void set_current_script(const std::shared_ptr<Element>& script) { m_current_script = script; }
    /// The document that owns the contents of this document's <template>
    /// elements: a separate one with no window, so that nothing in a template
    /// runs or loads. Made on first use; a template document answers itself.
    std::shared_ptr<Document> template_document();
    Document* existing_template_document() const { return m_template_document.get(); }
    /// True for the one document a window shows; false for those a script
    /// creates (createHTMLDocument, DOMParser) and for template_document().
    bool has_window() const { return m_has_window; }
    void set_has_window(bool value) { m_has_window = value; }
    /// True for a document created without a browsing context (template_document,
    /// createHTMLDocument, DOMParser, createDocument, new Document, cloneNode),
    /// while leaving standalone C++ documents with no script realm untouched.
    bool is_windowless() const { return !m_has_window && (m_windowless || script_object() != nullptr); }
    void set_windowless(bool value) { m_windowless = value; }
    /// The id of the DOM Realm whose Window currently shows this document (0 if none).
    uint64_t browsing_realm_id() const { return m_browsing_realm_id; }
    void set_browsing_realm_id(uint64_t id) { m_browsing_realm_id = id; }
    /// True when sandboxed without `allow-same-origin` (unique opaque origin `"null"`).
    bool has_opaque_origin() const { return m_opaque_origin; }
    void set_opaque_origin(bool value) { m_opaque_origin = value; }
    /// Creator/container origin URL inherited by `about:blank` and `about:srcdoc` frames.
    const std::string& inherited_origin_url() const { return m_inherited_origin_url; }
    void set_inherited_origin_url(std::string url) { m_inherited_origin_url = std::move(url); }
    /// Fallback base URL for `iframe srcdoc` and `about:blank` child documents (HTML §4.2.3).
    const std::string& fallback_base_url() const { return m_fallback_base_url; }
    void set_fallback_base_url(std::string url) { m_fallback_base_url = std::move(url); }

    /// The document's referrer policy (Referrer Policy §6, HTML §6.5): the
    /// `<meta name="referrer">` directives of the parse, and the response's
    /// `Referrer-Policy` header. Each is stored already parsed —
    /// `parse_referrer_policy` — so an unknown or absent one is the empty
    /// string, which leaves the default policy
    /// (`strict-origin-when-cross-origin`, the empty answer of
    /// `ResourceRequestContext::referrer_policy`).
    ///
    /// The parse is the one the Referrer Policy gives a policy list: split on
    /// commas, trim the ASCII whitespace around each piece, and keep the last
    /// piece that names a policy — an unknown name is ignored, not kept, and
    /// a list with no known name answers "". `legacy` adds HTML §4.2.5's
    /// meta-only keywords: `never` is `no-referrer`, `default` is
    /// `no-referrer-when-downgrade`, `always` is `unsafe-url` (Chromium 158
    /// maps them; the header does not take them).
    static std::string parse_referrer_policy(std::string_view text, bool legacy = false);
    const std::string& meta_referrer_policy() const { return m_meta_referrer_policy; }
    void set_meta_referrer_policy(std::string policy) { m_meta_referrer_policy = std::move(policy); }
    const std::string& header_referrer_policy() const { return m_header_referrer_policy; }
    void set_header_referrer_policy(std::string policy) { m_header_referrer_policy = std::move(policy); }
    /// What the document's own requests use when they carry no
    /// `referrerPolicy` of their own: the meta's policy when the parse gave
    /// one, else the header's. The meta wins where both are present, in
    /// whatever order the page wrote them — the policy container is the
    /// response header's first and the meta updates it as the parse goes,
    /// which is what Chromium 158 answers (measured by the landing watch on
    /// 7 December 2026, both orders; the row's "the header takes
    /// precedence" was wrong there).
    std::string effective_referrer_policy() const {
        return m_meta_referrer_policy.empty() ? m_header_referrer_policy : m_meta_referrer_policy;
    }

    /// Whether the element's `rel` list carries the `noreferrer` keyword
    /// (HTML §4.2.5.3): a whitespace-separated token list, matched
    /// case-insensitively. An anchor or area that has it sends no referrer
    /// on its navigation, whatever its `referrerpolicy` attribute says.
    static bool element_sends_no_referrer(const Element& element);

    /// The policy an element's own requests use (Phase 919): the
    /// `referrerpolicy` attribute when it names one of the eight canonical
    /// policies — the attribute takes HTML §4.2.5's canonical names, not the
    /// meta's legacy keywords — and the document's effective policy when the
    /// attribute is absent or junk.
    static std::string element_referrer_policy(const Element& element, const Document& document);

    /// The referrer this document was loaded with, already processed by the
    /// policy its navigation used: the address of the page that navigated
    /// here, its origin alone for a cross-origin one under the default
    /// policy, "" when the policy said none. `document.referrer` answers
    /// it (Phase 919).
    const std::string& referrer_url() const { return m_referrer_url; }
    void set_referrer_url(std::string url) { m_referrer_url = std::move(url); }

    /// "text/html" for a document the HTML parser made and for one made by
    /// createHTMLDocument(); an XML type ("application/xml",
    /// "application/xhtml+xml", "image/svg+xml", ...) for one the XML parser
    /// made, createDocument() made, or `new Document()` made.
    const std::string& content_type() const { return m_content_type; }
    void set_content_type(std::string type) {
        m_content_type = std::move(type);
        m_is_html = m_content_type == "text/html";
    }
    /// Canonical WHATWG encoding name (`document.characterSet`), `"UTF-8"` by default.
    bool scripting_enabled() const { return m_scripting_enabled; }
    void set_scripting_enabled(bool enabled) { m_scripting_enabled = enabled; }
    const std::string& character_set() const { return m_character_set; }
    void set_character_set(std::string cs) { m_character_set = std::move(cs); }
    /// §13.2.3.1's encoding confidence: true once the transport label, the
    /// byte order mark or the meta prescan named the encoding (certain), and
    /// false while the document runs on the fallback default (tentative). A
    /// certain encoding is the document's own — a later `<meta>` cannot
    /// change it (§13.2.6.5).
    bool encoding_confidence_certain() const { return m_encoding_confidence_certain; }
    void set_encoding_confidence_certain(bool certain) { m_encoding_confidence_certain = certain; }
    /// The DOM standard's "HTML document". In one, the names of HTML
    /// elements and of their attributes are matched without regard to case
    /// and shown in upper case; in an XML document a name is what it is.
    bool is_html_document() const { return m_is_html; }
    /// True for what createDocument() returns: the one kind of document
    /// whose script object is an XMLDocument.
    bool is_xml_document_object() const { return m_xml_document_object; }
    void set_xml_document_object(bool value) { m_xml_document_object = value; }

    void set_quirks_mode(QuirksMode m) { m_quirks_mode = m; }
    QuirksMode quirks_mode() const { return m_quirks_mode; }

    const std::string& title() const { return m_title; }
    void set_title(std::string t) { m_title = std::move(t); }

    /// Set while the HTML parser is running and cleared when it finishes: the
    /// text `document.write()` inserts at the insertion point the parser has
    /// reached. There is no parser between pages, so this is null then, and
    /// `document.write()` after the load has nothing to write into.
    using ParserWrite = std::function<void(std::string_view)>;
    void set_parser_write(ParserWrite write) { m_parser_write = std::move(write); }
    bool has_parser_write() const { return static_cast<bool>(m_parser_write); }
    void parser_write(std::string_view text) { if (m_parser_write) m_parser_write(text); }

    std::shared_ptr<Element> document_element() const;
    std::shared_ptr<Element> head() const;
    std::shared_ptr<Element> body() const;

    std::shared_ptr<Element> get_element_by_id(const std::string& id) const;
    std::vector<std::shared_ptr<Element>> get_elements_by_tag_name(const std::string& tag) const;
    std::vector<std::shared_ptr<Element>> query_selector_all(const std::string& selector) const;
    std::shared_ptr<Element> query_selector(const std::string& selector) const;

    std::shared_ptr<Element> create_element(const std::string& tag_name);
    std::shared_ptr<Text> create_text_node(const std::string& text);
    std::shared_ptr<Node> create_document_fragment();

    // --- Live viewport & on-demand layout reflow -------------------------------
    void set_viewport_size(float width, float height) {
        if (m_viewport_width != width || m_viewport_height != height) {
            m_viewport_width = width;
            m_viewport_height = height;
            m_layout_tree_version = 0;
        }
    }
    float viewport_width() const { return m_viewport_width; }
    float viewport_height() const { return m_viewport_height; }
    void set_scroll_offset(float x, float y) {
        m_scroll_x = x;
        m_scroll_y = y;
    }
    float scroll_x() const { return m_scroll_x; }
    float scroll_y() const { return m_scroll_y; }

    void set_layout_updater(LayoutUpdater updater) {
        m_layout_updater = std::move(updater);
        m_layout_tree_version = 0;
    }
    bool has_layout_updater() const { return static_cast<bool>(m_layout_updater); }
    /// A layout pass is fresh when the tree has not moved *and* nothing has
    /// written to the CSSOM since it. `note_style_write` is what keeps the
    /// second half: a `insertRule`, a `deleteRule`, a `replaceSync`, a
    /// `sheet.disabled` or a declaration written through `rule.style` changes
    /// what the cascade says without touching the tree at all, and a layout
    /// that has already been read would be handed back as it was (Phase 1107).
    void mark_layout_clean() {
        m_layout_tree_version = tree_version();
        m_layout_style_writes = m_style_writes;
    }
    void invalidate_layout() {
        m_layout_tree_version = 0;
    }
    /// A CSSOM write landed: the next read of the layout is a new pass.
    void note_style_write() { ++m_style_writes; }
    /// Runs `m_layout_updater` if attached and the DOM/style tree has mutated
    /// since the last layout pass. No-op on standalone unit-test documents
    /// without a layout updater.
    void ensure_layout();
    /// Attaches the default CSS + LayoutTree reflow updater if none is set.
    void install_default_layout_updater();

    // --- Constructable stylesheets ---------------------------------------------
    /// One sheet a script built (`new CSSStyleSheet()`) and the document
    /// adopted (`document.adoptedStyleSheets = [...]`).
    ///
    /// `text` is the sheet written back to CSS, kept current by the CSSOM
    /// side on every `replaceSync`/`insertRule`/`deleteRule`; the layout side
    /// parses it into its own model at cascade build. `generation` is bumped
    /// with it so a record already built can tell it changed.
    struct AdoptedStyleSheet {
        std::string text;
        uint64_t generation{0};
    };

    /// The adopted sheets, in adoption order. Empty for a document no script
    /// has adopted one into.
    const std::vector<std::shared_ptr<AdoptedStyleSheet>>& adopted_sheets() const { return m_adopted_sheets; }
    /// Replaces the adopted list, as `document.adoptedStyleSheets = [...]` does.
    void set_adopted_sheets(std::vector<std::shared_ptr<AdoptedStyleSheet>> sheets) {
        m_adopted_sheets = std::move(sheets);
    }

    /// A `<style>` element's sheet as the CSSOM has left it, when a script has
    /// changed it: `disabled`, a rule `insertRule`d, `deleteRule`d, or a
    /// declaration written through `rule.style`. The layout's cascade reads a
    /// style element's *text*, so without this it applies the sheet as it was
    /// written and misses every CSSOM write (Phase 1107, finding 1107).
    ///
    /// Nothing is written out here. A write only *notes* the sheet and the
    /// realm that holds the CSSOM model; the text is made when the layout next
    /// reads, by `ScriptSheetText` (src/css/DocumentStyles.cpp), once for each
    /// sheet, however many writes reached it. Writing the whole sheet out on
    /// every write made 2,000 `insertRule`s into one sheet cost 7.8 s against
    /// `main`'s 9 ms, which is the cost the landing session asked away.
    struct ScriptSheetState {
        /// Weak, so that a record never keeps a `<style>` a page has dropped
        /// alive. Entries whose element has gone are reaped as writes come in.
        std::weak_ptr<Element> owner;
        /// The CSSOM's own model of this sheet. It is kept alive by being
        /// recorded: the layout's next read writes from it, and a sheet a
        /// script has written to must still be there to be read.
        std::shared_ptr<void> sheet;
        /// The realm the model is read by: `rule.cssText` is answered per
        /// realm. A weak pointer, so a record never keeps a page's script
        /// world alive; a write from a realm that has ended is not written
        /// out at all, which is what a realm that has ended can be said to
        /// have done.
        std::weak_ptr<void> realm;
        /// The CSS, made when the layout next reads this sheet; see
        /// `ScriptSheetText` (src/css/DocumentStyles.cpp).
        std::string text;
        /// The document's write count when `text` was made.
        uint64_t written_at{0};
        /// Notes that the sheet has changed since it was last written out.
        bool stale{false};
        /// Whether the cascade is to skip the sheet. Written only by the
        /// `disabled` setter -- a write about rules must not switch a sheet
        /// off or on -- and kept here rather than read from the sheet, so
        /// that the setter's last word is what the cascade obeys.
        bool disabled{false};
    };

    /// Records that a script has made this `<style>`'s sheet `sheet`. Called by
    /// every CSSOM write and by `sheet.disabled`, which is all a write does
    /// here: the text is made when the layout next reads. `disabled`, when
    /// given, is the setter's own word; every other write keeps what is
    /// recorded, so a rule write cannot switch a sheet on or off.
    void record_script_sheet(const std::shared_ptr<Element>& owner, std::shared_ptr<void> sheet,
                             std::weak_ptr<void> realm, std::optional<bool> disabled);
    /// What the CSSOM made of this element's sheet, or null when no script has
    /// written to it — or when the entry's sheet or document has gone.
    ScriptSheetState* script_sheet_state_of(const Element* owner);
    const ScriptSheetState* script_sheet_state_of(const Element* owner) const;
    /// Ends the record of a written sheet. The browser's sheet ends when the
    /// element's children change (a text set, a node added or taken away, a
    /// text node's data written), when the element leaves a document or
    /// enters one, and then what a script wrote to the old sheet is gone: the
    /// layout reads the element's text again, as it did before any write. The
    /// tree's own notifications call this (the landing session's `tx` page,
    /// 14 December).
    void end_script_sheet(const Element* owner);
    /// The element's own `disabled` is written. The record's `disabled` is the
    /// element's word from then on, not the setter's earlier one: the browser
    /// keeps the sheet (what a script inserted stays in it) and only switches
    /// it off or on. The record itself speaks until the sheet ends
    /// (`end_script_sheet`).
    void set_script_sheet_disabled(const Element* owner, bool disabled);
    /// The write count a record is written out at: `note_style_write` moves it
    /// on, and a record noted at the current count is up to date.
    uint64_t style_write_count() const { return m_style_writes; }

    // --- Per-document subresource caches (CSS & images) ------------------------
    StyleSheetCache& stylesheet_cache();
    std::shared_ptr<ImageData> find_cached_image(const std::string& resolved_url, bool& in_cache) const;
    void store_cached_image(const std::string& resolved_url, std::shared_ptr<ImageData> img);
    /// The animation a URL's image carries (multi-frame GIFs today). Two
    /// `<img>` of one URL share one AnimatedImage — one start instant, so
    /// they animate in phase, as one download does.
    std::shared_ptr<AnimatedImage> find_cached_animation(const std::string& resolved_url, bool& in_cache) const;
    void store_cached_animation(const std::string& resolved_url, std::shared_ptr<AnimatedImage> animation);
    bool allow_external_image_fetch();
    void clear_subresource_caches();

    /// Per-document registry of external stylesheet origins referenced by
    /// tagged `url()` background layers built in `DocumentStyles::build_resolver`.
    /// Entries are deduplicated and keyed with a per-document monotonic nonce so
    /// author-supplied control bytes in inline CSS cannot spoof an entry.
    std::uint64_t css_url_origin_nonce() const;
    std::size_t register_css_url_origin(const CssUrlOrigin& origin) const;
    const CssUrlOrigin* css_url_origin(std::size_t index) const;

protected:
    void dump_open(std::ostream& os, const std::string& indent, bool has_content) const override;

private:
    std::string m_title;
    ParserWrite m_parser_write;
    Doctype m_doctype;
    QuirksMode m_quirks_mode{QuirksMode::NoQuirks};
    std::shared_ptr<DocumentTypeNode> m_doctype_node;
    std::string m_url{"about:blank"};
    std::string m_ready_state{"complete"};
    std::weak_ptr<Element> m_focused;
    std::weak_ptr<Element> m_modal_dialog;
    std::weak_ptr<Element> m_current_script;
    std::shared_ptr<Document> m_template_document;
    bool m_is_template_document{false};
    bool m_has_window{false};
    bool m_windowless{false};
    uint64_t m_browsing_realm_id{0};
    bool m_opaque_origin{false};
    std::string m_inherited_origin_url;
    std::string m_fallback_base_url;
    /// The document's referrer policy, from `<meta name="referrer">` and from
    /// the response's `Referrer-Policy` header (Document's comment above).
    std::string m_meta_referrer_policy;
    std::string m_header_referrer_policy;
    /// What the navigation to this document carried as its referrer, after
    /// the policy; `document.referrer` answers it.
    std::string m_referrer_url;
    std::string m_content_type{"text/html"};
    bool m_scripting_enabled{false};
    std::string m_character_set{"UTF-8"};
    bool m_encoding_confidence_certain{false};
    bool m_is_html{true};
    bool m_xml_document_object{false};

    float m_viewport_width{1024.0f};
    float m_viewport_height{768.0f};
    float m_scroll_x{0.0f};
    float m_scroll_y{0.0f};
    LayoutUpdater m_layout_updater;
    uint64_t m_layout_tree_version{0};
    /// The CSSOM write count the last layout pass was built at, and the
    /// document's own count of CSSOM writes; see `note_style_write`.
    uint64_t m_layout_style_writes{0};
    uint64_t m_style_writes{0};
    bool m_in_layout_update{false};

    /// The stylesheets a script built and the document adopted, in order
    /// (`document.adoptedStyleSheets`). They live here rather than in the JS
    /// bindings because the cascade is built from the document, and they are
    /// CSS **text**: the layout's CSS model and the CSSOM's are separate
    /// types, and text is what an `insertRule`/`replaceSync` can always be
    /// written back to. See `Document::adopted_sheets`.
    std::vector<std::shared_ptr<AdoptedStyleSheet>> m_adopted_sheets;
    /// One entry per `<style>` a script has written to, keyed by the element so
    /// that a layout pass's walk finds it in constant time; a write loop over
    /// thousands of sheets was quadratic against a vector (Phase 1107).
    std::unordered_map<const Element*, ScriptSheetState> m_script_sheet_states;
    /// Writes since the last reap of the departed styles; see
    /// `Document::record_script_sheet`.
    std::size_t m_script_sheet_writes{0};

    std::unique_ptr<StyleSheetCache> m_stylesheet_cache;
    mutable std::uint64_t m_css_url_origin_nonce{0};
    mutable std::vector<CssUrlOrigin> m_css_url_origins;
    std::unordered_map<std::string, std::shared_ptr<ImageData>> m_image_cache;
    std::unordered_map<std::string, std::shared_ptr<AnimatedImage>> m_animation_cache;
    std::size_t m_external_image_fetches{0};
    static constexpr std::size_t kMaxExternalImageFetches = 256;

    // getElementById; see Document.cpp. The pointers are only read while the
    // tree is at the version the index was built at: an element cannot leave
    // the tree, let alone be freed, without the version moving on.
    mutable std::unordered_map<std::string, Element*> m_ids;
    mutable uint64_t m_ids_version{0};
    mutable uint64_t m_id_walk_version{0};
};

} // namespace litebird
