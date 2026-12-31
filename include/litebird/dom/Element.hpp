#pragma once

#include "litebird/dom/Node.hpp"
#include "litebird/dom/AttributeList.hpp"
#include "litebird/common/Geometry.hpp"
#include "litebird/js/JsValue.hpp"
#include <string>
#include <unordered_map>
#include <vector>
#include <sstream>
#include <algorithm>

namespace litebird {

class CanvasRenderingContext2D;
class ShadowRoot;
struct FormControlState;

/// Where an element stands with custom elements.
enum class CustomElementState : uint8_t {
    /// An ordinary element, or one whose name could be a custom element's and
    /// has no definition yet (see Element::is_defined).
    Uncustomized,
    /// Its constructor has run: it is an instance of the definition's class.
    Custom,
    /// Its constructor threw while `document.createElement` was making it: it
    /// stays a plain element, and the DOM standard hands the caller an
    /// HTMLUnknownElement in its place (see create_object).
    Failed,
    /// Its upgrade failed: the constructor threw, never reached the element, or
    /// returned something else. The element keeps its own interface (an
    /// `HTMLElement`, or the built-in it extends) and is never `:defined`, and
    /// it is not offered to a definition again.
    FailedUpgrade
};

/// Asynchronous image request state for an HTML `<img>` element (HTML §4.8.4.3).
enum class ImageLoadState : uint8_t {
    Unset = 0,
    Loading = 1,
    Complete = 2,
};

/// Namespace of an element, per the WHATWG DOM standard.
enum class ElementNamespace {
    HTML,
    SVG,
    MathML,
    /// Any other namespace, or none at all. The HTML parser never makes such
    /// an element; the XML parser and `createElementNS` do. Its URI is
    /// other_namespace_uri().
    Other
};

/// Render-side; defined in litebird/render/AnimatedImage.hpp. Only an `<img>`
/// whose source decoded as an animation carries one (in Rare).
struct AnimatedImage;

/// Render-side; defined in litebird/render/ImageDecoder.hpp. An element whose
/// style names a `url()` background image carries its decoded pixels (in Rare).
struct ImageData;

class Element : public Node {
public:
    explicit Element(std::string tag_name)
        : Node(NodeType::Element), m_tag_name(std::move(tag_name)) {
        std::transform(m_tag_name.begin(), m_tag_name.end(), m_tag_name.begin(), ::tolower);
    }

    /// Constructs an element in an explicit namespace. Foreign (SVG/MathML)
    /// element names are case-adjusting, so they are stored verbatim.
    Element(std::string tag_name, ElementNamespace ns)
        : Node(NodeType::Element), m_tag_name(std::move(tag_name)), m_namespace(ns) {
        if (ns == ElementNamespace::HTML) {
            std::transform(m_tag_name.begin(), m_tag_name.end(), m_tag_name.begin(), ::tolower);
        }
    }

    const std::string& tag_name() const { return m_tag_name; }
    // A stylesheet owner gets a fresh sheet after leaving a document. Only
    // owners whose sheet was exposed need this rare-data counter.
    uint64_t sheet_connection_epoch() const { return m_rare ? m_rare->sheet_connection_epoch : 0; }
    void watch_sheet_connection() { (void)rare(); }
    void invalidate_sheet_identity() { if (m_rare) ++m_rare->sheet_connection_epoch; }
    bool sheet_children_suppressed() const { return m_rare && m_rare->suppress_sheet_children; }
    void suppress_sheet_children(bool value) { if (m_rare) m_rare->suppress_sheet_children = value; }
    /// A `textContent` write on a `<style>` whose text changed makes the
    /// browser's sheet again from the text, so the sheet the entry holds is
    /// made again from the text even when a later write brings the text back
    /// (suite 1143's source round trip). The write is recorded here, under the
    /// sheet-children suppression of `set_text_content`, and `sheet_of`
    /// consumes it on its next call.
    bool take_sheet_text_write() {
        if (!m_rare || !m_rare->sheet_text_write_pending) return false;
        m_rare->sheet_text_write_pending = false;
        return true;
    }
    void note_sheet_text_write() { rare().sheet_text_write_pending = true; }
    /// Replaces the name as given. The constructors lower-case an HTML name,
    /// which is what markup means; `createElementNS` keeps the case, and an
    /// HTML element named "DIV" is not a div.
    void set_tag_name_verbatim(std::string name) { m_tag_name = std::move(name); }

    /// The namespace prefix the element was created with
    /// (`createElementNS(svg, 'svg:rect')`); empty for none.
    const std::string& prefix() const { return m_rare ? m_rare->prefix : empty_string(); }
    void set_prefix(std::string prefix) {
        if (prefix.empty() && !m_rare) return;
        rare().prefix = std::move(prefix);
    }
    /// The URI of an element in ElementNamespace::Other; empty for an
    /// element in no namespace.
    const std::string& other_namespace_uri() const { return m_rare ? m_rare->other_namespace : empty_string(); }
    void set_other_namespace_uri(std::string uri) {
        if (uri.empty() && !m_rare) return;
        rare().other_namespace = std::move(uri);
    }

