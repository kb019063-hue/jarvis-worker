// Events: EventTarget, Event and its subclasses, the dispatch algorithm,
// `on<type>` handlers, AbortController, and what happens to an exception
// nothing caught.

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomEventDispatch.hpp"
#include "litebird/js/IterationCursor.hpp"
#include "litebird/js/EventLoop.hpp"

#include <chrono>
#include <cmath>

namespace litebird {
namespace dom {

namespace {

// ---------------------------------------------------------------------------
// Per-realm state
// ---------------------------------------------------------------------------

struct EventsPart : RealmPart {
    std::chrono::steady_clock::time_point origin{EventLoop::default_loop().now()};
    /// `window.event` while a listener runs.
    JsValue current_event;
    /// An uncaught exception is being reported; one thrown by the `error`
    /// listeners themselves is not reported again.
    bool reporting{false};
};

// ---------------------------------------------------------------------------
// Event objects
// ---------------------------------------------------------------------------

enum class FieldKind { Bool, Long, Double, String, NullableString, Object, Any, AnyUndefined };

struct FieldDef {
    const char* name;
    FieldKind kind;
    double number_default;
    const char* string_default;
};

struct EventClass {
    const char* name;
    const char* parent;
    std::vector<FieldDef> fields;
};

FieldDef f_bool(const char* name) { return {name, FieldKind::Bool, 0, ""}; }
FieldDef f_long(const char* name, double fallback = 0) { return {name, FieldKind::Long, fallback, ""}; }
FieldDef f_double(const char* name, double fallback = 0) { return {name, FieldKind::Double, fallback, ""}; }
FieldDef f_string(const char* name, const char* fallback = "") { return {name, FieldKind::String, 0, fallback}; }
FieldDef f_nullable_string(const char* name) { return {name, FieldKind::NullableString, 0, ""}; }
FieldDef f_object(const char* name) { return {name, FieldKind::Object, 0, ""}; }
FieldDef f_any(const char* name) { return {name, FieldKind::Any, 0, ""}; }
FieldDef f_any_undefined(const char* name) { return {name, FieldKind::AnyUndefined, 0, ""}; }

const std::vector<EventClass>& event_classes() {
    static const std::vector<EventClass> s_classes = {
        {"UIEvent", "Event", {f_object("view"), f_long("detail")}},
        {"MouseEvent", "UIEvent",
         {f_double("screenX"), f_double("screenY"), f_double("clientX"), f_double("clientY"), f_bool("ctrlKey"),
          f_bool("shiftKey"), f_bool("altKey"), f_bool("metaKey"), f_long("button"), f_long("buttons"),
          f_object("relatedTarget"), f_double("movementX"), f_double("movementY")}},
        {"PointerEvent", "MouseEvent",
         {f_long("pointerId"), f_double("width", 1), f_double("height", 1), f_double("pressure"),
          f_double("tangentialPressure"), f_long("tiltX"), f_long("tiltY"), f_long("twist"),
          f_double("altitudeAngle"), f_double("azimuthAngle"), f_string("pointerType"), f_bool("isPrimary")}},
        {"WheelEvent", "MouseEvent", {f_double("deltaX"), f_double("deltaY"), f_double("deltaZ"), f_long("deltaMode")}},
        {"KeyboardEvent", "UIEvent",
         {f_string("key"), f_string("code"), f_long("location"), f_bool("repeat"), f_bool("isComposing"),
          f_bool("ctrlKey"), f_bool("shiftKey"), f_bool("altKey"), f_bool("metaKey"), f_long("charCode"),
          f_long("keyCode")}},
        {"FocusEvent", "UIEvent", {f_object("relatedTarget")}},
        {"InputEvent", "UIEvent", {f_nullable_string("data"), f_bool("isComposing"), f_string("inputType")}},
        {"CompositionEvent", "UIEvent", {f_string("data")}},
        {"TouchEvent", "UIEvent", {f_bool("ctrlKey"), f_bool("shiftKey"), f_bool("altKey"), f_bool("metaKey")}},
        {"CustomEvent", "Event", {f_any("detail")}},
        {"ErrorEvent", "Event",
         {f_string("message"), f_string("filename"), f_long("lineno"), f_long("colno"), f_any_undefined("error")}},
        {"HashChangeEvent", "Event", {f_string("oldURL"), f_string("newURL")}},
        {"PopStateEvent", "Event", {f_any("state")}},
        {"ProgressEvent", "Event", {f_bool("lengthComputable"), f_double("loaded"), f_double("total")}},
        {"SubmitEvent", "Event", {f_object("submitter")}},
        {"ResetEvent", "Event", {f_object("form")}},
        {"FormDataEvent", "Event", {f_object("formData")}},
        {"PageTransitionEvent", "Event", {f_bool("persisted")}},
        {"StorageEvent", "Event",
         {f_nullable_string("key"), f_nullable_string("oldValue"), f_nullable_string("newValue"), f_string("url"),
          f_object("storageArea")}},
        {"MessageEvent", "Event",
         {f_any("data"), f_string("origin"), f_string("lastEventId"), f_object("source"), f_any("ports")}},
        {"CloseEvent", "Event", {f_bool("wasClean"), f_long("code"), f_string("reason")}},
        {"TransitionEvent", "Event", {f_string("propertyName"), f_double("elapsedTime"), f_string("pseudoElement")}},
        {"AnimationEvent", "Event", {f_string("animationName"), f_double("elapsedTime"), f_string("pseudoElement")}},
        {"PromiseRejectionEvent", "Event", {f_object("promise"), f_any_undefined("reason")}},
        {"BeforeUnloadEvent", "Event", {}},
        {"ToggleEvent", "Event", {f_string("oldState"), f_string("newState")}},
        {"DeviceMotionEvent", "Event", {f_double("interval")}},
        {"DeviceOrientationEvent", "Event", {f_bool("absolute")}},
        // The Gamepad spec's `GamepadEvent` (gamepad.spec.whatwg.org/#gamepadevent-interface):
        // one init member, `Gamepad? gamepad`, null when no device is passed.
        // Phase 1549 takes it because `Event-timestamp-high-resolution.https.html`
        // constructs one to ask the shared clock about its `timeStamp`; the
        // devices themselves are another row of the table.
        {"GamepadEvent", "Event", {f_object("gamepad")}},
    };
    return s_classes;
}

const EventClass* find_event_class(const std::string& name) {
    for (const auto& cls : event_classes()) {
        if (name == cls.name) return &cls;
    }
    return nullptr;
}

struct EventState : JsExotic {
    /// The interface this event implements — `"Event"`, `"MessageEvent"`, and
    /// so on — set where the event is made (`new_event`) and never after. It is
    /// the brand the browser checks when a saved getter or `init…Event` is
    /// asked of a receiver (finding 1076): a real `MessageEvent` is one whatever
    /// a page has done to its prototype, and whether it was made in this realm
    /// or in a frame's. The prototype chain is not asked, because a page can
    /// take it away (`Object.setPrototypeOf(e, null)`) and because another
    /// realm's event has another realm's prototypes in its chain, and Chromium
    /// takes both.
    std::string iface;
    std::string type;
    /// `layerX` and `layerY` as the first read of either gave them, kept until the event is
    /// initialised again or dispatched to another target (Phase 1074). `layer_target` is the
    /// target they were kept for, as a weak pointer so that a target taken away is not matched.
    bool layer_fixed{false};
    std::weak_ptr<Node> layer_target;
    double layer_x{0};
    double layer_y{0};
    bool bubbles{false};
    bool cancelable{false};
    bool composed{false};
    bool trusted{false};
    bool initialized{true};
    bool dispatching{false};
    bool stop_propagation{false};
    bool stop_immediate{false};
    bool canceled{false};
    bool in_passive_listener{false};
    int phase{0};
    double time_stamp{0};
    JsValue target;
    JsValue current_target;
    std::vector<JsValue> path;
    /// The attributes the subclasses add, by name.
    std::vector<std::pair<std::string, JsValue>> fields;

