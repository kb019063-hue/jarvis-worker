// Walking and selecting parts of a tree: NodeFilter, TreeWalker,
// NodeIterator, Range and Selection.

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomLive.hpp"
#include "litebird/js/DomEditing.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/layout/LayoutBox.hpp"
#include "litebird/layout/LayoutTree.hpp"
#include "litebird/css/CssParser.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/render/TerminalGraphemeTables.hpp"
#include "litebird/js/StringUnicodeTables.hpp"
#include "litebird/js/RegExpUnicodeTables.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace litebird {
namespace dom {

namespace {

// ---------------------------------------------------------------------------
// Filtering
// ---------------------------------------------------------------------------

constexpr int kAccept = 1;
constexpr int kReject = 2;
constexpr int kSkip = 3;

struct TraversalState : JsExotic {
    Realm* realm{nullptr};
    std::shared_ptr<Node> root;
    uint32_t what_to_show{0xFFFFFFFFu};
    JsValue filter;
    bool active{false};
    // TreeWalker
    std::shared_ptr<Node> current;
    // NodeIterator
    std::shared_ptr<Node> reference;
    bool before_reference{true};
    bool is_iterator{false};

    void trace(Heap& heap) override {
        heap.mark_value(filter);
        trace_node(heap, root.get());
        trace_node(heap, current.get());
        trace_node(heap, reference.get());
    }

    int accept(const std::shared_ptr<Node>& node) {
        if (active) throw_dom(*realm, "InvalidStateError", "The filter is already running.");
        int type = 0;
        switch (node->type()) {
            case NodeType::Element: type = 1; break;
            case NodeType::Text: type = node->is_cdata_section() ? 4 : 3; break;
            case NodeType::ProcessingInstruction: type = 7; break;
            case NodeType::Comment: type = 8; break;
            case NodeType::Document: type = 9; break;
            case NodeType::DocumentType: type = 10; break;
            case NodeType::DocumentFragment: type = 11; break;
        }
        if (!(what_to_show & (1u << (type - 1)))) return kSkip;
        if (filter.is_nullish()) return kAccept;
        active = true;
        struct Reset {
            bool& flag;
            ~Reset() { flag = false; }
        } reset{active};
        JsValue result;
        if (filter.is_function()) {
            result = js_call(filter, JsValue(), {wrap(*realm, node)});
        } else {
            JsValue method = filter.get_property("acceptNode");
            if (!method.is_function()) js_throw_type_error("The NodeFilter has no acceptNode method.");
            result = js_call(method, filter, {wrap(*realm, node)});
        }
        return static_cast<int>(js_to_uint32(js_to_number(result)) & 0xFFFF);
    }
};

TraversalState& this_walker() {
    TraversalState& state = this_state<TraversalState>("TreeWalker");
    if (state.is_iterator) throw_illegal_invocation("TreeWalker");
    return state;
}

TraversalState& this_iterator() {
    TraversalState& state = this_state<TraversalState>("NodeIterator");
    if (!state.is_iterator) throw_illegal_invocation("NodeIterator");
    return state;
}

JsValue filter_value(const JsValue& value) {
    if (value.is_nullish()) return null();
    if (!value.is_object_like()) js_throw_type_error("The filter is not a function or an object.");
    return value;
}

JsValue traverse_children(Realm& r, TraversalState& state, bool first) {
    std::shared_ptr<Node> node = first ? state.current->first_child() : state.current->last_child();
    while (node) {
        const int result = state.accept(node);
        if (result == kAccept) {
            state.current = node;
            return wrap(r, node);
        }
        if (result == kSkip) {
            auto child = first ? node->first_child() : node->last_child();
            if (child) {
                node = child;
                continue;
            }
        }
        while (node) {
            auto sibling = first ? node->next_sibling() : node->previous_sibling();
            if (sibling) {
                node = sibling;
                break;
            }
            auto parent = node->parent();
            if (!parent || parent == state.root || parent == state.current) return null();
            node = parent;
        }
    }
    return null();
}

JsValue traverse_siblings(Realm& r, TraversalState& state, bool next) {
    std::shared_ptr<Node> node = state.current;
    if (node == state.root) return null();
    for (;;) {
        auto sibling = next ? node->next_sibling() : node->previous_sibling();
        while (sibling) {
            node = sibling;
            const int result = state.accept(node);
            if (result == kAccept) {
                state.current = node;
                return wrap(r, node);
            }
            sibling = next ? node->first_child() : node->last_child();
            if (result == kReject || !sibling) sibling = next ? node->next_sibling() : node->previous_sibling();
        }
        node = node->parent();
        if (!node || node == state.root) return null();
        if (state.accept(node) == kAccept) return null();
    }
}

void setup_tree_walker(Iface& I) {
    I.getter("root", [](Realm& r) { return wrap(r, this_walker().root); });
    I.getter("whatToShow", [](Realm&) { return num(this_walker().what_to_show); });
    I.getter("filter", [](Realm&) { return this_walker().filter; });
    I.accessor("currentNode",
        [](Realm& r) { return wrap(r, this_walker().current); },
        [](Realm&, const JsValue& value) {
            TraversalState& state = this_walker();
            auto node = node_of(value);
            if (!node) js_throw_type_error("Failed to set the 'currentNode' property on 'TreeWalker': the value is not a Node.");
            state.current = node;
        });
    I.method("parentNode", 0, [](Realm& r, Args) {
        TraversalState& state = this_walker();
        std::shared_ptr<Node> node = state.current;
        while (node && node != state.root) {
            node = node->parent();
            if (node && state.accept(node) == kAccept) {
                state.current = node;
                return wrap(r, node);
            }
        }
        return null();
    });
    I.method("firstChild", 0, [](Realm& r, Args) { return traverse_children(r, this_walker(), true); });
    I.method("lastChild", 0, [](Realm& r, Args) { return traverse_children(r, this_walker(), false); });
    I.method("nextSibling", 0, [](Realm& r, Args) { return traverse_siblings(r, this_walker(), true); });
    I.method("previousSibling", 0, [](Realm& r, Args) { return traverse_siblings(r, this_walker(), false); });
    I.method("previousNode", 0, [](Realm& r, Args) {
        TraversalState& state = this_walker();
        std::shared_ptr<Node> node = state.current;
        while (node != state.root) {
            auto sibling = node->previous_sibling();
            while (sibling) {
                node = sibling;
                int result = state.accept(node);
                while (result != kReject && node->last_child()) {
                    node = node->last_child();
                    result = state.accept(node);
                }
                if (result == kAccept) {
                    state.current = node;
                    return wrap(r, node);
                }
                sibling = node->previous_sibling();
            }
            if (node == state.root || !node->parent()) return null();
            node = node->parent();
            if (state.accept(node) == kAccept) {
                state.current = node;
                return wrap(r, node);
            }
        }
        return null();
    });
    I.method("nextNode", 0, [](Realm& r, Args) {
        TraversalState& state = this_walker();
        std::shared_ptr<Node> node = state.current;
        int result = kAccept;
        for (;;) {
            while (result != kReject && node->first_child()) {
                node = node->first_child();
                result = state.accept(node);
                if (result == kAccept) {
                    state.current = node;
                    return wrap(r, node);
                }
            }
            std::shared_ptr<Node> temporary = node;
            std::shared_ptr<Node> sibling;
            while (temporary) {
                if (temporary == state.root) return null();
                sibling = temporary->next_sibling();
                if (sibling) break;
                temporary = temporary->parent();
            }
            if (!sibling) return null();
            node = sibling;
            result = state.accept(node);
            if (result == kAccept) {
                state.current = node;
                return wrap(r, node);
            }
        }
    });
}

// The node after `node` in tree order, inside `root`.
std::shared_ptr<Node> following_in(const std::shared_ptr<Node>& node, const std::shared_ptr<Node>& root) {
    if (auto child = node->first_child()) return child;
    for (std::shared_ptr<Node> at = node; at && at != root; at = at->parent()) {
        if (auto sibling = at->next_sibling()) return sibling;
    }
    return nullptr;
}

std::shared_ptr<Node> preceding_in(const std::shared_ptr<Node>& node, const std::shared_ptr<Node>& root) {
    if (node == root) return nullptr;
    auto sibling = node->previous_sibling();
    if (!sibling) return node->parent();
    while (auto last = sibling->last_child()) sibling = last;
    return sibling;
}

JsValue iterate(Realm& r, TraversalState& state, bool next) {
    std::shared_ptr<Node> node = state.reference;
    bool before = state.before_reference;
    for (;;) {
        if (next) {
            if (!before) {
                node = following_in(node, state.root);
                if (!node) return null();
            } else {
                before = false;
            }
        } else {
            if (before) {
                node = preceding_in(node, state.root);
                if (!node) return null();
            } else {
                before = true;
            }
        }
        if (state.accept(node) == kAccept) break;
    }
    state.reference = node;
    state.before_reference = before;
    return wrap(r, node);
}

void setup_node_iterator(Iface& I) {
    I.getter("root", [](Realm& r) { return wrap(r, this_iterator().root); });
    I.getter("referenceNode", [](Realm& r) { return wrap(r, this_iterator().reference); });
    I.getter("pointerBeforeReferenceNode", [](Realm&) { return boolean(this_iterator().before_reference); });
    I.getter("whatToShow", [](Realm&) { return num(this_iterator().what_to_show); });
    I.getter("filter", [](Realm&) { return this_iterator().filter; });
    I.method("nextNode", 0, [](Realm& r, Args) { return iterate(r, this_iterator(), true); });
    I.method("previousNode", 0, [](Realm& r, Args) { return iterate(r, this_iterator(), false); });
    I.method("detach", 0, [](Realm&, Args) {
        this_iterator();
        return undefined();
    });
}

void setup_node_filter(Iface& I) {
    static const std::pair<const char*, double> kConstants[] = {
        {"FILTER_ACCEPT", 1}, {"FILTER_REJECT", 2}, {"FILTER_SKIP", 3}, {"SHOW_ALL", 4294967295.0},
        {"SHOW_ELEMENT", 1}, {"SHOW_ATTRIBUTE", 2}, {"SHOW_TEXT", 4}, {"SHOW_CDATA_SECTION", 8},
        {"SHOW_ENTITY_REFERENCE", 16}, {"SHOW_ENTITY", 32}, {"SHOW_PROCESSING_INSTRUCTION", 64},
        {"SHOW_COMMENT", 128}, {"SHOW_DOCUMENT", 256}, {"SHOW_DOCUMENT_TYPE", 512},
        {"SHOW_DOCUMENT_FRAGMENT", 1024}, {"SHOW_NOTATION", 2048},
    };
    for (const auto& entry : kConstants) I.constant(entry.first, entry.second);
}

// ---------------------------------------------------------------------------
// Range
// ---------------------------------------------------------------------------

struct Boundary {
    std::shared_ptr<Node> node;
    std::size_t offset{0};
    // Attr objects are Nodes at the Web API boundary, but the engine stores
    // them as AttrState rather than Node. Keep the actual object here so a
    // Range can return it unchanged and treat its root as the Attr itself.
    JsValue attribute;

    Boundary() = default;
    Boundary(std::shared_ptr<Node> node_in, std::size_t offset_in, JsValue attribute_in = JsValue())
        : node(node_in), offset(offset_in), attribute(attribute_in) {}
};

std::size_t node_length(const Node& node) {
    if (is_character_data(node)) return utf16_length(character_data(node));
    if (node.is_document_type()) return 0;
    return node.children().size();
}

bool is_attribute_boundary(const Boundary& point) {
    return is_attr_object(point.attribute);
}

bool same_boundary_container(const Boundary& a, const Boundary& b) {
    if (is_attribute_boundary(a) || is_attribute_boundary(b)) {
        return is_attribute_boundary(a) && is_attribute_boundary(b) && strict_equals(a.attribute, b.attribute);
    }
    return a.node == b.node;
}

std::shared_ptr<Node> root_of(const std::shared_ptr<Node>& node) {
    std::shared_ptr<Node> at = node;
    while (auto parent = at->parent()) at = parent;
    return at;
}

bool same_boundary_root(const Boundary& a, const Boundary& b) {
    if (is_attribute_boundary(a) || is_attribute_boundary(b)) return same_boundary_container(a, b);
    return root_of(a.node) == root_of(b.node);
}

std::size_t boundary_length(const Boundary& point) {
    return is_attribute_boundary(point) ? 0 : node_length(*point.node);
}

JsValue boundary_container(Realm& realm, const Boundary& point) {
    return is_attribute_boundary(point) ? point.attribute : wrap(realm, point.node);
}

bool is_inclusive_ancestor(const Node& ancestor, const Node& node) {
    for (std::shared_ptr<Node> at = const_cast<Node&>(node).shared_from_this(); at; at = at->parent()) {
        if (at.get() == &ancestor) return true;
    }
    return false;
}

// -1 when `a` is before `b`, 0 when they are the same point, 1 when after.
// Callers only compare points after establishing that their roots agree.
int compare_points(const Boundary& a, const Boundary& b) {
    if (same_boundary_container(a, b)) return a.offset < b.offset ? -1 : (a.offset > b.offset ? 1 : 0);
    if (is_attribute_boundary(a) || is_attribute_boundary(b)) return -1;
    const int position = compare_document_position(*b.node, *a.node);       // where a is, seen from b
    if (position & 4) {
        // a follows b in tree order (or is inside it).
        return -compare_points(b, a);
    }
    if (position & 8) {
        // a contains b: which child of a holds b decides.
        std::shared_ptr<Node> child = b.node;
        while (child->parent() != a.node) child = child->parent();
        if (child->index_in(*a.node) < a.offset) return 1;
    }
    return -1;
}

// Which way a selection points: none for a caret, or the way its focus
// went. The direction lives on the Range the selection holds, because a
// Range the script edits resets it: every method that sets a range's
// boundary points itself re-reads the direction (measured against
// Chromium 158 — setStart, setEnd, the relative setters, collapse,
// selectNode, selectNodeContents, deleteContents, extractContents and
// surroundContents all leave the selection forward or none, while
// insertNode leaves the direction alone), and a range the tree moves into
// a caret has none left.
enum class SelectionDirection { none, forward, backward };

// The direction a pair of points gives: none when they are the same
// point (measured: setBaseAndExtent with equal points reads "none").
SelectionDirection direction_from(int cmp) {
    return cmp > 0 ? SelectionDirection::backward : (cmp < 0 ? SelectionDirection::forward : SelectionDirection::none);
}

// The direction of a range as its ends now stand — what every boundary
// setter re-reads after moving them.
SelectionDirection direction_of(const Boundary& start, const Boundary& end) {
    if (same_boundary_container(start, end) && start.offset == end.offset) return SelectionDirection::none;
    return compare_points(start, end) < 0 ? SelectionDirection::forward : SelectionDirection::backward;
}

// The parent a point climbs to in the document's composed tree:
// script_parent (which walks a doctype to its document) plus the hop
// from a shadow root to its host.
std::shared_ptr<Node> composed_parent(const std::shared_ptr<Node>& node) {
    if (auto parent = script_parent(*node)) return parent;
    if (node->is_document_fragment()) {
        if (auto* shadow = dynamic_cast<const ShadowRoot*>(node.get())) return shadow->host();
    }
    return nullptr;
}

// True when `node` is in the document's tree: its own tree, or a shadow
// tree hanging off a host that is (measured: Chromium takes a node
// inside an open or closed shadow tree wherever it takes a document
// node — d1, d2, d5, d6, c18 — and ignores a detached one — c1-c6,
// c9). A boundary outside it is ignored, after any offset has been
// checked (c12-c16).
bool in_document_tree(const std::shared_ptr<Node>& node, const std::shared_ptr<Node>& document) {
    std::shared_ptr<Node> at = node;
    while (at && at != document) at = composed_parent(at);
    return at == document;
}

// Where a boundary sits in the document's composed order: everything in
// a shadow tree compares as just after its host's start boundary — that
// is the order Chromium collapses a cross-tree pair onto (measured
// d7-d25c: the shadow side wins every tie).
struct ComposedBoundary {
    Boundary point;
    bool from_shadow{false};
};

ComposedBoundary composed_boundary(const Boundary& point) {
    Boundary at = point;
    bool from_shadow = false;
    for (;;) {
        std::shared_ptr<Node> root = root_of(at.node);
        auto* shadow = dynamic_cast<const ShadowRoot*>(root.get());
        if (!shadow) return {at, from_shadow};
        auto host = shadow->host();
        if (!host) return {at, from_shadow};
        at = Boundary{host, 0};
        from_shadow = true;
    }
}

// -1 when `base` comes first in composed order, 1 when `focus` does.
int composed_compare(const Boundary& base, const Boundary& focus) {
    const ComposedBoundary b = composed_boundary(base);
    const ComposedBoundary f = composed_boundary(focus);
    const int cmp = compare_points(b.point, f.point);
    if (cmp != 0) return cmp;
    // On a tie the shadow side is the later one (measured d22b, d22c).
    if (b.from_shadow == f.from_shadow) return 0;
    return b.from_shadow ? 1 : -1;
}

struct RangeState : JsExotic {
    Realm* realm{nullptr};
    Boundary start;
    Boundary end;
    // How the selection holding this range points; see SelectionDirection.
    SelectionDirection direction{SelectionDirection::none};
    void trace(Heap& heap) override {
        trace_node(heap, start.node.get());
        trace_node(heap, end.node.get());
        heap.mark_value(start.attribute);
        heap.mark_value(end.attribute);
    }
    bool collapsed() const { return same_boundary_container(start, end) && start.offset == end.offset; }
};

RangeState& this_range() {
    return this_state<RangeState>("Range");
}

// The ranges and iterators of a realm that script can still reach; see
// DomLive.hpp. Weak, so that a range lives as long as script holds it and no
// longer; what the collector has freed is cleared out as the lists grow.
struct LivePart : RealmPart {
    std::vector<std::weak_ptr<RangeState>> ranges;
    std::vector<std::weak_ptr<TraversalState>> iterators;
    std::size_t tidy_at{32};