    ElementNamespace element_namespace() const { return m_namespace; }
    bool is_foreign() const { return m_namespace != ElementNamespace::HTML; }

    /// Template contents (a DocumentFragment), per the HTML template element rules.
    const std::shared_ptr<Node>& template_contents() const { return m_template_contents; }
    void set_template_contents(std::shared_ptr<Node> frag) { m_template_contents = std::move(frag); }

    const Rect& bounding_box() const { return m_bounding_box; }
    void set_bounding_box(const Rect& r) {
        m_bounding_box = r;
        m_has_layout_box = (r.width > 0.0f || r.height > 0.0f || r.x != 0.0f || r.y != 0.0f);
    }
    bool has_layout_box() const { return m_has_layout_box; }
    /// The effective zoom the cascade settled for this element's subtree
    /// (Phase 1310): layout paints in those pixels, and the readers that
    /// answer in the element's own units — the used-size computed values,
    /// `offsetWidth`, `clientWidth` — divide by it. Set as the style is
    /// resolved, before any of them asks;1 when nothing has.
    float effective_zoom() const { return m_effective_zoom; }
    void set_effective_zoom(float zoom) { m_effective_zoom = zoom > 0.0f ? zoom : 1.0f; }
    /// True when the box above was assembled from inline fragments rather than
    /// being one box the layout made: a non-replaced inline element. CSSOM's
    /// resolved `width` is the computed value for one of those (CSS 2.1
    /// §10.3.1 leaves its width to its content), which is what browsers do.
    bool layout_box_from_fragments() const { return m_layout_from_fragments; }

    /// Whether this element's layout box is a layer a MouseEvent's `layerX` and
    /// `layerY` are measured from (Phase 1074): a box that is positioned (its
    /// `position` is not `static`) or has a transform. The layer's origin is
    /// the box's top-left, moved by the translation of its transform. The
    /// other parts of a transform are not applied (the phase doc says so).
    /// Set by the layout pass with the box.
    bool layout_is_layer() const { return m_layout_is_layer; }
    float layout_layer_translate_x() const { return m_layout_layer_translate_x; }
    float layout_layer_translate_y() const { return m_layout_layer_translate_y; }
    void set_layout_layer(bool is_layer, float translate_x, float translate_y) {
        m_layout_is_layer = is_layer;
        m_layout_layer_translate_x = translate_x;
        m_layout_layer_translate_y = translate_y;
    }

