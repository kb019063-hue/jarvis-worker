// The window: the global object as a Window, with location, history,
// navigator, screen and storage; the load events; scripts a script inserts;
// and the handful of interfaces that hang off the window and nothing else.

#include "litebird/css/CssParser.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/js/DomBindings.hpp"

#include <cmath>
#include "litebird/js/ImageBitmap.hpp"
#include "litebird/js/ServiceWorker.hpp"
#include "litebird/render/AnimatedImage.hpp"
#include "litebird/render/Canvas2D.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include "litebird/dom/Selector.hpp"
#include "litebird/html/HtmlParser.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/net/UrlParser.hpp"
#include "litebird/xml/XmlDom.hpp"
#include "litebird/xml/XmlParser.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Storage.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/js/Worker.hpp"

#include <cstdlib>
#include <deque>
#include <optional>
#include <thread>
#include <unordered_set>

namespace litebird {
namespace dom {

namespace {

struct HistoryEntry {
    std::string url;
    JsValue state;
};

struct ChildFrameEntry {
    std::weak_ptr<Element> element;
    std::shared_ptr<JsInterpreter> interpreter;
    uint64_t navigation_generation{0};
    bool delaying_parent_load{false};
    bool exposed{false};
};

struct WindowPart : RealmPart {
    std::vector<HistoryEntry> history;
    std::size_t history_index{0};
    ScriptRunner run_script;
    std::shared_ptr<ScriptModuleGraph> module_graph;
    std::string name;
    bool name_explicitly_set{false};
    /// Elements by id, for `window.someId`: built when first asked after the
    /// tree changed.
    std::unordered_map<std::string, std::weak_ptr<Element>> ids;
    uint64_t ids_version{0};
    bool dcl_fired{false};
    bool load_fired{false};
    bool pending_window_load{false};
    bool detached{false};
    int delaying_load_count{0};
    int frame_depth{0};
    uint64_t parent_realm_id{0};
    std::weak_ptr<Element> frame_element;
    std::function<void()> on_window_load_complete;
    std::unordered_map<const Element*, ChildFrameEntry> child_frames;
    std::vector<std::shared_ptr<JsInterpreter>> detached_frames;
    std::unordered_set<std::string> available_images;
    std::unordered_map<const Element*, uint64_t> delaying_image_loads;
};

static constexpr int kMaxNestedFrameDepth = 16;

// A detached realm the page kept is held on the root realm so its accessors
// keep running (finding 1182). A realm carries a heap and its bindings, so a
// page holds at most this many of them: the oldest beyond the cap is stamped
// `closed` and released, the way `main` released every one of them at once.
static constexpr size_t kMaxDetachedFrames = 32;

void release_oldest_detached_frames(Realm& keeper) {
    auto& held = keeper.part<WindowPart>().detached_frames;
    while (held.size() > kMaxDetachedFrames) {
        std::shared_ptr<JsInterpreter> oldest = std::move(held.front());
        held.erase(held.begin());
        if (!oldest) continue;
        if (oldest->dom_realm().alive) {
            JsValue w = oldest->global_object();
            if (w.is_object() && w.object_val) {
                // `closed` answers through an own accessor the rest of the
                // time; the released window's is a plain, stamped answer, and
                // `operator[]` would write into the accessor's getter slot.
                w.define_property("closed", boolean(true), 0);
            }
        }
        oldest.reset();
    }
}

void finish_window_load_if_ready(Realm& realm);

Realm& root_keeper_realm(Realm& start) {
    Realm* cur = &start;
    for (int hops = 0; hops <= kMaxNestedFrameDepth; ++hops) {
        WindowPart* part = cur->find_part<WindowPart>();
        if (!part || part->parent_realm_id == 0) break;
        Realm* parent = find_realm(part->parent_realm_id);
        if (!parent || !parent->alive || !parent->find_part<WindowPart>()) break;
        cur = parent;
    }
    return *cur;
}

void detach_child_frame_entry(Realm& keeper, ChildFrameEntry& entry) {
    ++entry.navigation_generation;
    if (auto el = entry.element.lock()) {
        if (auto doc = el->content_document()) {
            doc->set_viewport_size(0.0f, 0.0f);
            doc->set_frame_box_missing(true);
            doc->set_parent_document(nullptr);
        }
        el->set_content_document(nullptr);
    }
    if (!entry.interpreter) return;
    Realm& child_realm = entry.interpreter->dom_realm();
    if (child_realm.document) {
        child_realm.document->set_viewport_size(0.0f, 0.0f);
        child_realm.document->set_frame_box_missing(true);
        child_realm.document->set_parent_document(nullptr);
    }
    if (child_realm.alive) {
        if (WindowPart* child_part = child_realm.find_part<WindowPart>()) {
            child_part->detached = true;
            child_part->on_window_load_complete = nullptr;
            auto nested = std::move(child_part->child_frames);
            child_part->child_frames.clear();
            for (auto& [_, sub_entry] : nested) detach_child_frame_entry(keeper, sub_entry);
            if (&keeper != &child_realm) {
                auto& dst = keeper.part<WindowPart>().detached_frames;
                for (auto& held : child_part->detached_frames) {
                    if (held) dst.push_back(std::move(held));
                }
                child_part->detached_frames.clear();
            }
        }
    }
    if (entry.exposed && keeper.alive) {
        keeper.part<WindowPart>().detached_frames.push_back(std::move(entry.interpreter));
    } else {
        entry.interpreter.reset();
    }
    release_oldest_detached_frames(keeper);
}

void detach_all_child_frames(Realm& realm) {
    WindowPart* part = realm.find_part<WindowPart>();
    if (!part || part->child_frames.empty()) return;
    Realm& keeper = root_keeper_realm(realm);
    auto children = std::move(part->child_frames);
    part->child_frames.clear();
    for (auto& [_, entry] : children) detach_child_frame_entry(keeper, entry);
}

} // namespace

// Interpreter registry for top-level form navigation (outside anonymous so it has external linkage)
namespace {
struct InterpreterRegistry {
    std::mutex mutex;
    std::unordered_map<uint64_t, void*> map;
} g_interpreters;
} // namespace

void register_interpreter_for_realm(uint64_t realm_id, void* interp) {
    std::lock_guard<std::mutex> lock(g_interpreters.mutex);
    if (interp) g_interpreters.map[realm_id] = interp;
    else g_interpreters.map.erase(realm_id);
}
void* find_interpreter_for_realm(uint64_t realm_id) {
    std::lock_guard<std::mutex> lock(g_interpreters.mutex);
    auto it = g_interpreters.map.find(realm_id);
    return it == g_interpreters.map.end() ? nullptr : it->second;
}

namespace {
std::size_t count_child_frame_windows(Realm& realm) {
    if (!realm.alive || !realm.document) return 0;
    WindowPart* part = realm.find_part<WindowPart>();
    if (!part || part->detached || part->child_frames.empty()) return 0;
    std::size_t count = 0;
    for_each_descendant(*realm.document, [&](Node& node) {
        if (is_html_element(node, "iframe")) {
            auto& el = static_cast<Element&>(node);
            auto it = part->child_frames.find(&el);
            if (it != part->child_frames.end() && it->second.interpreter &&
                it->second.interpreter->global_object().is_object()) {
                ++count;
            }
        }
        return true;
    });
    return count;
}

std::vector<JsValue> collect_child_frame_windows(Realm& realm) {
    std::vector<JsValue> out;
    if (!realm.alive || !realm.document) return out;
    WindowPart* part = realm.find_part<WindowPart>();
    if (!part || part->detached || part->child_frames.empty()) return out;
    for_each_descendant(*realm.document, [&](Node& node) {
        if (is_html_element(node, "iframe")) {
            auto& el = static_cast<Element&>(node);
            auto it = part->child_frames.find(&el);
            if (it != part->child_frames.end() && it->second.interpreter) {
                const JsValue& w = it->second.interpreter->global_object();
                if (w.is_object()) {
                    it->second.exposed = true;
                    out.push_back(w);
                }
            }
        }
        return true;
    });
    return out;
}

JsValue find_named_child_frame_window(Realm& realm, const std::string& target_name) {
    if (target_name.empty() || !realm.alive || !realm.document) return undefined();
    WindowPart* part = realm.find_part<WindowPart>();
    if (!part || part->detached || part->child_frames.empty()) return undefined();
    JsValue match = undefined();
    for_each_descendant(*realm.document, [&](Node& node) {
        if (!is_html_element(node, "iframe")) return true;
        auto& el = static_cast<Element&>(node);
        auto it = part->child_frames.find(&el);
        if (it == part->child_frames.end() || !it->second.interpreter) return true;
        Realm& child_r = it->second.interpreter->dom_realm();
        const std::string& win_name = child_r.part<WindowPart>().name;
        const std::string* attr_name = el.attribute("name");
        const std::string effective_name = !win_name.empty() ? win_name : (attr_name ? *attr_name : std::string());
        if (effective_name == target_name) {
            it->second.exposed = true;
            match = it->second.interpreter->global_object();
            return false;
        }
        return true;
    });
    return match;
}

bool effective_origin_url(const Document& doc, Url& out) {
    if (doc.has_opaque_origin()) return false;
    const std::string& u = doc.url();
    if ((u == "about:blank" || u == "about:srcdoc" || u.rfind("data:", 0) == 0) &&
        !doc.inherited_origin_url().empty()) {
        return Url::parse(doc.inherited_origin_url(), nullptr, out);
    }
    return Url::parse(u, nullptr, out);
}

std::string effective_origin_string(const Realm& realm) {
    if (!realm.document || realm.document->has_opaque_origin()) return "null";
    Url u;
    return effective_origin_url(*realm.document, u) ? u.origin() : std::string("null");
}

// ---------------------------------------------------------------------------
// The global object as a host object
// ---------------------------------------------------------------------------

JsValue named_constructor(Realm& realm, const std::string& name) {
    const char* iface = name == "Option" ? "HTMLOptionElement" : name == "Image" ? "HTMLImageElement"
                      : name == "Audio" ? "HTMLAudioElement" : nullptr;
    if (!iface) return undefined();
    Realm* r = &realm;
    const std::string which = name;
    JsValue ctor = js_make_native(name.c_str(), 0, [r, which](Args args) -> JsValue {
        if (!r->alive) return undefined();
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Class constructor " + which + " cannot be invoked without 'new'");
        }
        if (which == "Option") return wrap(*r, make_option(*r, args));
        auto element = std::make_shared<Element>(which == "Image" ? "img" : "audio");
        if (r->document) element->set_owner_document(r->document);
        if (which == "Image") {
            if (!js_arg(args, 0).is_undefined()) element->set_attribute("width", std::to_string(to_ulong(args[0])));
            if (!js_arg(args, 1).is_undefined()) element->set_attribute("height", std::to_string(to_ulong(args[1])));
        } else {
            element->set_attribute("preload", "auto");
            if (!js_arg(args, 0).is_undefined()) element->set_attribute("src", to_str(args[0]));
        }
        return wrap(*r, element);
    });
    ctor.define_property("prototype", JsValue::make_object(realm.proto(iface)), 0);
    return ctor;
}

JsValue css_namespace(Realm& realm) {
    JsValue css = JsValue::make_object();
    css.define_property("escape", make_function(realm, "escape", 1, [](Realm&, Args args) {
        require_args(args, 1, "CSS.escape");
        return str(css_escape_identifier(to_str(args[0])));
    }), kMemberFlags);
    css.define_property("supports", make_function(realm, "supports", 1, [](Realm&, Args args) {
        require_args(args, 1, "CSS.supports");
        // CSSOM §3.2: the two-argument form asks whether one declaration is
        // understood, and the one-argument form takes a whole
        // `<supports-condition>`. Both are read by the evaluator `@supports`
        // itself uses -- until Phase 922 this was `args.size() >= 2 &&
        // !value.empty()`, which said yes to every property and value and no
        // to every condition, so a page that features a rule and then writes it
        // took the branch the engine would not apply.
        if (args.size() >= 2) {
            // CSSOM's two-argument form asks about a declaration, and an empty
            // value declares nothing: `CSS.supports('--x', '')` is false in
            // Chromium 158, while `(--x:)` -- the condition form -- is true.
            // The empty string alone declares nothing; a space is a value
            // (`CSS.supports('--x', ' ')` is true in Chromium 158).
            if (to_str(args[1]).empty()) return boolean(false);
            return boolean(CssParser::supports_declaration_text(to_str(args[0]) + ": " + to_str(args[1])));
        }
        // CSS Conditional 3 §3: the one argument is read as a
        // `<supports-condition>`, and when it is not one -- `color: red` is a
        // declaration, not a condition -- as a `<declaration>`. Until Phase
        // 1528 only the first half was read, so the bare form answered false
        // for every declaration a page wrote, while `(color: red)` answered
        // true; the two forms now agree on the declaration they name.
        const std::string text = to_str(args[0]);
        if (CssParser::supports_condition(text)) return boolean(true);
        return boolean(CssParser::supports_declaration_text(text));
    }), kMemberFlags);
    css.define_property("@@\x01toStringTag", str("CSS"), PropertyMap::Configurable);
    return css;
}

struct WindowExotic : JsExotic {
    Realm* realm{nullptr};

    static bool is_cross_origin_safelisted(const std::string& name) {
        return name == "window" || name == "self" || name == "frames" ||
               name == "close" || name == "closed" || name == "focus" || name == "blur" ||
               name == "postMessage" || name == "length" || name == "top" ||
               name == "opener" || name == "parent" || name == "location";
    }

    // Indexed child browsing contexts (`window[0]`, `frames[0]`) come first,
    // then HTML §7.2.3 cross-origin checks, then global variables declared
    // with `var` or `function` or assignment.
    bool get(JsObject*, const std::string& name, JsValue& out) override {
        if (!realm || !realm->alive) return false;
        std::size_t index = 0;
        if (parse_index(name, index)) {
            const auto frames = collect_child_frame_windows(*realm);
            if (index < frames.size()) {
                out = frames[index];
                return true;
            }
        }
        Realm& caller = current_realm();
        if (!same_effective_origin(caller, *realm)) {
            if (!name.empty() && (name[0] == '%' || name[0] == '@')) return false;
            if (name == "then") {
                out = undefined();
                return true;
            }
            if (is_cross_origin_safelisted(name)) return false;
            JsValue child_win = find_named_child_frame_window(*realm, name);
            if (!child_win.is_undefined()) {
                out = child_win;
                return true;
            }
            throw_dom(caller, "SecurityError",
                      "Blocked a frame from accessing property '" + name + "' on a cross-origin Window.");
        }
        auto scope = realm->global_scope.lock();
        if (!scope) return false;
        auto* binding = scope->find_own(name);
        if (!binding || binding->is_lexical) return false;
        out = binding->value;
        return true;
    }
    JsExotic::SetResult set(JsObject*, const std::string& name, const JsValue& value) override {
        if (realm && realm->alive) {
            Realm& caller = current_realm();
            if (!same_effective_origin(caller, *realm)) {
                if (name == "location") return JsExotic::SetResult::NotHandled;
                throw_dom(caller, "SecurityError",
                          "Blocked a frame from setting property '" + name + "' on a cross-origin Window.");
            }
        }
        auto scope = realm ? realm->global_scope.lock() : nullptr;
        if (!scope) return JsExotic::SetResult::NotHandled;
        auto* binding = scope->find_own(name);
        if (!binding || binding->is_lexical) return JsExotic::SetResult::NotHandled;
        if (binding->is_const || binding->is_readonly) return JsExotic::SetResult::Refused;
        binding->value = value;
        return JsExotic::SetResult::Handled;
    }
    // Asked when nothing else has the name: an interface, a named child frame, or an element.
    bool get_last(JsObject* self, const std::string& name, JsValue& out) override {
        if (!realm->alive || name.empty() || name[0] == '%' || name[0] == '@') return false;
        if (const InterfaceDef* def = find_interface_or_alias(name)) {
            out = realm->ctor(def->name);
            remember(self, name, out);
            return true;
        }
        JsValue named = named_constructor(*realm, name);
        if (named.is_undefined() && name == "CSS") named = css_namespace(*realm);
        if (!named.is_undefined()) {
            out = named;
            remember(self, name, out);
            return true;
        }
        JsValue child_win = find_named_child_frame_window(*realm, name);
        if (child_win.is_object()) {
            out = child_win;
            return true;
        }
        if (auto element = element_with_id(name)) {
            out = wrap(*realm, element);
            return true;
        }
        return false;
    }
    bool remove(JsObject*, const std::string& name, bool& result) override {
        if (!realm || !realm->alive) return false;
        Realm& caller = current_realm();
        if (!same_effective_origin(caller, *realm)) {
            throw_dom(caller, "SecurityError",
                      "Blocked a frame from deleting property '" + name + "' on a cross-origin Window.");
        }
        (void)result;
        return false;
    }
    bool has(JsObject*, const std::string& name) override {
        if (!realm->alive || name.empty() || name[0] == '%' || name[0] == '@') return false;
        {
            Realm& caller = current_realm();
            if (!same_effective_origin(caller, *realm)) {
                // HTML §7.2.3.5: what exists is the indices, the cross-origin
                // table names (plus the "then" fallback) and the names of the
                // document-tree child navigables. Nothing else: in particular
                // no ids, no interfaces, no globals of the child.
                std::size_t index = 0;
                if (parse_index(name, index))
                    return index < collect_child_frame_windows(*realm).size();
                if (name == "then") return true;
                if (is_cross_origin_safelisted(name)) return true;
                return find_named_child_frame_window(*realm, name).is_object();
            }
        }
        std::size_t index = 0;
        if (parse_index(name, index)) {
            if (index < collect_child_frame_windows(*realm).size()) return true;
        }
        if (auto scope = realm->global_scope.lock()) {
            auto* binding = scope->find_own(name);
            if (binding && !binding->is_lexical) return true;
        }
        if (find_interface_or_alias(name)) return true;
        if (name == "Option" || name == "Image" || name == "Audio" || name == "CSS") return true;
        if (find_named_child_frame_window(*realm, name).is_object()) return true;
        return element_with_id(name) != nullptr;
    }

    // An interface that has been asked for once is an ordinary property from then on.
    static void remember(JsObject* self, const std::string& name, const JsValue& value) {
        auto& entry = self->properties.entry(name);
        entry.second = value;
        entry.flags = PropertyMap::Hidden;
    }

    std::shared_ptr<Element> element_with_id(const std::string& name) {
        if (!realm->document) return nullptr;
        WindowPart& part = realm->part<WindowPart>();
        if (part.ids_version != Node::tree_version()) {
            part.ids.clear();
            for_each_descendant(*realm->document, [&](Node& node) {
                if (node.is_element()) {
                    auto& element = static_cast<Element&>(node);
                    if (const std::string* id = element.attribute("id")) {
                        if (!id->empty()) part.ids.emplace(*id, shared(element));
                    }
                    // A form, an image, an embed or an object is found by its name too.
                    if (!element.is_foreign()) {
                        const std::string& tag = element.tag_name();
                        if (tag == "form" || tag == "img" || tag == "embed" || tag == "object") {
                            const std::string* name = element.attribute("name");
                            if (name && !name->empty()) part.ids.emplace(*name, shared(element));
                        }
                    }
                }
                return true;
            });
            part.ids_version = Node::tree_version();
        }
        auto found = part.ids.find(name);
        return found == part.ids.end() ? nullptr : found->second.lock();
    }

    void trace(Heap& heap) override {
        if (!realm || !realm->alive) return;
        if (WindowPart* part = realm->find_part<WindowPart>()) {
            for (const auto& [el, _] : part->delaying_image_loads) trace_node(heap, el);
        }
    }
};

// The Location object, as a cross-origin object it sees only what the
// standard exposes of it (HTML §7.2.4: `href` and `replace`). Everything
// else throws, the same SecurityError the Window throws. A same-origin
// caller gets the ordinary object: no hook answers, and the ordinary
// accessors and methods do as they do today.
//
// What crosses the origin boundary is decided here, per HTML §7.2.1.3.4:
// `href` has no getter (reading it throws SecurityError) but is writable
// (a cross-document target is scheduled through the child iframe loader);
// `replace()` is exposed; everything else throws. All of those
// fall through to the child's own bindings when allowed, which is what the
// ordinary accessors and methods are.
// Nothing else can be reached: no attribute, no method, no property the
// child has of its own.
struct LocationExotic : JsExotic {
    Realm* owner{nullptr};

