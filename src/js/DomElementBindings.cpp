// Element: attributes, selectors, markup in both directions, shadow trees and
// geometry.

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/css/Calc.hpp"
#include "litebird/xml/XmlDom.hpp"
#include "litebird/dom/Selector.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/dom/AccessibleRole.hpp"
#include "litebird/html/HtmlParser.hpp"
#include "litebird/render/SvgRenderer.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <unordered_map>

namespace litebird {
namespace dom {

namespace {

bool is_shadow_root(const Node& node) {
    return node.is_document_fragment() && dynamic_cast<const ShadowRoot*>(&node) != nullptr;
}

// ---------------------------------------------------------------------------
// ARIA reference arrays: conversion and per-relationship frozen identity
// ---------------------------------------------------------------------------

struct AriaArrayConversionRoots {
    AriaArrayConversionRoots(std::initializer_list<const JsValue*> values, std::vector<JsValue>& converted)
        : values(values), converted(converted) {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            for (const JsValue* value : this->values) roots.push_back(const_cast<JsValue*>(value));
            for (JsValue& value : this->converted) roots.push_back(&value);
        });
    }
    ~AriaArrayConversionRoots() { Heap::default_heap().remove_root_provider(this); }
    AriaArrayConversionRoots(const AriaArrayConversionRoots&) = delete;
    AriaArrayConversionRoots& operator=(const AriaArrayConversionRoots&) = delete;
    std::vector<const JsValue*> values;
    std::vector<JsValue>& converted;
};

std::vector<std::shared_ptr<Element>> aria_array_input(const JsValue& input, const char* property) {
    if (!input.is_object_like()) js_throw_type_error(std::string(property) + " requires an iterable object.");
    JsValue method, iterator, next, step, item;
    std::vector<JsValue> converted;
    AriaArrayConversionRoots roots({&input, &method, &iterator, &next, &step, &item}, converted);
    const auto append = [&]() {
        Node* node = node_ptr(item);
        if (!node || !node->is_element()) js_throw_type_error(std::string(property) + " entries must be Elements.");
        converted.push_back(item);
    };
    if (input.is_array() && input.object_val->klass == ObjectClass::Array) {
        // Arguments use array storage too, but are not Web IDL true Arrays.
        // Chromium's Web IDL array conversion ignores @@iterator even when
        // replaced or a throwing accessor. Index getters and length stay live.
        for (std::size_t i = 0; i < static_cast<std::size_t>(js_to_number(input.get_property("length"))); ++i) {
            item = js_array_get(input, i);
            append();
        }
    } else {
        if (!js_iterator_method(input, method)) js_throw_type_error(std::string(property) + " requires an iterable object.");
        iterator = method.call_with_this(input, {});
        if (!iterator.is_object_like()) js_throw_type_error("Iterator result must be an object.");
        next = iterator.get_property("next");
        if (!next.is_callable()) js_throw_type_error("Iterator next must be callable.");
        for (;;) {
            step = next.call_with_this(iterator, {});
            if (!step.is_object_like()) js_throw_type_error("Iterator result must be an object.");
            if (step.get_property("done").is_truthy()) break;
            item = step.get_property("value");
            // Web IDL conversion does not call return() on failure. Do not use
            // the language's for-of helper, which deliberately closes it.
            append();
        }
    }
    std::vector<std::shared_ptr<Element>> targets;
    targets.reserve(converted.size());
    for (const JsValue& value : converted) targets.push_back(std::static_pointer_cast<Element>(node_ptr(value)->shared_from_this()));
    return targets;
}

JsValue aria_array(Realm& realm, Element& element, Element::AriaReferenceArray relationship) {
    static const auto keys = [] {
        std::array<std::string, Element::aria_reference_array_count> result;
        for (std::size_t i = 0; i < result.size(); ++i) {
            result[i] = std::string("%") + Element::aria_reference_array_attribute(static_cast<Element::AriaReferenceArray>(i)) + ":array";
        }
        return result;
    }();
    const std::string& key = keys[static_cast<std::size_t>(relationship)];
    const JsValue owner = wrap(realm, element);
    std::vector<std::shared_ptr<Element>> elements;
    if (!element.aria_reference_elements(relationship, elements)) {
        set_slot(owner, key, null());
        return null();
    }
    if (const JsValue* previous = slot(owner, key); previous && previous->is_array() && previous->array_elements().size() == elements.size()) {
        bool same = true;
        for (std::size_t i = 0; i < elements.size(); ++i) {
            if (node_ptr(previous->array_element(i)) != elements[i].get()) { same = false; break; }
        }
        if (same) return *previous;
    }
    std::vector<JsValue> values;
    AriaArrayConversionRoots roots({&owner}, values);
    values.reserve(elements.size());
    for (const auto& element : elements) values.push_back(wrap(realm, element));
    JsValue array = JsValue::make_array(std::move(values));
    JsObject* cell = array.property_cell();
    cell->frozen = true;
    cell->sealed = true;
    cell->extensible = false;
    set_slot(owner, key, array);
    return array;
}

// ---------------------------------------------------------------------------
// Selectors
// ---------------------------------------------------------------------------

struct SelectorCache : RealmPart {
    std::unordered_map<std::string, std::shared_ptr<SelectorList>> parsed;
};

std::shared_ptr<SelectorList> parse_selector(Realm& realm, const std::string& text) {
    SelectorCache& cache = realm.part<SelectorCache>();
    auto found = cache.parsed.find(text);
    if (found != cache.parsed.end()) return found->second;
    auto list = std::make_shared<SelectorList>();
    if (!SelectorList::parse(text, *list)) {
        throw_dom(realm, "SyntaxError", "'" + text + "' is not a valid selector.");
    }
    if (cache.parsed.size() >= 512) cache.parsed.clear();
    cache.parsed[text] = list;
    return list;
}

// ---------------------------------------------------------------------------
// Names
// ---------------------------------------------------------------------------

// The name an attribute is looked up by: in lower case for an HTML element in
// an HTML document, as given everywhere else.
std::string attribute_name(const Element& element, const std::string& name) {
    return is_html_in_html_document(element) ? ascii_lower(name) : name;
}

// The attribute with this namespace and local name; null when there is none.
const Attribute* find_attribute_ns(const Element& element, const JsValue& ns, const std::string& local) {
    const std::string uri = ns.is_nullish() ? std::string() : to_str(ns);
    return element.find_attribute_ns(uri, local);
}

std::string namespace_uri(const Element& element) {
    return namespace_uri_of(element);
}

// ---------------------------------------------------------------------------
// Markup
// ---------------------------------------------------------------------------

// The node `innerHTML` of `element` reads and writes: a template's contents.
Node& markup_target(Element& element) {
    if (!element.is_foreign() && element.tag_name() == "template") {
        if (!element.template_contents()) {
            auto contents = std::make_shared<Node>(NodeType::DocumentFragment);
            if (auto doc = element.owner_document()) contents->set_owner_document(doc->template_document());
            element.set_template_contents(std::move(contents));
        }
        return *element.template_contents();
    }
    return element;
}

enum class Where { BeforeBegin, AfterBegin, BeforeEnd, AfterEnd };

Where parse_where(Realm& realm, const std::string& text) {
    const std::string where = ascii_lower(text);
    if (where == "beforebegin") return Where::BeforeBegin;
    if (where == "afterbegin") return Where::AfterBegin;
    if (where == "beforeend") return Where::BeforeEnd;
    if (where == "afterend") return Where::AfterEnd;
    throw_dom(realm, "SyntaxError", "The value provided ('" + text + "') is not one of 'beforeBegin', 'afterBegin', 'beforeEnd', or 'afterEnd'.");
}

// Inserts `node` at `where` relative to `element`. False when there is
// nowhere to put it (no parent).
bool insert_adjacent(Realm& realm, Element& element, Where where, const std::shared_ptr<Node>& node) {
    switch (where) {
        case Where::BeforeBegin: {
            auto parent = element.parent();
            if (!parent) return false;
            pre_insert(realm, *parent, node, &element);
            return true;
        }
        case Where::AfterBegin: {
            auto first = element.first_child();
            pre_insert(realm, element, node, first.get());
            return true;
        }
        case Where::BeforeEnd:
            pre_insert(realm, element, node, nullptr);
            return true;
        case Where::AfterEnd: {
            auto parent = element.parent();
            if (!parent) return false;
            auto next = element.next_sibling();
            pre_insert(realm, *parent, node, next.get());
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// DOMRect
// ---------------------------------------------------------------------------

struct RectState : JsExotic {
    double x{0}, y{0}, width{0}, height{0};
};

RectState& this_rect() {
    return this_state<RectState>("DOMRect");
}

JsValue make_rect(Realm& realm, double x, double y, double width, double height) {
    auto state = std::make_shared<RectState>();
    state->x = x;
    state->y = y;
    state->width = width;
    state->height = height;
    return realm.make("DOMRect", state);
}

JsValue construct_rect(Realm& realm, const InterfaceDef& def, Args args, const JsValue* derived) {
    auto state = std::make_shared<RectState>();
    state->x = js_arg(args, 0).is_undefined() ? 0 : to_double(args[0]);
    state->y = js_arg(args, 1).is_undefined() ? 0 : to_double(args[1]);
    state->width = js_arg(args, 2).is_undefined() ? 0 : to_double(args[2]);
    state->height = js_arg(args, 3).is_undefined() ? 0 : to_double(args[3]);
    return realm.make(def.name, state, derived);
}

void setup_rect_read_only(Iface& I) {
    I.getter("x", [](Realm&) { return num(this_rect().x); });
    I.getter("y", [](Realm&) { return num(this_rect().y); });
    I.getter("width", [](Realm&) { return num(this_rect().width); });
    I.getter("height", [](Realm&) { return num(this_rect().height); });
    I.getter("top", [](Realm&) { const RectState& r = this_rect(); return num(std::min(r.y, r.y + r.height)); });
    I.getter("bottom", [](Realm&) { const RectState& r = this_rect(); return num(std::max(r.y, r.y + r.height)); });
    I.getter("left", [](Realm&) { const RectState& r = this_rect(); return num(std::min(r.x, r.x + r.width)); });
    I.getter("right", [](Realm&) { const RectState& r = this_rect(); return num(std::max(r.x, r.x + r.width)); });
    I.method("toJSON", 0, [](Realm&, Args) {
        const RectState& r = this_rect();
        JsValue out = JsValue::make_object();
        out.set_property("x", num(r.x));
        out.set_property("y", num(r.y));
        out.set_property("width", num(r.width));
        out.set_property("height", num(r.height));
        out.set_property("top", num(std::min(r.y, r.y + r.height)));
        out.set_property("right", num(std::max(r.x, r.x + r.width)));
        out.set_property("bottom", num(std::max(r.y, r.y + r.height)));
        out.set_property("left", num(std::min(r.x, r.x + r.width)));
        return out;
    });
}

void setup_rect(Iface& I) {
    I.accessor("x", [](Realm&) { return num(this_rect().x); },
               [](Realm&, const JsValue& v) { this_rect().x = to_double(v); });
    I.accessor("y", [](Realm&) { return num(this_rect().y); },
               [](Realm&, const JsValue& v) { this_rect().y = to_double(v); });
    I.accessor("width", [](Realm&) { return num(this_rect().width); },
               [](Realm&, const JsValue& v) { this_rect().width = to_double(v); });
    I.accessor("height", [](Realm&) { return num(this_rect().height); },
               [](Realm&, const JsValue& v) { this_rect().height = to_double(v); });
}

// ---------------------------------------------------------------------------
// Element
// ---------------------------------------------------------------------------

using El = ElementMembers<&is_element_node>;

bool can_host_shadow(const Element& element) {
    if (element.is_foreign()) return false;
    static const char* const kHosts[] = {"article", "aside", "blockquote", "body", "div", "footer", "h1", "h2",
                                         "h3", "h4", "h5", "h6", "header", "main", "nav", "p", "section", "span"};
    for (const char* tag : kHosts) {
        if (element.tag_name() == tag) return true;
    }
    return std::string(html_interface_for_tag(element.tag_name())) == "HTMLElement" &&
           element.tag_name().find('-') != std::string::npos;
}

// innerHTML and outerHTML in an XML document: the XML serialization, which
// has to be something an XML parser reads back.
std::string xml_markup(Realm& realm, Element& element, bool outer) {
    std::string out;
    const bool written = outer ? xml::serialize_xml(element, true, out) : xml::serialize_xml_children(element, true, out);
    if (!written) throw_dom(realm, "InvalidStateError", "The element cannot be written as well-formed XML.");
    return out;
}

// The <body> that stands for a parent that is not an element when markup is
// parsed next to `near`. It belongs to the same document, which decides
// whether the markup is HTML or XML.
std::shared_ptr<Element> stand_in_body(Realm& realm, const Node& near) {
    auto body = std::make_shared<Element>("body");
    if (auto document = document_of(realm, near)) body->set_owner_document(document);
    return body;
}

/// CSS Overflow 3 §2.2's *scrollable overflow* of an element's box, measured
/// from its padding-box origin and without the padding box itself: how far, to
/// the right and to the bottom, the boxes this one lays out reach. In-flow,
/// floating and absolutely positioned descendants all count — each is this
/// box's content as far as scrolling goes — and the walk stops at a descendant
/// that clips its content, because what overflows a scroll container is
/// reachable by scrolling *it*, never by scrolling an ancestor. Only the
/// bottom-right extent is kept: Chromium 158 ignores content past the top or
/// the left edge when it answers `scrollWidth`/`scrollHeight` (measured on
/// 5 December 2026).
///
/// A descendant's *border* box is what counts, not its margin box: the layout
/// resolves a block that is wider than its containing block by giving it a
/// negative margin, and the used margin is not what the browser's answer
/// reflects (same session: a 200px child in a 100px box is 200, and the same
/// child with `margin-left: 99.6px` is 110).
///
/// Measured at query time rather than stored, because the extent is a walk of
/// the element's descendants' final boxes, which is what the query has in hand
/// once the layout has run (Phase 1295).
static Rect content_overflow(const Element& element) {
    const Rect pad = element.padding_box();
    float width = 0.0f;
    float height = 0.0f;
    struct Frame {
        std::shared_ptr<Node> node;
        bool positioned_ancestor;   // an ancestor inside this measurement is the containing block
    };
    // An out-of-flow box belongs to its containing block — the nearest
    // positioned ancestor — so only a *positioned* element owns one: a static
    // box answers its in-flow content and its floats, and the absolutely
    // positioned boxes written inside it are the business of whoever is
    // positioned above (Chromium 158 answers `100x60` for a static `100x60`
    // wrapper holding an absolutely positioned box at `left:200px`, measured
    // 21 December 2026).
    const bool owns_out_of_flow = element.layout_position() != 0;
    std::vector<Frame> pending;
    for (const auto& child : element.children()) pending.push_back({child, !owns_out_of_flow});
    while (!pending.empty()) {
        Frame frame = std::move(pending.back());
        pending.pop_back();
        if (!frame.node || !frame.node->is_element()) continue;
        const auto descendant = std::static_pointer_cast<Element>(frame.node);
        if (!descendant->has_layout_box()) continue;
        // `Position`: 0 static, 1 relative, 2 absolute, 3 fixed.
        const uint8_t position = descendant->layout_position();
        // An out-of-flow box belongs to its containing block: the nearest
        // positioned ancestor. Inside a static wrapper that ancestor is this
        // element, so the box counts; one level further in, it is the wrapper
        // and the box is not this box's content (CSS Overflow 3 §2.2). A
        // `position: fixed` box belongs to the viewport and never counts.
        if (position == 3) continue;
        const bool out_of_flow = position == 2;
        if (out_of_flow && frame.positioned_ancestor) continue;
        const Rect box = descendant->bounding_box();
        width = std::max(width, box.right() - pad.x);
        height = std::max(height, box.bottom() - pad.y);
        if (descendant->layout_clips()) continue;
        // A form control's inner boxes are its own: the browser answers the
        // control's box, not what its value or its arrow area reach
        // (`<input style="width:100px">` is 100, not 112 — measured 21 December
        // 2026, and the engine's own inner box is 12px wider than the control).
        const std::string& tag = descendant->tag_name();
        if (tag == "input" || tag == "select") continue;
        const bool positioned_here = position != 0;
        for (const auto& child : descendant->children()) {
            pending.push_back({child, frame.positioned_ancestor || positioned_here});
        }
    }
    return Rect(pad.x, pad.y, width, height);
}


} // namespace

// `scrollWidth`/`scrollHeight` in the element's own pixels — one place for
// both the getters and the offsets, which clamp against exactly what they
// answer. Phase 1295's rules, unchanged: the padding box is the floor, the
// content box decides whether anything overflows, a scroll container adds its
// trailing padding and `overflow: visible` does not, only the bottom-right
// extent counts, rounded to nearest, and the boxes are divided by the zoom they
// were laid out at.
ScrollArea scroll_area(const Element& element) {
    const EdgeSizes padding = element.layout_padding();
    const Rect pad = element.padding_box();
    const Rect content = content_overflow(element);
    const bool scrolls = element.layout_clips();
    // The root element is the viewport, and it scrolls on its block axis even
    // though it clips nothing (Phase 1495): its bottom padding joins the overflow
    // as a scroll container's does. Its inline-end padding does not, as Chromium
    // 158 answers it.
    const std::shared_ptr<Document> document = element.owner_document();
    const bool is_root = document && document->document_element().get() == &element;
    auto axis = [](float pad_size, float content_size, float padding_sum, float trailing) {
        const float content_box = std::max(0.0f, pad_size - padding_sum);
        if (content_size > content_box) return std::lround(content_size + trailing);
        return std::lround(pad_size);
    };
    const float zoom = element.effective_zoom();
    ScrollArea area{
        static_cast<float>(std::round(
            axis(pad.width, content.width, padding.left + padding.right, scrolls ? padding.right : 0.0f) / zoom)),
        static_cast<float>(std::round(
            axis(pad.height, content.height, padding.top + padding.bottom,
                 (scrolls || is_root) ? padding.bottom : 0.0f) / zoom))};
    // The root's area is never smaller than the viewport it scrolls in, on either
    // axis (Phase 1518): Chromium 158 answers 600 for a 100px page in a 600px
    // viewport, and 800 for an `html` 300px wide in an 800px one.
    if (is_root) {
        area.width = std::max(area.width, document->viewport_width());
        area.height = std::max(area.height, document->viewport_height());
    }
    return area;
}

// CSSOM View §7, and the side of zero a scroller's horizontal offsets live on.
// A left-to-right box scrolls rightward from zero; a right-to-left one scrolls
// leftward from zero, so its offsets are negative and a positive one is not
// where it can go. Chromium 158, 27 December 2026: in a 200px `dir="rtl"` port
// holding 500px of content, `scrollLeft = 100` reads back `0`, `-100` reads
// `-100`, `-1000` reads `-300` (the scrollable width), `scrollTo({left: -50})`
// answers `-50` and `scrollBy(-25, 0)` answers `-75`.
double clamp_scroll_offset(double want, double limit, bool leftward) {
    if (!std::isfinite(want)) return 0.0;
    const double reach = std::max(0.0, limit);
    if (!leftward) return want <= 0.0 ? 0.0 : std::min(want, reach);
    return want >= 0.0 ? 0.0 : std::max(want, -reach);
}

// The box that decides is the scroller itself: a `dir="rtl"` box inherits the
// attribute, a `direction: rtl` declaration on it or on an ancestor answers the
// same, and a `direction: ltr` box inside an RTL page still moves rightward.
bool scrolls_leftward(Realm& realm, Element& element) {
    return to_str(computed_style(realm, element).get_property("direction")) == "rtl";
}

// The page's own leftward origin is the **body's** direction, not the root
// element's — Chromium 158 answers `0` for `window.scrollTo(150, 0)` on
// `<html dir="ltr"><body dir="rtl">` and `-150` for `scrollTo(-150, 0)`, and
// keeps both positive when the two are swapped. Without a body to ask, the
// root element answers.
bool viewport_scrolls_leftward(Realm& realm, Document& document) {
    auto root = document.document_element();
    if (!root) return false;
    if (auto body = document.body(); body && body->has_layout_box() && body != root)
        return scrolls_leftward(realm, *body);
    return scrolls_leftward(realm, *root);
}


namespace {

// The sum of every ancestor element's scroll offset, in layout pixels. The
// layout's boxes are absolute, so this is what moves a descendant up and to the
// left when its container scrolls: CSSOM View measures `getBoundingClientRect`
// in viewport coordinates, and a scroll offset is applied on the way out.
void ancestor_scroll_offset(const Element& element, float& x, float& y) {
    x = 0.0f;
    y = 0.0f;
    std::shared_ptr<Node> at = element.parent();
    while (at) {
        if (at->is_element()) {
            const auto& ancestor = static_cast<const Element&>(*at);
            if (ancestor.has_layout_box()) {
                const float zoom = ancestor.effective_zoom();
                x += ancestor.scroll_left() * zoom;
                y += ancestor.scroll_top() * zoom;
            }
        }
        at = at->parent();
    }
}


// CSSOM View's logical alignment of one interval. `nearest` leaves a target
// spanning both edges alone; otherwise it brings the appropriate near edge in,
// including the opposite choice for a target larger than the scrollport.
double scroll_view_delta(double first, double last, double start, double end,
                         const std::string& align) {
    if (align == "start") return first - start;
    if (align == "end") return last - end;
    if (align == "center") return (first + last - start - end) / 2.0;
    if (first < start && last > end) return 0;
    const double size = last - first, available = end - start;
    if ((first < start && size <= available) || (last > end && size > available))
        return first - start;
    if ((last > end && size <= available) || (first < start && size > available))
        return last - end;
    return 0;
}

// Scroll boxes follow the target's containing ancestry, not a fixed box's
// DOM ancestors. Cross a shadow root through its host, but stop at a viewport-
// fixed box: scrolling an outside ancestor cannot bring that box into view.
std::shared_ptr<Node> scroll_view_parent(const Node& node) {
    if (node.is_element() && static_cast<const Element&>(node).layout_position() == 3) return nullptr;
    auto parent = node.parent();
    if (parent && is_shadow_root(*parent)) return static_cast<ShadowRoot&>(*parent).host();
    return parent;
}

void scroll_view_offset(const Element& element, float& x, float& y) {
    x = y = 0;
    for (auto at = scroll_view_parent(element); at; at = scroll_view_parent(*at)) {
        if (!at->is_element()) continue;
        const auto& ancestor = static_cast<const Element&>(*at);
        const float zoom = ancestor.effective_zoom();
        x += ancestor.scroll_left() * zoom;
        y += ancestor.scroll_top() * zoom;
    }
}

struct ScrollViewOptions {
    std::string behavior{"auto"}, block{"start"}, inline_axis{"nearest"}, container{"all"};
};

ScrollViewOptions scroll_view_options(Args args) {
    ScrollViewOptions out;
    const JsValue arg = js_arg(args, 0);
    if (arg.is_object_like()) {
        auto member = [&](const char* name, std::string& into, std::initializer_list<const char*> allowed) {
            const JsValue value = arg.get_property(name);
            if (value.is_undefined()) return;
            into = to_str(value);
            for (const char* entry : allowed) if (into == entry) return;
            js_throw_type_error(std::string("Invalid scrollIntoView ") + name + ".");
        };
        // WebIDL dictionary conversion: inherited members first, then members
        // of ScrollIntoViewOptions in lexicographic order, before layout.
        member("behavior", out.behavior, {"auto", "instant", "smooth"});
        member("block", out.block, {"start", "center", "end", "nearest"});
        member("container", out.container, {"all", "nearest"});
        member("inline", out.inline_axis, {"start", "center", "end", "nearest"});
    } else if (!arg.is_nullish() && !to_bool(arg)) {
        out.block = "end";
    }
    return out;
}

// Resolved scroll-margin is a length; scroll-padding may remain a percentage
// of the port on its axis, or auto (zero). Computed style has already resolved
// font-relative/absolute lengths; it also retains mixed percentage calc().
double scroll_view_length(const JsValue& style, const char* name, double basis) {
    const std::string text = to_str(style.get_property(name));
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str()) {
        CalcContext context;
        context.percent_basis = basis;
        CalcTriple resolved;
        if (calc_eval_text(text, context, resolved) && resolved.dimension) {
            const double result = resolved.px + resolved.percent * basis / 100.0;
            if (std::isfinite(result)) return result;
        }
        return 0;
    }
    if (!std::isfinite(value)) return 0;
    if (std::string_view(end) == "%") return value * basis / 100.0;
    if (*end == '\0' || std::string_view(end) == "px") return value;
    return 0;
}

JsValue scroll_view_result(bool interrupted = false) {
    JsValue result = JsValue::make_object();
    result.set_property("interrupted", boolean(interrupted));
    return result;
}

// A smooth scroll belongs to its scrolling box, not to the target element.
// Each scrolling box has its own operation: interrupting the inner box must
// not cancel an outer box's operation from the same scrollIntoView call.
struct ScrollViewRequest {
    Realm* realm{nullptr};
    std::shared_ptr<PromiseData> data;
    std::size_t pending{0};
    bool interrupted{false};
    bool completed{false};
};

struct ScrollViewOperation {
    Realm* realm{nullptr};
    std::shared_ptr<PromiseData> data;
    std::shared_ptr<Element> port;
    double left{0}, top{0};
    std::shared_ptr<ScrollViewRequest> request;
    bool changed{false};
    bool cancelled{false};
    bool completed{false};
};

struct ScrollViewMove {
    std::shared_ptr<Element> element;
    double left{0}, top{0};
    bool smooth{false};
    bool changed{false};
};

using ScrollViewOperationMap = std::unordered_map<const Element*, std::weak_ptr<ScrollViewOperation>>;

std::mutex& scroll_view_request_mutex() {
    // The default event loop is intentionally leaked as well; queued callbacks
    // can outlive static destruction.
    static auto* mutex = new std::mutex;
    return *mutex;
}

ScrollViewOperationMap& scroll_view_requests() {
    static auto* requests = new ScrollViewOperationMap;
    return *requests;
}

void remove_scroll_view_operation(const std::shared_ptr<ScrollViewOperation>& operation) {
    std::lock_guard<std::mutex> lock(scroll_view_request_mutex());
    auto& requests = scroll_view_requests();
    auto it = requests.find(operation->port.get());
    if (it == requests.end()) return;
    auto current = it->second.lock();
    // An older operation's queued callback must not unregister its replacement.
    if (!current || current == operation) requests.erase(it);
}

std::shared_ptr<ScrollViewOperation> pending_scroll_view_operation(const Element* port) {
    std::lock_guard<std::mutex> lock(scroll_view_request_mutex());
    auto& requests = scroll_view_requests();
    auto it = requests.find(port);
    if (it == requests.end()) return nullptr;
    auto operation = it->second.lock();
    if (!operation || operation->cancelled || operation->completed) {
        requests.erase(it);
        return nullptr;
    }
    return operation;
}

void register_scroll_view_operation(const std::shared_ptr<ScrollViewOperation>& operation) {
    std::lock_guard<std::mutex> lock(scroll_view_request_mutex());
    scroll_view_requests()[operation->port.get()] = operation;
}

void dispatch_scroll_view_event(Realm& realm, Element& element, const char* name) {
    if (!realm.alive) return;
    // The root element's accessor and scrollIntoView operate on the page's
    // viewport, not on an ordinary element scrollport. Chromium targets the
    // document and bubbles the event through it to the window; in particular,
    // a window listener still sees document as the target. Keep the event on
    // that path instead of dispatching a second, unrelated window event.
    std::shared_ptr<Document> document = element.owner_document();
    if (document && document == realm.document && document->document_element().get() == &element) {
        JsValue event = make_event(realm, "Event", name, true, false, {}, true);
        dispatch(realm, wrap(realm, *document), event, false);
        return;
    }
    JsValue event = make_event(realm, "Event", name, false, false, {}, true);
    dispatch(realm, wrap(realm, element), event, false);
}

void settle_scroll_view_operation(const std::shared_ptr<ScrollViewOperation>& operation, bool interrupted) {
    if (!operation || operation->completed) return;
    operation->completed = true;
    Realm* realm = operation->realm;
    if (realm && realm->alive) Promise::resolve(operation->data, scroll_view_result(interrupted));

    // scrollIntoView waits for every ancestor operation. One interrupted box
    // makes the aggregate result interrupted, but the other boxes still finish.
    auto request = operation->request;
    if (!request || request->completed) return;
    request->interrupted = request->interrupted || interrupted;
    if (request->pending > 0) --request->pending;
    if (request->pending != 0) return;
    request->completed = true;
    Realm* request_realm = request->realm;
    if (request_realm && request_realm->alive)
        Promise::resolve(request->data, scroll_view_result(request->interrupted));
}

void cancel_scroll_view_operation(const std::shared_ptr<ScrollViewOperation>& operation) {
    if (!operation || operation->completed) return;
    operation->cancelled = true;
    remove_scroll_view_operation(operation);
    // Promise reactions remain microtasks; the old queued move will simply
    // observe cancelled and stop. Other operations on other boxes continue.
    settle_scroll_view_operation(operation, true);
}

bool cancel_scroll_view_at(const Element* port) {
    auto operation = pending_scroll_view_operation(port);
    if (!operation) return false;
    cancel_scroll_view_operation(operation);
    return true;
}

void finish_scroll_view_operation(const std::shared_ptr<ScrollViewOperation>& operation) {
    if (!operation || operation->cancelled || operation->completed) return;
    remove_scroll_view_operation(operation);
    settle_scroll_view_operation(operation, false);
    Realm* realm = operation->realm;
    if (!realm || !realm->alive || !operation->changed) return;
    // For an element smooth scroll, Chromium 158 resolves the Promise after
    // its scroll events but before scrollend. Resolve in this task, then queue
    // scrollend behind it; Promise reactions run between those two tasks.
    // Viewport-specific completion ordering remains a separate boundary.
    EventLoop::default_loop().post_task([operation]() {
        Realm* realm = operation->realm;
        if (operation->cancelled || !realm || !realm->alive) return;
        dispatch_scroll_view_event(*realm, *operation->port, "scrollend");
    });
}

void queue_scroll_view_completion(const std::shared_ptr<ScrollViewOperation>& operation) {
    EventLoop::default_loop().post_task([operation]() { finish_scroll_view_operation(operation); });
}

struct StickyShift {
    float x{0.0f};
    float y{0.0f};
};

// CSS Position 3 §3.4: a sticky box's containing block is the content box of its
// parent, so the parent's padding is not travel for the box (Phase 1468). The
// padding box, which this used to take, is one padding wider on each side.
Rect content_box_of(const Element& element) {
    const Rect pad = element.padding_box();
    const EdgeSizes p = element.layout_padding();
    return Rect(pad.x + p.left, pad.y + p.top, std::max(0.0f, pad.width - p.left - p.right),
                std::max(0.0f, pad.height - p.top - p.bottom));
}

// CSS Position 3 §3.4: a `position: sticky` box is shifted towards its
// scrollport's *sticky view rectangle* — the scrollport's padding box, inset by
// the box's own `top`/`right`/`bottom`/`left` — by the smallest offset that
// brings it inside, and never so far that it leaves its containing block. The
// scrollport is the nearest ancestor that clips (CSS Overflow 3: any `overflow`
// but `visible`); with none, the box does not stick here, which the phase's
// `Still open` records.
StickyShift sticky_shift(const Element& element) {
    const uint8_t mask = element.sticky_insets();
    if (mask == 0 || !element.has_layout_box()) return StickyShift();
    const Element* port = nullptr;
    const Element* block = nullptr;
    std::shared_ptr<Node> at = element.parent();
    while (at && at->is_element()) {
        const auto& ancestor = static_cast<const Element&>(*at);
        if (ancestor.has_layout_box()) {
            if (!block) block = &ancestor;
            if (ancestor.layout_clips()) {
                port = &ancestor;
                break;
            }
        }
        at = at->parent();
    }
    // No clipping ancestor: the page's own scrollport is the viewport, which is
    // what a page's sticky header sticks to. Its rectangle is the viewport in
    // page coordinates — the document's own scroll moves it, and the rects this
    // function feeds already have that offset subtracted.
    std::shared_ptr<Document> document = element.owner_document();
    if (!port && document && document->has_layout_updater()) {
        const Rect view(document->scroll_x(), document->scroll_y(), document->viewport_width(),
                        document->viewport_height());
        auto root = document->document_element();
        // Its own containing block still ends the travel: a header pinned in a
        // 300px section is released when the section's end reaches it, and the
        // page's own box is only the fallback.
        const Rect cb = block && block->has_layout_box()
                            ? content_box_of(*block)
                            : (root && root->has_layout_box() ? content_box_of(*root) : view);
        const Rect box = element.bounding_box();
        StickyShift shift;
        if (mask & 1) {
            const float want = (view.y + element.sticky_top()) - box.y;
            const float room = (cb.bottom() - box.height) - box.y;
            shift.y = std::min(std::max(0.0f, want), std::max(0.0f, room));
        } else if (mask & 4) {
            const float want = (box.y + box.height) - (view.bottom() - element.sticky_bottom());
            const float room = box.y - cb.y;
            shift.y = -std::min(std::max(0.0f, want), std::max(0.0f, room));
        }
        if (mask & 8) {
            const float want = (view.x + element.sticky_left()) - box.x;
            const float room = (cb.right() - box.width) - box.x;
            shift.x = std::min(std::max(0.0f, want), std::max(0.0f, room));
        } else if (mask & 2) {
            const float want = (box.x + box.width) - (view.right() - element.sticky_right());
            const float room = box.x - cb.x;
            shift.x = -std::min(std::max(0.0f, want), std::max(0.0f, room));
        }
        return shift;
    }
    if (!port) return StickyShift();
    const Rect view = port->padding_box();
    Rect cb = (block && block->has_layout_box()) ? content_box_of(*block) : view;
    if (block == port) {
        // When the containing block *is* the scrollport, the box travels the
        // port's whole scrollable content and not the height its `height` names
        // — Chromium 158 answers `400` for a `top: 200px` box in a 100px port
        // whose content is 300px tall, and keeps a nested box where it was at
        // every offset up to the port's end (22 December 2026).
        const ScrollArea area = scroll_area(*port);
        const float zoom = port->effective_zoom();
        cb = Rect(view.x, view.y, std::max(view.width, area.width * zoom),
                  std::max(view.height, area.height * zoom));
    }
    const Rect box = element.bounding_box();
    const float sx = port->scroll_left();
    const float sy = port->scroll_top();
    StickyShift shift;
    // The near edge wins when both are named; the far edge is the fallback, as
    // `shift_position` reads `left` before `right` (CSS Position 3 §3.4.1).
    if (mask & 1) {
        const float want = (view.y + element.sticky_top()) - (box.y - sy);
        const float room = (cb.bottom() - box.height) - box.y;
        shift.y = std::min(std::max(0.0f, want), std::max(0.0f, room));
    } else if (mask & 4) {
        const float want = (box.y + box.height - sy) - (view.bottom() - element.sticky_bottom());
        const float room = box.y - cb.y;
        shift.y = -std::min(std::max(0.0f, want), std::max(0.0f, room));
    }
    // Sideways, an inline-level sticky box's containing block is the line box it
    // sits in, whose width is the line's own and not the block's — so the clamp
    // is left out for one, which is what Chromium 158 answers for a sticky
    // `inline-block` in a `nowrap` line (x stays `15` at every `scrollLeft`).
    // The phase's `Still open` names it.
    const bool wide_line = element.layout_box_from_fragments();
    if (mask & 8) {
        const float want = (view.x + element.sticky_left()) - (box.x - sx);
        const float room = (cb.right() - box.width) - box.x;
        shift.x = std::max(0.0f, wide_line ? want : std::min(want, room));
    } else if (mask & 2) {
        const float want = (box.x + box.width - sx) - (view.right() - element.sticky_right());
        const float room = box.x - cb.x;
        shift.x = -(std::max(0.0f, wide_line ? want : std::min(want, room)));
    }
    return shift;
}

// A sticky ancestor takes its descendants with it, exactly as a scrolled one
// does — the two are added in the same place, and in the same order.
void ancestor_sticky_offset(const Element& element, float& x, float& y) {
    x = 0.0f;
    y = 0.0f;
    std::shared_ptr<Node> at = element.parent();
    while (at) {
        if (at->is_element()) {
            const auto& ancestor = static_cast<const Element&>(*at);
            if (ancestor.has_layout_box() && ancestor.sticky_insets() != 0) {
                const StickyShift shift = sticky_shift(ancestor);
                x += shift.x;
                y += shift.y;
            }
        }
        at = at->parent();
    }
}


void setup_element(Iface& I) {
    El E(I);
    E.getter("namespaceURI", [](Realm&, Element& el) {
        const std::string uri = namespace_uri_of(el);
        return uri.empty() ? null() : str(uri);
    });
    E.getter("prefix", [](Realm&, Element& el) { return el.prefix().empty() ? null() : str(el.prefix()); });
    E.getter("localName", [](Realm&, Element& el) { return str(el.tag_name()); });
    E.getter("tagName", [](Realm&, Element& el) {
        // An HTML element's name is given in upper case; any other as written.
        const std::string name = qualified_name(el);
        return str(is_html_in_html_document(el) ? ascii_upper(name) : name);
    });
    // WAI-ARIA ARIAMixin's DOMString? members, including role. This is
    // content-attribute reflection, not token validation or a computed role.
    // Use the null namespace even when a foreign attribute has the same
    // qualified name; setAttribute's qualified-name lookup is not reflection.
    static constexpr struct { const char* property; const char* attribute; } aria_strings[] = {
        {"role", "role"},
        {"ariaAtomic", "aria-atomic"},
        {"ariaAutoComplete", "aria-autocomplete"},
        {"ariaBrailleLabel", "aria-braillelabel"},
        {"ariaBrailleRoleDescription", "aria-brailleroledescription"},
        {"ariaBusy", "aria-busy"},
        {"ariaChecked", "aria-checked"},
        {"ariaColCount", "aria-colcount"},
        {"ariaColIndex", "aria-colindex"},
        {"ariaColIndexText", "aria-colindextext"},
        {"ariaColSpan", "aria-colspan"},
        {"ariaCurrent", "aria-current"},
        {"ariaDescription", "aria-description"},
        {"ariaDisabled", "aria-disabled"},
        {"ariaExpanded", "aria-expanded"},
        {"ariaHasPopup", "aria-haspopup"},
        {"ariaHidden", "aria-hidden"},
        {"ariaInvalid", "aria-invalid"},
        {"ariaKeyShortcuts", "aria-keyshortcuts"},
        {"ariaLabel", "aria-label"},
        {"ariaLevel", "aria-level"},
        {"ariaLive", "aria-live"},
        {"ariaModal", "aria-modal"},
        {"ariaMultiLine", "aria-multiline"},
        {"ariaMultiSelectable", "aria-multiselectable"},
        {"ariaOrientation", "aria-orientation"},
        {"ariaPlaceholder", "aria-placeholder"},
        {"ariaPosInSet", "aria-posinset"},
        {"ariaPressed", "aria-pressed"},
        {"ariaReadOnly", "aria-readonly"},
        {"ariaRelevant", "aria-relevant"},
        {"ariaRequired", "aria-required"},
        {"ariaRoleDescription", "aria-roledescription"},
        {"ariaRowCount", "aria-rowcount"},
        {"ariaRowIndex", "aria-rowindex"},
        {"ariaRowIndexText", "aria-rowindextext"},
        {"ariaRowSpan", "aria-rowspan"},
        {"ariaSelected", "aria-selected"},
        {"ariaSetSize", "aria-setsize"},
        {"ariaSort", "aria-sort"},
        {"ariaValueMax", "aria-valuemax"},
        {"ariaValueMin", "aria-valuemin"},
        {"ariaValueNow", "aria-valuenow"},
        {"ariaValueText", "aria-valuetext"},
    };
    for (const auto& entry : aria_strings) {
        const std::string attr = entry.attribute;
        E.accessor(entry.property,
            [attr](Realm&, Element& el) {
                const Attribute* value = el.find_attribute_ns("", attr);
                return value ? str(value->value) : null();
            },
            [attr](Realm&, Element& el, const JsValue& value) {
                // Nullable DOMString maps both null and undefined to removal;
                // all other values undergo ToString before any mutation.
                if (value.is_nullish()) el.remove_attribute_ns("", attr);
                else el.set_attribute_ns("", attr, to_str(value));
            });
    }
    // HTML-AAM 1.0 computed role: the element's `role` attribute when present,
    // otherwise the default role for the element (Phase 1641).
    E.getter("computedRole", [](Realm&, Element& el) {
        return str(computed_role(el));
    });
    E.accessor("ariaActiveDescendantElement",
        [](Realm& r, Element& el) { return wrap(r, el.aria_active_descendant_element()); },
        [](Realm&, Element& el, const JsValue& value) {
            if (value.is_nullish()) {
                el.set_aria_active_descendant_element(nullptr);
                return;
            }
            Node* target = node_ptr(value);
            if (!target || !target->is_element()) {
                js_throw_type_error("ariaActiveDescendantElement must be an Element or null.");
            }
            el.set_aria_active_descendant_element(std::static_pointer_cast<Element>(target->shared_from_this()));
        });
    using AriaArray = Element::AriaReferenceArray;
    static constexpr struct { const char* property; AriaArray relationship; } arrays[] = {
        {"ariaControlsElements", AriaArray::Controls},
        {"ariaDescribedByElements", AriaArray::DescribedBy},
        {"ariaDetailsElements", AriaArray::Details},
        {"ariaErrorMessageElements", AriaArray::ErrorMessage},
        {"ariaFlowToElements", AriaArray::FlowTo},
        {"ariaLabelledByElements", AriaArray::LabelledBy}
    };
    for (const auto& entry : arrays) {
        const auto relationship = entry.relationship;
        const char* property = entry.property;
        E.accessor(property,
            [relationship](Realm& r, Element& el) { return aria_array(r, el, relationship); },
            [relationship, property](Realm&, Element& el, const JsValue& value) {
                if (value.is_nullish()) {
                    el.set_aria_reference_elements(relationship, nullptr);
                    return;
                }
                // Conversion completes before any relationship is mutated.
                const auto targets = aria_array_input(value, property);
                el.set_aria_reference_elements(relationship, &targets);
            });
    }
    E.string("id");
    E.string("className", "class");
    E.string("slot");
    E.token_list("classList", "class");
    E.getter("attributes", [](Realm& r, Element& el) {
        return cached(wrap(r, el), "attributes", [&]() { return make_attribute_map(r, el); });
    });
    E.method("hasAttributes", 0, [](Realm&, Element& el, Args) { return boolean(!el.attributes().empty()); });
    E.method("getAttributeNames", 0, [](Realm&, Element& el, Args) {
        std::vector<JsValue> names;
        for (const auto& attribute : el.attributes()) names.push_back(str(attribute.name));
        return JsValue::make_array(names);
    });
    E.method("getAttribute", 1, [](Realm&, Element& el, Args args) {
        require_args(args, 1, "Element.getAttribute");
        return nullable_str(el.attribute(attribute_name(el, to_str(args[0]))));
    });
    E.method("getAttributeNS", 2, [](Realm&, Element& el, Args args) {
        require_args(args, 2, "Element.getAttributeNS");
        const Attribute* attribute = find_attribute_ns(el, args[0], to_str(args[1]));
        return attribute ? str(attribute->value) : null();
    });
    E.method("setAttribute", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.setAttribute");
        set_attribute_from_script(r, el, to_str(args[0]), to_str(args[1]));
        return undefined();
    });
    E.method("setAttributeNS", 3, [](Realm& r, Element& el, Args args) {
        require_args(args, 3, "Element.setAttributeNS");
        // "Set an attribute value": an attribute is found by its namespace
        // and local name, and keeps the prefix it has; the value changes in
        // place, and the list keeps its order.
        const std::string name = to_str(args[1]);
        const QualifiedName parts = validate_and_extract(r, args[0], name, true);
        el.set_attribute_ns(parts.namespace_uri, name, to_str(args[2]));
        return undefined();
    });
    E.method("removeAttribute", 1, [](Realm&, Element& el, Args args) {
        require_args(args, 1, "Element.removeAttribute");
        el.remove_attribute(attribute_name(el, to_str(args[0])));
        return undefined();
    });
    E.method("removeAttributeNS", 2, [](Realm&, Element& el, Args args) {
        require_args(args, 2, "Element.removeAttributeNS");
        const std::string local = to_str(args[1]);
        const std::string uri = args[0].is_nullish() ? std::string() : to_str(args[0]);
        el.remove_attribute_ns(uri, local);
        return undefined();
    });
    E.method("toggleAttribute", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.toggleAttribute");
        std::string name = to_str(args[0]);
        validate_attribute_name(r, name);
        name = attribute_name(el, name);
        const bool has_force = args.size() > 1 && !args[1].is_undefined();
        const bool force = has_force && to_bool(args[1]);
        if (!el.has_attribute(name)) {
            if (has_force && !force) return boolean(false);
            el.set_attribute(name, "");
            return boolean(true);
        }
        if (has_force && force) return boolean(true);
        el.remove_attribute(name);
        return boolean(false);
    });
    E.method("hasAttribute", 1, [](Realm&, Element& el, Args args) {
        require_args(args, 1, "Element.hasAttribute");
        return boolean(el.has_attribute(attribute_name(el, to_str(args[0]))));
    });
    E.method("hasAttributeNS", 2, [](Realm&, Element& el, Args args) {
        require_args(args, 2, "Element.hasAttributeNS");
        return boolean(find_attribute_ns(el, args[0], to_str(args[1])) != nullptr);
    });
    E.method("getAttributeNode", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.getAttributeNode");
        const Attribute* attribute = el.find_attribute(attribute_name(el, to_str(args[0])));
        return attribute ? attr_object(r, el, *attribute) : null();
    });
    E.method("getAttributeNodeNS", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.getAttributeNodeNS");
        const Attribute* attribute = find_attribute_ns(el, args[0], to_str(args[1]));
        return attribute ? attr_object(r, el, *attribute) : null();
    });
    E.method("setAttributeNode", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.setAttributeNode");
        return set_attribute_node(r, el, args[0]);
    });
    I.alias("setAttributeNodeNS", "setAttributeNode");
    E.method("removeAttributeNode", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.removeAttributeNode");
        return remove_attribute_node(r, el, args[0]);
    });

    // --- Shadow trees -------------------------------------------------------------
    E.method("attachShadow", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.attachShadow");
        if (!args[0].is_object_like()) js_throw_type_error("Failed to execute 'attachShadow' on 'Element': parameter 1 is not of type 'ShadowRootInit'.");
        const JsValue mode_value = args[0].get_property("mode");
        const std::string mode = mode_value.is_undefined() ? std::string() : to_str(mode_value);
        if (mode != "open" && mode != "closed") {
            js_throw_type_error("Failed to execute 'attachShadow' on 'Element': the provided mode is not 'open' or 'closed'.");
        }
        if (!can_host_shadow(el)) throw_dom(r, "NotSupportedError", "This element does not support attachShadow.");
        if (el.shadow_root()) throw_dom(r, "NotSupportedError", "Shadow root cannot be created on a host which already hosts a shadow tree.");
        auto shadow = el.attach_shadow(mode);
        shadow->set_available_to_element_internals(custom_element_has_internals_state(r, el));
        if (auto document = document_of(r, el)) shadow->set_owner_document(document);
        return wrap(r, shadow);
    });
    E.getter("shadowRoot", [](Realm& r, Element& el) {
        auto shadow = el.shadow_root();
        return shadow && shadow->mode() == ShadowRootMode::Open ? wrap(r, shadow) : null();
    });
    E.getter("assignedSlot", [](Realm& r, Element& el) {
        // Distribution happens in a closed tree too; only the reading of it is
        // hidden (Phase 1657).
        auto parent = el.parent();
        if (!parent || !parent->is_element()) return null();
        auto shadow = static_cast<Element&>(*parent).shadow_root();
        if (!shadow || shadow->mode() != ShadowRootMode::Open) return null();
        return wrap(r, ShadowRoot::assigned_slot_of(el));
    });

    // --- Selectors ------------------------------------------------------------------
    E.method("matches", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.matches");
        return boolean(matches_selector(r, el, to_str(args[0])));
    });
    I.alias("webkitMatchesSelector", "matches");
    E.method("closest", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.closest");
        auto list = parse_selector(r, to_str(args[0]));
        // The tree context is one for the whole walk — every ancestor is in
        // the tree the element starts in, and the walk never crosses out of
        // it — so the host is asked once here and handed to each step.
        // Asked at every ancestor instead, a `closest` from the bottom of a
        // deep tree would take the square of the depth (the landing watch's
        // measure: 16 s at 40,000 deep where main takes 2 ms).
        const Element* const tree_host = tree_host_of(el);
        for (std::shared_ptr<Node> at = el.shared_from_this(); at && at->is_element(); at = at->parent()) {
            if (list->matches(static_cast<Element&>(*at), &el, tree_host, true)) return wrap(r, at);
        }
        return null();
    });
    E.method("getElementsByTagName", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.getElementsByTagName");
        const std::string name = to_str(args[0]);
        return make_live_list(r, "HTMLCollection", el.shared_from_this(), [name](Node& root, NodeVector& out) {
            collect_by_qualified_name(root, name, out);
        });
    });
    E.method("getElementsByTagNameNS", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.getElementsByTagNameNS");
        const std::string ns = args[0].is_nullish() ? std::string() : to_str(args[0]);
        const std::string name = to_str(args[1]);
        return make_live_list(r, "HTMLCollection", el.shared_from_this(), [ns, name](Node& root, NodeVector& out) {
            for_each_descendant(root, [&](Node& node) {
                if (!node.is_element()) return true;
                const auto& element = static_cast<Element&>(node);
                if ((ns == "*" || ns == namespace_uri(element)) && (name == "*" || element.tag_name() == name)) {
                    out.push_back(node.shared_from_this());
                }
                return true;
            });
        });
    });
    E.method("getElementsByClassName", 1, [](Realm& r, Element& el, Args args) {
        require_args(args, 1, "Element.getElementsByClassName");
        const std::vector<std::string> wanted = split_tokens(to_str(args[0]));
        return make_live_list(r, "HTMLCollection", el.shared_from_this(), [wanted](Node& root, NodeVector& out) {
            if (wanted.empty()) return;
            for_each_descendant(root, [&](Node& node) {
                if (!node.is_element()) return true;
                const auto& element = static_cast<Element&>(node);
                for (const auto& name : wanted) {
                    if (!element.has_class(name)) return true;
                }
                out.push_back(node.shared_from_this());
                return true;
            });
        });
    });

    // --- Markup -------------------------------------------------------------------
    E.accessor("innerHTML",
        [](Realm& r, Element& el) {
            if (in_html_document(el)) return str(el.inner_markup());
            return str(xml_markup(r, el, false));
        },
        [](Realm& r, Element& el, const JsValue& value) { set_inner_markup(r, el, to_str_null_empty(value)); });
    E.accessor("outerHTML",
        [](Realm& r, Element& el) {
            if (in_html_document(el)) return str(el.outer_markup());
            return str(xml_markup(r, el, true));
        },
        [](Realm& r, Element& el, const JsValue& value) {
            const std::string markup = to_str_null_empty(value);
            auto parent = el.parent();
            if (!parent) return;
            if (parent->is_document()) {
                throw_dom(r, "NoModificationAllowedError", "This element's parent is of type '#document', which is not an element node.");
            }
            std::shared_ptr<Element> context;
            if (parent->is_element()) context = std::static_pointer_cast<Element>(parent);
            else context = stand_in_body(r, el);
            auto fragment = parse_fragment(r, *context, markup);
            auto keep = shared(el);
            auto next = el.next_sibling();
            auto previous = el.previous_sibling();
            const NodeVector added = fragment->children();
            ChildListBatch batch(r, *parent);
            parent->remove_child(keep);
            if (next) parent->insert_before(fragment, next);
            else parent->append_child(fragment);
            batch.commit(added, {keep}, previous, next);
        });
    E.method("insertAdjacentHTML", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.insertAdjacentHTML");
        const Where where = parse_where(r, to_str(args[0]));
        const std::string markup = to_str(args[1]);
        std::shared_ptr<Element> context;
        if (where == Where::BeforeBegin || where == Where::AfterEnd) {
            auto parent = el.parent();
            if (!parent || parent->is_document()) {
                throw_dom(r, "NoModificationAllowedError", "The element has no parent.");
            }
            if (parent->is_element()) context = std::static_pointer_cast<Element>(parent);
            else context = stand_in_body(r, el);
        } else {
            context = shared(el);
        }
        // In an <html> context the fragment is parsed as for a <body>.
        if (in_html_document(el) && !context->is_foreign() && context->tag_name() == "html") {
            context = stand_in_body(r, el);
        }
        insert_adjacent(r, el, where, parse_fragment(r, *context, markup));
        return undefined();
    });
    E.method("insertAdjacentElement", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.insertAdjacentElement");
        const Where where = parse_where(r, to_str(args[0]));
        Node* node = node_ptr(args[1]);
        if (!node || !node->is_element()) {
            js_throw_type_error("Failed to execute 'insertAdjacentElement' on 'Element': parameter 2 is not of type 'Element'.");
        }
        return insert_adjacent(r, el, where, node->shared_from_this()) ? args[1] : null();
    });
    E.method("insertAdjacentText", 2, [](Realm& r, Element& el, Args args) {
        require_args(args, 2, "Element.insertAdjacentText");
        const Where where = parse_where(r, to_str(args[0]));
        auto text = std::make_shared<Text>(to_str(args[1]));
        if (auto document = document_of(r, el)) text->set_owner_document(document);
        insert_adjacent(r, el, where, text);
        return undefined();
    });

    // --- Geometry: live on-demand layout box when a page layout updater is active ---
    auto ensure_element_layout = [](Realm& r, Element& el) -> bool {
        if (!el.is_connected()) return false;
        if (auto doc = document_of(r, el)) {
            doc->ensure_layout();
        }
        return true;
    };
    E.method("getBoundingClientRect", 0, [ensure_element_layout](Realm& r, Element& el, Args) {
        if (!ensure_element_layout(r, el)) return make_rect(r, 0, 0, 0, 0);
        // SVG geometry is measured by what is drawn, not by a layout box —
        // a `<rect>` or a nested `<svg>` has none. Chromium answers the
        // drawn box in page coordinates (a `rect x=1 y=2 w=10 h=10` in a
        // nested `<svg x=30 y=40>`, the outer at `(10,20)`, measures
        // `41 62 10 10`); the outermost `<svg>` has a box and keeps it.
        SvgScreenBBox drawn;
        if (svg_element_screen_bbox(shared(el), drawn)) {
            float sx = 0.0f, sy = 0.0f;
            if (auto doc = document_of(r, el)) { sx = doc->scroll_x(); sy = doc->scroll_y(); }
            float ax = 0.0f, ay = 0.0f;
            ancestor_scroll_offset(el, ax, ay);
            float tx = 0.0f, ty = 0.0f;
            ancestor_sticky_offset(el, tx, ty);
            return make_rect(r, drawn.x - sx - ax + tx, drawn.y - sy - ay + ty, drawn.width, drawn.height);
        }
        if (!el.has_layout_box()) return make_rect(r, 0, 0, 0, 0);
        const Rect box = el.bounding_box();
        float sx = 0.0f, sy = 0.0f;
        if (auto doc = document_of(r, el)) { sx = doc->scroll_x(); sy = doc->scroll_y(); }
        // A scrolled ancestor moves the box up and to the left, in viewport
        // coordinates — what a browser's scroll offset is (Phase N).
        float ax = 0.0f, ay = 0.0f;
        ancestor_scroll_offset(el, ax, ay);
        // A `position: sticky` box (or one inside it) is answered where it
        // sticks, not where the flow put it (Phase 1372).
        const StickyShift self = sticky_shift(el);
        float tx = 0.0f, ty = 0.0f;
        ancestor_sticky_offset(el, tx, ty);
        return make_rect(r, box.x - sx - ax + tx + self.x, box.y - sy - ay + ty + self.y, box.width,
                         box.height);
    });
    E.method("getClientRects", 0, [ensure_element_layout](Realm& r, Element& el, Args) {
        if (!ensure_element_layout(r, el)) return JsValue::make_array();
        if (!el.has_layout_box()) return JsValue::make_array();
        const Rect box = el.bounding_box();
        float sx = 0.0f, sy = 0.0f;
        if (auto doc = document_of(r, el)) { sx = doc->scroll_x(); sy = doc->scroll_y(); }
        float ax = 0.0f, ay = 0.0f;
        ancestor_scroll_offset(el, ax, ay);
        const StickyShift self = sticky_shift(el);
        float tx = 0.0f, ty = 0.0f;
        ancestor_sticky_offset(el, tx, ty);
        std::vector<JsValue> rects;
        if (box.width > 0 || box.height > 0)
            rects.push_back(make_rect(r, box.x - sx - ax + tx + self.x, box.y - sy - ay + ty + self.y,
                                      box.width, box.height));
        return JsValue::make_array(rects);
    });
    // Phase 1310: these read the layout's boxes, which are painted pixels,
    // and answer in the element's own units — the painted pixels divided by
    // its effective zoom. The document element's viewport branch is the
    // viewport, which no element's zoom scales.
    E.getter("clientWidth", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        if (auto doc = document_of(r, el); doc && doc->document_element().get() == &el && doc->has_layout_updater()) {
            return num(std::round(doc->viewport_width()));
        }
        return num(std::round(el.padding_box().width / el.effective_zoom()));
    });
    E.getter("clientHeight", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        if (auto doc = document_of(r, el); doc && doc->document_element().get() == &el && doc->has_layout_updater()) {
            return num(std::round(doc->viewport_height()));
        }
        return num(std::round(el.padding_box().height / el.effective_zoom()));
    });
    E.getter("clientTop", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        return num(std::round(el.layout_border().top / el.effective_zoom()));
    });
    E.getter("clientLeft", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        return num(std::round(el.layout_border().left / el.effective_zoom()));
    });
    // CSSOM View §7.2: `scrollWidth` and `scrollHeight` answer the element's
    // *scrolling area*, which is its scrollable overflow (Phase 1295).
    //
    // Three rules, measured in Chromium 158 of 21 December 2026 on `div`s of
    // known size, so that no font's metrics enter them:
    //
    //   The padding box is the floor: content that fits answers the box.
    //   Content that overflows answers the content, and a *scroll container*
    //   answers the content plus its trailing padding — the padding on the far
    //   edge is part of the area it scrolls over. `overflow: visible` does not
    //   add it: there is no scrolling area to hold it, and the browser answers
    //   `205x60` for `padding: 5px` around a 200x10 child where
    //   `overflow: hidden` answers `210x60` (the same pair for `padding-bottom`
    //   is `100x100` and `100x105`).
    //   Only the bottom-right extent counts, rounded to nearest.
    // The floor is the padding box, but whether the content *overflows* is
    // measured against the content box: a 130px child in a `width:100px` box
    // with `padding-right:30px` overflows even though the padding box is 130
    // wide, and a scroll container answers 160 for it.
    E.getter("scrollWidth", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        return num(std::round(scroll_area(el).width));
    });
    E.getter("scrollHeight", [ensure_element_layout](Realm& r, Element& el) {
        if (!ensure_element_layout(r, el)) return num(0);
        return num(std::round(scroll_area(el).height));
    });
    // --- Scrolling (Phase N): an offset that moves what the box holds ---
    // CSSOM View §7. The offsets are CSS pixels clamped to what the box can
    // scroll; a box that is not a scroll container keeps 0 (Chromium leaves
    // `scrollTop` at 0 for `overflow: visible` and `clip` whatever is
    // assigned, and `hidden` does scroll programmatically). The document
    // element scrolls the viewport instead, which is what `window.scrollY`
    // reads. Nothing in the layout moves: the offset is applied where the box's
    // descendants are measured and painted, as a browser's is.
    struct ScrollTarget {
        Document* viewport{nullptr};
        ScrollArea limits{0.0f, 0.0f};
    };
    auto target_of = [ensure_element_layout](Realm& r, Element& el) -> ScrollTarget {
        ScrollTarget target;
        if (!ensure_element_layout(r, el)) return target;
        auto doc = document_of(r, el);
        const bool viewport =
            doc && doc->document_element().get() == &el && doc->has_layout_updater();
        if (viewport) target.viewport = doc.get();
        const ScrollArea area = scroll_area(el);
        ScrollArea client;
        if (viewport) {
            client = ScrollArea{static_cast<float>(std::round(doc->viewport_width())),
                                static_cast<float>(std::round(doc->viewport_height()))};
        } else {
            if (!el.layout_clips()) return target;
            client = ScrollArea{std::round(el.padding_box().width / el.effective_zoom()),
                                std::round(el.padding_box().height / el.effective_zoom())};
        }
        target.limits = ScrollArea{std::max(0.0f, area.width - client.width),
                                   std::max(0.0f, area.height - client.height)};
        return target;
    };
    auto offset_of = [](const Element& el, const ScrollTarget& target, bool vertical) -> double {
        if (target.viewport) return vertical ? target.viewport->scroll_y() : target.viewport->scroll_x();
        return vertical ? el.scroll_top() : el.scroll_left();
    };
    // The side of zero an offset may sit on is the scroller's own (the page
    // asks the body), and the clamp is shared with the window's `scroll` —
    // Phase 1455.
    auto leftward_of = [](Realm& r, Element& el, const ScrollTarget& target) {
        return target.viewport ? viewport_scrolls_leftward(r, *target.viewport) : scrolls_leftward(r, el);
    };
    auto store = [offset_of](Element& el, const ScrollTarget& target, double left, double top, bool leftward) -> bool {
        const double new_left = clamp_scroll_offset(left, target.limits.width, leftward);
        const double new_top = clamp_scroll_offset(top, target.limits.height, false);
        const double old_left = offset_of(el, target, false);
        const double old_top = offset_of(el, target, true);
        if (target.viewport) {
            target.viewport->set_scroll_offset(static_cast<float>(new_left), static_cast<float>(new_top));
        } else {
            el.set_scroll_left(static_cast<float>(new_left));
            el.set_scroll_top(static_cast<float>(new_top));
        }
        return new_left != old_left || new_top != old_top;
    };
    // One `scroll` per change, on the element or document viewport path, as a
    // task: Chromium fires it at the next rendering step, not inside the assignment.
    auto note_scroll = [](Realm& r, Element& el, bool changed) {
        if (!changed) return;
        Realm* realm = &r;
        std::shared_ptr<Element> self = shared(el);
        EventLoop::default_loop().post_task([realm, self]() {
            dispatch_scroll_view_event(*realm, *self, "scroll");
        });
    };
    auto note_scroll_end = [](Realm& r, Element& el, bool changed) {
        if (!changed) return;
        Realm* realm = &r;
        std::shared_ptr<Element> self = shared(el);
        // Queued after note_scroll's task, so the two events retain their order.
        EventLoop::default_loop().post_task([realm, self]() {
            dispatch_scroll_view_event(*realm, *self, "scrollend");
        });
    };
    E.accessor("scrollTop",
        [target_of, offset_of](Realm& r, Element& el) {
            return num(std::round(offset_of(el, target_of(r, el), true)));
        },
        [target_of, offset_of, store, note_scroll, note_scroll_end, leftward_of](Realm& r, Element& el, const JsValue& value) {
            const ScrollTarget target = target_of(r, el);
            const double next = to_double(value);
            cancel_scroll_view_at(&el);
            const bool changed = store(el, target, offset_of(el, target, false), next,
                                       leftward_of(r, el, target));
            note_scroll(r, el, changed);
            note_scroll_end(r, el, changed);
        });
    E.accessor("scrollLeft",
        [target_of, offset_of](Realm& r, Element& el) {
            return num(std::round(offset_of(el, target_of(r, el), false)));
        },
        [target_of, offset_of, store, note_scroll, note_scroll_end, leftward_of](Realm& r, Element& el, const JsValue& value) {
            const ScrollTarget target = target_of(r, el);
            const double next = to_double(value);
            cancel_scroll_view_at(&el);
            const bool changed = store(el, target, next, offset_of(el, target, true),
                                       leftward_of(r, el, target));
            note_scroll(r, el, changed);
            note_scroll_end(r, el, changed);
        });
    // `scroll(x, y)` and `scrollTo(x, y)`, or one `{left, top, behavior}`
    // dictionary, whose members move the box only when they are present.
    // `scrollBy(dx, dy)` adds to where the box is. `behavior: "smooth"` arrives
    // at once: there is no animation clock to spread it over yet (Chromium
    // still answers the old offset to a synchronous read).
    for (const std::string name : {"scroll", "scrollTo", "scrollBy"}) {
        const bool relative = name == "scrollBy";
        E.method(name.c_str(), 2, [target_of, offset_of, store, note_scroll, note_scroll_end, leftward_of, relative](
                                      Realm& r, Element& el, Args args) {
            const ScrollTarget target = target_of(r, el);
            double left = offset_of(el, target, false);
            double top = offset_of(el, target, true);
            if (args.size() >= 2 && !args[0].is_object()) {
                left = to_double(args[0]);
                top = to_double(args[1]);
                if (relative) {
                    left += offset_of(el, target, false);
                    top += offset_of(el, target, true);
                }
            } else if (!args.empty() && args[0].is_object()) {
                // A member the caller left out does not move the box: Chromium
                // keeps `scrollLeft` at 120 for `scrollTo({top: 40})`, so the
                // two are read only when present (CSSOM View's "if present").
                const JsValue want_left = args[0].get_property("left");
                const JsValue want_top = args[0].get_property("top");
                if (!want_left.is_undefined()) left = to_double(want_left);
                if (!want_top.is_undefined()) top = to_double(want_top);
                if (relative) {
                    left += offset_of(el, target, false);
                    top += offset_of(el, target, true);
                }
            }
            // One argument that is not a pair and not a dictionary moves
            // nothing: WebIDL converts the number to `ScrollOptions`, whose
            // members are then absent, and Chromium keeps both offsets for
            // `scrollTo(5)` and for `scrollTo({left: 7})` alike.
            cancel_scroll_view_at(&el);
            const bool changed = store(el, target, left, top, leftward_of(r, el, target));
            note_scroll(r, el, changed);
            note_scroll_end(r, el, changed);
            return undefined();
        });
    }
    // CSSOM View §6/§7: align the target's border box (expanded by its scroll
    // margin) in each ancestor's scrollport, from the innermost outwards.
    E.method("scrollIntoView", 0, [ensure_element_layout, target_of, offset_of, store, note_scroll, note_scroll_end, leftward_of](
                                          Realm& r, Element& el, Args args) {
        // Promise-returning WebIDL operations reject conversion errors too.
        try {
            const ScrollViewOptions options = scroll_view_options(args);
            if (!ensure_element_layout(r, el) || !el.has_layout_box())
                return Promise::make_resolved(scroll_view_result());
            const JsValue target_style = computed_style(r, el);
            const double target_zoom = el.effective_zoom();
            const double ml = scroll_view_length(target_style, "scroll-margin-left", 0) * target_zoom;
            const double mr = scroll_view_length(target_style, "scroll-margin-right", 0) * target_zoom;
            const double mt = scroll_view_length(target_style, "scroll-margin-top", 0) * target_zoom;
            const double mb = scroll_view_length(target_style, "scroll-margin-bottom", 0) * target_zoom;
            std::vector<std::shared_ptr<ScrollViewOperation>> superseded;
            std::vector<ScrollViewMove> moves;
            bool has_scroll = false;
            double pending_x = 0, pending_y = 0;
            for (auto at = scroll_view_parent(el); at; at = scroll_view_parent(*at)) {
                if (!at->is_element()) continue;
                auto& port = static_cast<Element&>(*at);
                const ScrollTarget target = target_of(r, port);
                if (!port.has_layout_box() || (!target.viewport && !port.layout_clips())) continue;
                const double zoom = target.viewport ? 1 : port.effective_zoom();
                const JsValue style = computed_style(r, port);
                Rect pad = port.padding_box(), box = el.bounding_box();
                // Use main's current geometry for sticky boxes and their
                // descendants, just as getBoundingClientRect does.
                const StickyShift self = sticky_shift(el), port_self = sticky_shift(port);
                float tx = 0, ty = 0, qx = 0, qy = 0;
                ancestor_sticky_offset(el, tx, ty);
                ancestor_sticky_offset(port, qx, qy);
                box.x += tx + self.x; box.y += ty + self.y;
                pad.x += qx + port_self.x; pad.y += qy + port_self.y;
                float ax = 0, ay = 0, px = 0, py = 0;
                scroll_view_offset(el, ax, ay);
                scroll_view_offset(port, px, py);
                const double width = target.viewport ? target.viewport->viewport_width() : pad.width / zoom;
                const double height = target.viewport ? target.viewport->viewport_height() : pad.height / zoom;
                const double origin_x = target.viewport ? target.viewport->scroll_x() : pad.x - px;
                const double origin_y = target.viewport ? target.viewport->scroll_y() : pad.y - py;
                const double left = (box.x - ax - pending_x - origin_x - ml) / zoom;
                const double right = (box.right() - ax - pending_x - origin_x + mr) / zoom;
                const double top = (box.y - ay - pending_y - origin_y - mt) / zoom;
                const double bottom = (box.bottom() - ay - pending_y - origin_y + mb) / zoom;
                const double pl = scroll_view_length(style, "scroll-padding-left", width);
                const double pr = scroll_view_length(style, "scroll-padding-right", width);
                const double pt = scroll_view_length(style, "scroll-padding-top", height);
                const double pb = scroll_view_length(style, "scroll-padding-bottom", height);
                // The side of zero this port's inline axis runs to, and the
                // horizontal deltas above are measured rightward: a port that
                // scrolls leftward takes the same clamp as `scrollLeft` does.
                const bool leftward = leftward_of(r, port, target);
                const double old_left = offset_of(port, target, false);
                const double old_top = offset_of(port, target, true);
                const double next_left = clamp_scroll_offset(old_left + scroll_view_delta(left, right, pl, width - pr,
                                                    options.inline_axis), target.limits.width, leftward);
                const double next_top = clamp_scroll_offset(old_top + scroll_view_delta(top, bottom, pt, height - pb,
                                                    options.block), target.limits.height, false);
                const bool smooth = options.behavior == "smooth" ||
                    (options.behavior == "auto" && to_str(style.get_property("scroll-behavior")) == "smooth");
                auto pending = pending_scroll_view_operation(&port);
                const bool changed_position = next_left != old_left || next_top != old_top;
                // An ongoing smooth scroll is itself a reason to perform the
                // new scroll, even when its requested position is unchanged.
                if (changed_position || pending) {
                    if (pending && std::find(superseded.begin(), superseded.end(), pending) == superseded.end())
                        superseded.push_back(pending);
                    has_scroll = true;
                    if (smooth) {
                        // Interpolation remains a separate follow-up. Keep the
                        // existing queued jump, but make it cancellable and
                        // keep its promise pending until that move completes.
                        moves.push_back({shared(port), next_left, next_top, true, false});
                        pending_x += (next_left - old_left) * zoom;
                        pending_y += (next_top - old_top) * zoom;
                    } else {
                        ScrollViewMove move{shared(port), next_left, next_top, false, false};
                        move.changed = store(port, target, next_left, next_top, leftward);
                        note_scroll(r, port, move.changed);
                        moves.push_back(std::move(move));
                    }
                }
                if (options.container == "nearest") break;
            }
            if (!has_scroll) return Promise::make_resolved(scroll_view_result());
            // Do not cancel until all ancestor positions have been computed.
            // Each old operation belongs to one port, so an inner interruption
            // leaves an outer operation from the same request running.
            for (const auto& old : superseded) cancel_scroll_view_operation(old);
            std::size_t smooth_count = 0;
            for (const auto& move : moves) if (move.smooth) ++smooth_count;
            // Instant operations have already finished when their Promise is
            // returned. Queue their scrollend behind the already queued scroll
            // events; a mixed request still waits for its smooth operations.
            for (const auto& move : moves) {
                if (!move.smooth && move.changed) note_scroll_end(r, *move.element, true);
            }
            if (smooth_count == 0) {
                // Chromium runs an element instant scroll's Promise reactions
                // before the queued scroll and scrollend events.
                return Promise::make_resolved(scroll_view_result());
            }
            auto request = std::make_shared<ScrollViewRequest>();
            request->realm = &r;
            request->data = std::make_shared<PromiseData>();
            request->pending = smooth_count;
            for (const auto& move : moves) {
                if (!move.smooth) continue;
                auto operation = std::make_shared<ScrollViewOperation>();
                operation->realm = &r;
                operation->data = std::make_shared<PromiseData>();
                operation->port = move.element;
                operation->left = move.left;
                operation->top = move.top;
                operation->request = request;
                register_scroll_view_operation(operation);
                EventLoop::default_loop().post_task([operation, target_of, store, note_scroll, leftward_of]() {
                    if (operation->cancelled) return;
                    Realm* realm = operation->realm;
                    if (!realm || !realm->alive) {
                        finish_scroll_view_operation(operation);
                        return;
                    }
                    if (operation->port->is_connected()) {
                        const ScrollTarget target = target_of(*realm, *operation->port);
                        operation->changed = store(*operation->port, target, operation->left, operation->top,
                                                   leftward_of(*realm, *operation->port, target));
                        note_scroll(*realm, *operation->port, operation->changed);
                    }
                    // Queue resolution behind the scroll event. Its completion
                    // task then queues scrollend behind the Promise reactions.
                    queue_scroll_view_completion(operation);
                });
            }
            return Promise::create_promise_instance(request->data);
        } catch (const JsThrow& error) {
            return Promise::make_rejected(error.value);
        }
    });
    for (const char* name : {"setPointerCapture", "releasePointerCapture",
                             "requestPointerLock"}) {
        E.method(name, 0, [](Realm&, Element&, Args) { return undefined(); });
    }
    E.method("hasPointerCapture", 1, [](Realm&, Element&, Args) { return boolean(false); });

    define_parent_node(I, &is_element_node);
    define_child_node(I, &is_element_node);
    define_element_siblings(I, &is_element_node);
}