    template <typename T> static void tidy(std::vector<std::weak_ptr<T>>& list) {
        list.erase(std::remove_if(list.begin(), list.end(), [](const std::weak_ptr<T>& entry) { return entry.expired(); }),
                   list.end());
    }
    void before_adding() {
        if (ranges.size() + iterators.size() < tidy_at) return;
        tidy(ranges);
        tidy(iterators);
        tidy_at = std::max<std::size_t>(32, (ranges.size() + iterators.size()) * 2);
    }
};

JsValue new_range(Realm& realm, const Boundary& start, const Boundary& end, const JsValue* derived = nullptr) {
    auto state = std::make_shared<RangeState>();
    state->realm = &realm;
    state->start = start;
    state->end = end;
    state->direction = direction_of(start, end);
    LivePart& live = realm.part<LivePart>();
    live.before_adding();
    live.ranges.push_back(state);
    return realm.make("Range", state, derived);
}

void set_boundary(Realm& r, RangeState& state, const Boundary& point, bool is_start) {
    if (!is_attribute_boundary(point) && point.node->is_document_type()) {
        throw_dom(r, "InvalidNodeTypeError", "The node provided is a doctype.");
    }
    const std::size_t length = boundary_length(point);
    if (point.offset > length) {
        throw_dom(r, "IndexSizeError", "The offset " + std::to_string(point.offset) + " is larger than the node's length (" +
                                       std::to_string(length) + ").");
    }
    if (is_start) {
        if (!same_boundary_root(point, state.end) || compare_points(point, state.end) > 0) state.end = point;
        state.start = point;
    } else {
        if (!same_boundary_root(point, state.start) || compare_points(point, state.start) < 0) state.start = point;
        state.end = point;
    }
    // Setting a boundary point re-reads the direction: forward while the
    // range still selects something, none once it is a caret. A script
    // edit of the Range a selection holds therefore leaves a backwards
    // selection forwards (measured a1-a16; a no-op edit counts too —
    // a12, a13).
    state.direction = direction_of(state.start, state.end);
}

void set_boundary(Realm& r, RangeState& state, const std::shared_ptr<Node>& node, std::size_t offset, bool is_start) {
    set_boundary(r, state, Boundary{node, offset}, is_start);
}

std::shared_ptr<Node> common_ancestor(const RangeState& state) {
    if (is_attribute_boundary(state.start) || is_attribute_boundary(state.end)) return nullptr;
    std::shared_ptr<Node> at = state.start.node;
    while (at && !is_inclusive_ancestor(*at, *state.end.node)) at = at->parent();
    return at;
}

JsValue common_ancestor_container(Realm& realm, const RangeState& state) {
    if (is_attribute_boundary(state.start) || is_attribute_boundary(state.end)) {
        return same_boundary_container(state.start, state.end) ? state.start.attribute : null();
    }
    return wrap(realm, common_ancestor(state));
}

std::u16string units_of(const Node& node) { return js_utf8_to_utf16(character_data(node)); }

// True when `node` lies wholly inside the range.
bool contained(const RangeState& state, const std::shared_ptr<Node>& node) {
    return compare_points({node, 0}, state.start) > 0 && compare_points({node, node_length(*node)}, state.end) < 0;
}

enum class ContentsMode { Delete, Extract, Clone };

// What deleteContents, extractContents and cloneContents share: the DOM
// standard's "extract" with the parts that differ switched by `mode`.
std::shared_ptr<Node> process_contents(Realm& r, Boundary start, Boundary end, ContentsMode mode, Boundary* collapse_to) {
    js_check_stack();
    std::shared_ptr<Document> document;
    if (is_attribute_boundary(start)) {
        if (auto owner = node_of(start.attribute.get_property("ownerDocument")); owner && owner->is_document()) {
            document = std::static_pointer_cast<Document>(owner);
        }
    } else {
        document = document_of(r, *start.node);
    }
    auto fragment = std::make_shared<Node>(NodeType::DocumentFragment);
    if (document) fragment->set_owner_document(document);
    if (is_attribute_boundary(start) || is_attribute_boundary(end)) return fragment;
    const bool keep = mode != ContentsMode::Delete;
    const bool change = mode != ContentsMode::Clone;
    if (start.node == end.node && start.offset == end.offset) return fragment;

    auto take_text = [&](const std::shared_ptr<Node>& node, std::size_t from, std::size_t to) {
        const std::u16string data = units_of(*node);
        from = std::min(from, data.size());
        to = std::min(std::max(to, from), data.size());
        if (keep) {
            auto copy = clone_node(r, *node, false, document);
            set_character_data(*copy, js_utf16_to_utf8(std::u16string_view(data).substr(from, to - from)));
            fragment->append_child(copy);
        }
        if (change) {
            std::u16string rest = data;
            rest.erase(from, to - from);
            live_note_data_replaced(*node, from, to - from, 0);
            store_character_data(*node, js_utf16_to_utf8(rest));
        }
    };

    if (start.node == end.node && is_character_data(*start.node)) {
        take_text(start.node, start.offset, end.offset);
        if (collapse_to) *collapse_to = start;
        return fragment;
    }

    // The common ancestor and its children that are partly inside.
    std::shared_ptr<Node> common = start.node;
    while (common && !is_inclusive_ancestor(*common, *end.node)) common = common->parent();
    if (!common) return fragment;
    std::shared_ptr<Node> first_partial, last_partial;
    if (!is_inclusive_ancestor(*start.node, *end.node)) {
        for (const auto& child : common->children()) {
            if (is_inclusive_ancestor(*child, *start.node)) {
                first_partial = child;
                break;
            }
        }
    }
    if (!is_inclusive_ancestor(*end.node, *start.node)) {
        for (const auto& child : common->children()) {
            if (is_inclusive_ancestor(*child, *end.node)) last_partial = child;
        }
    }
    RangeState probe;
    probe.start = start;
    probe.end = end;
    NodeVector whole;
    for (const auto& child : common->children()) {
        if (contained(probe, child)) whole.push_back(child);
    }

    // Where the range ends up once its contents are gone.
    Boundary after = start;
    if (!is_inclusive_ancestor(*start.node, *end.node)) {
        std::shared_ptr<Node> reference = start.node;
        while (reference->parent() && !is_inclusive_ancestor(*reference->parent(), *end.node)) reference = reference->parent();
        after = {reference->parent(), reference->index_in(*reference->parent()) + 1};
    }

    auto take_partial = [&](const std::shared_ptr<Node>& child, bool is_first) {
        const Boundary inner_start = is_first ? start : Boundary{child, 0};
        const Boundary inner_end = is_first ? Boundary{child, node_length(*child)} : end;
        if (is_character_data(*child)) {
            take_text(child, inner_start.offset, is_first ? node_length(*child) : inner_end.offset);
            return;
        }
        auto inner = process_contents(r, inner_start, inner_end, mode, nullptr);
        if (keep) {
            auto copy = clone_node(r, *child, false, document);
            copy->append_child(inner);
            fragment->append_child(copy);
        }
    };

    if (first_partial) take_partial(first_partial, true);
    for (const auto& child : whole) {
        if (mode == ContentsMode::Clone) fragment->append_child(clone_node(r, *child, true, document));
        else if (mode == ContentsMode::Extract) fragment->append_child(child);
        else if (auto parent = child->parent()) parent->remove_child(child);
    }
    if (last_partial) take_partial(last_partial, false);
    if (collapse_to) *collapse_to = after;
    return fragment;
}

std::string range_text(const RangeState& state) {
    if (is_attribute_boundary(state.start) || is_attribute_boundary(state.end) || state.collapsed()) return std::string();
    if (state.start.node == state.end.node && state.start.node->is_text()) {
        const std::u16string data = units_of(*state.start.node);
        const std::size_t from = std::min(state.start.offset, data.size());
        const std::size_t to = std::min(std::max(state.end.offset, from), data.size());
        return js_utf16_to_utf8(std::u16string_view(data).substr(from, to - from));
    }
    std::string out;
    if (state.start.node->is_text()) {
        const std::u16string data = units_of(*state.start.node);
        out += js_utf16_to_utf8(std::u16string_view(data).substr(std::min(state.start.offset, data.size())));
    }
    auto common = common_ancestor(state);
    if (common) {
        for_each_descendant(*common, [&](Node& node) {
            if (node.is_text() && &node != state.start.node.get() && &node != state.end.node.get() &&
                contained(state, node.shared_from_this())) {
                out += character_data(node);
            }
            return true;
        });
    }
    if (state.end.node->is_text()) {
        const std::u16string data = units_of(*state.end.node);
        out += js_utf16_to_utf8(std::u16string_view(data).substr(0, std::min(state.end.offset, data.size())));
    }
    return out;
}

std::shared_ptr<Node> range_node_argument(Args args, std::size_t index, const char* what) {
    return node_argument(args, index, what).shared_from_this();
}

Boundary range_boundary_argument(Args args, std::size_t index, const char* what) {
    if (is_attr_object(args[index])) return {nullptr, 0, args[index]};
    return {range_node_argument(args, index, what), 0};
}

JsValue construct_range(Realm& realm, const InterfaceDef&, Args, const JsValue* derived) {
    std::shared_ptr<Node> document = realm.document;
    if (!document) document = make_document(realm, false, nullptr);
    return new_range(realm, {document, 0}, {document, 0}, derived);
}

// A point a script names must exist: comparePoint() and isPointInRange().
void check_point(Realm& r, const Boundary& point) {
    if (!is_attribute_boundary(point) && point.node->is_document_type()) {
        throw_dom(r, "InvalidNodeTypeError", "The node provided is a doctype.");
    }
    const std::size_t length = boundary_length(point);
    if (point.offset > length) {
        throw_dom(r, "IndexSizeError", "The offset " + std::to_string(point.offset) + " is larger than the node's length (" +
                                       std::to_string(length) + ").");
    }
}

// Range.insertNode(): `node` goes in at the start of the range. A range that
// starts inside text splits the text there.
void insert_into_range(Realm& r, RangeState& state, const std::shared_ptr<Node>& node) {
    if (is_attribute_boundary(state.start)) {
        throw_dom(r, "HierarchyRequestError", "The node cannot be inserted at the start of this range.");
    }
    const std::shared_ptr<Node> start = state.start.node;
    if (start->is_comment() || (start->is_text() && !start->parent()) || start == node) {
        throw_dom(r, "HierarchyRequestError", "The node cannot be inserted at the start of this range.");
    }
    std::shared_ptr<Node> reference;
    if (start->is_text()) reference = start;
    else if (state.start.offset < start->children().size()) reference = start->children()[state.start.offset];
    const std::shared_ptr<Node> parent = reference ? reference->parent() : start;
    ensure_pre_insert_validity(r, *parent, *node, reference.get());
    if (start->is_text()) reference = split_text_node(r, *start, state.start.offset);
    if (node == reference) reference = reference->next_sibling();
    if (node->parent()) remove_node(r, *node);
    std::size_t offset = reference ? reference->index_in(*parent) : node_length(*parent);
    offset += node->is_document_fragment() ? node_length(*node) : 1;
    pre_insert(r, *parent, node, reference.get());
    if (state.collapsed()) state.end = {parent, offset};
}

// The range's geometry lives with the paragraph machinery it measures (the
// `sel_modify` namespace below, which owns `Ctx`): declared here so the two
// methods above can be Range's own.
namespace sel_modify {
JsValue range_bounding_client_rect(Realm& realm, const RangeState& state);
JsValue range_client_rect_list(Realm& realm, const RangeState& state);
}  // namespace sel_modify

void setup_range(Iface& I) {
    I.constant("START_TO_START", 0);
    I.constant("START_TO_END", 1);
    I.constant("END_TO_END", 2);
    I.constant("END_TO_START", 3);
    I.getter("startContainer", [](Realm& r) { return boundary_container(r, this_range().start); });
    I.getter("startOffset", [](Realm&) { return num(static_cast<double>(this_range().start.offset)); });
    I.getter("endContainer", [](Realm& r) { return boundary_container(r, this_range().end); });
    I.getter("endOffset", [](Realm&) { return num(static_cast<double>(this_range().end.offset)); });
    I.getter("collapsed", [](Realm&) { return boolean(this_range().collapsed()); });
    I.getter("commonAncestorContainer", [](Realm& r) { return common_ancestor_container(r, this_range()); });
    I.method("setStart", 2, [](Realm& r, Args args) {
        require_args(args, 2, "Range.setStart");
        Boundary point = range_boundary_argument(args, 0, "Range.setStart");
        point.offset = to_ulong(args[1]);
        set_boundary(r, this_range(), point, true);
        return undefined();
    });
    I.method("setEnd", 2, [](Realm& r, Args args) {
        require_args(args, 2, "Range.setEnd");
        Boundary point = range_boundary_argument(args, 0, "Range.setEnd");
        point.offset = to_ulong(args[1]);
        set_boundary(r, this_range(), point, false);
        return undefined();
    });
    auto relative = [](Iface& iface, const char* name, bool is_start, bool after) {
        iface.method(name, 1, [name, is_start, after](Realm& r, Args args) {
            require_args(args, 1, name);
            const Boundary point = range_boundary_argument(args, 0, name);
            if (is_attribute_boundary(point)) throw_dom(r, "InvalidNodeTypeError", "The node provided has no parent.");
            auto parent = point.node->parent();
            if (!parent) throw_dom(r, "InvalidNodeTypeError", "The node provided has no parent.");
            set_boundary(r, this_range(), parent, point.node->index_in(*parent) + (after ? 1 : 0), is_start);
            return undefined();
        });
    };
    relative(I, "setStartBefore", true, false);
    relative(I, "setStartAfter", true, true);
    relative(I, "setEndBefore", false, false);
    relative(I, "setEndAfter", false, true);
    I.method("collapse", 0, [](Realm&, Args args) {
        RangeState& state = this_range();
        if (to_bool(js_arg(args, 0))) state.end = state.start;
        else state.start = state.end;
        // A caret has no direction (measured a20).
        state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("selectNode", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Range.selectNode");
        RangeState& state = this_range();
        const Boundary point = range_boundary_argument(args, 0, "Range.selectNode");
        if (is_attribute_boundary(point)) throw_dom(r, "InvalidNodeTypeError", "The node provided has no parent.");
        auto node = point.node;
        auto parent = node->parent();
        if (!parent) throw_dom(r, "InvalidNodeTypeError", "The node provided has no parent.");
        const std::size_t index = node->index_in(*parent);
        state.start = {parent, index};
        state.end = {parent, index + 1};
        // Selecting a node re-reads the direction: forwards (measured a14).
        state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("selectNodeContents", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Range.selectNodeContents");
        RangeState& state = this_range();
        Boundary point = range_boundary_argument(args, 0, "Range.selectNodeContents");
        if (!is_attribute_boundary(point) && point.node->is_document_type()) {
            throw_dom(r, "InvalidNodeTypeError", "The node provided is a doctype.");
        }
        point.offset = 0;
        state.start = point;
        point.offset = boundary_length(point);
        state.end = point;
        // Selecting contents re-reads the direction: forwards (measured a15).
        state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("compareBoundaryPoints", 2, [](Realm& r, Args args) {
        require_args(args, 2, "Range.compareBoundaryPoints");
        RangeState& state = this_range();
        const uint32_t how = to_ulong(args[0]);
        RangeState* other = state_of<RangeState>(args[1]);
        if (!other) js_throw_type_error("Failed to execute 'compareBoundaryPoints' on 'Range': parameter 2 is not of type 'Range'.");
        if (how > 3) throw_dom(r, "NotSupportedError", "The comparison method provided must be one of the four constants.");
        if (!same_boundary_root(state.start, other->start)) {
            throw_dom(r, "WrongDocumentError", "The two ranges are in different trees.");
        }
        const Boundary& mine = (how == 0 || how == 3) ? state.start : state.end;
        const Boundary& theirs = (how == 0 || how == 1) ? other->start : other->end;
        return num(compare_points(mine, theirs));
    });
    I.method("comparePoint", 2, [](Realm& r, Args args) {
        require_args(args, 2, "Range.comparePoint");
        RangeState& state = this_range();
        Boundary point = range_boundary_argument(args, 0, "Range.comparePoint");
        if (!same_boundary_root(point, state.start)) throw_dom(r, "WrongDocumentError", "The node is in a different tree.");
        point.offset = to_ulong(args[1]);
        check_point(r, point);
        if (compare_points(point, state.start) < 0) return num(-1);
        if (compare_points(point, state.end) > 0) return num(1);
        return num(0);
    });
    I.method("isPointInRange", 2, [](Realm& r, Args args) {
        require_args(args, 2, "Range.isPointInRange");
        RangeState& state = this_range();
        Boundary point = range_boundary_argument(args, 0, "Range.isPointInRange");
        if (!same_boundary_root(point, state.start)) return boolean(false);
        point.offset = to_ulong(args[1]);
        check_point(r, point);
        return boolean(compare_points(point, state.start) >= 0 && compare_points(point, state.end) <= 0);
    });
    I.method("intersectsNode", 1, [](Realm&, Args args) {
        require_args(args, 1, "Range.intersectsNode");
        RangeState& state = this_range();
        const Boundary point = range_boundary_argument(args, 0, "Range.intersectsNode");
        if (!same_boundary_root(point, state.start)) return boolean(false);
        if (is_attribute_boundary(point)) return boolean(true);
        auto parent = point.node->parent();
        if (!parent) return boolean(true);
        const std::size_t index = point.node->index_in(*parent);
        return boolean(compare_points({parent, index}, state.end) < 0 && compare_points({parent, index + 1}, state.start) > 0);
    });
    I.method("cloneRange", 0, [](Realm& r, Args) {
        RangeState& state = this_range();
        return new_range(r, state.start, state.end);
    });
    I.method("detach", 0, [](Realm&, Args) {
        this_range();
        return undefined();
    });
    I.method("toString", 0, [](Realm&, Args) { return str(range_text(this_range())); });
    I.method("deleteContents", 0, [](Realm& r, Args) {
        RangeState& state = this_range();
        Boundary after = state.start;
        process_contents(r, state.start, state.end, ContentsMode::Delete, &after);
        state.start = state.end = after;
        // What the range holds is gone: a caret, no direction (measured a18).
        state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("extractContents", 0, [](Realm& r, Args) {
        RangeState& state = this_range();
        Boundary after = state.start;
        auto fragment = process_contents(r, state.start, state.end, ContentsMode::Extract, &after);
        state.start = state.end = after;
        // Extracted: a caret, no direction (measured a19).
        state.direction = direction_of(state.start, state.end);
        return wrap(r, fragment);
    });
    I.method("cloneContents", 0, [](Realm& r, Args) {
        RangeState& state = this_range();
        return wrap(r, process_contents(r, state.start, state.end, ContentsMode::Clone, nullptr));
    });
    I.method("insertNode", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Range.insertNode");
        RangeState& state = this_range();
        // Inserting moves the range's points as a side effect: on a range
        // that already selects something the direction stays what it was
        // — a backwards selection stays backwards (measured a17, a30) —
        // but a caret that gains the inserted node becomes a selection of
        // one character and reads forwards, like the browser's (measured
        // a29, the line this phase was sent back for).
        const bool was_collapsed = state.collapsed();
        insert_into_range(r, state, range_node_argument(args, 0, "Range.insertNode"));
        if (was_collapsed) state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("surroundContents", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Range.surroundContents");
        RangeState& state = this_range();
        auto parent = range_node_argument(args, 0, "Range.surroundContents");
        if (is_attribute_boundary(state.start) || is_attribute_boundary(state.end)) {
            throw_dom(r, "HierarchyRequestError", "The node cannot be inserted at the start of this range.");
        }
        // A node the range cuts through cannot be moved into the new parent
        // in one piece, unless it is text, which is split.
        const Boundary start = state.start, end = state.end;
        std::shared_ptr<Node> common = start.node;
        while (common && !is_inclusive_ancestor(*common, *end.node)) common = common->parent();
        for (const Boundary* side : {&start, &end}) {
            for (std::shared_ptr<Node> at = side->node; at && at != common; at = at->parent()) {
                if (!at->is_text()) throw_dom(r, "InvalidStateError", "The Range has partially selected a non-Text node.");
            }
        }
        if (parent->is_document() || parent->is_document_type() || parent->is_document_fragment()) {
            throw_dom(r, "InvalidNodeTypeError", "The node provided cannot be the parent of what a range holds.");
        }
        Boundary after = start;
        auto fragment = process_contents(r, start, end, ContentsMode::Extract, &after);
        state.start = state.end = after;
        replace_all_children(r, *parent, {});
        insert_into_range(r, state, parent);
        pre_insert(r, *parent, fragment, nullptr);
        if (auto holder = parent->parent()) {
            const std::size_t index = parent->index_in(*holder);
            state.start = {holder, index};
            state.end = {holder, index + 1};
        }
        // Surrounding sets the range around what it wrapped: forwards
        // (measured a21).
        state.direction = direction_of(state.start, state.end);
        return undefined();
    });
    I.method("createContextualFragment", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Range.createContextualFragment");
        RangeState& state = this_range();
        std::shared_ptr<Node> node = state.start.node;
        std::shared_ptr<Element> context;
        if (node && node->is_element()) context = std::static_pointer_cast<Element>(node);
        else if (node && node->parent() && node->parent()->is_element()) {
            context = std::static_pointer_cast<Element>(node->parent());
        }
        if (!context || (!context->is_foreign() && context->tag_name() == "html")) {
            context = std::make_shared<Element>("body");
            std::shared_ptr<Document> document;
            if (node) {
                document = document_of(r, *node);
            } else if (is_attribute_boundary(state.start)) {
                if (auto owner = node_of(state.start.attribute.get_property("ownerDocument")); owner && owner->is_document()) {
                    document = std::static_pointer_cast<Document>(owner);
                }
            }
            if (document) context->set_owner_document(document);
        }
        auto fragment = parse_fragment(r, *context, to_str(args[0]));
        if (fragment && !in_html_document(*context)) {
            auto is_strippable_html_shell = [](const Node& candidate) -> bool {
                if (!candidate.is_element()) return false;
                const auto& el = static_cast<const Element&>(candidate);
                if (el.element_namespace() != ElementNamespace::HTML) return false;
                const std::string& tag = el.tag_name();
                return tag == "html" || tag == "head" || tag == "body";
            };
            bool stripped = true;
            while (stripped) {
                stripped = false;
                const auto children_snapshot = fragment->children();
                for (const auto& ch : children_snapshot) {
                    if (!is_strippable_html_shell(*ch)) continue;
                    stripped = true;
                    for (const auto& grandchild : ch->take_children()) {
                        fragment->insert_before(grandchild, ch);
                    }
                    fragment->remove_child(ch);
                }
            }
        }
        if (fragment) {
            for_each_descendant(*fragment, [&](Node& descendant) {
                if (descendant.is_element()) {
                    const auto& el = static_cast<const Element&>(descendant);
                    if (el.element_namespace() == ElementNamespace::HTML && el.tag_name() == "script") {
                        set_slot(wrap(r, descendant.shared_from_this()), "runnable", boolean(true));
                    }
                }
                return true;
            });
        }
        return wrap(r, fragment);
    });
    I.method("getBoundingClientRect", 0, [](Realm& r, Args) {
        return sel_modify::range_bounding_client_rect(r, this_range());
    });
    I.method("getClientRects", 0, [](Realm& r, Args) {
        return sel_modify::range_client_rect_list(r, this_range());
    });
}

// ---------------------------------------------------------------------------
// Selection
// ---------------------------------------------------------------------------

struct SelectionState : JsExotic {
    /// The one range of the selection, or undefined.
    JsValue range;
    // Selection order is separate from the Range's document order, and it
    // lives with the Range: the live Range remains the source of its ends
    // and of the direction they are read in, so a Range the script edits
    // resets the direction the way Chromium's does (measured a1-a16).
    void trace(Heap& heap) override { heap.mark_value(range); }
    RangeState* state() { return state_of<RangeState>(range); }
    const Boundary& anchor(const RangeState& range_state) const {
        return range_state.direction == SelectionDirection::backward ? range_state.end : range_state.start;
    }
    const Boundary& focus(const RangeState& range_state) const {
        return range_state.direction == SelectionDirection::backward ? range_state.start : range_state.end;
    }
};

SelectionState& this_selection() {
    return this_state<SelectionState>("Selection");
}

// ---------------------------------------------------------------------------
// Selection.prototype.modify — movement and extension (phase 1064)
// ---------------------------------------------------------------------------
// Chromium 158's modify(type, direction, granularity) never throws: each
// argument is read through ToString and ASCIILowercase (so undefined is
// the invalid string "undefined" and 'Move'/'Character' are valid), and
// anything outside the three enums, a direction of "none", an empty
// selection, or the always-no-op granularities heading and wordboundary
// leave the selection untouched. The movement rules below are the ones
// measured against Chromium 158 in docs/findings/1064 — visible text is
// each text node with its block-edge whitespace trimmed, character steps
// walk grapheme clusters over that stream (crossing blocks onto the next
// block's (element, 0) going forward and the previous text's end going
// backward), word and sentence work per paragraph segment (split at <br>),
// and line/paragraph land the focus's pixel caret column on the target
// line's nearest grapheme boundary. Chromium caches the caret x across a
// line modify (measured: a stale column maps one boundary off); this
// engine always recomputes it fresh, so sequences that lean on the stale
// cache are documented, not copied.
namespace sel_modify {

inline bool collapsible_space(char16_t c) {
    return c == u' ' || c == u'\t' || c == u'\n' || c == u'\r' || c == u'\f';
}

// UAX #29 grapheme cluster boundaries over one text node's UTF-16 units,
// on the terminal renderer's tables (they were generated against ICU via
// Intl.Segmenter, so they carry Extend, emoji modifiers, ZWJ sequences and
// regional-indicator pairing).
inline void grapheme_bounds(const std::u16string& s, std::vector<std::size_t>& out) {
    out.clear();
    out.push_back(0);
    if (s.empty()) return;
    auto cp_at = [&](std::size_t i) -> uint32_t {
        const char16_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            return 0x10000u + (static_cast<uint32_t>(c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
        }
        return c;
    };
    std::size_t i = 0;
    while (i < s.size()) {
        uint32_t cp = cp_at(i);
        std::size_t j = i + (cp > 0xFFFF ? 2 : 1);
        // State the extension rules need for the cluster being built.
        bool cluster_pict_zwj = false;   // cluster ends ...ExtPict Extend* ZWJ
        bool cluster_single_ri = false;  // cluster is exactly one regional indicator
        bool cluster_has_pict = false;   // cluster contains an Extended_Pictographic
        bool cluster_only_extends_since_pict = true;
        if (terminal_zwj_follows(cp)) {
            cluster_has_pict = true;
            cluster_single_ri = false;
        } else if (terminal_is_regional_indicator(cp)) {
            cluster_single_ri = true;
        }
        for (;;) {
            if (j >= s.size()) break;
            const uint32_t next = cp_at(j);
            const std::size_t m = next > 0xFFFF ? 2 : 1;
            bool brk = true;
            const bool cp_ctrl = terminal_gcb_control(cp) || cp == 0x000D || cp == 0x000A;
            const bool next_ctrl = terminal_gcb_control(next) || next == 0x000D || next == 0x000A;
            if (cp == 0x000D && next == 0x000A) {
                brk = false;                                     // GB3
            } else if (cp_ctrl || next_ctrl) {
                brk = true;                                      // GB4/GB5
            } else if (terminal_gcb_extend(next)) {
                brk = false;                                     // GB9 (ZWJ included)
            } else if (terminal_gcb_prepend(cp)) {
                brk = false;                                     // GB9b
            } else {
                const int c1 = terminal_hangul_class(cp);
                const int c2 = terminal_hangul_class(next);
                if (c1 == 1 && (c2 == 1 || c2 == 2 || c2 == 3)) brk = false;            // GB6
                else if ((c1 == 2 || c1 == 3) && (c2 == 2 || c2 == 3)) brk = false;     // GB7
                else if (c1 == 3 && c2 == 3) brk = false;                               // GB7 (T × T)
                else if (cluster_pict_zwj && terminal_zwj_follows(next)) brk = false;   // GB11
                else if (cluster_single_ri && terminal_is_regional_indicator(next)) brk = false; // GB12/GB13
                else brk = true;                                                        // GB999
            }
            if (brk) break;
            if (terminal_zwj_follows(next)) {
                cluster_has_pict = true;
                cluster_only_extends_since_pict = true;
                cluster_single_ri = false;
            } else if (terminal_gcb_extend(next)) {
                cluster_single_ri = false;
                // Extend keeps the pict-zwj window open.
            } else {
                cluster_single_ri = terminal_is_regional_indicator(next) && !cluster_single_ri;
                cluster_has_pict = false;
                cluster_only_extends_since_pict = false;
            }
            cluster_pict_zwj = cluster_has_pict && cluster_only_extends_since_pict && (next == 0x200D || cp == 0x200D);
            if (next == 0x200D && cluster_has_pict) cluster_pict_zwj = true;
            cp = next;
            j += m;
        }
        if (j == i) j = i + (cp > 0xFFFF ? 2 : 1); // never stall
        out.push_back(j);
        i = j;
    }
}

// Walk `cursor` through the node's units so that `frag` matches at it,
// skipping collapsible whitespace layout dropped (a trimmed line-edge
// space, one eaten by collapsing, the gap a wrap leaves behind). This is
// what keeps a node's per-line ranges on the node's real offsets: the
// fragment texts alone would drift by every dropped space.
inline bool match_frag(const std::u16string& units, const std::u16string& frag,
                       std::size_t& cursor, std::size_t& start_out) {
    std::size_t u = cursor;
    std::size_t f = 0;
    std::size_t start = cursor;
    bool begun = false;
    while (f < frag.size()) {
        if (u < units.size() && units[u] == frag[f]) {
            if (!begun) {
                start = u;
                begun = true;
            }
            ++u;
            ++f;
            continue;
        }
        if (u < units.size() && collapsible_space(units[u])) {
            ++u;
            continue;
        }
        return false;
    }
    cursor = u;
    start_out = start;
    return true;
}

// The UTF-16 offset of the first `codepoints` code points of `units`.
inline std::size_t utf16_offset(const std::u16string& units, std::size_t codepoints) {
    std::size_t u = 0;
    std::size_t cp = 0;
    while (u < units.size() && cp < codepoints) {
        if (units[u] >= 0xD800 && units[u] <= 0xDBFF && u + 1 < units.size() &&
            units[u + 1] >= 0xDC00 && units[u + 1] <= 0xDFFF) {
            u += 2;
        } else {
            u += 1;
        }
        ++cp;
    }
    return u;
}

// The paragraph-level facts a modify call needs: layout lines in document
// order, every rendered text node with its visible extent, and the
// segments (lines grouped per block, split at <br>) that word, sentence
// and paragraph move over.
struct Ctx {
    Realm& realm;
    std::shared_ptr<Document> doc;
    std::shared_ptr<LayoutBox> root;
    bool ok{false};
    // The elements whose layout box is an inline box, so a rect walk can tell
    // a styled inline from a block without re-resolving styles.
    std::unordered_set<const Node*> inline_nodes;

    struct Piece {           // one text node's slice on one line
        std::size_t text_index{0};
        std::size_t begin{0};  // node offsets [begin, end)
        std::size_t end{0};
        // The visual fragment index a bidi-rewritten line's piece came from,
        // so caret_x and line_points can find the piece's own slice even when
        // one source fragment split into several level runs; the sentinel for
        // a piece matched the plain (visual == logical) way.
        std::size_t visual_fragment{static_cast<std::size_t>(-1)};
    };
    struct LineRef {
        LayoutBox* block{nullptr};
        LineBox* line{nullptr};
        std::vector<Piece> pieces;
    };
    struct TextInfo {
        std::u16string units;
        std::vector<std::size_t> bounds;  // grapheme boundaries
        std::size_t vis0{0};
        std::size_t vis1{0};
        LayoutBox* block{nullptr};
        std::vector<std::size_t> line_ids;   // lines it appears on, in order
    };

    std::vector<std::shared_ptr<Node>> texts;      // document order, rendered only
    std::unordered_map<const Node*, std::size_t> text_pos;
    std::unordered_map<const Node*, TextInfo> info;
    std::vector<LineRef> lines;
    std::vector<std::vector<std::size_t>> segments;  // groups of line ids
    bool has_pre_element{false};
    bool author_sets_white_space{false};

    explicit Ctx(Realm& r, const std::shared_ptr<Node>& focus_node) : realm(r) {
        if (!focus_node) return;
        doc = document_of(r, *focus_node);
        if (!doc) return;
        // The whole document, not document.body: TestPage's body is the
        // wrapper its own page loaded, and the content a suite parses in
        // hangs beside it. Chromium's modify is document-wide anyway.
        const auto html = doc->document_element();
        if (!html) return;
        collect_texts(*html);
        if (texts.empty()) return;
        const float vw = doc->viewport_width();
        const float vh = doc->viewport_height();
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, &doc->stylesheet_cache(), vw, vh);
        if (has_pre_element) {
            // The UA sheet gives <pre>, <xmp>, <plaintext> and <listing>
            // monospace without white-space: pre (DomStyleBindings supplies
            // "pre" on getComputedStyle alone). Use tag selectors (by_tag)
            // unless a <style> sheet mentions white-space, where zero-
            // specificity :where(...) yields to any author tag rule.
            static const StyleSheet pre_tag_sheet =
                CssParser::parse("pre, xmp, plaintext, listing { white-space: pre; }");
            static const StyleSheet pre_where_sheet =
                CssParser::parse(":where(pre, xmp, plaintext, listing) { white-space: pre; }");
            resolver.add_stylesheet(author_sets_white_space ? pre_where_sheet : pre_tag_sheet);
        }
        root = LayoutTree::build(doc, resolver, vw, vh);
        std::function<void(const LayoutBox&)> note_inline = [&](const LayoutBox& b) {
            if (b.box_type == BoxType::InlineNode && b.node) inline_nodes.insert(b.node.get());
            for (const auto& child : b.children) {
                if (child) note_inline(*child);
            }
        };
        if (root) note_inline(*root);
        if (!root) return;
        build_lines(*root);
        if (lines.empty()) return;
        build_text_info();
        build_segments();
        ok = true;
    }

  private:
    void scan_styles(const Node& at) {
        for (const auto& child : at.children()) {
            if (!child->is_element()) continue;
            const auto& el = static_cast<const Element&>(*child);
            if (el.tag_name() == "style") {
                std::string css = el.text_content();
                for (char& c : css) {
                    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                }
                if (css.find("white-space") != std::string::npos) {
                    author_sets_white_space = true;
                }
            } else {
                scan_styles(*child);
            }
        }
    }

    void collect_texts(const Node& at) {
        for (const auto& child : at.children()) {
            if (child->is_element()) {
                const auto& el = static_cast<const Element&>(*child);
                const std::string& tag = el.tag_name();
                if (tag == "head") {
                    scan_styles(*child);
                    continue;
                }
                if (tag == "style") {
                    std::string css = el.text_content();
                    for (char& c : css) {
                        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                    }
                    if (css.find("white-space") != std::string::npos) {
                        author_sets_white_space = true;
                    }
                    continue;
                }
                if (tag == "script" || tag == "template" || tag == "noscript") {
                    continue;
                }
                if (el.element_namespace() == ElementNamespace::HTML &&
                    (tag == "pre" || tag == "xmp" || tag == "plaintext" || tag == "listing")) {
                    has_pre_element = true;
                }
            }
            if (child->is_text()) {
                text_pos.emplace(child.get(), texts.size());
                texts.push_back(child);
            } else {
                collect_texts(*child);
            }
        }
    }

    void build_lines(LayoutBox& at) {
        if (!at.line_boxes.empty()) {
            for (LineBox& line : at.line_boxes) {
                lines.push_back(LineRef{&at, &line, {}});
            }
        }
        for (auto& child : at.children) {
            if (child) build_lines(*child);
        }
    }

    // Where each text sits: its block (the first line that shows it) and
    // its grapheme bounds. Visibility trims block-edge collapsible space,
    // matching CSS's line-edge trimming (measured: the visible stream never
    // contains the leading space of " cd" or the trailing spaces of "ab  ").
    void build_text_info() {
        std::unordered_map<const Node*, std::size_t> consumed;
        for (std::size_t line_id = 0; line_id < lines.size(); ++line_id) {
            LineRef& ref = lines[line_id];
            const bool bidi_line = !ref.line->sources.empty();
            for (const InlineFragment& frag : ref.line->fragments) {
                if (bidi_line) continue;  // matched through its source below
                if (!frag.box || !frag.box->node || !frag.box->node->is_text()) continue;
                const Node* node = frag.box->node.get();
                auto found = text_pos.find(node);
                if (found == text_pos.end()) continue;
                TextInfo& ti = info[node];
                if (ti.units.empty()) {
                    ti.units = units_of(*node);
                    grapheme_bounds(ti.units, ti.bounds);
                    ti.vis1 = ti.units.size();
                    ti.block = ref.block;
                }
                if (!ref.block) ref.block = ti.block;
                std::size_t& cursor = consumed[node];
                std::size_t begin = cursor;
                const std::u16string frag_units = js_utf8_to_utf16(frag.text);
                if (!match_frag(ti.units, frag_units, cursor, begin)) continue;
                if (cursor <= begin) continue;
                ref.pieces.push_back(Piece{found->second, begin, cursor});
            }
            // A line apply_bidi_to_line rewrote: its fragments are in visual
            // order and an odd-level piece's text is written backwards, so
            // the match runs on each piece's source fragment instead. The
            // groups go up in the source's index order — the node's own
            // order — and a fragment split into several runs is matched once
            // for all of its pieces.
            std::unordered_map<std::size_t, std::vector<std::size_t>> groups;
            std::vector<std::size_t> group_keys;
            for (std::size_t fi = 0; fi < ref.line->fragments.size() && fi < ref.line->sources.size(); ++fi) {
                const InlineFragment& frag = ref.line->fragments[fi];
                if (!frag.box || !frag.box->node || !frag.box->node->is_text()) continue;
                if (text_pos.find(frag.box->node.get()) == text_pos.end()) continue;
                const std::size_t key = ref.line->sources[fi].source_fragment;
                if (groups.find(key) == groups.end()) group_keys.push_back(key);
                groups[key].push_back(fi);
            }
            std::sort(group_keys.begin(), group_keys.end());
            for (const std::size_t key : group_keys) {
                const std::vector<std::size_t>& indexes = groups[key];
                const InlineFragment& head = ref.line->fragments[indexes.front()];
                const FragmentSource& head_src = ref.line->sources[indexes.front()];
                const Node* node = head.box->node.get();
                auto found = text_pos.find(node);
                TextInfo& ti = info[node];
                if (ti.units.empty()) {
                    ti.units = units_of(*node);
                    grapheme_bounds(ti.units, ti.bounds);
                    ti.vis1 = ti.units.size();
                    ti.block = ref.block;
                }
                if (!ref.block) ref.block = ti.block;
                std::size_t& cursor = consumed[node];
                std::size_t begin = cursor;
                const std::u16string src_units = js_utf8_to_utf16(head_src.text);
                if (!match_frag(ti.units, src_units, cursor, begin)) continue;
                if (cursor <= begin) continue;
                // Pieces of one source, in the source's own order: the last
                // one pushed is the logically last, which line_ends_with_br
                // reads as the line's end.
                std::vector<std::size_t> ordered = indexes;
                std::sort(ordered.begin(), ordered.end(), [&](std::size_t a, std::size_t b) {
                    const FragmentSource& sa = ref.line->sources[a];
                    const FragmentSource& sb = ref.line->sources[b];
                    if (sa.logical_first != sb.logical_first) return sa.logical_first < sb.logical_first;
                    return sa.logical_last < sb.logical_last;
                });
                for (const std::size_t fi : ordered) {
                    const FragmentSource& src = ref.line->sources[fi];
                    const std::size_t u_first = head.is_text ? utf16_offset(src_units, src.logical_first) : 0;
                    const std::size_t u_last = head.is_text ? utf16_offset(src_units, src.logical_last) : src_units.size();
                    if (u_last <= u_first) continue;
                    ref.pieces.push_back(Piece{found->second, begin + u_first, begin + u_last, fi});
                }
            }
        }
        // Trim block-edge whitespace: the block's first text loses its
        // leading run, its last text its trailing run.
        std::unordered_map<LayoutBox*, std::pair<std::size_t, std::size_t>> edges;
        for (std::size_t i = 0; i < texts.size(); ++i) {
            TextInfo* ti = nullptr;
            auto it = info.find(texts[i].get());
            if (it == info.end()) continue;
            ti = &it->second;
            if (!ti->block) continue;
            auto slot = edges.find(ti->block);
            if (slot == edges.end()) edges.emplace(ti->block, std::make_pair(i, i));
            else slot->second.second = i;
        }
        for (const auto& entry : edges) {
            const std::size_t first = entry.second.first;
            const std::size_t last = entry.second.second;
            TextInfo& ti_first = info[texts[first].get()];
            while (ti_first.vis0 < ti_first.vis1 && collapsible_space(ti_first.units[ti_first.vis0])) ++ti_first.vis0;
            TextInfo& ti_last = info[texts[last].get()];
            while (ti_last.vis1 > ti_last.vis0 && collapsible_space(ti_last.units[ti_last.vis1 - 1])) --ti_last.vis1;
        }
        // Clip the ranges to the visible extent and record which lines
        // each text appears on; pieces outside it (the trimmed edge
        // spaces) are dropped with it.
        for (std::size_t line_id = 0; line_id < lines.size(); ++line_id) {
            std::vector<Piece> kept;
            for (Piece& piece : lines[line_id].pieces) {
                const Node* raw_node = texts[piece.text_index].get();
                TextInfo& ti = info[raw_node];
                const std::size_t begin = std::max(piece.begin, ti.vis0);
                const std::size_t end = std::min(piece.end, ti.vis1);
                if (end <= begin) continue;
                piece.begin = begin;
                piece.end = end;
                kept.push_back(piece);
                if (ti.line_ids.empty() || ti.line_ids.back() != line_id) ti.line_ids.push_back(line_id);
            }
            lines[line_id].pieces = std::move(kept);
        }
    }

    // Lines grouped per block, split after a line that ends in <br> or a
    // preserved newline — paragraph's segments, and the runs word/sentence
    // break on.
    void build_segments() {
        std::vector<std::size_t> current;
        LayoutBox* current_block = nullptr;
        auto flush = [&]() {
            if (!current.empty()) segments.push_back(std::move(current));
            current.clear();
        };
        for (std::size_t line_id = 0; line_id < lines.size(); ++line_id) {
            LineRef& ref = lines[line_id];
            if (ref.pieces.empty()) {
                flush();
                continue;
            }
            if (current_block && ref.block != current_block) flush();
            current_block = ref.block;
            current.push_back(line_id);
            if (line_ends_with_br(ref) || line_ends_with_newline(ref)) flush();
        }
        flush();
    }

    bool line_ends_with_newline(const LineRef& ref) const {
        if (ref.pieces.empty()) return false;
        const Piece& last = ref.pieces.back();
        const Node* raw_node = texts[last.text_index].get();
        auto it = info.find(raw_node);
        if (it == info.end()) return false;
        const TextInfo& ti = it->second;
        const SharedComputedStyle& st = style_for(ref, last);
        const bool preserves_nl =
            (st && st->preserves_newlines()) ||
            (ref.block && ref.block->style && ref.block->style->preserves_newlines());
        if (!preserves_nl) return false;
        return last.end < ti.units.size() &&
               (ti.units[last.end] == u'\n' || ti.units[last.end] == u'\r');
    }

    bool line_ends_with_br(const LineRef& ref) {
        if (ref.pieces.empty()) return false;
        const Piece& last = ref.pieces.back();
        const std::shared_ptr<Node>& node = texts[last.text_index];
        if (last.end < units_of(*node).size()) return false;  // wrapped, not <br>
        std::shared_ptr<Node> at = node;
        while (at && at->parent()) {
            const std::shared_ptr<Node>& parent = at->parent();
            const std::size_t index = at->index_in(*parent);
            bool saw_later = false;
            std::shared_ptr<Node> next;
            const auto siblings = parent->children();
            for (std::size_t i = index + 1; i < siblings.size(); ++i) {
                const std::shared_ptr<Node>& sib = siblings[i];
                if (sib->is_text() && units_of(*sib).find_first_not_of(u" \t\n\r\f") == std::u16string::npos) continue;
                saw_later = true;
                next = sib;
                break;
            }
            if (saw_later) {
                if (next->is_element() && static_cast<const Element&>(*next).tag_name() == "br") return true;
                return false;
            }
            at = parent;
        }
        return false;
    }

  public:
    // ---- positions --------------------------------------------------------

    bool visible_text_at(const std::shared_ptr<Node>& node, std::size_t offset, Boundary& out) const {
        auto it = info.find(node.get());
        if (it == info.end() || it->second.vis1 <= it->second.vis0) return false;
        const TextInfo& ti = it->second;
        std::size_t off = offset;
        if (off < ti.vis0) off = ti.vis0;
        if (off > ti.vis1) off = ti.vis1;
        out = Boundary(node, off);
        return true;
    }

    // First/last visible text position inside a subtree (element points
    // canonicalize onto these; empty subtrees fall back to the element).
    bool first_visible(const std::shared_ptr<Node>& at, Boundary& out) const {
        if (at->is_text()) return visible_text_at(at, 0, out);
        if (at->is_element()) {
            const auto& el = static_cast<const Element&>(*at);
            const std::string& tag = el.tag_name();
            if (tag == "script" || tag == "style" || tag == "template" || tag == "noscript") return false;
        }
        for (const auto& child : at->children()) {
            if (first_visible(child, out)) return true;
        }
        return false;
    }

    bool last_visible(const std::shared_ptr<Node>& at, Boundary& out) const {
        if (at->is_text()) {
            auto it = info.find(at.get());
            if (it == info.end() || it->second.vis1 <= it->second.vis0) return false;
            out = Boundary(at, it->second.vis1);
            return true;
        }
        if (at->is_element()) {
            const auto& el = static_cast<const Element&>(*at);
            const std::string& tag = el.tag_name();
            if (tag == "script" || tag == "style" || tag == "template" || tag == "noscript") return false;
        }
        const auto children = at->children();
        for (auto it = children.rbegin(); it != children.rend(); ++it) {
            if (last_visible(*it, out)) return true;
        }
        return false;
    }

    // Element points descend to a visible text position: offset 0 takes the
    // subtree's first visible position, childCount its last, and a middle
    // offset prefers the end of the previous child's content, falling to
    // the start of the next (a <br> has no content) — measured (p,0)->a@0,
    // (p,1)->a@6, (l,1)->l@5, (l,2)->l#2@0, (d,2)->op@2, (h3,0)->h3@3.
    Boundary descend(const std::shared_ptr<Node>& el, std::size_t offset) const {
        const auto children = el->children();
        Boundary out;
        if (offset == 0) {
            if (first_visible(el, out)) return out;
            return Boundary(el, 0);
        }
        if (offset >= children.size()) {
            if (last_visible(el, out)) return out;
            return Boundary(el, children.size());
        }
        if (last_visible(children[offset - 1], out)) return out;
        if (first_visible(children[offset], out)) return out;
        return Boundary(el, offset);
    }

    // The position a movement starts from: elements descend, text keeps
    // its offset (a move to w@0 stays w@0; only extend's anchor climbs
    // text@0 to its element, below).
    Boundary canonical_start(const Boundary& p) const {
        if (!p.node) return p;
        if (p.node->is_element()) return descend(p.node, p.offset);
        Boundary out;
        if (visible_text_at(p.node, p.offset, out)) return out;
        return p;
    }

    // A move's landing point: elements descend to visible text, text
    // stays as the stream produced it.
    Boundary canonical_move_target(const Boundary& p) const {
        if (p.node && p.node->is_element()) return descend(p.node, p.offset);
        return p;
    }

    // extend re-reads its anchor through the same canonical form a move
    // starts from: elements descend, text keeps its offset — measured
    // (p,0) reads a@0 after a successful extend while an anchor at text
    // offset 0 (collapse(l, 0) + extend line) stays l@0.
    Boundary canonical_anchor(const Boundary& p) const { return canonical_start(p); }

    // A text point at offset 0 whose previous sibling holds text reads as
    // the end of that text: stepping back from op@1 lands mn@2, not op@0
    // (the two are the same caret position; Chromium stores the first
    // text's end). A previous sibling with no content (<br>) or none at
    // all leaves the point as it stands — l#2@0 and b@0 stay text.
    Boundary present(const Boundary& t) const {
        if (!t.node || !t.node->is_text() || t.offset != 0) return t;
        std::shared_ptr<Node> node = t.node;
        std::shared_ptr<Node> parent = node->parent();
        const TextInfo* ti = nullptr;
        {
            auto it = info.find(node.get());
            if (it != info.end()) ti = &it->second;
        }
        if (!ti || !ti->block) return t;
        const Node* stop_block = nullptr;
        for (const LayoutBox* b = ti->block; b && !stop_block; ) {
            stop_block = b->node.get();
            const auto up = b->parent.lock();
            b = up.get();
        }
        auto same_block = [&](const Boundary& b) {
            if (!b.node || !b.node->is_text()) return false;
            auto it = info.find(b.node.get());
            if (it == info.end() || it->second.block != ti->block) return false;
            if (b.offset > 0 && b.offset <= it->second.units.size()) {
                const char16_t prev_ch = it->second.units[b.offset - 1];
                if (prev_ch == u'\n' || prev_ch == u'\r') return false;
            }
            return true;
        };
        bool climbed = false;
        while (parent && parent->is_element() && parent.get() != stop_block) {
            const auto siblings = parent->children();
            const std::size_t index = node->index_in(*parent);
            if (index > 0) {
                Boundary last;
                if (last_visible(siblings[index - 1], last) && same_block(last)) return last;
                // first child with an empty or block previous sibling: the
                // caret reads as text where it stands.
                return t;
            }
            // first child of an inline parent: keep climbing, the caret
            // lives before that inline box in its own parent.
            std::shared_ptr<Node> up = parent->parent();
            if (!up || !up->is_element()) return t;
            node = parent;
            parent = up;
            climbed = true;
        }
        if (!climbed) return t;
        const Boundary joined = canonical_start(Boundary(parent, node->index_in(*parent)));
        return same_block(joined) ? joined : t;
    }

    // ---- the character stream --------------------------------------------

    bool next_raw(const Boundary& start, Boundary& out) const {
        Boundary cur = canonical_start(start);
        if (!cur.node || !cur.node->is_text()) return false;
        auto it = info.find(cur.node.get());
        if (it == info.end()) return false;
        const TextInfo& ti = it->second;
        std::size_t off = std::max(cur.offset, ti.vis0);
        if (off < ti.vis1) {
            for (std::size_t b : ti.bounds) {
                if (b > off && b <= ti.vis1) {
                    out = present(Boundary(cur.node, b));
                    return true;
                }
            }
        }
        // At the node's visible end: the same block's next text is a raw
        // text point (a <br> is transparent); past the block it is the
        // next block's (element, 0) — measured a@6 -> (q,0), l@5 -> l#2@0.
        const std::size_t my_pos = text_pos.at(cur.node.get());
        for (std::size_t j = my_pos + 1; j < texts.size(); ++j) {
            auto jt = info.find(texts[j].get());
            if (jt == info.end() || jt->second.vis1 <= jt->second.vis0) continue;
            if (jt->second.block == ti.block) {
                out = present(Boundary(texts[j], jt->second.vis0));
                if (compare_points(out, cur) == 0) {
                    // No <br> between the two inline siblings: texts[j]@vis0 is
                    // already this caret, so step one grapheme into texts[j].
                    for (std::size_t b : jt->second.bounds) {
                        if (b > jt->second.vis0 && b <= jt->second.vis1) {
                            out = present(Boundary(texts[j], b));
                            return true;
                        }
                    }
                    continue;
                }
            } else {
                out = Boundary(jt->second.block ? jt->second.block->node : texts[j], 0);
                if (!out.node) out = Boundary(texts[j], jt->second.vis0);
            }
            return true;
        }
        return false;
    }

    bool prev_raw(const Boundary& start, Boundary& out) const {
        Boundary cur = canonical_start(start);
        if (!cur.node || !cur.node->is_text()) return false;
        auto it = info.find(cur.node.get());
        if (it == info.end()) return false;
        if (cur.offset == it->second.vis0) {
            const Boundary joined = present(cur);
            if (joined.node && joined.node->is_text() && joined.node != cur.node) {
                cur = joined;
                it = info.find(cur.node.get());
                if (it == info.end()) return false;
            }
        }
        const TextInfo& ti = it->second;
        const std::size_t off = cur.offset;
        if (off > ti.vis0) {
            std::size_t best = ti.vis0;
            bool found = false;
            for (std::size_t b : ti.bounds) {
                if (b < off && b >= ti.vis0) {
                    best = b;
                    found = true;
                }
            }
            if (found && best < off && best >= ti.vis0) {
                out = present(Boundary(cur.node, best));
                return true;
            }
        }
        // Backward always lands on text: the previous text's visible end,
        // block crossing included — measured b@0 -> a@6, w@0 -> op@2.
        const std::size_t my_pos = text_pos.at(cur.node.get());
        for (std::size_t j = my_pos; j-- > 0;) {
            auto jt = info.find(texts[j].get());
            if (jt == info.end() || jt->second.vis1 <= jt->second.vis0) continue;
            out = present(Boundary(texts[j], jt->second.vis1));
            return true;
        }
        return false;
    }

    // ---- segments: word and sentence -------------------------------------

    struct SegText {
        std::u16string text;
        struct Span { std::size_t text_index; std::size_t node_begin; std::size_t local_begin; std::size_t local_end; };
        std::vector<Span> spans;
        std::size_t id{0};
        bool valid{false};
    };

    std::size_t line_of(const Boundary& p, std::size_t& line_id) const {
        auto it = info.find(p.node.get());
        if (it == info.end()) return false;
        const TextInfo& ti = it->second;
        if (ti.line_ids.empty()) return false;
        // The piece whose range contains the offset; intra-line collapsed
        // whitespace belongs to the line of the piece after it, and a caret
        // past the last piece belongs to the last line that shows the node.
        std::size_t found = ti.line_ids.back();
        bool have_found = false;
        const std::size_t t_idx = text_pos.at(p.node.get());
        for (std::size_t lid : ti.line_ids) {
            for (const Piece& piece : lines[lid].pieces) {
                if (piece.text_index != t_idx) continue;
                if (p.offset >= piece.begin && p.offset < piece.end) {
                    line_id = lid;
                    return true;
                }
                if (p.offset == piece.end) {
                    found = lid;
                    have_found = true;
                } else if (!have_found && p.offset < piece.begin) {
                    found = lid;
                    have_found = true;
                }
            }
        }
        line_id = found;
        return true;
    }

    std::size_t segment_of_line(std::size_t line_id) const {
        for (std::size_t s = 0; s < segments.size(); ++s) {
            for (std::size_t lid : segments[s]) {
                if (lid == line_id) return s;
            }
        }
        return segments.size();
    }

    SegText segment_text(std::size_t seg) const {
        SegText out;
        if (seg >= segments.size()) return out;
        out.id = seg;
        for (std::size_t lid : segments[seg]) {
            for (const Piece& piece : lines[lid].pieces) {
                const TextInfo& ti = info.at(texts[piece.text_index].get());
                const std::size_t local = out.text.size();
                out.text += ti.units.substr(piece.begin, piece.end - piece.begin);
                out.spans.push_back(SegText::Span{piece.text_index, piece.begin, local, out.text.size()});
            }
        }
        out.valid = true;
        return out;
    }

    bool local_of(const SegText& seg, const Boundary& p, std::size_t& local) const {
        if (!seg.valid || !p.node) return false;
        auto pit = text_pos.find(p.node.get());
        if (pit == text_pos.end()) return false;
        for (const SegText::Span& span : seg.spans) {
            if (span.text_index != pit->second) continue;
            if (p.offset >= span.node_begin && p.offset <= span.node_begin + (span.local_end - span.local_begin)) {
                local = span.local_begin + (p.offset - span.node_begin);
                return true;
            }
        }
        return false;
    }

    bool boundary_of_local(const SegText& seg, std::size_t local, Boundary& out) const {
        if (!seg.valid) return false;
        if (local > seg.text.size()) return false;
        for (const SegText::Span& span : seg.spans) {
            if (local >= span.local_begin && local <= span.local_end) {
                const std::size_t node_off = span.node_begin + (local - span.local_begin);
                return visible_text_at(texts[span.text_index], node_off, out);
            }
        }
        return false;
    }

    // First/last visible position of a segment (cross landings).
    bool segment_edge(const SegText& seg, bool at_end, Boundary& out) const {
        if (!seg.valid || seg.spans.empty()) return false;
        const SegText::Span& span = at_end ? seg.spans.back() : seg.spans.front();
        const std::size_t node_off = at_end
            ? span.node_begin + (span.local_end - span.local_begin)
            : span.node_begin;
        return visible_text_at(texts[span.text_index], node_off, out);
    }

    enum class WClass { Space, Word, Han, Hira, Katakana, Emoji, Punct, Other, Mark };

    static bool ascii_digit(char32_t cp) { return cp >= u'0' && cp <= u'9'; }
    static bool ascii_alpha(char32_t cp) {
        return (cp >= u'a' && cp <= u'z') || (cp >= u'A' && cp <= u'Z');
    }

    static WClass class_of_cluster(uint32_t first_cp) {
        if (collapsible_space(static_cast<char16_t>(first_cp)) || first_cp == 0x00A0) {
            // NBSP is not collapsible; Chromium's word runs join across it,
            // so it classifies with the word characters.
            return first_cp == 0x00A0 ? WClass::Word : WClass::Space;
        }
        // Kana first: the Hiragana/Katakana blocks sit inside the CJK
        // unified range and would otherwise read as Han (measured: the
        // CJK fixture splits 日本語 | の | テキスト | です).
        if (first_cp >= 0x3040 && first_cp <= 0x309F) return WClass::Hira;
        if (first_cp >= 0x30A0 && first_cp <= 0x30FF) return WClass::Katakana;
        if (first_cp >= 0x31F0 && first_cp <= 0x31FF) return WClass::Katakana;
        if (first_cp >= 0x3400 && first_cp <= 0x4DBF) return WClass::Han;
        if (first_cp >= 0x4E00 && first_cp <= 0x9FFF) return WClass::Han;
        if (first_cp >= 0xF900 && first_cp <= 0xFAFF) return WClass::Han;
        if ((first_cp >= 0x1F000 && first_cp <= 0x1FAFF) ||
            (first_cp >= 0x2600 && first_cp <= 0x27BF) ||
            (first_cp >= 0x2B00 && first_cp <= 0x2BFF)) return WClass::Emoji;
        if (first_cp == 0x3000) return WClass::Space;
        if (first_cp >= 0x3000 && first_cp <= 0x303F) return WClass::Punct;
        if (first_cp == u'!' || first_cp == u'"' || first_cp == u'#' || first_cp == u'$' ||
            first_cp == u'%' || first_cp == u'&' || first_cp == u'\'' || first_cp == u'(' ||
            first_cp == u')' || first_cp == u'*' || first_cp == u'+' || first_cp == u',' ||
            first_cp == u'-' || first_cp == u'.' || first_cp == u'/' || first_cp == u':' ||
            first_cp == u';' || first_cp == u'<' || first_cp == u'=' || first_cp == u'>' ||
            first_cp == u'?' || first_cp == u'@' || first_cp == u'[' || first_cp == u'\\' ||
            first_cp == u']' || first_cp == u'^' || first_cp == u'_' || first_cp == u'`' ||
            first_cp == u'{' || first_cp == u'|' || first_cp == u'}' || first_cp == u'~') {
            return WClass::Punct;
        }
        if (terminal_gcb_extend(first_cp) && first_cp != 0x200D) return WClass::Mark;
        if (ascii_alpha(first_cp) || ascii_digit(first_cp) || unicode::is_cased(first_cp)) return WClass::Word;
        if (first_cp > 0x7F) {
            static const regexp_unicode::PropertyRangesView alpha =
                regexp_unicode::lookup_unicode_property("", "Alphabetic", false).ranges;
            static const regexp_unicode::PropertyRangesView dec =
                regexp_unicode::lookup_unicode_property("", "Decimal_Number", false).ranges;
            auto in_ranges = [](const regexp_unicode::PropertyRangesView& v, uint32_t cp) {
                std::size_t lo = 0, hi = v.count;
                while (lo < hi) {
                    const std::size_t mid = lo + (hi - lo) / 2;
                    if (cp < v.data[mid].lo) hi = mid;
                    else if (cp > v.data[mid].hi) lo = mid + 1;
                    else return true;
                }
                return false;
            };
            if (in_ranges(alpha, first_cp) || in_ranges(dec, first_cp)) return WClass::Word;
        }
        return WClass::Other;
    }

    struct Run { WClass cls; std::size_t begin; std::size_t end; };

    // Word runs over one segment: same-class grapheme runs, with a mark
    // joining the word in front of it but standing alone after a space
    // (measured: word-fwd from the space in "éx ́y" lands on the mark's
    // end, and span>mn + b>op is one word).
    std::vector<Run> word_runs(const SegText& seg) const {
        std::vector<Run> runs;
        if (!seg.valid || seg.text.empty()) return runs;
        std::vector<std::size_t> bounds;
        grapheme_bounds(seg.text, bounds);
        for (std::size_t bi = 0; bi + 1 < bounds.size(); ++bi) {
            const std::size_t b0 = bounds[bi];
            const std::size_t b1 = bounds[bi + 1];
            uint32_t first = seg.text[b0];
            if (first >= 0xD800 && first <= 0xDBFF && b0 + 1 < b1) {
                first = 0x10000u + ((first - 0xD800u) << 10) + (seg.text[b0 + 1] - 0xDC00u);
            }
            WClass cls = class_of_cluster(first);
            // A cluster glued from a space and a combining mark (GB9 keeps
            // them together) still splits for words: the mark after a space
            // is its own segment (measured k: word-fwd from the space lands
            // on the mark's end, k@4).
            if (cls == WClass::Space && b1 > b0 + 1) {
                std::size_t split = b0;
                while (split < b1 && collapsible_space(seg.text[split])) ++split;
                if (split > b0 && split < b1) {
                    runs.push_back(Run{WClass::Space, b0, split});
                    uint32_t rest = seg.text[split];
                    if (rest >= 0xD800 && rest <= 0xDBFF && split + 1 < b1) {
                        rest = 0x10000u + ((rest - 0xD800u) << 10) + (seg.text[split + 1] - 0xDC00u);
                    }
                    WClass rest_cls = class_of_cluster(rest);
                    if (!runs.empty() && runs.back().cls == rest_cls && rest_cls != WClass::Space) {
                        runs.back().end = b1;
                    } else {
                        runs.push_back(Run{rest_cls, split, b1});
                    }
                    continue;
                }
            }
            if (cls == WClass::Mark && !runs.empty() && runs.back().cls != WClass::Space &&
                runs.back().cls != WClass::Mark) {
                runs.back().end = b1;
                continue;
            }
            if (cls == WClass::Mark && !runs.empty() && runs.back().cls == WClass::Mark) {
                runs.back().end = b1;
                continue;
            }
            if (!runs.empty() && runs.back().cls == cls && cls != WClass::Space) {
                runs.back().end = b1;
            } else {
                runs.push_back(Run{cls, b0, b1});
            }
        }
        return runs;
    }

    // Sentence boundaries of one segment: after [.!?]+ and the spaces that
    // follow, unless the next letter is lowercase (SB8 — "foo bar. baz"
    // stays one sentence), plus the segment's own start and end.
    std::vector<std::size_t> sentence_boundaries(const SegText& seg) const {
        std::vector<std::size_t> bounds;
        if (!seg.valid) return bounds;
        bounds.push_back(0);
        const std::u16string& t = seg.text;
        std::size_t i = 0;
        while (i < t.size()) {
            const char16_t c = t[i];
            if (c == u'.' || c == u'!' || c == u'?') {
                std::size_t j = i + 1;
                while (j < t.size() && (t[j] == u'.' || t[j] == u'!' || t[j] == u'?')) ++j;
                while (j < t.size() && collapsible_space(t[j])) ++j;
                bool lower_next = false;
                if (j < t.size()) {
                    uint32_t cp = t[j];
                    const std::size_t units_here = (cp >= 0xD800 && cp <= 0xDBFF && j + 1 < t.size()) ? 2 : 1;
                    if (units_here == 2) {
                        cp = 0x10000u + ((cp - 0xD800u) << 10) + (t[j + 1] - 0xDC00u);
                    }
                    // ASCII a-z directly; beyond it, a cased code point
                    // whose lowercase is itself is already lowercase —
                    // enough for the SB8 cases the corpus exercises.
                    lower_next = (cp >= u'a' && cp <= u'z') ||
                                 (cp > 0x7F && unicode::is_cased(cp) &&
                                  !unicode::to_lower_utf16(&t[j], units_here).empty() &&
                                  unicode::to_lower_utf16(&t[j], units_here).front() == t[j]);
                }
                if (!lower_next) {
                    if (j > bounds.back()) bounds.push_back(j);
                }
                i = j > i ? j : i + 1;
                continue;
            }
            ++i;
        }
        if (bounds.back() != t.size()) bounds.push_back(t.size());
        return bounds;
    }

    // ---- line / paragraph geometry ---------------------------------------

    // The focus's caret x on its line, and the boundaries of a line with
    // their x — pixel columns, measured per grapheme with kerning off so
    // prefixes add up (Chromium maps the column the same way; its engine
    // just never refreshes the column across a line modify).
    bool caret_x(const Boundary& p, float& x_out) const {
        std::size_t line_id = 0;
        if (!line_of(p, line_id)) return false;
        const LineRef& lref = lines[line_id];
        const bool lrtl = lref.block && lref.block->style &&
                          lref.block->style->direction == Direction::Rtl;
        if (!lref.line->sources.empty() || lrtl) {
            const std::vector<LinePoint> pts = line_points(line_id);
            const Boundary* match = nullptr;
            for (const LinePoint& lp : pts) {
                if (compare_points(lp.point, p) != 0) continue;
                if (!match || lp.rtl == lrtl) {
                    x_out = lp.x;
                    match = &lp.point;
                    if (lp.rtl == lrtl) return true;
                }
            }
            if (match) return true;
        }
        const LineRef& ref = lines[line_id];
        const auto pit = text_pos.find(p.node.get());
        if (pit == text_pos.end()) return false;
        FontRenderer& fonts = FontRenderer::instance();
        if (!ref.line->sources.empty()) {
            const Piece* chosen = nullptr;
            for (const Piece& piece : ref.pieces) {
                if (piece.text_index != pit->second || piece.visual_fragment >= ref.line->fragments.size()) continue;
                if (p.offset >= piece.begin && p.offset < piece.end) {
                    chosen = &piece;
                    break;
                }
                if (p.offset == piece.end) chosen = &piece;
            }
            if (!chosen) return false;
            const InlineFragment& frag = ref.line->fragments[chosen->visual_fragment];
            const TextInfo& ti = info.at(texts[chosen->text_index].get());
            const SharedComputedStyle& style = frag.style ? frag.style : style_for(ref, *chosen);
            const float fs = style ? style->font_size : 16.0f;
            const int fw = style ? style->font_weight : 400;
            const std::string fam = style ? style->font_family : std::string();
            const bool it = style && style->font_style != FontStyle::Normal;
            const std::string lang = style ? style->lang : std::string();
            const std::size_t upto = std::min(p.offset, chosen->end);
            const std::string slice = frag.is_rtl_visual
                ? utf8_prefix(ti.units, upto, chosen->end)
                : utf8_prefix(ti.units, chosen->begin, upto);
            x_out = frag.rect.x + fonts.measure_text(slice, fs, fw, fam, it, false,
                                                     style ? style->font_width_class() : 5,
                                                     true, false, TrueTypeFont::kLigNormal,
                                                     0u, 0.0f, 0.0f, TrueTypeFont::kCapsNone, lang);
            return true;
        }
        float x = ref.line->rect.x;
        for (const Piece& piece : ref.pieces) {
            const TextInfo& ti = info.at(texts[piece.text_index].get());
            const SharedComputedStyle& style = style_for(ref, piece);
            const float fs = style ? style->font_size : 16.0f;
            const int fw = style ? style->font_weight : 400;
            const std::string fam = style ? style->font_family : std::string();
            const bool it = style && style->font_style != FontStyle::Normal;
            const std::string lang = style ? style->lang : std::string();
            if (piece.text_index == pit->second && p.offset >= piece.begin && p.offset <= piece.end) {
                const std::size_t upto = std::min(p.offset, piece.end);
                const std::string prefix = utf8_prefix(ti.units, piece.begin, upto);
                x += fonts.measure_text(prefix, fs, fw, fam, it, false,
                                        style ? style->font_width_class() : 5,
                                        true, false, TrueTypeFont::kLigNormal, 0u, 0.0f, 0.0f,
                                        TrueTypeFont::kCapsNone, lang);
                x_out = x;
                return true;
            }
            x += fonts.measure_text(utf8_prefix(ti.units, piece.begin, piece.end), fs, fw, fam, it, false,
                                    style ? style->font_width_class() : 5,
                                    true, false, TrueTypeFont::kLigNormal, 0u, 0.0f, 0.0f,
                                    TrueTypeFont::kCapsNone, lang);
        }
        return false;
    }

    const SharedComputedStyle& style_for(const LineRef& ref, const Piece& piece) const {
        static const SharedComputedStyle fallback = default_computed_style();
        for (const InlineFragment& frag : ref.line->fragments) {
            if (frag.box && frag.box->node && frag.box->node->is_text() &&
                text_pos.count(frag.box->node.get()) &&
                text_pos.at(frag.box->node.get()) == piece.text_index) {
                if (frag.style) return frag.style;
            }
        }
        return fallback;
    }

    static std::string utf8_prefix(const std::u16string& units, std::size_t from, std::size_t upto) {
        std::string out;
        for (std::size_t i = from; i < upto && i < units.size(); ++i) {
            const char16_t c = units[i];
            if (c < 0x80) {
                out.push_back(static_cast<char>(c));
            } else if (c < 0x800) {
                out.push_back(static_cast<char>(0xC0 | (c >> 6)));
                out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
            } else if (c >= 0xD800 && c <= 0xDBFF && i + 1 < upto) {
                const uint32_t cp = 0x10000u + ((static_cast<uint32_t>(c - 0xD800) << 10) + (units[i + 1] - 0xDC00));
                ++i;
                out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
            } else {
                out.push_back(static_cast<char>(0xE0 | (c >> 12)));
                out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
                out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
            }
        }
        return out;
    }

    // The visible (text, offset) positions of one line paired with their
    // x — trailing and leading collapsible-space fragments hang off the
    // line ends and are not landable (measured: lineboundary stops before
    // the trailing space of "wrapping words ").
    struct LinePoint {
        float x;
        Boundary point;
        std::size_t frag{0};
        float x0{0.0f};
        float x1{0.0f};
        bool rtl{false};
    };
    std::vector<LinePoint> line_points(std::size_t line_id) const {
        std::vector<LinePoint> out;
        const LineRef& ref = lines[line_id];
        FontRenderer& fonts = FontRenderer::instance();
        std::size_t first = 0;
        std::size_t last = ref.line->fragments.size();
        auto is_hang = [](const InlineFragment& frag) {
            return frag.is_space && !frag.preserve_space;
        };
        while (first < last && is_hang(ref.line->fragments[first])) ++first;
        while (last > first && is_hang(ref.line->fragments[last - 1])) --last;
        // A node's cursor starts at its first piece on this line.
        std::unordered_map<std::size_t, std::size_t> cursor;
        for (const Piece& piece : ref.pieces) {
            cursor.emplace(piece.text_index, piece.begin);
        }
        // The ranges build_text_info recorded for a line apply_bidi_to_line
        // rewrote, keyed by visual fragment index: a visual piece's own text
        // cannot be matched back to the node, its range can.
        std::unordered_map<std::size_t, std::pair<std::size_t, std::size_t>> vis_ranges;
        for (const Piece& piece : ref.pieces) {
            if (piece.visual_fragment == static_cast<std::size_t>(-1)) continue;
            vis_ranges.emplace(piece.visual_fragment, std::make_pair(piece.begin, piece.end));
        }
        float x = ref.line->rect.x;
        for (std::size_t fi = first; fi < last; ++fi) {
            const InlineFragment& frag = ref.line->fragments[fi];
            if (!frag.box || !frag.box->node || !frag.box->node->is_text()) {
                x += frag.rect.width;
                continue;
            }
            auto pit = text_pos.find(frag.box->node.get());
            if (pit == text_pos.end()) {
                x += frag.rect.width;
                continue;
            }
            const std::size_t text_index = pit->second;
            const TextInfo& ti = info.at(texts[text_index].get());
            auto cit = cursor.find(text_index);
            if (cit == cursor.end()) continue;
            std::size_t begin = cit->second;
            std::size_t end = begin;
            if (fi < ref.line->sources.size()) {
                auto rit = vis_ranges.find(fi);
                if (rit == vis_ranges.end()) {
                    x += frag.rect.width;
                    continue;
                }
                begin = rit->second.first;
                end = rit->second.second;
            } else {
                const std::u16string frag_units = js_utf8_to_utf16(frag.text);
                if (!match_frag(ti.units, frag_units, end, begin)) {
                    x += frag.rect.width;
                    continue;
                }
                cit->second = begin;  // leading dropped space sits before this fragment
            }
            if (end > ti.vis1) end = ti.vis1;
            if (end < begin) end = begin;
            const SharedComputedStyle& style = frag.style;
            const float fs = style ? style->font_size : 16.0f;
            const int fw = style ? style->font_weight : 400;
            const std::string fam = style ? style->font_family : std::string();
            const bool ital = style && style->font_style != FontStyle::Normal;
            const std::string lang = style ? style->lang : std::string();
            const float frag_w = fonts.measure_text(utf8_prefix(ti.units, begin, end), fs, fw, fam, ital, false,
                                                    style ? style->font_width_class() : 5,
                                                    true, false, TrueTypeFont::kLigNormal, 0u, 0.0f, 0.0f,
                                                    TrueTypeFont::kCapsNone, lang);
            const bool from_source = fi < ref.line->sources.size();
            const float fx0 = from_source ? frag.rect.x : x;
            const float fx1 = fx0 + frag_w;
            std::vector<std::size_t> candidates;
            candidates.push_back(begin);
            for (std::size_t b : ti.bounds) {
                if (b > begin && b < end) candidates.push_back(b);
            }
            // Every fragment carries both of its own edges so map_column's
            // per-fragment hit test sees the seam boundary from either side.
            if (end > begin) candidates.push_back(end);
            for (std::size_t o : candidates) {
                Boundary point;
                if (!visible_text_at(texts[text_index], o, point)) continue;
                float px = 0.0f;
                if (from_source && frag.is_rtl_visual) {
                    // The piece's logical start sits at its right edge, so a
                    // boundary is the width of the logical tail past it.
                    const std::string tail = utf8_prefix(ti.units, o, end);
                    px = fx0 + fonts.measure_text(tail, fs, fw, fam, ital, false,
                                                  style ? style->font_width_class() : 5,
                                                  true, false, TrueTypeFont::kLigNormal, 0u, 0.0f, 0.0f,
                                                  TrueTypeFont::kCapsNone, lang);
                } else {
                    const std::string prefix = utf8_prefix(ti.units, begin, o);
                    px = fx0 + fonts.measure_text(prefix, fs, fw, fam, ital, false,
                                                  style ? style->font_width_class() : 5,
                                                  true, false, TrueTypeFont::kLigNormal, 0u, 0.0f, 0.0f,
                                                  TrueTypeFont::kCapsNone, lang);
                }
                out.push_back(LinePoint{px, point, fi, fx0, fx1, from_source && frag.is_rtl_visual});
            }
            x += frag_w;
            cit->second = end;
        }
        std::stable_sort(out.begin(), out.end(), [](const LinePoint& a, const LinePoint& b) { return a.x < b.x; });
        out.erase(std::unique(out.begin(), out.end(), [](const LinePoint& a, const LinePoint& b) {
            return a.frag == b.frag && a.x == b.x && compare_points(a.point, b.point) == 0;
        }), out.end());
        // Blink places a line's logical start and end at the line's base-direction
        // edges even when the edge run itself runs the other way (e.g. Latin in
        // dir="rtl" puts offset 0 on the right and the line end on the left, and
        // Hebrew at the end of an LTR line puts the line end on the right).
        if (out.size() >= 2) {
            const bool line_rtl = ref.block && ref.block->style &&
                                  ref.block->style->direction == Direction::Rtl;
            Boundary start_pt = out.front().point;
            Boundary end_pt = out.front().point;
            for (const LinePoint& p : out) {
                if (compare_points(p.point, start_pt) < 0) start_pt = p.point;
                if (compare_points(p.point, end_pt) > 0) end_pt = p.point;
            }
            if (compare_points(start_pt, end_pt) < 0) {
                auto place_edge = [&](const Boundary& want, bool on_right) {
                    const float edge_x = on_right ? out.back().x : out.front().x;
                    for (const LinePoint& p : out) {
                        if (std::fabs(p.x - edge_x) <= 0.001f && compare_points(p.point, want) == 0) {
                            return;
                        }
                    }
                    const std::size_t edge_slot = on_right ? out.size() - 1 : 0;
                    for (std::size_t i = 0; i < out.size(); ++i) {
                        if (compare_points(out[i].point, want) == 0) {
                            std::swap(out[edge_slot].point, out[i].point);
                            return;
                        }
                    }
                };
                place_edge(start_pt, line_rtl);
                place_edge(end_pt, !line_rtl);
            }
        }
        return out;
    }

    // ---- a range's rectangles ---------------------------------------------
    //
    // CSSOM View §4: `Range.getClientRects()` is the range's contents as
    // rectangles in viewport coordinates — one per text fragment per line,
    // clipped to the range's own offsets — and `getBoundingClientRect()` is
    // their union. Chromium 158 measured on a page of known fonts:
    //
    //   * a range inside one line is one rect, and a range that wraps is one
    //     per line, in line order (`12.031,96,36.125,24` for three glyphs);
    //   * a collapsed range is **one** rect: zero wide, at the caret's x, as
    //     tall as its line (`36.109,0,0,24`);
    //   * a range with nothing laid out under it — an empty element, a
    //     detached tree, an `Attr` boundary — is none at all;
    //   * the union of an RTL range is the glyphs' box on the right of the
    //     line, not the line's.
    struct RangeRect {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};
    };

    // The document's scroll and every ancestor element's, which is what a box
    // in layout coordinates has to come back by to be a viewport coordinate.
    // `getBoundingClientRect` answers the same way (Phase 1355, whose rule
    // this is; the two must not drift).
    void scroll_offsets_of(const Node& node, float& ax, float& ay) const {
        ax = doc ? doc->scroll_x() : 0.0f;
        ay = doc ? doc->scroll_y() : 0.0f;
        for (std::shared_ptr<Node> at = node.parent(); at; at = at->parent()) {
            if (!at->is_element()) continue;
            const auto& el = static_cast<const Element&>(*at);
            if (!el.has_layout_box()) continue;
            const float zoom = el.effective_zoom();
            ax += el.scroll_left() * zoom;
            ay += el.scroll_top() * zoom;
        }
    }

    // Walk a line's fragments in visual order, handing each one the piece it
    // carries: a rewritten line names its piece, a plain one hands them out in
    // the order its text fragments appear.
    template <typename Fn>
    void for_each_piece(const LineRef& ref, Fn&& fn) const {
        std::size_t next_piece = 0;
        for (std::size_t fi = 0; fi < ref.line->fragments.size(); ++fi) {
            const InlineFragment& frag = ref.line->fragments[fi];
            if (!frag.box || !frag.box->node || !frag.box->node->is_text()) continue;
            const auto pit = text_pos.find(frag.box->node.get());
            if (pit == text_pos.end()) continue;
            const Piece* piece = nullptr;
            if (!ref.line->sources.empty()) {
                for (const Piece& candidate : ref.pieces) {
                    if (candidate.visual_fragment == fi) { piece = &candidate; break; }
                }
            } else {
                while (next_piece < ref.pieces.size() &&
                       ref.pieces[next_piece].text_index != pit->second) {
                    ++next_piece;
                }
                if (next_piece < ref.pieces.size()) piece = &ref.pieces[next_piece++];
            }
            if (!piece) continue;
            fn(fi, frag, *piece);
        }
    }

    // The box a text fragment's glyphs occupy: the face's own ascent and
    // descent, each rounded to a whole pixel as Chromium's face metrics are
    // (Phase 1198), standing in the line by half of the leading — layout's
    // rule for an inline box's rectangle (Phase 1212, `inline_content_height`
    // and the floor in `LayoutTree::build`), so a range's rect and the
    // element box around it agree. A 20px face in a 30px line is
    // `y 5, height 20`; DejaVu Sans Mono at 20px is 19 + 5 = 24 and stands at
    // y 0 of its 24px line. Chromium 158 answers both.
    Rect text_box(const InlineFragment& frag) const {
        const SharedComputedStyle& style = frag.style;
        const float fs = style ? style->font_size : 16.0f;
        const int fw = style ? style->font_weight : 400;
        const std::string fam = style ? style->font_family : std::string();
        const bool ital = style && style->font_style != FontStyle::Normal;
        const int width_class = style ? style->font_width_class() : 5;
        const auto metrics = FontRenderer::instance().em_ascent_descent(fs, fw, fam, ital, width_class);
        const float content = static_cast<float>(std::lround(metrics.first) + std::lround(metrics.second));
        const float y = std::floor(frag.rect.y + (frag.rect.height - content) * 0.5f);
        return Rect{frag.rect.x, y, frag.rect.width, content};
    }

    // The x a piece's own offset stands at, measured in the piece's style:
    // a fragment the bidi algorithm turned round has its logical start on the
    // right, so a boundary is the width of the logical tail past it.
    float piece_x(const Piece& piece, const InlineFragment& frag, std::size_t offset) const {
        FontRenderer& fonts = FontRenderer::instance();
        const TextInfo& ti = info.at(texts[piece.text_index].get());
        const SharedComputedStyle& style = frag.style;
        const float fs = style ? style->font_size : 16.0f;
        const int fw = style ? style->font_weight : 400;
        const std::string fam = style ? style->font_family : std::string();
        const bool ital = style && style->font_style != FontStyle::Normal;
        const int width_class = style ? style->font_width_class() : 5;
        auto measure = [&](std::size_t from, std::size_t to) {
            return fonts.measure_text(utf8_prefix(ti.units, from, to), fs, fw, fam, ital, false,
                                      width_class, true, !frag.is_rtl_visual);
        };
        if (frag.is_rtl_visual) return frag.rect.x + measure(offset, piece.end);
        return frag.rect.x + measure(piece.begin, offset);
    }

    // The zero-width rect a caret stands in: its x in the fragment that holds
    // it, in the face's own box (Chromium answers a collapsed range with one
    // such rect, and adds one at a range's end that covers no text).
    bool caret_rect_at(const Boundary& p, RangeRect& out) const {
        if (!p.node) return false;
        std::size_t line_id = 0;
        if (!line_of(p, line_id)) return false;
        const LineRef& ref = lines[line_id];
        const Piece* hit = nullptr;
        const InlineFragment* hit_frag = nullptr;
        for_each_piece(ref, [&](std::size_t, const InlineFragment& frag, const Piece& piece) {
            if (hit || !frag.box || !frag.box->node) return;
            if (frag.box->node.get() != p.node.get()) return;
            if (p.offset < piece.begin || p.offset > piece.end) return;
            hit = &piece;
            hit_frag = &frag;
        });
        if (!hit || !hit_frag) return false;
        const float x = piece_x(*hit, *hit_frag, p.offset);
        const Rect box = text_box(*hit_frag);
        float ax = 0.0f, ay = 0.0f;
        scroll_offsets_of(*p.node, ax, ay);
        out = RangeRect{x - ax, box.y - ay, 0.0f, box.height};
        return true;
    }

    // The last rendered text before a node in document order: the nearest
    // text-bearing sibling behind it, that sibling's own last rendered
    // descendant when it is an element — `ab<b>cd</b><br>ef`'s br ends the
    // line the b's `cd` sits on, not the `ab` before the b, and the caret
    // just before the br is the end of `cd` (Chromium 158 answers
    // `38.53,0 0x19` for a range around that br, and the same one line's
    // end after `<i>x</i><b>y</b>`).
    std::shared_ptr<Node> last_rendered_text_before(const std::shared_ptr<Node>& from) const {
        for (std::shared_ptr<Node> sib = from->previous_sibling(); sib;
             sib = sib->previous_sibling()) {
            if (sib->is_text()) {
                const auto it = info.find(sib.get());
                if (it != info.end() && it->second.vis1 > 0) return sib;
                continue;
            }
            if (!sib->is_element()) continue;
            std::shared_ptr<Node> last;
            std::function<void(const std::shared_ptr<Node>&)> dive =
                [&](const std::shared_ptr<Node>& n) {
                    for (const auto& child : n->children()) {
                        if (child->is_text()) {
                            const auto it = info.find(child.get());
                            if (it != info.end() && it->second.vis1 > 0) last = child;
                        } else {
                            dive(child);
                        }
                    }
                };
            dive(sib);
            if (last) return last;
        }
        return nullptr;
    }

    // `trailing_caret` is the zero-width rect a range's end earns when it
    // covers no text: `getClientRects()` lists it, `getBoundingClientRect()`
    // does not (Chromium 158: the rect list has `0,63,0,24` and the union
    // stops at the previous line's bottom).
    std::vector<RangeRect> range_rects(const Boundary& a, const Boundary& b,
                                       bool trailing_caret = true) const {
        std::vector<RangeRect> out;
        std::shared_ptr<Node> last_node;
        std::size_t last_end = 0;
        float last_right = 0.0f;
        bool end_covered = false;
        const bool collapsed = same_boundary_container(a, b) && a.offset == b.offset;
        if (collapsed) {
            RangeRect caret;
            if (caret_rect_at(a, caret)) out.push_back(caret);
            return out;
        }
        // The range's contents in tree order: a text node's fragments line by
        // line, and an element the range holds whole (CSSOM View §4 — which
        // is why a range over a whole paragraph answers the paragraph's box as
        // well as its text, as Chromium's does).
        auto text_rects = [&](const std::shared_ptr<Node>& node) {
            const auto it = info.find(node.get());
            if (it == info.end()) return;
            for (const std::size_t line_id : it->second.line_ids) {
                const LineRef& ref = lines[line_id];
                for_each_piece(ref, [&](std::size_t, const InlineFragment& frag, const Piece& piece) {
                    if (!frag.box || !frag.box->node || frag.box->node.get() != node.get()) return;
                    std::size_t so = piece.begin, eo = piece.end;
                    if (a.node == node) {
                        so = std::max(so, a.offset);
                    } else if (compare_points(Boundary(node, piece.end), a) <= 0) {
                        return;   // the piece ends where the range starts
                    }
                    if (b.node == node) {
                        eo = std::min(eo, b.offset);
                    } else if (compare_points(Boundary(node, piece.begin), b) >= 0) {
                        return;   // the piece starts where the range ends
                    }
                    if (so >= eo) return;
                    const float xa = piece_x(piece, frag, so);
                    const float xb = piece_x(piece, frag, eo);
                    const float left = std::min(xa, xb);
                    const float right = std::max(xa, xb);
                    // One rect a run, as Chromium answers it: two fragments of
                    // one text node that meet on the line are one piece of the
                    // same text however the line was broken into them — and a
                    // gap the line collapses away joins them just the same,
                    // because no rendered glyph separates the two sides (the
                    // second space of `ab  cd` belongs to no piece, and the
                    // browser answers one 48.17-wide rect where splitting at
                    // the gap answers 28.9 and 19.27). Whitespace the style
                    // preserves is rendered and does not join.
                    const bool collapsed_gap = so > last_end && [&] {
                        if (!(frag.style && !frag.style->preserves_spaces())) return false;
                        const auto ti_it = info.find(node.get());
                        if (ti_it == info.end()) return false;
                        for (std::size_t k = last_end; k < so && k < ti_it->second.units.size(); ++k) {
                            const char16_t c = ti_it->second.units[k];
                            if (c != u' ' && c != u'\t' && c != u'\n' && c != u'\r' && c != u'\f') {
                                return false;
                            }
                        }
                        return true;
                    }();
                    if (!out.empty() && last_node && last_node.get() == node.get() &&
                        (last_end == so || collapsed_gap) &&
                        std::fabs(last_right - left) <= 0.01f) {
                        out.back().width += right - left;
                        last_end = eo;
                        last_right = right;
                        if (b.node == node && eo == b.offset) end_covered = true;
                        return;
                    }
                    const Rect box = text_box(frag);
                    float ax = 0.0f, ay = 0.0f;
                    scroll_offsets_of(*node, ax, ay);
                    out.push_back(RangeRect{left - ax, box.y - ay, right - left, box.height});
                    last_node = node;
                    last_end = eo;
                    last_right = right;
                    if (b.node == node && eo == b.offset) end_covered = true;
                });
                last_node = nullptr;
            }
        };
        std::function<void(const std::shared_ptr<Node>&)> visit =
            [&](const std::shared_ptr<Node>& node) {
                if (!node) return;
                if (node->is_text()) {
                    if (root_of(node) == root_of(a.node)) text_rects(node);
                    return;
                }
                if (!node->is_element()) return;
                const auto& el = static_cast<const Element&>(*node);
                const Boundary first(node, 0);
                const Boundary last(node, node->children().size());
                const bool holds_whole = compare_points(first, a) > 0 && compare_points(last, b) < 0 &&
                                         root_of(node) == root_of(a.node);
                // A `br` the range holds whole answers the zero-width rect a
                // caret just before it stands in — the end of the line it
                // ends, as tall as the line (Chromium 158 on `ab<br>cd`, a
                // range from after `ab` to before `cd`: `19.27,95 0x19`, the
                // first line's end, with both boundaries sitting on the br's
                // own edges). A br with no rendered text behind it on the line
                // has no caret column to ask and adds none here.
                if (holds_whole && !el.is_foreign() && el.tag_name() == "br") {
                    if (std::shared_ptr<Node> prev = last_rendered_text_before(node)) {
                        const auto ti_it = info.find(prev.get());
                        if (ti_it != info.end() && ti_it->second.vis1 > 0) {
                            RangeRect caret;
                            if (caret_rect_at(Boundary(prev, ti_it->second.vis1), caret)) {
                                out.push_back(caret);
                            }
                        }
                    }
                    last_node = nullptr;
                    return;
                }
                // An element the range holds whole contributes its box; its
                // children still contribute theirs in turn — except that only
                // the outermost covered inline of a chain shows its box: an
                // inline the browser reaches through a covered inline of its
                // own adds none (Chromium 158 on `<b><i>xy</i></b>` wholly
                // covered: the b's box and the text's, no i's box of its own;
                // a block the range holds whole keeps its box beside its
                // text's, which is why a whole-paragraph range answers the
                // paragraph's box as well).
                bool covered_inline_above = false;
                for (std::shared_ptr<Node> anc = node->parent();
                     anc && anc->is_element(); anc = anc->parent()) {
                    const auto& ae = static_cast<const Element&>(*anc);
                    const Boundary af(anc, 0);
                    const Boundary al(anc, anc->children().size());
                    if (compare_points(af, a) > 0 && compare_points(al, b) < 0 && ae.has_layout_box() &&
                        inline_nodes.count(anc.get())) {
                        covered_inline_above = true;
                        break;
                    }
                }
                if (holds_whole && el.has_layout_box() && !covered_inline_above) {
                    const Rect box = el.bounding_box();
                    float ax = 0.0f, ay = 0.0f;
                    scroll_offsets_of(*node, ax, ay);
                    if (box.width > 0.0f || box.height > 0.0f) {
                        out.push_back(RangeRect{box.x - ax, box.y - ay, box.width, box.height});
                    }
                    last_node = nullptr;
                }
                for (const auto& child : node->children()) visit(child);
            };
        if (doc) {
            if (auto root = doc->document_element()) visit(root);
        }
        // A range whose end sits in text but covers none of it ends at a
        // caret, and Chromium gives that caret a rect of its own after the
        // rest (measured: `0,63,0,24` for a range that stops before a
        // paragraph's first character).
        if (trailing_caret && !end_covered && b.node && b.node->is_text()) {
            RangeRect caret;
            if (caret_rect_at(b, caret)) out.push_back(caret);
        }
        return out;
    }

    // Column -> position on a line: a column outside the line's inline span
    // clamps to the logical edge on that side (an LTR line's start on the
    // left and end on the right, an RTL line's end on the left and start on
    // the right — measured q1/q7 -> q4:11, bot -> ltr1:11); inside the span,
    // hit the fragment under the column and pick its nearest boundary.
    bool map_column(std::size_t line_id, float col, Boundary& out) const {
        const std::vector<LinePoint> points = line_points(line_id);
        if (points.empty()) return false;
        const bool line_rtl = lines[line_id].block && lines[line_id].block->style &&
                              lines[line_id].block->style->direction == Direction::Rtl;
        if (col < points.front().x - 0.001f) return line_edge(line_id, line_rtl, out);
        if (col > points.back().x + 0.001f) return line_edge(line_id, !line_rtl, out);
        bool any_in_frag = false;
        for (const LinePoint& lp : points) {
            if (col >= lp.x0 - 0.001f && col <= lp.x1 + 0.001f) {
                any_in_frag = true;
                break;
            }
        }
        std::size_t best = 0;
        float best_d = 0.0f;
        bool have_best = false;
        bool exact = false;
        for (std::size_t i = 0; i < points.size(); ++i) {
            if (any_in_frag && !(col >= points[i].x0 - 0.001f && col <= points[i].x1 + 0.001f)) continue;
            const float d = std::fabs(points[i].x - col);
            if (!have_best) {
                best = i;
                best_d = d;
                exact = d <= 0.001f;
                have_best = true;
                continue;
            }
            if (d <= 0.001f) {
                // Same-fragment ties (the k fixture's space and mark both sit
                // at 28.8px -> k@4) and same-direction LTR seams ("abc " +
                // "def" -> s1s@0) take the later point; at a bidi seam between
                // two fragments, keep the one whose direction matches the line.
                if (!exact || points[i].frag == points[best].frag ||
                    (!points[i].rtl && !points[best].rtl) ||
                    (points[i].rtl == line_rtl && points[best].rtl != line_rtl)) {
                    best = i;
                }
                exact = true;
            } else if (!exact && d < best_d) {
                best_d = d;
                best = i;
            }
        }
        out = points[best].point;
        return true;
    }

    bool line_edge(std::size_t line_id, bool at_end, Boundary& out) const {
        const std::vector<LinePoint> points = line_points(line_id);
        if (points.empty()) return false;
        // The line's ends are its logical first and last positions: the
        // points are sorted by x, and on an RTL line x runs opposite to
        // the text, so the array's ends are not the line's ends.
        out = points.front().point;
        for (const LinePoint& p : points) {
            const int cmp = compare_points(p.point, out);
            if (at_end ? cmp > 0 : cmp < 0) out = p.point;
        }
        return true;
    }

    // The direction the caret's paragraph is written in, for the visual
    // left/right directions: the block's resolved style when the caret
    // sits in a text this Ctx laid out (dir=rtl and direction:rtl both
    // land there), else the nearest element's dir attribute — an element
    // with no text has no box here.
    bool rtl_at(const Boundary& at) const {
        if (at.node && at.node->is_text()) {
            auto it = info.find(at.node.get());
            if (it != info.end() && it->second.block && it->second.block->style) {
                return it->second.block->style->direction == Direction::Rtl;
            }
        }
        const Node* n = at.node.get();
        while (n) {
            if (n->is_element()) {
                std::string dir = static_cast<const Element&>(*n).get_attribute("dir");
                for (char& c : dir) {
                    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                }
                return dir == "rtl";
            }
            n = n->parent().get();
        }
        return false;
    }

    // ---- the granularities ------------------------------------------------

    bool move(const Boundary& start, bool fwd, const std::string& gran, Boundary& target) const {
        Boundary base = canonical_start(start);
        if (!base.node) return false;
        if (gran == "character") {
            return fwd ? next_raw(base, target) : prev_raw(base, target);
        }
        if (gran == "documentboundary") {
            if (fwd) {
                for (auto it = texts.rbegin(); it != texts.rend(); ++it) {
                    auto jt = info.find(it->get());
                    if (jt == info.end() || jt->second.vis1 <= jt->second.vis0) continue;
                    if (!visible_text_at(*it, jt->second.vis1, target)) return false;
                    return compare_points(target, base) != 0;
                }
                return false;
            }
            for (const auto& t : texts) {
                auto jt = info.find(t.get());
                if (jt == info.end() || jt->second.vis1 <= jt->second.vis0) continue;
                if (!visible_text_at(t, jt->second.vis0, target)) return false;
                return compare_points(target, base) != 0;
            }
            return false;
        }
        if (gran == "line" || gran == "lineboundary" || gran == "paragraph" ||
            gran == "paragraphboundary") {
            return move_layout(start, base, fwd, gran, target);
        }
        // word / sentence / sentenceboundary run over the base's segment.
        if (!base.node->is_text()) return false;
        std::size_t line_id = 0;
        if (!line_of(base, line_id)) return false;
        const std::size_t seg_id = segment_of_line(line_id);
        const SegText seg = segment_text(seg_id);
        if (!seg.valid) return false;
        std::size_t local = 0;
        if (!local_of(seg, base, local)) return false;
        if (gran == "word") return move_word(seg, local, fwd, target);
        if (gran == "sentence") return move_sentence(seg, local, fwd, target);
        if (gran == "sentenceboundary") return move_sentenceboundary(seg, local, fwd, target);
        return false;
    }

    bool move_word(const SegText& seg, std::size_t local, bool fwd, Boundary& target) const {
        const std::vector<Run> runs = word_runs(seg);
        if (fwd) {
            if (local >= seg.text.size()) return cross_segment(seg, true, target);
            const Run* space = nullptr;
            for (const Run& run : runs) {
                if (local >= run.begin && local < run.end) {
                    if (run.cls == WClass::Space) {
                        space = &run;
                        break;
                    }
                    // Inside a word-ish run: its end (measured 0->3,
                    // 5->7, 7->8, and each CJK script run's end).
                    return boundary_of_local(seg, run.end, target);
                }
            }
            if (space) {
                // In a space run: skip it and take the next non-space
                // run's end (measured 3->7, 8->12, k's 2->4 over the
                // mark standing alone after the space).
                for (const Run& run : runs) {
                    if (run.begin >= space->end && run.cls != WClass::Space) {
                        return boundary_of_local(seg, run.end, target);
                    }
                }
                return cross_segment(seg, true, target);
            }
            return cross_segment(seg, true, target);
        }
        // Backward: the greatest non-space run start strictly before the
        // position (measured w: 20->17->13->12->9->7->4->0, and from a
        // segment start the previous non-space run's start).
        std::size_t best = 0;
        bool found = false;
        for (const Run& run : runs) {
            if (run.cls == WClass::Space) continue;
            if (run.begin < local) {
                best = run.begin;
                found = true;
            }
        }
        if (!found) return cross_segment(seg, false, target);
        return boundary_of_local(seg, best, target);
    }

    bool same_block_next_start(const SegText& seg, Boundary& target) const {
        const std::size_t id = seg.id;
        if (id + 1 >= segments.size() || segments[id].empty()) return false;
        const std::vector<std::size_t>& next = segments[id + 1];
        if (next.empty()) return false;
        const LayoutBox* blk = lines[next.front()].block;
        if (!blk || blk != lines[segments[id].front()].block) return false;
        if (!segment_edge(segment_text(id + 1), false, target)) return false;
        target = present_line_start(next.front(), target);
        return true;
    }

    bool move_sentence(const SegText& seg, std::size_t local, bool fwd, Boundary& target) const {
        const std::vector<std::size_t> bounds = sentence_boundaries(seg);
        if (fwd) {
            for (std::size_t b : bounds) {
                if (b > local) {
                    if (b == seg.text.size() && same_block_next_start(seg, target)) return true;
                    return boundary_of_local(seg, b, target);
                }
            }
            return cross_segment(seg, true, target);
        }
        std::size_t best = 0;
        bool found = false;
        for (std::size_t b : bounds) {
            if (b < local) {
                best = b;
                found = true;
            }
        }
        if (!found) {
            // From the segment's start: the previous segment's last
            // sentence start (measured s@0 -> w@0, w@0 -> mn@0).
            if (seg.id == 0) return false;
            const SegText prev = segment_text(seg.id - 1);
            const std::vector<std::size_t> pb = sentence_boundaries(prev);
            if (pb.size() < 2) {
                if (pb.empty()) return false;
                return boundary_of_local(prev, pb.front(), target);
            }
            // The last sentence starts at the last boundary before the end.
            return boundary_of_local(prev, pb[pb.size() - 2], target);
        }
        return boundary_of_local(seg, best, target);
    }

    bool move_sentenceboundary(const SegText& seg, std::size_t local, bool fwd, Boundary& target) const {
        const std::vector<std::size_t> bounds = sentence_boundaries(seg);
        if (fwd) {
            // Scan for the next terminator at or after the position and
            // land after it and its trailing spaces (measured s9 -> 17,
            // s16 -> 21; no terminator left stops on the segment end —
            // w@20 does not move — unless <br> or preserved '\n' continues
            // the block, where SB4 places the boundary after the break).
            const std::u16string& t = seg.text;
            std::size_t i = local;
            while (i < t.size()) {
                const char16_t c = t[i];
                if (c == u'.' || c == u'!' || c == u'?') {
                    std::size_t j = i + 1;
                    while (j < t.size() && (t[j] == u'.' || t[j] == u'!' || t[j] == u'?')) ++j;
                    while (j < t.size() && collapsible_space(t[j])) ++j;
                    bool lower_next = false;
                    if (j < t.size()) {
                        const char16_t n = t[j];
                        lower_next = (n >= u'a' && n <= u'z');
                    }
                    if (!lower_next && j != local) {
                        if (j == t.size() && same_block_next_start(seg, target)) return true;
                        return boundary_of_local(seg, j, target);
                    }
                    i = j > i ? j : i + 1;
                    continue;
                }
                ++i;
            }
            if (same_block_next_start(seg, target)) return true;
            if (t.size() != local) return boundary_of_local(seg, t.size(), target);
            return false;
        }
        std::size_t best = 0;
        bool found = false;
        for (std::size_t b : bounds) {
            if (b < local) {
                best = b;
                found = true;
            }
        }
        if (!found) {
            if (seg.id == 0 || segments[seg.id].empty() || segments[seg.id - 1].empty()) return false;
            const LayoutBox* blk = lines[segments[seg.id].front()].block;
            if (!blk || blk != lines[segments[seg.id - 1].front()].block) return false;
            const SegText prev = segment_text(seg.id - 1);
            const std::vector<std::size_t> pb = sentence_boundaries(prev);
            if (pb.empty()) return false;
            return boundary_of_local(prev, pb.size() < 2 ? pb.front() : pb[pb.size() - 2], target);
        }
        return boundary_of_local(seg, best, target);
    }

    bool cross_segment(const SegText& seg, bool fwd, Boundary& target) const {
        const std::size_t id = seg.id;
        if (fwd) {
            if (same_block_next_start(seg, target)) return true;
            if (id + 1 >= segments.size()) return false;
            const std::vector<std::size_t>& next = segments[id + 1];
            if (next.empty()) return false;
            const LayoutBox* blk = lines[next.front()].block;
            if (!blk || !blk->node) return false;
            target = Boundary(blk->node, 0);  // raw, like a char cross
            return true;
        }
        if (id == 0) return false;
        const SegText prev = segment_text(id - 1);
        // word and character cross backward onto the previous segment's
        // visible end; sentence asks for its last sentence start, which
        // move_sentence resolves — here the shared edge is the end.
        return segment_edge(prev, true, target);
    }

    bool move_layout(const Boundary& start, const Boundary& base, bool fwd, const std::string& gran, Boundary& target) const {
        if (!base.node || !base.node->is_text()) return false;
        std::size_t line_id = 0;
        if (!line_of(base, line_id)) return false;
        if (gran == "lineboundary") {
            Boundary edge;
            if (!line_edge(line_id, fwd, edge)) return false;
            if (compare_points(edge, start) == 0) return false;
            target = edge;
            return true;
        }
        if (gran == "paragraphboundary") {
            // The end or the start of the paragraph the caret is in: the
            // last or first line of its segment, never crossing (measured:
            // a caret at a paragraph's end extending forward stays there;
            // a backward extend lands on the text at the line's start,
            // q1/text:0, not the parent point a lineboundary spells).
            const std::size_t seg_id = segment_of_line(line_id);
            if (seg_id >= segments.size() || segments[seg_id].empty()) return false;
            const std::size_t edge_line = fwd ? segments[seg_id].back() : segments[seg_id].front();
            Boundary edge;
            if (!line_edge(edge_line, fwd, edge)) return false;
            if (compare_points(edge, start) == 0) return false;
            target = edge;
            return true;
        }
        float col = 0.0f;
        if (!caret_x(base, col)) return false;
        if (gran == "line") {
            if (fwd) {
                if (line_id + 1 < lines.size()) {
                    if (!map_column(line_id + 1, col, target)) return false;
                    target = present_line_start(line_id + 1, target);
                    return true;
                }
                // Past the last line: the line's visible end (measured
                // h2@0 -> h2@8; a caret already there does not move).
                return line_edge(line_id, true, target) && compare_points(target, base) != 0;
            }
            if (line_id > 0) {
                if (!map_column(line_id - 1, col, target)) return false;
                target = present_line_start(line_id - 1, target);
                return true;
            }
            return line_edge(line_id, false, target) && compare_points(target, base) != 0;
        }
        // paragraph: the next/previous segment's first/last line at col;
        // past either end of the paragraph list the caret stops on the
        // segment's own edge (measured: q4 right -> q4:11, the segment
        // end, not a refusal to move).
        const std::size_t seg_id = segment_of_line(line_id);
        if (fwd) {
            if (seg_id + 1 >= segments.size()) {
                const std::vector<std::size_t>& cur = segments[seg_id];
                if (cur.empty()) return false;
                return line_edge(cur.back(), true, target) && compare_points(target, base) != 0;
            }
            const std::vector<std::size_t>& next = segments[seg_id + 1];
            if (next.empty()) return false;
            if (!map_column(next.front(), col, target)) return false;
            target = present_line_start(next.front(), target);
            return true;
        }
        // The first segment clamps: a backward move from it does not go
        // to its start, it stays (measured: a@3 -> a@3).
        if (seg_id == 0) return false;
        const std::vector<std::size_t>& prev = segments[seg_id - 1];
        if (prev.empty()) return false;
        return map_column(prev.back(), col, target);
    }

    // A landing on the first visible position of a line, at text offset 0,
    // is stored as the position before that text in its parent — extend
    // onto line2 of l reads (l,2) and onto r's first line reads (r,0),
    // the same caret points a collapse would spell as l#2@0 and r@0.
    Boundary present_line_start(std::size_t line_id, const Boundary& target) const {
        if (!target.node || !target.node->is_text() || target.offset != 0) return target;
        Boundary start_edge;
        if (!line_edge(line_id, false, start_edge) || compare_points(start_edge, target) != 0) return target;
        const std::shared_ptr<Node> parent = target.node->parent();
        if (!parent || !parent->is_element()) return target;
        return Boundary(parent, target.node->index_in(*parent));
    }
};

// One modify call: validate outside, then move the focus and either
// collapse (move) or re-anchor (extend). No position ever changes unless
// the movement itself produced one — a clamp is a no-op, canonicalization
// and all (measured: (p,0) extending backward keeps reading (p,0)).
inline void apply_modify(Realm& r, SelectionState& selection, RangeState* range,
                         const std::string& type, const std::string& dir,
                         const std::string& gran) {
    const Boundary focus = selection.focus(*range);
    if (!focus.node) return;
    Ctx ctx(r, focus.node);
    if (!ctx.ok) return;
    // left and right, by granularity (Chromium 158,
    // third_party/blink/.../selection_modifier.cc, and the matrix over
    // nine granularities in the finding): character, word and
    // lineboundary are visual — right steps forward in a left-to-right
    // line and backward in a right-to-left one, left the other way
    // round; sentence, line, paragraph, sentenceboundary,
    // paragraphboundary and documentboundary take right as forward and
    // left as backward whatever the direction is (Blink's branch with
    // the TODO: "Implement all of the above?").
    bool fwd = dir == "forward";
    if (dir == "left" || dir == "right") {
        const bool right = dir == "right";
        if (gran == "character" || gran == "word" || gran == "lineboundary") {
            fwd = ctx.rtl_at(focus) ? !right : right;
        } else {
            fwd = right;
        }
    }
    Boundary target;
    if (type == "move" && gran == "character" && !range->collapsed()) {
        // move + character on a two-ended selection does not step: it
        // collapses onto the document-order end going forward and the
        // start going backward (measured: (w,0)-(w,7) forward reads w@7,
        // backward reads w@0; allp collapses to a@6).
        target = ctx.canonical_move_target(fwd ? range->end : range->start);
        if (compare_points(target, focus) == 0 && range->start.node == range->end.node &&
            range->start.offset == range->end.offset) {
            return;
        }
    } else if (!ctx.move(focus, fwd, gran, target)) {
        return;
    }
    if (type == "move") {
        Boundary landing = ctx.canonical_move_target(target);
        if (gran == "line" || gran == "paragraph") landing = ctx.present(landing);
        selection.range = new_range(r, landing, landing);
        return;
    }
    Boundary anchor = ctx.canonical_anchor(selection.anchor(*range));
    const int cmp = compare_points(anchor, target);
    if (cmp > 0) {
        target = ctx.canonical_move_target(target);
        if (anchor.node && anchor.node->is_text() && anchor.offset == 0 &&
            anchor.node->parent() && anchor.node->parent()->is_element()) {
            anchor = Boundary(anchor.node->parent(), anchor.node->index_in(*anchor.node->parent()));
        }
    }
    selection.range = cmp > 0 ? new_range(r, target, anchor) : new_range(r, anchor, target);
    selection.state()->direction = direction_from(cmp);
}

// The rectangles a range covers, in viewport coordinates (CSSOM View §4).
// A boundary in an `Attr` has no layout, a range whose ends are in different
// trees has nothing to measure, and a document this engine has not laid out
// answers none — all of them empty, as Chromium's answer none.
std::vector<Ctx::RangeRect> range_viewport_rects(Realm& realm, const RangeState& state,
                                                 bool trailing_caret = true) {
    if (is_attribute_boundary(state.start) || is_attribute_boundary(state.end)) return {};
    if (!state.start.node || !state.end.node) return {};
    if (!same_boundary_root(state.start, state.end)) return {};
    Ctx ctx(realm, state.start.node);
    if (!ctx.ok) return {};
    std::vector<Ctx::RangeRect> rects = ctx.range_rects(state.start, state.end, trailing_caret);
    // The browser's rect edges are LayoutUnits: a rect's left edge floors to
    // 1/64 px and its right edge ceils, and a zero-width one floors its x to
    // the unit as a left edge does (measured against Chromium 158: the `cd`
    // of `abcd`, a range from offset 1, is 19.28 wide — 28.91 − 9.63 — where
    // the whole node's rect of the same two letters is 19.27; a caret between
    // glyphs of `abcd` floors — 9.625 at offset 1, 28.890625 at offset 3 —
    // where a rounded one would answer a hundredth higher on both).
    for (Ctx::RangeRect& rect : rects) {
        if (rect.width == 0.0f) {
            rect.x = std::floor(rect.x * 64.0f) / 64.0f;
        } else {
            const float right = std::ceil((rect.x + rect.width) * 64.0f) / 64.0f;
            rect.x = std::floor(rect.x * 64.0f) / 64.0f;
            rect.width = right - rect.x;
        }
        const float bottom = std::ceil((rect.y + rect.height) * 64.0f) / 64.0f;
        rect.y = std::floor(rect.y * 64.0f) / 64.0f;
        rect.height = bottom - rect.y;
    }
    return rects;
}

JsValue rect_object(Realm& realm, const Ctx::RangeRect& rect) {
    return js_construct(realm.ctor("DOMRect"),
                        {num(rect.x), num(rect.y), num(rect.width), num(rect.height)});
}

JsValue range_client_rect_list(Realm& realm, const RangeState& state) {
    std::vector<JsValue> out;
    for (const Ctx::RangeRect& rect : range_viewport_rects(realm, state)) {
        out.push_back(rect_object(realm, rect));
    }
    return JsValue::make_array(out);
}

JsValue range_bounding_client_rect(Realm& realm, const RangeState& state) {
    // The union leaves out the trailing caret a client rect list may carry.
    const std::vector<Ctx::RangeRect> rects = range_viewport_rects(realm, state, false);
    if (rects.empty()) return rect_object(realm, Ctx::RangeRect{});
    float left = rects.front().x;
    float top = rects.front().y;
    float right = left + rects.front().width;
    float bottom = top + rects.front().height;
    for (const Ctx::RangeRect& rect : rects) {
        left = std::min(left, rect.x);
        top = std::min(top, rect.y);
        right = std::max(right, rect.x + rect.width);
        bottom = std::max(bottom, rect.y + rect.height);
    }
    return rect_object(realm, Ctx::RangeRect{left, top, right - left, bottom - top});
}

} // namespace sel_modify

void setup_selection(Iface& I) {
    I.getter("rangeCount", [](Realm&) { return num(this_selection().state() ? 1 : 0); });
    I.getter("isCollapsed", [](Realm&) {
        RangeState* range = this_selection().state();
        return boolean(!range || range->collapsed());
    });
    I.getter("type", [](Realm&) {
        RangeState* range = this_selection().state();
        return str(!range ? "None" : (range->collapsed() ? "Caret" : "Range"));
    });
    I.getter("anchorNode", [](Realm& r) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        return range ? boundary_container(r, selection.anchor(*range)) : null();
    });
    I.getter("anchorOffset", [](Realm&) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        return num(range ? static_cast<double>(selection.anchor(*range).offset) : 0);
    });
    I.getter("focusNode", [](Realm& r) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        return range ? boundary_container(r, selection.focus(*range)) : null();
    });
    I.getter("focusOffset", [](Realm&) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        return num(range ? static_cast<double>(selection.focus(*range).offset) : 0);
    });
    I.getter("direction", [](Realm&) {
        RangeState* range = this_selection().state();
        // Read exactly as stored: a cross-tree setBaseAndExtent leaves its
        // comparison on the collapsed range it collapses onto (measured
        // d15-d25c — direction reads "backward" or "forward" on a caret
        // made that way), so this is not masked by collapsed-ness.
        if (!range) return str("none");
        switch (range->direction) {
        case SelectionDirection::backward: return str("backward");
        case SelectionDirection::forward: return str("forward");
        default: return str("none");
        }
    });
    I.method("getRangeAt", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Selection.getRangeAt");
        SelectionState& selection = this_selection();
        if (to_ulong(args[0]) != 0 || !selection.state()) {
            throw_dom(r, "IndexSizeError", "The index is not a valid range index.");
        }
        return selection.range;
    });
    I.method("addRange", 1, [](Realm&, Args args) {
        require_args(args, 1, "Selection.addRange");
        SelectionState& selection = this_selection();
        if (!state_of<RangeState>(args[0])) js_throw_type_error("Failed to execute 'addRange' on 'Selection': parameter 1 is not of type 'Range'.");
        if (!selection.state()) {
            selection.range = args[0];
            // An adopted range points the way its ends are ordered: adding
            // back the range of a backwards selection reads forward
            // (measured b4), a caret none.
            if (RangeState* adopted = state_of<RangeState>(selection.range)) {
                adopted->direction = direction_of(adopted->start, adopted->end);
            }
        }
        return undefined();
    });
    I.method("removeRange", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Selection.removeRange");
        SelectionState& selection = this_selection();
        if (!selection.state() || !strict_equals(selection.range, args[0])) {
            throw_dom(r, "NotFoundError", "The range is not part of the selection.");
        }
        selection.range = JsValue();
        return undefined();
    });
    I.method("removeAllRanges", 0, [](Realm&, Args) {
        SelectionState& selection = this_selection();
        selection.range = JsValue();
        return undefined();
    });
    I.alias("empty", "removeAllRanges");
    I.method("collapse", 1, [](Realm& r, Args args) {
        SelectionState& selection = this_selection();
        if (js_arg(args, 0).is_nullish()) {
            selection.range = JsValue();
            return undefined();
        }
        auto node = range_node_argument(args, 0, "Selection.collapse");
        const std::size_t offset = to_ulong(js_arg(args, 1));
        if (offset > node_length(*node)) throw_dom(r, "IndexSizeError", "The offset is larger than the node's length.");
        // A node outside the document's tree is ignored, and the offset is
        // looked at first (measured c3, c4; c12 shows the offset error
        // comes before the ignore, c5 and c6 that an empty selection does
        // not change it).
        if (!in_document_tree(node, r.document)) return undefined();
        // new_range makes this a caret: no direction (measured d2).
        selection.range = new_range(r, {node, offset}, {node, offset});
        return undefined();
    });
    I.alias("setPosition", "collapse");
    I.method("collapseToStart", 0, [](Realm& r, Args) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        if (!range) throw_dom(r, "InvalidStateError", "There is no selection.");
        // A NEW Range: the selection stops tracking the one script holds —
        // both references report getRangeAt(0) !== r after this (measured
        // b1), where collapsing the held Range in place read === r.
        const Boundary start = range->start;
        selection.range = new_range(r, start, start);
        return undefined();
    });
    I.method("collapseToEnd", 0, [](Realm& r, Args) {
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        if (!range) throw_dom(r, "InvalidStateError", "There is no selection.");
        // Like collapseToStart: a NEW Range, not the held one (measured b2).
        const Boundary end = range->end;
        selection.range = new_range(r, end, end);
        return undefined();
    });
    I.method("selectAllChildren", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Selection.selectAllChildren");
        SelectionState& selection = this_selection();
        auto node = range_node_argument(args, 0, "Selection.selectAllChildren");
        // A node outside the document's tree is ignored (measured c9);
        // a shadow tree counts as being in it (d14, c18).
        if (!in_document_tree(node, r.document)) return undefined();
        // new_range reads the direction: none for an empty element (d14),
        // forward for one with children (c15).
        selection.range = new_range(r, {node, 0}, {node, node->children().size()});
        return undefined();
    });
    I.method("setBaseAndExtent", 4, [](Realm& r, Args args) {
        require_args(args, 4, "Selection.setBaseAndExtent");
        SelectionState& selection = this_selection();
        Boundary anchor{range_node_argument(args, 0, "Selection.setBaseAndExtent"), to_ulong(args[1])};
        Boundary focus{range_node_argument(args, 2, "Selection.setBaseAndExtent"), to_ulong(args[3])};
        if (anchor.offset > node_length(*anchor.node) || focus.offset > node_length(*focus.node)) {
            throw_dom(r, "IndexSizeError", "An offset is larger than its node's length.");
        }
        // Both ends must be in the document's tree — a shadow tree counts,
        // a detached one does not; anything else is ignored, and the
        // offsets are checked first (measured c1, c2, c11 for the ignore,
        // c13, c14, c16 that the offset error comes before it).
        if (!in_document_tree(anchor.node, r.document) || !in_document_tree(focus.node, r.document)) {
            return undefined();
        }
        if (root_of(anchor.node) == root_of(focus.node)) {
            const int cmp = compare_points(anchor, focus);
            selection.range = cmp > 0 ? new_range(r, focus, anchor) : new_range(r, anchor, focus);
            // Equal points make a caret with no direction (measured a22);
            // backwards keeps its bit (the old direction model).
            selection.state()->direction = direction_from(cmp);
            return undefined();
        }
        // Cross-tree: the pair cannot be held as one range. Chromium
        // collapses onto whichever end comes later in composed order and
        // keeps the raw comparison of base and extent as the direction —
        // a caret that still reads "backward" or "forward" (measured
        // d7, d8, d15, d16, d18, d19, d21, d22b, d22c, d25a-c).
        const int cmp = composed_compare(anchor, focus);
        const Boundary& later = cmp > 0 ? anchor : focus;
        selection.range = new_range(r, later, later);
        selection.state()->direction = direction_from(cmp);
        return undefined();
    });
    // The half of setBaseAndExtent that moves one end: extend(node, offset)
    // puts the focus at (node, offset) and leaves the anchor where it is
    // (Selection API §5.6.6), which is what shift-click and a keyboard
    // extension do — so it keeps whichever end the direction model calls the
    // anchor and stores the range in document order with the direction set
    // from where the focus landed, as setBaseAndExtent does. The offset
    // is an optional argument: it defaults to 0, so the method's length is
    // one, as both references report (measured 8 December 2026 — the row's
    // line for `extend(b)` with no offset was this arity error). The checks
    // run in the order the references run them: a node outside the
    // document's tree — a detached one, though a shadow tree hanging off a
    // host that is in it counts (measured d17, d20, d23) — is ignored
    // before anything else, even on an empty selection (both references
    // return without effect there, and c17 shows a bad offset on such a
    // node is ignored too); only then does an empty selection throw
    // InvalidStateError; a doctype cannot be a boundary point, so it
    // throws InvalidNodeTypeError before the offset is even looked at; and
    // an offset past the end is IndexSizeError, as collapse's is — for a
    // shadow node as well (d23). What happens then depends on where the
    // focus is: across a tree boundary from the anchor Chromium collapses
    // onto the new focus, directionless (measured d9, d17, d20); within
    // one tree the range is stored in document order and the direction
    // read from the comparison (equal points make a caret — a23, a24).
    I.method("extend", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Selection.extend");
        auto node = range_node_argument(args, 0, "Selection.extend");
        // Step 1: a node outside the document's tree is ignored — shadow
        // trees included, detached ones not (see in_document_tree).
        if (!in_document_tree(node, r.document)) return undefined();
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        if (!range) {
            throw_dom(r, "InvalidStateError", "This Selection object doesn't have any Ranges.");
        }
        if (node->is_document_type()) {
            throw_dom(r, "InvalidNodeTypeError", "The node provided is a doctype.");
        }
        const std::size_t offset = to_ulong(js_arg(args, 1)); // absent: 0
        if (offset > node_length(*node)) {
            throw_dom(r, "IndexSizeError", "The offset is larger than the node's length.");
        }
        const Boundary focus{node, offset};
        const Boundary anchor = selection.anchor(*range);
        if (root_of(anchor.node) != root_of(node)) {
            // Cross-tree: the pair cannot be held as one range — collapse
            // onto the new focus, with no direction (measured d9, d17,
            // d20).
            selection.range = new_range(r, focus, focus);
            return undefined();
        }
        const int cmp = compare_points(anchor, focus);
        selection.range = cmp > 0 ? new_range(r, focus, anchor) : new_range(r, anchor, focus);
        selection.state()->direction = direction_from(cmp);
        return undefined();
    });
    I.method("containsNode", 1, [](Realm&, Args args) {
        require_args(args, 1, "Selection.containsNode");
        RangeState* range = this_selection().state();
        if (!range) return boolean(false);
        auto node = range_node_argument(args, 0, "Selection.containsNode");
        if (root_of(node) != root_of(range->start.node)) return boolean(false);
        if (!to_bool(js_arg(args, 1))) return boolean(contained(*range, node));
        // Partly inside: the selection starts before the node ends and ends
        // after it starts.
        return boolean(compare_points(range->start, {node, node_length(*node)}) <= 0 &&
                       compare_points(range->end, {node, 0}) >= 0);
    });
    I.method("deleteFromDocument", 0, [](Realm& r, Args) {
        if (RangeState* range = this_selection().state()) {
            Boundary after = range->start;
            process_contents(r, range->start, range->end, ContentsMode::Delete, &after);
            range->start = range->end = after;
            // What the selection held is gone: a caret, no direction
            // (measured a10).
            range->direction = direction_of(range->start, range->end);
        }
        return undefined();
    });
    I.method("toString", 0, [](Realm&, Args) {
        RangeState* range = this_selection().state();
        return str(range ? range_text(*range) : std::string());
    });
    // Selection.prototype.modify (phase 1064): Chromium reads all three
    // arguments through ToString and ASCIILowercase and never throws — an
    // invalid enum (including the missing argument's "undefined"), a
    // "none" direction, an empty selection and the always-no-op
    // heading/wordboundary granularities all leave the selection exactly
    // as it was; anything else moves the focus by the measured
    // granularity and either collapses (move) or re-anchors (extend).
    // The measured tables live in docs/findings/1064.
    I.method("modify", 0, [](Realm& r, Args args) {
        std::string type = to_str(js_arg(args, 0));
        std::string direction = to_str(js_arg(args, 1));
        std::string granularity = to_str(js_arg(args, 2));
        auto ascii_lower = [](std::string& text) {
            for (char& c : text) {
                if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            }
        };
        ascii_lower(type);
        ascii_lower(direction);
        ascii_lower(granularity);
        if (type != "move" && type != "extend") return undefined();
        if (direction == "none") return undefined();  // measured: a none direction never moves
        if (direction != "forward" && direction != "backward" &&
            direction != "left" && direction != "right") return undefined();
        if (granularity != "character" && granularity != "word" && granularity != "sentence" &&
            granularity != "line" && granularity != "paragraph" && granularity != "heading" &&
            granularity != "lineboundary" && granularity != "sentenceboundary" &&
            granularity != "paragraphboundary" && granularity != "wordboundary" &&
            granularity != "documentboundary") {
            return undefined();
        }
        SelectionState& selection = this_selection();
        RangeState* range = selection.state();
        if (!range) return undefined();
        if (granularity == "heading" || granularity == "wordboundary") return undefined();
        sel_modify::apply_modify(r, selection, range, type, direction, granularity);
        return undefined();
    });
}

} // namespace