    bool cross_origin() const {
        if (!owner || !owner->alive) return false;
        Realm& caller = current_realm();
        return !same_effective_origin(caller, *owner);
    }
    static bool is_exposed(const std::string& name) {
        return name == "href" || name == "replace" || name == "then";
    }
    bool get(JsObject*, const std::string& name, JsValue& out) override {
        if (!cross_origin()) return false;
        if (name == "then") {
            out = undefined();
            return true;
        }
        if (name == "replace") return false; // the ordinary method answers
        Realm& caller = current_realm();
        if (name == "href") {
            // The cross-origin href entry has no getter (HTML §7.2.1.3.4):
            // reading it is refused. Writing it is not (see `set`).
            throw_dom(caller, "SecurityError",
                      "Blocked a frame from reading 'location.href' on a cross-origin Window.");
        }
        throw_dom(caller, "SecurityError",
                  "Blocked a frame from reading 'location." + name + "' on a cross-origin Window.");
    }
    JsExotic::SetResult set(JsObject*, const std::string& name, const JsValue&) override {
        if (!cross_origin()) return JsExotic::SetResult::NotHandled;
        if (name == "href") return JsExotic::SetResult::NotHandled; // the ordinary href setter navigates the child
        throw_dom(current_realm(), "SecurityError",
                  "Blocked a frame from setting 'location." + name + "' on a cross-origin Window.");
    }
    bool has(JsObject*, const std::string& name) override {
        if (!cross_origin()) return false;
        return is_exposed(name);
    }
    bool remove(JsObject*, const std::string& name, bool& result) override {
        if (!cross_origin()) return false;
        (void)result;
        Realm& caller = current_realm();
        throw_dom(caller, "SecurityError",
                  "Blocked a frame from deleting property '" + name + "' on a cross-origin Location.");
    }
};

Realm& resolve_window_realm(Realm& fallback) {
    const JsValue& self = JsValue::current_this();
    if (self.is_nullish()) return fallback;
    if (auto* wx = state_of<WindowExotic>(self)) {
        if (wx->realm && wx->realm->alive && wx->realm->window.is_object() &&
            self.object_val == wx->realm->window.object_val) {
            return *wx->realm;
        }
    }
    throw_illegal_invocation("Window");
}

void require_window(Realm& realm) {
    (void)resolve_window_realm(realm);
}

// ---------------------------------------------------------------------------
// Location and history
// ---------------------------------------------------------------------------

// The address of the window's document, parsed. False when there is no
// document or its address is not a URL.
bool current_url(Realm& realm, Url& url) {
    return realm.document && Url::parse(realm.document->url(), nullptr, url);
}

// True when the two addresses differ in their fragment: "#a" and "#b", or
// none and "#".
bool fragment_changed(const std::string& old_url, const std::string& new_url) {
    Url before, after;
    if (!Url::parse(old_url, nullptr, before) || !Url::parse(new_url, nullptr, after)) return false;
    return before.has_fragment != after.has_fragment || before.fragment != after.fragment;
}

void fire_history_events(Realm& realm, const JsValue& state, bool state_changed, const std::string& old_url,
                         const std::string& new_url) {
    if (!realm.alive || !realm.window.is_object()) return;
    if (state_changed) {
        dispatch(realm, realm.window, make_event(realm, "PopStateEvent", "popstate", false, false, {{"state", state}}), true);
    }
    if (fragment_changed(old_url, new_url)) {
        dispatch(realm, realm.window,
                 make_event(realm, "HashChangeEvent", "hashchange", false, false,
                            {{"oldURL", str(old_url)}, {"newURL", str(new_url)}}),
                 true);
    }
}

// Moves to another entry of the session history, as a task.
void traverse_history(Realm& realm, long delta) {
    Realm* r = &realm;
    EventLoop::default_loop().post_task([r, delta]() {
        if (!r->alive || !r->document) return;
        WindowPart& part = r->part<WindowPart>();
        const long target = static_cast<long>(part.history_index) + delta;
        if (delta == 0 || target < 0 || target >= static_cast<long>(part.history.size())) return;
        const std::string old_url = r->document->url();
        part.history_index = static_cast<std::size_t>(target);
        const HistoryEntry entry = part.history[part.history_index];
        r->document->set_url(entry.url);
        fire_history_events(*r, entry.state, true, old_url, entry.url);
    });
}

// May a page at `current` say its address is `wanted`? Never another site.
// On the web any path of the same site will do; a file may only change its
// query and fragment, and anything else only its fragment.
bool can_rewrite_url(const Url& current, const Url& wanted) {
    if (!current.same_site_parts(wanted)) return false;
    if (wanted.scheme == "http" || wanted.scheme == "https") return true;
    if (wanted.pathname() != current.pathname()) return false;
    if (wanted.scheme == "file") return true;
    return wanted.has_query == current.has_query && wanted.query == current.query;
}

void set_history_state(Realm& realm, Args args, bool replace, const char* what) {
    require_args(args, 2, what);
    if (!realm.document) return;
    WindowPart& part = realm.part<WindowPart>();
    std::string url = realm.document->url();
    // No address, or an empty one, keeps the page where it is.
    const std::string given = js_arg(args, 2).is_nullish() ? std::string() : to_str(args[2]);
    if (!given.empty()) {
        Url current, wanted;
        const bool known = current_url(realm, current);
        if (!known || !parse_url(realm, *realm.document, given, wanted) || !can_rewrite_url(current, wanted)) {
            throw_dom(realm, "SecurityError", std::string("Failed to execute '") + what + "' on 'History': A history state object with URL '" +
                                              given + "' cannot be created in a document with origin '" +
                                              (known ? current.origin() : std::string("null")) + "' and URL '" + url + "'.");
        }
        url = wanted.href();
    }
    if (part.history.empty()) part.history.push_back({realm.document->url(), null()});
    if (replace) {
        part.history[part.history_index] = {url, args[0]};
    } else {
        part.history.resize(part.history_index + 1);
        part.history.push_back({url, args[0]});
        part.history_index = part.history.size() - 1;
    }
    realm.document->set_url(url);
}

void require_brand(const char* name) {
    const JsValue* brand = slot(JsValue::current_this(), "brand");
    if (!brand || brand->to_string() != name) throw_illegal_invocation(name);
}

JsValue branded(Realm& realm, const char* iface) {
    JsValue object = realm.make(iface);
    set_slot(object, "brand", str(iface));
    return object;
}

void require_history(Realm& r) {
    require_brand("History");
    if (!r.document || !browsing_realm_of(*r.document)) {
        throw_dom(r, "SecurityError", "The associated Document is not fully active.");
    }
}

void setup_history(Iface& I) {
    I.getter("length", [](Realm& r) {
        require_history(r);
        return num(static_cast<double>(std::max<std::size_t>(r.part<WindowPart>().history.size(), 1)));
    });
    I.getter("state", [](Realm& r) {
        require_history(r);
        WindowPart& part = r.part<WindowPart>();
        return part.history.empty() ? null() : part.history[part.history_index].state;
    });
    I.accessor("scrollRestoration",
        [](Realm& r) {
            require_history(r);
            return str("auto");
        },
        [](Realm& r, const JsValue&) { require_history(r); });
    I.method("pushState", 2, [](Realm& r, Args args) {
        require_history(r);
        set_history_state(r, args, false, "pushState");
        return undefined();
    });
    I.method("replaceState", 2, [](Realm& r, Args args) {
        require_history(r);
        set_history_state(r, args, true, "replaceState");
        return undefined();
    });
    I.method("back", 0, [](Realm& r, Args) {
        require_history(r);
        traverse_history(r, -1);
        return undefined();
    });
    I.method("forward", 0, [](Realm& r, Args) {
        require_history(r);
        traverse_history(r, 1);
        return undefined();
    });
    I.method("go", 0, [](Realm& r, Args args) {
        require_history(r);
        traverse_history(r, js_arg(args, 0).is_undefined() ? 0 : to_long(args[0]));
        return undefined();
    });
}

void define_location_part(Iface& I, const char* name, std::string (Url::*get)() const) {
    const std::string which = name;
    I.accessor(name,
        [get](Realm& r) {
            require_brand("Location");
            Url url;
            return str(current_url(r, url) ? (url.*get)() : std::string());
        },
        [which](Realm& r, const JsValue& value) {
            require_brand("Location");
            if (which != "hash") return;        // anything else would load another page
            Url url;
            if (!current_url(r, url)) return;
            // "#" alone is a fragment too, an empty one: the address then
            // ends in "#".
            std::string fragment = to_str(value);
            if (fragment.empty() || fragment[0] != '#') fragment.insert(0, "#");
            url.set_hash(fragment);
            navigate(r, url);
        });
}

void setup_location(Iface& I) {
    I.accessor("href",
        [](Realm& r) {
            require_brand("Location");
            return str(document_url(r));
        },
        [](Realm& r, const JsValue& value) {
            require_brand("Location");
            navigate_to(r, value, false);
        });
    I.getter("origin", [](Realm& r) {
        require_brand("Location");
        Url url;
        return str(current_url(r, url) ? url.origin() : std::string("null"));
    });
    define_location_part(I, "protocol", &Url::protocol);
    define_location_part(I, "host", &Url::host_and_port);
    define_location_part(I, "hostname", &Url::hostname);
    define_location_part(I, "port", &Url::port_text);
    define_location_part(I, "pathname", &Url::pathname);
    define_location_part(I, "search", &Url::search);
    define_location_part(I, "hash", &Url::hash);
    I.method("assign", 1, [](Realm& r, Args args) {
        require_brand("Location");
        require_args(args, 1, "Location.assign");
        navigate_to(r, args[0], false);
        return undefined();
    });
    I.method("replace", 1, [](Realm& r, Args args) {
        require_brand("Location");
        require_args(args, 1, "Location.replace");
        navigate_to(r, args[0], true);
        return undefined();
    });
    I.method("reload", 0, [](Realm&, Args) {
        require_brand("Location");
        return undefined();
    });
    I.method("toString", 0, [](Realm& r, Args) {
        require_brand("Location");
        return str(document_url(r));
    });
}

// ---------------------------------------------------------------------------
// MessageChannel and MessagePort
// ---------------------------------------------------------------------------
//
// A port is an EventTarget with one peer. Its same-agent queue uses the same
// neutral packet form as worker messages, so the recipient observes an
// independent structured clone rather than the sender's object identity. The
// port object itself stays rooted by the task; ports themselves are not yet
// transferred across agents.

// The writer's own refusals — a bad entry in the transfer list, a value the
// clone has no representation for — are the serializer's, and Node v22.22.3
// hands each through bare, with no "Failed to execute 'postMessage' on …"
// in front of it (probed: `port.postMessage(function () {})` answers
// "function(){} could not be cloned.", `postMessage({}, [{}])` "Found invalid
// value in transferList."). The wrap belongs to the DOM's own refusals — a
// bad target origin, a closed port — so finding 691 takes it off the
// serializer's and leaves it there (finding 670 swapped these reasons into
// Node's words, which is what made the wrap the one thing left).
[[noreturn]] void throw_message_data_clone(Realm& realm, const std::string& reason) {
    throw_dom(realm, "DataCloneError", reason);
    std::abort(); // throw_dom always throws; makes the noreturn contract explicit.
}

/// The transfer argument as a sequence (HTML §2.7.5): undefined is an empty
/// list, and a non-iterable value fails as TypeError, the way a Web IDL
/// sequence is read. The entries are validated by the writer, and the
/// sources detach only once the packet is whole.
std::vector<JsValue> message_transfer_list(const JsValue& transfer) {
    if (transfer.is_undefined()) return {};
    return js_iterable_to_vector(transfer);
}

/// Phase 813: a MessagePort's transfer argument that is a primitive (a number,
/// a boolean, a string, a symbol, a BigInt) is not a sequence. Node v22.22.3
/// refuses every one with its own sentence, not with "… is not iterable".
///
/// Phase 822: the rest of Node v22.22.3's rule, measured (the phase's table).
/// undefined and null are no list. An object or a function is asked for
/// `Symbol.iterator` — a getter runs, and what it throws is thrown — and is
/// iterated as before when that is a function. When it is not, the value is
/// not iterable and Node reads its `transfer`: undefined is no list, an object
/// whose `Symbol.iterator` is a function is the list, and anything else is
/// refused with Node's other sentence. An ArrayBuffer is refused that way,
/// because `ArrayBuffer.prototype.transfer` is a function.
///
/// Phase 851: a malformed iterator. Node's loop stops, and takes no list,
/// where the engine's threw a TypeError: the method's result is not an object,
/// `next` is not callable, or a step is not an object. Node then treats the
/// value as one that is not iterable and reads its `transfer` all the same,
/// so an argument whose iterator is malformed and which carries a `transfer`
/// transfers that one; inside a `transfer`, where there is nothing to fall
/// back to, the other sentence is the answer. `Symbol.iterator` is read once,
/// here, and handed to the loop with the value it came from.
std::vector<JsValue> message_port_transfer_list(const JsValue& transfer) {
    if (transfer.is_nullish()) return {};
    if (!transfer.is_object_like()) {
        js_throw_type_error("Optional transferList argument must be an iterable");
    }
    const JsValue method = transfer.get_property(kIteratorKey);
    if (method.is_function()) {
        std::vector<JsValue> entries;
        if (js_transfer_list_of(transfer, method, entries)) return entries;
    }
    const JsValue list = transfer.get_property("transfer");
    if (list.is_undefined()) return {};
    if (!list.is_object_like()) {
        js_throw_type_error("Optional options.transfer argument must be an iterable");
    }
    const JsValue inner = list.get_property(kIteratorKey);
    std::vector<JsValue> entries;
    if (!inner.is_function() || !js_transfer_list_of(list, inner, entries)) {
        js_throw_type_error("Optional options.transfer argument must be an iterable");
    }
    return entries;
}

std::shared_ptr<JsStructuredClone> clone_message_or_throw(Realm& realm, const JsValue& value,
                                                           const std::vector<JsValue>& transfer,
                                                           const JsValue* source_port = nullptr) {
    auto packet = std::make_shared<JsStructuredClone>();
    std::string error;
    if (!js_write_structured_clone(value, transfer, *packet, error, source_port)) {
        throw_message_data_clone(realm, error.empty() ? "The value could not be cloned." : error);
    }
    return packet;
}

struct MessageChannelState : JsExotic {};

std::shared_ptr<MessagePortState> message_port_ptr() {
    const JsValue& self = JsValue::current_this();
    if (self.type != JsType::Object || !self.object_val) throw_illegal_invocation("MessagePort");
    auto state = std::dynamic_pointer_cast<MessagePortState>(self.object_val->exotic);
    if (!state) throw_illegal_invocation("MessagePort");
    return state;
}

MessagePortState& message_port_state() {
    return *message_port_ptr();
}

JsValue construct_message_channel(Realm& realm, const InterfaceDef&, Args, const JsValue* derived) {
    JsValue channel = realm.make("MessageChannel", std::make_shared<MessageChannelState>(), derived);
    auto first = std::make_shared<MessagePortState>();
    auto second = std::make_shared<MessagePortState>();
    first->realm_id = realm.id;
    second->realm_id = realm.id;
    first->agent_loop = &EventLoop::default_loop();
    second->agent_loop = first->agent_loop;
    first->post_to_agent = post_to_current_agent();
    second->post_to_agent = first->post_to_agent;
    first->peer = second;
    second->peer = first;
    JsValue port1 = realm.make("MessagePort", first);
    JsValue port2 = realm.make("MessagePort", second);
    first->object = port1;
    second->object = port2;
    set_slot(channel, "port1", port1);
    set_slot(channel, "port2", port2);
    return channel;
}

void setup_message_channel(Iface& I) {
    I.getter("port1", [](Realm&) {
        (void)this_state<MessageChannelState>("MessageChannel");
        const JsValue* port = slot(JsValue::current_this(), "port1");
        if (!port) throw_illegal_invocation("MessageChannel");
        return *port;
    });
    I.getter("port2", [](Realm&) {
        (void)this_state<MessageChannelState>("MessageChannel");
        const JsValue* port = slot(JsValue::current_this(), "port2");
        if (!port) throw_illegal_invocation("MessageChannel");
        return *port;
    });
}

void setup_message_port(Iface& I) {
    I.method("postMessage", 1, [](Realm& realm, Args args) {
        require_args(args, 1, "MessagePort.postMessage");
        const std::vector<JsValue> transfer = message_port_transfer_list(js_arg(args, 1));
        std::shared_ptr<MessagePortState> source = message_port_ptr();
        // The endpoint this object named has moved into a packet (or never
        // existed): Node v22.22.3 answers a postMessage on it with nothing
        // at all — no throw, no delivery.
        if (!source->object.is_object() ||
            source->object.identity() != JsValue::current_this().identity()) {
            return undefined();
        }
        std::shared_ptr<MessagePortState> peer;
        {
            std::lock_guard<std::mutex> lock(source->pending_mutex);
            if (source->closed) return undefined();
            peer = source->peer.lock();
        }
        if (!peer) return undefined();
        {
            std::lock_guard<std::mutex> lock(peer->pending_mutex);
            if (peer->closed) return undefined();
        }
        auto packet = clone_message_or_throw(realm, args[0], transfer, &JsValue::current_this());
        {
            std::lock_guard<std::mutex> lock(peer->pending_mutex);
            if (peer->closed) return undefined();
            peer->pending.push_back(std::move(packet));
        }
        // addEventListener follows MessagePort's explicit-start path:
        // onmessage assignment starts a port, while listeners need start().
        queue_message_port_delivery(peer);
        return undefined();
    });
    I.method("start", 0, [](Realm&, Args) {
        std::shared_ptr<MessagePortState> state = message_port_ptr();
        if (!state->object.is_object() ||
            state->object.identity() != JsValue::current_this().identity()) {
            return undefined();
        }
        bool started = false;
        {
            std::lock_guard<std::mutex> lock(state->pending_mutex);
            if (!state->closed) {
                state->started = true;
                started = true;
            }
        }
        if (started) queue_message_port_delivery(state);
        return undefined();
    });
    I.method("close", 0, [](Realm&, Args) {
        std::shared_ptr<MessagePortState> state = message_port_ptr();
        // Closing the stale object of a moved endpoint is nothing: the
        // channel now lives at the other end of the packet (Node keeps the
        // round trip alive through it).
        if (!state->object.is_object() ||
            state->object.identity() != JsValue::current_this().identity()) {
            return undefined();
        }
        std::lock_guard<std::mutex> lock(state->pending_mutex);
        state->closed = true;
        state->pending.clear();
        state->peer.reset();
        return undefined();
    });
    I.accessor("onmessage",
        [](Realm& r) {
            (void)message_port_state();
            return get_event_handler(r, JsValue::current_this(), "message");
        },
        [](Realm& r, const JsValue& value) {
            std::shared_ptr<MessagePortState> state = message_port_ptr();
            // The handler is the object's own either way — a moved endpoint's
            // stale handler simply never fires — but only a live endpoint
            // starts.
            if (state->object.is_object() &&
                state->object.identity() == JsValue::current_this().identity()) {
                bool started = false;
                {
                    std::lock_guard<std::mutex> lock(state->pending_mutex);
                    if (!state->closed) {
                        state->started = true;
                        started = true;
                    }
                }
                if (started) queue_message_port_delivery(state);
            }
            set_event_handler(r, JsValue::current_this(), "message", value);
        });
    I.accessor("onmessageerror",
        [](Realm& r) {
            (void)message_port_state();
            return get_event_handler(r, JsValue::current_this(), "messageerror");
        },
        [](Realm& r, const JsValue& value) {
            (void)message_port_state();
            set_event_handler(r, JsValue::current_this(), "messageerror", value);
        });
}

// ---------------------------------------------------------------------------
// Navigator, screen, storage
// ---------------------------------------------------------------------------

// Whether a `sendBeacon()` body is the empty one that HTML says is not worth a
// request ("if blob is non-null and blob's size is 0, then return false"). The
// types are the ones the body-init algorithm of Fetch accepts, and each is measured
// the way that algorithm would: a string by its UTF-8 bytes, a `Blob` by its own
// `size`, a buffer by its byte length, `URLSearchParams` by the query it serialises
// to. Anything else — a `FormData`, a stream, an object fetch will convert — is not
// counted here, and a body this cannot measure is treated as one worth sending.
bool body_is_empty(const JsValue& value) {
    if (value.type == JsType::String) return to_str(value).empty();
    const JsValue size = value.get_property("size");
    if (size.type == JsType::Number) return size.to_number() == 0.0;
    const JsValue bytes = value.get_property("byteLength");
    if (bytes.type == JsType::Number) return bytes.to_number() == 0.0;
    const JsValue text = value.get_property("toString");
    if (text.is_function()) {
        const JsValue serialised = js_call(text, value, {});
        return serialised.type == JsType::String && to_str(serialised).empty();
    }
    return false;
}

void setup_navigator(Iface& I) {
    static const std::pair<const char*, const char*> kStrings[] = {
        {"userAgent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Litebird/1.0"},
        {"appCodeName", "Mozilla"}, {"appName", "Netscape"},
        {"appVersion", "5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Litebird/1.0"},
        {"platform", "Linux x86_64"}, {"product", "Gecko"}, {"productSub", "20030107"},
        {"vendor", "Litebird"}, {"vendorSub", ""}, {"language", "en-US"},
    };
    for (const auto& entry : kStrings) {
        const char* value = entry.second;
        I.getter(entry.first, [value](Realm&) {
            require_brand("Navigator");
            return str(value);
        });
    }
    I.getter("languages", [](Realm&) {
        require_brand("Navigator");
        return cached(JsValue::current_this(), "languages", []() {
            JsValue list = JsValue::make_array({str("en-US"), str("en")});
            list.object_val->frozen = true;
            list.object_val->extensible = false;
            return list;
        });
    });
    I.getter("onLine", [](Realm&) { return boolean(true); });
    I.getter("cookieEnabled", [](Realm&) { return boolean(true); });
    I.getter("webdriver", [](Realm&) { return boolean(false); });
    // `navigator.serviceWorker` (Phase 1516): only in a potentially
    // trustworthy context, as the Secure Contexts attribute says; a
    // worker realm has no document here yet, so none there.
    I.getter("serviceWorker", [](Realm& r) {
        require_brand("Navigator");
        if (!r.document) return JsValue::make_undefined();
        const std::string client_url = r.document->url();
        Url parsed;
        if (!Url::parse(client_url, std::string_view{}, parsed) ||
            !url_is_potentially_trustworthy(parsed))
            return JsValue::make_undefined();
        return cached(JsValue::current_this(), "__serviceWorker", [&]() {
            return make_service_worker_container(
                parsed.href(true),
                [client_url]() {
                    ResourceRequestContext context;
                    context.document_url = client_url;
                    context.base_url = client_url;
                    return context;
                });
        });
    });
    I.getter("maxTouchPoints", [](Realm&) { return num(0); });
    I.getter("hardwareConcurrency", [](Realm&) {
        return num(std::max(1u, std::thread::hardware_concurrency()));
    });
    I.getter("plugins", [](Realm&) { return JsValue::make_array(); });
    I.getter("mimeTypes", [](Realm&) { return JsValue::make_array(); });
    I.method("javaEnabled", 0, [](Realm&, Args) { return boolean(false); });
    // HTML §7.3.5, `navigator.sendBeacon()`. Until now this method answered
    // `false` to everything and read nothing of its arguments: the URL string was
    // never encoding-parsed, so a beacon to `not a url` looked the same as a beacon
    // the browser refused to send (196 rows of `url/failure.html`, listed as
    // `send-beacon-no-url-check`, 225 subtests). What the standard asks for, in
    // order: parse the URL against the document's API base URL and **throw a
    // TypeError** when it does not parse — that is a caller's mistake, not the user
    // agent's refusal, and it comes before any decision about sending; then take
    // `data` as the body (a `USVString` becomes a `text/plain;charset=UTF-8` blob,
    // and a blob of no bytes means there is nothing to send); then run the fetch
    // with method POST, the mode no-cors, keepalive, the document as client, under
    // the document's own `connect-src`, and answer `true` because the request was
    // queued. The promise it returns is nobody's to observe: HTML's beacon fetch has
    // no result a page can see, so it is taken here and dropped, marked handled, so
    // a failed send is not also an unhandled rejection in the console.
    I.method("sendBeacon", 1, [](Realm& r, Args args) {
        require_brand("Navigator");
        const std::string reference = args.empty() ? std::string() : to_str(args[0]);
        // The document's *base URL*, not its address: HTML encoding-parses an API
        // argument against the incumbent settings object's API base URL, and `new URL()`
        // agrees with it. The navigation parser this file uses elsewhere does not — it
        // accepts a relative path where a URL argument must fail (finding 1625).
        Url api_base;
        const std::string api_base_href = r.document && document_base_url(r, *r.document, api_base)
                                             ? api_base.href()
                                             : (r.document ? r.document->url() : std::string());
        Url url;
        const bool parsed = Url::parse(reference, api_base_href, url);
        if (!parsed) {
            js_throw_type_error("Failed to execute 'sendBeacon' on 'Navigator': The URL provided, '" +
                                reference + "', could not be parsed.");
        }
        const JsValue data = js_arg(args, 1);
        if (!data.is_nullish() && body_is_empty(data)) return boolean(false);
        if (!r.document) return boolean(false);

        ResourceRequestContext context;
        context.document_url = r.document->url();
        context.base_url = context.document_url;
        Url base;
        if (document_base_url(r, *r.document, base)) context.base_url = base.href();
        context.document_referrer_policy = r.document->effective_referrer_policy();
        context.referrer_policy = context.document_referrer_policy;
        if (!r.document->csp().empty()) {
            context.csp = std::make_shared<ContentSecurityPolicy>(r.document->csp());
        }
        context.csp_directive = "connect-src";

        JsValue init = JsValue::make_object();
        init.set_property("method", str("POST"));
        init.set_property("mode", str("no-cors"));
        init.set_property("keepalive", boolean(true));
        if (!data.is_nullish()) init.set_property("body", data);
        JsValue queued = FetchAPI::fetch({str(url.href(true)), init}, context);
        if (const auto state = Promise::state_of(queued)) {
            state->handled = true;
            Promise::subscribe(state, [](bool, const JsValue&) {});
        }
        return boolean(true);
    });
}

// hr-time §2, the `Performance` interface: the window's clock, as an object a
// page can hold on to, subscribe to, and read. It was there before this phase and
// it was not — `performance` answered as a plain object the interpreter had built,
// with a `now` of its own and its own idea of when the page started, so
// `performance instanceof EventTarget` was false, `performance.addEventListener`
// threw, `Object.prototype.toString.call(performance)` said `[object Object]`, and
// the interface itself did not exist as a global (`finding 1549`).
//
// What it takes to be the interface is not the two methods. It is that the object
// is one of this interface, of *this* realm, and is an `EventTarget` like the
// standard says, because a page dispatches events at it (`event-global-event-targets.html`)
// and asks whether its `wheel` listeners are passive by default
// (`passive-by-default-non-node.html`) — the two questions a plain object cannot
// answer. `now()` and an event's `timeStamp` are then the same reading of the same
// clock (`dom::time_now`), which is what the spec's one `DOMHighResTimeStamp` type
// has always meant and what the four high-resolution timestamp tests measure by
// putting `performance.now()` on either side of the construction.
// The window's time origin as wall-clock time: the instant its clock was started,
// which is this instant less what that clock has read since. It is worked out once and
// kept in the object, because it is an *origin* — a page that stamps a log line with
// `performance.timeOrigin + performance.now()` and reads it again later must be given
// the same millisecond twice, and reading the clock each time would move it by a few
// microseconds at every grid crossing.
JsValue performance_time_origin(Realm& realm, const JsValue& self) {
    return cached(self, "timeOrigin",
                  [&realm]() { return num(js_current_time_ms() - time_now(realm)); });
}

void setup_performance(Iface& I) {
    I.method("now", 0, [](Realm& r, Args) {
        require_brand("Performance");
        return num(time_now(r));
    });
    I.getter("timeOrigin", [](Realm& r) {
        require_brand("Performance");
        return performance_time_origin(r, JsValue::current_this());
    });
    // The JSON serializer of a `Performance` says what the object knows. The marks and
    // measures of user timing are not here — they are another row of the table — so the
    // one thing there is to say is the time origin, and `JSON.stringify(performance)`
    // reads as it does in a browser that has never been given a mark.
    I.method("toJSON", 0, [](Realm& r, Args) {
        require_brand("Performance");
        JsValue out = JsValue::make_object();
        out.set_property("timeOrigin", performance_time_origin(r, JsValue::current_this()));
        return out;
    });
}

void setup_screen(Iface& I) {
    static const std::pair<const char*, double> kNumbers[] = {
        {"width", 1024}, {"height", 768}, {"availWidth", 1024}, {"availHeight", 768},
        {"availLeft", 0}, {"availTop", 0}, {"colorDepth", 24}, {"pixelDepth", 24},
    };
    for (const auto& entry : kNumbers) {
        const double value = entry.second;
        I.getter(entry.first, [value](Realm&) {
            require_brand("Screen");
            return num(value);
        });
    }
}

struct StorageExotic : JsExotic {
    Storage* storage{nullptr};

