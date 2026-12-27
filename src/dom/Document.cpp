#include "litebird/dom/Document.hpp"
#include "litebird/common/TerminalText.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/layout/LayoutTree.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include <algorithm>
#include <atomic>
#include <queue>

namespace litebird {

Document::Document() : Node(NodeType::Document) {}
Document::~Document() = default;

bool Document::element_sends_no_referrer(const Element& element) {
    if (!element.has_attribute("rel")) return false;
    const std::string rel(element.get_attribute("rel"));
    auto lower_equal = [](const std::string& token, std::string_view word) {
        if (token.size() != word.size()) return false;
        for (std::size_t i = 0; i < word.size(); ++i) {
            char a = token[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (a != word[i]) return false;
        }
        return true;
    };
    std::size_t at = 0;
    while (at <= rel.size()) {
        const std::size_t space = rel.find_first_of(" \t\r\n\f", at);
        const std::string token =
            rel.substr(at, space == std::string::npos ? std::string::npos : space - at);
        if (!token.empty() && lower_equal(token, "noreferrer")) return true;
        if (space == std::string::npos) break;
        at = space + 1;
    }
    return false;
}

std::string Document::element_referrer_policy(const Element& element, const Document& document) {
    // HTML §4.2.5's `referrerpolicy` attribute: the value trimmed and
    // matched against the seven canonical names, case-insensitively — the
    // legacy meta keywords (`never`, `default`, `always`) are not the
    // attribute's, and an unknown value is the document's policy.
    const std::string raw(element.get_attribute("referrerpolicy"));
    std::size_t begin = 0;
    std::size_t end = raw.size();
    auto is_space = [](char ch) {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f';
    };
    while (begin < end && is_space(raw[begin])) ++begin;
    while (end > begin && is_space(raw[end - 1])) --end;
    const std::string named = parse_referrer_policy(std::string_view(raw).substr(begin, end - begin));
    if (!named.empty()) return named;
    return document.effective_referrer_policy();
}

std::string Document::parse_referrer_policy(std::string_view text, bool legacy) {
    // Referrer Policy §6.6's parse of a policy list, which HTML §6.5 gives
    // `<meta name="referrer">` too: split on commas, trim the ASCII
    // whitespace around each piece, and keep the last one that names a
    // policy. An unknown name is ignored — not kept — so a list with no
    // known name answers "" and the default policy stands. `legacy` adds
    // HTML §4.2.5's meta-only keywords, which Chromium maps: `never` is
    // `no-referrer`, `default` is `no-referrer-when-downgrade`, `always` is
    // `unsafe-url`. The header does not take them.
    auto lower_char = [](char ch) {
        return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch;
    };
    auto is_word = [](std::string_view piece, std::string_view word) {
        if (piece.size() != word.size()) return false;
        for (std::size_t i = 0; i < word.size(); ++i) {
            char a = piece[i];
            char b = word[i];
            if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
            if (a != b) return false;
        }
        return true;
    };
    // The canonical name a piece names, or nothing.
    auto names_a_policy = [legacy, &is_word](std::string_view piece) -> std::string_view {
        static constexpr std::string_view policies[] = {
            "no-referrer", "no-referrer-when-downgrade", "origin",
            "origin-when-cross-origin", "same-origin", "strict-origin",
            "strict-origin-when-cross-origin", "unsafe-url"};
        if (legacy) {
            if (is_word(piece, "never")) return "no-referrer";
            if (is_word(piece, "default")) return "no-referrer-when-downgrade";
            if (is_word(piece, "always")) return "unsafe-url";
        }
        for (const std::string_view known : policies) {
            if (is_word(piece, known)) return known;
        }
        return {};
    };
    auto is_space = [](char ch) {
        return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f';
    };
    std::string_view best;
    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = text.find(',', at);
        std::string_view piece = text.substr(at, comma == std::string_view::npos
                                                     ? text.size() - at
                                                     : comma - at);
        while (!piece.empty() && is_space(piece.front())) piece.remove_prefix(1);
        while (!piece.empty() && is_space(piece.back())) piece.remove_suffix(1);
        if (const std::string_view named = names_a_policy(piece); !named.empty()) best = named;
        if (comma == std::string_view::npos) break;
        at = comma + 1;
    }
    std::string policy(best);
    for (char& ch : policy) ch = lower_char(ch);
    return policy;
}

std::shared_ptr<Element> Document::document_element() const {
    for (const auto& ch : m_children) {
        if (ch->is_element()) {
            return std::static_pointer_cast<Element>(ch);
        }
    }
    return nullptr;
}

std::shared_ptr<Element> Document::head() const {
    auto doc_el = document_element();
    if (doc_el) {
        if (doc_el->tag_name() == "head") return doc_el;
        for (const auto& ch : doc_el->children()) {
            if (auto el = std::dynamic_pointer_cast<Element>(ch)) {
                if (el->tag_name() == "head") return el;
            }
        }
    }
    for (const auto& ch : m_children) {
        if (auto el = std::dynamic_pointer_cast<Element>(ch)) {
            if (el->tag_name() == "head") return el;
        }
    }
    return nullptr;
}

std::shared_ptr<Element> Document::body() const {
    auto doc_el = document_element();
    if (doc_el) {
        if (doc_el->tag_name() == "body") return doc_el;
        for (const auto& ch : doc_el->children()) {
            if (auto el = std::dynamic_pointer_cast<Element>(ch)) {
                if (el->tag_name() == "body") return el;
            }
        }
    }
    for (const auto& ch : m_children) {
        if (auto el = std::dynamic_pointer_cast<Element>(ch)) {
            if (el->tag_name() == "body") return el;
        }
    }
    return nullptr;
}

// The searches walk the tree without recursion (see TreeWalk.hpp). The first
// of them, the <title> lookup at the end of every parse, used to be where a
// page with 300,000 nested elements ended the process.
//
// getElementById was a walk over the whole document for every call, so a page
// that looks up each of its 20,000 rows by id took 5.6 seconds to do it. The
// second lookup with nothing changed in between builds an index; the first
// still walks, so a script that changes the page between one lookup and the
// next pays what it always paid and not for an index it would use once.
std::shared_ptr<Element> Document::get_element_by_id(const std::string& id) const {
    if (id.empty()) return nullptr;
    const uint64_t version = tree_version();
    if (m_ids_version != version) {
        if (m_id_walk_version != version) {
            m_id_walk_version = version;
            return descendant_with_id(id);
        }
        m_ids.clear();
        for_each_descendant(*this, [&](Node& node) {
            if (node.is_element()) {
                auto& element = static_cast<Element&>(node);
                const std::string* value = element.attribute("id");
                // emplace keeps the one that is there: the first in tree order.
                if (value && !value->empty()) m_ids.emplace(*value, &element);
            }
            return true;
        });
        m_ids_version = version;
    }
    auto found = m_ids.find(id);
    if (found == m_ids.end()) return nullptr;
    return std::static_pointer_cast<Element>(found->second->shared_from_this());
}

// A modal dialog puts everything outside it out of reach. The walk up is the
// dialog's own subtree test, and it is bounded by how deep the document is,
// which TreeWalk's callers already accept: a click or a Tab asks this once, not
// once per node.
bool Document::is_inert(const Node& node) const {
    std::shared_ptr<Element> dialog = m_modal_dialog.lock();
    if (!dialog || !dialog->is_connected()) return false;
    for (const Node* ancestor = &node; ancestor; ancestor = ancestor->parent().get()) {
        if (ancestor == dialog.get()) return false;
    }
    return true;
}

std::vector<std::shared_ptr<Element>> Document::get_elements_by_tag_name(const std::string& tag) const {
    return descendants_with_tag(tag);
}

std::vector<std::shared_ptr<Element>> Document::query_selector_all(const std::string& selector) const {
    return descendants_matching(selector);
}

std::shared_ptr<Element> Document::query_selector(const std::string& selector) const {
    return first_descendant_matching(selector);
}

std::shared_ptr<Element> Document::create_element(const std::string& tag_name) {
    auto el = std::make_shared<Element>(tag_name);
    el->set_owner_document(std::static_pointer_cast<Document>(shared_from_this()));
    return el;
}

std::shared_ptr<Text> Document::create_text_node(const std::string& text) {
    auto node = std::make_shared<Text>(text);
    node->set_owner_document(std::static_pointer_cast<Document>(shared_from_this()));
    return node;
}

std::shared_ptr<Node> Document::create_document_fragment() {
    auto node = std::make_shared<Node>(NodeType::DocumentFragment);
    node->set_owner_document(std::static_pointer_cast<Document>(shared_from_this()));
    return node;
}

std::shared_ptr<DocumentTypeNode> Document::doctype_node() {
    if (!m_doctype.present) return nullptr;
    if (!m_doctype_node) {
        auto self = std::static_pointer_cast<Document>(shared_from_this());
        m_doctype_node = std::make_shared<DocumentTypeNode>(m_doctype.name, m_doctype.public_id, m_doctype.system_id);
        m_doctype_node->set_document(self);
        m_doctype_node->set_owner_document(self);
    }
    return m_doctype_node;
}

void Document::adopt_doctype_node(const std::shared_ptr<DocumentTypeNode>& node, std::size_t preceding) {
    auto self = std::static_pointer_cast<Document>(shared_from_this());
    if (m_doctype_node && m_doctype_node != node) m_doctype_node->set_document(nullptr);
    Doctype record;
    record.present = true;
    record.name = node->name();
    record.public_id = node->public_id();
    record.system_id = node->system_id();
    record.preceding_children = std::min(preceding, children().size());
    m_doctype = std::move(record);
    m_doctype_node = node;
    node->set_document(self);
    node->set_owner_document(self);
    bump_dom_version();
    bump_tree_version();
}

void Document::remove_doctype() {
    if (m_doctype_node) m_doctype_node->set_document(nullptr);
    m_doctype_node.reset();
    m_doctype = Doctype{};
    bump_dom_version();
    bump_tree_version();
}

std::shared_ptr<Document> Document::template_document() {
    if (m_is_template_document) {
        return std::static_pointer_cast<Document>(shared_from_this());
    }
    if (!m_template_document) {
        m_template_document = std::make_shared<Document>();
        m_template_document->m_is_template_document = true;
        m_template_document->m_windowless = true;
        // HTML §4.12.3: an HTML document's associated inert template document
        // is an HTML document ("text/html") in no-quirks mode; every XML
        // document's is an XML document ("application/xml").
        m_template_document->set_content_type(m_is_html ? "text/html" : "application/xml");
    }
    return m_template_document;
}

void Document::set_cssom_sheet(const std::shared_ptr<Element>& owner, CssomSheet sheet) {
    sheet.owner = owner;
    m_cssom_sheets[owner.get()] = std::move(sheet);
    invalidate_layout();
}

const Document::CssomSheet* Document::cssom_sheet(const Element& owner, const std::string& source) const {
    auto found = m_cssom_sheets.find(&owner);
    if (found == m_cssom_sheets.end() || found->second.owner.lock().get() != &owner ||
        found->second.source != source) return nullptr;
    return &found->second;
}

void Document::forget_cssom_sheet(const Element& owner) {
    m_cssom_sheets.erase(&owner);
    // The layout's cascade read the snapshot that is gone; invalidate so the
    // next layout pass reads the element's text instead.
    invalidate_layout();
}

void Document::register_frame_element(const std::shared_ptr<Element>& frame) {
    if (!frame) return;
    bool present = false;
    std::vector<std::weak_ptr<Element>> kept;
    kept.reserve(m_frame_elements.size() + 1);
    for (const auto& w : m_frame_elements) {
        if (auto locked = w.lock()) {
            if (locked.get() == frame.get()) present = true;
            kept.push_back(w);
        }
    }
    if (!present) kept.push_back(frame);
    m_frame_elements = std::move(kept);
}

std::vector<std::shared_ptr<Element>> Document::live_frame_elements() {
    std::vector<std::shared_ptr<Element>> out;
    std::vector<std::weak_ptr<Element>> kept;
    out.reserve(m_frame_elements.size());
    kept.reserve(m_frame_elements.size());
    for (const auto& w : m_frame_elements) {
        if (auto locked = w.lock()) {
            out.push_back(locked);
            kept.push_back(w);
        }
    }
    m_frame_elements = std::move(kept);
    return out;
}

void Document::ensure_parent_layout_impl() {
    std::vector<std::shared_ptr<Document>> chain;
    std::shared_ptr<Document> cur = m_parent_document.lock();
    for (int depth = 0; cur && depth < 64; ++depth) {
        if (cur.get() == this) break;
        bool seen = false;
        for (const auto& existing : chain) {
            if (existing.get() == cur.get()) {
                seen = true;
                break;
            }
        }
        if (seen) break;
        chain.push_back(cur);
        cur = cur->parent_document();
    }
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        (*it)->ensure_layout();
    }
}