JsValue selection_object(Realm& realm) {
    if (!realm.window.is_object() || !realm.document || !browsing_realm_of(*realm.document)) return null();
    return cached(realm.window, "selection", [&]() { return realm.make("Selection", std::make_shared<SelectionState>()); });
}

bool plain_editable(const Element& host) {
    const auto* attr = host.attribute("contenteditable");
    const auto& tag = host.tag_name();
    if (!attr || host.is_foreign() || tag == "input" || tag == "textarea" || tag == "select" || tag == "button") return false;
    const auto value = ascii_lower(*attr);
    return (value.empty() || value == "true" || value == "plaintext-only") &&
           (host.children().empty() || (host.children().size() == 1 && host.first_child()->is_text()));
}

bool select_edit_text(Element& host, bool all) {
    Realm* r = realm_if_any(host);
    if (!r || !plain_editable(host)) return false;
    JsIntrinsics::set_current(r->intrinsics);
    JsScriptScope scope;
    auto* selection = state_of<SelectionState>(selection_object(*r));
    if (!selection) return false;
    auto node = host.first_child();
    if (!node) node = host.shared_from_this();
    size_t end = node_length(*node);
    // new_range reads the direction: forwards for a range with something
    // in it, none for an empty host.
    selection->range = new_range(*r, {node, all ? 0 : end}, {node, end});
    return true;
}