// ---------------------------------------------------------------------------
// ShadowRoot
// ---------------------------------------------------------------------------

void setup_shadow_root(Iface& I) {
    I.node_getter(&is_shadow_root, "mode", [](Realm&, Node& self) {
        return str(static_cast<ShadowRoot&>(self).mode_str());
    });
    I.node_getter(&is_shadow_root, "host", [](Realm& r, Node& self) {
        return wrap(r, static_cast<ShadowRoot&>(self).host());
    });
    I.node_getter(&is_shadow_root, "delegatesFocus", [](Realm&, Node&) { return boolean(false); });
    I.node_getter(&is_shadow_root, "slotAssignment", [](Realm&, Node&) { return str("named"); });
    I.node_accessor(&is_shadow_root, "innerHTML",
        [](Realm&, Node& self) { return str(self.inner_markup()); },
        [](Realm& r, Node& self, const JsValue& value) { set_inner_markup(r, self, to_str_null_empty(value)); });
    I.node_getter(&is_shadow_root, "activeElement", [](Realm& r, Node& self) {
        auto document = document_of(r, self);
        auto focused = document ? document->focused_element() : nullptr;
        if (!focused) return null();
        // The focused node retargeted to this tree: the host of an inner tree
        // the focus is in, or the node itself (Phase 1657).
        return wrap(r, ShadowRoot::retargeted_into(focused, &self));
    });
}

} // namespace