    static bool is_internal(const std::string& name) {
        return name.empty() || name[0] == '%' || (name.size() > 1 && name[0] == '@' && name[1] == '@');
    }
    // A stored key is a property unless the interface has a member of that name.
    bool get_last(JsObject*, const std::string& name, JsValue& out) override {
        if (is_internal(name) || !storage->has_item(name)) return false;
        out = str(storage->get_item(name));
        return true;
    }
    bool has(JsObject*, const std::string& name) override {
        return !is_internal(name) && storage->has_item(name);
    }
    JsExotic::SetResult set(JsObject* self, const std::string& name, const JsValue& value) override {
        if (is_internal(name)) return JsExotic::SetResult::NotHandled;
        int guard = 0;
        for (JsObject* proto = self->prototype; proto && guard < kMaxPrototypeChain; proto = proto->prototype, ++guard) {
            if (proto->properties.find(name) != proto->properties.end()) return JsExotic::SetResult::NotHandled;
        }
        storage->set_item(name, to_str(value));
        return JsExotic::SetResult::Handled;
    }
    bool remove(JsObject*, const std::string& name, bool& result) override {
        if (is_internal(name) || !storage->has_item(name)) return false;
        storage->remove_item(name);
        result = true;
        return true;
    }
    void keys(JsObject*, std::vector<std::string>& out) override {
        for (std::size_t i = 0; i < storage->length(); ++i) out.push_back(storage->key(i));
    }
};

Storage& this_storage() {
    return *this_state<StorageExotic>("Storage").storage;
}

void setup_storage(Iface& I) {
    I.getter("length", [](Realm&) { return num(static_cast<double>(this_storage().length())); });
    I.method("key", 1, [](Realm&, Args args) {
        require_args(args, 1, "Storage.key");
        Storage& storage = this_storage();
        const std::size_t index = to_ulong(args[0]);
        return index < storage.length() ? str(storage.key(index)) : null();
    });
    I.method("getItem", 1, [](Realm&, Args args) {
        require_args(args, 1, "Storage.getItem");
        Storage& storage = this_storage();
        const std::string key = to_str(args[0]);
        return storage.has_item(key) ? str(storage.get_item(key)) : null();
    });
    I.method("setItem", 2, [](Realm&, Args args) {
        require_args(args, 2, "Storage.setItem");
        this_storage().set_item(to_str(args[0]), to_str(args[1]));
        return undefined();
    });
    I.method("removeItem", 1, [](Realm&, Args args) {
        require_args(args, 1, "Storage.removeItem");
        this_storage().remove_item(to_str(args[0]));
        return undefined();
    });
    I.method("clear", 0, [](Realm&, Args) {
        this_storage().clear();
        return undefined();
    });
}

JsValue storage_object(Realm& realm, const char* slot_name, Storage& storage) {
    return cached(realm.window, slot_name, [&]() {
        auto exotic = std::make_shared<StorageExotic>();
        exotic->storage = &storage;
        return realm.make("Storage", exotic);
    });
}

// ---------------------------------------------------------------------------
// matchMedia
// ---------------------------------------------------------------------------

struct MediaQueryState : JsExotic {
    std::string media;
    std::weak_ptr<Document> doc;
    uint64_t realm_id{0};
};

void setup_media_query_list(Iface& I) {
    I.getter("media", [](Realm&) { return str(this_state<MediaQueryState>("MediaQueryList").media); });
    I.getter("matches", [](Realm& r) {
        auto& st = this_state<MediaQueryState>("MediaQueryList");
        if (st.realm_id != 0) {
            Realm* owner = find_realm(st.realm_id);
            if (!owner || !owner->alive) return boolean(false);
            if (const WindowPart* wp = owner->find_part<WindowPart>(); wp && wp->detached) {
                return boolean(false);
            }
        }
        auto doc = st.doc.lock();
        if (!doc) doc = r.document;
        if (doc) doc->ensure_parent_layout();
        return boolean(evaluate_media_query(st.media, doc.get()));
    });
    I.accessor("onchange",
        [](Realm& r) { return get_event_handler(r, JsValue::current_this(), "change"); },
        [](Realm& r, const JsValue& value) { set_event_handler(r, JsValue::current_this(), "change", value); });
    // The older names for adding a "change" listener.
    I.method("addListener", 1, [](Realm&, Args args) {
        const JsValue self = JsValue::current_this();
        this_state<MediaQueryState>("MediaQueryList");
        if (!js_arg(args, 0).is_nullish()) js_call(self.get_property("addEventListener"), self, {str("change"), args[0]});
        return undefined();
    });
    I.method("removeListener", 1, [](Realm&, Args args) {
        const JsValue self = JsValue::current_this();
        this_state<MediaQueryState>("MediaQueryList");
        if (!js_arg(args, 0).is_nullish()) js_call(self.get_property("removeEventListener"), self, {str("change"), args[0]});
        return undefined();
    });
}

// ---------------------------------------------------------------------------
// XMLHttpRequest
// ---------------------------------------------------------------------------

// What came back. `ok` false is the standard's "network error": no status,
// no headers, no bytes.
struct RequestResponse {
    bool ok{false};
    int status{0};
    std::string status_text;
    /// Names in lower case.
    std::vector<std::pair<std::string, std::string>> headers;
    /// The address that answered, with its fragment and without.
    std::string url;
    std::string url_without_fragment;
    std::string bytes;
};

struct RequestState : JsExotic {
    int ready_state{0};
    bool send_flag{false};
    bool synchronous{false};
    std::string method;
    Url url;
    std::string response_type;
    double timeout{0};
    bool with_credentials{false};
    std::vector<std::pair<std::string, std::string>> request_headers;
    std::string request_body;
    bool has_override{false};
    MimeType override_type;
    RequestResponse response;
    /// The response as text, once it has been asked for.
    bool has_text{false};
    std::string text;
    /// What `response` and `responseXML` made of the bytes (a document, a
    /// JSON value, a Blob; kept in the object's slot "response"): nothing
    /// yet, something, or nothing and never will.
    enum class Made { NotYet, Yes, Failed } made{Made::NotYet};
    /// open() and abort() end the fetch that is under way. A task that
    /// belongs to an ended one finds another number here and does nothing.
    unsigned generation{0};
};

RequestState& this_request() {
    return this_state<RequestState>("XMLHttpRequest");
}

JsValue construct_request(Realm& realm, const InterfaceDef&, Args, const JsValue* derived) {
    return realm.make("XMLHttpRequest", std::make_shared<RequestState>(), derived);
}

void setup_request_target(Iface& I) {
    for (const char* type : {"loadstart", "progress", "abort", "error", "load", "timeout", "loadend"}) {
        const std::string event_type = type;
        const std::string name = "on" + event_type;
        define_accessor_value(I.proto, name.c_str(),
            make_function(I.realm, name.c_str(), 0, [event_type](Realm& r, Args) -> JsValue {
                return get_event_handler(r, JsValue::current_this(), event_type);
            }),
            make_function(I.realm, name.c_str(), 1, [event_type](Realm& r, Args args) -> JsValue {
                set_event_handler(r, JsValue::current_this(), event_type, js_arg(args, 0));
                return undefined();
            }));
    }
}

void forget_response(const JsValue& self, RequestState& state) {
    state.response = RequestResponse{};
    state.has_text = false;
    state.text.clear();
    state.made = RequestState::Made::NotYet;
    clear_slot(self, "response");
}

// A progress event of XMLHttpRequest. No response here has a Content-Length
// to compare with, so the total is never known.
void fire_progress(Realm& r, const JsValue& self, const char* type, std::size_t loaded) {
    dispatch(r, self,
             make_event(r, "ProgressEvent", type, false, false,
                        {{"lengthComputable", boolean(false)}, {"loaded", num(static_cast<double>(loaded))}, {"total", num(0)}}),
             true);
}

bool is_cors_safelisted_response_header(std::string_view lower_name) {
    return lower_name == "cache-control" || lower_name == "content-language" ||
           lower_name == "content-length" || lower_name == "content-type" ||
           lower_name == "expires" || lower_name == "last-modified" || lower_name == "pragma";
}

bool header_exposed_by_cors(
    std::string_view lower_name,
    const std::unordered_map<std::string, std::string>& resp_headers,
    bool with_credentials
) {
    if (is_cors_safelisted_response_header(lower_name)) return true;
    auto it = resp_headers.find("access-control-expose-headers");
    if (it == resp_headers.end()) return false;
    std::string_view list = it->second;
    std::size_t pos = 0;
    while (pos < list.size()) {
        auto comma = list.find(',', pos);
        std::string_view item = (comma == std::string_view::npos) ? list.substr(pos) : list.substr(pos, comma - pos);
        const std::string token = ascii_lower(strip_ascii_space(std::string(item)));
        if (!with_credentials && token == "*") return true;
        if (token == lower_name) return true;
        if (comma == std::string_view::npos) break;
        pos = comma + 1;
    }
    return false;
}

namespace {

void dispatch_csp_violations(Realm& r, const std::vector<CspViolation>& violations) {
    if (violations.empty() || !r.document) return;
    JsValue doc_target = wrap(r, r.document);
    if (!doc_target.is_object()) return;
    for (const auto& v : violations) {
        JsValue ev = make_event(r, "Event", "securitypolicyviolation",
                                /*bubbles=*/true, /*cancelable=*/false, {});
        ev.define_property("documentURI", str(v.document_uri), PropertyMap::Enumerable);
        ev.define_property("blockedURI", str(v.blocked_uri), PropertyMap::Enumerable);
        ev.define_property("violatedDirective", str(v.violated_directive), PropertyMap::Enumerable);
        ev.define_property("effectiveDirective", str(v.effective_directive), PropertyMap::Enumerable);
        ev.define_property("originalPolicy", str(v.original_policy), PropertyMap::Enumerable);
        ev.define_property("disposition", str(v.disposition), PropertyMap::Enumerable);
        dispatch(r, doc_target, ev, /*trusted=*/true);
    }
}

}  // namespace

// Performs an XMLHttpRequest load: `data:` URLs directly, and `http:` /
// `https:` URLs through `ResourceLoader::load_for_page` with `RequestMode::Cors`
// and `allow_local_files = false` (so XMLHttpRequest never reads local files).
void perform(Realm& r, const RequestState& state, RequestResponse& out) {
    out = RequestResponse{};
    if (r.document && !r.document->csp().empty()) {
        std::vector<CspViolation> violations;
        const bool allowed =
            r.document->csp().allows_url("connect-src", state.url.href(true), r.document->url(), {}, &violations);
        dispatch_csp_violations(r, violations);
        if (!allowed) return;
    }
    if (state.url.protocol() == "data:") {
        MimeType type;
        std::string body;
        const std::string address = state.url.href(true);
        if (!process_data_url(address, type, body)) return;
        out.ok = true;
        out.status = 200;
        out.status_text = "OK";
        out.headers.emplace_back("content-type", type.serialize());
        out.url = state.url.href();
        out.url_without_fragment = address;
        out.bytes = std::move(body);
        return;
    }

    if (state.url.protocol() != "http:" && state.url.protocol() != "https:") {
        return;
    }

    ResourceRequestContext context;
    context.document_url = r.document ? r.document->url() : "about:blank";
    context.base_url = context.document_url;
    if (r.document) {
        Url base;
        if (document_base_url(r, *r.document, base)) {
            context.base_url = base.href();
        }
    }
    context.mode = RequestMode::Cors;
    context.include_credentials = state.with_credentials;
    context.allow_local_files = false;
    // XMLHttpRequest's referrer is the document, under the document's own
    // policy — the response header, else the meta of the parse (Phase 896):
    // an XHR has no referrerPolicy of its own, so its request's policy is
    // the policy container's.
    context.send_referrer = true;
    context.referrer_url = context.document_url;
    context.referrer_policy = r.document ? r.document->effective_referrer_policy() : "";

    std::unordered_map<std::string, std::string> combined_headers;
    for (const auto& [name, val] : state.request_headers) {
        const std::string lower = ascii_lower(name);
        if (lower == "host" || lower == "connection" || lower == "transfer-encoding" || lower == "content-length") {
            continue;
        }
        auto existing = combined_headers.find(name);
        if (existing != combined_headers.end()) {
            existing->second += ", " + val;
        } else {
            combined_headers[name] = val;
        }
    }

    const std::string upper_method = ascii_upper(state.method);
    const std::string body = (upper_method == "GET" || upper_method == "HEAD") ? std::string() : state.request_body;
    ResourceResponse net = ResourceLoader::load_for_page(
        state.url.href(true), context, state.method, combined_headers, body
    );
    if (!net.network_ok) return;

    out.ok = true;
    out.status = net.status_code;
    out.status_text = net.status_text;
    for (const auto& [hname, hval] : net.header_list) {
        if (hname == "set-cookie" || hname == "set-cookie2") continue;
        if (net.cross_origin && !header_exposed_by_cors(hname, net.headers, state.with_credentials)) {
            continue;
        }
        out.headers.emplace_back(hname, hval);
    }
    out.url_without_fragment = net.url.empty() ? state.url.href(true) : net.url;
    out.url = out.url_without_fragment;
    if (!state.url.hash().empty() && out.url_without_fragment == state.url.href(true)) {
        out.url += state.url.hash();
    }
    out.bytes = std::move(net.body);
}

// "Get a response MIME type": what Content-Type says, and text/xml when it
// says nothing that can be read.
MimeType response_mime(const RequestState& state) {
    MimeType type;
    for (const auto& [name, value] : state.response.headers) {
        if (name == "content-type" && MimeType::parse(value, type)) return type;
    }
    type.type = "text";
    type.subtype = "xml";
    return type;
}

MimeType final_mime(const RequestState& state) {
    return state.has_override ? state.override_type : response_mime(state);
}

// "Get a final encoding": the charset of the response's type, or of the type
// the script put in its place, as the name of an encoding. Empty when there
// is none, and when it names no encoding this build reads.
std::string final_charset(const RequestState& state) {
    std::string label;
    // The type is kept in a name: parameter() gives a pointer into it.
    const MimeType response = response_mime(state);
    if (const std::string* charset = response.parameter("charset")) label = *charset;
    if (state.has_override) {
        if (const std::string* charset = state.override_type.parameter("charset")) label = *charset;
    }
    return encoding_name_for_label(label);
}

// "Get a text response".
const std::string& text_response(RequestState& state) {
    if (state.has_text) return state.text;
    std::string charset = final_charset(state);
    if (state.response_type.empty() && charset.empty()) {
        const MimeType fm = final_mime(state);
        if (fm.is_html()) {
            charset = HtmlParser::prescan_meta_charset(state.response.bytes);
        } else if (fm.is_xml()) {
            // An XML document says what it is encoded in, and responseText
            // listens to it (responseType "text" does not). When what it says
            // cannot be followed, the text is read as UTF-8.
            std::string encoding;
            xml::XmlError error;
            if (xml::xml_encoding(state.response.bytes, encoding, error)) charset = encoding;
        }
    }
    // Whatever the encoding, bytes that are no text in it become U+FFFD.
    state.text = decode_text(state.response.bytes, charset);
    state.has_text = true;
    return state.text;
}

// "Set a document response". Null for a type that is neither HTML nor XML,
// for HTML when the script did not ask for a document, and for XML that is
// not well formed: there is no `parsererror` document here, unlike DOMParser.
JsValue document_response(Realm& r, const RequestState& state) {
    const MimeType type = final_mime(state);
    const bool html = type.is_html();
    if (!html && !type.is_xml()) return null();
    if (html && state.response_type.empty()) return null();
    const std::string charset = final_charset(state);
    std::shared_ptr<Document> document;
    if (html) {
        // Scripts in a document made this way never run.
        std::string resolved_cs;
        bool encoding_certain = false;
        document = HtmlParser::parse_document_bytes(state.response.bytes, charset, "UTF-8", false, &resolved_cs,
                                                    &encoding_certain);
        document->set_character_set(resolved_cs);
        document->set_encoding_confidence_certain(encoding_certain);
        for (const auto& child : document->children()) child->set_owner_document(document);
    } else {
        std::string utf8, encoding;
        xml::XmlError error;
        if (!xml::decode_xml(state.response.bytes, utf8, encoding, error, charset)) return null();
        document = std::make_shared<Document>();
        document->set_content_type(type.essence());
        document->set_character_set(encoding);
        if (!xml::parse_xml_document(document, utf8, error)) return null();
    }
    document->set_url(state.response.url);
    document->set_ready_state("complete");
    return wrap(r, document);
}

// "Parse JSON from bytes": the bytes are UTF-8 whatever the type says.
JsValue json_response(Realm& r, const RequestState& state) {
    const JsValue json = r.window.is_object() ? r.window.get_property("JSON") : undefined();
    const JsValue parse = json.is_object() ? json.get_property("parse") : undefined();
    if (!parse.is_callable()) return null();
    JsValue value = null(), thrown;
    const std::string text = utf8_decode(state.response.bytes);
    if (!js_capture_throw([&]() { value = js_call(parse, json, {str(text)}); }, thrown)) return null();
    return value;
}

// What `response` is for the types that are objects, and `responseXML`:
// made the first time it is asked for, and the same object after that.
JsValue response_object(Realm& r, const JsValue& self, RequestState& state) {
    if (state.made == RequestState::Made::Failed || !state.response.ok) return null();
    if (state.made == RequestState::Made::Yes) {
        const JsValue* kept = slot(self, "response");
        return kept ? *kept : null();
    }
    const std::string& type = state.response_type;
    JsValue made = null();
    if (type.empty() || type == "document") {
        made = document_response(r, state);
    } else if (type == "json") {
        // Text that is not JSON is null, and is read again the next time.
        made = json_response(r, state);
        if (made.type == JsType::Null) return made;
    } else if (type == "blob") {
        made = make_blob(r, state.response.bytes, final_mime(state).serialize());
    } else if (type == "arraybuffer") {
        const JsValue view = typed_array_from_bytes(state.response.bytes);
        made = view.get_property("buffer");
    }
    if (made.type == JsType::Null) {
        state.made = RequestState::Made::Failed;
        return made;
    }
    set_slot(self, "response", made);
    state.made = RequestState::Made::Yes;
    return made;
}

// The response arrives: all of it in one task, since nothing here comes in
// pieces. While it is arriving, a listener may abort the request or open
// another, and what was to follow is then not fired. Once it has arrived the
// last three events are fired whatever their listeners do, as the standard
// has it ("handle response end-of-body" checks nothing between them).
void deliver(Realm& r, const JsValue& self, unsigned generation) {
    RequestState* state = state_of<RequestState>(self);
    if (!r.alive || !state || state->generation != generation || !state->send_flag) return;
    // A request that was in flight when its frame left the tree answers
    // nothing: Chromium 158 fires no `load`, no `error` and no
    // `readystatechange` for it, and its `readyState` stays where it was --
    // measured at OPENED -- because the document that would have advanced it
    // is gone. Nothing is delivered here either, and the state is left as the
    // browser leaves it (Phase 1781).
    if (r.document && document_is_detached_frame(*r.document)) return;
    const auto current = [&]() { return state->generation == generation; };
    RequestResponse response;
    perform(r, *state, response);
    if (!response.ok) {
        state->ready_state = 4;
        state->send_flag = false;
        fire(r, self, "readystatechange");
        fire_progress(r, self, "error", 0);
        fire_progress(r, self, "loadend", 0);
        return;
    }
    state->response = std::move(response);
    const std::size_t length = state->response.bytes.size();
    state->ready_state = 2;
    fire(r, self, "readystatechange");
    if (!current()) return;
    if (length != 0) {
        state->ready_state = 3;
        fire(r, self, "readystatechange");
        if (!current()) return;
    }
    fire_progress(r, self, "progress", length);
    if (!current()) return;
    state->ready_state = 4;
    state->send_flag = false;
    fire(r, self, "readystatechange");
    fire_progress(r, self, "load", length);
    fire_progress(r, self, "loadend", length);
}

void setup_request(Iface& I) {
    static const std::pair<const char*, int> kStates[] = {
        {"UNSENT", 0}, {"OPENED", 1}, {"HEADERS_RECEIVED", 2}, {"LOADING", 3}, {"DONE", 4},
    };
    for (const auto& entry : kStates) I.constant(entry.first, entry.second);
    I.getter("readyState", [](Realm&) { return num(this_request().ready_state); });
    I.getter("status", [](Realm&) { return num(this_request().response.status); });
    I.getter("statusText", [](Realm&) { return str(this_request().response.status_text); });
    I.getter("responseText", [](Realm& r) {
        RequestState& state = this_request();
        if (!state.response_type.empty() && state.response_type != "text") {
            throw_dom(r, "InvalidStateError",
                      "The value is only accessible if the object's 'responseType' is '' or 'text' (was '" + state.response_type + "').");
        }
        if (state.ready_state != 3 && state.ready_state != 4) return str("");
        return str(text_response(state));
    });
    I.getter("response", [](Realm& r) {
        const JsValue self = JsValue::current_this();
        RequestState& state = this_request();
        if (state.response_type.empty() || state.response_type == "text") {
            return state.ready_state == 3 || state.ready_state == 4 ? str(text_response(state)) : str("");
        }
        if (state.ready_state != 4) return null();
        return response_object(r, self, state);
    });
    I.getter("responseURL", [](Realm&) { return str(this_request().response.url_without_fragment); });
    I.getter("responseXML", [](Realm& r) {
        const JsValue self = JsValue::current_this();
        RequestState& state = this_request();
        if (!state.response_type.empty() && state.response_type != "document") {
            throw_dom(r, "InvalidStateError",
                      "The value is only accessible if the object's 'responseType' is '' or 'document' (was '" + state.response_type + "').");
        }
        if (state.ready_state != 4) return null();
        return response_object(r, self, state);
    });
    I.accessor("responseType",
        [](Realm&) { return str(this_request().response_type); },
        [](Realm& r, const JsValue& value) {
            RequestState& state = this_request();
            const std::string type = to_str(value);
            bool known = false;
            for (const char* candidate : {"", "arraybuffer", "blob", "document", "json", "text"}) known = known || type == candidate;
            if (!known) return;                 // an enumeration: any other word is not assigned
            if (state.ready_state == 3 || state.ready_state == 4) {
                throw_dom(r, "InvalidStateError", "The response type cannot be set if the object's state is LOADING or DONE.");
            }
            if (state.synchronous) {
                throw_dom(r, "InvalidAccessError", "The response type cannot be changed for synchronous requests made from a document.");
            }
            state.response_type = type;
        });
    I.accessor("timeout",
        [](Realm&) { return num(this_request().timeout); },
        [](Realm& r, const JsValue& value) {
            RequestState& state = this_request();
            if (state.synchronous) {
                throw_dom(r, "InvalidAccessError", "Timeouts cannot be set for synchronous requests made from a document.");
            }
            double number = to_double(value);
            if (!std::isfinite(number)) number = 0;
            number = std::fmod(std::trunc(number), 4294967296.0);
            state.timeout = number < 0 ? number + 4294967296.0 : number;
        });
    I.accessor("withCredentials",
        [](Realm&) { return boolean(this_request().with_credentials); },
        [](Realm& r, const JsValue& value) {
            RequestState& state = this_request();
            if ((state.ready_state != 0 && state.ready_state != 1) || state.send_flag) {
                throw_dom(r, "InvalidStateError", "The value may only be set if the object's state is UNSENT or OPENED.");
            }
            state.with_credentials = to_bool(value);
        });
    I.getter("upload", [](Realm& r) {
        this_request();
        return cached(JsValue::current_this(), "upload", [&]() { return r.make("XMLHttpRequestUpload"); });
    });
    I.accessor("onreadystatechange",
        [](Realm& r) { return get_event_handler(r, JsValue::current_this(), "readystatechange"); },
        [](Realm& r, const JsValue& value) { set_event_handler(r, JsValue::current_this(), "readystatechange", value); });
    I.method("open", 2, [](Realm& r, Args args) {
        require_args(args, 2, "XMLHttpRequest.open");
        const JsValue self = JsValue::current_this();
        RequestState& state = this_request();
        std::string method = to_str(args[0]);
        if (!is_http_token(method)) throw_dom(r, "SyntaxError", "'" + method + "' is not a valid HTTP method.");
        const std::string upper = ascii_upper(method);
        if (upper == "CONNECT" || upper == "TRACE" || upper == "TRACK") {
            throw_dom(r, "SecurityError", "'" + method + "' HTTP method is unsupported.");
        }
        for (const char* known : {"DELETE", "GET", "HEAD", "OPTIONS", "POST", "PUT"}) {
            if (upper == known) method = upper;
        }
        const std::string reference = to_str(args[1]);
        Url url;
        const bool parsed = r.document ? parse_url(r, *r.document, reference, url)
                                       : Url::parse(reference, static_cast<const Url*>(nullptr), url);
        if (!parsed) throw_dom(r, "SyntaxError", "Invalid URL: " + reference);
        const bool synchronous = args.size() >= 3 && !to_bool(args[2]);
        if (synchronous && (state.timeout != 0 || !state.response_type.empty())) {
            throw_dom(r, "InvalidAccessError",
                      "Synchronous requests from a document must not set a response type or a timeout.");
        }
        ++state.generation;
        state.send_flag = false;
        state.method = method;
        state.url = url;
        state.synchronous = synchronous;
        state.request_headers.clear();
        state.request_body.clear();
        forget_response(self, state);
        if (state.ready_state != 1) {
            state.ready_state = 1;
            fire(r, self, "readystatechange");
        }
        return undefined();
    });
    I.method("setRequestHeader", 2, [](Realm& r, Args args) {
        require_args(args, 2, "XMLHttpRequest.setRequestHeader");
        RequestState& state = this_request();
        if (state.ready_state != 1 || state.send_flag) throw_dom(r, "InvalidStateError", "The object's state must be OPENED.");
        const std::string name = to_str(args[0]);
        std::string value = to_str(args[1]);
        const auto is_blank = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; };
        while (!value.empty() && is_blank(value.back())) value.pop_back();
        std::size_t start = 0;
        while (start < value.size() && is_blank(value[start])) ++start;
        value.erase(0, start);
        if (!is_http_token(name)) throw_dom(r, "SyntaxError", "'" + name + "' is not a valid HTTP header field name.");
        if (value.find_first_of(std::string("\0\n\r", 3)) != std::string::npos) {
            throw_dom(r, "SyntaxError", "The value given is not a valid HTTP header field value.");
        }
        state.request_headers.emplace_back(name, std::move(value));
        return undefined();
    });
    I.method("send", 0, [](Realm& r, Args args) {
        const JsValue self = JsValue::current_this();
        RequestState& state = this_request();
        if (state.ready_state != 1 || state.send_flag) throw_dom(r, "InvalidStateError", "The object's state must be OPENED.");
        // A document the window's tree has let go of sends nothing. Chromium
        // 158 answers `send()` with a NetworkError that names the URL and says
        // the document is already detached -- which is true of this engine
        // too, its realm being retained and its document detached -- and the
        // words here are the browser's, reason and all (Phase 1781).
        if (r.document && document_is_detached_frame(*r.document)) {
            // Chromium 158 leaves the object DONE after this throw; measured,
            // and the state is set before the throw so the caller sees it.
            state.ready_state = 4;
            state.send_flag = false;
            throw_dom(r, "NetworkError",
                      "Failed to execute 'send' on 'XMLHttpRequest': Failed to load '" +
                          state.url.href() + "': Document is already detached.");
        }
        const std::string upper_method = ascii_upper(state.method);
        if (!args.empty() && !args[0].is_nullish() && upper_method != "GET" && upper_method != "HEAD") {
            std::string form_bytes;
            std::string form_mime;
            const bool is_form = dom::is_form_data(args[0]) &&
                                 dom::form_data_body_init(args[0], form_bytes, form_mime);
            state.request_body = is_form ? std::move(form_bytes) : to_str(args[0]);
            bool has_ct = false;
            for (const auto& [hn, _] : state.request_headers) {
                if (ascii_lower(hn) == "content-type") {
                    has_ct = true;
                    break;
                }
            }
            if (!has_ct) {
                state.request_headers.emplace_back("Content-Type",
                                                   is_form ? form_mime : "text/plain;charset=UTF-8");
            }
        } else {
            state.request_body.clear();
        }
        state.send_flag = true;
        const unsigned generation = state.generation;
        if (state.synchronous) {
            RequestResponse response;
            perform(r, state, response);
            state.ready_state = 4;
            state.send_flag = false;
            if (!response.ok) {
                throw_dom(r, "NetworkError", "Failed to execute 'send' on 'XMLHttpRequest': Failed to load '" + state.url.href() + "'.");
            }
            state.response = std::move(response);
            const std::size_t length = state.response.bytes.size();
            fire(r, self, "readystatechange");
            fire_progress(r, self, "load", length);
            fire_progress(r, self, "loadend", length);
            return undefined();
        }
        fire_progress(r, self, "loadstart", 0);
        // A listener may have aborted the request or opened another.
        if (state.generation != generation || state.ready_state != 1 || !state.send_flag) return undefined();
        Realm* realm = &r;
        EventLoop::default_loop().post_task([realm, self, generation]() { deliver(*realm, self, generation); });
        return undefined();
    });
    I.method("abort", 0, [](Realm& r, Args) {
        const JsValue self = JsValue::current_this();
        RequestState& state = this_request();
        ++state.generation;
        if ((state.ready_state == 1 && state.send_flag) || state.ready_state == 2 || state.ready_state == 3) {
            state.ready_state = 4;
            state.send_flag = false;
            forget_response(self, state);
            fire(r, self, "readystatechange");
            fire_progress(r, self, "abort", 0);
            fire_progress(r, self, "loadend", 0);
        }
        // A request that is done goes back to the start, and says so to nobody.
        if (state.ready_state == 4) {
            state.ready_state = 0;
            forget_response(self, state);
        }
        return undefined();
    });
    I.method("getResponseHeader", 1, [](Realm&, Args args) {
        require_args(args, 1, "XMLHttpRequest.getResponseHeader");
        const RequestState& state = this_request();
        const std::string name = ascii_lower(to_str(args[0]));
        std::string value;
        bool found = false;
        for (const auto& header : state.response.headers) {
            if (header.first != name) continue;
            if (found) value += ", ";
            value += header.second;
            found = true;
        }
        return found ? str(value) : null();
    });
    I.method("getAllResponseHeaders", 0, [](Realm&, Args) {
        const RequestState& state = this_request();
        auto headers = state.response.headers;
        std::stable_sort(headers.begin(), headers.end(),
                         [](const auto& a, const auto& b) { return ascii_upper(a.first) < ascii_upper(b.first); });
        std::string out;
        for (const auto& [name, value] : headers) out += name + ": " + value + "\r\n";
        return str(out);
    });
    I.method("overrideMimeType", 1, [](Realm& r, Args args) {
        require_args(args, 1, "XMLHttpRequest.overrideMimeType");
        RequestState& state = this_request();
        if (state.ready_state == 3 || state.ready_state == 4) {
            throw_dom(r, "InvalidStateError", "The MIME type cannot be overridden when the object's state is LOADING or DONE.");
        }
        state.has_override = true;
        if (!MimeType::parse(to_str(args[0]), state.override_type)) {
            state.override_type = MimeType{};
            state.override_type.type = "application";
            state.override_type.subtype = "octet-stream";
        }
        return undefined();
    });
}

// ---------------------------------------------------------------------------
// Window
// ---------------------------------------------------------------------------

const char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void setup_window(Iface& I) {
    for (const char* name : {"window", "self", "frames", "globalThis"}) {
        I.getter(name, [](Realm& r) {
            Realm& wr = resolve_window_realm(r);
            return wr.window;
        });
    }
    I.getter("parent", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        WindowPart& part = wr.part<WindowPart>();
        if (part.detached) return null();
        if (part.parent_realm_id != 0) {
            Realm* parent = find_realm(part.parent_realm_id);
            auto fe = part.frame_element.lock();
            if (!parent || !parent->alive || !fe || !fe->is_connected()) return null();
            return parent->window;
        }
        return wr.window;
    });
    I.getter("top", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        Realm* cur = &wr;
        for (int hops = 0; hops <= kMaxNestedFrameDepth; ++hops) {
            WindowPart& part = cur->part<WindowPart>();
            if (part.detached) return null();
            if (part.parent_realm_id == 0) return cur->window;
            Realm* parent = find_realm(part.parent_realm_id);
            auto fe = part.frame_element.lock();
            if (!parent || !parent->alive || !fe || !fe->is_connected()) return null();
            cur = parent;
        }
        return cur->window;
    });
    I.getter("document", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        Realm& caller = caller_realm_or(r);
        if (!same_effective_origin(caller, wr)) {
            throw_dom(caller, "SecurityError", "Blocked a frame from accessing a cross-origin frame's document.");
        }
        return wrap(wr, wr.document);
    });
    I.accessor("location",
        [](Realm& r) {
            Realm& wr = resolve_window_realm(r);
            return cached(wr.window, "location", [&]() {
                JsValue object = branded(wr, "Location");
                auto state = std::make_shared<LocationExotic>();
                state->owner = &wr;
                object.object_val->exotic = std::move(state);
                return object;
            });
        },
        [](Realm& r, const JsValue& value) {
            Realm& wr = resolve_window_realm(r);
            navigate_to(wr, value);
        });
    I.getter("history", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return cached(wr.window, "history", [&]() { return branded(wr, "History"); });
    });
    I.getter("navigator", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return cached(wr.window, "navigator", [&]() { return branded(wr, "Navigator"); });
    });
    I.alias("clientInformation", "navigator");
    I.getter("screen", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return cached(wr.window, "screen", [&]() { return branded(wr, "Screen"); });
    });
    // The window's `performance` attribute. The interface's one instance is the
    // window's own, made once and kept in the window's slot, so a page that asks twice
    // gets one object and an iframe's `performance` is not its parent's.
    I.getter("performance", [](Realm& r) {
        return performance_object(resolve_window_realm(r));
    });
    I.getter("customElements", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return custom_elements_object(wr);
    });
    I.getter("localStorage", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        if (wr.document && wr.document->has_opaque_origin()) {
            throw_dom(wr, "SecurityError", "Failed to read the 'localStorage' property from 'Window': The document is sandboxed and lacks the 'allow-same-origin' flag.");
        }
        return storage_object(wr, "localStorage", Storage::local_storage());
    });
    I.getter("sessionStorage", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        if (wr.document && wr.document->has_opaque_origin()) {
            throw_dom(wr, "SecurityError", "Failed to read the 'sessionStorage' property from 'Window': The document is sandboxed and lacks the 'allow-same-origin' flag.");
        }
        return storage_object(wr, "sessionStorage", Storage::session_storage());
    });
    I.accessor("name",
        [](Realm& r) {
            Realm& wr = resolve_window_realm(r);
            return str(wr.part<WindowPart>().name);
        },
        [](Realm& r, const JsValue& value) {
            Realm& wr = resolve_window_realm(r);
            WindowPart& part = wr.part<WindowPart>();
            part.name = to_str(value);
            part.name_explicitly_set = true;
        });
    I.accessor("status", [](Realm&) { return str(""); }, [](Realm&, const JsValue&) {});
    I.getter("closed", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        WindowPart& part = wr.part<WindowPart>();
        if (part.detached) return boolean(true);
        if (part.parent_realm_id != 0) {
            Realm* parent = find_realm(part.parent_realm_id);
            auto fe = part.frame_element.lock();
            if (!parent || !parent->alive || !fe || !fe->is_connected()) return boolean(true);
        }
        return boolean(false);
    });
    I.getter("length", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return num(static_cast<double>(count_child_frame_windows(wr)));
    });
    I.accessor("opener", [](Realm&) { return null(); }, [](Realm&, const JsValue&) {});
    I.getter("frameElement", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        Realm& caller = caller_realm_or(r);
        if (!same_effective_origin(caller, wr)) {
            throw_dom(caller, "SecurityError", "Blocked a frame from accessing a cross-origin frameElement.");
        }
        WindowPart& part = wr.part<WindowPart>();
        if (part.detached || part.parent_realm_id == 0) return null();
        Realm* parent = find_realm(part.parent_realm_id);
        auto fe = part.frame_element.lock();
        if (!parent || !parent->alive || !fe || !fe->is_connected()) return null();
        if (!same_effective_origin(*parent, wr)) return null();
        return wrap(*parent, fe);
    });
    I.getter("isSecureContext", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        Url url;
        return boolean(wr.document && effective_origin_url(*wr.document, url) &&
                       url_is_potentially_trustworthy(url));
    });
    I.getter("origin", [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        return str(effective_origin_string(wr));
    });
    I.getter("event", [](Realm& r) {
        require_window(r);
        return current_event(r);
    });
    auto viewport_w_getter = [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        if (wr.document) wr.document->ensure_parent_layout();
        return num(wr.document ? std::round(wr.document->viewport_width()) : 1024.0);
    };
    auto viewport_h_getter = [](Realm& r) {
        Realm& wr = resolve_window_realm(r);
        if (wr.document) wr.document->ensure_parent_layout();
        return num(wr.document ? std::round(wr.document->viewport_height()) : 768.0);
    };
    I.getter("innerWidth", viewport_w_getter);
    I.getter("outerWidth", viewport_w_getter);
    I.getter("innerHeight", viewport_h_getter);
    I.getter("outerHeight", viewport_h_getter);
    static const std::pair<const char*, double> kNumbers[] = {
        {"devicePixelRatio", 1}, {"screenX", 0}, {"screenY", 0}, {"screenLeft", 0}, {"screenTop", 0},
    };
    for (const auto& entry : kNumbers) {
        const double value = entry.second;
        I.getter(entry.first, [value](Realm&) { return num(value); });
    }
    auto scroll_getter = [](Realm& r, const char* name) {
        Realm& wr = resolve_window_realm(r);
        if (auto doc = wr.document) {
            if (std::string(name) == "scrollX" || std::string(name) == "pageXOffset") return num(std::round(doc->scroll_x()));
            if (std::string(name) == "scrollY" || std::string(name) == "pageYOffset") return num(std::round(doc->scroll_y()));
        }
        return num(0);
    };
    for (const char* name : {"scrollX", "scrollY", "pageXOffset", "pageYOffset"}) {
        I.getter(name, [name, scroll_getter](Realm& r) { return scroll_getter(r, name); });
    }

    I.method("getComputedStyle", 1, [](Realm& r, Args args) {
        require_window(r);
        require_args(args, 1, "Window.getComputedStyle");
        Node* node = node_ptr(args[0]);
        if (!node || !node->is_element()) {
            js_throw_type_error("Failed to execute 'getComputedStyle' on 'Window': parameter 1 is not of type 'Element'.");
        }
        // CSSOM's second argument is the pseudo-element, and it is a string
        // or nothing: null, undefined, the empty string and anything that is
        // not a string ask for the element's own style, which is what
        // Chromium 158 answers for each of them. A pseudo-element's name is
        // ASCII case-insensitive, and `::before` and `::after` keep their
        // legacy single-colon spellings (Selectors 4 §3.6.1), as this
        // engine's own selector parser does.
        std::string pseudo_element;
        bool empty_declaration = false;
        if (args.size() > 1 && !args[1].is_nullish() && args[1].type == JsType::String) {
            const std::string text = ascii_lower(to_str(args[1]));
            // The named pseudo-elements the references answer (Phase 1763,
            // measured beside Chromium 158 and jsdom 31.0.0): the four CSS
            // Pseudo-Elements 4 spellings, ::backdrop, ::marker and the
            // highlight/target/column family. The legacy single-colon forms
            // are four (Selectors 4 §3.6.1): `:marker` and `:placeholder`
            // are empty declarations in both references, as any name that is
            // not a pseudo-element's (`::foo`, `:: cue`, `"::before "` with
            // the space after) is. `::view-transition` and `::cue` the two
            // references disagree about the display of; the answer held is
            // Chromium's. `::scroll-marker` Chromium answers with an empty
            // declaration and jsdom with the element's own style; the empty
            // one is held.
            if (text == "::backdrop") pseudo_element = "backdrop";
            else if (text == "::before" || text == ":before") pseudo_element = "before";
            else if (text == "::after" || text == ":after") pseudo_element = "after";
            else if (text == "::first-line" || text == ":first-line") pseudo_element = "first-line";
            else if (text == "::first-letter" || text == ":first-letter") pseudo_element = "first-letter";
            else if (text == "::selection") pseudo_element = "selection";
            else if (text == "::marker") pseudo_element = "marker";
            else if (text == "::placeholder") pseudo_element = "placeholder";
            else if (text == "::target-text") pseudo_element = "target-text";
            else if (text == "::column") pseudo_element = "column";
            else if (text == "::details-content") pseudo_element = "details-content";
            else if (text == "::file-selector-button") pseudo_element = "file-selector-button";
            else if (text == "::grammar-error") pseudo_element = "grammar-error";
            else if (text == "::spelling-error") pseudo_element = "spelling-error";
            else if (text == "::cue") pseudo_element = "cue";
            else if (text == "::view-transition") pseudo_element = "view-transition";
            else if (text == "::scroll-marker") empty_declaration = true;
            else if (text.rfind("::highlight(", 0) == 0 && text.back() == ')') pseudo_element = text.substr(2);
            // CSSOM explicitly excludes ::part() and ::slotted(). Even a
            // malformed argument beginning with either function cannot
            // name a computable pseudo-element. Do not turn it into the
            // originating element's style. Other pseudo syntax is separate.
            else if (text.rfind("::part(", 0) == 0 || text.rfind("::slotted(", 0) == 0)
                empty_declaration = true;
            // A name that is not a pseudo-element's is an empty declaration
            // when it is spelled as one (`::foo`, `:: cue`, `"::before "`
            // with the space after); a word with no colon in front of it is
            // no pseudo-element spelling at all, and the element's own style
            // is what the references answer for it (`'backdrop'` without the
            // colons, Phase 776).
            else if (!text.empty() && text[0] == ':') empty_declaration = true;
        }
        return computed_style(r, static_cast<Element&>(*node), pseudo_element, empty_declaration);
    });
    I.method("matchMedia", 1, [](Realm& r, Args args) {
        Realm& wr = resolve_window_realm(r);
        require_args(args, 1, "Window.matchMedia");
        if (const WindowPart* wp = wr.find_part<WindowPart>(); wp && wp->detached) {
            return null();
        }
        if (wr.document) wr.document->ensure_parent_layout();
        auto state = std::make_shared<MediaQueryState>();
        // What reads back is the list as the one canonicaliser writes it
        // (Phase 1234): `matchMedia('SCREEN , (MIN-WIDTH:1px)')` is
        // `screen, (min-width: 1px)`, and a query that does not parse is
        // `not all` (`matchMedia('screen or print')`). `matches` is asked of
        // the same text and answers what the raw text did -- a canonical
        // `not all` matches nothing, as its raw form matched nothing.
        state->media = serialize_media_query_list(to_str(args[0]));
        state->doc = wr.document;
        state->realm_id = wr.id;
        return wr.make("MediaQueryList", state);
    });
    I.method("getSelection", 0, [](Realm& r, Args) {
        require_window(r);
        return selection_object(r);
    });
    // Dialogs nobody is there to answer, and windows nobody is there to see.
    for (const char* name : {"alert", "print", "focus", "blur", "close", "stop", "moveTo", "moveBy", "resizeTo",
                             "resizeBy", "captureEvents", "releaseEvents"}) {
        I.method(name, 0, [](Realm&, Args) { return undefined(); });
    }
    // `window.scroll(x, y)`, `scrollTo` and `scrollBy` scroll the document, which
    // is the scrollport a page's own sticky boxes stick to (Phase 1409). The
    // offsets are the document's, the clamp is the same one `scrollingElement`
    // uses, and a member the caller leaves out does not move the page — the
    // rules `Element.scrollTop` follows (Phase 1355).
    for (const std::string name : {"scroll", "scrollTo", "scrollBy"}) {
        const bool relative = name == "scrollBy";
        I.method(name.c_str(), 2, [relative](Realm& r, Args args) {
            Realm& wr = resolve_window_realm(r);
            std::shared_ptr<Document> doc = wr.document;
            if (!doc || !doc->has_layout_updater()) return undefined();
            doc->ensure_layout();
            double left = doc->scroll_x();
            double top = doc->scroll_y();
            if (args.size() >= 2 && !args[0].is_object()) {
                left = to_double(args[0]);
                top = to_double(args[1]);
            } else if (!args.empty() && args[0].is_object()) {
                const JsValue want_left = member(args[0], "left");
                const JsValue want_top = member(args[0], "top");
                if (!want_left.is_undefined()) left = to_double(want_left);
                if (!want_top.is_undefined()) top = to_double(want_top);
            }
            if (relative) {
                left += doc->scroll_x();
                top += doc->scroll_y();
            }
            auto root = doc->document_element();
            ScrollArea area{static_cast<float>(doc->viewport_width()),
                            static_cast<float>(doc->viewport_height())};
            if (root) area = dom::scroll_area(*root);
            // The page's own side of zero: the body's direction decides it, so
            // an RTL page scrolls leftward into negative offsets and clamps a
            // positive one to 0 (Phase 1457).
            const bool leftward = dom::viewport_scrolls_leftward(wr, *doc);
            doc->set_scroll_offset(
                static_cast<float>(dom::clamp_scroll_offset(left, area.width - doc->viewport_width(), leftward)),
                static_cast<float>(dom::clamp_scroll_offset(top, area.height - doc->viewport_height(), false)));
            return undefined();
        });
    }
    I.method("confirm", 0, [](Realm&, Args) { return boolean(false); });
    I.method("prompt", 0, [](Realm&, Args) { return null(); });
    // HTML §7.3, `window.open()`. The engine has no chrome to open a window in, so
    // every URL that *does* parse is answered the way the standard lets a user agent
    // answer a request it will not satisfy: `null`, a popup refused beside `alert`,
    // `confirm` and `prompt`, which this window also refuses for the same reason.
    // That is not licence to skip the parse, which comes first and is a different
    // thing: an unparsable URL is the caller's mistake and must arrive as a
    // `SyntaxError` DOMException, not as a refusal — 196 lines and 225 subtests of
    // `url/failure.html`, listed as `no-window-open`, failed because this answered
    // `null` to everything and the test's `.close()` of it was a `TypeError`
    // (finding 1625). The window this returns is the row that stays open.
    I.method("open", 0, [](Realm& r, Args args) {
        require_window(r);
        const JsValue given = js_arg(args, 0);
        const std::string used = given.is_undefined() ? std::string("about:blank") : to_str(given);
        Url api_base;
        const std::string api_base_href = r.document && document_base_url(r, *r.document, api_base)
                                             ? api_base.href()
                                             : (r.document ? r.document->url() : std::string());
        Url url;
        if (!Url::parse(used, api_base_href, url)) {
            throw_dom(r, "SyntaxError", "Window.open: the URL '" + used + "' could not be parsed.");
        }
        return null();
    });
    I.method("postMessage", 1, [](Realm& r, Args args) {
        Realm& target_wr = resolve_window_realm(r);
        Realm& sender_wr = caller_realm_or(r);
        require_args(args, 1, "Window.postMessage");
        std::string target_origin_arg = "*";
        JsValue transfer = undefined();
        if (args.size() >= 2 && !args[1].is_undefined()) {
            if (args[1].is_object()) {
                JsValue opt = member(args[1], "targetOrigin");
                if (!opt.is_undefined()) target_origin_arg = to_str(opt);
                transfer = member(args[1], "transfer");
            } else {
                target_origin_arg = to_str(args[1]);
                transfer = js_arg(args, 2);
            }
        }
        std::string required_origin;
        if (target_origin_arg == "*") {
            required_origin.clear();
        } else if (target_origin_arg == "/") {
            required_origin = effective_origin_string(sender_wr);
        } else {
            Url parsed_target;
            if (!Url::parse(target_origin_arg, nullptr, parsed_target)) {
                throw_dom(sender_wr, "SyntaxError",
                          "Failed to execute 'postMessage' on 'Window': Invalid target origin '" + target_origin_arg + "'.");
            }
            required_origin = parsed_target.origin();
        }
        auto message = clone_message_or_throw(sender_wr, args[0], message_transfer_list(transfer));
        const uint64_t target_id = target_wr.id;
        const uint64_t sender_id = sender_wr.id;
        const std::string sender_origin = effective_origin_string(sender_wr);
        const bool same_sender_target = (&sender_wr == &target_wr);
        EventLoop::default_loop().post_task([target_id, sender_id, message = std::move(message), sender_origin, required_origin, same_sender_target]() {
            Realm* target = find_realm(target_id);
            if (!target || !target->alive || !target->window.is_object()) return;
            if (const WindowPart* wp = target->find_part<WindowPart>(); wp && wp->detached) return;
            if (!required_origin.empty()) {
                const std::string actual = effective_origin_string(*target);
                if (required_origin == "null") {
                    if (!same_sender_target) return;
                } else if (actual != required_origin) {
                    return;
                }
            }
            Realm* sender = find_realm(sender_id);
            const JsValue source_win = (sender && sender->alive && sender->window.is_object()) ? sender->window : null();
            JsIntrinsics* prev = &JsIntrinsics::get();
            if (target->intrinsics) JsIntrinsics::set_current(target->intrinsics);
            struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};
            JsValue data;
            const bool read_ok =
                message ? js_read_structured_clone(*message, data) : (data = dom::undefined(), true);
            if (!read_ok) {
                // The packet will not materialize: messageerror at the window
                // instead of a message (HTML §2.7.13's receive path).
                dispatch(*target, target->window,
                         make_event(*target, "Event", "messageerror", false, false, {}), true);
                return;
            }
            dispatch(*target, target->window,
                     make_event(*target, "MessageEvent", "message", false, false,
                                {{"data", data}, {"origin", str(sender_origin)}, {"source", source_win}}),
                     true);
        });
        return undefined();
    });
    I.method("requestIdleCallback", 1, [](Realm& r, Args args) {
        require_window(r);
        require_args(args, 1, "Window.requestIdleCallback");
        const JsValue callback = args[0];
        if (!callback.is_function()) js_throw_type_error("requestIdleCallback: the callback is not a function");
        Realm* realm = &r;
        const uint32_t id = EventLoop::default_loop().set_timeout([realm, callback]() {
            if (!realm->alive || realm->part<WindowPart>().detached) return;
            JsValue deadline = JsValue::make_object();
            deadline.set_property("didTimeout", boolean(false));
            deadline.define_property("timeRemaining", make_function(*realm, "timeRemaining", 0, [](Realm&, Args) {
                return num(50);
            }), kMemberFlags);
            call_reporting(*realm, callback, JsValue(), {deadline});
        }, 1);
        return num(id);
    });
    I.method("cancelIdleCallback", 1, [](Realm&, Args args) {
        const double id = to_double(js_arg(args, 0));
        if (id >= 1 && id <= 4294967295.0) EventLoop::default_loop().clear_timer(static_cast<uint32_t>(id));
        return undefined();
    });
    I.method("createImageBitmap", 1, [](Realm& r, Args args) {
        JsValue promise = r.window.is_object() ? r.window.get_property("Promise") : JsValue();
        auto reject_with = [&](const std::string& name, const std::string& msg) {
            JsValue err = make_dom_exception(r, name, msg);
            if (promise.is_function()) return js_call(promise.get_property("reject"), promise, {err});
            return undefined();
        };
        auto arg = [&](std::size_t i) { return i < args.size() ? args[i] : undefined(); };
        if (args.empty()) {
            return reject_with("TypeError", "createImageBitmap: 1 argument required.");
        }
        const JsValue& src = args[0];

        // HTML §8.11.2: the arguments are `(image, options)` or
        // `(image, sx, sy, sw, sh, options)`. Until this phase the method took
        // one argument and read none of the rest, so every crop, every resize
        // and both of the zero-size checks were skipped — and because the
        // promise still resolved, a page could not tell. The two shapes are
        // told apart by count, as the overloads are: five or more is the
        // rectangle form, and a sixth may follow either as the options.
        const bool has_rect = args.size() >= 5;
        int sx = 0, sy = 0, sw = 0, sh = 0;
        JsValue options;
        if (has_rect) {
            sx = static_cast<int>(to_double(arg(1)));
            sy = static_cast<int>(to_double(arg(2)));
            sw = static_cast<int>(to_double(arg(3)));
            sh = static_cast<int>(to_double(arg(4)));
            options = arg(5);
        } else {
            options = arg(1);
        }

        // Step 1: a source rectangle with a zero side is a RangeError, not an
        // InvalidStateError — it is checked before the image is.
        if (has_rect && (sw == 0 || sh == 0)) {
            return reject_with("RangeError", "createImageBitmap: the source width and height must not be zero.");
        }
        // Step 2: a zero resize dimension is InvalidStateError.
        int resize_w = -1, resize_h = -1;
        bool flip_y = false;
        if (options.is_object_like()) {
            const JsValue rw = options.get_property("resizeWidth");
            const JsValue rh = options.get_property("resizeHeight");
            if (rw.type == JsType::Number) resize_w = static_cast<int>(to_double(rw));
            if (rh.type == JsType::Number) resize_h = static_cast<int>(to_double(rh));
            const JsValue fy = options.get_property("flipY");
            if (fy.type == JsType::Boolean && to_bool(fy)) flip_y = true;
            if ((rw.type == JsType::Number && resize_w == 0) ||
                (rh.type == JsType::Number && resize_h == 0)) {
                return reject_with("InvalidStateError",
                                   "createImageBitmap: the resize width and height must not be zero.");
            }
        }

        auto state = std::make_shared<ImageBitmapState>();
        if (ImageBitmapState* bm = state_of<ImageBitmapState>(src)) {
            if (bm->closed) {
                return reject_with("InvalidStateError", "createImageBitmap: source ImageBitmap is closed.");
            }
            state->width = bm->width;
            state->height = bm->height;
            state->pixels = bm->pixels;
            state->origin_clean = bm->origin_clean;
        } else if (std::shared_ptr<Element> el = element_of(src); el && el->tag_name() == "canvas") {
            const std::string* w_attr = el->attribute("width");
            const std::string* h_attr = el->attribute("height");
            int w = w_attr ? std::atoi(w_attr->c_str()) : 300;
            int h = h_attr ? std::atoi(h_attr->c_str()) : 150;
            if (w <= 0 || h <= 0) {
                return reject_with("InvalidStateError", "createImageBitmap: canvas has zero dimensions.");
            }
            state->width = w;
            state->height = h;
            // The bitmap is a copy of the canvas' bitmap, not a blank one: a
            // canvas has its bitmap from the moment it exists, and copying it
            // is what the standard says this does.
            state->pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
            if (auto ctx = el->canvas_context()) {
                if (const std::shared_ptr<ImageData> image = ctx->image_data()) {
                    if (image->is_valid()) {
                        const int cw = std::min(w, image->width);
                        const int ch = std::min(h, image->height);
                        for (int y = 0; y < ch; ++y) {
                            for (int x = 0; x < cw; ++x) {
                                state->pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) +
                                              static_cast<std::size_t>(x)] = image->get_pixel(x, y);
                            }
                        }
                    }
                }
                // A bitmap of a tainted canvas is itself tainted; of a clean
                // one, clean.
                state->origin_clean = ctx->origin_clean();
            }
        } else if (std::shared_ptr<Element> el = element_of(src); el && el->tag_name() == "img") {
            // An <img>: whatever the layout pass decoded for it, which is the
            // same pixels `drawImage` reads. An image that has not loaded is
            // step 3's "unusable" case, an InvalidStateError.
            std::shared_ptr<ImageData> decoded = load_image_for_element(*el);
            if (!decoded || !decoded->is_valid()) {
                return reject_with("InvalidStateError",
                                   "createImageBitmap: the image element has no decoded image.");
            }
            state->width = decoded->width;
            state->height = decoded->height;
            state->pixels = decoded->pixels;
            state->origin_clean = !el->image_source_cross_origin();
        } else if (is_blob(src)) {
            // A Blob is decoded from its bytes, and bytes that are not an
            // image are an InvalidStateError rather than a TypeError: the
            // source was the right kind of thing and its data was not.
            std::string bytes;
            if (!blob_bytes(src, bytes)) {
                return reject_with("InvalidStateError", "createImageBitmap: the blob could not be read.");
            }
            std::shared_ptr<ImageData> decoded = ImageDecoder::decode_bytes(
                reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
            if (!decoded || !decoded->is_valid()) {
                return reject_with("InvalidStateError",
                                   "createImageBitmap: the blob's data is not an image this engine can decode.");
            }
            state->width = decoded->width;
            state->height = decoded->height;
            state->pixels = decoded->pixels;
        } else if (src.is_object_like() && src.get_property("width").type == JsType::Number &&
                   src.get_property("height").type == JsType::Number && src.get_property("data").is_object_like()) {
            int w = static_cast<int>(to_double(src.get_property("width")));
            int h = static_cast<int>(to_double(src.get_property("height")));
            if (w <= 0 || h <= 0) {
                return reject_with("InvalidStateError", "createImageBitmap: ImageData has zero dimensions.");
            }
            state->width = w;
            state->height = h;
            state->pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0);
            // Copy the pixels too: the bitmap is a copy, so a later write to
            // the ImageData must not be visible through it.
            const JsValue data = src.get_property("data");
            {
                const std::size_t need = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u;
                std::string raw;
                // `data` is a Uint8ClampedArray by the interface; a value that
                // is not a view of bytes answers false here and the bitmap
                // stays transparent black, which is what an ImageData with no
                // readable data holds.
                if (typed_array_bytes(data, raw) && raw.size() >= need) {
                    for (std::size_t i = 0; i < need / 4u; ++i) {
                        const unsigned char cr = static_cast<unsigned char>(raw[i * 4 + 0]);
                        const unsigned char cg = static_cast<unsigned char>(raw[i * 4 + 1]);
                        const unsigned char cb = static_cast<unsigned char>(raw[i * 4 + 2]);
                        const unsigned char ca = static_cast<unsigned char>(raw[i * 4 + 3]);
                        state->pixels[i] = (static_cast<std::uint32_t>(ca) << 24) |
                                           (static_cast<std::uint32_t>(cr) << 16) |
                                           (static_cast<std::uint32_t>(cg) << 8) |
                                           static_cast<std::uint32_t>(cb);
                    }
                }
            }
        } else {
            return reject_with("TypeError", "createImageBitmap: unsupported image source.");
        }

        // The source rectangle, and then the resize. Step 1's crop is
        // "cropped to the source rectangle with formatting": pixels outside
        // the source are transparent black, so a rectangle that reaches past
        // the image pads rather than shrinking.
        const int src_w = state->width;
        const int src_h = state->height;
        if (has_rect) {
            std::vector<std::uint32_t> cropped(static_cast<std::size_t>(sw) * static_cast<std::size_t>(sh), 0);
            for (int y = 0; y < sh; ++y) {
                const int ty = sy + y;
                if (ty < 0 || ty >= src_h) continue;
                for (int x = 0; x < sw; ++x) {
                    const int tx = sx + x;
                    if (tx < 0 || tx >= src_w) continue;
                    cropped[static_cast<std::size_t>(y) * static_cast<std::size_t>(sw) +
                            static_cast<std::size_t>(x)] =
                        state->pixels[static_cast<std::size_t>(ty) * static_cast<std::size_t>(src_w) +
                                      static_cast<std::size_t>(tx)];
                }
            }
            state->pixels = std::move(cropped);
            state->width = sw;
            state->height = sh;
        }

        // `resizeWidth`/`resizeHeight`: one alone preserves the aspect ratio
        // (CSS Images' "natural dimensions"), both are taken as given.
        if (resize_w > 0 || resize_h > 0) {
            int out_w = resize_w;
            int out_h = resize_h;
            // A source of zero height (a padded crop cannot be one, but a
            // Bitmap that arrived empty could) would divide by zero here; the
            // ratio is then undefined and the requested dimension stands.
            if (out_w <= 0) {
                out_w = state->height > 0
                    ? static_cast<int>(static_cast<double>(state->width) * out_h / state->height + 0.5)
                    : out_h;
            }
            if (out_h <= 0) {
                out_h = state->width > 0
                    ? static_cast<int>(static_cast<double>(state->height) * out_w / state->width + 0.5)
                    : out_w;
            }
            if (out_w <= 0) out_w = 1;
            if (out_h <= 0) out_h = 1;
            std::vector<std::uint32_t> scaled(static_cast<std::size_t>(out_w) * static_cast<std::size_t>(out_h), 0);
            const int in_w = state->width;
            const int in_h = state->height;
            for (int y = 0; y < out_h; ++y) {
                // Nearest neighbour: this is a geometry fact about which pixel
                // a coordinate names, not a resampling claim, and the suite
                // asserts colours that a nearest sample reproduces exactly.
                int ty = static_cast<int>(static_cast<long long>(y) * in_h / out_h);
                if (ty >= in_h) ty = in_h - 1;
                for (int x = 0; x < out_w; ++x) {
                    int tx = static_cast<int>(static_cast<long long>(x) * in_w / out_w);
                    if (tx >= in_w) tx = in_w - 1;
                    scaled[static_cast<std::size_t>(y) * static_cast<std::size_t>(out_w) +
                           static_cast<std::size_t>(x)] =
                        state->pixels[static_cast<std::size_t>(ty) * static_cast<std::size_t>(in_w) +
                                      static_cast<std::size_t>(tx)];
                }
            }
            state->pixels = std::move(scaled);
            state->width = out_w;
            state->height = out_h;
        }

        // `flipY`, off by default: the rows are reversed, which is what a
        // texture upload from a GL-style bottom-left origin needs.
        if (flip_y && state->height > 1) {
            const std::size_t row = static_cast<std::size_t>(state->width);
            for (int y = 0; y < state->height / 2; ++y) {
                std::uint32_t* top = state->pixels.data() + static_cast<std::size_t>(y) * row;
                std::uint32_t* bottom =
                    state->pixels.data() + static_cast<std::size_t>(state->height - 1 - y) * row;
                std::swap_ranges(top, top + row, bottom);
            }
        }

        JsValue bitmap = r.make("ImageBitmap", state);
        if (promise.is_function()) return js_call(promise.get_property("resolve"), promise, {bitmap});
        return undefined();
    });
    I.method("btoa", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Window.btoa");
        const std::u16string text = js_utf8_to_utf16(to_str(args[0]));
        std::string bytes;
        for (char16_t unit : text) {
            if (unit > 0xFF) throw_dom(r, "InvalidCharacterError", "The string to be encoded contains characters outside of the Latin1 range.");
            bytes += static_cast<char>(unit);
        }
        std::string out;
        for (std::size_t i = 0; i < bytes.size(); i += 3) {
            const unsigned b0 = static_cast<unsigned char>(bytes[i]);
            const unsigned b1 = i + 1 < bytes.size() ? static_cast<unsigned char>(bytes[i + 1]) : 0;
            const unsigned b2 = i + 2 < bytes.size() ? static_cast<unsigned char>(bytes[i + 2]) : 0;
            out += kBase64[b0 >> 2];
            out += kBase64[((b0 & 3) << 4) | (b1 >> 4)];
            out += i + 1 < bytes.size() ? kBase64[((b1 & 15) << 2) | (b2 >> 6)] : '=';
            out += i + 2 < bytes.size() ? kBase64[b2 & 63] : '=';
        }
        return str(out);
    });
    I.method("atob", 1, [](Realm& r, Args args) {
        require_args(args, 1, "Window.atob");
        std::string text;
        for (char c : to_str(args[0])) {
            if (!is_ascii_space(c)) text += c;
        }
        if (text.size() % 4 == 0) {
            while (!text.empty() && text.back() == '=' && text.size() % 4 != 2) text.pop_back();
            if (!text.empty() && text.back() == '=') text.pop_back();
        }
        if (text.size() % 4 == 1) throw_dom(r, "InvalidCharacterError", "The string to be decoded is not correctly encoded.");
        std::u16string out;
        unsigned buffer = 0;
        int bits = 0;
        for (char c : text) {
            const char* found = c ? std::char_traits<char>::find(kBase64, 64, c) : nullptr;
            if (!found) throw_dom(r, "InvalidCharacterError", "The string to be decoded is not correctly encoded.");
            buffer = (buffer << 6) | static_cast<unsigned>(found - kBase64);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                out += static_cast<char16_t>((buffer >> bits) & 0xFF);
            }
        }
        return str(js_utf16_to_utf8(out));
    });
    define_event_handlers(I, true);
}

} // namespace