bool edit_selected_text(Element& host, const std::string& inserted, bool backspace) {
    Realm* r = realm_if_any(host);
    if (!r || !plain_editable(host)) return false;
    JsIntrinsics::set_current(r->intrinsics);
    JsScriptScope scope;
    auto send = [&](const char* type, bool cancelable) {
        auto ev = make_event(*r, "InputEvent", type, true, cancelable, {
            {"inputType", str(backspace ? "deleteContentBackward" : "insertText")},
            {"data", backspace ? null() : str(inserted)}}, true);
        return dispatch(*r, wrap(*r, host), ev, true);
    };
    if (!send("beforeinput", true)) return true;
    // A beforeinput listener can cancel, move focus/selection or replace nodes.
    if (!plain_editable(host) || !host.is_connected() || host.owner_document()->focused_element().get()!=&host) return false;
    auto* selection = state_of<SelectionState>(selection_object(*r));
    if (!selection) return false;
    auto* range = selection->state();
    auto node = host.first_child();
    auto units = node ? units_of(*node) : std::u16string();
    auto offset = [&](const Boundary& b) -> std::optional<size_t> {
        if (node && b.node == node && b.offset <= units.size()) return b.offset;
        if (b.node.get() == &host && b.offset <= host.children().size()) return b.offset ? units.size() : 0;
        return {}; // never edit a range outside the focused host
    };
    if (!range) return false;
    auto start = offset(range->start), end = offset(range->end);
    if (!start || !end || *start > *end) return false;
    if (backspace && *start == *end) {
        if (!*start) return true;
        --*start;
        if (*start && units[*start]>=0xdc00 && units[*start]<=0xdfff &&
            units[*start-1]>=0xd800 && units[*start-1]<=0xdbff) --*start;
    }
    auto addition = js_utf8_to_utf16(inserted);
    units.replace(*start, *end-*start, addition);
    if (node) {
        live_note_data_replaced(*node, *start, *end-*start, addition.size());
        store_character_data(*node, js_utf16_to_utf8(units));
    } else {
        set_text_content(host, inserted);
        node = host.first_child();
    }
    Boundary caret{node ? node : host.shared_from_this(), *start+addition.size()};
    // A caret: new_range gives it no direction.
    selection->range = new_range(*r, caret, caret);
    send("input", false);
    return true;
}