    /// The used `left`, `top`, `right` and `bottom` the layout solved for an
    /// out-of-flow box, or `false` when this element has no such box.
    bool used_insets(std::array<float, 4>& out) const {
        if (!m_rare || !m_rare->has_used_insets) return false;
        out = m_rare->used_insets;
        return true;
    }
    void set_used_insets(float left, float top, float right, float bottom) {
        rare().used_insets = {left, top, right, bottom};
        rare().has_used_insets = true;
    }
    // The margins the layout resolved: `auto` margins solved to the lengths it
    // split the free space into (row 825, Phase 1291), for CSSOM's resolved
    // value.
    bool used_margins(std::array<float, 4>& out) const {
        if (!m_rare || !m_rare->has_used_margins) return false;
        out = m_rare->used_margins;
        return true;
    }
    void set_used_margins(float left, float top, float right, float bottom) {
        rare().used_margins = {left, top, right, bottom};
        rare().has_used_margins = true;
    }
    /// The text of this element's `::before` (`which` 0) or `::after`
    /// (`which` 1) box as the layout evaluated it. `false` when the layout
    /// made no box with text in it, or has not run since the element changed.
    bool generated_text(int which, std::string& out, bool& plain) const {
        if (!m_rare || which < 0 || which > 1 || !m_rare->has_generated_text[static_cast<std::size_t>(which)]) return false;
        const auto index = static_cast<std::size_t>(which);
        out = m_rare->generated_text[index];
        plain = m_rare->generated_text_plain[index];
        return true;
    }
    void set_generated_text(int which, std::string text, bool plain) {
        if (which < 0 || which > 1) return;
        const auto index = static_cast<std::size_t>(which);
        Rare& r = rare();
        r.generated_text[index] = std::move(text);
        r.has_generated_text[index] = true;
        r.generated_text_plain[index] = plain;
    }
    /// Forgets both generated boxes' text, as the start of a layout pass does
    /// for every element it visits.
    void clear_generated_text() {
        if (!m_rare) return;
        m_rare->has_generated_text = {};
        m_rare->generated_text_plain = {};
        m_rare->generated_text = {};
    }
    void clear_layout_box() {
        m_bounding_box = Rect();
        m_has_layout_box = false;
        m_layout_from_fragments = false;
        m_layout_is_layer = false;
        m_layout_layer_translate_x = 0.0f;
        m_layout_layer_translate_y = 0.0f;
        if (m_rare) {
            m_rare->layout_border = EdgeSizes();
            m_rare->layout_padding = EdgeSizes();
            m_rare->has_used_insets = false;
            m_rare->has_used_margins = false;
            m_rare->layout_clips = false;
            m_rare->layout_position = 0;
            m_rare->sticky_insets = 0;
            m_rare->sticky_top = m_rare->sticky_right = m_rare->sticky_bottom = m_rare->sticky_left = 0.0f;
        }
        clear_generated_text();
    }
    void set_layout_box(const Rect& border_box, const EdgeSizes& border = EdgeSizes(),
                        const EdgeSizes& padding = EdgeSizes()) {
        m_bounding_box = border_box;
        m_has_layout_box = true;
        if (border.top != 0.0f || border.right != 0.0f || border.bottom != 0.0f || border.left != 0.0f) {
            rare().layout_border = border;
        } else if (m_rare) {
            m_rare->layout_border = EdgeSizes();
        }
        // The padding is kept for the same reason the border is: the content
        // box is what CSSOM's resolved `width` and `height` are, and it is the
        // border box minus both edges.
        if (padding.top != 0.0f || padding.right != 0.0f || padding.bottom != 0.0f || padding.left != 0.0f) {
            rare().layout_padding = padding;
        } else if (m_rare) {
            m_rare->layout_padding = EdgeSizes();
        }
    }
    void union_layout_box(const Rect& r) {
        m_layout_from_fragments = true;
        if (!m_has_layout_box) {
            m_bounding_box = r;
            m_has_layout_box = true;
            return;
        }
        const float min_x = std::min(m_bounding_box.x, r.x);
        const float min_y = std::min(m_bounding_box.y, r.y);
        const float max_x = std::max(m_bounding_box.x + m_bounding_box.width, r.x + r.width);
        const float max_y = std::max(m_bounding_box.y + m_bounding_box.height, r.y + r.height);
        m_bounding_box = Rect(min_x, min_y, max_x - min_x, max_y - min_y);
    }
    EdgeSizes layout_border() const {
        return m_rare ? m_rare->layout_border : EdgeSizes();
    }
    EdgeSizes layout_padding() const {
        return m_rare ? m_rare->layout_padding : EdgeSizes();
    }
    /// Whether the layout gave this element's box a `overflow` other than
    /// `visible` (Phase 1295), which `scrollWidth`/`scrollHeight` read.
    bool layout_clips() const { return m_rare && m_rare->layout_clips; }
    /// `Position`'s numbering, as the layout gave it (Phase 1295).
    uint8_t layout_position() const { return m_rare ? m_rare->layout_position : 0; }
    void set_layout_position(uint8_t position) { rare().layout_position = position; }
    /// The used `top`/`right`/`bottom`/`left` insets of a `position: sticky` box
    /// — bits 1, 2, 4, 8 for the four sides — and the lengths themselves, which
    /// the layout solves from the computed style (percentages and `calc()`
    /// against the box's own size). The sticky shift is worked out where the box
    /// is measured, from these and its scrollport's offset.
    uint8_t sticky_insets() const { return m_rare ? m_rare->sticky_insets : 0; }
    float sticky_top() const { return m_rare ? m_rare->sticky_top : 0.0f; }
    float sticky_right() const { return m_rare ? m_rare->sticky_right : 0.0f; }
    float sticky_bottom() const { return m_rare ? m_rare->sticky_bottom : 0.0f; }
    float sticky_left() const { return m_rare ? m_rare->sticky_left : 0.0f; }
    void set_sticky(const EdgeSizes& insets, uint8_t mask) {
        if (mask == 0 && insets.top == 0.0f && insets.right == 0.0f && insets.bottom == 0.0f &&
            insets.left == 0.0f) {
            if (m_rare) {
                m_rare->sticky_insets = 0;
                m_rare->sticky_top = m_rare->sticky_right = m_rare->sticky_bottom = m_rare->sticky_left = 0.0f;
            }
            return;
        }
        auto& rare = this->rare();
        rare.sticky_insets = mask;
        rare.sticky_top = insets.top;
        rare.sticky_right = insets.right;
        rare.sticky_bottom = insets.bottom;
        rare.sticky_left = insets.left;
    }
    /// How far this box has been scrolled, in the element's own (CSS) pixels —
    /// `scrollLeft`/`scrollTop`. The layout does not move for it: the offset is
    /// applied where the box's descendants are measured and painted, which is
    /// what a browser's scroll offset is too.
    float scroll_left() const { return m_rare ? m_rare->scroll_left : 0.0f; }
    float scroll_top() const { return m_rare ? m_rare->scroll_top : 0.0f; }
    void set_scroll_left(float left) {
        if (left != 0.0f) {
            rare().scroll_left = left;
        } else if (m_rare) {
            m_rare->scroll_left = 0.0f;
        }
    }
    void set_scroll_top(float top) {
        if (top != 0.0f) {
            rare().scroll_top = top;
        } else if (m_rare) {
            m_rare->scroll_top = 0.0f;
        }
    }
    void set_layout_clips(bool clips) {
        if (clips) {
            rare().layout_clips = true;
        } else if (m_rare) {
            m_rare->layout_clips = false;
        }
    }
    Rect padding_box() const {
        const EdgeSizes b = layout_border();
        return Rect(
            m_bounding_box.x + b.left,
            m_bounding_box.y + b.top,
            std::max(0.0f, m_bounding_box.width - b.left - b.right),
            std::max(0.0f, m_bounding_box.height - b.top - b.bottom)
        );
    }