void Element::set_content_document(const std::shared_ptr<Document>& doc) {
    if (!doc && !m_rare) return;
    rare().content_document = doc;
    if (doc) {
        if (auto owner = owner_document()) {
            doc->set_parent_document(owner);
            if (auto self = std::dynamic_pointer_cast<Element>(weak_from_this().lock())) {
                owner->register_frame_element(self);
            }
            owner->bump_dom_version();
        }
    }
}

void Document::mark_layout_clean() {
    m_layout_tree_version = tree_version();
    m_layout_dom_version = m_dom_version;
    m_layout_device_width = device_width();
    m_layout_device_height = device_height();
    m_layout_adopted_generations.clear();
    for (const auto& sheet : m_adopted_sheets)
        m_layout_adopted_generations.push_back(sheet ? sheet->generation : 0);
}

void Document::ensure_layout() {
    if (!m_layout_updater || m_in_layout_update) return;
    ensure_parent_layout();
    const uint64_t current_dom_ver = m_dom_version;
    const float dev_w = device_width();
    const float dev_h = device_height();
    bool adopted_unchanged = m_layout_adopted_generations.size() == m_adopted_sheets.size();
    if (adopted_unchanged) {
        for (std::size_t i = 0; i < m_adopted_sheets.size(); ++i) {
            if (m_layout_adopted_generations[i] != (m_adopted_sheets[i] ? m_adopted_sheets[i]->generation : 0)) {
                adopted_unchanged = false;
                break;
            }
        }
    }
    if (m_layout_dom_version == current_dom_ver && current_dom_ver != 0 && adopted_unchanged &&
        m_layout_device_width == dev_w && m_layout_device_height == dev_h) {
        return;
    }

    m_in_layout_update = true;
    m_layout_updater(*this);
    mark_layout_clean();
    m_in_layout_update = false;
}