    JsValue* field(const std::string& name) {
        for (auto& entry : fields) {
            if (entry.first == name) return &entry.second;
        }
        return nullptr;
    }
    void set_field(const std::string& name, JsValue value) {
        if (JsValue* existing = field(name)) *existing = std::move(value);
        else fields.emplace_back(name, std::move(value));
    }
    void trace(Heap& heap) override {
        heap.mark_value(target);
        heap.mark_value(current_target);
        for (const auto& entry : path) heap.mark_value(entry);
        for (const auto& entry : fields) heap.mark_value(entry.second);
    }
};

EventState& this_event() {
    return this_state<EventState>("Event");
}

// The classes from `name` down to `Event`, base first (defined below, after the
// classes themselves).
std::vector<const EventClass*> class_chain(const std::string& name);

// The brand the browser checks *before* it converts an argument or counts
// them: the receiver has to be an instance of the interface the member
// belongs to, or of one that inherits from it. Measured on Chromium 158
// (finding 1076): `MessageEvent.prototype.initMessageEvent.call(new Event
// ('x'), …)` is an `Illegal invocation` with a good argument, with a bad one
// and with none at all, and `Event.prototype.initEvent.call(new Event('x'),
// 'a')` is not asked at all, because every event is an `Event`.
//
// The interface an event *is* (`EventState::iface`, set where it is made) and
// not the prototypes above it: a page that took the prototype away —
// `Object.setPrototypeOf(new MessageEvent('m'), null)` — still has a
// `MessageEvent`, and so does a saved getter given the event a frame made. The
// landing session's `brand` page (43 lines) lost 30 of them to a chain walk
// that had to find *this* realm's `MessageEvent.prototype`; both are receivers
// the browser takes, `get.call(e)` answering `null` and `init.call(e, 'new')`
// answering `undefined`.
EventState& this_event_of(Realm&, const char* iface) {
    EventState& state = this_event();
    for (const EventClass* cls : class_chain(state.iface)) {
        if (cls->name == iface) return state;
    }
    throw_illegal_invocation(iface);
}

// The closed shadow root whose tree `node` is in — itself, when `node` is
// one — else nullptr: a node under an open root, or anywhere in the light,
// has none.
const ShadowRoot* closed_shadow_of(Node* node) {
    std::shared_ptr<Node> at = node ? node->shared_from_this() : nullptr;
    while (at) {
        if (auto* shadow = dynamic_cast<ShadowRoot*>(at.get())) {
            return shadow->mode() == ShadowRootMode::Closed ? shadow : nullptr;
        }
        at = at->parent();
    }
    return nullptr;
}

// Whether `entry` is a node the event's current target can see: the DOM's
// own rule for what `composedPath()` keeps.
// Everything that is not a node (the window) and everything in the light is
// visible; a node of a closed shadow tree is visible only from inside that
// same tree, so a listener on the host is handed the path from the host
// outwards and never the tree's own nodes (finding 946).
bool visible_to_current(const JsValue& current, const JsValue& entry) {
    Node* entry_node = node_ptr(entry);
    if (!entry_node) return true;
    const ShadowRoot* tree = closed_shadow_of(entry_node);
    if (!tree) return true;
    Node* current_node = node_ptr(current);
    if (!current_node) return false;
    return closed_shadow_of(current_node) == tree;
}

JsValue default_of(const FieldDef& def) {
    switch (def.kind) {
        case FieldKind::Bool: return boolean(false);
        case FieldKind::Long:
        case FieldKind::Double: return num(def.number_default);
        case FieldKind::String: return str(def.string_default);
        case FieldKind::NullableString:
        case FieldKind::Object:
        case FieldKind::Any: return null();
        case FieldKind::AnyUndefined: return undefined();
    }
    return undefined();
}

JsValue convert_field(const FieldDef& def, const JsValue& value) {
    switch (def.kind) {
        case FieldKind::Bool: return boolean(to_bool(value));
        case FieldKind::Long: return num(to_long(value));
        case FieldKind::Double: {
            const double number = to_double(value);
            if (!std::isfinite(number)) js_throw_type_error(std::string("The provided double value for '") + def.name + "' is non-finite.");
            return num(number);
        }
        case FieldKind::String: return str(to_str(value));
        case FieldKind::NullableString: return value.is_nullish() ? null() : str(to_str(value));
        case FieldKind::Object:
            if (value.is_nullish()) return null();
            if (!value.is_object_like()) js_throw_type_error(std::string("The provided value for '") + def.name + "' is not an object.");
            return value;
        case FieldKind::Any:
        case FieldKind::AnyUndefined: return value;
    }
    return value;
}

// The classes from Event down to `name`, base first.
std::vector<const EventClass*> class_chain(const std::string& name) {
    std::vector<const EventClass*> chain;
    for (const EventClass* cls = find_event_class(name); cls; cls = find_event_class(cls->parent)) chain.push_back(cls);
    return {chain.rbegin(), chain.rend()};
}

// Whether the event was made as `name` or as something derived from it (a
// PointerEvent is a MouseEvent, and so is a WheelEvent).
bool event_is(const EventState& state, const char* name) {
    for (const EventClass* cls : class_chain(state.iface)) {
        if (std::string(cls->name) == name) return true;
    }
    return false;
}

// A `Window?` argument's own test, `MessageEventSource`'s too: a window, and
// nothing that merely looks like one. The brand is `is_window_object`
// (`DomWindowBindings.cpp`): a global object wears a `WindowExotic` and nothing
// else does, so a frame's window is a window, `Object.create(window)` and a
// document are not, and **a frame that has been removed keeps its window** —
// its realm has ended and the realm table no longer knows it, but the object a
// page kept is still the window the browser says it is. This engine refused
// that one for a merge, and the landing session lost a line of `frw` to it: a
// page that keeps a frame's window, a frame it has closed and whose last
// message it still handles, got an exception where it got an event (finding
// 1076).
static bool is_window(Realm&, const JsValue& value) {
    return is_window_object(value);
}

// A `MessagePort`, or nothing: the transfer list's own test for one
// (`MessagePortState`, include/litebird/js/JsOps.hpp), because a port is made
// by the transfer list and by nothing a page can write.
bool is_message_port(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->exotic) return false;
    return static_cast<bool>(std::dynamic_pointer_cast<MessagePortState>(value.object_val->exotic));
}

// An object this engine built, and nothing that merely inherits from one: the
// value's own prototype is an interface prototype of a realm, which is what
// `realm.make()` gives every wrapper and what `Object.create(window)` — its
// prototype is the window itself — does not have. Measured as `source` in two
// directions (Chromium 158, finding 1076): a `document`, an element and a
// `new EventTarget()` are taken by `initMessageEvent` and refused by the
// constructor as things that are neither a window nor a port, and
// `Object.create(window)` is refused by both — so the brand is asked for the
// sentence the browser gives, and `is_event_target`'s chain walk is asked
// beside it where a listener is meant.
static bool is_wrapped_dom_object(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->prototype) return false;
    const JsObject* proto = value.object_val->prototype;
    for (Realm* realm : live_realms()) {
        for (const auto& entry : realm->protos) {
            if (entry.second.is_object() && entry.second.object_val.get() == proto) return true;
        }
    }
    return false;
}

// The state of `this` when it is an event of `iface` or of a class derived from
// it, else a TypeError (WebIDL's brand check, which comes before the arguments).
EventState& this_event_as(const char* iface) {
    EventState& state = this_event();
    if (!event_is(state, iface)) throw_illegal_invocation(iface);
    return state;
}

// `sequence<MessagePort>`, converted as WebIDL converts it and refused in the
// browser's own sentences (measured on Chromium 158; findings 1050 and 1061):
// `undefined` is the empty sequence, anything that is not an object *cannot be
// converted to a sequence*, an object with no callable `Symbol.iterator` *must
// have a callable @@iterator property*, and an entry that is not a port is
// *Failed to convert value to 'MessagePort'*. `who` is the sentence before
// those, which is the caller's: the method names itself and the constructor
// names the property it was reading.
std::vector<JsValue> convert_ports(const JsValue& list, const std::string& who) {
    std::vector<JsValue> ports;
    if (list.is_undefined()) return ports;
    if (!list.is_object_like() || list.is_nullish()) {
        js_throw_type_error(who + "The provided value cannot be converted to a sequence.");
    }
    if (!list.get_property(kIteratorKey).is_callable()) {
        js_throw_type_error(who + "The object must have a callable @@iterator property.");
    }
    // A value is refused as it is read, not after the last one: an iterator
    // with no end was read to its end here, so `new MessageEvent('m', {ports:
    // anEndlessIterable})` never returned and the browser calls `next` once
    // and throws (measured, Chromium 158; finding 1076 — the landing session
    // stopped the engine from outside). IterationCursor pulls one value at a
    // time, and asks for the next only once the one before it is a port.
    IterationCursor cursor(list);
    while (!cursor.done()) {
        const JsValue value = cursor.pull();
        if (cursor.done()) break;
        if (!is_message_port(value)) {
            js_throw_type_error(who + "Failed to convert value to 'MessagePort'.");
        }
        ports.push_back(value);
    }
    return ports;
}

// `FrozenArray<MessagePort>` is an array that is **frozen**, not one a page
// may write: on Chromium 158 `Object.isFrozen(e.ports)` is true, `push`, an
// index write and `length = 0` each throw a TypeError, `defineProperty` on it
// throws, and the getter answers the same object every read ([SameObject],
// finding 1076). A cell's `frozen`, `sealed` and `extensible` are what
// `Object.freeze` sets on one (JsValue's account of ECMA-262 §7.3.15); the
// array is made here rather than passed through that method, which is a
// builtin the page can replace. Everything else about it is an ordinary
// array: `Array.isArray` is true and its own name is `length`. Defined
// outside the anonymous namespace since #1178: a worker's dispatched event
// takes the same array (`Worker.cpp`).

// `MessageEventSource?` is a window or a `MessagePort`, and Chromium 158 says
// so in two sentences that are not interchangeable (measured, finding 1076):
// something that is not an event target at all — a plain object, a number, a
// string, a symbol — is *Failed to read the 'source' property from
// 'MessageEventInit': Failed to convert value to 'EventTarget'*, and an event
// target that is neither the window nor a port — a document, a div — is *The
// optional 'source' property is neither a Window nor MessagePort*. A document
// is taken by `initMessageEvent`'s own `source` and refused here; that is the
// browser's inconsistency, measured both ways (findings 1061 and 1076), and
// this engine keeps each where the browser has it.
JsValue convert_message_source(Realm& realm, const JsValue& value) {
    const std::string prefix = "Failed to construct 'MessageEvent': ";
    if (value.is_nullish()) return null();
    if (is_message_port(value) || is_window(realm, value)) return value;
    if (!is_wrapped_dom_object(value)) {
        js_throw_type_error(prefix + "Failed to read the 'source' property from 'MessageEventInit': "
                                     "Failed to convert value to 'EventTarget'.");
    }
    js_throw_type_error(prefix + "The optional 'source' property is neither a Window nor MessagePort.");
}

void fill_defaults(EventState& state, const std::string& iface) {
    for (const EventClass* cls : class_chain(iface)) {
        for (const auto& def : cls->fields) state.set_field(def.name, default_of(def));
    }
    if (iface == "MessageEvent") state.set_field("ports", frozen_ports({}));
}

JsValue new_event(Realm& realm, const std::string& iface, const JsValue* derived) {
    auto state = std::make_shared<EventState>();
    state->iface = iface;
    state->time_stamp = time_now(realm);
    fill_defaults(*state, iface);
    JsValue event = realm.make(iface.c_str(), state, derived);
    // `isTrusted` is [LegacyUnforgeable]: an own accessor of the event object
    // itself — enumerable, not configurable, with no setter — where Chromium
    // 158 answers `Object.getOwnPropertyNames(new Event('x'))` with
    // `isTrusted` and this engine had no own property at all (finding 946).
    // It reads the same `trusted` flag the prototype getter read, so a
    // dispatch that trusts the event still shows through it.
    event.define_accessor(
        "isTrusted",
        js_make_native("isTrusted", 0, [](const std::vector<JsValue>&) {
            return boolean(this_event().trusted);
        }),
        JsValue(), PropertyMap::Enumerable);
    return event;
}

JsValue construct_event(Realm& realm, const InterfaceDef& def, Args args, const JsValue* derived) {
    // The two sentences every event constructor shares, in the browser's words
    // rather than this file's (measured on Chromium 158, finding 1076):
    // `require_args` says `Failed to execute 'MessageEvent constructor': 1
    // argument required, but only 0 present.` and the browser says `Failed to
    // construct 'MessageEvent': …`; and a second argument that is neither
    // nullish nor an object is refused by naming the dictionary —
    // `MessageEventInit`, `MouseEventInit`, and so on for each class — where
    // this engine said only "the init argument is not an object".
    const std::string name = def.name;
    if (args.empty()) {
        js_throw_type_error("Failed to construct '" + name +
                            "': 1 argument required, but only 0 present.");
    }
    const std::string type = to_str(args[0]);
    const JsValue& init = js_arg(args, 1);
    if (!init.is_nullish() && !init.is_object_like()) {
        js_throw_type_error("Failed to construct '" + name + "': The provided value is not of type '" +
                            name + "Init'.");
    }
    JsValue event = new_event(realm, def.name, derived);
    EventState& state = *state_of<EventState>(event);
    state.type = type;
    if (init.is_object_like()) {
        state.bubbles = to_bool(init.get_property("bubbles"));
        state.cancelable = to_bool(init.get_property("cancelable"));
        state.composed = to_bool(init.get_property("composed"));
        // HTML §10.2.8's dictionary is not read in the order it lists its
        // members. Chromium 158 converts `lastEventId` before `origin`, and
        // `ports` before `source` (measured, finding 1076), and a page whose
        // two properties both fail to convert sees the first of those two
        // errors; `data` is `any` and cannot fail, so it is read here with
        // the rest.
        const bool message = name == "MessageEvent";
        for (const EventClass* cls : class_chain(def.name)) {
            for (const auto& field : cls->fields) {
                if (message) {
                    const std::string name = field.name;
                    if (name == "lastEventId" || name == "origin" || name == "source" ||
                        name == "ports") {
                        continue;
                    }
                }
                JsValue value = init.get_property(field.name);
                if (!value.is_undefined()) state.set_field(field.name, convert_field(field, value));
            }
        }
        if (message) {
            JsValue last = init.get_property("lastEventId");
            const std::string last_event_id = last.is_undefined() ? std::string() : to_str(last);
            JsValue origin = init.get_property("origin");
            const std::string origin_text = origin.is_undefined() ? std::string() : to_str(origin);
            JsValue list = init.get_property("ports");
            std::vector<JsValue> ports =
                convert_ports(list, "Failed to construct 'MessageEvent': Failed to read the 'ports' "
                                    "property from 'MessageEventInit': ");
            JsValue source_value = init.get_property("source");
            JsValue source =
                source_value.is_undefined() ? null() : convert_message_source(realm, source_value);
            state.set_field("lastEventId", str(last_event_id));
            state.set_field("origin", str(origin_text));
            state.set_field("ports", frozen_ports(std::move(ports)));
            state.set_field("source", source);
        }
    }
    return event;
}

void setup_event(Iface& I) {
    I.constant("NONE", 0);
    I.constant("CAPTURING_PHASE", 1);
    I.constant("AT_TARGET", 2);
    I.constant("BUBBLING_PHASE", 3);
    I.getter("type", [](Realm&) { return str(this_event().type); });
    I.getter("target", [](Realm&) {
        EventState& state = this_event();
        return state.target.is_undefined() ? null() : state.target;
    });
    I.alias("srcElement", "target");
    I.getter("currentTarget", [](Realm&) {
        EventState& state = this_event();
        return state.current_target.is_undefined() ? null() : state.current_target;
    });
    I.getter("eventPhase", [](Realm&) { return num(this_event().phase); });
    I.getter("bubbles", [](Realm&) { return boolean(this_event().bubbles); });
    I.getter("cancelable", [](Realm&) { return boolean(this_event().cancelable); });
    I.getter("composed", [](Realm&) { return boolean(this_event().composed); });
    I.getter("defaultPrevented", [](Realm&) { return boolean(this_event().canceled); });
    // `isTrusted` is not a member of `Event.prototype`: DOM §2.2 makes it
    // [LegacyUnforgeable], so it is an own accessor of every event and nothing
    // is on the prototype. Chromium 158 answers
    // `Object.getOwnPropertyDescriptor(Event.prototype, "isTrusted")` with
    // undefined and `Object.getOwnPropertyNames(Event.prototype)` with 22
    // names; this engine answered 23, one of them `isTrusted`, and finding
    // 946 had already put the own accessor on each event. Two doors to one
    // value is still one door too many: a script that asks the prototype gets
    // `undefined` in the browser and a getter here, and a class that extends
    // Event and reads `super.isTrusted` sees a value the browser does not
    // offer (Phase 1050).
    I.getter("timeStamp", [](Realm&) { return num(this_event().time_stamp); });
    I.accessor("cancelBubble",
        [](Realm&) { return boolean(this_event().stop_propagation); },
        [](Realm&, const JsValue& value) {
            if (to_bool(value)) this_event().stop_propagation = true;
        });
    I.accessor("returnValue",
        [](Realm&) { return boolean(!this_event().canceled); },
        [](Realm&, const JsValue& value) {
            EventState& state = this_event();
            if (!to_bool(value) && state.cancelable && !state.in_passive_listener) state.canceled = true;
        });
    I.method("stopPropagation", 0, [](Realm&, Args) {
        this_event().stop_propagation = true;
        return undefined();
    });
    I.method("stopImmediatePropagation", 0, [](Realm&, Args) {
        EventState& state = this_event();
        state.stop_propagation = true;
        state.stop_immediate = true;
        return undefined();
    });
    I.method("preventDefault", 0, [](Realm&, Args) {
        EventState& state = this_event();
        if (state.cancelable && !state.in_passive_listener) state.canceled = true;
        return undefined();
    });
    I.method("composedPath", 0, [](Realm&, Args) {
        EventState& state = this_event();
        // The path with the nodes the current target cannot see
        // taken out — a closed shadow tree's root and its contents from
        // outside the tree (finding 946).
        std::vector<JsValue> visible;
        visible.reserve(state.path.size());
        for (const JsValue& entry : state.path) {
            if (visible_to_current(state.current_target, entry)) visible.push_back(entry);
        }
        return JsValue::make_array(visible);
    });
    I.method("initEvent", 1, [](Realm&, Args args) {
        require_args(args, 1, "Event.initEvent");
        EventState& state = this_event();
        // Every conversion, then the operation's own first step, then the
        // event: an argument that throws leaves the event untouched, and it
        // throws even on an event that is dispatching (measured, Chromium
        // 158; finding 1061).
        const std::string type = to_str(args[0]);
        const bool bubbles = to_bool(js_arg(args, 1));
        const bool cancelable = to_bool(js_arg(args, 2));
        if (state.dispatching) return undefined();
        state.type = type;
        state.bubbles = bubbles;
        state.cancelable = cancelable;
        state.initialized = true;
        state.stop_propagation = state.stop_immediate = state.canceled = false;
        state.trusted = false;
        state.target = JsValue();
        state.layer_fixed = false;
        return undefined();
    });
}

// One field of the event, read behind the interface's brand: the browser's
// answer to `Object.getOwnPropertyDescriptor(MessageEvent.prototype, "ports")
// .get.call(new Event("x"))` is an `Illegal invocation`, not `undefined`
// (measured, Chromium 158; finding 1076), and `CustomEvent.prototype.detail`
// read on a `UIEvent` is refused for belonging to another interface even
// though a `UIEvent` has a `detail` of its own.
JsValue field_value(Realm& realm, const char* name, const char* iface) {
    EventState& state = this_event_of(realm, iface);
    JsValue* value = state.field(name);
    if (!value) throw_illegal_invocation(iface);
    return *value;
}

// `layerX` and `layerY` (Phase 1074), measured on Chromium 158. The value is
// the pointer less the origin of the layer the target is in, and the layer is
// the nearest element-or-self that is positioned or transformed (its origin is
// its border box's top-left, moved by the translation of its transform). With no
// target the origin is the document's (zero). The pointer is `clientX` plus the
// view's scroll when the event has a view, and `clientX` alone when it has none.
// A fraction is cut towards minus infinity, not rounded.
double layer_value(Realm& realm, EventState& state, Node* target, bool horizontal) {
    JsValue* client = state.field(horizontal ? "clientX" : "clientY");
    double point = client ? to_double(*client) : 0;
    JsValue* view = state.field("view");
    if (view && !view->is_nullish() && realm.document) {
        point += horizontal ? realm.document->scroll_x() : realm.document->scroll_y();
    }
    double origin = 0;
    if (target) {
        // The layer is a layout box, and the layout runs on demand, as the geometry
        // getters make it run (`getBoundingClientRect`).
        if (auto document = document_of(realm, *target)) document->ensure_layout();
        for (std::shared_ptr<Node> at = target->shared_from_this(); at; at = at->parent()) {
            if (!at->is_element()) continue;
            Element* el = at->as_element();
            if (el->layout_is_layer() && el->has_layout_box()) {
                const Rect& box = el->bounding_box();
                origin = horizontal ? box.x + el->layout_layer_translate_x()
                                    : box.y + el->layout_layer_translate_y();
                break;
            }
        }
    }
    return std::floor(point - origin);
}

// `layerX` and `layerY` as a read gives them (Phase 1074, the browser's order):
// the first read works out both from the layout of that moment and keeps them,
// through a later dispatch to the same target, until the event is initialised
// again.
double layer_read(Realm& realm, bool horizontal) {
    EventState& state = this_event_as("MouseEvent");
    if (!state.layer_fixed) {
        Node* target = node_ptr(state.target);
        state.layer_x = layer_value(realm, state, target, true);
        state.layer_y = layer_value(realm, state, target, false);
        state.layer_target = target ? std::weak_ptr<Node>(target->shared_from_this()) : std::weak_ptr<Node>();
        state.layer_fixed = true;
    }
    return horizontal ? state.layer_x : state.layer_y;
}

bool modifier_state(EventState& state, const std::string& key) {
    const char* field = key == "Control" ? "ctrlKey" : key == "Shift" ? "shiftKey" : key == "Alt" ? "altKey"
                      : key == "Meta" ? "metaKey" : nullptr;
    if (!field) return false;
    JsValue* value = state.field(field);
    return value && value->is_truthy();
}

// Shared by every Event subclass: one getter per field of the class.
void setup_event_class(Iface& I) {
    const auto* cls = static_cast<const EventClass*>(I.def.data);
    for (const auto& field : cls->fields) {
        const char* name = field.name;
        I.getter(name, [name, iface = cls->name](Realm& realm) { return field_value(realm, name, iface); });
    }
    const std::string name = cls->name;
    if (name == "UIEvent") {
        // Two members of the browser's `UIEvent.prototype` that this engine
        // did not have at all. Neither names a value the engine can make:
        // `sourceCapabilities` is an `InputDeviceCapabilities` only an input
        // event the browser itself dispatched carries, and `pseudoTarget` is
        // Chromium's own handle on the element a pseudo-class was matched
        // against. Chromium 158 answers `null` for both on a constructed
        // event, so an event a page can build is what this answers too; the
        // difference is that `'sourceCapabilities' in uiEvent` was false and
        // is true (Phase 1050).
        I.getter("pseudoTarget", [](Realm&) { return null(); });
        I.getter("sourceCapabilities", [](Realm&) { return null(); });
        I.getter("which", [](Realm&) {
            EventState& state = this_event();
            if (JsValue* key_code = state.field("keyCode")) return *key_code;
            if (JsValue* button = state.field("button")) return num(to_long(*button) + 1);
            return num(0);
        });
        I.method("initUIEvent", 1, [](Realm& realm, Args args) {
            // `1 argument required` is the browser's answer and this method
            // had none, which no suite asked (finding 1061).
            EventState& state = this_event_of(realm, "UIEvent");
            require_args(args, 1, "UIEvent.initUIEvent");
            // Converted first, in the order the arguments come in, and
            // written after the last one has succeeded: `detail` is a `long`
            // and a `valueOf` that throws used to leave `type`, `bubbles`,
            // `cancelable` and `view` changed behind the error (finding
            // 1061). `view` is `Window?`, so a document is refused with the
            // browser's own sentence.
            const std::string type = to_str(args[0]);
            const bool bubbles = to_bool(js_arg(args, 1));
            const bool cancelable = to_bool(js_arg(args, 2));
            const JsValue view = js_arg(args, 3);
            if (!view.is_nullish() && !is_window(realm, view)) {
                js_throw_type_error(
                    "Failed to execute 'initUIEvent' on 'UIEvent': parameter 4 is not of type "
                    "'Window'.");
            }
            const int32_t detail = to_long(js_arg(args, 4));
            if (state.dispatching) return undefined();
            state.type = type;
            state.bubbles = bubbles;
            state.cancelable = cancelable;
            state.set_field("view", view.is_nullish() ? null() : view);
            state.set_field("detail", num(detail));
            state.initialized = true;
            state.layer_fixed = false;  // an init drops a layer read kept (Phase 1074)
            return undefined();
        });
    } else if (name == "MouseEvent") {
        I.getter("pageX", [](Realm& realm) { return field_value(realm, "clientX", "MouseEvent"); });
        I.getter("pageY", [](Realm& realm) { return field_value(realm, "clientY", "MouseEvent"); });
        I.getter("x", [](Realm& realm) { return field_value(realm, "clientX", "MouseEvent"); });
        I.getter("y", [](Realm& realm) { return field_value(realm, "clientY", "MouseEvent"); });
        // An offset read is a first read too: Chromium fixes the layer pair at it (Phase 1074).
        I.getter("offsetX", [](Realm& realm) { layer_read(realm, true); return field_value(realm, "clientX", "MouseEvent"); });
        I.getter("offsetY", [](Realm& realm) { layer_read(realm, false); return field_value(realm, "clientY", "MouseEvent"); });
        // The getters are named `get layerX` and `get layerY` in the browser, which
        // is what their `name` shows (Phase 1074), so they are defined here and not
        // through `I.getter`, which names a getter by its property.
        define_accessor_value(I.proto, "layerX",
            make_function(I.realm, "get layerX", 0, [](Realm& realm, Args) -> JsValue {
                return num(layer_read(realm, true));
            }), JsValue());
        define_accessor_value(I.proto, "layerY",
            make_function(I.realm, "get layerY", 0, [](Realm& realm, Args) -> JsValue {
                return num(layer_read(realm, false));
            }), JsValue());
        // UI Events §3.5's two legacy aliases, which read the same
        // `relatedTarget` from two sides: `fromElement` is the target the
        // pointer left and `toElement` the one it entered. Measured on
        // Chromium 158 with `relatedTarget: document.body`:
        //   mouseover/click/mousemove -> from body, to null
        //   mouseout                  -> from null, to body
        //   no relatedTarget          -> both null
        // so only `mouseout` answers `toElement`, and `fromElement` is the
        // related target for every type but `mouseout` (Phase 1050).
        I.getter("fromElement", [](Realm&) {
            EventState& state = this_event();
            if (state.type == "mouseout") return JsValue(null());
            JsValue* related = state.field("relatedTarget");
            return related && !related->is_nullish() ? *related : JsValue(null());
        });
        I.getter("toElement", [](Realm&) {
            EventState& state = this_event();
            if (state.type != "mouseout") return JsValue(null());
            JsValue* related = state.field("relatedTarget");
            return related && !related->is_nullish() ? *related : JsValue(null());
        });
        I.method("getModifierState", 1, [](Realm&, Args args) {
            require_args(args, 1, "MouseEvent.getModifierState");
            return boolean(modifier_state(this_event(), to_str(args[0])));
        });
        I.method("initMouseEvent", 1, [](Realm& realm, Args args) {
            EventState& state = this_event_of(realm, "MouseEvent");
            require_args(args, 1, "MouseEvent.initMouseEvent");
            // Fifteen arguments, every one converted before the event is
            // touched: six of them are numbers, and a `valueOf` that throws
            // in any of those positions used to leave the event half written
            // (finding 1061). `view` is `Window?` and `relatedTarget` is
            // `EventTarget?`, both with the browser's own sentence for
            // anything else.
            const std::string type = to_str(args[0]);
            const bool bubbles = to_bool(js_arg(args, 1));
            const bool cancelable = to_bool(js_arg(args, 2));
            const JsValue view = js_arg(args, 3);
            if (!view.is_nullish() && !is_window(realm, view)) {
                js_throw_type_error(
                    "Failed to execute 'initMouseEvent' on 'MouseEvent': parameter 4 is not of type "
                    "'Window'.");
            }
            const int32_t detail = to_long(js_arg(args, 4));
            int32_t numbers[4];
            for (int i = 0; i < 4; ++i) numbers[i] = to_long(js_arg(args, 5 + i));
            bool keys[4];
            for (int i = 0; i < 4; ++i) keys[i] = to_bool(js_arg(args, 9 + i));
            const int32_t button = to_long(js_arg(args, 13));
            const JsValue related = js_arg(args, 14);
            if (!related.is_nullish() && !is_event_target(realm, related)) {
                js_throw_type_error(
                    "Failed to execute 'initMouseEvent' on 'MouseEvent': parameter 15 is not of type "
                    "'EventTarget'.");
            }
            if (state.dispatching) return undefined();
            state.type = type;
            state.bubbles = bubbles;
            state.cancelable = cancelable;
            state.set_field("view", view.is_nullish() ? null() : view);
            state.set_field("detail", num(detail));
            static const char* const kNumbers[] = {"screenX", "screenY", "clientX", "clientY"};
            for (int i = 0; i < 4; ++i) state.set_field(kNumbers[i], num(numbers[i]));
            static const char* const kKeys[] = {"ctrlKey", "altKey", "shiftKey", "metaKey"};
            for (int i = 0; i < 4; ++i) state.set_field(kKeys[i], boolean(keys[i]));
            state.set_field("button", num(button));
            state.set_field("relatedTarget", related.is_nullish() ? null() : related);
            state.initialized = true;
            state.layer_fixed = false;  // an init drops a layer read kept (Phase 1074)
            return undefined();
        });
    } else if (name == "KeyboardEvent") {
        I.constant("DOM_KEY_LOCATION_STANDARD", 0);
        I.constant("DOM_KEY_LOCATION_LEFT", 1);
        I.constant("DOM_KEY_LOCATION_RIGHT", 2);
        I.constant("DOM_KEY_LOCATION_NUMPAD", 3);
        I.method("getModifierState", 1, [](Realm&, Args args) {
            require_args(args, 1, "KeyboardEvent.getModifierState");
            return boolean(modifier_state(this_event(), to_str(args[0])));
        });
        // UI Events' legacy `initKeyboardEvent`, with the argument list Chromium 158
        // has: the fifth argument is a `keyIdentifier`, which this event does not keep
        // (its `key` stays as it was), and the modifiers follow `location`. Measured on
        // Chromium 158: a refused argument leaves the event as it was, a missing one
        // takes its default, and `initKeyboardEvent("keypress")` sets only the type.
        // Every argument is converted before the event is touched (finding 1061).
        // (Phase 1074.)
        I.method("initKeyboardEvent", 1, [](Realm& realm, Args args) {
            EventState& state = this_event_as("KeyboardEvent");
            require_args(args, 1, "KeyboardEvent.initKeyboardEvent");
            const std::string type = to_str(args[0]);
            const bool bubbles = to_bool(js_arg(args, 1));
            const bool cancelable = to_bool(js_arg(args, 2));
            const JsValue view = js_arg(args, 3);
            if (!view.is_nullish() && !is_window(realm, view)) {
                js_throw_type_error(
                    "Failed to execute 'initKeyboardEvent' on 'KeyboardEvent': parameter 4 is not of type "
                    "'Window'.");
            }
            (void)to_str(js_arg(args, 4));
            // `location` is an unsigned long: ToUint32, so -1 is 4294967295.
            const uint32_t location = js_to_uint32(to_double(js_arg(args, 5)));
            bool keys[4];
            for (int i = 0; i < 4; ++i) keys[i] = to_bool(js_arg(args, 6 + i));
            if (state.dispatching) return undefined();
            state.type = type;
            state.bubbles = bubbles;
            state.cancelable = cancelable;
            state.set_field("view", view.is_nullish() ? null() : view);
            state.set_field("detail", num(0));
            state.set_field("location", num(location));
            // Initialising clears `repeat` and the flags of preventDefault and stopPropagation.
            state.set_field("repeat", boolean(false));
            state.stop_propagation = state.stop_immediate = state.canceled = false;
            static const char* const kKeys[] = {"ctrlKey", "altKey", "shiftKey", "metaKey"};
            for (int i = 0; i < 4; ++i) state.set_field(kKeys[i], boolean(keys[i]));
            state.initialized = true;
            state.layer_fixed = false;  // an init drops a layer read kept (Phase 1074)
            return undefined();
        });
    } else if (name == "MessageEvent") {
        // HTML §10.2.8's two members this engine had neither of. The
        // initialiser is the legacy path a page uses on an event it already
        // has (`initEvent`'s cousin), and `userActivation` is a
        // `UserActivation` on a message the browser dispatched itself and
        // `null` on one a page built — measured on Chromium 158, which
        // answers null for the constructed event and lists the name in
        // `Object.getOwnPropertyNames(MessageEvent.prototype)` (Phase 1050).
        I.getter("userActivation", [](Realm&) { return JsValue(null()); });
        I.method("initMessageEvent", 1, [](Realm& realm, Args args) {
            EventState& state = this_event_of(realm, "MessageEvent");
            require_args(args, 1, "MessageEvent.initMessageEvent");
            // WebIDL converts every argument *before* the operation runs, so
            // an argument that fails to convert leaves the event exactly as
            // it was. This method did it the other way round for one merge:
            // it wrote `type`, `bubbles`, `cancelable`, `data`, `origin` and
            // `lastEventId`, and only then refused a `ports` value it could
            // not convert, so a page that caught the browser's TypeError
            // found six fields changed (finding 1061). Every conversion is
            // done first now, in the order the arguments come in, and nothing
            // is written until the last one has succeeded.
            //
            // The order is the order WebIDL asks in, and it is observable: a
            // `type` whose `toString` throws is the error a page sees, not
            // the `ports` argument's. `bubbles`, `cancelable` and `data` have
            // no conversion that can throw (a boolean is truthiness, `any` is
            // nothing at all), which is why a throwing `valueOf` in the
            // second or third position is *not* an error in the browser.
            const std::string type = to_str(args[0]);
            const bool bubbles = to_bool(js_arg(args, 1));
            const bool cancelable = to_bool(js_arg(args, 2));
            const JsValue data = js_arg(args, 3);
            const JsValue origin_arg = js_arg(args, 4);
            const std::string origin =
                origin_arg.is_undefined() ? std::string() : to_str(origin_arg);
            const JsValue last_arg = js_arg(args, 5);
            const std::string last_event_id =
                last_arg.is_undefined() ? std::string() : to_str(last_arg);
            // `MessageEventSource?` is converted as what Chromium converts it
            // to: any `EventTarget` will do — measured, a `document` is taken
            // and a plain object is not — and anything else is the browser's
            // "parameter 7 is not of type 'EventTarget'".
            JsValue source = js_arg(args, 6);
            if (!source.is_nullish() && !is_message_port(source) && !is_window(realm, source) &&
                !(is_wrapped_dom_object(source) && is_event_target(realm, source))) {
                js_throw_type_error(
                    "Failed to execute 'initMessageEvent' on 'MessageEvent': parameter 7 is not of "
                    "type 'EventTarget'.");
            }
            // The `ports` argument is a `sequence<MessagePort>` and the
            // list it becomes is frozen (`convert_ports` and `frozen_ports`
            // above say what the browser makes of each and why finding 1076
            // made the array one a page cannot write).
            std::vector<JsValue> ports = convert_ports(
                js_arg(args, 7),
                "Failed to execute 'initMessageEvent' on 'MessageEvent': ");
            // The dispatching rule is the operation's own first step, so it
            // is asked after the conversions: Chromium throws for a bad
            // argument even on an event that is being dispatched, and sets
            // nothing either way (measured).
            if (state.dispatching) return undefined();
            // Every conversion has succeeded: now, and only now, the event
            // is touched. Measured (Chromium 158): with no fourth argument
            // `data` is null, not undefined; `origin` and `lastEventId` are
            // the empty string; `source` is null; and `ports` is empty.
            state.type = type;
            state.bubbles = bubbles;
            state.cancelable = cancelable;
            state.set_field("data", data.is_undefined() ? JsValue(null()) : data);
            state.set_field("origin", str(origin));
            state.set_field("lastEventId", str(last_event_id));
            state.set_field("source", source.is_undefined() ? JsValue(null()) : source);
            state.set_field("ports", frozen_ports(std::move(ports)));
            state.initialized = true;
            state.layer_fixed = false;  // an init drops a layer read kept (Phase 1074)
            return undefined();
        });
    } else if (name == "WheelEvent") {
        I.constant("DOM_DELTA_PIXEL", 0);
        I.constant("DOM_DELTA_LINE", 1);
        I.constant("DOM_DELTA_PAGE", 2);
    } else if (name == "CustomEvent") {
        I.method("initCustomEvent", 1, [](Realm& realm, Args args) {
            EventState& state = this_event_of(realm, "CustomEvent");
            require_args(args, 1, "CustomEvent.initCustomEvent");
            // Converted first, like every other initialiser (finding 1061);
            // `detail` is `any` and cannot throw, so the order here is only
            // the rule kept.
            const std::string type = to_str(args[0]);
            const bool bubbles = to_bool(js_arg(args, 1));
            const bool cancelable = to_bool(js_arg(args, 2));
            const JsValue detail = js_arg(args, 3);
            if (state.dispatching) return undefined();
            state.type = type;
            state.bubbles = bubbles;
            state.cancelable = cancelable;
            state.set_field("detail", detail.is_undefined() ? null() : detail);
            state.initialized = true;
            state.layer_fixed = false;  // an init drops a layer read kept (Phase 1074)
            return undefined();
        });
    }
}

// ---------------------------------------------------------------------------
// Listeners
// ---------------------------------------------------------------------------

struct Listener {
    std::string type;
    /// A function, or an object with a handleEvent method. Unused for the
    /// `on<type>` handler, which is read when it runs.
    JsValue callback;
    bool capture{false};
    bool once{false};
    bool passive{false};
    bool removed{false};
    bool is_handler{false};
};

struct ListenerStore : JsExotic {
    std::vector<std::shared_ptr<Listener>> items;
    /// `on<type>` handlers: a function, or null once a script has cleared it.
    std::unordered_map<std::string, JsValue> handlers;
    /// Handlers compiled from an `on…` attribute, with the source they were
    /// compiled from.
    std::unordered_map<std::string, std::string> compiled_from;
    /// For the window's store only: the body or frameset element whose `on…`
    /// content attribute supplies each handler type. HTML keeps those attributes on
    /// the element and the handler on the Window, so the read of the window's
    /// handler needs an element to ask — and the standard's answer is the one the
    /// attribute was written on, not the document's own body, which is a different
    /// element for `document.createElement("body")` (Phase 1525). Recorded when the
    /// attribute changes, and only while that element stands; with nothing recorded
    /// the document's body is the source, which is what parsing leaves behind.
    std::unordered_map<std::string, std::weak_ptr<Element>> attribute_owner;