// ---------------------------------------------------------------------------
// What the rest of the bindings use
// ---------------------------------------------------------------------------

std::shared_ptr<Element> query_first(Realm& realm, Node& root, const std::string& selector) {
    auto list = parse_selector(realm, selector);
    auto found = list->select(root, true);
    return found.empty() ? nullptr : found.front();
}

NodeVector query_all(Realm& realm, Node& root, const std::string& selector) {
    auto list = parse_selector(realm, selector);
    NodeVector out;
    for (auto& element : list->select(root, false)) out.push_back(std::move(element));
    return out;
}

bool matches_selector(Realm& realm, Element& element, const std::string& selector) {
    return parse_selector(realm, selector)->matches(element, &element);
}

// The names a script may give, as the DOM standard has them since 2025.
// They are wider than XML's: a name that starts with a letter may hold
// anything but white space, NUL, "/" and ">", because that is what the HTML
// parser would read as a name.
namespace {

bool has_forbidden(const std::string& name, bool also_equals) {
    for (const char c : name) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r' || c == '\0' || c == '/' || c == '>') return true;
        if (also_equals && c == '=') return true;
    }
    return false;
}

bool is_valid_element_local_name(const std::string& name) {
    if (name.empty()) return false;
    const unsigned char first = static_cast<unsigned char>(name[0]);
    if ((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z')) return !has_forbidden(name, false);
    if (first != ':' && first != '_' && first < 0x80) return false;
    for (std::size_t i = 1; i < name.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        const bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                             c == '.' || c == ':' || c == '_' || c >= 0x80;
        if (!allowed) return false;
    }
    return true;
}

} // namespace

void validate_name(Realm& realm, const std::string& name) {
    if (!is_valid_element_local_name(name)) throw_dom(realm, "InvalidCharacterError", "'" + name + "' is not a valid name.");
}

void validate_attribute_name(Realm& realm, const std::string& name) {
    if (name.empty() || has_forbidden(name, true)) {
        throw_dom(realm, "InvalidCharacterError", "'" + name + "' is not a valid attribute name.");
    }
}

void validate_doctype_name(Realm& realm, const std::string& name) {
    for (const char c : name) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == '\r' || c == '\0' || c == '>') {
            throw_dom(realm, "InvalidCharacterError", "'" + name + "' is not a valid doctype name.");
        }
    }
}

