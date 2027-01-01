#pragma once

// The DOM as a script sees it.
//
// The C++ tree (Node, Element, Document) knows nothing about scripts. This
// layer shows it to them the way the DOM and HTML standards describe:
//
//   - Every node has one script object per realm, for as long as a script can
//     reach it: `document.body === document.body`, and a property a script
//     puts on an element is still there the next time it finds the element.
//   - What a node can do comes from its interface. An interface is a
//     prototype object: `div` is an HTMLDivElement, whose prototype is
//     HTMLElement.prototype, then Element, Node, EventTarget. Members are
//     accessors and methods on those prototypes, so `instanceof`, subclassing,
//     `Object.getOwnPropertyDescriptor(Node.prototype, "textContent")` and
//     patching a prototype all work as they do in a browser.
//   - Misuse throws what the standard says: a TypeError for a wrong receiver
//     or a missing argument, a DOMException with the right name for a request
//     the tree cannot satisfy.
//
// How an object is tied to a node
// -------------------------------
// The object is an ordinary JsObject whose `dom_node` is the node: the object
// owns the node. The node points back with a plain pointer
// (Node::script_object), cleared when the collector frees the object. One rule
// holds throughout: a node that has an object, its parent has one too. An
// object keeps the objects of its parent and children alive (see trace_node in
// DomBindings.cpp), so holding any node of a tree keeps every object of that
// tree, and nothing a script stored on them is lost while it can still get
// there.
//
// Host objects that are not nodes (events, lists, style declarations, the
// window) carry their C++ state as the object's JsExotic. Bindings recognise
// them by the dynamic type of that state, never by a property a script could
// set.
//
// Realms
// ------
// One Realm per interpreter: its interface prototypes, its window, its custom
// element definitions. Prototypes are built the first time they are needed,
// so an interpreter that never touches the DOM pays nothing for it.

#include "litebird/dom/Comment.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/net/UrlParser.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <unordered_map>
#include <vector>

namespace litebird {

class JsEnvironment;
class JsInterpreter;
struct ResourceRequestContext;

namespace dom {

using Args = const std::vector<JsValue>&;

struct Realm;
class Iface;

/// Enough of media queries for the questions scripts ask at start-up: the
/// window is a 1024x768 screen in light mode with a mouse. One evaluator for
/// every reader — `window.matchMedia`, a `@media` rule, and a stylesheet's
/// `media` list — so the three cannot drift apart (Phase 857).
bool evaluate_media_query(const std::string& query, const Document* doc = nullptr, bool hover_is_none = false);

/// A media query list as CSSOM §4.2 serialises it, which is what a `MediaList`'s
/// `mediaText`, `matchMedia`'s `media` and a `@media` rule's prelude read back
/// as: each alternative canonical — lowercased, one space where whitespace
/// stands, a feature's colon written `feature: value`, a group left open in
/// the source closed where the source ends — and joined with `", "`. An
/// alternative that is empty, and one that does not parse, serialise as
/// `not all` (Media Queries 4 §3.1); the list that is empty or all whitespace
/// is the empty string. Chromium 158 answers so on the 32 alternatives of
/// `docs/phases/1212-...`'s sibling probe and the 22 of the parser's own.
std::string serialize_media_query_list(const std::string& text);

/// The alternatives `serialize_media_query_list` joins: what a `MediaList`'s
/// `length` counts and its `item(i)` answers.
std::vector<std::string> serialize_media_query_list_items(const std::string& text);


// ---------------------------------------------------------------------------
// Interfaces
// ---------------------------------------------------------------------------

/// One interface: its name, what it inherits from, how its prototype is
/// filled in and what `new` does. The definitions are a table that is the same
/// for every realm; each realm builds its own objects from it.
struct InterfaceDef {
    const char* name;
    /// Null for an interface that inherits from Object only.
    const char* parent;
    /// Defines the members on the prototype and the statics on the constructor.
    void (*setup)(Iface&);
    /// `new Name(...)`. `derived` is the object a subclass constructor is
    /// building when this runs as `super(...)`: the result must be that same
    /// object. Null here means the interface cannot be constructed by script.
    JsValue (*construct)(Realm&, const InterfaceDef&, Args, const JsValue* derived);
    /// The constructor's `length`.
    int length;
    /// Another global name for the same constructor (`webkitURL` style
    /// aliases, `HTMLDocument`). Null for none.
    const char* alias;
    /// For families of interfaces that share one setup and one constructor
    /// (the event classes): what tells them apart.
    const void* data{nullptr};
};

void register_interface(const InterfaceDef& def);
const InterfaceDef* find_interface(const std::string& name);
/// The interface name a global identifier stands for, following aliases.
const InterfaceDef* find_interface_or_alias(const std::string& name);

/// State a part of the bindings keeps per realm (the window's history, the
/// custom element definitions, the active mutation observers).
struct RealmPart {
    virtual ~RealmPart() = default;
    /// Reports the values the part holds to the collector. Parts are not
    /// cells, so what they hold is alive anyway; this exists for parts that
    /// hold nodes and must keep those nodes' script objects.
    virtual void trace(Heap&) {}
};

struct Realm {
    uint64_t id{0};
    /// False once the interpreter that owned the realm is gone. Functions
    /// made for the realm still exist then; they do nothing.
    bool alive{true};
    JsIntrinsics* intrinsics{nullptr};

    /// The global object when the realm has a window; undefined otherwise.
    JsValue window;
    /// The document the window shows.
    std::shared_ptr<Document> document;

    /// Custom element reactions (connectedCallback and the others) do not
    /// run in the middle of the operation that causes them: they wait until
    /// the DOM method or setter the script called returns. `api_depth`
    /// counts those calls in progress, `reactions_queued` what waits.
    int api_depth{0};
    std::size_t reactions_queued{0};
    std::weak_ptr<JsEnvironment> global_scope;

    /// The prototype of `name`, built on first use together with those it
    /// inherits from. Throws when there is no such interface.
    JsObject* proto(const std::string& name);
    /// Its constructor.
    JsValue ctor(const std::string& name);
    bool has_proto(const std::string& name) const { return protos.count(name) != 0; }

    /// A new object of interface `name` carrying `state`. With `derived`
    /// (see InterfaceDef::construct) that object is used instead of a new one.
    JsValue make(const char* name, std::shared_ptr<JsExotic> state = nullptr, const JsValue* derived = nullptr);

    template <typename T> T& part() {
        auto& slot = parts[std::type_index(typeid(T))];
        if (!slot) slot = std::make_unique<T>();
        return static_cast<T&>(*slot);
    }
    template <typename T> T* find_part() {
        auto it = parts.find(std::type_index(typeid(T)));
        return it == parts.end() ? nullptr : static_cast<T*>(it->second.get());
    }