    void trace(Heap& heap) override {
        for (const auto& listener : items) heap.mark_value(listener->callback);
        for (const auto& entry : handlers) heap.mark_value(entry.second);
    }
};

ListenerStore* listeners_of(Realm& realm, const JsValue& target, bool create) {
    if (const JsValue* existing = slot(target, "listeners")) return state_of<ListenerStore>(*existing);
    if (!create) return nullptr;
    auto store = std::make_shared<ListenerStore>();
    JsObject* cell = Heap::default_heap().allocate_object();
    cell->prototype = realm.intrinsics->object_proto;
    cell->exotic = store;
    set_slot(target, "listeners", JsValue::make_object(cell));
    return store.get();
}

JsValue event_target_receiver(Realm& realm) {
    const JsValue& self = JsValue::current_this();
    if (self.is_nullish() && realm.window.is_object()) return realm.window;
    if (!is_event_target(realm, self)) throw_illegal_invocation("EventTarget");
    return self;
}

// DOM §"default passive value", which the HTML spec's note on passive event
// listeners is written for: four event types are passive by default, but only
// on the objects whose scroll the page would cancel — the Window, an HTML
// Document, and that document's root element and body element. On a `div`, on a
// plain `EventTarget`, or for any other event type the ordinary default of
// `false` stands, and so the rule needs both the type and the target.
bool default_passive_for(Realm& realm, const JsValue& target, const std::string& type) {
    if (type != "wheel" && type != "mousewheel" && type != "touchstart" && type != "touchmove") {
        return false;
    }
    if (realm.window.is_object() && target.object_val == realm.window.object_val) return true;
    Node* node = node_ptr(target);
    if (!node) return false;
    if (node->is_document()) return true;
    if (!node->is_element()) return false;
    auto document = node->owner_document();
    if (!document) return false;
    Node* root = document->document_element().get();
    Node* body = document->body().get();
    return node == root || node == body;
}

struct ListenerOptions {
    bool capture{false};
    bool once{false};
    bool passive{false};
    /// Whether the page wrote `passive` at all. An absent member, an
    /// `undefined` one and a `null` one are not a decision: the WebIDL member
    /// is `boolean? passive = null`, and DOM then asks the target for its
    /// default. Only a value that converts answers for the listener.
    bool passive_explicit{false};
    JsValue signal;
};

ListenerOptions read_options(const JsValue& value, bool for_removal) {
    ListenerOptions options;
    if (value.is_object_like()) {
        options.capture = to_bool(value.get_property("capture"));
        if (!for_removal) {
            options.once = to_bool(value.get_property("once"));
            const JsValue passive = value.get_property("passive");
            options.passive_explicit = !passive.is_nullish();
            options.passive = options.passive_explicit && to_bool(passive);
            options.signal = value.get_property("signal");
        }
    } else {
        options.capture = to_bool(value);
    }
    return options;
}

void remove_listener(ListenerStore& store, const std::shared_ptr<Listener>& listener) {
    listener->removed = true;
    for (auto it = store.items.begin(); it != store.items.end(); ++it) {
        if (*it == listener) {
            store.items.erase(it);
            return;
        }
    }
}

JsValue construct_event_target(Realm& realm, const InterfaceDef&, Args, const JsValue* derived) {
    return realm.make("EventTarget", nullptr, derived);
}

void setup_event_target(Iface& I) {
    I.method("addEventListener", 2, [](Realm& r, Args args) {
        JsValue target = event_target_receiver(r);
        require_args(args, 2, "EventTarget.addEventListener");
        const std::string type = to_str(args[0]);
        const JsValue& callback = args[1];
        // The callback is Argument 1, so it is converted first: a listener that
        // is neither callable nor null throws before the dictionary is read at
        // all, which is what Chromium and `main` both do. The dictionary is
        // converted next, and still before the algorithm looks at the callback —
        // so a page's `passive`, `once` and `signal` getters run, and a `signal`
        // that is not an AbortSignal throws, for
        // `addEventListener(type, null, options)` too.
        if (!callback.is_nullish() && !callback.is_object_like()) {
            js_throw_type_error("Failed to execute 'addEventListener' on 'EventTarget': parameter 2 is not of type 'Object'.");
        }
        ListenerOptions options = read_options(js_arg(args, 2), false);
        if (!options.passive_explicit) options.passive = default_passive_for(r, target, type);
        if (!options.signal.is_undefined()) {
            bool aborted = false;
            if (!on_abort(options.signal, nullptr, aborted)) {
                js_throw_type_error("Failed to execute 'addEventListener' on 'EventTarget': member signal is not of type 'AbortSignal'.");
            }
            if (aborted) return undefined();
        }
        if (callback.is_nullish()) return undefined();
        ListenerStore& store = *listeners_of(r, target, true);
        for (const auto& existing : store.items) {
            if (!existing->is_handler && existing->type == type && existing->capture == options.capture &&
                strict_equals(existing->callback, callback)) {
                return undefined();
            }
        }
        auto listener = std::make_shared<Listener>();
        listener->type = type;
        listener->callback = callback;
        listener->capture = options.capture;
        listener->once = options.once;
        listener->passive = options.passive;
        store.items.push_back(listener);
        if (!options.signal.is_undefined()) {
            // The store lives as long as the target's object; the listener
            // is found again through it, so nothing here outlives either.
            std::weak_ptr<Listener> weak = listener;
            JsValue holder = target;
            Realm* realm = &r;
            bool aborted = false;
            on_abort(options.signal, [weak, holder, realm]() {
                auto held = weak.lock();
                if (!held || !realm->alive) return;
                if (ListenerStore* current = listeners_of(*realm, holder, false)) remove_listener(*current, held);
            }, aborted);
        }
        return undefined();
    });
    I.method("removeEventListener", 2, [](Realm& r, Args args) {
        JsValue target = event_target_receiver(r);
        require_args(args, 2, "EventTarget.removeEventListener");
        const std::string type = to_str(args[0]);
        const JsValue& callback = args[1];
        // The same order: the callback's type first, then the dictionary, so the
        // `capture` getter runs for a callback that is `null` and not for one
        // that is a number. `passive` and `once` are not members of
        // EventListenerOptions, so removing reads neither.
        if (!callback.is_nullish() && !callback.is_object_like()) {
            js_throw_type_error("Failed to execute 'removeEventListener' on 'EventTarget': parameter 2 is not of type 'Object'.");
        }
        ListenerOptions options = read_options(js_arg(args, 2), true);
        if (callback.is_nullish()) return undefined();
        ListenerStore* store = listeners_of(r, target, false);
        if (!store) return undefined();
        for (const auto& existing : store->items) {
            if (!existing->is_handler && existing->type == type && existing->capture == options.capture &&
                strict_equals(existing->callback, callback)) {
                remove_listener(*store, existing);
                break;
            }
        }
        return undefined();
    });
    I.method("dispatchEvent", 1, [](Realm& r, Args args) {
        JsValue target = event_target_receiver(r);
        require_args(args, 1, "EventTarget.dispatchEvent");
        EventState* state = state_of<EventState>(args[0]);
        if (!state) {
            js_throw_type_error("Failed to execute 'dispatchEvent' on 'EventTarget': parameter 1 is not of type 'Event'.");
        }
        if (state->dispatching || !state->initialized) {
            throw_dom(r, "InvalidStateError", "The event is already being dispatched or has not been initialized.");
        }
        return boolean(dispatch(r, target, args[0], false));
    });
}

// ---------------------------------------------------------------------------
// Event handlers: on<type>
// ---------------------------------------------------------------------------

const char* const kGlobalHandlers[] = {
    "abort", "auxclick", "beforeinput", "beforematch", "beforetoggle", "blur", "cancel", "canplay",
    "canplaythrough", "change", "click", "close", "contextlost", "contextmenu", "contextrestored", "copy",
    "cuechange", "cut", "dblclick", "drag", "dragend", "dragenter", "dragleave", "dragover", "dragstart", "drop",
    "durationchange", "emptied", "ended", "error", "focus", "formdata", "input", "invalid", "keydown", "keypress",
    "keyup", "load", "loadeddata", "loadedmetadata", "loadstart", "mousedown", "mouseenter", "mouseleave",
    "mousemove", "mouseout", "mouseover", "mouseup", "paste", "pause", "play", "playing", "progress", "ratechange",
    "reset", "resize", "scroll", "scrollend", "securitypolicyviolation", "seeked", "seeking", "select",
    "slotchange", "stalled", "submit", "suspend", "timeupdate", "toggle", "volumechange", "waiting", "wheel",
    "touchstart", "touchend", "touchmove", "touchcancel", "animationstart", "animationiteration", "animationend",
    "animationcancel", "transitionrun", "transitionstart", "transitionend", "transitioncancel", "pointerdown",
    "pointerup", "pointermove", "pointerover", "pointerout", "pointerenter", "pointerleave", "pointercancel",
    "gotpointercapture", "lostpointercapture", "selectstart", "selectionchange", "readystatechange",
    "visibilitychange", "fullscreenchange", "fullscreenerror",
};

const char* const kWindowHandlers[] = {
    "afterprint", "beforeprint", "beforeunload", "hashchange", "languagechange", "message", "messageerror",
    "offline", "online", "pagehide", "pageshow", "popstate", "rejectionhandled", "storage", "unhandledrejection",
    "unload",
};

// HTML's legacy prefixed animation event handlers. The attribute is written all
// lowercase — `onwebkitanimationend` — while the event type it names keeps its
// capitals, `webkitAnimationEnd` (HTML §"event handlers on elements, Document
// objects, and Window objects", the table of legacy-prefixed names). They are
// not aliases of the unprefixed handler: DOM's listener filtering answers a
// prefixed name to an unprefixed event only when the event is trusted, and an
// event the page dispatches itself never is.
struct PrefixedHandler {
    const char* attribute;
    const char* event_type;
};

const PrefixedHandler kLegacyPrefixedHandlers[] = {
    {"onwebkitanimationstart", "webkitAnimationStart"},
    {"onwebkitanimationiteration", "webkitAnimationIteration"},
    {"onwebkitanimationend", "webkitAnimationEnd"},
    {"onwebkittransitionend", "webkitTransitionEnd"},
};

// The attribute a handler of this event type is written in. Every other name is
// the type with `on` in front of it, capitals and all.
std::string handler_attribute_name(const std::string& type) {
    for (const auto& legacy : kLegacyPrefixedHandlers) {
        if (type == legacy.event_type) return legacy.attribute;
    }
    return "on" + type;
}

// Handlers that, written on <body>, belong to the window.
bool is_window_reflecting(const std::string& type) {
    static const char* const kReflecting[] = {"blur", "error", "focus", "load", "resize", "scroll"};
    for (const char* name : kReflecting) {
        if (type == name) return true;
    }
    for (const char* name : kWindowHandlers) {
        if (type == name) return true;
    }
    return false;
}

bool is_body_like(const Node* node) {
    return node && (is_html_element(*node, "body") || is_html_element(*node, "frameset"));
}

// The element whose `on<type>` attribute supplies the handler of `target`.
Element* handler_attribute_source(Realm& realm, const JsValue& target, const std::string& type) {
    if (Node* node = node_ptr(target)) {
        if (!node->is_element()) return nullptr;
        // The window's handler, and the window's own body element is the source —
        // but only for a body element of this document, which is the condition
        // `handler_target` forwards under. A body element of another document (a
        // template's, `createHTMLDocument`'s) is nobody's body here and keeps its
        // own attribute as its source.
        if (is_body_like(node) && is_window_reflecting(type) && document_of(realm, *node) == realm.document) {
            return nullptr;
        }
        return static_cast<Element*>(node);
    }
    if (realm.window.is_object() && target.object_val == realm.window.object_val && realm.document &&
        is_window_reflecting(type)) {
        auto body = realm.document->body();
        return body ? body.get() : nullptr;
    }
    return nullptr;
}

void ensure_handler_listener(ListenerStore& store, const std::string& type, bool at_front) {
    for (const auto& existing : store.items) {
        if (existing->is_handler && existing->type == type) return;
    }
    auto listener = std::make_shared<Listener>();
    listener->type = type;
    listener->is_handler = true;
    if (at_front) store.items.insert(store.items.begin(), listener);
    else store.items.push_back(listener);
}

// Compiles the source of an `on…` attribute. The function is named after
// the attribute — `function onclick(event) { … }`, as a browser writes it —
// so it is compiled from that source rather than through the global Function
// constructor, which names its functions `anonymous` (finding 946). Eval is
// asked indirectly (a host call is not a direct eval), so the handler is
// compiled in the global scope, where the Function constructor put it.
JsValue compile_handler(Realm& realm, const std::string& type, const std::string& source) {
    if (!realm.window.is_object()) return null();
    JsValue eval_function = realm.window.get_property("eval");
    if (!eval_function.is_function()) return null();
    const std::string program = "(function " + handler_attribute_name(type) + "(event) {\n" + source + "\n})";
    JsValue compiled = null();
    JsValue thrown;
    JsIntrinsics* raised_in = nullptr;
    const bool ok = js_capture_throw([&] {
        compiled = js_call(eval_function, JsValue(), {str(program)});
    }, thrown, &raised_in);
    if (!ok) {
        js_report_uncaught(thrown, raised_in);
        return null();
    }
    return compiled;
}

} // namespace