// "Validate and extract" of the DOM standard.
QualifiedName validate_and_extract(Realm& realm, const JsValue& ns, const std::string& qualified, bool attribute) {
    QualifiedName out;
    out.namespace_uri = ns.is_nullish() ? std::string() : to_str(ns);
    out.local = qualified;
    const auto colon = qualified.find(':');
    bool has_prefix = false;
    if (colon != std::string::npos) {
        has_prefix = true;
        out.prefix = qualified.substr(0, colon);
        out.local = qualified.substr(colon + 1);
        if (out.prefix.empty() || has_forbidden(out.prefix, false)) {
            throw_dom(realm, "InvalidCharacterError", "'" + qualified + "' has a namespace prefix that is not valid.");
        }
    }
    if (attribute) validate_attribute_name(realm, out.local);
    else validate_name(realm, out.local);
    if (has_prefix && out.namespace_uri.empty()) throw_dom(realm, "NamespaceError", "A prefix was given without a namespace.");
    if (out.prefix == "xml" && out.namespace_uri != xml::kXmlNamespace) {
        throw_dom(realm, "NamespaceError", "The prefix 'xml' belongs to the XML namespace.");
    }
    if ((qualified == "xmlns" || out.prefix == "xmlns") != (out.namespace_uri == xml::kXmlnsNamespace)) {
        throw_dom(realm, "NamespaceError", "'xmlns' and the XMLNS namespace go together.");
    }
    return out;
}