    std::unordered_map<std::string, JsValue> protos;
    std::unordered_map<std::string, JsValue> ctors;
    std::unordered_map<std::type_index, std::unique_ptr<RealmPart>> parts;
};

/// The realm of `intrinsics`, made on first use.
Realm& realm_of(JsIntrinsics& intrinsics);
/// The realm of the interpreter running on this thread.
Realm& current_realm();
/// The live realm with this id, or null.
Realm* find_realm(uint64_t id);

/// Every realm the engine still holds, in the order they were made, for the
/// questions a *value* asks rather than a realm: "is this object the global
/// object of some realm?" is the first of them, because a frame's window is a
/// window and `source` takes any of them (finding 1076).
std::vector<Realm*> live_realms();
/// The realm whose objects `node` and its tree belong to: the one that made
/// its script object, else its document's, else the current one.
Realm& realm_for_node(const Node& node);
/// The same without the last resort: null for a node that belongs to no
/// realm. What the tree's hooks use, which must never make a realm.
Realm* realm_if_any(const Node& node);
/// Ends a realm: called when its interpreter is destroyed.
void shutdown_realm(JsIntrinsics& intrinsics);
/// An HTML canvas's drawing lifetime follows its current document, not the
/// realm of a borrowed operation. Offscreen contexts are independent.
void discard_canvas_document(const Document& document);

/// Gives a realm its window: `global` becomes a Window showing `document`.
/// `scope` is the global scope, whose variables are the window's properties.
void attach_window(Realm& realm, const JsValue& global, const std::shared_ptr<Document>& document,
                   const std::shared_ptr<JsEnvironment>& scope);

// ---------------------------------------------------------------------------
// Nodes and their objects
// ---------------------------------------------------------------------------

/// The script object of `node` in `realm`; JavaScript null for no node.
JsValue wrap(Realm& realm, const std::shared_ptr<Node>& node);
inline JsValue wrap(Realm& realm, Node& node) { return wrap(realm, node.shared_from_this()); }
/// The node `value` is the object of, or null.
inline Node* node_ptr(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val) return nullptr;
    return value.object_val->dom_node.get();
}
inline std::shared_ptr<Node> node_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val) return nullptr;
    return value.object_val->dom_node;
}
std::shared_ptr<Element> element_of(const JsValue& value);
/// For a state object's trace(): keeps the script object of a node it holds.
void trace_node(Heap& heap, const Node* node);
/// The name of the interface an element, text node, ... is an instance of.
std::string interface_for(const Node& node);
/// An element's namespace URI; empty for an element in no namespace.
std::string namespace_uri_of(const Element& element);
/// Its name with the prefix it was created with: "svg:rect".
std::string qualified_name(const Element& element);
/// A new element as `createElementNS(ns, qualified)` makes it: in any
/// namespace or none, the name as written. `ns` is the argument itself
/// (null and "" both mean no namespace).
std::shared_ptr<Element> create_element_ns(Realm& realm, Document& document, const JsValue& ns,
                                           const std::string& qualified);
/// The interface of an HTML element by its tag ("HTMLDivElement").
const char* html_interface_for_tag(const std::string& tag);

inline bool is_html_element(const Node& node, const char* tag) {
    return node.is_element() && !static_cast<const Element&>(node).is_foreign() &&
           static_cast<const Element&>(node).tag_name() == tag;
}
/// Declares `bool name(const Node&)`: true for the HTML element `tag`.
#define LITEBIRD_DOM_TAG(name, tag) \
    inline bool name(const Node& node) { return ::litebird::dom::is_html_element(node, tag); }

/// `scrollWidth`/`scrollHeight` of an element, in its own CSS pixels: the
/// scrollable overflow, rounded to nearest and divided by the zoom the box was
/// laid out at (Phases 1295 and 1355). One definition, so a scroll offset — an
/// element's or the document's — clamps against exactly what the getters answer.
struct ScrollArea {
    float width;
    float height;
};
ScrollArea scroll_area(const Element& element);

/// A horizontal scroll offset, clamped to what a box can scroll — on the side
/// its writing direction runs to. A left-to-right scroller moves rightward from
/// zero, `[0, limit]`; a right-to-left one moves **leftward** from zero, into
/// `[-limit, 0]`, so `100` stays `0` and `-100` is `-100` (CSSOM View §7;
/// Chromium 158, 27 December 2026). A value that is not a number is `0`.
double clamp_scroll_offset(double want, double limit, bool leftward);

/// Whether this box's own computed `direction` is `rtl` — the box that decides
/// a scroller's leftward origin (`Element.scrollLeft`, `scrollTo`, `scrollBy`).
bool scrolls_leftward(Realm& realm, Element& element);

/// Whether the **page** scrolls leftward — and the answer is the *body*'s
/// direction, not the root element's: `<html dir="ltr"><body dir="rtl">` puts
/// the page's offsets on the negative side in Chromium 158, and `<html
/// dir="rtl"><body dir="ltr">` keeps them positive. The root element answers
/// when the document has no body with a box.
bool viewport_scrolls_leftward(Realm& realm, Document& document);

inline std::shared_ptr<Element> shared(Element& element) {
    return std::static_pointer_cast<Element>(element.shared_from_this());
}
inline std::shared_ptr<Node> shared(Node& node) { return node.shared_from_this(); }

/// The document `node` belongs to; the realm's own when the node was built
/// by hand and never told.
std::shared_ptr<Document> document_of(Realm& realm, const Node& node);
/// Whether the document `node` belongs to is an HTML document (and not an
/// XML one: see Document::is_html_document). A node nobody gave a document
/// belongs to the page.
bool in_html_document(const Node& node);
/// The DOM standard's "HTML element in an HTML document": the one case in
/// which the names of an element and of its attributes are matched without
/// regard to case, and its tagName is in upper case.
bool is_html_in_html_document(const Element& element);
/// getElementsByTagName: the elements below `root` whose qualified name is
/// `name` ("*" for all), added to `out` in tree order. In an HTML document an
/// HTML element is matched by the name in lower case; everything else, and
/// everything in an XML document, by the name as given.
void collect_by_qualified_name(Node& root, const std::string& name, std::vector<std::shared_ptr<Node>>& out);

// ---------------------------------------------------------------------------
// Errors and conversions
// ---------------------------------------------------------------------------

JsValue make_dom_exception(Realm& realm, const std::string& name, const std::string& message);
// Create with a traced, already-captured realm prototype (no live Realm required).
JsValue make_dom_exception_with_prototype(JsObject* prototype, const std::string& name, const std::string& message);
[[noreturn]] void throw_dom(Realm& realm, const char* name, const std::string& message);
[[noreturn]] void throw_illegal_invocation(const char* iface);
/// TypeError unless at least `count` arguments were passed.
void require_args(Args args, std::size_t count, const char* what);
/// The `ports` of a dispatched `MessageEvent`: an array that is **frozen**,
/// as `FrozenArray<MessagePort>` is on a browser (finding 1076; exported
/// for the worker's own dispatch, #1178).
JsValue frozen_ports(std::vector<JsValue> ports);

inline JsValue str(std::string_view text) { return JsValue::make_string(text); }
inline JsValue num(double value) { return JsValue::make_number(value); }
inline JsValue boolean(bool value) { return JsValue::make_boolean(value); }
inline JsValue null() { return JsValue::make_null(); }
inline JsValue undefined() { return JsValue::make_undefined(); }
inline JsValue nullable_str(const std::string* text) { return text ? JsValue::make_string(*text) : JsValue::make_null(); }