    bool has_attribute(const std::string& name) const {
        return m_attributes.find(name) != m_attributes.end();
    }

    std::string get_attribute(const std::string& name) const {
        auto it = m_attributes.find(name);
        return it != m_attributes.end() ? it->value : "";
    }

    /// The value of `name`, or null when the element has no such attribute.
    const std::string* attribute(const std::string& name) const {
        auto it = m_attributes.find(name);
        return it != m_attributes.end() ? &it->value : nullptr;
    }

    /// CSSOM writes six digits to the public style attribute. The cascade and
    /// clones may still need the original integer calculation's precision.
    /// Only an actual change to the public attribute discards that snapshot.
    const std::string* style_attribute_precision() const {
        if (!m_rare || m_rare->style_attribute_public.empty() ||
            m_rare->style_attribute_precise.empty()) return nullptr;
        const std::string* value = attribute("style");
        return value && *value == m_rare->style_attribute_public ? &m_rare->style_attribute_precise : nullptr;
    }
    const std::string& style_attribute_for_cascade() const {
        if (const std::string* precise = style_attribute_precision()) return *precise;
        const std::string* value = attribute("style");
        return value ? *value : empty_string();
    }
    void set_style_attribute_precision(std::string precise) {
        const std::string* value = attribute("style");
        if (!value || *value == precise) {
            clear_style_attribute_precision();
            return;
        }
        Rare& data = rare();
        data.style_attribute_public = *value;
        data.style_attribute_precise = std::move(precise);
    }
    void copy_style_attribute_precision(const Element& source) {
        if (const std::string* precise = source.style_attribute_precision())
            set_style_attribute_precision(*precise);
    }
    void clear_style_attribute_precision() {
        if (!m_rare) return;
        m_rare->style_attribute_public.clear();
        m_rare->style_attribute_precise.clear();
    }

    /// The first attribute with this qualified name, whatever its namespace:
    /// what `getAttribute` and `hasAttribute` ask for. Null when there is none.
    const Attribute* find_attribute(const std::string& name) const {
        auto it = m_attributes.find(name);
        return it == m_attributes.end() ? nullptr : &*it;
    }

    // An attribute is identified by its expanded name (namespace and local
    // name), as the DOM standard says: `setAttributeNS("ab", "attr", …)` and
    // `setAttributeNS("kl", "attr", …)` are two attributes, and the first of
    // them answers to `getAttribute("attr")`. The namespace of an attribute
    // with none is the empty string; the empty string and null are one there,
    // because DOMString? is turned into a string before it gets here.

    /// The namespace of the attribute first stored as `qualified_name`;
    /// empty for one in no namespace.
    const std::string& attribute_namespace(const std::string& qualified_name) const;

    /// `setAttribute`: the first attribute with this qualified name changes
    /// its value (keeping its namespace), or a new one in no namespace is
    /// added at the end.
    void set_attribute(const std::string& name, std::string value);
    /// `setAttributeNS`: the attribute with this namespace and local name
    /// changes its value, or a new one is added at the end. An empty
    /// namespace is none, and the qualified name keeps its prefix.
    void set_attribute_ns(const std::string& namespace_uri, const std::string& qualified_name, std::string value);
    /// `setAttributeNode`: adds an attribute that has no place on this
    /// element yet, at the end, or changes the one with its expanded name.
    void add_attribute(const std::string& namespace_uri, const std::string& qualified_name, std::string value);
    /// `removeAttribute`: the first attribute with this qualified name.
    void remove_attribute(const std::string& name);
    /// `removeAttributeNS`: the attribute with this namespace and local name.
    void remove_attribute_ns(const std::string& namespace_uri, const std::string& local_name);
    /// The attribute with this namespace (empty for none) and local name;
    /// null when there is none.
    const Attribute* find_attribute_ns(const std::string& namespace_uri, const std::string& local_name) const;

    /// Changes the value of an attribute that is there, by expanded name.
    void set_attribute_value(const Attribute& attribute, std::string value);
    /// `setAttributeNodeNS` on an attribute that is already there: it keeps
    /// its place and its namespace, and takes the new qualified name and
    /// value. (The prefix is the attribute's, not its namespace's.)
    void replace_attribute(const Attribute& attribute, const std::string& name, std::string value);

    /// In the order they were added; see AttributeList.hpp.
    const AttributeList& attributes() const {
        return m_attributes;
    }

    /// HTML's reflected Element? state for aria-activedescendant. An explicit
    /// assignment is weak and is checked against the current tree scopes on
    /// every read; null-namespace attribute mutations forget the assignment.
    std::shared_ptr<Element> aria_active_descendant_element() const;
    void set_aria_active_descendant_element(const std::shared_ptr<Element>& target);