void set_attribute_from_script(Realm& realm, Element& element, const std::string& name, const std::string& value) {
    validate_attribute_name(realm, name);
    element.set_attribute(attribute_name(element, name), value);
}

std::shared_ptr<Node> parse_fragment(Realm& realm, Element& context, const std::string& markup) {
    auto document = document_of(realm, context);
    if (!in_html_document(context)) {
        // The XML fragment parsing algorithm: the markup has to be well
        // formed where it stands, and nothing is recovered when it is not.
        xml::XmlError error;
        auto parsed = xml::parse_xml_fragment(document, context, markup, error);
        if (!parsed) throw_dom(realm, "SyntaxError", "The markup is not well-formed XML: " + error.describe() + ".");
        note_parsed_fragment_images(*parsed);
        return parsed;
    }
    auto fragment = std::make_shared<Node>(NodeType::DocumentFragment);
    if (document) fragment->set_owner_document(document);
    for (const auto& node : HtmlParser::parse_inner_html(context, markup)) fragment->append_child(node);
    // Elements made from markup become instances of their definitions when
    // the call that parsed the markup returns, in the document or not.
    upgrade_subtree(realm, *fragment);
    note_parsed_fragment_images(*fragment);
    return fragment;
}

void set_inner_markup(Realm& realm, Node& node, const std::string& markup) {
    if (auto* shadow = dynamic_cast<ShadowRoot*>(&node)) {
        // The shadow root keeps the style sheets of its markup for layout.
        const NodeVector removed = node.children();
        ChildListBatch batch(realm, node);
        shadow->set_inner_html(markup);
        if (auto document = document_of(realm, node)) {
            for (const auto& child : node.children()) child->set_owner_document(document);
        }
        batch.commit(node.children(), removed, nullptr, nullptr);
        upgrade_subtree(realm, node);
        note_parsed_fragment_images(node);
        return;
    }
    if (!node.is_element()) return;
    auto& element = static_cast<Element&>(node);
    Node& target = markup_target(element);
    if (!in_html_document(element)) {
        auto fragment = parse_fragment(realm, element, markup);
        const NodeVector children = fragment->children();
        fragment->take_children();
        if (&target != &element) {
            if (auto document = document_of(realm, element)) target.set_owner_document(document->template_document());
        }
        replace_all_children(realm, target, children);
        element.mark_needs_layout();
        return;
    }
    auto parsed = HtmlParser::parse_inner_html(element, markup);
    if (&target != &element) {
        // A template's contents belong to a document of their own.
        if (auto document = document_of(realm, element)) {
            target.set_owner_document(document->template_document());
        }
    } else if (auto document = document_of(realm, element)) {
        for (const auto& ch : parsed) {
            ch->set_owner_document(document);
            note_parsed_fragment_images(*ch);
        }
    }
    replace_all_children(realm, target, parsed);
    upgrade_subtree(realm, target);
    element.mark_needs_layout();
}

void register_element_interfaces() {
    register_interface({"Element", "Node", setup_element, nullptr, 0, nullptr});
    register_interface({"ShadowRoot", "DocumentFragment", setup_shadow_root, nullptr, 0, nullptr});
    register_interface({"DOMRectReadOnly", nullptr, setup_rect_read_only, construct_rect, 0, nullptr});
    register_interface({"DOMRect", "DOMRectReadOnly", setup_rect, construct_rect, 0, nullptr});
}

} // namespace dom
} // namespace litebird