/// DOMString: ToString.
inline std::string to_str(const JsValue& value) { return js_to_string(value); }
/// [LegacyNullToEmptyString] DOMString.
inline std::string to_str_null_empty(const JsValue& value) {
    return value.type == JsType::Null ? std::string() : js_to_string(value);
}
/// `DOMString?`: null and undefined are both null, which is the empty
/// string wherever the standard then says "if null, the empty string".
inline std::string to_str_nullable(const JsValue& value) {
    return value.is_nullish() ? std::string() : js_to_string(value);
}
/// `long` and `unsigned long` as WebIDL converts them.
int32_t to_long(const JsValue& value);
uint32_t to_ulong(const JsValue& value);
double to_double(const JsValue& value);
bool to_bool(const JsValue& value);
/// A dictionary member: undefined when `dict` is not an object or lacks it.
JsValue member(const JsValue& dict, const char* name);
/// Canonical array index ("0", "17"; not "01", "-1").
bool parse_index(const std::string& name, std::size_t& out);

std::string ascii_lower(std::string text);
std::string ascii_upper(std::string text);
bool is_ascii_space(char c);
std::string strip_ascii_space(const std::string& text);
/// Splits on ASCII whitespace.
std::vector<std::string> split_tokens(const std::string& text);
/// The length of UTF-8 `text` in UTF-16 code units, which is how the DOM
/// counts characters.
std::size_t utf16_length(const std::string& text);

// ---------------------------------------------------------------------------
// Hidden slots and cached objects
// ---------------------------------------------------------------------------

/// A value kept on `owner` where scripts cannot see it. Null when absent.
const JsValue* slot(const JsValue& owner, const std::string& name);
void set_slot(const JsValue& owner, const std::string& name, JsValue value);
void clear_slot(const JsValue& owner, const std::string& name);

// HTML canvas readback mirrors live in internal slots, not in the context's
// property table. Web IDL state attributes belong to the interface prototype;
// keeping their legacy string/readback values here must not make them own
// JavaScript properties.
inline std::string html_canvas_mirror_slot(const std::string& name) {
    return "%html:canvas:" + name;
}
/// The object in `owner`'s slot `name`, made by `make` the first time: how
/// `element.classList === element.classList` holds.
JsValue cached(const JsValue& owner, const std::string& name, const std::function<JsValue()>& make);

template <typename T> T* state_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    return dynamic_cast<T*>(value.object_val->exotic.get());
}
/// The state of `this`, or a TypeError when `this` is not such an object.
template <typename T> T& this_state(const char* iface) {
    T* state = state_of<T>(JsValue::current_this());
    if (!state) throw_illegal_invocation(iface);
    return *state;
}

// ---------------------------------------------------------------------------
// Building a prototype
// ---------------------------------------------------------------------------

/// Flags of interface members: enumerable and configurable, as WebIDL has it.
inline constexpr uint8_t kMemberFlags = PropertyMap::Enumerable | PropertyMap::Writable | PropertyMap::Configurable;

/// A native function for `realm`. It does nothing once the realm has ended.
/// Runs the custom element reactions queued since `mark`
/// (DomObserverBindings.cpp).
void run_reactions(Realm& realm, std::size_t mark);

/// One call from script into the DOM, for the reactions it causes: see
/// Realm::api_depth. A reaction's callback is script and calls the DOM
/// again; those calls are scopes of their own, and what they cause runs
/// when they return.
struct ReactionScope {
    Realm& realm;
    std::size_t mark;
    explicit ReactionScope(Realm& r) : realm(r), mark(r.reactions_queued) { ++realm.api_depth; }
    /// Called once, when the call is over, however it ended.
    void finish() {
        if (realm.reactions_queued > mark) run_reactions(realm, mark);
        --realm.api_depth;
    }
};

inline JsIntrinsics*& caller_intrinsics_slot() {
    static thread_local JsIntrinsics* t_caller = nullptr;
    return t_caller;
}
inline Realm& caller_realm_or(Realm& fallback) {
    if (JsIntrinsics* ci = caller_intrinsics_slot(); ci && ci->dom_realm) {
        auto* cr = static_cast<Realm*>(ci->dom_realm);
        if (cr->alive) return *cr;
    }
    return fallback;
}

template <typename Fn> JsValue make_function(Realm& realm, const char* name, int length, Fn fn) {
    Realm* r = &realm;
    return js_make_native(name, length, [r, fn](Args args) -> JsValue {
        if (!r->alive) return JsValue::make_undefined();
        // Whose call this is: the realm that was current before the call, not
        // the realm the built-in belongs to. Since Phase 1530 a call makes the
        // callee's realm current (CallRealmScope), so `get()` here would
        // answer with this interface's own realm and every operation that
        // asks who called it -- `postMessage`'s source, a reaction's
        // initiator -- would name the wrong one. `js_caller_realm()` is that
        // earlier realm, and is null outside any call.
        JsIntrinsics* prev_intrinsics = js_caller_realm();
        if (!js_intrinsics_alive(prev_intrinsics)) prev_intrinsics = &JsIntrinsics::get();
        JsIntrinsics* prev_caller = caller_intrinsics_slot();
        caller_intrinsics_slot() = prev_intrinsics;
        if (r->intrinsics && js_intrinsics_alive(r->intrinsics)) JsIntrinsics::set_current(r->intrinsics);
        struct RestoreIntrinsics {
            JsIntrinsics* prev;
            JsIntrinsics* caller;
            ~RestoreIntrinsics() {
                JsIntrinsics::set_current(prev);
                caller_intrinsics_slot() = caller;
            }
        } restore_intrinsics{prev_intrinsics, prev_caller};
        ReactionScope reactions(*r);
        try {
            JsValue result = fn(*r, args);
            reactions.finish();
            return result;
        } catch (...) {
            // The call failed; what it had already done still happened.
            reactions.finish();
            throw;
        }
    });
}

void define_method_value(JsObject* object, const char* name, JsValue function, uint8_t flags = kMemberFlags);
void define_accessor_value(JsObject* object, const char* name, const JsValue& getter, const JsValue& setter);

/// Fills in one interface's prototype. `Fn` signatures:
///   method:   JsValue(Realm&, Args)
///   getter:   JsValue(Realm&)
///   setter:   void(Realm&, const JsValue&)
/// The receiver is JsValue::current_this(); the `node_`/`el_` forms check it
/// first and hand it over.
class Iface {
public:
    Iface(Realm& realm, const InterfaceDef& def, JsObject* proto, JsValue ctor)
        : realm(realm), def(def), proto(proto), ctor(std::move(ctor)) {}

    Realm& realm;
    const InterfaceDef& def;
    JsObject* proto;
    JsValue ctor;

    template <typename Fn> void method(const char* name, int length, Fn fn) {
        define_method_value(proto, name, make_function(realm, name, length, fn));
    }
    template <typename Fn> void static_method(const char* name, int length, Fn fn) {
        ctor.define_property(name, make_function(realm, name, length, fn), kMemberFlags);
    }
    template <typename Get> void getter(const char* name, Get get) {
        define_accessor_value(proto, name,
            make_function(realm, name, 0, [get](Realm& r, Args) -> JsValue { return get(r); }), JsValue());
    }
    template <typename Get, typename Set> void accessor(const char* name, Get get, Set set) {
        define_accessor_value(proto, name,
            make_function(realm, name, 0, [get](Realm& r, Args) -> JsValue { return get(r); }),
            make_function(realm, name, 1, [set](Realm& r, Args args) -> JsValue {
                set(r, js_arg(args, 0));
                return JsValue::make_undefined();
            }));
    }
    /// A numeric constant, on the prototype and on the constructor.
    void constant(const char* name, double value);
    /// A second name for a member already defined.
    void alias(const char* name, const char* existing);
    /// A hidden data property of the prototype.
    void hidden(const std::string& name, JsValue value);