// The realm's `Performance`, one per realm: the object the window's
// `performance` attribute answers with, cached in the window itself so that asking
// twice gives one object. A realm with no window object yet — a worker's, or a
// script the host runs on its own — gets one of its own all the same, because the
// clock belongs to the realm and not to the window (Phase 1549).
JsValue performance_object(Realm& realm) {
    if (realm.window.is_object()) {
        return cached(realm.window, "performance", [&realm]() { return branded(realm, "Performance"); });
    }
    return branded(realm, "Performance");
}

bool is_window_object(const JsValue& value) {
    if (!value.is_object_like() || !value.object_val || !value.object_val->exotic) return false;
    return static_cast<bool>(std::dynamic_pointer_cast<WindowExotic>(value.object_val->exotic));
}


bool cross_origin_own_keys(const JsValue& object, bool include_non_enumerable,
                           std::vector<std::string>& out) {
    if (object.type != JsType::Object || !object.object_val) return false;
    Realm& caller = current_realm();
    static const char* const kWindowKeys[] = {"window", "self", "location", "close", "closed",
                                              "focus",  "blur",  "frames",  "length",
                                              "top",    "opener", "parent", "postMessage"};
    static const char* const kLocationKeys[] = {"href", "replace"};
    if (const auto* wx = state_of<WindowExotic>(object)) {
        if (!wx->realm || !wx->realm->alive) return false;
        if (same_effective_origin(caller, *wx->realm)) return false;
        // HTML §7.2.3.10 ([[OwnPropertyKeys]]): the indices ascending, then
        // (for the list, which is how the engine asks for non-enumerable
        // keys) CrossOriginOwnPropertyKeys: the cross-origin table names in
        // order, then "then". (The spec's three symbol keys are not reported:
        // no symbol key is, anywhere in this engine.) The named-property
        // set of the child navigables is deliberately NOT here: it takes
        // part in named access, not in [[OwnPropertyKeys]].
        const std::size_t n = collect_child_frame_windows(*wx->realm).size();
        for (std::size_t i = 0; i < n; ++i) out.push_back(std::to_string(i));
        if (include_non_enumerable) {
            for (const char* name : kWindowKeys) out.push_back(name);
            out.push_back("then");
        }
        return true;
    }
    if (const auto* lx = state_of<LocationExotic>(object)) {
        if (!lx->owner || !lx->owner->alive) return false;
        if (same_effective_origin(caller, *lx->owner)) return false;
        if (include_non_enumerable) {
            for (const char* name : kLocationKeys) out.push_back(name);
            out.push_back("then");
        }
        return true;
    }
    return false;
}