    enum class AriaReferenceArray : uint8_t {
        Controls, DescribedBy, Details, ErrorMessage, FlowTo, LabelledBy, Count
    };
    static constexpr std::size_t aria_reference_array_count = static_cast<std::size_t>(AriaReferenceArray::Count);
    static const char* aria_reference_array_attribute(AriaReferenceArray relationship);

    /// False is null, true with no entries is an empty list. Each relationship
    /// has independent weak explicit state; the binding owns the frozen JS
    /// snapshot/cache. A null input removes only its content attribute.
    bool aria_reference_elements(AriaReferenceArray relationship, std::vector<std::shared_ptr<Element>>& out) const;
    void set_aria_reference_elements(AriaReferenceArray relationship, const std::vector<std::shared_ptr<Element>>* targets);
    bool aria_controls_elements(std::vector<std::shared_ptr<Element>>& out) const {
        return aria_reference_elements(AriaReferenceArray::Controls, out);
    }
    void set_aria_controls_elements(const std::vector<std::shared_ptr<Element>>* targets) {
        set_aria_reference_elements(AriaReferenceArray::Controls, targets);
    }

    std::string inner_html() const;
    void set_inner_html(const std::string& html);
    std::string outer_html() const;

    std::shared_ptr<Element> query_selector(const std::string& selector) const;
    std::vector<std::shared_ptr<Element>> query_selector_all(const std::string& selector) const;

    // Shadow DOM
    std::shared_ptr<ShadowRoot> shadow_root() const { return m_shadow_root; }
    std::shared_ptr<ShadowRoot> attach_shadow(const std::string& mode);

    // Custom elements. The instance of the custom element's class is the
    // element's own script object, so there is nothing else to keep here.
    CustomElementState custom_state() const { return m_custom_state; }
    void set_custom_state(CustomElementState state) { m_custom_state = state; }
    /// For a customized built-in element (`<button is="fancy-button">`), the
    /// name of the definition it is an instance of or waits for. It is fixed
    /// when the element is created: by `createElement(tag, {is})`, or from
    /// the `is` attribute the element was parsed with.
    const std::string& is_value() const {
        if (m_rare && !m_rare->is_value.empty()) return m_rare->is_value;
        auto attribute = m_attributes.find("is");
        return attribute == m_attributes.end() ? empty_string() : attribute->value;
    }
    void set_is_value(std::string value) {
        if (value.empty() && !m_rare) return;
        rare().is_value = std::move(value);
    }
    /// What `:defined` asks: false only for an element whose name is a valid
    /// custom element name and which has not been upgraded.
    bool is_defined() const;

    /// The state of a form control; see FormState.hpp. Null until needed.
    FormControlState* form_state() const { return m_form_state.get(); }
    FormControlState& ensure_form_state();

    std::string id() const {
        return get_attribute("id");
    }

    std::vector<std::string> classes() const {
        std::vector<std::string> result;
        std::string class_attr = get_attribute("class");
        if (class_attr.empty()) return result;

        std::stringstream ss(class_attr);
        std::string item;
        while (ss >> item) {
            result.push_back(item);
        }
        return result;
    }

    bool has_class(const std::string& class_name) const {
        // Hot path: the cascade calls this once per class selector per element.
        // The old version went through classes(), which built a std::stringstream,
        // allocated a std::string per token and a vector to hold them -- roughly
        // a microsecond for what is a substring scan. Tokenise in place instead.
        auto it = m_attributes.find("class");
        if (it == m_attributes.end()) return false;
        const std::string& attr = it->value;
        if (class_name.empty()) return false;

        size_t pos = 0;
        while (pos < attr.size()) {
            while (pos < attr.size() && is_class_separator(attr[pos])) ++pos;
            size_t start = pos;
            while (pos < attr.size() && !is_class_separator(attr[pos])) ++pos;
            if (pos > start && (pos - start) == class_name.size() &&
                attr.compare(start, pos - start, class_name) == 0) {
                return true;
            }
        }
        return false;
    }

    // Form controls. A control has a state of its own next to its
    // attributes: `value` and `checked` here are what the control holds now
    // (what the user typed, what a script set), which is what a script reads
    // and what `:checked` matches. The attributes give the defaults. The
    // rules are in FormState.hpp; these are shorthands for them.
    std::string value() const;
    void set_value(std::string val);
    bool checked() const;
    void set_checked(bool c);

    /// The control cannot be used: its own `disabled` attribute, or a
    /// disabled fieldset around it.
    bool disabled() const;

    void set_disabled(bool d) {
        if (d) set_attribute("disabled", "");
        else remove_attribute("disabled");
    }

    std::string input_type() const {
        std::string t = get_attribute("type");
        return t.empty() ? "text" : t;
    }

    /// With script bindings attached these do what the script methods of the
    /// same names do (only a focusable element in a document takes focus; the
    /// element that had it is blurred; focusin and focusout are fired).
    /// Without them: the flag, and one event.
    void focus();
    void blur();