    // --- Members of node interfaces --------------------------------------------
    //
    // `accepts` says which nodes are instances of the interface; anything
    // else as the receiver is a TypeError.
    template <typename Fn> void node_method(bool (*accepts)(const Node&), const char* name, int length, Fn fn) {
        const char* iface = def.name;
        method(name, length, [accepts, iface, fn](Realm& r, Args args) -> JsValue {
            return fn(r, receiver(accepts, iface), args);
        });
    }
    template <typename Get> void node_getter(bool (*accepts)(const Node&), const char* name, Get get) {
        const char* iface = def.name;
        getter(name, [accepts, iface, get](Realm& r) -> JsValue { return get(r, receiver(accepts, iface)); });
    }
    template <typename Get, typename Set>
    void node_accessor(bool (*accepts)(const Node&), const char* name, Get get, Set set) {
        const char* iface = def.name;
        accessor(name,
            [accepts, iface, get](Realm& r) -> JsValue { return get(r, receiver(accepts, iface)); },
            [accepts, iface, set](Realm& r, const JsValue& value) { set(r, receiver(accepts, iface), value); });
    }

    /// The node `this` is the object of, checked with `accepts`.
    static Node& receiver(bool (*accepts)(const Node&), const char* iface) {
        Node* node = node_ptr(JsValue::current_this());
        if (!node || !accepts(*node)) throw_illegal_invocation(iface);
        return *node;
    }
};

/// `style.sheet`: the CSSStyleSheet of a <style> element, the same object
/// every time, or null when the element is not in a document.
JsValue style_sheet(Realm& realm, Element& element);
/// `HTMLStyleElement.sheet`'s counterpart for `HTMLLinkElement` (Phase 1166):
/// the sheet a `<link rel="stylesheet">` is, and null for a link that has
/// nothing to read — no `href`, `disabled`, or a rel that is no stylesheet.
JsValue link_style_sheet(Realm& realm, Element& element);
/// `document.styleSheets`: the sheets of the document's <style> elements.
JsValue document_style_sheets(Realm& realm, Document& document);
/// `document.adoptedStyleSheets` and its setter (CSSOM, adopted style sheets).
JsValue document_adopted_style_sheets(Realm& realm, Document& document);
void set_document_adopted_style_sheets(Realm& realm, Document& document, const JsValue& value);
/// `document.fonts`: the FontFaceSet, whose `ready` is already resolved.
JsValue document_fonts(Realm& realm);

/// `element.classList` and friends: a DOMTokenList over `attribute`.
JsValue make_token_list(Realm& realm, Element& element, const std::string& attribute,
                        std::vector<std::string> supported = {});

/// Members of element interfaces: the receiver is an Element accepted by
/// `Accepts::test` (see the helpers in DomElementBindings.cpp).
template <bool (*Accepts)(const Node&)>
struct ElementMembers {
    Iface& I;
    explicit ElementMembers(Iface& iface) : I(iface) {}

    template <typename Fn> void method(const char* name, int length, Fn fn) {
        I.node_method(Accepts, name, length, [fn](Realm& r, Node& node, Args args) -> JsValue {
            return fn(r, static_cast<Element&>(node), args);
        });
    }
    template <typename Get> void getter(const char* name, Get get) {
        I.node_getter(Accepts, name, [get](Realm& r, Node& node) -> JsValue {
            return get(r, static_cast<Element&>(node));
        });
    }
    template <typename Get, typename Set> void accessor(const char* name, Get get, Set set) {
        I.node_accessor(Accepts, name,
            [get](Realm& r, Node& node) -> JsValue { return get(r, static_cast<Element&>(node)); },
            [set](Realm& r, Node& node, const JsValue& value) { set(r, static_cast<Element&>(node), value); });
    }

    // --- IDL attributes that reflect a content attribute -------------------------
    /// DOMString: the attribute's value, "" when absent.
    void string(const char* name, const char* attribute = nullptr) {
        const std::string attr = attribute ? attribute : ascii_lower(name);
        accessor(name,
            [attr](Realm&, Element& el) { return str(el.get_attribute(attr)); },
            [attr](Realm&, Element& el, const JsValue& value) { el.set_attribute(attr, to_str(value)); });
    }
    /// A DOMTokenList over an attribute (`classList`, `relList`). Assigning
    /// to the property assigns to the list's `value`, which is the attribute.
    void token_list(const char* name, const char* attribute, std::vector<std::string> supported = {}) {
        const std::string key = name;
        const std::string attr = attribute;
        accessor(name,
            [key, attr, supported](Realm& r, Element& el) {
                return cached(wrap(r, el), key, [&]() { return make_token_list(r, el, attr, supported); });
            },
            [attr](Realm&, Element& el, const JsValue& value) { el.set_attribute(attr, to_str(value)); });
    }
    /// boolean: whether the attribute is present.
    void flag(const char* name, const char* attribute = nullptr) {
        const std::string attr = attribute ? attribute : ascii_lower(name);
        accessor(name,
            [attr](Realm&, Element& el) { return boolean(el.has_attribute(attr)); },
            [attr](Realm&, Element& el, const JsValue& value) {
                if (to_bool(value)) {
                    if (!el.has_attribute(attr)) el.set_attribute(attr, "");
                } else {
                    el.remove_attribute(attr);
                }
            });
    }
    /// long: the attribute parsed as an integer, `fallback` when it is not one.
    void integer(const char* name, long fallback, const char* attribute = nullptr);
    /// unsigned long. With `positive`, zero is not a value and setting it throws.
    void unsigned_integer(const char* name, unsigned long fallback, bool positive = false, const char* attribute = nullptr);
    /// A URL: the attribute resolved against the document's address.
    void url(const char* name, const char* attribute = nullptr);
    /// One of `keywords` (lower case); `missing` when absent, `invalid` when
    /// the value is none of them.
    void keyword(const char* name, std::vector<std::string> keywords, std::string missing, std::string invalid,
                 const char* attribute = nullptr);
};

/// "  -12abc" -> -12, per HTML's rules for parsing integers. False when the
/// text does not start with one.
bool parse_html_integer(const std::string& text, long& out);
bool parse_html_non_negative_integer(const std::string& text, unsigned long& out);
/// What relative addresses in `node`'s document are relative to: the
/// document's own address, or what its first `<base href>` says. False when
/// the document's address is not a URL at all.
bool document_base_url(Realm& realm, const Node& node, Url& out);
/// Parses `reference` (an attribute's value: spaces around it are dropped)
/// against that base.
bool parse_url(Realm& realm, const Node& node, std::string_view reference, Url& out);
/// The same as text. Returns the reference unchanged when it is not a URL.
std::string resolve_url(Realm& realm, const Node& node, const std::string& reference);

template <bool (*Accepts)(const Node&)>
void ElementMembers<Accepts>::integer(const char* name, long fallback, const char* attribute) {
    const std::string attr = attribute ? attribute : ascii_lower(name);
    accessor(name,
        [attr, fallback](Realm&, Element& el) {
            long value = 0;
            const std::string* text = el.attribute(attr);
            return num(text && parse_html_integer(*text, value) ? static_cast<double>(value) : static_cast<double>(fallback));
        },
        [attr](Realm&, Element& el, const JsValue& value) { el.set_attribute(attr, std::to_string(to_long(value))); });
}