JsValue frozen_ports(std::vector<JsValue> ports) {
    JsValue array = JsValue::make_array(std::move(ports));
    if (JsObject* cell = array.property_cell()) {
        cell->frozen = true;
        cell->sealed = true;
        cell->extensible = false;
    }
    return array;
}

JsValue get_event_handler(Realm& realm, const JsValue& target, const std::string& type) {
    ListenerStore* store = listeners_of(realm, target, false);
    Element* source = handler_attribute_source(realm, target, type);
    const std::string* text = source ? source->attribute(handler_attribute_name(type)) : nullptr;
    if (store) {
        auto home = store->attribute_owner.find(type);
        if (home != store->attribute_owner.end()) {
            std::shared_ptr<Element> owner = home->second.lock();
            if (!owner) store->attribute_owner.erase(home);
            else {
                // The element that was written is the source, whatever the
                // document's own body holds beside it.
                source = nullptr;
                text = owner->attribute(handler_attribute_name(type));
            }
        }
    }
    if (store) {
        auto found = store->handlers.find(type);
        if (found != store->handlers.end()) {
            auto compiled = store->compiled_from.find(type);
            // A handler a script assigned, or one compiled from the text the
            // attribute still has.
            if (compiled == store->compiled_from.end() || (text && *text == compiled->second)) return found->second;
        }
    }
    if (!text) return null();
    if (!store) store = listeners_of(realm, target, true);
    JsValue compiled = compile_handler(realm, type, *text);
    store->handlers[type] = compiled;
    store->compiled_from[type] = *text;
    ensure_handler_listener(*store, type, true);
    return compiled;
}