    bool is_hovered() const { return m_is_hovered; }
    void set_hovered(bool h) { m_is_hovered = h; }

    bool is_focused() const { return m_is_focused; }
    void set_focused(bool f) { m_is_focused = f; }

    bool is_active() const { return m_is_active; }
    void set_active(bool a) { m_is_active = a; }

    /// Text controls commit `change` only when user editing changed their value
    /// since focus (or the last Enter commit). Programmatic writes are not edits.
    void begin_text_focus(const std::string& value) {
        Rare& r = rare();
        r.text_focus_active = true;
        r.text_focus_value = value;
        r.text_user_edited = false;
    }
    void note_text_edit() {
        if (m_rare && m_rare->text_focus_active) m_rare->text_user_edited = true;
    }
    bool text_edit_changed(const std::string& value) const {
        return m_rare && m_rare->text_focus_active && m_rare->text_user_edited &&
               m_rare->text_focus_value != value;
    }
    void acknowledge_text_edit(const std::string& value, bool end_focus = false) {
        if (!m_rare || !m_rare->text_focus_active) return;
        m_rare->text_focus_value = value;
        m_rare->text_user_edited = false;
        if (end_focus) m_rare->text_focus_active = false;
    }

    /// HTML popover state: the attribute makes it a popover; its open state is
    /// separate and starts hidden, even when the attribute is empty or invalid.
    std::string popover_mode() const {
        if (is_foreign()) return {};
        const auto* attr = find_attribute_ns("", "popover");
        return attr ? normalize_popover_mode(attr->value) : std::string();
    }
    bool popover_open() const {
        return m_rare && m_rare->popover_open && !is_foreign() && has_attribute("popover");
    }
    void set_popover_open(bool open) {
        if (open && popover_mode().empty()) return;
        if (!m_rare && !open) return;
        if (m_rare && m_rare->popover_open == open) return;
        rare().popover_open = open;
        mark_needs_layout();
        bump_tree_version();
    }
    /// Coalesce toggle events queued in the same task, retaining the first
    /// old state. The binding posts one event and takes this record there.
    bool queue_popover_toggle(bool old_open) {
        if (m_rare && m_rare->popover_toggle_pending) return false;
        Rare& r = rare();
        r.popover_toggle_pending = true;
        r.popover_toggle_old_open = old_open;
        return true;
    }
    bool take_popover_toggle(bool& old_open) {
        if (!m_rare || !m_rare->popover_toggle_pending) return false;
        m_rare->popover_toggle_pending = false;
        old_open = m_rare->popover_toggle_old_open;
        return true;
    }

    /// A dialog `showModal()` opened. The flag is what `close()` reads to
    /// decide whether the focus goes back: an ordinary `show()` takes no
    /// "previously focused element", so there is nothing for it to give back.
    /// The top layer itself is not implemented — this is the state that a
    /// painter and a hit test would consult, and the only reader today is the
    /// dialog's own close.
    bool is_modal_dialog() const { return m_modal_dialog; }
    void set_modal_dialog(bool value) { m_modal_dialog = value; }

    /// The element that had the focus when `showModal()` ran, held until the
    /// dialog closes. Empty for a dialog opened with `show()`.
    const std::shared_ptr<Element>& dialog_previously_focused() const { return m_dialog_previous_focus; }
    void set_dialog_previously_focused(std::shared_ptr<Element> element) {
        m_dialog_previous_focus = std::move(element);
    }

    /// Playback and mute flags for `<video>` and `<audio>` (HTML §4.8.11),
    /// kept on the element so `:playing`, `:paused` and `:muted` read the
    /// same live state as `element.paused` and `element.muted`.
    bool is_media_paused() const { return m_media_paused; }
    void set_media_paused(bool value) {
        if (m_media_paused == value) return;
        m_media_paused = value;
        mark_needs_layout();
        bump_tree_version();
    }

    bool is_media_muted() const { return m_media_muted; }
    void set_media_muted(bool value) {
        if (m_media_muted == value) return;
        m_media_muted = value;
        mark_needs_layout();
        bump_tree_version();
    }

    /// HTML §4.8.11.4: a media element created with a `muted` attribute
    /// starts with its live `muted` state true.
    void init_media_attributes() {
        if (!is_foreign() && (m_tag_name == "video" || m_tag_name == "audio") &&
            find_attribute_ns("", "muted") != nullptr) {
            m_media_muted = true;
        }
    }

    /// With script bindings attached this is `element.click()`: the listeners
    /// run and then what the click does (a checkbox toggles, a submit button
    /// submits). Without them: one click event.
    bool click();

    std::shared_ptr<CanvasRenderingContext2D> canvas_context() const { return m_canvas_context; }
    void set_canvas_context(std::shared_ptr<CanvasRenderingContext2D> ctx) { m_canvas_context = std::move(ctx); }
    std::shared_ptr<CanvasRenderingContext2D> get_or_create_canvas_context_2d();