template <bool (*Accepts)(const Node&)>
void ElementMembers<Accepts>::unsigned_integer(const char* name, unsigned long fallback, bool positive, const char* attribute) {
    const std::string attr = attribute ? attribute : ascii_lower(name);
    accessor(name,
        [attr, fallback, positive](Realm&, Element& el) {
            unsigned long value = 0;
            const std::string* text = el.attribute(attr);
            if (text && parse_html_non_negative_integer(*text, value) && value <= 2147483647ul && !(positive && value == 0)) {
                return num(static_cast<double>(value));
            }
            return num(static_cast<double>(fallback));
        },
        [attr, fallback, positive](Realm& r, Element& el, const JsValue& value) {
            unsigned long number = to_ulong(value);
            if (positive && number == 0) throw_dom(r, "IndexSizeError", "The value provided (0) is not positive.");
            if (number > 2147483647ul) number = fallback;
            el.set_attribute(attr, std::to_string(number));
        });
}

template <bool (*Accepts)(const Node&)>
void ElementMembers<Accepts>::url(const char* name, const char* attribute) {
    const std::string attr = attribute ? attribute : ascii_lower(name);
    accessor(name,
        [attr](Realm& r, Element& el) {
            const std::string* text = el.attribute(attr);
            return str(text ? resolve_url(r, el, *text) : std::string());
        },
        [attr](Realm&, Element& el, const JsValue& value) { el.set_attribute(attr, to_str(value)); });
}

template <bool (*Accepts)(const Node&)>
void ElementMembers<Accepts>::keyword(const char* name, std::vector<std::string> keywords, std::string missing,
                                      std::string invalid, const char* attribute) {
    const std::string attr = attribute ? attribute : ascii_lower(name);
    accessor(name,
        [attr, keywords, missing, invalid](Realm&, Element& el) {
            const std::string* text = el.attribute(attr);
            if (!text) return str(missing);
            const std::string wanted = ascii_lower(*text);
            for (const auto& known : keywords) {
                if (known == wanted) return str(known);
            }
            return str(invalid);
        },
        [attr](Realm&, Element& el, const JsValue& value) { el.set_attribute(attr, to_str(value)); });
}

// ---------------------------------------------------------------------------
// What the parts of the bindings offer each other
// ---------------------------------------------------------------------------

using NodeVector = std::vector<std::shared_ptr<Node>>;

// --- DomNodeBindings.cpp ------------------------------------------------------
void register_node_interfaces();
bool is_any_node(const Node& node);
bool is_element_node(const Node& node);
/// Throws the DOMException the standard's "ensure pre-insertion validity"
/// asks for when `node` may not become a child of `parent` before `child`.
void ensure_pre_insert_validity(Realm& realm, Node& parent, Node& node, Node* child);
/// insertBefore as the standard has it: validity, then the insertion.
void pre_insert(Realm& realm, Node& parent, const std::shared_ptr<Node>& node, Node* child);
/// Converts the arguments of append(), before(), replaceWith() and their
/// relatives (nodes and strings) into one node: the single node, or a
/// fragment holding them all.
std::shared_ptr<Node> nodes_from_arguments(Realm& realm, Node& context, Args args);
/// The child nodes of `node` as scripts count them: a document's doctype is
/// one of them.
std::vector<std::shared_ptr<Node>> script_children(const Node& node);
std::shared_ptr<Node> script_parent(const Node& node);
/// cloneNode().
std::shared_ptr<Node> clone_node(Realm& realm, const Node& node, bool deep, const std::shared_ptr<Document>& into);
/// Replaces everything inside `node` by one text node, or by nothing.
void set_text_content(Node& node, const std::string& text);
/// Changes the data of a Text or Comment node, telling observers.
void set_character_data(Node& node, const std::string& data);
const std::string& character_data(const Node& node);
bool is_character_data(const Node& node);
/// The mixins several interfaces share: ChildNode (before, after,
/// replaceWith, remove), ParentNode (children, append, querySelector, ...)
/// and the element-sibling getters.
void define_child_node(Iface& I, bool (*accepts)(const Node&));
void define_parent_node(Iface& I, bool (*accepts)(const Node&));
void define_element_siblings(Iface& I, bool (*accepts)(const Node&));
/// Node.compareDocumentPosition: the DOCUMENT_POSITION bits of `other`
/// as seen from `self`.
int compare_document_position(const Node& self, const Node& other);
/// Takes `node` out of its parent, if it has one.
void remove_node(Realm& realm, Node& node);
/// Moves `node`, with everything below it, to the document `to`: out of its
/// parent, and its custom elements are told (adoptedCallback).
void adopt_node(Realm& realm, Node& node, const std::shared_ptr<Document>& to);
/// Replaces every child of `parent` by `nodes`, as one change: observers get
/// one record.
void replace_all_children(Realm& realm, Node& parent, const NodeVector& nodes);
/// The node argument `index` of a call, or a TypeError.
Node& node_argument(Args args, std::size_t index, const char* what);

// --- DomCollectionBindings.cpp ------------------------------------------------
void register_collection_interfaces();
/// A list that is computed again whenever a tree has changed. `compute`
/// receives the root the list was made for.
JsValue make_live_list(Realm& realm, const char* iface, const std::shared_ptr<Node>& root,
                       std::function<void(Node& root, NodeVector& out)> compute);
/// A list fixed at the time it was made (querySelectorAll).
JsValue make_static_list(Realm& realm, NodeVector nodes, const char* iface = "NodeList");
/// The nodes of a NodeList or HTMLCollection object; false for anything else.
bool list_nodes(const JsValue& list, NodeVector& out);
/// Replaces how a collection answers a name (`form.elements.size` is every
/// radio button called "size", not the first).
using NamedGetter = std::function<bool(const NodeVector& items, const std::string& name, JsValue& out)>;
void set_list_named_getter(const JsValue& list, NamedGetter getter);
JsValue make_dataset(Realm& realm, Element& element);
JsValue make_attribute_map(Realm& realm, Element& element);
/// The Attr object for an attribute of `element`, the same one every time
/// while the attribute exists.
/// The script object of one attribute. One object per attribute and realm:
/// `el.attributes[0] === el.attributes[0]` and `el.getAttributeNode("a")` is
/// the same object every time, which is what an attribute's identity is.
JsValue attr_object(Realm& realm, Element& element, const Attribute& attribute);
/// Called when an attribute has been removed: its Attr object, if a script
/// holds one, keeps the last value and no longer belongs to the element.
/// The attribute has left the element: its object stays (a script may hold
/// it), with no owner and with the value it had.
void detach_attr_object(Realm& realm, Element& element, const std::string& namespace_uri,
                        const std::string& local_name, const std::string& last_value);
/// document.createAttribute(name): an Attr that belongs to no element yet,
/// and to `document` until one takes it.
JsValue create_attribute(Realm& realm, const std::shared_ptr<Document>& document, const std::string& name,
                         const std::string& namespace_uri = std::string());
/// element.setAttributeNode(attr): returns the Attr it replaced, or null.
JsValue set_attribute_node(Realm& realm, Element& element, const JsValue& attr);
JsValue remove_attribute_node(Realm& realm, Element& element, const JsValue& attr);
/// Whether `value` is an Attr object.
bool is_attr_object(const JsValue& value);