void Document::install_default_layout_updater() {
    if (m_layout_updater) return;
    m_layout_updater = [](Document& doc) {
        StyleResolver resolver = DocumentStyles::build_resolver(
            doc, &doc.stylesheet_cache(), doc.viewport_width(), doc.viewport_height()
        );
        LayoutTree::build(
            doc.shared_from_this(), resolver, doc.viewport_width(), doc.viewport_height()
        );
    };
}

StyleSheetCache& Document::stylesheet_cache() {
    if (!m_stylesheet_cache) {
        m_stylesheet_cache = std::make_unique<StyleSheetCache>();
    }
    return *m_stylesheet_cache;
}

std::shared_ptr<ImageData> Document::find_cached_image(const std::string& resolved_url, bool& in_cache) const {
    auto it = m_image_cache.find(resolved_url);
    if (it == m_image_cache.end()) {
        in_cache = false;
        return nullptr;
    }
    in_cache = true;
    return it->second;
}

void Document::store_cached_image(const std::string& resolved_url, std::shared_ptr<ImageData> img) {
    m_image_cache[resolved_url] = std::move(img);
}

std::shared_ptr<AnimatedImage> Document::find_cached_animation(const std::string& resolved_url, bool& in_cache) const {
    auto it = m_animation_cache.find(resolved_url);
    if (it == m_animation_cache.end()) {
        in_cache = false;
        return nullptr;
    }
    in_cache = true;
    return it->second;
}