JsValue window_of(Realm& realm) {
    return realm.window.is_object() ? realm.window : null();
}

std::string document_url(Realm& realm) {
    return realm.document ? realm.document->url() : std::string("about:blank");
}

void set_script_runner(Realm& realm, ScriptRunner runner) {
    realm.part<WindowPart>().run_script = std::move(runner);
}

void reset_module_graph(Realm& realm, JsInterpreter* interpreter) {
    WindowPart& part = realm.part<WindowPart>();
    if (!interpreter) {
        part.module_graph.reset();
        if (auto* existing = static_cast<JsInterpreter*>(find_interpreter_for_realm(realm.id))) {
            existing->set_dynamic_import_handler(nullptr);
        }
        return;
    }

    part.module_graph = std::make_shared<ScriptModuleGraph>(*interpreter);
    const uint64_t realm_id = realm.id;
    interpreter->set_dynamic_import_handler(
        [realm_id](const std::string& specifier,
                   const JsInterpreter::ImportAttributes& attributes,
                   const JsInterpreter::ScriptOrModuleRecord& referrer) -> JsValue {
            Realm* r = find_realm(realm_id);
            if (!r || !r->alive || !r->document) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError,
                    "Failed to dynamically import module: browsing context is detached"));
            }
            WindowPart& wp = r->part<WindowPart>();
            if (!wp.module_graph) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError,
                    "'import()' is not available: scripting is disabled"));
            }

            ResourceRequestContext ctx;
            ctx.document_url = r->document->url();
            if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
                !r->document->inherited_origin_url().empty() && !r->document->has_opaque_origin()) {
                ctx.document_url = r->document->inherited_origin_url();
            }

            std::string referrer_base;
            if (referrer.has_script && !referrer.base_url.empty()) {
                referrer_base = referrer.base_url;
                ctx.include_credentials = referrer.include_credentials;
                ctx.omit_credentials = referrer.omit_credentials;
            } else {
                referrer_base = ctx.document_url;
                Url base;
                if (document_base_url(*r, *r->document, base)) {
                    referrer_base = base.href();
                }
            }
            ctx.base_url = referrer_base;
            ctx.mode = RequestMode::Cors;

            std::string resolved_url;
            // The document's import map resolves the specifier first
            // (tools/importmap); `referrer_base` is the importing
            // module's URL, which is what a scope matches against.
            const ImportMap* dyn_map = &r->document->import_map();
            if (!resolve_module_specifier_url(specifier, referrer_base, resolved_url,
                                              dyn_map)) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError,
                    "Failed to resolve module specifier '" + specifier +
                        "': Relative references must start with either \"/\", \"./\", or \"../\"."));
            }

            auto promise = std::make_shared<PromiseData>();
            JsValue promise_obj = Promise::create_promise_instance(promise);
            std::weak_ptr<Document> weak_doc = r->document;
            std::shared_ptr<ScriptModuleGraph> graph = wp.module_graph;
            const bool cached = graph->is_cached_record(resolved_url);

            // The attributes ride along by value: the handler's parameter is
            // gone by the time this job runs.
            auto job = [realm_id, weak_doc, graph, resolved_url, ctx, attributes, promise]() {
                Realm* active_realm = find_realm(realm_id);
                if (!active_realm || !active_realm->alive || !active_realm->document) return;
                auto orig_doc = weak_doc.lock();
                if (!orig_doc || active_realm->document != orig_doc) return;
                if (active_realm->part<WindowPart>().module_graph != graph) return;

                JsIntrinsics* prev = &JsIntrinsics::get();
                if (active_realm->intrinsics) JsIntrinsics::set_current(active_realm->intrinsics);
                struct RestoreIntrinsics {
                    JsIntrinsics* p;
                    ~RestoreIntrinsics() { JsIntrinsics::set_current(p); }
                } restore_guard{prev};

                JsScriptScope script_scope;
                auto prev_current = orig_doc->current_script();
                orig_doc->set_current_script(nullptr);
                ModuleEvalResult res = graph->import_resolved(resolved_url, ctx, attributes);
                if (active_realm->alive && active_realm->document == orig_doc) {
                    orig_doc->set_current_script(prev_current);
                }

                if (res.status == ModuleEvalStatus::Completed) {
                    Promise::resolve(promise, res.module_namespace);
                } else if (res.status == ModuleEvalStatus::Pending) {
                    auto eval_data = Promise::state_of(res.evaluation_promise);
                    if (!eval_data) {
                        Promise::resolve(promise, res.module_namespace);
                    } else {
                        eval_data->handled = true;
                        JsValue module_ns = res.module_namespace;
                        Promise::subscribe(
                            eval_data,
                            [promise, module_ns](bool rejected, const JsValue& value) {
                                if (rejected) Promise::reject(promise, value);
                                else Promise::resolve(promise, module_ns);
                            },
                            js_roots({module_ns}));
                    }
                } else if (res.status == ModuleEvalStatus::AbruptCompletion) {
                    Promise::reject(promise, res.error);
                } else {
                    Promise::reject(promise, js_make_error(
                        JsErrorKind::TypeError,
                        "Failed to fetch dynamically imported module: " + resolved_url));
                }
            };

            if (cached) {
                EventLoop::default_loop().post_microtask(std::move(job));
            } else {
                EventLoop::default_loop().post_task(std::move(job));
            }
            return promise_obj;
        });
}