/// `document.importNode(attr)` and `document.adoptNode(attr)`: an attribute is
/// not on the tree, so it is copied into the document (import) or moved to it
/// (adopt), and adopting the element it is on carries it along.
JsValue clone_attr_into(Realm& realm, const JsValue& attr, const std::shared_ptr<Document>& document);
JsValue adopt_attr_into(const JsValue& attr, const std::shared_ptr<Document>& document);

// --- DomEventBindings.cpp -------------------------------------------------------
void register_event_interfaces();
/// One member of an event's init dictionary.
struct EventField {
    const char* name;
    JsValue value;
};
/// A new event object of interface `iface`.
JsValue make_event(Realm& realm, const char* iface, const std::string& type, bool bubbles, bool cancelable,
                   std::vector<EventField> fields = {}, bool composed = false);
/// document.createEvent(name): an event that still has to be initialised.
/// Undefined when `name` is not one of the names createEvent knows.
JsValue create_legacy_event(Realm& realm, const std::string& name);
/// True when `value` is an object EventTarget's methods accept as `this`.
bool is_event_target(Realm& realm, const JsValue& value);
/// Runs `algorithm` when `signal` (an AbortSignal) aborts. False when
/// `signal` is not one; `aborted` says whether it has aborted already.
bool on_abort(const JsValue& signal, std::function<void()> algorithm, bool& aborted);
/// A signal whose controller no script holds, how the engine aborts it, and
/// why a signal aborted (undefined when it has not).
JsValue new_abort_signal(Realm& realm);
void abort_signal(Realm& realm, const JsValue& signal, const JsValue& reason);
JsValue abort_signal_reason(const JsValue& signal);
/// Milliseconds since the realm's time origin.
double time_now(Realm& realm);
/// The realm's `Performance` object: hr-time's window clock, one per realm.
JsValue performance_object(Realm& realm);
/// `window.event`: the event whose listener is running, or undefined.
JsValue current_event(Realm& realm);
/// Dispatches `event` at `target` (a node object, the window or any other
/// EventTarget). Returns false when the event was cancelled. `shown_target`
/// is what listeners see as `event.target` when that is not `target` itself
/// (the window's load event shows the document).
bool dispatch(Realm& realm, const JsValue& target, const JsValue& event, bool trusted = false,
              const JsValue* shown_target = nullptr);
/// Makes a plain Event and dispatches it.
bool fire(Realm& realm, const JsValue& target, const std::string& type, bool bubbles = false, bool cancelable = false);
bool fire(Realm& realm, Node& target, const std::string& type, bool bubbles = false, bool cancelable = false);
bool event_default_prevented(const JsValue& event);
/// Reports an exception nothing caught: an ErrorEvent at the window. True
/// when a handler dealt with it, so that it is not printed.
bool report_exception(Realm& realm, const JsValue& thrown);
/// Calls `fn` with `this_value`; an exception is reported, not thrown.
JsValue call_reporting(Realm& realm, const JsValue& fn, const JsValue& this_value, const std::vector<JsValue>& args);
/// Defines the `on<type>` accessors of GlobalEventHandlers on a prototype.
void define_event_handlers(Iface& I, bool window_reflecting);
/// The handler in `target`'s `on<type>` slot; null when there is none.
JsValue get_event_handler(Realm& realm, const JsValue& target, const std::string& type);
void set_event_handler(Realm& realm, const JsValue& target, const std::string& type, const JsValue& handler);
/// Called when an `on…` content attribute changed.
void event_handler_attribute_changed(Realm& realm, Element& element, const std::string& name);

// --- DomElementBindings.cpp ------------------------------------------------------
void register_element_interfaces();
/// Parses a selector list for script: a SyntaxError DOMException when it
/// does not parse.
struct ParsedSelector;
std::shared_ptr<Element> query_first(Realm& realm, Node& root, const std::string& selector);
NodeVector query_all(Realm& realm, Node& root, const std::string& selector);
bool matches_selector(Realm& realm, Element& element, const std::string& selector);
/// What `innerHTML = markup` does for an element, a fragment or a shadow root.
void set_inner_markup(Realm& realm, Node& node, const std::string& markup);
/// Parses `markup` as the content of `context` into a fragment.
std::shared_ptr<Node> parse_fragment(Realm& realm, Element& context, const std::string& markup);
/// Throws InvalidCharacterError unless `name` can be an element or attribute name.
void validate_name(Realm& realm, const std::string& name);
/// The same check for the name of an attribute and for the name of a doctype.
void validate_attribute_name(Realm& realm, const std::string& name);
void validate_doctype_name(Realm& realm, const std::string& name);
/// A namespace and a qualified name a script gave, taken apart by the DOM
/// standard's "validate and extract". An empty namespace is none.
struct QualifiedName {
    std::string namespace_uri;
    std::string prefix;
    std::string local;
};
QualifiedName validate_and_extract(Realm& realm, const JsValue& ns, const std::string& qualified, bool attribute);
/// Sets an attribute the way setAttribute does (name lowercased on HTML
/// elements) and returns nothing.
void set_attribute_from_script(Realm& realm, Element& element, const std::string& name, const std::string& value);

// --- DomStyleBindings.cpp ---------------------------------------------------------
/// A connected stylesheet owner's null-namespace media attribute was written.
void note_style_media_attribute_changed(Realm& realm, Element& element);
/// `HTMLStyleElement.prototype.disabled` (HTML §4.2.6): the IDL property
/// delegates to the associated sheet's disabled flag, not to a content
/// attribute.
bool style_element_disabled_get(Realm& realm, Element& element);
void style_element_disabled_set(Realm& realm, Element& element, bool value);
void register_style_interfaces();
JsValue inline_style(Realm& realm, Element& element);
/// `getComputedStyle(element, pseudoElt)`: the element's own computed style,
/// or -- `pseudo_element` being "backdrop" -- the computed style of its
/// `::backdrop` pseudo-element (CSS Positioned Layout 4 §7.2).
JsValue computed_style(Realm& realm, Element& element, std::string_view pseudo_element = {},
                       bool empty_declaration = false);
/// `element.style = text`: the text becomes the style attribute's list.
void set_inline_css_text(Realm& realm, Element& element, const std::string& text);

// --- DomDocumentBindings.cpp ------------------------------------------------------
void register_document_interfaces();
/// A new document that has no window: createHTMLDocument, DOMParser.
std::shared_ptr<Document> make_document(Realm& realm, bool with_skeleton, const std::string* title);
/// A new element of `document`. For a defined custom element name the
/// definition's constructor runs (`synchronous_custom`); `is` names the
/// definition of a customized built-in element.
std::shared_ptr<Element> create_element(Realm& realm, Document& document, const std::string& local_name,
                                        ElementNamespace ns = ElementNamespace::HTML, bool synchronous_custom = true,
                                        const std::string& is = std::string());

/// What a document's object computes besides its interface members:
/// `document.search` for `<form name="search">`.
std::shared_ptr<JsExotic> document_exotic(Realm& realm, Document& document);

// --- DomWindowBindings.cpp ----------------------------------------------------------
/// Cross-origin WindowProxy and Location: the own-property keys a
/// cross-origin exotic exposes (HTML §7.2.3, CrossOriginOwnPropertyKeys):
/// the indices of the child browsing contexts as strings, then the
/// cross-origin table names in spec order (a named child frame name
/// replaces nothing; it is appended after the table), then "then". Symbols
/// are not reported: the engine's own-key plumbing deals in strings only.
///
/// Returns false when the object is not a cross-origin Window or Location
/// (or is same-origin), in which case the caller falls back to the ordinary
/// answer. `include_non_enumerable` selects every exposed key; without it,
/// only the enumerable indices are reported (the cross-origin named keys
/// are not enumerable).
bool cross_origin_own_keys(const JsValue& object, bool include_non_enumerable,
                           std::vector<std::string>& out);