void set_event_handler(Realm& realm, const JsValue& target, const std::string& type, const JsValue& handler) {
    ListenerStore& store = *listeners_of(realm, target, true);
    store.compiled_from.erase(type);
    store.handlers[type] = handler.is_object_like() ? handler : null();
    if (handler.is_object_like()) ensure_handler_listener(store, type, false);
}

void event_handler_attribute_changed(Realm& realm, Element& element, const std::string& name) {
    if (name.size() < 3 || name.compare(0, 2, "on") != 0) return;
    const std::string type = name.substr(2);
    JsValue target;
    // The same condition `handler_target` reads the attribute under: a body or
    // frameset element of *this* document, whose handler is the window's. A body
    // element of another document is no window's body, and must not reach into
    // this realm's window store.
    if (is_body_like(&element) && is_window_reflecting(type) && document_of(realm, element) == realm.document) {
        target = realm.window;
    } else if (element.script_object()) {
        target = wrap(realm, element);
    }
    if (!target.is_object()) return;
    const bool window_target = realm.window.is_object() && target.object_val == realm.window.object_val;
    // The window's store is made here if it does not exist yet: the record is the
    // only place a detached body element's attribute can be remembered, and an
    // element whose attribute is written before anything has ever listened on the
    // window is exactly the case `Body-FrameSet-Event-Handlers.html` opens with.
    ListenerStore* store = listeners_of(realm, target, window_target);
    if (!store) return;
    // The attribute is the handler from now on, whatever a script had set.
    store->handlers.erase(type);
    store->compiled_from.erase(type);
    if (window_target) {
        // ... and it is *this* element's attribute from now on (Phase 1525). An
        // attribute set at parse time, before any store existed, needs no record:
        // the document's body is the source then, as it has always been. A removal
        // takes the record back, so the document's own body answers again.
        if (std::shared_ptr<Node> held = element.weak_from_this().lock(); element.has_attribute(name) && held) {
            store->attribute_owner[type] = std::static_pointer_cast<Element>(held);
            // The attribute installs the handler, and does not wait for a read of it:
            // `ensure_handler_listener` only says that this object has a handler of
            // this type, and the program is still compiled by the dispatch that runs
            // it (or by a read, whichever comes first).
            ensure_handler_listener(*store, type, true);
        } else if (auto held = store->attribute_owner.find(type); held != store->attribute_owner.end()
                   && held->second.lock().get() == &element) {
            // Only the element that was written takes the record back: another body
            // element losing its attribute leaves the one in force where it is.
            store->attribute_owner.erase(held);
        }
    }
}