void Document::store_cached_animation(const std::string& resolved_url, std::shared_ptr<AnimatedImage> animation) {
    m_animation_cache[resolved_url] = std::move(animation);
}

bool Document::allow_external_image_fetch() {
    if (m_external_image_fetches >= kMaxExternalImageFetches) return false;
    ++m_external_image_fetches;
    return true;
}

void Document::clear_subresource_caches() {
    if (m_stylesheet_cache) m_stylesheet_cache->clear();
    m_css_url_origins.clear();
    m_css_url_origin_nonce = 0;
    m_image_cache.clear();
    m_animation_cache.clear();
    m_external_image_fetches = 0;
    m_layout_tree_version = 0;
}

std::uint64_t Document::css_url_origin_nonce() const {
    if (m_css_url_origin_nonce == 0) {
        static std::atomic<std::uint64_t> next_nonce{1};
        m_css_url_origin_nonce = next_nonce.fetch_add(1, std::memory_order_relaxed);
    }
    return m_css_url_origin_nonce;
}

std::size_t Document::register_css_url_origin(const CssUrlOrigin& origin) const {
    for (std::size_t i = 0; i < m_css_url_origins.size(); ++i) {
        const CssUrlOrigin& existing = m_css_url_origins[i];
        if (existing.base_url == origin.base_url &&
            existing.referrer_url == origin.referrer_url &&
            existing.referrer_policy == origin.referrer_policy) {
            return i;
        }
    }
    m_css_url_origins.push_back(origin);
    return m_css_url_origins.size() - 1;
}

const CssUrlOrigin* Document::css_url_origin(std::size_t index) const {
    if (index >= m_css_url_origins.size()) return nullptr;
    return &m_css_url_origins[index];
}

void Document::dump_open(std::ostream& os, const std::string& indent, bool) const {
    os << indent << "#document";
    if (!m_title.empty()) os << " (title: \"" << terminal_safe_line(m_title) << "\")";
    os << "\n";
}

} // namespace litebird