    /// Whether the last successful fetch of this element's image was not
    /// CORS-same-origin (HTML §4.12.5.1). Only meaningful for an `<img>` that
    /// has decoded pixels; a source that never crossed an origin is false.
    bool image_source_cross_origin() const { return m_image_source_cross_origin; }
    void set_image_source_cross_origin(bool cross) const { m_image_source_cross_origin = cross; }

    /// Whether layout wrote the picture's own width and height into this
    /// `<img>`'s style because the page declared neither (CSS 2.1 §10.3.2).
    /// `img.width` and `img.height` answer the intrinsic size in that case and
    /// the used content box otherwise (HTML §4.8.17's "density-corrected
    /// intrinsic width and height"); without this flag the two are the same
    /// style and cannot be told apart.
    bool image_intrinsic_size_written() const { return m_image_intrinsic_size_written; }
    void set_image_intrinsic_size_written(bool written) const { m_image_intrinsic_size_written = written; }

    ImageLoadState image_load_state() const { return m_image_load_state; }
    void set_image_load_state(ImageLoadState state) { m_image_load_state = state; }
    uint64_t image_load_generation() const { return m_rare ? m_rare->image_load_generation : 0; }
    uint64_t bump_image_load_generation() { return ++rare().image_load_generation; }

    /// The element's animation, when its image source decoded as one (today
    /// only an animated GIF). Kept in Rare — almost no `<img>` animates — and
    /// read by the layout box's paint through the element, so LayoutBox pays
    /// nothing for it.
    std::shared_ptr<AnimatedImage> image_animation() const {
        return m_rare ? m_rare->animation : nullptr;
    }
    void set_image_animation(std::shared_ptr<AnimatedImage> animation) const {
        if (animation) rare().animation = std::move(animation);
        else if (m_rare) m_rare->animation = nullptr;
    }

    /// The element's decoded `url()` background images (Phase 662, Phase 808),
    /// loaded at layout time from the style's layer list and read by the
    /// painter through the box's node — one entry per style layer, in the
    /// style's order, `nullptr` where a layer names no `url()`.
    const std::vector<std::shared_ptr<ImageData>>& background_images() const {
        static const std::vector<std::shared_ptr<ImageData>> kNone;
        return m_rare ? m_rare->background_images : kNone;
    }
    void set_background_images(std::vector<std::shared_ptr<ImageData>> images) const {
        rare().background_images = std::move(images);
    }