/// document.createRange(), createTreeWalker() and createNodeIterator().
JsValue create_range(Realm& realm, const std::shared_ptr<Node>& document) {
    return new_range(realm, {document, 0}, {document, 0});
}

JsValue create_traversal(Realm& realm, bool iterator, const std::shared_ptr<Node>& root, uint32_t what_to_show,
                         const JsValue& filter) {
    auto state = std::make_shared<TraversalState>();
    state->realm = &realm;
    state->root = root;
    state->what_to_show = what_to_show;
    state->filter = filter_value(filter);
    state->current = root;
    state->reference = root;
    state->is_iterator = iterator;
    if (iterator) {
        LivePart& live = realm.part<LivePart>();
        live.before_adding();
        live.iterators.push_back(state);
    }
    return realm.make(iterator ? "NodeIterator" : "TreeWalker", state);
}

// ---------------------------------------------------------------------------
// Following the tree (DomLive.hpp)
// ---------------------------------------------------------------------------

namespace {

LivePart* live_part_for(const Node& node) {
    Realm* realm = realm_if_any(node);
    if (!realm || !realm->alive) return nullptr;
    LivePart* live = realm->find_part<LivePart>();
    return live && !(live->ranges.empty() && live->iterators.empty()) ? live : nullptr;
}

// Every boundary of every range that is still alive. Ranges the collector
// has freed since the last time are dropped from the list here, so that a
// page that made a hundred thousand of them pays for that once and not at
// every change to the tree afterwards.
template <typename Fn> void each_boundary(LivePart& live, Fn&& fn) {
    bool freed = false;
    for (const auto& entry : live.ranges) {
        if (auto range = entry.lock()) {
            const Boundary before_start = range->start, before_end = range->end;
            fn(range->start);
            fn(range->end);
            // A range the tree moved, and that ends up a caret, has no
            // direction left (measured a25: deleting the rest of a
            // backwards selection reads "none"). A range that stays
            // two-ended keeps its direction (a26, suite 911).
            const bool moved = before_start.node != range->start.node || before_start.offset != range->start.offset ||
                               before_end.node != range->end.node || before_end.offset != range->end.offset;
            if (moved && range->collapsed()) range->direction = SelectionDirection::none;
        } else {
            freed = true;
        }
    }
    if (freed) LivePart::tidy(live.ranges);
}

// The top of the tree `node` is in. After a removal that is the removed node
// for everything that was under it, which is how "was this inside what went
// away" is asked with one walk up and no walk down.
const Node* top_of(const Node& node) {
    const Node* top = &node;
    std::shared_ptr<Node> hold;
    while (auto parent = top->parent()) {
        hold = parent;
        top = hold.get();
    }
    return top;
}

bool one_of(const NodeVector& nodes, const Node* node) {
    for (const auto& candidate : nodes) {
        if (candidate.get() == node) return true;
    }
    return false;
}

} // namespace