// --- DomUrlBindings.cpp ------------------------------------------------------------
void register_url_interfaces();

// --- DomCryptoBindings.cpp ---------------------------------------------------------
void register_crypto_interfaces();

// --- DomFileBindings.cpp -----------------------------------------------------------
void register_file_interfaces();
bool is_blob(const JsValue& value);
bool is_file(const JsValue& value);
/// Copies the raw bytes of a Blob or File into `out`. False when `value` is not a Blob/File.
bool blob_bytes(const JsValue& value, std::string& out);
/// The media type a Blob or File carries (its `type`: lower case, printable
/// ASCII, or empty). False when `value` is not a Blob/File.
bool blob_type(const JsValue& value, std::string& out);
/// A new Blob holding `bytes`.
JsValue make_blob(Realm& realm, const std::string& bytes, const std::string& type);
/// A new File holding `bytes`.
JsValue make_file(Realm& realm, const std::string& bytes, const std::string& name, const std::string& type);
/// A File whose type is the one a body's part carries: kept as written
/// (`TEXT/PLAIN` stays upper case, `text / plain` keeps its spaces), and
/// empty only when it holds a character outside printable ASCII — which is
/// what the browser answers for a part's Content-Type, where a File a
/// script constructs lower-cases its own.
JsValue make_file_from_part(Realm& realm, const std::string& bytes, const std::string& name, const std::string& type);
/// A File with the bytes and type of `blob` and the name `name`.
JsValue file_from_blob(Realm& realm, const JsValue& blob, const std::string& name);
std::string file_name(const JsValue& file);

// --- DomTraversalBindings.cpp -----------------------------------------------------
void register_traversal_interfaces();
/// The window's one Selection object.
JsValue selection_object(Realm& realm);
/// document.createRange(): a range collapsed at the start of `document`.
JsValue create_range(Realm& realm, const std::shared_ptr<Node>& document);
/// document.createTreeWalker() and createNodeIterator().
JsValue create_traversal(Realm& realm, bool iterator, const std::shared_ptr<Node>& root, uint32_t what_to_show,
                         const JsValue& filter);

// --- DomHtmlBindings.cpp ----------------------------------------------------------
void register_html_interfaces();
/// Defines attributes that reflect content attributes from a description:
/// words of the form kind:property[:attribute][=default], kinds s string,
/// b boolean, l long, u unsigned long, p unsigned long never zero, r URL.
void reflect_attributes(Iface& I, const char* description);

// --- DomFormBindings.cpp ----------------------------------------------------------
void register_form_interfaces();
/// True when `value` is this engine's FormData object (state, not a tag a script could forge).
bool is_form_data(const JsValue& value);
/// The "multipart/form-data encoding algorithm" of the Fetch Standard: serializes
/// a FormData's entries into `bytes_out` (RFC 7578) and the `content-type` value
/// to put in `content_type_out`. False when `value` is not a FormData.
bool form_data_body_init(const JsValue& value, std::string& bytes_out, std::string& content_type_out);
/// The other direction, which `Request.prototype.formData()` and
/// `Response.prototype.formData()` read a body with: `multipart/form-data`
/// (RFC 7578, parsed as Chromium's `MultipartParser` parses it) or
/// `application/x-www-form-urlencoded` (the URL encoding parser). False, with
/// `error` the sentence the browser rejects with, when the type is neither or
/// the body does not parse. `present` is false for a body that has no bytes at
/// all, which the browser words differently.
bool form_data_from_body(Realm& realm, const std::string& content_type, const std::string& bytes, bool present,
                         JsValue& out, std::string& error);
/// What a click does besides its listeners: the standard's activation
/// behaviour. `before` runs ahead of the dispatch (a checkbox changes first)
/// and returns what `after` needs to finish or undo it.
struct Activation {
    std::shared_ptr<Element> target;
    bool checkbox_was_checked{false};
    bool was_indeterminate{false};
    std::shared_ptr<Element> radio_previous;
    bool legacy_pre{false};
};
Activation before_click(Realm& realm, const NodeVector& path);
void after_click(Realm& realm, Activation& activation, const JsValue& event, bool cancelled);
/// What an element's object computes besides its interface members
/// (`form[0]`, `select[2]`); null for the elements that compute nothing.
std::shared_ptr<JsExotic> element_exotic(Realm& realm, Element& element);
/// Focus, as `element.focus()` and `blur()` do it.
bool text_change_control(const Element& element);
void focus_element(Realm& realm, Element* element, const std::shared_ptr<Document>& blur_in = nullptr);
/// Run HTML's dialog close steps without dispatching an author-overridable method.
void close_dialog(Realm& realm, Element& dialog, const JsValue& return_value);
/// HTML popover state and declarative invoker activation.
bool set_popover_visibility(Realm& realm, Element& element, bool open);
void activate_popover(Realm& realm, Element& invoker);
bool is_focusable(const Element& element);
/// form.reset() and form.requestSubmit(submitter).
void reset_form(Realm& realm, Element& form);
void submit_form(Realm& realm, Element& form, Element* submitter, bool validate);
/// `new Option(text, value, defaultSelected, selected)`.
std::shared_ptr<Element> make_option(Realm& realm, Args args);

// --- DomWindowBindings.cpp --------------------------------------------------------
void register_window_interfaces();
JsValue make_image_bitmap(Realm& realm, int width, int height, std::vector<uint32_t> pixels);
/// The address of the window's document.
std::string document_url(Realm& realm);
/// Follows a link or `location.href = ...` to `target`. Only a move within
/// the page is carried out: the same address with another fragment. The
/// address changes at once; popstate and hashchange are fired from a task.
/// With `replace` the move takes the place of the current history entry
/// (`location.replace`).
void navigate(Realm& realm, const Url& target, bool replace = false);
/// The same for an address given by a script (`location.href = x`): it is
/// read against the page's own. A SyntaxError when it is not a URL.
void navigate_to(Realm& realm, const JsValue& address, bool replace = false);
/// Form submission navigation: updates history to `target` and, for http(s),
/// fetches the resource with `method`/`body`/`content_type` in the background.
/// For a child browsing context the navigation is handed to the iframe loader
/// with the same method and body.
void navigate_form(Realm& realm, const Url& target, const std::string& method, const std::string& body,
                   const std::string& content_type, bool replace = false);
/// DOMContentLoaded, readystatechange and load, in that order.
void fire_load_events(Realm& realm);
JsValue window_of(Realm& realm);

/// Whether this object is a window — the global object of some realm, whether
/// that realm still runs or has ended. A window wears a `WindowExotic`
/// (DomWindowBindings.cpp) and nothing else does; the identity of a global
/// object is the only test that takes a frame's window, keeps taking it after
/// the frame has been removed and a page still holds it, and refuses
/// `Object.create(window)` and a document (finding 1076).
bool is_window_object(const JsValue& value);