namespace {
// A full document navigation only has a loader for nested browsing contexts.
// Top-level navigation remains an embedder responsibility.
bool request_child_frame_navigation(Realm& child, const Url& target);
bool request_child_frame_navigation(Realm& child, const Url& target, const std::string& method,
                                    const std::string& body, const std::string& content_type);
}

// A javascript: URL's body arrives through the parser, which percent-encodes what
// a query may not hold; the script is the decoded text (HTML: "parse a script from
// the URL string"). The engine already decodes the same way for an iframe's
// `src="javascript:…"`.
std::string decode_script_url_body(const Url& target) {
    const std::string body = target.pathname() + target.search();
    auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    std::string out;
    out.reserve(body.size());
    for (std::size_t i = 0; i < body.size(); ++i) {
        if (body[i] == '%' && i + 2 < body.size() && hex(body[i + 1]) >= 0 && hex(body[i + 2]) >= 0) {
            out += static_cast<char>(hex(body[i + 1]) * 16 + hex(body[i + 2]));
            i += 2;
            continue;
        }
        out += body[i];
    }
    return out;
}

void navigate(Realm& realm, const Url& target, bool replace) {
    if (!realm.document || !realm.window.is_object() || realm.part<WindowPart>().detached) return;
    // HTML's "navigate to a javascript: URL": the address is a script, and it runs
    // as a classic script in the realm of the document the navigation would land
    // in — here, the document that holds the link, which is the realm this call is
    // already in. Nothing about the document changes: no new address, no history
    // entry, no `hashchange`, whatever the script returns. What the engine does not
    // do yet is the second half of that algorithm — a script whose value is a
    // string replaces the document, and this engine has no top-level loader to ask
    // (Phase 1746, named in docs/phases/1746-…md). `Event-dispatch-click.html`
    // needs the first half: "pick the first with activation behavior <a href>"
    // counts which of two nested links ran its javascript: URL, and nothing runs
    // until the click's activation reaches the scheme at all.
    if (target.scheme == "javascript") {
        WindowPart& part = realm.part<WindowPart>();
        if (!part.run_script) return;
        const std::string source = decode_script_url_body(target);
        if (source.empty()) return;
        part.run_script(source);
        return;
    }
    const std::string old_url = realm.document->url();
    Url current;
    if (!Url::parse(old_url, nullptr, current)) return;
    // A same-document fragment move stays synchronous. For a nested browsing
    // context, every other Location navigation is handed to the iframe loader
    // below. This is what lets a cross-origin parent set child.location
    // without getting permission to inspect the child document.
    if (!target.has_fragment || target.href(true) != current.href(true)) {
        (void)request_child_frame_navigation(realm, target);
        return;
    }
    const std::string new_url = target.href();
    if (new_url == current.href()) return;
    WindowPart& part = realm.part<WindowPart>();
    if (part.history.empty()) part.history.push_back({old_url, null()});
    if (replace) {
        part.history[part.history_index] = {new_url, null()};
    } else {
        part.history.resize(part.history_index + 1);
        part.history.push_back({new_url, null()});
        part.history_index = part.history.size() - 1;
    }
    realm.document->set_url(new_url);
    Realm* r = &realm;
    EventLoop::default_loop().post_task([r, old_url, new_url]() { fire_history_events(*r, null(), true, old_url, new_url); });
}

// `location.href = x`, assign(x), replace(x): the address is read against
// the page's own. Same-document fragments update history here; a child frame
// delegates every other target to its iframe loader.
void navigate_to(Realm& r, const JsValue& value, bool replace) {
    if (!r.document || !r.window.is_object()) return;
    const std::string reference = to_str(value);
    Url target;
    if (!parse_url(r, *r.document, reference, target)) {
        throw_dom(r, "SyntaxError", "'" + reference + "' is not a valid URL.");
    }
    navigate(r, target, replace);
}

void navigate_form(Realm& realm, const Url& target, const std::string& method, const std::string& body,
                   const std::string& content_type, bool replace) {
    if (!realm.document || !realm.window.is_object()) return;
    if (!realm.document->csp().empty()) {
        std::vector<CspViolation> violations;
        const bool allowed = realm.document->csp().allows_url("form-action", target.href(), realm.document->url(),
                                                              {}, &violations);
        dispatch_csp_violations(realm, violations);
        if (!allowed) return;
    }
    // The referrer a form navigation carries is worked out from the
    // submitting document — captured before `location` moves to the
    // target (Phase 919).
    const std::string submitting_url = realm.document->url();
    const std::string submitting_policy = realm.document->effective_referrer_policy();
    std::string method_lc = method;
    for (char& c : method_lc) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (!method_lc.empty() && method_lc != "get" && method_lc != "post") method_lc = "get";
    if (method_lc == "post" || method_lc == "get") {
        if (request_child_frame_navigation(realm, target, method_lc, body, content_type)) return;
    }
    // Top-level history update (navigate() only handles same-document fragments for top-level)
    {
        const std::string old_url = realm.document->url();
        Url current;
        if (!Url::parse(old_url, nullptr, current)) return;
        const std::string new_url = target.href();
        if (new_url != current.href()) {
            WindowPart& part = realm.part<WindowPart>();
            if (part.history.empty()) part.history.push_back({old_url, null()});
            if (replace) part.history[part.history_index] = {new_url, null()};
            else {
                part.history.resize(part.history_index + 1);
                part.history.push_back({new_url, null()});
                part.history_index = part.history.size() - 1;
            }
            realm.document->set_url(new_url);
            Realm* r = &realm;
            EventLoop::default_loop().post_task([r, old_url, new_url]() { fire_history_events(*r, null(), true, old_url, new_url); });
        }
    }
    // Expose last form navigation for tests
    {
        JsValue info = JsValue::make_object();
        info.set_property("method", str(method_lc == "post" ? std::string("POST") : std::string("GET")));
        info.set_property("url", str(target.href()));
        info.set_property("body", str(body));
        info.set_property("contentType", str(content_type));
        info.set_property("search", str(target.search()));
        realm.window.set_property("__lastFormSubmission", info);
    }
    if (target.scheme != "http" && target.scheme != "https") return;
    const std::string fetch_url = target.href();
    const std::string fetch_method = method_lc == "post" ? std::string("POST") : std::string("GET");
    const uint64_t realm_id = realm.id;
    std::string fetch_body = body;
    std::string fetch_ct = content_type;
    EventLoop::default_loop().post_task([realm_id, fetch_url, fetch_method, fetch_body, fetch_ct,
                                         submitting_url, submitting_policy]() {
        Realm* r = find_realm(realm_id);
        if (!r || !r->alive) return;
        ResourceRequestContext ctx;
        if (r->document && !r->document->has_opaque_origin()) {
            const std::string& du = r->document->url();
            ctx.document_url = du;
            Url base;
            if (document_base_url(*r, *r->document, base)) ctx.base_url = base.href();
            else ctx.base_url = du;
        } else {
            ctx.document_url = fetch_url;
            ctx.base_url = fetch_url;
        }
        ctx.mode = RequestMode::NoCors;
        // A form submission is a navigation too: its `Referer` is worked
        // out of the submitting document under its effective policy,
        // captured before `location` moved (Phase 919).
        if (r->document) {
            ctx.send_referrer = true;
            ctx.referrer_url = submitting_url;
            ctx.referrer_policy = submitting_policy;
        }
        std::unordered_map<std::string, std::string> headers;
        if (!fetch_ct.empty()) headers["Content-Type"] = fetch_ct;
        (void)ResourceLoader::load_for_page(fetch_url, ctx, fetch_method, headers, fetch_body);
    });
}

bool is_classic_script(const Element& script) {
    const std::string* type = script.attribute("type");
    const std::string* language = script.attribute("language");
    std::string name;
    if (type) name = type->empty() ? "text/javascript" : ascii_lower(strip_ascii_space(*type));
    else if (language && !language->empty()) name = "text/" + ascii_lower(*language);
    else name = "text/javascript";
    static const char* const kTypes[] = {
        "application/ecmascript", "application/javascript", "application/x-ecmascript", "application/x-javascript",
        "text/ecmascript", "text/javascript", "text/javascript1.0", "text/javascript1.1", "text/javascript1.2",
        "text/javascript1.3", "text/javascript1.4", "text/javascript1.5", "text/jscript", "text/livescript",
        "text/x-ecmascript", "text/x-javascript"};
    for (const char* known : kTypes) {
        if (name == known) return true;
    }
    return false;
}

ScriptElementKind classify_script_element(const Element& script) {
    if (is_classic_script(script)) return ScriptElementKind::Classic;
    const std::string* type = script.attribute("type");
    // HTML §4.12.1.1 step 11: `type` is compared to `"module"` ASCII
    // case-insensitively without stripping surrounding whitespace.
    if (type && !type->empty() && ascii_lower(*type) == "importmap") {
        // An import map is not a script that runs: it is parsed into the
        // document's specifier table (same ASCII-lowercase comparison as
        // the `module` branch, without stripping surrounding whitespace).
        return ScriptElementKind::ImportMap;
    }
    if (type && !type->empty() && ascii_lower(*type) == "module") {
        return ScriptElementKind::Module;
    }
    return ScriptElementKind::Unsupported;
}

void register_import_map(Realm& realm, Document& document, std::string_view text) {
    if (document.has_import_map()) return;
    // The map's addresses resolve against the document's base URL: the
    // `<base>`-aware one, or the address the document came from — with
    // srcdoc/blank falling to the inherited origin, as requests do.
    std::string base_url = document.url();
    if ((base_url == "about:srcdoc" || base_url == "about:blank") &&
        !document.inherited_origin_url().empty() && !document.has_opaque_origin()) {
        base_url = document.inherited_origin_url();
    }
    Url base;
    if (document_base_url(realm, document, base)) base_url = base.href();
    ImportMap map;
    if (parse_import_map(text, base_url, map)) document.set_import_map(std::move(map));
}

ResourceRequestContext make_module_request_context(Realm& realm, const Document& document, const Element& script) {
    ResourceRequestContext ctx;
    ctx.document_url = document.url();
    if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
        !document.inherited_origin_url().empty() && !document.has_opaque_origin()) {
        ctx.document_url = document.inherited_origin_url();
    }
    ctx.base_url = ctx.document_url;
    Url base;
    if (document_base_url(realm, document, base)) {
        ctx.base_url = base.href();
    }
    ctx.mode = RequestMode::Cors;
    if (script.has_attribute("crossorigin") &&
        ascii_lower(strip_ascii_space(script.get_attribute("crossorigin"))) == "use-credentials") {
        ctx.include_credentials = true;
    }
    // A module script is a subresource too: `Referer` from the document,
    // under the script's `referrerpolicy` attribute when it names one
    // (Phase 919).
    ctx.send_referrer = true;
    ctx.referrer_url = ctx.document_url;
    ctx.referrer_policy = Document::element_referrer_policy(script, document);
    return ctx;
}

void execute_module_script(Realm& realm, const std::shared_ptr<Element>& script,
                           bool is_external, const std::string& src_or_source,
                           const ResourceRequestContext& context,
                           const std::function<void(const std::string& source)>& before) {
    if (!realm.alive || !realm.document || !script) return;
    WindowPart& part = realm.part<WindowPart>();
    if (!part.module_graph) return;

    JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
    if (realm.intrinsics) JsIntrinsics::set_current(realm.intrinsics);
    struct RestoreIntrinsics {
        JsIntrinsics* prev;
        ~RestoreIntrinsics() { JsIntrinsics::set_current(prev); }
    } restore_guard{prev_intrinsics};

    std::shared_ptr<Document> doc = realm.document;
    ModuleEvalResult result;
    bool subscribed_pending = false;
    {
        JsScriptScope script_scope;
        if (!is_external && before) before(src_or_source);
        auto previous_current = doc->current_script();
        // HTML §4.12.1.1: `document.currentScript` is always null during module evaluation.
        doc->set_current_script(nullptr);
        if (is_external) {
            result = part.module_graph->evaluate_external(src_or_source, context);
        } else {
            result = part.module_graph->evaluate_inline(src_or_source, context.base_url, context);
        }
        if (realm.alive && realm.document == doc) {
            doc->set_current_script(previous_current);
        }
        if (result.status == ModuleEvalStatus::AbruptCompletion) {
            js_report_uncaught(result.error);
        } else if (result.status == ModuleEvalStatus::Pending) {
            auto eval_data = Promise::state_of(result.evaluation_promise);
            if (eval_data) {
                // Attach before script_scope exits and drains microtasks so an
                // immediately-settled rejection is handled once via
                // js_report_uncaught rather than also firing unhandledrejection.
                eval_data->handled = true;
                subscribed_pending = true;
                const bool delayed_load = realm.alive && realm.document == doc && !part.load_fired;
                if (delayed_load) ++part.delaying_load_count;
                const uint64_t realm_id = realm.id;
                std::weak_ptr<Document> weak_doc = doc;
                Promise::subscribe(
                    eval_data,
                    [realm_id, weak_doc, script, is_external, delayed_load](bool rejected, const JsValue& value) {
                        Realm* r = find_realm(realm_id);
                        if (!r || !r->alive || !r->document) return;
                        auto orig_doc = weak_doc.lock();
                        if (!orig_doc || r->document != orig_doc) return;

                        JsIntrinsics* prev = &JsIntrinsics::get();
                        if (r->intrinsics) JsIntrinsics::set_current(r->intrinsics);
                        struct Restore {
                            JsIntrinsics* p;
                            ~Restore() { JsIntrinsics::set_current(p); }
                        } restore_guard{prev};

                        if (rejected) {
                            JsScriptScope err_scope;
                            js_report_uncaught(value);
                        }
                        if (is_external && r->alive && r->document == orig_doc) {
                            JsScriptScope event_scope;
                            fire(*r, *script, "load");
                        }
                        if (delayed_load && r->alive && r->document == orig_doc) {
                            WindowPart& p = r->part<WindowPart>();
                            if (p.delaying_load_count > 0) --p.delaying_load_count;
                            finish_window_load_if_ready(*r);
                        }
                    });
            }
        }
    }

    if (subscribed_pending) return;
    if (!realm.alive || realm.document != doc) return;
    if (result.status == ModuleEvalStatus::FetchFailed) {
        JsScriptScope event_scope;
        fire(realm, *script, "error");
    } else if (is_external) {
        JsScriptScope event_scope;
        fire(realm, *script, "load");
    }
}

void schedule_async_module_script(Realm& realm, const std::shared_ptr<Element>& script,
                                  bool is_external, std::string src_or_source,
                                  ResourceRequestContext context) {
    if (!realm.alive || !realm.document || !script) return;
    WindowPart& part = realm.part<WindowPart>();
    if (!part.module_graph) return;

    const bool delayed_load = !part.load_fired;
    if (delayed_load) ++part.delaying_load_count;

    const uint64_t realm_id = realm.id;
    std::weak_ptr<Document> weak_doc = realm.document;

    EventLoop::default_loop().post_task([realm_id, weak_doc, script, is_external,
                                         src_or_source = std::move(src_or_source),
                                         context = std::move(context),
                                         delayed_load]() {
        Realm* r = find_realm(realm_id);
        if (!r || !r->alive || !r->document) return;
        auto orig_doc = weak_doc.lock();
        if (!orig_doc || r->document != orig_doc) return;

        execute_module_script(*r, script, is_external, src_or_source, context, nullptr);

        if (delayed_load && r->alive && r->document == orig_doc) {
            WindowPart& p = r->part<WindowPart>();
            if (p.delaying_load_count > 0) --p.delaying_load_count;
            finish_window_load_if_ready(*r);
        }
    });
}

void run_inserted_script(Realm& realm, Element& script) {
    if (!script.script_object() || !realm.document) return;
    JsValue object = wrap(realm, script);
    if (!slot(object, "runnable")) return;          // from markup, or it has run already
    const ScriptElementKind kind = classify_script_element(script);
    if (kind == ScriptElementKind::Unsupported) return;

    if (kind == ScriptElementKind::ImportMap) {
        // The map is inline text — a `src` map is not fetched — and, like
        // an inline module, may still be given text and register then.
        std::string source;
        for (const auto& child : script.children()) {
            if (child->is_text()) source += character_data(*child);
        }
        if (source.empty()) return;
        clear_slot(object, "runnable");
        if (document_of(realm, script) != realm.document) return;
        register_import_map(realm, *realm.document, source);
        return;
    }

    if (kind == ScriptElementKind::Module) {
        // HTML §4.12.1.1: `nomodule` is ignored on module scripts; dynamically
        // inserted module scripts (both external and inline) always queue a task.
        if (script.has_attribute("src")) {
            clear_slot(object, "runnable");
            WindowPart& part = realm.part<WindowPart>();
            if (!part.module_graph || document_of(realm, script) != realm.document) return;
            const std::string raw_src = strip_ascii_space(script.get_attribute("src"));
            ResourceRequestContext context = make_module_request_context(realm, *realm.document, script);
            schedule_async_module_script(realm, shared(script), /*is_external=*/true, raw_src, std::move(context));
            return;
        }
        std::string source;
        for (const auto& child : script.children()) {
            if (child->is_text()) source += character_data(*child);
        }
        if (source.empty()) return;                 // it may still be given text and run then
        clear_slot(object, "runnable");
        WindowPart& part = realm.part<WindowPart>();
        if (!part.module_graph || document_of(realm, script) != realm.document) return;
        ResourceRequestContext context = make_module_request_context(realm, *realm.document, script);
        schedule_async_module_script(realm, shared(script), /*is_external=*/false, std::move(source), std::move(context));
        return;
    }

    if (script.has_attribute("src")) {
        clear_slot(object, "runnable");
        if (script.has_attribute("nomodule")) return;
        if (script.has_attribute("for") && script.has_attribute("event")) return;
        const std::string raw_src = strip_ascii_space(script.get_attribute("src"));
        Realm* r = &realm;
        std::shared_ptr<Element> script_ref = shared(script);
        if (raw_src.empty()) {
            EventLoop::default_loop().post_task([r, object]() {
                if (r->alive) fire(*r, object, "error");
            });
            return;
        }
        ResourceRequestContext context;
        context.document_url = realm.document->url();
        context.base_url = context.document_url;
        Url base;
        if (document_base_url(realm, *realm.document, base)) {
            context.base_url = base.href();
        }
        context.mode = script.has_attribute("crossorigin") ? RequestMode::Cors : RequestMode::NoCors;
        if (context.mode == RequestMode::Cors &&
            ascii_lower(strip_ascii_space(script.get_attribute("crossorigin"))) == "use-credentials") {
            context.include_credentials = true;
        }
        const std::string attr_charset = script.get_attribute("charset");
        EventLoop::default_loop().post_task([r, object, script_ref, raw_src, context, attr_charset]() {
            if (!r->alive || !r->document) return;
            const std::string resolved_src = ResourceLoader::resolve_url(context.base_url, raw_src);
            if (!resolved_src.empty() && !r->document->csp().empty()) {
                std::vector<CspViolation> violations;
                const bool allowed = r->document->csp().allows_url("script-src-elem", resolved_src, r->document->url(),
                                                                   script_ref->get_attribute("nonce"), &violations,
                                                                   /*parser_inserted=*/false);
                dispatch_csp_violations(*r, violations);
                if (!allowed) {
                    fire(*r, object, "error");
                    return;
                }
            }
            ResourceResponse resp = ResourceLoader::load_for_page(raw_src, context);
            if (!resp.success) {
                if (r->alive) fire(*r, object, "error");
                return;
            }
            std::string chosen_charset;
            MimeType mime;
            if (MimeType::parse(resp.content_type, mime)) {
                if (const std::string* cs = mime.parameter("charset")) {
                    chosen_charset = encoding_name_for_label(*cs);
                }
            }
            if (chosen_charset.empty()) {
                chosen_charset = encoding_name_for_label(attr_charset);
            }
            if (chosen_charset.empty() && r->document) {
                chosen_charset = r->document->character_set();
            }
            const std::string source = decode_text(resp.body, chosen_charset);
            WindowPart& part = r->part<WindowPart>();
            if (part.run_script && document_of(*r, *script_ref) == r->document) {
                auto previous = r->document->current_script();
                r->document->set_current_script(script_ref);
                std::optional<JsInterpreter::ScriptOrModuleScope> script_scope;
                if (auto* interp = static_cast<JsInterpreter*>(find_interpreter_for_realm(r->id))) {
                    script_scope.emplace(
                        *interp,
                        JsInterpreter::ScriptOrModuleRecord{
                            true, !resp.url.empty() ? resp.url : context.base_url,
                            context.include_credentials, false});
                }
                part.run_script(source);
                script_scope.reset();
                if (r->alive && r->document) r->document->set_current_script(previous);
            }
            if (r->alive) fire(*r, object, "load");
        });
        return;
    }
    std::string source;
    for (const auto& child : script.children()) {
        if (child->is_text()) source += character_data(*child);
    }
    if (source.empty()) return;                     // it may still be given text and run then
    clear_slot(object, "runnable");
    if (script.has_attribute("nomodule")) return;
    if (script.has_attribute("for") && script.has_attribute("event")) return;
    WindowPart& part = realm.part<WindowPart>();
    if (!part.run_script || document_of(realm, script) != realm.document) return;
    auto previous = realm.document->current_script();
    realm.document->set_current_script(shared(script));
    std::optional<JsInterpreter::ScriptOrModuleScope> inline_scope;
    if (auto* interp = static_cast<JsInterpreter*>(find_interpreter_for_realm(realm.id))) {
        std::string inline_base = realm.document->url();
        if ((inline_base == "about:srcdoc" || inline_base == "about:blank") &&
            !realm.document->inherited_origin_url().empty() && !realm.document->has_opaque_origin()) {
            inline_base = realm.document->inherited_origin_url();
        }
        Url base;
        if (document_base_url(realm, *realm.document, base)) {
            inline_base = base.href();
        }
        const bool include_creds =
            script.has_attribute("crossorigin") &&
            ascii_lower(strip_ascii_space(script.get_attribute("crossorigin"))) == "use-credentials";
        inline_scope.emplace(
            *interp,
            JsInterpreter::ScriptOrModuleRecord{true, std::move(inline_base), include_creds, false});
    }
    part.run_script(source);
    inline_scope.reset();
    if (realm.alive && realm.document) realm.document->set_current_script(previous);
}

namespace {

void finish_window_load_if_ready(Realm& realm) {
    if (!realm.alive || !realm.document || !realm.window.is_object()) return;
    WindowPart& part = realm.part<WindowPart>();
    if (part.load_fired || !part.pending_window_load || part.delaying_load_count > 0) return;
    part.pending_window_load = false;
    part.load_fired = true;

    JsIntrinsics* prev = &JsIntrinsics::get();
    if (realm.intrinsics) JsIntrinsics::set_current(realm.intrinsics);
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};

    JsValue document = wrap(realm, realm.document);
    if (realm.document->ready_state() != "complete") {
        realm.document->set_ready_state("complete");
        fire(realm, document, "readystatechange");
    }
    dispatch(realm, realm.window, make_event(realm, "Event", "load", false, false), true, &document);
    dispatch(realm, realm.window,
             make_event(realm, "PageTransitionEvent", "pageshow", false, false, {{"persisted", boolean(false)}}), true, &document);