namespace {

JsValue handler_target(Realm& realm, const std::string& type) {
    const JsValue& self = JsValue::current_this();
    if (self.is_nullish() && realm.window.is_object()) return realm.window;
    if (is_body_like(node_ptr(self)) && is_window_reflecting(type) && realm.window.is_object() &&
        document_of(realm, *node_ptr(self)) == realm.document) {
        return realm.window;
    }
    if (!is_event_target(realm, self)) throw_illegal_invocation("EventTarget");
    return self;
}

// The accessor for one event handler attribute, named as HTML names it and
// keyed by the event type it listens for. The two differ only for the four
// legacy prefixed animation handlers.
void define_handler_as(Iface& I, const std::string& name, const std::string& event_type) {
    Realm& realm = I.realm;
    define_accessor_value(I.proto, name.c_str(),
        make_function(realm, name.c_str(), 0, [event_type](Realm& r, Args) -> JsValue {
            return get_event_handler(r, handler_target(r, event_type), event_type);
        }),
        make_function(realm, name.c_str(), 1, [event_type](Realm& r, Args args) -> JsValue {
            set_event_handler(r, handler_target(r, event_type), event_type, js_arg(args, 0));
            return JsValue::make_undefined();
        }));
}

} // namespace

void define_event_handlers(Iface& I, bool window_reflecting) {
    for (const char* type : kGlobalHandlers) {
        define_handler_as(I, std::string("on") + type, type);
    }
    for (const auto& legacy : kLegacyPrefixedHandlers) {
        define_handler_as(I, legacy.attribute, legacy.event_type);
    }
    if (window_reflecting) {
        for (const char* type : kWindowHandlers) define_handler_as(I, std::string("on") + type, type);
    }
}

// ---------------------------------------------------------------------------
// Dispatch
// ---------------------------------------------------------------------------

namespace {

struct PathEntry {
    JsValue object;
    /// What `event.target` is for listeners here: the target itself, or the
    /// host of the shadow tree it is in.
    JsValue target;
    bool at_target{false};
    Node* node{nullptr};
};

void call_listener(Realm& realm, EventState& state, const JsValue& event, const JsValue& current,
                   const std::shared_ptr<Listener>& listener) {
    EventsPart& part = realm.part<EventsPart>();
    JsValue callback = listener->callback;
    if (listener->is_handler) {
        callback = get_event_handler(realm, current, state.type);
        if (!callback.is_object_like()) return;
    }
    const JsValue previous_event = part.current_event;
    part.current_event = event;
    state.in_passive_listener = listener->passive;

    JsValue result;
    JsValue thrown;
    JsIntrinsics* raised_in = nullptr;
    const bool ok = js_capture_throw([&] {
        JsScriptScope scope;
        if (listener->is_handler) {
            const bool is_window = realm.window.is_object() && current.object_val == realm.window.object_val;
            if (state.type == "error" && is_window && state.field("error")) {
                // window.onerror(message, source, line, column, error)
                result = js_call(callback, current, {*state.field("message"), *state.field("filename"),
                                                     *state.field("lineno"), *state.field("colno"),
                                                     *state.field("error")});
                if (result.type == JsType::Boolean && result.bool_val) state.canceled = true;
            } else {
                if (!callback.is_function()) return;
                result = js_call(callback, current, {event});
                if (result.type == JsType::Boolean && !result.bool_val && state.cancelable) state.canceled = true;
            }
        } else if (callback.is_function()) {
            js_call(callback, current, {event});
        } else {
            JsValue handle = callback.get_property("handleEvent");
            if (!handle.is_function()) js_throw_type_error("The listener's handleEvent is not a function");
            js_call(handle, callback, {event});
        }
    }, thrown, &raised_in);
    state.in_passive_listener = false;
    part.current_event = previous_event;
    if (!ok) js_report_uncaught(thrown, raised_in);
}

// Runs the listeners of one object on the path. `capture_pass` says which of
// the two walks this is; an object the event is targeted at hears both kinds
// of listener, each in its walk.
void invoke_listeners(Realm& realm, EventState& state, const JsValue& event, const PathEntry& entry,
                      bool capture_pass, std::shared_ptr<Event>& native) {
    if (state.stop_propagation) return;
    state.current_target = entry.object;
    state.target = entry.target;
    state.phase = entry.at_target ? 2 : (capture_pass ? 1 : 3);

    // `relatedTarget` is retargeted against the target this listener sees, the
    // way `target` itself is: a node inside a shadow tree appears as that
    // tree's host to every listener outside it, so a closed tree's own node
    // never leaks (DOM §2.7, "retargeting"; Chromium 158, measured; Phase
    // 1616's family). A related node the walk does not reach — one in another
    // document, a node in a tree with no host between it and the listener —
    // and a `relatedTarget` that is no node are left as they are, and so is a
    // listener inside the same tree, which sees the node itself.
    //
    // The value is not put back afterwards: the last struct a dispatch reached
    // keeps its answer, as `target` does, so reading `relatedTarget` after the
    // dispatch gives what the outermost listener saw (Chromium 158, measured).
    if (JsValue* related = state.field("relatedTarget")) {
        if (Node* from = node_ptr(*related)) {
            if (Node* shown = node_ptr(entry.target)) {
                const std::shared_ptr<Node> home = ShadowRoot::tree_of(*shown);
                const std::shared_ptr<Node> adjusted =
                    ShadowRoot::retargeted_into(from->shared_from_this(), home.get());
                if (adjusted && adjusted.get() != from) *related = wrap(realm, adjusted);
            }
        }
    }

    // Listeners native code put on the node.
    if (entry.node && entry.node->has_listeners(state.type)) {
        if (!native) {
            native = std::make_shared<Event>(state.type, state.bubbles, state.cancelable);
            if (Node* target_node = node_ptr(state.target)) native->set_target(target_node->shared_from_this());
            if (JsValue* key = state.field("key")) native->key = key->to_string();
            if (JsValue* code = state.field("code")) native->code = code->to_string();
        }
        native->set_current_target(entry.node->shared_from_this());
        native->set_event_phase(static_cast<EventPhase>(state.phase));
        // At the target the native listeners of both kinds run once.
        if (!entry.at_target || capture_pass) entry.node->run_native_listeners(native, capture_pass, entry.at_target);
        if (native->default_prevented() && state.cancelable) state.canceled = true;
        if (native->propagation_stopped()) state.stop_propagation = true;
    }

    // A handler written as an attribute is a listener from the start.
    if (Element* source = handler_attribute_source(realm, entry.object, state.type)) {
        if (source->has_attribute(handler_attribute_name(state.type))) {
            ensure_handler_listener(*listeners_of(realm, entry.object, true), state.type, true);
        }
    }
    ListenerStore* store = listeners_of(realm, entry.object, false);
    if (!store || store->items.empty()) return;
    const std::vector<std::shared_ptr<Listener>> snapshot = store->items;
    for (const auto& listener : snapshot) {
        if (listener->removed || listener->type != state.type) continue;
        if (listener->capture != capture_pass) continue;
        if (listener->once) {
            // The store may have been replaced by nothing, never by another.
            if (ListenerStore* current = listeners_of(realm, entry.object, false)) remove_listener(*current, listener);
        }
        call_listener(realm, state, event, entry.object, listener);
        if (state.stop_immediate) break;
    }
}

} // namespace