void live_note_children_changed(Node& parent, const NodeVector& added, const NodeVector& removed,
                                const std::shared_ptr<Node>& previous, const std::shared_ptr<Node>& next) {
    LivePart* live = live_part_for(parent);
    if (!live) return;
    const std::shared_ptr<Node> self = parent.shared_from_this();
    // The index where it happened. Found only when something asks: it is a
    // search among the siblings, and most changes concern no range at all.
    std::size_t index = 0;
    bool have_index = false;
    auto where = [&]() {
        if (!have_index) index = previous ? previous->index_in(parent) + 1 : 0;
        have_index = true;
        return index;
    };

    if (!removed.empty()) {
        each_boundary(*live, [&](Boundary& boundary) {
            // Attr is a valid Range container, but it is not connected to
            // this node tree and is never moved by child-list mutations.
            if (!boundary.node) return;
            if (boundary.node.get() == &parent) {
                // A step back for each child removed before it, and never
                // further back than where they were.
                if (boundary.offset > 0 && boundary.offset > where()) {
                    const std::size_t stepped = boundary.offset > removed.size() ? boundary.offset - removed.size() : 0;
                    boundary.offset = std::max(where(), stepped);
                }
            } else if (one_of(removed, top_of(*boundary.node))) {
                boundary = Boundary{self, where()};
            }
        });
        bool freed = false;
        for (const auto& entry : live->iterators) {
            auto iterator = entry.lock();
            if (!iterator) freed = true;
            if (!iterator || !iterator->reference || !iterator->root) continue;
            if (!one_of(removed, top_of(*iterator->reference))) continue;
            // Only what was removed from inside the iterator's root concerns it.
            if (!is_inclusive_ancestor(*iterator->root, parent)) continue;
            if (iterator->before_reference) {
                // On to the first node after what was removed, if the root has one.
                std::shared_ptr<Node> following = next;
                for (std::shared_ptr<Node> at = self; !following && at && at != iterator->root; at = at->parent()) {
                    following = at->next_sibling();
                }
                if (following) {
                    iterator->reference = following;
                    continue;
                }
                iterator->before_reference = false;
            }
            // Back to the last node before it.
            std::shared_ptr<Node> last = previous;
            while (last && !last->children().empty()) last = last->children().back();
            iterator->reference = last ? last : self;
        }
        if (freed) LivePart::tidy(live->iterators);
    }
    if (!added.empty()) {
        each_boundary(*live, [&](Boundary& boundary) {
            if (boundary.node.get() == &parent && boundary.offset > 0 && boundary.offset > where()) {
                boundary.offset += added.size();
            }
        });
    }
}