/// Runs a <script> element a script has just inserted.
void run_inserted_script(Realm& realm, Element& script);
/// Set by the interpreter: evaluates source text in the global scope.
/// True for a <script> whose content is JavaScript to run as a classic
/// script: no type (and no language), or one of the JavaScript types. A
/// module, JSON data or a template is not. The type is compared whole:
/// "text/javascript; charset=utf-8" is not a JavaScript type. An
/// import map (`type=importmap`) is neither: it is parsed into the
/// document's specifier table and never runs — see
/// `litebird::dom::ImportMap`, consulted when module specifiers resolve
/// (tools/importmap), compared case-insensitively like `module`.
enum class ScriptElementKind {
    Unsupported,
    Classic,
    Module,
    ImportMap
};

/// HTML §4.12.1.1 script block type classification:
/// - `Classic`: empty/omitted `type` & `language`, or trimmed ASCII-lowercased JS MIME essence.
/// - `Module`: exact ASCII case-insensitive `"module"` (leading/trailing whitespace is not stripped).
/// - `Unsupported`: any other `type` or `language`.
ScriptElementKind classify_script_element(const Element& script);
bool is_classic_script(const Element& script);
/// Parses a `<script type=importmap>` element's text into the document's
/// import map (base = the document's base URL): the first map that parses
/// is the document's, and a map that is not a map — broken JSON, a
/// top-level array, `imports` that is not an object — sets nothing,
/// leaving a later map free to stand. Chromium's answers for each shape:
/// tools/importmap/probe.py.
void register_import_map(Realm& realm, Document& document, std::string_view text);
using ScriptRunner = std::function<void(const std::string& source)>;
void set_script_runner(Realm& realm, ScriptRunner runner);
/// Initializes or clears the Document realm's ES module map and installs the
/// `HostLoadImportedModule` hook for dynamic `import()` on `interpreter`.
void reset_module_graph(Realm& realm, JsInterpreter* interpreter);
ResourceRequestContext make_module_request_context(Realm& realm, const Document& document, const Element& script);
void execute_module_script(Realm& realm, const std::shared_ptr<Element>& script,
                           bool is_external, const std::string& src_or_source,
                           const ResourceRequestContext& context,
                           const std::function<void(const std::string& source)>& before = nullptr);
void schedule_async_module_script(Realm& realm, const std::shared_ptr<Element>& script,
                                  bool is_external, std::string src_or_source,
                                  ResourceRequestContext context);
/// Nested frame browsing context hooks & accessors (`<iframe>`).
void note_iframe_connected(Realm& realm, Element& iframe, bool connected);
void note_iframe_attribute_changed(Realm& realm, Element& iframe, const std::string& name);
/// HTML §4.12.5.1.1: setting, changing, or removing a `<canvas>` element's
/// `width` or `height` attribute resizes its bitmap and resets its 2D context.
void note_canvas_attribute_changed(Realm& realm, Element& canvas);
/// HTML §4.8.4.3.7 asynchronous `<img>` load state and `complete` attribute.
void note_image_attribute_changed(Realm& realm, Element& element, const std::string& name);
void note_image_connected(Element& element);
void note_image_adopted(Realm& caller_realm, Element& element,
                        const std::shared_ptr<Document>& old_doc,
                        const std::shared_ptr<Document>& new_doc);
void note_image_cloned(Element& element);
void note_parsed_fragment_images(Node& root);
bool image_element_complete(const Element& element);
JsValue iframe_content_window(Realm& caller_realm, Element& iframe);
JsValue iframe_content_document(Realm& caller_realm, Element& iframe);
Realm* browsing_realm_of(const Document& document);
/// True when `document` is the retained document of a removed frame: the
/// realm made for it stands and is alive, but detached, so
/// `browsing_realm_of` answers null for it. A document with no realm at all
/// (DOMParser's, an XML tree) is not one. Phase 1498.
bool document_is_detached_frame(const Document& document);
bool same_effective_origin(const Realm& a, const Realm& b);
/// The origin a realm's `URL.createObjectURL` stamps into the object URL it
/// makes: `window.origin`'s answer for a document's realm, and for a realm
/// with no document (a worker's) the origin of the script its `location`
/// names. `null` when the origin is opaque or nothing can be read.
std::string realm_origin_string(Realm& realm);
void register_interpreter_for_realm(uint64_t realm_id, void* interp);
void* find_interpreter_for_realm(uint64_t realm_id);

// --- DomObserverBindings.cpp ------------------------------------------------------
void register_observer_interfaces();
/// What Node.cpp tells the bindings (see DomHooks).
void note_children_changed(Node& parent, const NodeVector& added, const NodeVector& removed,
                           const std::shared_ptr<Node>& previous, const std::shared_ptr<Node>& next);
void note_attribute_changed(Element& element, const AttributeChange& change);
/// Invalidate a live SVG viewBox after an external attribute mutation.
void note_svg_view_box_changed(Element& element, const AttributeChange& change);
void note_character_data_changed(Node& node, const std::string& old_value);
void note_connected(Element& element, bool connected);
/// While one of these exists, changes to the children of `parent` queue no
/// mutation record of their own; commit() queues one for the whole
/// operation (replaceChild, innerHTML, textContent).
class ChildListBatch {
public:
    ChildListBatch(Realm& realm, Node& parent);
    ~ChildListBatch();
    ChildListBatch(const ChildListBatch&) = delete;
    ChildListBatch& operator=(const ChildListBatch&) = delete;
    void commit(const NodeVector& added, const NodeVector& removed, const std::shared_ptr<Node>& previous,
                const std::shared_ptr<Node>& next);
private:
    Realm& m_realm;
    Node* m_previous;
};
/// Attach the branded internal-defaults object to an eligible autonomous
/// custom element. Enforces definition, disabled-feature and one-attachment gates.
JsValue attach_element_internals(Realm& realm, Element& element);
/// The custom/precustomized state used by internals attachment and shadow
/// availability. A taken upgrade construction-stack entry, not permanent
/// FailedUpgrade state, identifies the precustomized window.
bool custom_element_has_internals_state(Realm& realm, const Element& element);

/// `window.customElements`.
JsValue custom_elements_object(Realm& realm);
/// Asks for `element` to be upgraded if a definition for it exists. Like
/// every custom element reaction, that happens when the DOM call in
/// progress returns.
void try_upgrade(Realm& realm, Element& element);
void upgrade_subtree(Realm& realm, Node& root);
/// `document.createElement` for a name that may be defined: runs the
/// definition's constructor now and returns its element. Null when there is
/// no definition; null with `failed` set when the constructor threw (the
/// error has been reported, and the caller makes a plain element instead).
std::shared_ptr<Element> create_custom_element(Realm& realm, Document& document, const std::string& local_name,
                                               const std::string& is, bool& failed);
/// Tells a custom element that it has moved to another document.
void note_adopted(Realm& realm, Element& element, const std::shared_ptr<Document>& from,
                  const std::shared_ptr<Document>& to);
/// The constructor of HTMLElement and of every HTML element interface.
/// Called directly it is an "Illegal constructor"; reached through
/// `super()` from a class given to customElements.define it makes `derived`
/// the object of a new element, or of the element being upgraded.
JsValue construct_custom_element(Realm& realm, const InterfaceDef& def, Args args, const JsValue* derived);
/// True when `name` has been given to customElements.define in `realm`.
bool custom_element_defined(Realm& realm, const std::string& name);
/// The prototype of the definition `element` is an instance of. Null when
/// it has none.
JsObject* custom_element_prototype(Realm& realm, const Element& element);

} // namespace dom
} // namespace litebird