    /// Nested frame document hosted by an `<iframe>` / `<frame>`, if active.
    std::shared_ptr<Document> content_document() const {
        return m_rare ? m_rare->content_document.lock() : nullptr;
    }
    void set_content_document(const std::shared_ptr<Document>& doc);

protected:
    void dump_open(std::ostream& os, const std::string& indent, bool has_content) const override;
    void dump_close(std::ostream& os, const std::string& indent) const override;

private:
    static std::string normalize_popover_mode(std::string value) {
        if (value.empty()) return "auto";
        for (char& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return value == "auto" || value == "manual" || value == "hint" ? value : std::string("manual");
    }
    /// What every change to an attribute does after the list is updated:
    /// layout, the tree version, a form control's state, and the hook that
    /// tells a script (the `Attr` objects and MutationObserver).
    void attribute_changed(const Attribute& attribute, const std::string* old_value);
    void attribute_removed(const Attribute& attribute, const std::string& old_value);

private:
    /// HTML treats class as a space-separated token list; only ASCII whitespace
    /// separates tokens (a non-breaking space is a legitimate class character).
    static bool is_class_separator(char c) {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
    }

public:
    std::string m_tag_name;
    ElementNamespace m_namespace{ElementNamespace::HTML};
    std::shared_ptr<Node> m_template_contents;
    AttributeList m_attributes;
    std::shared_ptr<CanvasRenderingContext2D> m_canvas_context;
    /// Set when an `<img>`'s pixels came from a fetch that was not
    /// CORS-same-origin; read by `drawImage` to decide whether drawing it
    /// taints the destination canvas.
    mutable bool m_image_source_cross_origin{false};
    mutable bool m_image_intrinsic_size_written{false};
    ImageLoadState m_image_load_state{ImageLoadState::Unset};
    std::shared_ptr<ShadowRoot> m_shadow_root;
    CustomElementState m_custom_state{CustomElementState::Uncustomized};
    /// What almost no element has, kept out of the element itself: a page of
    /// 800,000 elements should not pay for three empty strings each.
    struct Rare {
        std::weak_ptr<Element> explicit_active_descendant;
        using AriaWeakLists = std::array<std::unique_ptr<std::vector<std::weak_ptr<Element>>>, aria_reference_array_count>;
        // One pointer in Rare regardless of how many relationships are added.
        // The table and each list are allocated only on explicit assignment.
        std::unique_ptr<AriaWeakLists> explicit_aria_arrays;
        uint64_t sheet_connection_epoch{0};
        uint64_t image_load_generation{0};
        bool suppress_sheet_children{false};
        bool popover_open{false};
        bool popover_toggle_pending{false};
        bool popover_toggle_old_open{false};
        bool text_focus_active{false};
        bool text_user_edited{false};
        std::string text_focus_value;
        bool sheet_text_write_pending{false};
        std::string is_value;
        std::string prefix;
        std::string other_namespace;
        /// The public style text CSSOM wrote and its exact integer calculations.
        std::string style_attribute_public;
        std::string style_attribute_precise;
        /// Layout border widths (stored only when non-zero so Element pays 0 bytes).
        EdgeSizes layout_border;
        EdgeSizes layout_padding;
        /// Whether this element's box clips its content (`overflow` other
        /// than `visible`). CSSOM View's `scrollWidth`/`scrollHeight` measure
        /// a box's scrollable overflow (CSS Overflow 3 §2.2) and stop at a
        /// descendant that scrolls itself — what overflows it is reachable by
        /// scrolling it — and that is the box's computed style's fact, not the
        /// element's. Recorded by the layout pass so the two getters can
        /// measure at query time, when every box is final (Phase 1295).
        bool layout_clips{false};
        /// The `position` the layout gave this element's box, as
        /// `Position`'s own numbering (0 static, 1 relative, 2 absolute,
        /// 3 fixed). CSS Overflow 3 §2.2 attributes an out-of-flow box to its
        /// containing block — the nearest positioned ancestor — so
        /// `scrollWidth`/`scrollHeight` have to know, walking a box's
        /// descendants, whether one of them already took the box away from it
        /// (Phase 1295's second send-back: an absolutely positioned box inside
        /// a static wrapper inside a relative one counts for the relative one
        /// and not for the static one).
        uint8_t layout_position{0};
        /// `scrollLeft`/`scrollTop` in CSS pixels (Phase 1495-shaped work: a
        /// scroll offset moves what the box holds, not the layout).
        float scroll_left{0.0f};
        float scroll_top{0.0f};
        /// A `position: sticky` box's used insets, and which of the four the page
        /// named (Phase 1372).
        uint8_t sticky_insets{0};
        float sticky_top{0.0f};
        float sticky_right{0.0f};
        float sticky_bottom{0.0f};
        float sticky_left{0.0f};
        /// Weak reference to nested browsing context Document for `<iframe>` layout/paint.
        std::weak_ptr<Document> content_document;
        /// The `<img>` element's decoded animation, when its source is one.
        std::shared_ptr<AnimatedImage> animation;
        /// The element's decoded `url()` background images, one entry per
        /// style layer, when its style names any and they decoded
        /// (Phase 662, Phase 808).
        std::vector<std::shared_ptr<ImageData>> background_images;
        /// The used insets (left, top, right, bottom) of a box the layout
        /// placed out of flow, as `resolve_out_of_flow_positions` solved them.
        /// CSSOM's resolved value for `top`, `right`, `bottom` and `left` is
        /// the *used* length and not the computed `auto`, so `getComputedStyle`
        /// reads them back rather than re-deriving them. A browser reads back
        /// the containing block's remainder on the far edge, which is why the
        /// four are kept rather than only the two that were written.
        std::array<float, 4> used_insets{};
        bool has_used_insets{false};
        std::array<float, 4> used_margins{};
        bool has_used_margins{false};
        /// The text the layout put in this element's `::before` (0) and
        /// `::after` (1) boxes, as it evaluated the `content` list: counters
        /// against the counter state of the place the box stands in, the quote
        /// keywords, and `var()` substituted. A generated box has no node of
        /// its own, so nothing else keeps what it holds; CSSOM's resolved
        /// `width` and `height` for the pseudo-element are read back from here
        /// (Phase 1249). `plain` is false when the list held anything this
        /// engine's evaluator does not read as text -- an unknown ident or
        /// function, a `url()`, a `var()` that was not substituted -- so a
        /// reader knows when the text is not one it can stand behind.
        std::array<std::string, 2> generated_text;
        std::array<bool, 2> has_generated_text{};
        std::array<bool, 2> generated_text_plain{};
    };
    /// Mutable so a const method can arm what an element rarely has (the
    /// pointee is not const even through the const element).
    mutable std::unique_ptr<Rare> m_rare;
    Rare& rare() const {
        if (!m_rare) m_rare = std::make_unique<Rare>();
        return *m_rare;
    }
    static const std::string& empty_string() {
        static const std::string empty;
        return empty;
    }
    std::shared_ptr<FormControlState> m_form_state;
    Rect m_bounding_box;
    float m_effective_zoom{1.0f};
    bool m_is_hovered{false};
    bool m_is_focused{false};
    bool m_is_active{false};
    bool m_modal_dialog{false};
    std::shared_ptr<Element> m_dialog_previous_focus;
    bool m_has_layout_box{false};
    bool m_layout_from_fragments{false};
    bool m_layout_is_layer{false};
    bool m_media_paused{true};
    bool m_media_muted{false};
    float m_layout_layer_translate_x{0.0f};
    float m_layout_layer_translate_y{0.0f};
};

} // namespace litebird