void live_note_data_replaced(Node& node, std::size_t offset, std::size_t count, std::size_t added) {
    LivePart* live = live_part_for(node);
    if (!live) return;
    each_boundary(*live, [&](Boundary& boundary) {
        if (boundary.node.get() != &node || boundary.offset <= offset) return;
        // Inside what is replaced: to its start. After it: moved by the difference.
        if (boundary.offset <= offset + count) boundary.offset = offset;
        else boundary.offset = boundary.offset - count + added;
    });
}

void live_note_data_set(Node& node) {
    LivePart* live = live_part_for(node);
    if (!live) return;
    each_boundary(*live, [&](Boundary& boundary) {
        if (boundary.node.get() == &node) boundary.offset = 0;
    });
}

void live_note_text_split(Node& node, std::size_t offset, const std::shared_ptr<Node>& tail) {
    LivePart* live = live_part_for(node);
    if (!live) return;
    const std::shared_ptr<Node> parent = node.parent();
    std::size_t after = 0;
    bool have_after = false;
    each_boundary(*live, [&](Boundary& boundary) {
        if (boundary.node.get() == &node) {
            if (boundary.offset > offset) {
                boundary.node = tail;
                boundary.offset -= offset;
            }
        } else if (parent && boundary.node == parent) {
            // Just after the node that was split is now after both halves.
            // (Inserting the second half moved the boundaries further on.)
            if (!have_after) after = node.index_in(*parent) + 1;
            have_after = true;
            if (boundary.offset == after) ++boundary.offset;
        }
    });
}