    if (part.on_window_load_complete) {
        auto cb = std::move(part.on_window_load_complete);
        cb();
    }
}

void release_parent_load_delay(Realm& parent_realm, ChildFrameEntry& entry) {
    if (!entry.delaying_parent_load) return;
    entry.delaying_parent_load = false;
    WindowPart& parent_part = parent_realm.part<WindowPart>();
    if (parent_part.delaying_load_count > 0) --parent_part.delaying_load_count;
    finish_window_load_if_ready(parent_realm);
}

struct IframeSandboxFlags {
    bool sandboxed{false};
    bool allow_scripts{true};
    bool allow_same_origin{true};
};

IframeSandboxFlags parse_iframe_sandbox(const Element& iframe) {
    IframeSandboxFlags flags;
    const std::string* raw = iframe.attribute("sandbox");
    if (!raw) return flags;
    flags.sandboxed = true;
    flags.allow_scripts = false;
    flags.allow_same_origin = false;
    for (const std::string& tok : split_tokens(*raw)) {
        const std::string lower = ascii_lower(tok);
        if (lower == "allow-scripts") flags.allow_scripts = true;
        else if (lower == "allow-same-origin") flags.allow_same_origin = true;
    }
    return flags;
}

void init_iframe_document_context(Realm& parent_realm, Element& iframe, Document& child_doc,
                                  const IframeSandboxFlags& sandbox) {
    float vw = 300.0f;
    float vh = 150.0f;
    long parsed_dim = 0;
    if (const std::string* w = iframe.attribute("width"); w && parse_html_integer(*w, parsed_dim) && parsed_dim >= 0) {
        vw = static_cast<float>(parsed_dim);
    }
    if (const std::string* h = iframe.attribute("height"); h && parse_html_integer(*h, parsed_dim) && parsed_dim >= 0) {
        vh = static_cast<float>(parsed_dim);
    }
    child_doc.set_viewport_size(vw, vh);

    if (!sandbox.allow_same_origin || (parent_realm.document && parent_realm.document->has_opaque_origin())) {
        child_doc.set_opaque_origin(true);
    }
    if (parent_realm.document) {
        child_doc.set_parent_document(parent_realm.document);
        if (auto frame_el = std::dynamic_pointer_cast<Element>(iframe.weak_from_this().lock())) {
            parent_realm.document->register_frame_element(frame_el);
        }
        const std::string& pu = parent_realm.document->url();
        const std::string origin_src =
            ((pu == "about:blank" || pu == "about:srcdoc" || pu.rfind("data:", 0) == 0) &&
             !parent_realm.document->inherited_origin_url().empty())
                ? parent_realm.document->inherited_origin_url()
                : pu;
        if (!child_doc.has_opaque_origin()) {
            child_doc.set_inherited_origin_url(origin_src);
        }
        Url base;
        if (document_base_url(parent_realm, iframe, base)) {
            child_doc.set_fallback_base_url(base.href());
        }
    }
}

std::shared_ptr<Document> create_blank_frame_document(Realm& parent_realm, Element& iframe,
                                                      const IframeSandboxFlags& sandbox,
                                                      const std::string& blank_url = "about:blank") {
    auto doc = std::make_shared<Document>();
    doc->set_url(blank_url);
    init_iframe_document_context(parent_realm, iframe, *doc, sandbox);
    HtmlParser::parse_into(doc, "", false, nullptr);
    for (const auto& ch : doc->children()) ch->set_owner_document(doc);
    doc->install_default_layout_updater();
    return doc;
}

// `navigation_url` is an already-resolved Location navigation. It deliberately
// does not write the iframe's `src` attribute: an iframe can be navigated by
// its WindowProxy without changing the markup that created it.
void schedule_iframe_navigation(Realm& parent_realm, Element& iframe, bool initial_insertion,
                                std::string navigation_url = {}, std::string navigation_method = {},
                                std::string navigation_body = {}, std::string navigation_content_type = {}) {
    WindowPart& parent_part = parent_realm.part<WindowPart>();
    auto it = parent_part.child_frames.find(&iframe);
    if (it == parent_part.child_frames.end() || !it->second.interpreter) return;
    ChildFrameEntry& entry = it->second;

    const uint64_t gen = ++entry.navigation_generation;
    if (!entry.delaying_parent_load) {
        entry.delaying_parent_load = true;
        ++parent_part.delaying_load_count;
    }

    const uint64_t parent_id = parent_realm.id;
    std::weak_ptr<Element> weak_iframe = shared(iframe);

    EventLoop::default_loop().post_task([parent_id, weak_iframe, gen, initial_insertion,
                                         navigation_url = std::move(navigation_url),
                                         navigation_method = std::move(navigation_method),
                                         navigation_body = std::move(navigation_body),
                                         navigation_content_type = std::move(navigation_content_type)]() {
        Realm* pr = find_realm(parent_id);
        if (!pr || !pr->alive || !pr->document) return;
        auto iframe_ptr = weak_iframe.lock();
        if (!iframe_ptr) return;
        WindowPart& ppart = pr->part<WindowPart>();
        auto found = ppart.child_frames.find(iframe_ptr.get());
        if (found == ppart.child_frames.end() || !found->second.interpreter || found->second.navigation_generation != gen) {
            return;
        }
        if (!iframe_ptr->is_connected() || document_of(*pr, *iframe_ptr) != pr->document) {
            release_parent_load_delay(*pr, found->second);
            return;
        }

        const IframeSandboxFlags sandbox = parse_iframe_sandbox(*iframe_ptr);
        std::shared_ptr<JsInterpreter> child_interp = found->second.interpreter;

        // Install completion hook so child window load fires BEFORE iframe load,
        // and iframe load fires BEFORE parent window load.
        Realm& child_realm = child_interp->dom_realm();
        child_realm.part<WindowPart>().on_window_load_complete = [parent_id, weak_iframe, gen]() {
            Realm* pr_inner = find_realm(parent_id);
            if (!pr_inner || !pr_inner->alive) return;
            auto el = weak_iframe.lock();
            if (!el) return;
            WindowPart& pp = pr_inner->part<WindowPart>();
            auto f = pp.child_frames.find(el.get());
            if (f == pp.child_frames.end() || f->second.navigation_generation != gen) return;

            if (el->is_connected() && document_of(*pr_inner, *el) == pr_inner->document) {
                JsIntrinsics* prev = &JsIntrinsics::get();
                if (pr_inner->intrinsics) JsIntrinsics::set_current(pr_inner->intrinsics);
                struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};
                JsScriptScope scope;
                fire(*pr_inner, *el, "load");
            }
            // Re-lookup in case `iframe.onload` removed or re-navigated `el`.
            if (!pr_inner->alive) return;
            auto f_after = pr_inner->part<WindowPart>().child_frames.find(el.get());
            if (f_after != pr_inner->part<WindowPart>().child_frames.end() &&
                f_after->second.navigation_generation == gen) {
                release_parent_load_delay(*pr_inner, f_after->second);
            }
        };

        // 1. A direct Location navigation wins over the markup's srcdoc/src.
        // Otherwise `srcdoc` takes precedence over `src` whenever present.
        const std::string* srcdoc = navigation_url.empty() ? iframe_ptr->attribute("srcdoc") : nullptr;
        if (srcdoc) {
            if (sandbox.allow_scripts) found->second.exposed = true;
            const std::string markup = *srcdoc;
            auto new_doc = std::make_shared<Document>();
            new_doc->set_url("about:srcdoc");
            init_iframe_document_context(*pr, *iframe_ptr, *new_doc, sandbox);
            iframe_ptr->set_content_document(new_doc);
            // `navigate_document()` resets per-document load state. Preserve
            // the completion hook installed above across that reset so the
            // iframe and parent load ordering remains the same as other frame
            // navigation paths.
            auto saved_cb = std::move(child_realm.part<WindowPart>().on_window_load_complete);
            child_interp->navigate_document(new_doc);
            child_interp->dom_realm().part<WindowPart>().on_window_load_complete = std::move(saved_cb);
            child_interp->load_page(markup, sandbox.allow_scripts);
            child_interp->notify_document_loaded();
            return;
        }

        // 2. Determine the target URL. A direct Location navigation is already
        // absolute; markup uses `src` (missing or empty `src=""` is about:blank).
        const std::string* src_attr = iframe_ptr->attribute("src");
        const std::string raw_src = !navigation_url.empty() ? navigation_url
            : (src_attr ? strip_ascii_space(*src_attr) : std::string());
        Url target_url;
        bool is_about_blank = raw_src.empty();
        if (!is_about_blank) {
            if (!parse_url(*pr, *iframe_ptr, raw_src, target_url)) {
                is_about_blank = true;
            } else if (target_url.scheme == "about" && target_url.pathname() == "blank") {
                is_about_blank = true;
            }
        }
        if (!is_about_blank && !pr->document->csp().empty()) {
            std::vector<CspViolation> violations;
            const bool allowed = pr->document->csp().allows_url("frame-src", target_url.href(), pr->document->url(),
                                                                iframe_ptr->get_attribute("nonce"), &violations);
            dispatch_csp_violations(*pr, violations);
            if (!allowed) {
                release_parent_load_delay(*pr, found->second);
                return;
            }
        }

        if (is_about_blank) {
            const std::string blank_href = (!raw_src.empty() && target_url.scheme == "about")
                                               ? target_url.href()
                                               : std::string("about:blank");
            if (initial_insertion) {
                if (child_interp->document() && child_interp->document()->url() != blank_href) {
                    child_interp->document()->set_url(blank_href);
                }
                // HTML Standard §4.8.5: initial insertion with no `src` or `src=""`
                // completes synchronously without firing a redundant navigation,
                // EXCEPT dynamic `appendChild(iframe)` still fires `load` on `iframe`
                // in browsers (`Comment-Text-constructor.js`)! Firing `notify_document_loaded()`
                // triggers `on_window_load_complete` -> `iframe` `load` -> releases parent delay!
                child_interp->notify_document_loaded();
                return;
            }
            auto blank_doc = create_blank_frame_document(*pr, *iframe_ptr, sandbox, blank_href);
            iframe_ptr->set_content_document(blank_doc);
            auto saved_cb = std::move(child_realm.part<WindowPart>().on_window_load_complete);
            child_interp->navigate_document(blank_doc);
            child_interp->dom_realm().part<WindowPart>().on_window_load_complete = std::move(saved_cb);
            child_interp->notify_document_loaded();
            return;
        }

        if (target_url.scheme == "javascript") {
            if (sandbox.allow_scripts && same_effective_origin(*pr, child_realm)) {
                found->second.exposed = true;
                std::string code_pct = target_url.pathname() + target_url.search();
                // Evaluate javascript: URL in child realm; if result is string, replace document.
                JsIntrinsics* prev = &JsIntrinsics::get();
                JsIntrinsics::set_current(&child_interp->intrinsics());
                auto hex_val = [](char c) -> int {
                    if (c >= '0' && c <= '9') return c - '0';
                    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                    return -1;
                };
                std::string decoded_js;
                decoded_js.reserve(code_pct.size());
                for (std::size_t i = 0; i < code_pct.size(); ++i) {
                    if (code_pct[i] == '%' && i + 2 < code_pct.size()) {
                        const int hi = hex_val(code_pct[i + 1]);
                        const int lo = hex_val(code_pct[i + 2]);
                        if (hi >= 0 && lo >= 0) {
                            decoded_js.push_back(static_cast<char>((hi << 4) | lo));
                            i += 2;
                            continue;
                        }
                    }
                    decoded_js.push_back(code_pct[i]);
                }
                JsValue res = child_interp->eval_ast(decoded_js);
                JsIntrinsics::set_current(prev);
                if (res.type == JsType::String) {
                    auto js_doc = std::make_shared<Document>();
                    js_doc->set_url(child_interp->document() ? child_interp->document()->url() : "about:blank");
                    init_iframe_document_context(*pr, *iframe_ptr, *js_doc, sandbox);
                    iframe_ptr->set_content_document(js_doc);
                    auto saved_cb = std::move(child_realm.part<WindowPart>().on_window_load_complete);
                    child_interp->navigate_document(js_doc);
                    child_interp->dom_realm().part<WindowPart>().on_window_load_complete = std::move(saved_cb);
                    child_interp->load_page(res.string_val.str(), sandbox.allow_scripts);
                }
            }
            child_interp->notify_document_loaded();
            return;
        }

        // 3. Fetch HTTP(S), data:, or allowed local file: document.
        ResourceRequestContext ctx;
        if (pr->document && !pr->document->has_opaque_origin()) {
            const std::string& pu = pr->document->url();
            ctx.document_url = ((pu == "about:blank" || pu == "about:srcdoc" || pu.rfind("data:", 0) == 0) &&
                                !pr->document->inherited_origin_url().empty())
                                   ? pr->document->inherited_origin_url()
                                   : pu;
        }
        ctx.base_url = ctx.document_url;
        ctx.mode = RequestMode::NoCors;
        // The iframe's navigation is a page load of its own: it sends a
        // `Referer` from the parent document, under the iframe's own
        // `referrerpolicy` attribute when it names one, else the parent's
        // policy (Phase 919).
        ctx.send_referrer = true;
        ctx.referrer_url = ctx.document_url;
        if (pr->document) {
            ctx.referrer_policy = Document::element_referrer_policy(*iframe_ptr, *pr->document);
        }

        const std::string fetch_href = target_url.href(true);
        std::string fetch_method = navigation_method.empty() ? std::string("GET") : navigation_method;
        std::unordered_map<std::string, std::string> fetch_headers;
        if (!navigation_content_type.empty()) fetch_headers["Content-Type"] = navigation_content_type;
        std::string method_upper = fetch_method;
        for (char& c : method_upper) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        ResourceResponse resp = ResourceLoader::load_for_page(fetch_href, ctx, method_upper, fetch_headers, navigation_body);
        auto saved_cb = std::move(child_realm.part<WindowPart>().on_window_load_complete);

        if (!resp.network_ok) {
            auto err_doc = create_blank_frame_document(*pr, *iframe_ptr, sandbox, "about:blank");
            err_doc->set_opaque_origin(true);
            iframe_ptr->set_content_document(err_doc);
            child_interp->navigate_document(err_doc);
            child_interp->dom_realm().part<WindowPart>().on_window_load_complete = std::move(saved_cb);
            child_interp->notify_document_loaded();
            return;
        }

        std::string final_url = resp.url.empty() ? target_url.href() : resp.url;
        if (target_url.has_fragment && resp.url == target_url.href(true)) {
            final_url += "#" + target_url.fragment;
        }

        auto new_doc = std::make_shared<Document>();
        new_doc->set_url(final_url);
        // The frame's `document.referrer` is what its navigation carried,
        // worked out by the policy above (Phase 919).
        new_doc->set_referrer_url(ResourceLoader::referrer_for_request(
            ctx.referrer_url, final_url, ctx.referrer_policy));
        init_iframe_document_context(*pr, *iframe_ptr, *new_doc, sandbox);
        if (sandbox.allow_scripts) found->second.exposed = true;
        iframe_ptr->set_content_document(new_doc);
        child_interp->navigate_document(new_doc);
        child_interp->dom_realm().part<WindowPart>().on_window_load_complete = std::move(saved_cb);

        MimeType mime;
        const bool parsed_mime = MimeType::parse(resp.content_type, mime);
        std::string charset_label;
        if (parsed_mime) {
            if (const std::string* cs = mime.parameter("charset")) charset_label = *cs;
        }
        if (parsed_mime && mime.is_xml()) {
            child_interp->load_xml_page(resp.body, mime.essence(), sandbox.allow_scripts, nullptr, charset_label);
        } else {
            std::string fallback_cs = "UTF-8";
            if (pr->document && same_effective_origin(*pr, child_interp->dom_realm())) {
                const std::string& parent_cs = pr->document->character_set();
                if (!parent_cs.empty() &&
                    parent_cs != "UTF-16BE" &&
                    parent_cs != "UTF-16LE" &&
                    parent_cs != "replacement") {
                    fallback_cs = parent_cs;
                }
            }
            std::string resolved_cs;
            bool encoding_certain = false;
            const std::string html_text = HtmlParser::decode_bytes(resp.body, charset_label, fallback_cs,
                                                                   &resolved_cs, &encoding_certain);
            new_doc->set_character_set(resolved_cs);
            new_doc->set_encoding_confidence_certain(encoding_certain);
            child_interp->load_page(html_text, sandbox.allow_scripts, nullptr, &resp.body, charset_label);
        }
        child_interp->notify_document_loaded();
    });
}

bool request_child_frame_navigation(Realm& child, const Url& target) {
    WindowPart* child_part = child.find_part<WindowPart>();
    if (!child_part || child_part->parent_realm_id == 0) return false;
    Realm* parent = find_realm(child_part->parent_realm_id);
    auto iframe = child_part->frame_element.lock();
    if (!parent || !parent->alive || !parent->document || !iframe || !iframe->is_connected() ||
        document_of(*parent, *iframe) != parent->document) {
        return false;
    }
    WindowPart* parent_part = parent->find_part<WindowPart>();
    if (!parent_part) return false;
    auto found = parent_part->child_frames.find(iframe.get());
    if (found == parent_part->child_frames.end() || !found->second.interpreter ||
        &found->second.interpreter->dom_realm() != &child) {
        return false;
    }
    schedule_iframe_navigation(*parent, *iframe, false, target.href());
    return true;
}

bool request_child_frame_navigation(Realm& child, const Url& target, const std::string& method,
                                    const std::string& body, const std::string& content_type) {
    WindowPart* child_part = child.find_part<WindowPart>();
    if (!child_part || child_part->parent_realm_id == 0) return false;
    Realm* parent = find_realm(child_part->parent_realm_id);
    auto iframe = child_part->frame_element.lock();
    if (!parent || !parent->alive || !parent->document || !iframe || !iframe->is_connected() ||
        document_of(*parent, *iframe) != parent->document) {
        return false;
    }
    WindowPart* parent_part = parent->find_part<WindowPart>();
    if (!parent_part) return false;
    auto found = parent_part->child_frames.find(iframe.get());
    if (found == parent_part->child_frames.end() || !found->second.interpreter ||
        &found->second.interpreter->dom_realm() != &child) {
        return false;
    }
    schedule_iframe_navigation(*parent, *iframe, false, target.href(), method, body, content_type);
    return true;
}

} // namespace

void fire_load_events(Realm& realm) {
    if (!realm.alive || !realm.document || !realm.window.is_object()) return;
    WindowPart& part = realm.part<WindowPart>();
    if (part.detached || part.load_fired) return;

    JsIntrinsics* prev = &JsIntrinsics::get();
    if (realm.intrinsics) JsIntrinsics::set_current(realm.intrinsics);
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};

    if (!part.dcl_fired) {
        part.dcl_fired = true;
        JsValue document = wrap(realm, realm.document);
        if (realm.document->ready_state() != "interactive" && realm.document->ready_state() != "complete") {
            realm.document->set_ready_state("interactive");
            fire(realm, document, "readystatechange");
        }
        fire(realm, document, "DOMContentLoaded", true, false);
    }

    part.pending_window_load = true;
    finish_window_load_if_ready(realm);
}

namespace {

bool handle_uncaught(const JsValue& value) {
    // The global an uncaught error is reported to is that of the code that
    // raised it (HTML's "report an exception", whose incumbent settings object
    // is the throwing code's), and since Phase 1530 a call's realm guard has
    // already given the caller's realm back by the time this runs: the realm
    // the stack was unwound to is not it. `JsThrow` carries it.
    JsIntrinsics* raised_in = js_reported_error_realm();
    if (!js_intrinsics_alive(raised_in)) raised_in = nullptr;
    JsIntrinsics& intrinsics = raised_in ? *raised_in : JsIntrinsics::get();
    if (!intrinsics.dom_realm) return false;
    Realm& realm = *static_cast<Realm*>(intrinsics.dom_realm);
    return report_exception(realm, value);
}

} // namespace

void attach_window(Realm& realm, const JsValue& global, const std::shared_ptr<Document>& document,
                   const std::shared_ptr<JsEnvironment>& scope) {
    realm.window = global;
    realm.document = document;
    realm.global_scope = scope;
    JsObject* cell = global.object_val;
    cell->prototype = realm.proto("Window");
    auto exotic = std::make_shared<WindowExotic>();
    exotic->realm = &realm;
    cell->exotic = exotic;

    // Web IDL §3.6.3: the members of a [Global] interface are own properties
    // of the instance, and its prototype carries nothing but `constructor`
    // and `@@toStringTag`. The interface setup ran before this object
    // existed and left the members on the prototype — where a delete of the
    // instance's own name left the prototype still answering it:
    // `delete globalThis.document` answered `true` and `document` kept
    // resolving, the property and the binding come apart. Move every member
    // onto the object (getter, setter and attributes intact), and take the
    // members the global scope also holds as bindings off the record: with
    // a binding and an own property both live, the delete removed the
    // binding and the property stayed.
    if (JsObject* proto = cell->prototype) {
        bool members_on_proto = false;
        for (const auto& entry : proto->properties) {
            if (entry.first != "constructor" && entry.first.rfind("@@", 0) != 0) {
                members_on_proto = true;
                break;
            }
        }
        // Navigating reuses this realm and this object while clearing its
        // properties, and the first window already took the prototype's
        // members — so a fresh set is asked of the interface setup, which
        // defines members and nothing else. The scratch prototype is rooted
        // for the scope of the setup: the member functions it makes are
        // allocations, and an allocation can collect.
        JsObject* source = proto;
        JsValue scratch_root;
        const InterfaceDef* def = find_interface("Window");
        if (!members_on_proto && def && def->setup) {
            JsObject* scratch = Heap::default_heap().allocate_object();
            scratch_root = JsValue::make_object(scratch);
            Iface scratch_iface(realm, *def, scratch, realm.ctor("Window"));
            def->setup(scratch_iface);
            source = scratch;
        }
        for (auto it = source->properties.begin(); it != source->properties.end();) {
            const std::string name = it->first;
            const JsValue value = it->second;
            const std::shared_ptr<JsValue> setter = it->setter;
            const uint8_t flags = it->flags;
            ++it;
            // The prototype's own `constructor` and its `@@toStringTag` stay,
            // as Web IDL has it; a name the object already owns (`location`,
            // defined just below, `crypto` from the interface build) keeps
            // the definition it has and loses the prototype's.
            if (name == "constructor" || name.rfind("@@", 0) == 0) continue;
            if (!cell->properties.count(name)) {
                auto& slot = cell->properties.entry(name);
                slot.second = value;
                slot.setter = setter;
                slot.flags = static_cast<uint8_t>(flags | PropertyMap::FromGlobalInterface);
                if (flags & PropertyMap::Accessor) cell->has_accessors = true;
            }
            source->properties.erase(name);
        }
        if (auto scope = realm.global_scope.lock()) {
            scope->remove_own("globalThis");
            scope->remove_own("self");
            scope->remove_own("window");
        }
        // §7.2.2 makes `window`, `document`, `location` and `top`
        // [LegacyUnforgeable]: own accessors of the instance that neither a
        // delete nor a define may remove. Their entries keep the interface's
        // attributes (getter, and for `location` the navigating setter) but
        // lose the Configurable bit.
        for (const char* name : {"window", "document", "location", "top"}) {
            if (auto it = cell->properties.find(name);
                it != cell->properties.end() && (it->flags & PropertyMap::Accessor)) {
                it->flags = static_cast<uint8_t>(it->flags & ~PropertyMap::Configurable);
                cell->has_accessors = true;
            }
        }
    }

    WindowPart& part = realm.part<WindowPart>();
    detach_all_child_frames(realm);
    part.history.clear();
    part.history_index = 0;
    part.ids.clear();
    part.ids_version = 0;
    part.dcl_fired = false;
    part.load_fired = false;
    part.pending_window_load = false;
    part.detached = false;
    part.delaying_load_count = 0;
    part.on_window_load_complete = nullptr;
    part.module_graph.reset();
    part.child_frames.clear();
    part.available_images.clear();
    part.delaying_image_loads.clear();
    if (part.parent_realm_id == 0) part.detached_frames.clear();
    if (document) {
        document->set_has_window(true);
        document->set_browsing_realm_id(realm.id);
        // From here on the address is kept as a URL writes itself:
        // "HTTP://Example.test" is "http://example.test/".
        Url address;
        if (Url::parse(document->url(), nullptr, address)) document->set_url(address.href());
        part.history.push_back({document->url(), null()});
        // `location` belongs to the document object itself, where a page
        // cannot replace it.
        JsValue object = wrap(realm, document);
        define_accessor_value(object.object_val, "location",
            make_function(realm, "location", 0, [](Realm&, Args) -> JsValue {
                auto& d = static_cast<Document&>(
                    Iface::receiver([](const Node& n) { return n.is_document(); }, "Document"));
                Realm* view = browsing_realm_of(d);
                return (view && view->window.is_object()) ? view->window.get_property("location") : null();
            }),
            make_function(realm, "location", 1, [](Realm&, Args args) -> JsValue {
                auto& d = static_cast<Document&>(
                    Iface::receiver([](const Node& n) { return n.is_document(); }, "Document"));
                if (Realm* view = browsing_realm_of(d)) navigate_to(*view, js_arg(args, 0), false);
                return undefined();
            }));
    }
    js_uncaught_handler = &handle_uncaught;
}