bool dispatch(Realm& realm, const JsValue& target, const JsValue& event, bool trusted, const JsValue* shown_target) {
    EventState* found = state_of<EventState>(event);
    if (!found || !target.is_object()) return true;
    // The state is shared with the object; a listener cannot make it go away
    // while `event` is held here.
    EventState& state = *found;
    state.trusted = trusted;
    state.dispatching = true;
    // Not cleared here: an event whose propagation was stopped before it was
    // dispatched (`e.cancelBubble = true`) reaches no listener. The flags are
    // cleared when the dispatch is over.

    // The path: the target, its ancestors, and the window after the document.
    std::vector<PathEntry> path;
    NodeVector node_path;
    if (Node* start = node_ptr(target)) {
        std::shared_ptr<Node> at = start->shared_from_this();
        JsValue seen_target = target;
        bool at_target = true;
        std::shared_ptr<Node> root;
        // The tree the target is in. A non-composed event stops at the edge of
        // *that* tree and at no other: a light node assigned to a slot is
        // dispatched through the slot and its shadow tree's own nodes, and out
        // past the host, because the tree the node is in is the document's
        // (DOM §2.7, "get the parent"; Chromium 158, measured; Phase 1657).
        std::shared_ptr<Node> target_root = at;
        while (target_root->parent()) target_root = target_root->parent();
        const std::shared_ptr<Node> origin = at;
        while (at) {
            // A relatedTarget the retargeting hides is shown as the target
            // itself, and the path ends there: the host that both turn into
            // and every node above it hear nothing (Chromium 158, measured;
            // Phase 1657). Two nodes that retargeting does not touch -- the
            // same element twice in one tree, or a pair inside the target's
            // own tree -- still bubble as usual.
            if (JsValue* related_field = state.field("relatedTarget")) {
                if (Node* related = node_ptr(*related_field)) {
                    std::shared_ptr<Node> tree = ShadowRoot::tree_of(*at);
                    std::shared_ptr<Node> adjusted =
                        ShadowRoot::retargeted_into(related->shared_from_this(), tree.get());
                    if (adjusted && node_ptr(seen_target) == adjusted.get() &&
                        (adjusted.get() != related || node_ptr(seen_target) != start)) {
                        break;
                    }
                }
            }
            PathEntry entry;
            entry.object = wrap(realm, at);
            entry.target = seen_target;
            entry.at_target = at_target;
            entry.node = at.get();
            path.push_back(entry);
            node_path.push_back(at);
            at_target = false;
            root = at;
            // A light node's parent on the event's path is the slot it is
            // assigned to, so the slot and the shadow tree it is in hear the
            // event too: `light>s1>inner>#document-fragment>host>...`
            // (Chromium 158, measured; Phase 1657).
            auto parent = at->parent();
            if (std::shared_ptr<Node> slot = ShadowRoot::assigned_slot_of(*at)) parent = slot;
            if (!parent && at->is_document_fragment()) {
                if (auto* shadow = dynamic_cast<ShadowRoot*>(at.get())) {
                    if (!state.composed && at == target_root) break;
                    // Outside the shadow tree the event appears to come from the
                    // host -- but only when the target was in that tree: a light
                    // node assigned to a slot walks out through the tree it is
                    // distributed into and is still its own target on the far
                    // side (Chromium 158, measured; Phase 1657).
                    parent = shadow->host();
                    if (parent) {
                        if (ShadowRoot::retargeted_into(origin, at.get())) {
                            seen_target = wrap(realm, parent);
                            at_target = true;
                        }
                    }
                }
            }
            at = parent;
        }
        if (root && root->is_document() && root == realm.document && realm.window.is_object() && state.type != "load") {
            PathEntry entry;
            entry.object = realm.window;
            entry.target = seen_target;
            path.push_back(entry);
        }
    } else {
        PathEntry entry;
        entry.object = target;
        entry.target = shown_target ? *shown_target : target;
        entry.at_target = true;
        path.push_back(entry);
    }
    state.path.clear();
    for (const auto& entry : path) state.path.push_back(entry.object);
    state.target = shown_target ? *shown_target : target;
    // A MouseEvent's layerX and layerY are not worked out here (Phase 1074): the
    // browser works them out at the first read, and a dispatch to the target they
    // were kept for keeps them, so a dispatch nobody reads lays nothing out.
    if (state.layer_fixed && state.layer_target.lock().get() != node_ptr(state.target)) {
        state.layer_fixed = false;
    }

    // A removed frame's realm is kept detached (Phase 1182), and Chromium 158
    // runs no listener of its retained tree: a dispatch on its element,
    // document or window fires nothing, though the objects answer as they
    // did (finding 1182's lost lines). The path above is still built, so the
    // event's target reads as it does on any dispatch; only the invocation
    // is skipped. Whether a click's activation is skipped with it is
    // unmeasured (finding 1498). A windowless document
    // (DOMParser's, an XML tree) is no detached frame and keeps its
    // listeners: `document_is_detached_frame` asks for the realm itself.
    bool detached_target = false;
    if (Node* at = node_ptr(target)) {
        std::shared_ptr<Document> owner = at->is_document() ? nullptr : at->owner_document();
        const Document* doc = at->is_document() ? static_cast<const Document*>(at) : owner.get();
        detached_target = doc && document_is_detached_frame(*doc);
    } else if (target.is_object() && target.object_val) {
        for (Realm* owner : live_realms()) {
            if (owner->window.is_object() && owner->window.object_val.get() == target.object_val.get()
                && owner->document && document_is_detached_frame(*owner->document)) {
                detached_target = true;
                break;
            }
        }
    }

    // What a click does: a checkbox changes before its listeners run.
    // The rule is keyed on the event being a click of the mouse interfaces, not
    // on a `button` field the shell happens to fill in: DOM runs the legacy
    // activation behaviour for a page's `dispatchEvent(new MouseEvent("click"))`
    // exactly as it does for the shell's, while a plain `new Event("click")` has
    // none (Phase 1746, `dom/events/Event-dispatch-click.html`). The interface is
    // the brand the event was made with (`EventState::iface`), which a page cannot
    // take away by touching a prototype (finding 1076).
    Activation activation;
    const bool is_click = state.type == "click" &&
                          (state.iface == "MouseEvent" || state.iface == "PointerEvent");
    if (is_click && !node_path.empty()) {
        NodeVector candidates;
        candidates.push_back(node_path.front());
        if (state.bubbles) candidates.insert(candidates.end(), node_path.begin() + 1, node_path.end());
        activation = before_click(realm, candidates);
    }

    std::shared_ptr<Event> native;
    if (!detached_target) {
        // A form nested in a form — which HTML forbids ("A form element must not
        // possibly be nested within a form element") and a script can build anyway,
        // as `Event-dispatch-single-activation-behavior.html` does in sixteen of its
        // rows — keeps its submission and its reset to itself: the event still
        // travels the rest of the path, so a listener on the body, the document or
        // the window hears it, but it is not delivered to the form that improperly
        // contains it, in either phase. Measured here rather than read off the
        // prose: HTML's form submission says the submit event bubbles, and says
        // nothing about a second form on the way (Phase 1746, finding 1746).
        const bool form_walk = state.iface == "SubmitEvent" || state.iface == "ResetEvent";
        const JsValue dispatched_to = path.empty() ? JsValue() : path.front().object;
        const auto skips = [form_walk, dispatched_to](const PathEntry& entry) {
            if (!form_walk) return false;
            // The form the event was fired at is the one that answers for it; only
            // a *second* form on the way up is skipped.
            if (entry.object.is_object() && entry.object.object_val &&
                entry.object.object_val.get() == dispatched_to.object_val.get()) return false;
            const Node* node = node_ptr(entry.object);
            return node && is_html_element(*node, "form");
        };
        for (std::size_t i = path.size(); i-- > 0;) {
            if (skips(path[i])) continue;
            invoke_listeners(realm, state, event, path[i], true, native);
        }
        for (std::size_t i = 0; i < path.size(); ++i) {
            if (!path[i].at_target && !state.bubbles) continue;
            if (skips(path[i])) continue;
            invoke_listeners(realm, state, event, path[i], false, native);
        }
    }

    state.phase = 0;
    state.current_target = JsValue();
    state.dispatching = false;
    state.stop_propagation = state.stop_immediate = false;
    state.path.clear();
    // After a dispatch `target` stays what it was for listeners outside any
    // shadow tree.
    state.target = path.empty() ? target : path.back().target;

    const bool cancelled = state.canceled;
    if (activation.target) after_click(realm, activation, event, cancelled);
    return !cancelled;
}

JsValue make_event(Realm& realm, const char* iface, const std::string& type, bool bubbles, bool cancelable,
                   std::vector<EventField> fields, bool composed) {
    JsValue event = new_event(realm, iface, nullptr);
    EventState& state = *state_of<EventState>(event);
    state.type = type;
    state.bubbles = bubbles;
    state.cancelable = cancelable;
    state.composed = composed;
    for (auto& field : fields) state.set_field(field.name, std::move(field.value));
    return event;
}

bool begin_event_dispatch_at_target(const JsValue& event, const JsValue& target, bool trusted) {
    EventState* state = state_of<EventState>(event);
    if (!state || !target.is_object() || state->dispatching || !state->initialized) return false;
    state->trusted = trusted;
    state->dispatching = true;
    state->target = target;
    state->current_target = target;
    state->phase = 2; // AT_TARGET
    state->path = {target};
    return true;
}

void end_event_dispatch_at_target(const JsValue& event) {
    EventState* state = state_of<EventState>(event);
    if (!state) return;
    state->phase = 0;
    state->current_target = undefined();
    state->dispatching = false;
    state->stop_propagation = false;
    state->stop_immediate = false;
    state->path.clear();
}

bool event_immediate_stopped(const JsValue& event) {
    const EventState* state = state_of<EventState>(event);
    return state && state->stop_immediate;
}

JsValue create_legacy_event(Realm& realm, const std::string& name) {
    static const std::pair<const char*, const char*> kLegacy[] = {
        {"beforeunloadevent", "BeforeUnloadEvent"}, {"compositionevent", "CompositionEvent"},
        {"customevent", "CustomEvent"}, {"devicemotionevent", "DeviceMotionEvent"},
        {"deviceorientationevent", "DeviceOrientationEvent"}, {"event", "Event"}, {"events", "Event"},
        {"focusevent", "FocusEvent"}, {"hashchangeevent", "HashChangeEvent"}, {"htmlevents", "Event"},
        {"keyboardevent", "KeyboardEvent"}, {"messageevent", "MessageEvent"}, {"mouseevent", "MouseEvent"},
        {"mouseevents", "MouseEvent"}, {"storageevent", "StorageEvent"}, {"svgevents", "Event"},
        {"touchevent", "TouchEvent"}, {"uievent", "UIEvent"}, {"uievents", "UIEvent"},
    };
    const std::string wanted = ascii_lower(name);
    for (const auto& entry : kLegacy) {
        if (wanted == entry.first) {
            JsValue event = new_event(realm, entry.second, nullptr);
            state_of<EventState>(event)->initialized = false;
            return event;
        }
    }
    return undefined();
}

bool fire(Realm& realm, const JsValue& target, const std::string& type, bool bubbles, bool cancelable) {
    return dispatch(realm, target, make_event(realm, "Event", type, bubbles, cancelable), true);
}

bool fire(Realm& realm, Node& target, const std::string& type, bool bubbles, bool cancelable) {
    return fire(realm, wrap(realm, target), type, bubbles, cancelable);
}

bool event_default_prevented(const JsValue& event) {
    EventState* state = state_of<EventState>(event);
    return state && state->canceled;
}

bool is_event_target(Realm& realm, const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val) return false;
    JsObject* wanted = realm.proto("EventTarget");
    int guard = 0;
    for (JsObject* at = value.object_val->prototype; at && guard < kMaxPrototypeChain; at = at->prototype, ++guard) {
        if (at == wanted) return true;
    }
    return false;
}

JsValue current_event(Realm& realm) {
    return realm.part<EventsPart>().current_event;
}

// The realm's clock: milliseconds since its time origin, on the grid every
// readable timestamp of the platform is asked to fall on.
//
// DOM's `Event.timeStamp` and hr-time's `performance.now()` are the same
// quantity — a `DOMHighResTimeStamp` relative to the relevant global object's
// time origin — so they read one function here rather than two clocks that
// agree by luck (finding 1549: the interpreter had its own origin, taken when
// the script started, and this part had its own, taken when the first event was
// made, so a constructed event read about `0` while `performance.now()` read
// about `2`, and `Event-timestamp-high-resolution.html` asked for the first to
// lie between two samples of the second).
//
// The grid is the coarsening the platform puts on every timestamp a page can
// read — a time is rounded *down* to a multiple of 5 microseconds, which is what
// keeps a page measuring milliseconds rather than nanoseconds and is what
// `Event-timestamp-safe-resolution.html` measures: it takes the greatest common
// divisor of a thousand deltas between constructed events and asks that it not
// come out under 5. Rounding *down* rather than to the nearest keeps this
// monotonic, which is what makes `before <= event.timeStamp <= after` hold for
// three reads of this one function. The wider grid of a cross-origin-isolated
// cluster is not taken: the engine has no `crossOriginIsolated`, so no agent
// cluster of it is isolated, and that stays a row of the table.
double time_now(Realm& realm) {
    const auto elapsed = EventLoop::default_loop().now() - realm.part<EventsPart>().origin;
    const double ms = std::chrono::duration<double, std::milli>(elapsed).count();
    constexpr double kTicksPerMilli = 200.0; // 200 * 5 us = 1 ms
    return std::floor(ms * kTicksPerMilli) / kTicksPerMilli;
}