void live_note_text_merged(Node& gone, const std::shared_ptr<Node>& into, std::size_t length) {
    LivePart* live = live_part_for(gone);
    if (!live) return;
    const std::shared_ptr<Node> parent = gone.parent();
    std::size_t index = 0;
    bool have_index = false;
    each_boundary(*live, [&](Boundary& boundary) {
        if (boundary.node.get() == &gone) {
            boundary.node = into;
            boundary.offset += length;
        } else if (parent && boundary.node == parent) {
            if (!have_index) index = gone.index_in(*parent);
            have_index = true;
            if (boundary.offset == index) boundary = Boundary{into, length};
        }
    });
}

void register_traversal_interfaces() {
    register_interface({"NodeFilter", nullptr, setup_node_filter, nullptr, 0, nullptr});
    register_interface({"TreeWalker", nullptr, setup_tree_walker, nullptr, 0, nullptr});
    register_interface({"NodeIterator", nullptr, setup_node_iterator, nullptr, 0, nullptr});
    register_interface({"AbstractRange", nullptr, nullptr, nullptr, 0, nullptr});
    register_interface({"Range", "AbstractRange", setup_range, construct_range, 0, nullptr});
    register_interface({"Selection", nullptr, setup_selection, nullptr, 0, nullptr});
}

} // namespace dom
} // namespace litebird