Realm* browsing_realm_of(const Document& document) {
    Realm* r = find_realm(document.browsing_realm_id());
    if (!r || !r->alive || r->document.get() != &document || !r->window.is_object()) return nullptr;
    if (const WindowPart* part = r->find_part<WindowPart>(); part && part->detached) return nullptr;
    return r;
}

bool same_effective_origin(const Realm& a, const Realm& b) {
    if (&a == &b) return true;
    if (!a.document || !b.document) return false;
    if (a.document->has_opaque_origin() || b.document->has_opaque_origin()) return false;
    auto eff_str = [](const Document& d) -> const std::string& {
        const std::string& u = d.url();
        if ((u == "about:blank" || u == "about:srcdoc" || u.rfind("data:", 0) == 0) &&
            !d.inherited_origin_url().empty()) {
            return d.inherited_origin_url();
        }
        return u;
    };
    const std::string& ua = eff_str(*a.document);
    const std::string& ub = eff_str(*b.document);
    if (ua == ub) return true;
    Url pa, pb;
    if (!Url::parse(ua, nullptr, pa) || !Url::parse(ub, nullptr, pb)) return false;
    if (pa.scheme == "file" && pb.scheme == "file") return true;
    const std::string oa = pa.origin();
    return oa != "null" && oa == pb.origin();
}

void note_iframe_connected(Realm& realm, Element& iframe, bool connected) {
    if (!realm.alive) return;
    WindowPart& part = realm.part<WindowPart>();

    if (!connected) {
        auto it = part.child_frames.find(&iframe);
        if (it == part.child_frames.end()) return;
        const bool was_delaying = it->second.delaying_parent_load;
        ChildFrameEntry entry = std::move(it->second);
        part.child_frames.erase(it);
        iframe.set_content_document(nullptr);
        detach_child_frame_entry(root_keeper_realm(realm), entry);
        if (was_delaying) {
            if (part.delaying_load_count > 0) --part.delaying_load_count;
            finish_window_load_if_ready(realm);
        }
        return;
    }

    // Only an `<iframe>` connected to an active browsing-context Document gets a
    // nested browsing context (never inside `<template>`, `DOMParser`, or a
    // detached frame's retained document).
    if (part.detached || !realm.window.is_object() || !realm.document || !iframe.is_connected()) return;
    if (browsing_realm_of(*realm.document) != &realm) return;
    if (document_of(realm, iframe) != realm.document) return;
    if (part.frame_depth >= kMaxNestedFrameDepth) return;
    if (part.child_frames.count(&iframe) != 0) return;

    const IframeSandboxFlags sandbox = parse_iframe_sandbox(iframe);
    auto init_doc = create_blank_frame_document(realm, iframe, sandbox, "about:blank");

    JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
    auto child_interp = std::make_shared<JsInterpreter>(init_doc);
    JsIntrinsics::set_current(prev_intrinsics);

    Realm& child_realm = child_interp->dom_realm();
    WindowPart& child_part = child_realm.part<WindowPart>();
    child_part.parent_realm_id = realm.id;
    child_part.frame_element = shared(iframe);
    child_part.frame_depth = part.frame_depth + 1;
    if (const std::string* nm = iframe.attribute("name"); nm && !nm->empty()) {
        child_part.name = *nm;
    }

    iframe.set_content_document(init_doc);

    ChildFrameEntry entry;
    entry.element = shared(iframe);
    entry.interpreter = std::move(child_interp);
    part.child_frames.emplace(&iframe, std::move(entry));

    schedule_iframe_navigation(realm, iframe, true);
}

void note_iframe_attribute_changed(Realm& realm, Element& iframe, const std::string& name) {
    if (!realm.alive || !realm.window.is_object() || !realm.document || !iframe.is_connected()) return;
    WindowPart& part = realm.part<WindowPart>();
    if (part.detached || browsing_realm_of(*realm.document) != &realm) return;
    auto it = part.child_frames.find(&iframe);
    if (it == part.child_frames.end() || !it->second.interpreter) return;

    if (name == "name") {
        WindowPart& child_part = it->second.interpreter->dom_realm().part<WindowPart>();
        if (!child_part.name_explicitly_set) {
            const std::string* nm = iframe.attribute("name");
            child_part.name = nm ? *nm : std::string();
        }
        return;
    }

    if (name == "srcdoc") {
        schedule_iframe_navigation(realm, iframe, false);
        return;
    }

    if (name == "src") {
        // When `srcdoc` is present, `src` changes are ignored until `srcdoc` is removed.
        if (iframe.has_attribute("srcdoc")) return;
        schedule_iframe_navigation(realm, iframe, false);
    }
}

namespace {

bool starts_with_data_scheme_ci(std::string_view text) {
    return text.size() >= 5 &&
           (text[0] == 'd' || text[0] == 'D') &&
           (text[1] == 'a' || text[1] == 'A') &&
           (text[2] == 't' || text[2] == 'T') &&
           (text[3] == 'a' || text[3] == 'A') &&
           text[4] == ':';
}

std::string first_srcset_candidate_url(std::string_view srcset) {
    std::size_t i = 0;
    while (i < srcset.size() && (is_ascii_space(srcset[i]) || srcset[i] == ',')) ++i;
    const std::size_t start = i;
    while (i < srcset.size() && !is_ascii_space(srcset[i])) ++i;
    std::string url(srcset.substr(start, i - start));
    if (!starts_with_data_scheme_ci(url)) {
        while (!url.empty() && url.back() == ',') url.pop_back();
    }
    return url;
}

std::string image_cors_prefix(const Element& el) {
    if (!el.has_attribute("crossorigin")) return "nocors|";
    const std::string co = ascii_lower(strip_ascii_space(el.get_attribute("crossorigin")));
    return co == "use-credentials" ? "cors-cred|" : "cors-anon|";
}

struct ImageSourceInfo {
    bool has_source{false};
    bool empty_src_attr{false};
    bool is_data_url{false};
    bool from_srcset{false};
    std::string raw;
    std::string cache_key;
};

ImageSourceInfo compute_image_source_info(Realm& realm, const Document& doc, const Element& el) {
    ImageSourceInfo info;
    const std::string* src = el.attribute("src");
    const std::string* srcset = el.attribute("srcset");
    const bool has_non_empty_src = src && !src->empty();
    const bool has_non_empty_srcset = srcset && !srcset->empty();

    if (!has_non_empty_src && has_non_empty_srcset) {
        info.has_source = true;
        info.from_srcset = true;
        info.raw = first_srcset_candidate_url(*srcset);
    } else if (has_non_empty_src) {
        info.has_source = true;
        info.from_srcset = false;
        info.raw = strip_ascii_space(*src);
    } else if (src && src->empty()) {
        info.has_source = true;
        info.empty_src_attr = true;
    } else {
        return info;
    }

    if (info.empty_src_attr || info.raw.empty()) return info;

    info.is_data_url = starts_with_data_scheme_ci(info.raw);
    if (info.is_data_url) {
        info.cache_key = "data|" + info.raw;
    } else {
        const std::string prefix = image_cors_prefix(el);
        Url base;
        const std::string base_href = document_base_url(realm, el, base) ? base.href() : doc.url();
        const std::string resolved = ResourceLoader::resolve_url(base_href, info.raw);
        if (!resolved.empty()) info.cache_key = prefix + resolved;
    }
    return info;
}

std::shared_ptr<ImageData> decode_image_url_for_element(Document& doc, const Element& element, const std::string& raw) {
    if (doc.is_windowless() || raw.empty()) return nullptr;
    if (starts_with_data_scheme_ci(raw)) {
        if (!doc.csp().allows_url("img-src", raw, doc.url())) return nullptr;
        MimeType mime;
        std::string body;
        if (!process_data_url(raw, mime, body)) return nullptr;
        return ImageDecoder::decode_bytes(
            reinterpret_cast<const std::uint8_t*>(body.data()), body.size(), mime.essence());
    }
    RequestMode mode = RequestMode::NoCors;
    bool creds = false;
    if (element.has_attribute("crossorigin")) {
        mode = RequestMode::Cors;
        if (ascii_lower(strip_ascii_space(element.get_attribute("crossorigin"))) == "use-credentials") {
            creds = true;
        }
    }
    ResourceRequestContext ctx = DocumentStyles::request_context(doc, mode, creds);
    ctx.referrer_policy = Document::element_referrer_policy(element, doc);
    const std::string resolved = ResourceLoader::resolve_url(ctx.base_url, raw);
    if (resolved.empty()) return nullptr;
    if (!doc.csp().allows_url("img-src", resolved, doc.url())) return nullptr;
    bool in_cache = false;
    auto cached = doc.find_cached_image(resolved, in_cache);
    if (in_cache) return cached;
    if (!doc.allow_external_image_fetch()) return nullptr;
    ResourceResponse resp = ResourceLoader::load_for_page(raw, ctx);
    std::shared_ptr<ImageData> decoded = nullptr;
    if (resp.success && !resp.body.empty()) {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(resp.body.data());
        decoded = ImageDecoder::decode_bytes(bytes, resp.body.size(), resp.content_type);
        bool animation_cached = false;
        (void)doc.find_cached_animation(resolved, animation_cached);
        if (!animation_cached) {
            if (auto anim = ImageDecoder::decode_animation(bytes, resp.body.size(), resp.content_type)) {
                doc.store_cached_animation(resolved, std::move(anim));
            }
        }
        element.set_image_source_cross_origin(resp.cross_origin);
    }
    doc.store_cached_image(resolved, decoded);
    return decoded;
}

void release_image_load_delay(Realm& realm, const Element& el) {
    WindowPart* part = realm.find_part<WindowPart>();
    if (!part) return;
    auto it = part->delaying_image_loads.find(&el);
    if (it == part->delaying_image_loads.end()) return;
    part->delaying_image_loads.erase(it);
    if (part->delaying_load_count > 0) --part->delaying_load_count;
    finish_window_load_if_ready(realm);
}

void arm_image_load_delay(Realm& realm, const Element& el, uint64_t gen) {
    WindowPart& part = realm.part<WindowPart>();
    if (part.load_fired) return;
    auto [it, inserted] = part.delaying_image_loads.emplace(&el, gen);
    if (inserted) {
        ++part.delaying_load_count;
    } else {
        it->second = gen;
    }
}

void schedule_image_load(Element& el, bool allow_sync_data) {
    const uint64_t gen = el.bump_image_load_generation();
    std::shared_ptr<Document> doc = el.owner_document();
    Realm* realm = (doc && !doc->is_windowless()) ? browsing_realm_of(*doc) : nullptr;
    if (!realm) {
        el.set_image_load_state(ImageLoadState::Unset);
        return;
    }

    const ImageSourceInfo info = compute_image_source_info(*realm, *doc, el);
    if (!info.has_source) {
        el.set_image_load_state(ImageLoadState::Complete);
        release_image_load_delay(*realm, el);
        return;
    }

    WindowPart& part = realm->part<WindowPart>();
    const bool from_available = !info.empty_src_attr && !info.cache_key.empty() &&
                                part.available_images.count(info.cache_key) != 0;

    bool sync_done = false;
    bool sync_ok = false;
    if (info.empty_src_attr) {
        sync_done = true;
        sync_ok = false;
    } else if (from_available) {
        sync_done = true;
        sync_ok = true;
    } else if (allow_sync_data && info.is_data_url && !info.from_srcset) {
        std::shared_ptr<ImageData> decoded = load_image_for_element(el);
        sync_done = true;
        sync_ok = decoded && decoded->is_valid();
        if (sync_ok && !info.cache_key.empty()) {
            part.available_images.insert(info.cache_key);
        }
    }

    el.set_image_load_state(sync_done ? ImageLoadState::Complete : ImageLoadState::Loading);
    arm_image_load_delay(*realm, el, gen);

    const uint64_t realm_id = realm->id;
    std::shared_ptr<Element> el_ref = shared(el);
    std::weak_ptr<Document> weak_doc = doc;
    std::vector<JsRootSet> roots;
    if (el.script_object()) {
        roots.push_back(js_roots({JsValue::make_object(static_cast<JsObject*>(el.script_object()))}));
    }

    EventLoop::default_loop().post_task(
        [realm_id, weak_doc, el_ref, gen, sync_done, sync_ok, info]() {
            Realm* r = find_realm(realm_id);
            auto orig_doc = weak_doc.lock();
            if (!r || !r->alive || !orig_doc || r->document != orig_doc ||
                browsing_realm_of(*orig_doc) != r) {
                return;
            }
            if (el_ref->image_load_generation() != gen || el_ref->owner_document() != orig_doc) {
                return;
            }

            bool ok = sync_ok;
            if (!sync_done) {
                std::shared_ptr<ImageData> decoded = info.from_srcset
                    ? decode_image_url_for_element(*orig_doc, *el_ref, info.raw)
                    : load_image_for_element(*el_ref);
                ok = decoded && decoded->is_valid();
                if (el_ref->image_load_generation() != gen || el_ref->owner_document() != orig_doc) {
                    return;
                }
                el_ref->set_image_load_state(ImageLoadState::Complete);
                if (ok && !info.cache_key.empty()) {
                    r->part<WindowPart>().available_images.insert(info.cache_key);
                }
            }

            {
                JsIntrinsics* prev = &JsIntrinsics::get();
                if (r->intrinsics) JsIntrinsics::set_current(r->intrinsics);
                struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};
                JsScriptScope scope;
                fire(*r, *el_ref, ok ? "load" : "error");
            }

            if (r->alive && r->document == orig_doc) {
                WindowPart& p = r->part<WindowPart>();
                auto it = p.delaying_image_loads.find(el_ref.get());
                if (it != p.delaying_image_loads.end() && it->second == gen) {
                    p.delaying_image_loads.erase(it);
                    if (p.delaying_load_count > 0) --p.delaying_load_count;
                    finish_window_load_if_ready(*r);
                }
            }
        },
        std::move(roots));
}

} // namespace

void note_image_attribute_changed(Realm&, Element& element, const std::string&) {
    schedule_image_load(element, /*allow_sync_data=*/false);
}

void note_image_connected(Element& element) {
    if (element.image_load_state() != ImageLoadState::Unset) return;
    if (!element.has_attribute("src") && !element.has_attribute("srcset")) return;
    schedule_image_load(element, /*allow_sync_data=*/true);
}

void note_image_adopted(Realm&, Element& element,
                        const std::shared_ptr<Document>& old_doc,
                        const std::shared_ptr<Document>& new_doc) {
    if (old_doc) {
        if (Realm* old_realm = browsing_realm_of(*old_doc)) {
            release_image_load_delay(*old_realm, element);
        }
    }
    if (new_doc && !new_doc->is_windowless() && browsing_realm_of(*new_doc) != nullptr &&
        (element.has_attribute("src") || element.has_attribute("srcset"))) {
        schedule_image_load(element, /*allow_sync_data=*/false);
        return;
    }
    element.bump_image_load_generation();
    element.set_image_load_state(ImageLoadState::Unset);
}

void note_image_cloned(Element& element) {
    if (!element.has_attribute("src") && !element.has_attribute("srcset")) return;
    schedule_image_load(element, /*allow_sync_data=*/false);
}

void note_parsed_fragment_images(Node& root) {
    auto handle = [](Node& node) {
        if (!is_html_element(node, "img")) return;
        auto& el = static_cast<Element&>(node);
        if (el.image_load_state() != ImageLoadState::Unset) return;
        if (!el.has_attribute("src") && !el.has_attribute("srcset")) return;
        schedule_image_load(el, /*allow_sync_data=*/false);
    };
    handle(root);
    for_each_descendant(root, [&](Node& node) {
        handle(node);
        return true;
    });
}

bool image_element_complete(const Element& element) {
    std::shared_ptr<Document> doc = element.owner_document();
    if (!doc || doc->is_windowless()) return true;
    if (element.image_load_state() == ImageLoadState::Loading && browsing_realm_of(*doc) != nullptr) {
        return false;
    }
    return true;
}

JsValue iframe_content_window(Realm& caller_realm, Element& iframe) {
    if (!iframe.is_connected()) return null();
    Realm* owner_realm = realm_if_any(iframe);
    if (!owner_realm || !owner_realm->alive) owner_realm = &caller_realm;
    WindowPart* part = owner_realm->find_part<WindowPart>();
    if (!part || part->detached) return null();
    auto it = part->child_frames.find(&iframe);
    if (it == part->child_frames.end() || !it->second.interpreter) return null();
    const JsValue& w = it->second.interpreter->global_object();
    if (!w.is_object()) return null();
    it->second.exposed = true;
    return w;
}

JsValue iframe_content_document(Realm& caller_realm, Element& iframe) {
    if (!iframe.is_connected()) return null();
    Realm* owner_realm = realm_if_any(iframe);
    if (!owner_realm || !owner_realm->alive) owner_realm = &caller_realm;
    WindowPart* part = owner_realm->find_part<WindowPart>();
    if (!part || part->detached) return null();
    auto it = part->child_frames.find(&iframe);
    if (it == part->child_frames.end() || !it->second.interpreter) return null();
    Realm& child_realm = it->second.interpreter->dom_realm();
    Realm& effective_caller = caller_realm_or(caller_realm);
    if (!same_effective_origin(effective_caller, child_realm) || !child_realm.document) return null();
    it->second.exposed = true;
    return wrap(child_realm, child_realm.document);
}

void setup_image_bitmap(Iface& I) {
    I.getter("width", [](Realm&) {
        auto& st = this_state<ImageBitmapState>("ImageBitmap");
        return num(static_cast<double>(st.closed ? 0 : st.width));
    });
    I.getter("height", [](Realm&) {
        auto& st = this_state<ImageBitmapState>("ImageBitmap");
        return num(static_cast<double>(st.closed ? 0 : st.height));
    });
    I.method("close", 0, [](Realm&, Args) {
        auto& st = this_state<ImageBitmapState>("ImageBitmap");
        st.closed = true;
        st.width = 0;
        st.height = 0;
        st.pixels.clear();
        return undefined();
    });
}

JsValue make_image_bitmap(Realm& realm, int width, int height, std::vector<uint32_t> pixels) {
    auto state = std::make_shared<ImageBitmapState>();
    state->width = width;
    state->height = height;
    state->pixels = std::move(pixels);
    return realm.make("ImageBitmap", state);
}

void register_window_interfaces() {
    register_interface({"Window", "EventTarget", setup_window, nullptr, 0, nullptr});
    register_interface({"ImageBitmap", nullptr, setup_image_bitmap, nullptr, 0, nullptr});
    register_interface({"Location", nullptr, setup_location, nullptr, 0, nullptr});
    register_interface({"MessageChannel", nullptr, setup_message_channel, construct_message_channel, 0, nullptr});
    register_interface({"MessagePort", "EventTarget", setup_message_port, nullptr, 0, nullptr});
    register_interface({"History", nullptr, setup_history, nullptr, 0, nullptr});
    register_interface({"Navigator", nullptr, setup_navigator, nullptr, 0, nullptr});
    register_interface({"Screen", nullptr, setup_screen, nullptr, 0, nullptr});
    register_interface({"Performance", "EventTarget", setup_performance, nullptr, 0, nullptr});
    register_interface({"Storage", nullptr, setup_storage, nullptr, 0, nullptr});
    register_interface({"MediaQueryList", "EventTarget", setup_media_query_list, nullptr, 0, nullptr});
    register_interface({"XMLHttpRequestEventTarget", "EventTarget", setup_request_target, nullptr, 0, nullptr});
    register_interface({"XMLHttpRequestUpload", "XMLHttpRequestEventTarget", nullptr, nullptr, 0, nullptr});
    register_interface({"XMLHttpRequest", "XMLHttpRequestEventTarget", setup_request, construct_request, 0, nullptr});
}

} // namespace dom
void queue_message_port_delivery(const std::shared_ptr<MessagePortState>& state) {
    if (!state) return;
    JsValue target;
    bool same_agent = false;
    {
        std::lock_guard<std::mutex> lock(state->pending_mutex);
        dom::Realm* owner = dom::find_realm(state->realm_id);
        if (!owner || !owner->alive || state->closed || !state->started ||
            state->pending.empty() || state->delivery_queued || !state->object.is_object()) {
            return;
        }
        state->delivery_queued = true;
        target = state->object;
        same_agent = state->agent_loop == &EventLoop::default_loop();
    }
    if (!same_agent) {
        // The peer lives in another agent: post a neutral pump — a shared_ptr
        // and nothing the GC could see — and let the owning thread post the
        // rooted message task itself. A JsValue root never crosses agents.
        auto poster = state->post_to_agent;
        const bool posted = poster && poster([state]() {
            {
                std::lock_guard<std::mutex> lock(state->pending_mutex);
                state->delivery_queued = false;
            }
            queue_message_port_delivery(state);
        });
        if (!posted) {
            std::lock_guard<std::mutex> lock(state->pending_mutex);
            state->delivery_queued = false;
        }
        return;
    }
    EventLoop::default_loop().post_task([state, target]() {
        std::shared_ptr<JsStructuredClone> packet;
        {
            std::lock_guard<std::mutex> lock(state->pending_mutex);
            state->delivery_queued = false;
            if (state->closed || !state->started || state->pending.empty()) return;
            // One event per task gives a listener an observable task boundary: a
            // message posted by that listener, or a close(), cannot be folded
            // into the delivery that is already underway.
            packet = std::move(state->pending.front());
            state->pending.pop_front();
        }
        dom::Realm* realm = dom::find_realm(state->realm_id);
        if (!realm || !realm->alive || !target.is_object()) return;
        // A document the window's tree has let go of runs none of its tasks:
        // Chromium 158 discards the frame's copy of the port with the frame,
        // so no message it was sent ever arrives, and a realm this engine keeps
        // standing (Phase 1182) has to be told not to deliver (Phase 1739).
        // The whole queue goes with it: the document cannot become active
        // again, so a message left behind could only be delivered wrongly.
        if (realm->document && dom::document_is_detached_frame(*realm->document)) {
            {
                std::lock_guard<std::mutex> lock(state->pending_mutex);
                state->pending.clear();
                state->delivery_queued = false;
            }
            return;
        }
        JsIntrinsics* previous = &JsIntrinsics::get();
        if (realm->intrinsics) JsIntrinsics::set_current(realm->intrinsics);
        struct Restore {
            JsIntrinsics* previous;
            ~Restore() { JsIntrinsics::set_current(previous); }
        } restore{previous};
        JsValue data;
        if (packet && !js_read_structured_clone(*packet, data)) {
            // A packet that will not materialize — a malformed one, or a port
            // slot already spent — is messageerror, not a message (HTML
            // §2.7.13's receive path).
            dom::dispatch(*realm, target,
                     dom::make_event(*realm, "Event", "messageerror", false, false, {}), true);
        } else {
            if (!packet) data = dom::undefined();
            dom::dispatch(*realm, target,
                     dom::make_event(*realm, "MessageEvent", "message", false, false, {{"data", data}}), true);
        }
        queue_message_port_delivery(state);
    }, {js_roots({target})});
}

} // namespace litebird