JsValue call_reporting(Realm&, const JsValue& fn, const JsValue& this_value, const std::vector<JsValue>& args) {
    JsValue result;
    JsValue thrown;
    JsIntrinsics* raised_in = nullptr;
    const bool ok = js_capture_throw([&] {
        JsScriptScope scope;
        result = js_call(fn, this_value, args);
    }, thrown, &raised_in);
    if (!ok) js_report_uncaught(thrown, raised_in);
    return result;
}

bool report_exception(Realm& realm, const JsValue& thrown) {
    if (!realm.alive || !realm.window.is_object()) return false;
    EventsPart& part = realm.part<EventsPart>();
    if (part.reporting) return false;
    part.reporting = true;
    struct Reset {
        bool& flag;
        ~Reset() { flag = false; }
    } reset{part.reporting};

    std::string message;
    if (thrown.is_object_like()) {
        JsValue text = thrown.get_property("message");
        if (!text.is_undefined() && !text.is_object_like()) message = text.to_string();
    } else {
        message = js_describe_thrown(thrown);
    }
    // An error, or an object with a `message`, gives that message alone; a
    // thrown object with none of its own is given the report's own words
    // instead of the empty string — no page can log a message that is never
    // there (Phase 899, finding 899). `js_describe_uncaught` is what the
    // `Uncaught …` line prints, so the two never disagree.
    if (message.empty()) message = js_describe_uncaught(thrown);
    const std::string source = realm.document ? realm.document->url() : std::string();
    JsValue event = make_event(realm, "ErrorEvent", "error", false, true,
                               {{"message", str(message)}, {"filename", str(source)}, {"lineno", num(0)},
                                {"colno", num(0)}, {"error", thrown}});
    return !dispatch(realm, realm.window, event, true);
}

// ---------------------------------------------------------------------------
// AbortController and AbortSignal
// ---------------------------------------------------------------------------

namespace {

struct AbortSignalState : JsExotic {
    bool aborted{false};
    JsValue reason;
    std::vector<std::function<void()>> algorithms;
    /// DOM §3.3's *source signals*: the signals a composite made by
    /// `AbortSignal.any()` depends on, already flattened to the signals that
    /// can abort on their own. `linked` tells a composite (even one made from
    /// an empty list) from a signal that can abort by itself.
    bool linked{false};
    std::vector<JsValue> sources;
    /// DOM §3.3's *dependent signals*: the composites that abort with this
    /// one, in the order they were made.
    std::vector<JsValue> dependents;
    void trace(Heap& heap) override {
        heap.mark_value(reason);
        for (auto& source : sources) heap.mark_value(source);
        for (auto& dependent : dependents) heap.mark_value(dependent);
    }
};

JsValue new_signal(Realm& realm) {
    return realm.make("AbortSignal", std::make_shared<AbortSignalState>());
}

// `sequence<AbortSignal>`, converted as WebIDL converts it and refused in the
// browser's own sentences (measured on Chromium 158; finding 1681): `undefined`,
// a number, a string, a symbol, `null` and `true` *cannot be converted to a
// sequence*, an object with no callable `Symbol.iterator` *must have a callable
// @@iterator property*, and an entry that is not a signal is *Failed to convert
// value to 'AbortSignal'* — refused as it is read, not after the last one. A
// `Set`, a generator and any other iterable are seqences like an array is.
std::vector<JsValue> convert_abort_signals(const JsValue& list, const std::string& who) {
    if (!list.is_object_like() || list.is_nullish()) {
        js_throw_type_error(who + "The provided value cannot be converted to a sequence.");
    }
    if (!list.get_property(kIteratorKey).is_callable()) {
        js_throw_type_error(who + "The object must have a callable @@iterator property.");
    }
    std::vector<JsValue> signals;
    IterationCursor cursor(list);
    while (!cursor.done()) {
        const JsValue value = cursor.pull();
        if (cursor.done()) break;
        if (!state_of<AbortSignalState>(value)) {
            js_throw_type_error(who + "Failed to convert value to 'AbortSignal'.");
        }
        signals.push_back(value);
    }
    return signals;
}

// DOM §3.3 "signal abort". Two things happen in an order a page can see.
//
// First the whole dependent closure is marked aborted -- the signal, then its
// dependent signals in the order they were made -- because a listener on the
// origin must find every composite it made from that origin already aborted
// (the `Dependent signals are marked aborted before abort events fire` case).
//
// Only then do the signals fire, and the origin fires first: its abort
// algorithms and its `abort` event, then each dependent's. That is the order
// `Abort events for signals fire in the right order` asks for (`01234`), and
// it is why a composite is linked to the signals that abort on their own
// rather than to another composite -- the origin's dependents are all
// siblings, in creation order.
void signal_abort(Realm& realm, const JsValue& signal, const JsValue& reason) {
    AbortSignalState* state = state_of<AbortSignalState>(signal);
    if (!state || state->aborted) return;
    const JsValue aborted_reason = reason.is_undefined()
        ? make_dom_exception(realm, "AbortError", "signal is aborted without reason") : reason;
    std::vector<JsValue> order;
    std::function<void(const JsValue&, const JsValue&)> mark = [&](const JsValue& current, const JsValue& why) {
        AbortSignalState* marking = state_of<AbortSignalState>(current);
        if (!marking || marking->aborted) return;
        marking->aborted = true;
        marking->reason = why;
        order.push_back(current);
        const std::vector<JsValue> dependents = marking->dependents;
        marking->dependents.clear();
        for (const auto& dependent : dependents) mark(dependent, why);
    };
    mark(signal, aborted_reason);
    for (const auto& fired : order) {
        AbortSignalState* firing = state_of<AbortSignalState>(fired);
        if (!firing) continue;
        auto algorithms = std::move(firing->algorithms);
        firing->algorithms.clear();
        for (auto& algorithm : algorithms) algorithm();
        fire(realm, fired, "abort");
    }
}

void setup_abort_signal(Iface& I) {
    I.getter("aborted", [](Realm&) { return boolean(this_state<AbortSignalState>("AbortSignal").aborted); });
    I.getter("reason", [](Realm&) { return this_state<AbortSignalState>("AbortSignal").reason; });
    I.method("throwIfAborted", 0, [](Realm&, Args) {
        AbortSignalState& state = this_state<AbortSignalState>("AbortSignal");
        if (state.aborted) js_throw(state.reason);
        return undefined();
    });
    I.accessor("onabort",
        [](Realm& r) { return get_event_handler(r, JsValue::current_this(), "abort"); },
        [](Realm& r, const JsValue& value) { set_event_handler(r, JsValue::current_this(), "abort", value); });
    I.static_method("abort", 0, [](Realm& r, Args args) {
        JsValue signal = new_signal(r);
        AbortSignalState& state = *state_of<AbortSignalState>(signal);
        state.aborted = true;
        state.reason = js_arg(args, 0).is_undefined()
            ? make_dom_exception(r, "AbortError", "signal is aborted without reason") : args[0];
        return signal;
    });
    I.static_method("timeout", 1, [](Realm& r, Args args) {
        require_args(args, 1, "AbortSignal.timeout");
        JsValue signal = new_signal(r);
        const double delay = to_double(args[0]);
        Realm* realm = &r;
        EventLoop::default_loop().set_timeout([realm, signal]() {
            if (!realm->alive) return;
            // A document the window's tree has let go of runs none of its tasks:
            // a frame removed from the tree keeps its realm standing and alive
            // but detached, and the timer its `AbortSignal.timeout()` was given
            // stops with it, so the signal never aborts (Phase 1688). The whole
            // of a detached document's task queue is this row's next half; this
            // is the one timer the `dom/abort` family asks about.
            if (realm->document && document_is_detached_frame(*realm->document)) return;
            signal_abort(*realm, signal, make_dom_exception(*realm, "TimeoutError", "signal timed out"));
        }, delay > 0 ? static_cast<int>(std::min(delay, 2147483647.0)) : 0);
        return signal;
    });
    I.static_method("any", 1, [](Realm& r, Args args) {
        require_args(args, 1, "AbortSignal.any");
        const std::vector<JsValue> signals =
            convert_abort_signals(args[0], "Failed to execute 'any' on 'AbortSignal': ");
        std::vector<JsValue> source_signals;
        for (const JsValue& signal : signals) {
            AbortSignalState* state = state_of<AbortSignalState>(signal);
            if (!state) js_throw_type_error("Failed to execute 'any' on 'AbortSignal': "
                                            "Failed to convert value to 'AbortSignal'.");
            // An already aborted member makes an already aborted result, with
            // that member's own reason, before anything is linked.
            if (state->aborted) {
                JsValue already = new_signal(r);
                AbortSignalState& made = *state_of<AbortSignalState>(already);
                made.aborted = true;
                made.reason = state->reason;
                return already;
            }
            // DOM §3.3: a member that is itself a composite contributes the
            // signals it depends on, so no composite ever depends on another
            // one. `any(any([a]))` holds `a`.
            if (state->linked) {
                for (const auto& own : state->sources) source_signals.push_back(own);
            } else {
                source_signals.push_back(signal);
            }
        }
        JsValue result = new_signal(r);
        AbortSignalState& made = *state_of<AbortSignalState>(result);
        made.linked = true;
        made.sources = source_signals;
        for (const auto& source : source_signals) {
            if (AbortSignalState* state = state_of<AbortSignalState>(source)) {
                state->dependents.push_back(result);
            }
        }
        return result;
    });
}

JsValue construct_abort_controller(Realm& realm, const InterfaceDef&, Args, const JsValue* derived) {
    JsValue controller = realm.make("AbortController", nullptr, derived);
    set_slot(controller, "signal", new_signal(realm));
    return controller;
}

void setup_abort_controller(Iface& I) {
    I.getter("signal", [](Realm&) {
        const JsValue* signal = slot(JsValue::current_this(), "signal");
        if (!signal) throw_illegal_invocation("AbortController");
        return *signal;
    });
    I.method("abort", 0, [](Realm& r, Args args) {
        const JsValue* signal = slot(JsValue::current_this(), "signal");
        if (!signal) throw_illegal_invocation("AbortController");
        signal_abort(r, *signal, js_arg(args, 0));
        return undefined();
    });
}

} // namespace

bool on_abort(const JsValue& signal, std::function<void()> algorithm, bool& aborted) {
    AbortSignalState* state = state_of<AbortSignalState>(signal);
    if (!state) return false;
    aborted = state->aborted;
    if (!aborted && algorithm) state->algorithms.push_back(std::move(algorithm));
    return true;
}

JsValue new_abort_signal(Realm& realm) { return new_signal(realm); }

void abort_signal(Realm& realm, const JsValue& signal, const JsValue& reason) { signal_abort(realm, signal, reason); }

JsValue abort_signal_reason(const JsValue& signal) {
    const AbortSignalState* state = state_of<AbortSignalState>(signal);
    return state ? state->reason : JsValue::make_undefined();
}

void register_event_interfaces() {
    register_interface({"EventTarget", nullptr, setup_event_target, construct_event_target, 0, nullptr});
    register_interface({"Event", nullptr, setup_event, construct_event, 1, nullptr});
    for (const auto& cls : event_classes()) {
        register_interface({cls.name, cls.parent, setup_event_class, construct_event, 1, nullptr, &cls});
    }
    register_interface({"AbortSignal", "EventTarget", setup_abort_signal, nullptr, 0, nullptr});
    register_interface({"AbortController", nullptr, setup_abort_controller, construct_abort_controller, 0, nullptr});
}

} // namespace dom
} // namespace litebird
