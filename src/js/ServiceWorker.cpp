// Service workers, steps 2-5 (docs/tasks/1368-service-workers-do-not-exist.md):
// registration, the life of a worker, its fetch events, updates, and
// messages.
// `navigator.serviceWorker` offers `register`, `getRegistration`,
// `getRegistrations`, `ready` and `controller`; a registration holds the
// `installing`/`waiting`/`active` workers; a worker runs its script on a
// thread of its own with a ServiceWorkerGlobalScope (`self`, `location`,
// `caches`, `registration`, `clients`, `skipWaiting`,
// `addEventListener`), and install/activate run as extendable events
// whose `waitUntil` promises must settle. A controlled client's fetches
// -- fetch() calls, subresources, and navigations -- are asked of the
// active worker first (`FetchEvent.respondWith`); the asking thread
// waits, with a limit, for the worker thread's answer.
//
// An update (step 4) fetches the script -- and what the newest worker
// imported with `importScripts` -- and byte-compares it with that
// worker's: changed bytes install a new worker (`updatefound`), which
// activates at once when the active worker controls no client and
// otherwise waits, as `skipWaiting` expects. `register()` runs the
// same comparison, so re-registering changed bytes updates too.
//
// Messages and clients (step 5) cross the same threads as packets:
// postMessage in both directions is structured-cloned at the sender
// (transfer lists included) and materializes at the receiver, and a
// worker enumerates its window clients with clients.matchAll/get.
//
// Persistence (step 6): when the host sets a directory, registrations
// are written under it (one directory per origin) on every change and
// read back at startup, respawning persisted workers from their saved
// bytes; caches persist alongside (CacheStorage.cpp).

#include "litebird/js/ServiceWorker.hpp"
#include "litebird/js/CacheStorage.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Worker.hpp"
#include "litebird/js/Streams.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/UrlParser.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <utility>

namespace litebird {

namespace {

using ListenerEntry = std::pair<JsValue, JsRootSet>;
using ListenerMap = std::map<std::string, std::vector<ListenerEntry>>;

std::string to_lower_str(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    return out;
}

std::string trim_ows(std::string_view s) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    return std::string(s.substr(b, e - b));
}

JsValue type_error_value(const std::string& message) {
    return js_make_error(JsErrorKind::TypeError, message);
}

JsValue rejected_type(const std::string& message) {
    return Promise::make_rejected(type_error_value(message));
}

JsValue rejected_throw(const JsThrow& err) {
    return Promise::make_rejected(err.value);
}

bool same_origin(const Url& a, const Url& b) {
    if (a.scheme == "file" && b.scheme == "file") return true;
    const std::string oa = a.origin();
    return oa != "null" && oa == b.origin();
}

// The raw URL text of a RequestInfo: an object's `href` when it has one
// (a URL), else its string form -- as `new Request` reads it.
std::string url_info_text(const JsValue& value) {
    if (value.is_object()) {
        JsValue href = value.get_property("href");
        if (href.type == JsType::String) return href.to_string();
    }
    return js_to_string(value);
}

std::string path_of(const Url& url) {
    std::string path = "/";
    for (const std::string& segment : url.path) {
        if (path.size() > 1) path += "/";
        path += segment;
    }
    return path;
}

Url with_path(Url url, std::vector<std::string> segments) {
    url.path = std::move(segments);
    url.has_query = false;
    url.query.clear();
    url.has_fragment = false;
    url.fragment.clear();
    return url;
}

std::vector<std::string> dir_segments(const Url& url) {
    std::vector<std::string> segments = url.path;
    if (!segments.empty()) segments.pop_back();
    segments.push_back("");
    return segments;
}

const std::string* header_get(const std::unordered_map<std::string, std::string>& headers,
                               const std::string& lower_name) {
    const auto it = headers.find(lower_name);
    return it == headers.end() ? nullptr : &it->second;
}

std::string lower_path_of(const Url& url) {
    return to_lower_str(path_of(url));
}

// ---------------------------------------------------------------- records

struct SWWorkerRecord;
struct SWRegistrationRecord;
struct SWContainerState;

struct SWThreadControl {
    std::atomic<bool> terminated{false};
};

// A fetch asked of a worker, as plain data (the asking thread's words).
struct SWFetchRequestData {
    std::string url;
    std::string method{"GET"};
    std::string body;
    std::unordered_map<std::string, std::string> headers;
    bool navigation{false};
    std::string client_id;
};

// One fetch event's journey: made by the asking thread, decided by the
// worker thread, waited on by the asking thread.
struct FetchDispatchState {
    std::mutex mutex;
    std::condition_variable cv;
    bool dispatching{false};
    bool responded{false};
    bool respond_invalid{false};
    JsValue respond_value;
    JsValue respond_promise;
    int pending{0};
    bool done{false};
    bool abandoned{false};
    SWInterceptOutcome outcome{SWInterceptOutcome::Fallthrough};
    SWInterceptedResponse response;
};

struct SWWorkerRecord {
    std::mutex mutex;
    std::string script_url;
    std::string script_bytes;
    // What the worker pulled in with importScripts while evaluating,
    // in order, with their bytes: part of its identity for the byte
    // comparison an update makes (step 4). Guarded by `mutex`.
    std::vector<std::string> import_urls;
    std::string import_bytes;
    // The imports as (URL, bytes) pairs: what a restart replays
    // instead of refetching (step 6). `imports` is what this worker
    // pulled in; `restored_imports` is what a restored worker was
    // given to replay, consumed in order by importScripts.
    std::vector<std::pair<std::string, std::string>> imports;
    std::vector<std::pair<std::string, std::string>> restored_imports;
    size_t restored_import_next{0};
    // "" for a fresh worker; for one restored from disk, the state it
    // comes back in ("activated" or "installed") -- its install (and
    // activate) already happened before the restart.
    std::string restored_state;
    std::string state{"installing"};   // the spec's six, minus activations
    bool skip_waiting{false};
    bool claim{false};
    std::weak_ptr<SWRegistrationRecord> registration;
    std::shared_ptr<SWThreadControl> control;
    std::thread thread;
    EventLoop* loop{nullptr};                    // the worker thread's loop
    EventLoop* page_loop{nullptr};               // where register() was called
    std::shared_ptr<PromiseData> register_promise;
    std::vector<std::shared_ptr<PromiseData>> skip_promises;
    JsValue wrapper;
    bool wrapper_set{false};
    EventLoop* wrapper_loop{nullptr};
    ListenerMap listeners;
    // Set by the worker thread once its scope exists: how to dispatch a
    // fetch event there. Null until then (and the worker cannot be
    // controlling anyone before it is activated, which is later).
    std::function<void(const std::shared_ptr<FetchDispatchState>&, const SWFetchRequestData&)> fetch_dispatcher;
    // Set by the worker thread once its scope exists: how to deliver
    // a page's postMessage there (step 5). The packet is the page's
    // structured clone; decoding happens on the worker thread, in
    // its realm, with the sending client as the event's source.
    std::function<void(const std::shared_ptr<JsStructuredClone>&,
                       const std::shared_ptr<SWContainerState>&,
                       const std::string&)> message_dispatcher;
};

struct SWRegistrationRecord {
    std::mutex mutex;
    std::string origin_key;
    std::string scope_url;                     // normalised href, ends '/'
    std::string script_url;                    // the latest worker's script
    std::shared_ptr<SWWorkerRecord> installing;
    std::shared_ptr<SWWorkerRecord> waiting;
    std::shared_ptr<SWWorkerRecord> active;
    // One wrapper per realm that has asked, with the loop that realm's
    // listeners are dispatched on.
    std::map<const JsIntrinsics*, std::pair<JsValue, EventLoop*>> wrappers;
    // Realms (by intrinsics) whose wrapper was made for a worker's own
    // `registration` global: updatefound listeners are page listeners,
    // dispatched on page loops only -- never on a worker's loop, which
    // would run them a second time, on the wrong thread.
    std::vector<const JsIntrinsics*> worker_realms;
    ListenerMap listeners;
    bool gc_provider_registered{false};
};

struct SWContainerState {
    std::mutex mutex;
    std::string origin_key;
    std::string client_url;
    std::function<ResourceRequestContext()> context_fn;
    EventLoop* loop{nullptr};
    JsValue wrapper;
    std::shared_ptr<SWWorkerRecord> controller;
    ListenerMap listeners;
    std::shared_ptr<PromiseData> ready_data;
    JsValue ready_promise;
    bool ready_resolved{false};
    // The page realm whose navigator.serviceWorker this client is, and
    // the client's stable id (what clients.get takes and
    // FetchEvent.clientId carries). Both set once, at creation.
    const JsIntrinsics* realm_key{nullptr};
    std::string id;
    bool focused{false};
};

struct SWRegistry {
    std::mutex mutex;
    std::unordered_map<std::string, std::vector<std::shared_ptr<SWRegistrationRecord>>> by_origin;
    std::unordered_map<std::string, std::vector<std::shared_ptr<SWContainerState>>> containers;

    ~SWRegistry() {
        std::vector<std::shared_ptr<SWWorkerRecord>> workers;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (auto& [origin, regs] : by_origin) {
                (void)origin;
                for (auto& reg : regs) {
                    std::lock_guard<std::mutex> rlock(reg->mutex);
                    for (auto* slot : {&reg->installing, &reg->waiting, &reg->active}) {
                        if (*slot) workers.push_back(*slot);
                    }
                }
            }
        }
        for (auto& worker : workers) {
            if (worker->control) worker->control->terminated.store(true, std::memory_order_release);
        }
        for (auto& worker : workers) {
            if (worker->thread.joinable()) {
                if (worker->thread.get_id() == std::this_thread::get_id()) worker->thread.detach();
                else worker->thread.join();
            }
        }
    }
};

SWRegistry& sw_registry() {
    static SWRegistry registry;
    return registry;
}

// Step 6: rewrite one origin's registration file from memory (a no-op
// when persistence is off). Defined with the load side, below.
void persist_origin_registrations(const std::string& origin_key);

std::shared_ptr<SWRegistrationRecord> find_registration(const std::string& origin,
                                                        const std::string& scope_url) {
    auto& registry = sw_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    const auto it = registry.by_origin.find(origin);
    if (it == registry.by_origin.end()) return nullptr;
    for (const auto& reg : it->second) {
        if (reg->scope_url == scope_url) return reg;
    }
    return nullptr;
}

// The registration whose scope is the longest prefix of `client_url`.
std::shared_ptr<SWRegistrationRecord> registration_for_client(const std::string& origin,
                                                              const std::string& client_url) {
    auto& registry = sw_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    const auto it = registry.by_origin.find(origin);
    if (it == registry.by_origin.end()) return nullptr;
    std::shared_ptr<SWRegistrationRecord> best;
    for (const auto& reg : it->second) {
        if (client_url.size() >= reg->scope_url.size() &&
            client_url.compare(0, reg->scope_url.size(), reg->scope_url) == 0) {
            if (!best || reg->scope_url.size() > best->scope_url.size()) best = reg;
        }
    }
    return best;
}

// The container state of a client page, made on first ask -- by its
// `navigator.serviceWorker`, or by a navigation to it that a worker was
// asked about -- so there is one state (and one controller, one `ready`)
// per client however it was first reached.
std::shared_ptr<SWContainerState> get_or_create_container_state(
    const std::string& client_url,
    std::function<ResourceRequestContext()> context_fn = {}) {
    const std::string origin = cache_origin_key(client_url);
    auto& registry = sw_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    for (const auto& candidate : registry.containers[origin]) {
        if (candidate->client_url == client_url) {
            if (!candidate->context_fn && context_fn)
                candidate->context_fn = std::move(context_fn);
            return candidate;
        }
    }
    auto state = std::make_shared<SWContainerState>();
    state->origin_key = origin;
    static std::atomic<unsigned long long> next_client_id{0};
    state->id = "client-" + std::to_string(++next_client_id);
    state->client_url = client_url;
    state->context_fn = std::move(context_fn);
    state->loop = &EventLoop::default_loop();
    state->ready_data = std::make_shared<PromiseData>();
    state->ready_promise = Promise::create_promise_instance(state->ready_data);
    registry.containers[origin].push_back(state);
    return state;
}

bool erase_registration(const std::shared_ptr<SWRegistrationRecord>& record) {
    bool removed = false;
    {
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        const auto it = registry.by_origin.find(record->origin_key);
        if (it == registry.by_origin.end()) return false;
        auto& regs = it->second;
        const auto before = regs.size();
        regs.erase(std::remove(regs.begin(), regs.end(), record), regs.end());
        removed = regs.size() != before;
    }
    if (removed) persist_origin_registrations(record->origin_key);
    return removed;
}

// ------------------------------------------------------- wrappers & events

class SWWorkerExotic final : public JsExotic {
public:
    explicit SWWorkerExotic(std::shared_ptr<SWWorkerRecord> worker) : worker(std::move(worker)) {}
    std::shared_ptr<SWWorkerRecord> worker;
};

class SWRegistrationExotic final : public JsExotic {
public:
    explicit SWRegistrationExotic(std::shared_ptr<SWRegistrationRecord> record)
        : record(std::move(record)) {}
    std::shared_ptr<SWRegistrationRecord> record;
};

class SWContainerExotic final : public JsExotic {
public:
    explicit SWContainerExotic(std::shared_ptr<SWContainerState> state) : state(std::move(state)) {}
    std::shared_ptr<SWContainerState> state;
};

// A window client as a worker sees it (step 5): the page's container
// state, reached through clients.matchAll/get and message sources.
class SWClientExotic final : public JsExotic {
public:
    explicit SWClientExotic(std::shared_ptr<SWContainerState> state) : state(std::move(state)) {}
    std::shared_ptr<SWContainerState> state;
};

std::shared_ptr<SWWorkerExotic> worker_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<SWWorkerExotic>(value.object_val->exotic);
}

std::shared_ptr<SWRegistrationExotic> registration_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<SWRegistrationExotic>(value.object_val->exotic);
}

std::shared_ptr<SWContainerExotic> container_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<SWContainerExotic>(value.object_val->exotic);
}

std::shared_ptr<SWClientExotic> client_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic)
        return nullptr;
    return std::dynamic_pointer_cast<SWClientExotic>(value.object_val->exotic);
}

void register_gc_roots(const std::shared_ptr<SWRegistrationRecord>& record) {
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        if (record->gc_provider_registered) return;
        record->gc_provider_registered = true;
    }
    const SWRegistrationRecord* owner = record.get();
    EventLoop::default_loop().add_gc_root_provider(
        owner, [record](std::vector<JsValue*>& roots) {
            std::lock_guard<std::mutex> lock(record->mutex);
            for (auto& [realm, wrapper] : record->wrappers) roots.push_back(&wrapper.first);
            const std::shared_ptr<SWWorkerRecord> workers[] = {record->installing, record->waiting,
                                                               record->active};
            for (const auto& worker : workers) {
                if (!worker) continue;
                std::lock_guard<std::mutex> wlock(worker->mutex);
                if (worker->wrapper_set) roots.push_back(&worker->wrapper);
            }
        });
}

struct SWProtos {
    JsObject* container{nullptr};
    JsObject* registration{nullptr};
    JsObject* worker{nullptr};
    JsObject* fetch_event{nullptr};
};

// The prototypes of the current realm, reached the way script reaches them:
// through the constructors installed as globals there. Nothing process-wide
// is kept, so a realm's prototypes live and die with the realm -- a static
// cache keyed by intrinsics outlived its realm and dangled, and rooting it
// forever skewed the collector's budget (suite 1177). The container's
// prototype rides in the registration constructor's payload captures: it
// has no global of its own, and a payload is invisible to script.
SWProtos current_sw_protos() {
    SWProtos protos;
    dom::Realm& realm = dom::current_realm();
    JsValue registration_ctor;
    JsValue worker_ctor;
    JsValue fetch_event_ctor;
    if (auto env = realm.global_scope.lock()) {
        registration_ctor = env->get("ServiceWorkerRegistration");
        worker_ctor = env->get("ServiceWorker");
        fetch_event_ctor = env->get("FetchEvent");
    }
    if (!registration_ctor.is_function() && !registration_ctor.is_object() &&
        realm.window.is_object()) {
        registration_ctor = realm.window.get_property("ServiceWorkerRegistration");
        worker_ctor = realm.window.get_property("ServiceWorker");
        fetch_event_ctor = realm.window.get_property("FetchEvent");
    }
    // Constructors are native functions, not Objects: test for a function.
    if (worker_ctor.is_function() || worker_ctor.is_object())
        protos.worker = worker_ctor.get_property("prototype").object_val;
    if (fetch_event_ctor.is_function() || fetch_event_ctor.is_object())
        protos.fetch_event = fetch_event_ctor.get_property("prototype").object_val;
    if (registration_ctor.is_function() || registration_ctor.is_object()) {
        protos.registration = registration_ctor.get_property("prototype").object_val;
        if (const std::vector<JsValue>* captured = registration_ctor.payload_captured()) {
            if (captured->size() > 2) protos.container = captured->at(2).object_val;
        }
    }
    return protos;
}

void define_proto_getter(JsObject* proto, const char* name, JsValue::NativeFn getter) {
    const std::string gname = std::string("get ") + name;
    JsValue fn = js_make_native(gname.c_str(), 0, std::move(getter));
    if (JsObject* cell = fn.function_cell()) cell->not_constructor = true;
    JsValue::make_object(proto).define_accessor(
        name, std::move(fn), JsValue::make_undefined(),
        PropertyMap::Configurable | PropertyMap::Enumerable);
}

void set_to_string_tag(JsObject* proto, const char* tag) {
    if (!proto) return;
    auto& slot = proto->properties.entry("@@\x01toStringTag");
    slot.second = JsValue::make_string(tag);
    slot.flags = PropertyMap::Configurable;
}

void add_listener(ListenerMap& listeners, std::mutex& mutex, const std::vector<JsValue>& args) {
    if (args.size() < 2 || !args[1].is_function()) return;
    std::lock_guard<std::mutex> lock(mutex);
    listeners[js_to_string(args[0])].emplace_back(args[1], js_roots({args[1]}));
}

void remove_listener(ListenerMap& listeners, std::mutex& mutex, const std::vector<JsValue>& args) {
    if (args.size() < 2) return;
    std::lock_guard<std::mutex> lock(mutex);
    auto& list = listeners[js_to_string(args[0])];
    list.erase(std::remove_if(list.begin(), list.end(),
                              [&](const ListenerEntry& entry) {
                                  return entry.first.is_object() && args[1].is_object() &&
                                         entry.first.object_val == args[1].object_val;
                              }),
               list.end());
}

void call_listeners(const std::vector<ListenerEntry>& listeners, const JsValue& event) {
    for (const auto& [fn, roots] : listeners) {
        (void)roots;
        try {
            fn.call({event});
        } catch (const JsThrow&) {
            // A listener's exception is reported, not fatal to the dispatch.
        }
    }
}

// Runs `fire` on `loop` (the realm the listeners belong to), or here when
// there is no loop to post to. `roots` keep the listeners alive until run.
void dispatch_on_loop(EventLoop* loop, std::function<void()> fire,
                      std::vector<JsRootSet> roots = {}) {
    if (loop) {
        loop->post_task(std::move(fire), std::move(roots));
    } else {
        fire();
    }
}

JsValue make_event_js(const std::string& type, const JsValue& target) {
    JsValue event = JsValue::make_object();
    event.set_property("type", JsValue::make_string(type));
    event.set_property("target", target);
    event.set_property("currentTarget", target);
    event.set_property("bubbles", JsValue::make_boolean(false));
    event.set_property("cancelable", JsValue::make_boolean(false));
    event.set_property("composed", JsValue::make_boolean(false));
    event.set_property("defaultPrevented", JsValue::make_boolean(false));
    auto noop = [](const std::vector<JsValue>&) { return JsValue::make_undefined(); };
    event.set_property("preventDefault", js_make_native("preventDefault", 0, noop));
    event.set_property("stopPropagation", js_make_native("stopPropagation", 0, noop));
    event.set_property("stopImmediatePropagation",
                       js_make_native("stopImmediatePropagation", 0, noop));
    return event;
}

JsValue worker_wrapper(const std::shared_ptr<SWWorkerRecord>& worker);   // below
JsValue registration_wrapper(const std::shared_ptr<SWRegistrationRecord>& record, bool worker_realm = false);

JsValue worker_wrapper(const std::shared_ptr<SWWorkerRecord>& worker) {
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        if (worker->wrapper_set) return worker->wrapper;
    }
    SWProtos protos = current_sw_protos();
    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        if (protos.worker) inst.object_val->prototype = protos.worker;
        inst.object_val->exotic = std::make_shared<SWWorkerExotic>(worker);
    }
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        if (worker->wrapper_set) return worker->wrapper;
        worker->wrapper = inst;
        worker->wrapper_set = true;
        worker->wrapper_loop = &EventLoop::default_loop();
    }
    if (const auto record = worker->registration.lock()) register_gc_roots(record);
    return inst;
}

JsValue registration_wrapper(const std::shared_ptr<SWRegistrationRecord>& record, bool worker_realm) {
    const JsIntrinsics* intr = &JsIntrinsics::get();
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        const auto it = record->wrappers.find(intr);
        if (it != record->wrappers.end()) return it->second.first;
        if (worker_realm &&
            std::find(record->worker_realms.begin(), record->worker_realms.end(), intr) ==
                record->worker_realms.end())
            record->worker_realms.push_back(intr);
    }
    SWProtos protos = current_sw_protos();
    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        if (protos.registration) inst.object_val->prototype = protos.registration;
        inst.object_val->exotic = std::make_shared<SWRegistrationExotic>(record);
    }
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        const auto [it, inserted] = record->wrappers.emplace(
            intr, std::pair<JsValue, EventLoop*>{inst, &EventLoop::default_loop()});
        if (!inserted) return it->second.first;
    }
    register_gc_roots(record);
    return inst;
}

void fire_worker_statechange(const std::shared_ptr<SWWorkerRecord>& worker) {
    JsValue wrapper;
    EventLoop* loop = nullptr;
    std::vector<ListenerEntry> listeners;
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        if (!worker->wrapper_set) return;
        wrapper = worker->wrapper;
        loop = worker->wrapper_loop;
        const auto it = worker->listeners.find("statechange");
        if (it != worker->listeners.end()) listeners = it->second;
    }
    if (listeners.empty()) return;
    std::vector<JsRootSet> roots;
    for (const auto& [fn, held] : listeners) roots.push_back(held);
    dispatch_on_loop(
        loop, [listeners, wrapper]() { call_listeners(listeners, make_event_js("statechange", wrapper)); },
        std::move(roots));
}

void set_worker_state(const std::shared_ptr<SWWorkerRecord>& worker, const std::string& state) {
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        worker->state = state;
    }
    fire_worker_statechange(worker);
}

void fire_updatefound(const std::shared_ptr<SWRegistrationRecord>& record) {
    std::vector<std::pair<JsValue, EventLoop*>> wrappers;
    std::vector<ListenerEntry> listeners;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        for (const auto& [realm, wrapper] : record->wrappers) {
            if (std::find(record->worker_realms.begin(), record->worker_realms.end(), realm) !=
                record->worker_realms.end())
                continue;
            wrappers.push_back(wrapper);
        }
        const auto it = record->listeners.find("updatefound");
        if (it != record->listeners.end()) listeners = it->second;
    }
    if (listeners.empty()) return;
    std::vector<JsRootSet> roots;
    for (const auto& [fn, held] : listeners) roots.push_back(held);
    for (const auto& [wrapper, loop] : wrappers) {
        dispatch_on_loop(
            loop, [listeners, wrapper]() { call_listeners(listeners, make_event_js("updatefound", wrapper)); },
            roots);
    }
}

void fire_controllerchange(const std::shared_ptr<SWContainerState>& state) {
    std::vector<ListenerEntry> listeners;
    JsValue wrapper;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        wrapper = state->wrapper;
        const auto it = state->listeners.find("controllerchange");
        if (it != state->listeners.end()) listeners = it->second;
    }
    if (listeners.empty()) return;
    std::vector<JsRootSet> roots;
    for (const auto& [fn, held] : listeners) roots.push_back(held);
    dispatch_on_loop(
        state->loop,
        [listeners, wrapper]() { call_listeners(listeners, make_event_js("controllerchange", wrapper)); },
        std::move(roots));
}


void finish_fetch_dispatch(const std::shared_ptr<FetchDispatchState>& dispatch,
                           SWInterceptOutcome outcome,
                           SWInterceptedResponse response = {}) {
    {
        std::lock_guard<std::mutex> lock(dispatch->mutex);
        if (dispatch->done) return;
        dispatch->done = true;
        dispatch->outcome = outcome;
        dispatch->response = std::move(response);
    }
    dispatch->cv.notify_all();
}

// On the worker thread: take the worker's answer apart into plain data.
// A streamed body is read to its end first (the worker thread's loop is
// what drives the read, and it is running).
void finish_with_worker_response(const std::shared_ptr<FetchDispatchState>& dispatch,
                                 const JsValue& response_value) {
    const auto response = ResponseObject::from_js_value(response_value);
    if (!response) {
        finish_fetch_dispatch(dispatch, SWInterceptOutcome::Failed);
        return;
    }
    SWInterceptedResponse out;
    out.status = response->status;
    out.status_text = response->status_text;
    out.url = response->url;
    if (response->headers) out.headers = response->headers->map;
    const auto body = response->body;
    if (!body || !body->present) {
        finish_fetch_dispatch(dispatch, SWInterceptOutcome::Responded, out);
        return;
    }
    if (body->used) {
        finish_fetch_dispatch(dispatch, SWInterceptOutcome::Failed);
        return;
    }
    if (body->stream.is_undefined()) {
        out.body = body->bytes;
        finish_fetch_dispatch(dispatch, SWInterceptOutcome::Responded, out);
        return;
    }
    dom::read_all_bytes(body->stream, js_roots({response_value}),
                        [dispatch, out](bool failed, const std::string& bytes, const JsValue&) mutable {
                            if (failed) {
                                finish_fetch_dispatch(dispatch, SWInterceptOutcome::Failed);
                                return;
                            }
                            out.body = bytes;
                            finish_fetch_dispatch(dispatch, SWInterceptOutcome::Responded, out);
                        });
}

// The activated worker controlling the client at `client_url`, if any.
std::shared_ptr<SWWorkerRecord> controller_for_client(
    const std::string& client_url, std::shared_ptr<SWContainerState>* state_out = nullptr) {
    Url parsed;
    if (client_url.empty() || !Url::parse(client_url, std::string_view{}, parsed)) return nullptr;
    if (parsed.scheme != "http" && parsed.scheme != "https") return nullptr;
    const std::string origin = cache_origin_key(client_url);
    const std::string normalized = parsed.href(true);
    auto& registry = sw_registry();
    std::shared_ptr<SWContainerState> state;
    {
        std::lock_guard<std::mutex> lock(registry.mutex);
        const auto it = registry.containers.find(origin);
        if (it == registry.containers.end()) return nullptr;
        for (const auto& candidate : it->second) {
            if (candidate->client_url == normalized) {
                state = candidate;
                break;
            }
        }
    }
    if (!state) return nullptr;
    if (state_out) *state_out = state;
    std::shared_ptr<SWWorkerRecord> worker;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        worker = state->controller;
    }
    if (!worker) return nullptr;
    std::lock_guard<std::mutex> lock(worker->mutex);
    if (worker->state != "activated") return nullptr;
    return worker;
}

// Ask `worker` about one request and wait for its answer, with a limit:
// the asking thread is a load of some kind, and a worker that never
// answers must not hold it forever. A timeout falls through to the
// network, as a worker that does not respondWith does.
SWInterceptResult dispatch_fetch_to_worker(const std::shared_ptr<SWWorkerRecord>& worker,
                                           const SWFetchRequestData& reqdata) {
    std::function<void(const std::shared_ptr<FetchDispatchState>&, const SWFetchRequestData&)> dispatcher;
    EventLoop* loop = nullptr;
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        dispatcher = worker->fetch_dispatcher;
        loop = worker->loop;
    }
    if (!dispatcher || !loop) return {};
    auto dispatch = std::make_shared<FetchDispatchState>();
    loop->post_task([dispatcher, dispatch, reqdata]() { dispatcher(dispatch, reqdata); });
    std::unique_lock<std::mutex> lock(dispatch->mutex);
    if (!dispatch->cv.wait_for(lock, std::chrono::seconds(5), [&] { return dispatch->done; })) {
        dispatch->abandoned = true;
        lock.unlock();
        return {};
    }
    SWInterceptResult result;
    result.outcome = dispatch->outcome;
    result.response = dispatch->response;
    return result;
}

// ------------------------------------------------------------ worker thread

struct LifecycleEvent {
    std::mutex mutex;
    int pending{0};
    bool complete{false};
    bool failed{false};
    bool fired{false};
    std::function<void(bool ok)> settled;

    void add(const JsValue& promise) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            ++pending;
        }
        Promise::subscribe(Promise::to_promise(promise),
                           [this](bool rejected, const JsValue&) {
                               std::function<void(bool)> fire;
                               {
                                   std::lock_guard<std::mutex> lock(mutex);
                                   if (rejected) failed = true;
                                   if (--pending == 0 && complete && !fired) {
                                       fired = true;
                                       fire = settled;
                                       settled = nullptr;
                                   }
                               }
                               if (fire) fire(!failed);
                           },
                           js_roots({promise}));
    }

    void finish() {
        std::function<void(bool)> fire;
        {
            std::lock_guard<std::mutex> lock(mutex);
            complete = true;
            if (pending == 0 && !fired) {
                fired = true;
                fire = settled;
                settled = nullptr;
            }
        }
        if (fire) fire(!failed);
    }

    void fail() {
        std::lock_guard<std::mutex> lock(mutex);
        failed = true;
    }

    bool dispatch_complete() {
        std::lock_guard<std::mutex> lock(mutex);
        return complete;
    }
};

void resolve_skip_promises(const std::shared_ptr<SWWorkerRecord>& worker) {
    std::vector<std::shared_ptr<PromiseData>> promises;
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        promises = worker->skip_promises;
        worker->skip_promises.clear();
    }
    for (const auto& pdata : promises) Promise::resolve(pdata, JsValue::make_undefined());
}

void terminate_worker_thread(const std::shared_ptr<SWWorkerRecord>& worker, bool join_it) {
    if (worker->control) worker->control->terminated.store(true, std::memory_order_release);
    std::thread thread;
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        thread = std::move(worker->thread);
    }
    if (!thread.joinable()) return;
    if (join_it && thread.get_id() != std::this_thread::get_id()) {
        thread.join();
    } else {
        thread.detach();
    }
}

void make_worker_redundant(const std::shared_ptr<SWWorkerRecord>& worker,
                           const std::shared_ptr<SWRegistrationRecord>& record) {
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        if (worker->state == "redundant") return;
    }
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        if (record->installing == worker) record->installing = nullptr;
        if (record->waiting == worker) record->waiting = nullptr;
        if (record->active == worker) record->active = nullptr;
    }
    set_worker_state(worker, "redundant");
    resolve_skip_promises(worker);
    bool no_workers = false;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        no_workers = !record->installing && !record->waiting && !record->active;
    }
    if (no_workers) erase_registration(record);
    terminate_worker_thread(worker, false);
}

// The service worker global's event listeners, held by the thread that
// runs the script and by the native add/removeEventListener functions.
struct SWGlobalState {
    std::mutex mutex;
    ListenerMap listeners;
};

void activate_claims(const std::shared_ptr<SWWorkerRecord>& worker,
                       const std::shared_ptr<SWRegistrationRecord>& record);
void resolve_ready_containers(const std::shared_ptr<SWRegistrationRecord>& record);
bool registration_controls_any_client(const std::shared_ptr<SWRegistrationRecord>& record);
std::shared_ptr<JsStructuredClone> sw_clone_post_message(const JsValue& value, const JsValue& transfer_arg);
std::vector<JsValue> packet_message_ports(JsStructuredClone& packet);

void sw_thread_main(std::shared_ptr<SWWorkerRecord> worker,
                    std::shared_ptr<SWRegistrationRecord> record, std::string script_bytes) {
    Heap::enter_new_agent();
    EventLoop loop;
    EventLoop::set_current(&loop);
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        worker->loop = &loop;
    }
    struct LoopGuard {
        std::shared_ptr<SWWorkerRecord> worker;
        ~LoopGuard() {
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                worker->loop = nullptr;
            }
            EventLoop::set_current(nullptr);
        }
    } loop_guard{worker};

    const std::string script_url = worker->script_url;
    ResourceRequestContext sw_context;
    sw_context.document_url = script_url;
    sw_context.base_url = script_url;

    JsInterpreter interp(nullptr);
    auto env = interp.global_env();

    auto global_state = std::make_shared<SWGlobalState>();

    // self, location, and the SW globals over the interpreter's own.
    JsValue self_obj = JsValue::make_object(Heap::default_heap().allocate_object());
    self_obj.set_property("self", self_obj);
    {
        JsValue location = JsValue::make_object();
        Url parsed;
        if (Url::parse(script_url, std::string_view{}, parsed)) {
            location.set_property("href", JsValue::make_string(parsed.href(true)));
            location.set_property("origin", JsValue::make_string(parsed.origin()));
            location.set_property("protocol", JsValue::make_string(parsed.scheme + ":"));
            location.set_property("host", JsValue::make_string(parsed.host));
            location.set_property("hostname", JsValue::make_string(parsed.host));
            location.set_property("port", JsValue::make_string(
                parsed.port >= 0 ? std::to_string(parsed.port) : std::string()));
            location.set_property("pathname", JsValue::make_string(path_of(parsed)));
            location.set_property("search",
                                  JsValue::make_string(parsed.has_query ? "?" + parsed.query : ""));
            location.set_property("hash",
                                  JsValue::make_string(parsed.has_fragment ? "#" + parsed.fragment : ""));
        }
        env->define("location", location);
        self_obj.set_property("location", location);
    }
    env->define("self", self_obj);

    auto cache_globals = make_cache_storage_globals(
        cache_origin_key(script_url), [sw_context]() { return sw_context; });
    env->define("CacheStorage", cache_globals.storage_ctor);
    env->define("Cache", cache_globals.cache_ctor);
    env->define("caches", cache_globals.caches);

    env->define("fetch", JsValue::make_native_function(
        [sw_context](const std::vector<JsValue>& args) {
            return FetchAPI::fetch(args, sw_context);
        }));
    // importScripts (step 4): fetch and evaluate, here on the worker
    // thread, recording what was pulled in -- those bytes are part of
    // the worker's identity when a later update byte-compares.
    env->define("importScripts", JsValue::make_native_function(
        [&interp, worker, sw_context, script_url](const std::vector<JsValue>& args) {
            for (const auto& arg : args) {
                const std::string text = url_info_text(arg);
                Url parsed;
                if (!Url::parse(text, script_url, parsed))
                    js_throw_type_error("Failed to execute 'importScripts' on 'WorkerGlobalScope': '" + text +
                                        "' is not a valid URL.");
                ResourceRequestContext ictx = sw_context;
                ictx.bypass_service_worker = true;
                ictx.mode = RequestMode::NoCors;
                const std::string absolute = parsed.href(true);
                // A worker restored from disk (step 6) replays the
                // imports it saved before the restart instead of
                // refetching them; the saved bytes are its identity.
                bool replayed = false;
                std::string saved_body;
                {
                    std::lock_guard<std::mutex> lock(worker->mutex);
                    if (worker->restored_import_next < worker->restored_imports.size() &&
                        worker->restored_imports[worker->restored_import_next].first == absolute) {
                        saved_body = worker->restored_imports[worker->restored_import_next].second;
                        ++worker->restored_import_next;
                        replayed = true;
                    }
                }
                ResourceResponse resp;
                if (replayed) {
                    resp.success = true;
                    resp.status_code = 200;
                    resp.content_type = "text/javascript";
                    resp.body = saved_body;
                } else {
                    resp = ResourceLoader::load_for_page(absolute, ictx);
                }
                if (!resp.success || resp.status_code >= 400)
                    js_throw_error(JsErrorKind::Error,
                                   "NetworkError: Failed to execute 'importScripts' on 'WorkerGlobalScope': " +
                                       (resp.error_message.empty()
                                            ? "Failed to fetch '" + absolute + "'."
                                            : resp.error_message));
                if (!WorkerObject::is_javascript_mime_type(resp.content_type))
                    js_throw_error(JsErrorKind::Error,
                                   "NetworkError: Failed to execute 'importScripts' on 'WorkerGlobalScope': "
                                   "Refused to execute '" +
                                       absolute + "': not a JavaScript MIME type.");
                {
                    std::lock_guard<std::mutex> lock(worker->mutex);
                    worker->import_urls.push_back(absolute);
                    worker->import_bytes += "\n" + absolute + "\n" + resp.body;
                    if (!replayed) worker->imports.emplace_back(absolute, resp.body);
                }
                interp.run(resp.body);
            }
            return JsValue::make_undefined();
        }));
    env->define("Request", RequestObject::create_constructor(
        [sw_context]() { return sw_context; }));
    // This realm's service-worker constructors, so `self.registration` is
    // a registration of this realm.
    auto sw_globals = install_service_worker_builtins();
    env->define("ServiceWorkerRegistration", sw_globals.registration_ctor);
    env->define("ServiceWorker", sw_globals.worker_ctor);
    env->define("FetchEvent", make_fetch_event_constructor());
    env->define("registration", registration_wrapper(record, true));

    // The lifecycle, as tasks on this thread's loop, so its handlers run
    // beside the script's own timers and fetches.
    std::function<void()> begin_activation;
    std::function<void()> maybe_activate;

    auto dispatch_to_script = [global_state, self_obj](const std::string& type,
                                                       const std::shared_ptr<LifecycleEvent>& ev) {
        JsValue event = JsValue::make_object();
        event.set_property("type", JsValue::make_string(type));
        event.set_property("target", self_obj);
        event.set_property("currentTarget", self_obj);
        event.set_property("bubbles", JsValue::make_boolean(false));
        event.set_property("cancelable", JsValue::make_boolean(true));
        event.set_property("composed", JsValue::make_boolean(false));
        event.set_property("defaultPrevented", JsValue::make_boolean(false));
        event.set_property("waitUntil", JsValue::make_native_function(
            [ev](const std::vector<JsValue>& args) {
                if (!args.empty()) {
                    if (ev->dispatch_complete()) {
                        throw_dom(dom::current_realm(), "InvalidStateError",
                                  "The event has already finished dispatching.");
                    }
                    ev->add(args[0]);
                }
                return JsValue::make_undefined();
            }));
        auto noop = [](const std::vector<JsValue>&) { return JsValue::make_undefined(); };
        event.set_property("preventDefault", js_make_native("preventDefault", 0, noop));
        event.set_property("stopPropagation", js_make_native("stopPropagation", 0, noop));
        event.set_property("stopImmediatePropagation",
                           js_make_native("stopImmediatePropagation", 0, noop));

        std::vector<ListenerEntry> listeners;
        {
            std::lock_guard<std::mutex> lock(global_state->mutex);
            const auto it = global_state->listeners.find(type);
            if (it != global_state->listeners.end()) listeners = it->second;
        }
        bool threw = false;
        for (const auto& [fn, held] : listeners) {
            (void)held;
            try {
                fn.call({event});
            } catch (const JsThrow&) {
                threw = true;
            }
        }
        if (threw) ev->fail();
        ev->finish();
        return threw;
    };

    // Fetch events (step 3): the dispatcher a controlled client's request
    // is posted to on this loop. It builds the FetchEvent here, in this
    // realm, calls the fetch listeners, and decides the outcome in the
    // shared dispatch state the asking thread is waiting on.
    // Clients (step 5): the Client/WindowClient faces of this scope.
    // A client is a window client whose record is the page's container
    // state; wrappers are made once per client (clients.get(id) is the
    // clients.matchAll() object, as in a browser) and rooted for this
    // thread's loop while the thread lives.
    JsValue client_proto = JsValue::make_object();
    set_to_string_tag(client_proto.object_val, "Client");
    JsValue client_ctor = js_make_native("Client", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Illegal constructor");
            return JsValue::make_undefined();
        });
    client_ctor.set_property("prototype", client_proto);
    client_ctor.set_payload_captured({client_proto});
    if (client_proto.object_val) js_define_hidden(client_proto.object_val, "constructor", client_ctor);
    env->define("Client", client_ctor);

    JsValue window_client_proto = JsValue::make_object();
    if (window_client_proto.object_val) window_client_proto.object_val->prototype = client_proto.object_val;
    set_to_string_tag(window_client_proto.object_val, "WindowClient");
    JsValue window_client_ctor = js_make_native("WindowClient", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Illegal constructor");
            return JsValue::make_undefined();
        });
    window_client_ctor.set_property("prototype", window_client_proto);
    window_client_ctor.set_payload_captured({window_client_proto, client_proto});
    if (window_client_proto.object_val)
        js_define_hidden(window_client_proto.object_val, "constructor", window_client_ctor);
    env->define("WindowClient", window_client_ctor);

    std::map<const SWContainerState*, JsValue> client_wrappers;
    loop.add_gc_root_provider(worker.get(), [&client_wrappers](std::vector<JsValue*>& roots) {
        for (auto& [state, wrapper] : client_wrappers) {
            (void)state;
            roots.push_back(&wrapper);
        }
    });
    std::function<JsValue(const std::shared_ptr<SWContainerState>&)> client_wrapper =
        [&client_wrappers, window_client_proto](const std::shared_ptr<SWContainerState>& state) {
            const auto it = client_wrappers.find(state.get());
            if (it != client_wrappers.end()) return it->second;
            JsValue inst = JsValue::make_object();
            if (inst.object_val) {
                inst.object_val->prototype = window_client_proto.object_val;
                inst.object_val->exotic = std::make_shared<SWClientExotic>(state);
            }
            client_wrappers.emplace(state.get(), inst);
            return inst;
        };

    if (JsObject* proto = client_proto.object_val) {
        define_proto_getter(proto, "id", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'id' requires a Client receiver.");
            std::lock_guard<std::mutex> lock(self->state->mutex);
            return JsValue::make_string(self->state->id);
        });
        define_proto_getter(proto, "url", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'url' requires a Client receiver.");
            std::lock_guard<std::mutex> lock(self->state->mutex);
            return JsValue::make_string(self->state->client_url);
        });
        define_proto_getter(proto, "type", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'type' requires a Client receiver.");
            return JsValue::make_string("window");
        });
    }
    if (JsObject* proto = window_client_proto.object_val) {
        define_proto_getter(proto, "frameType", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'frameType' requires a WindowClient receiver.");
            return JsValue::make_string("top-level");
        });
        define_proto_getter(proto, "visibilityState", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'visibilityState' requires a WindowClient receiver.");
            return JsValue::make_string("visible");
        });
        define_proto_getter(proto, "focused", [](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'focused' requires a WindowClient receiver.");
            std::lock_guard<std::mutex> lock(self->state->mutex);
            return JsValue::make_boolean(self->state->focused);
        });
    }

    // Worker -> page delivery (step 5): the packet materializes on the
    // client's loop, in its realm, and its message listeners run there
    // with this worker as the source. A packet that will not
    // materialize is a messageerror, as dedicated workers answer.
    auto deliver_client_message = [worker](const std::shared_ptr<SWContainerState>& state,
                                           const std::shared_ptr<JsStructuredClone>& packet) {
        std::string origin;
        {
            std::string script_url;
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                script_url = worker->script_url;
            }
            Url parsed;
            if (Url::parse(script_url, std::string_view{}, parsed)) {
                origin = parsed.origin();
                if (origin == "null") origin = "";
            }
        }
        std::vector<ListenerEntry> message_listeners, error_listeners;
        JsValue wrapper;
        EventLoop* loop = nullptr;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            wrapper = state->wrapper;
            loop = state->loop;
            if (const auto it = state->listeners.find("message"); it != state->listeners.end())
                message_listeners = it->second;
            if (const auto it = state->listeners.find("messageerror"); it != state->listeners.end())
                error_listeners = it->second;
        }
        std::vector<JsRootSet> roots;
        for (const auto& [fn, held] : message_listeners) roots.push_back(held);
        for (const auto& [fn, held] : error_listeners) roots.push_back(held);
        dispatch_on_loop(loop,
            [worker, packet, message_listeners, error_listeners, wrapper, origin]() mutable {
                JsValue data;
                const bool ok = js_read_structured_clone(*packet, data);
                JsValue event = make_event_js(ok ? "message" : "messageerror", wrapper);
                event.set_property("data", ok ? data : JsValue::make_undefined());
                event.set_property("origin", JsValue::make_string(origin));
                event.set_property("source", worker_wrapper(worker));
                event.set_property("ports", dom::frozen_ports(
                    ok ? packet_message_ports(*packet) : std::vector<JsValue>{}));
                event.set_property("lastEventId", JsValue::make_string(""));
                call_listeners(ok ? message_listeners : error_listeners, event);
            },
            std::move(roots));
    };

    if (JsObject* proto = client_proto.object_val) {
        js_define_method(proto, "postMessage", 1,
            [deliver_client_message](const std::vector<JsValue>& args) {
                const auto self = client_of(JsValue::current_this());
                if (!self)
                    js_throw_type_error("Illegal invocation: Client.prototype.postMessage requires a Client receiver.");
                if (args.empty()) return JsValue::make_undefined();
                auto packet = sw_clone_post_message(
                    args[0], args.size() > 1 ? args[1] : JsValue::make_undefined());
                deliver_client_message(self->state, packet);
                return JsValue::make_undefined();
            });
    }
    if (JsObject* proto = window_client_proto.object_val) {
        js_define_method(proto, "focus", 0, [client_wrapper](const std::vector<JsValue>&) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: WindowClient.prototype.focus requires a WindowClient receiver.");
            auto& registry = sw_registry();
            std::vector<std::shared_ptr<SWContainerState>> states;
            {
                std::lock_guard<std::mutex> lock(registry.mutex);
                const auto it = registry.containers.find(self->state->origin_key);
                if (it != registry.containers.end()) states = it->second;
            }
            for (const auto& state : states) {
                std::lock_guard<std::mutex> lock(state->mutex);
                state->focused = (state == self->state);
            }
            return Promise::make_resolved(client_wrapper(self->state));
        });
        // navigate re-targets the client record (its URL and its
        // controller follow the new URL); it does not load the page
        // into it, there being no window machinery to load into.
        js_define_method(proto, "navigate", 1, [client_wrapper](const std::vector<JsValue>& args) {
            const auto self = client_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: WindowClient.prototype.navigate requires a WindowClient receiver.");
            if (args.empty())
                js_throw_type_error("Failed to execute 'navigate' on 'WindowClient': 1 argument required, but only 0 present.");
            const std::string text = url_info_text(args[0]);
            std::string current_url;
            {
                std::lock_guard<std::mutex> lock(self->state->mutex);
                current_url = self->state->client_url;
            }
            Url parsed;
            if (!Url::parse(text, current_url, parsed))
                return rejected_type("Failed to execute 'navigate' on 'WindowClient': '" + text +
                                     "' is not a valid URL.");
            const std::string normalized = parsed.href(true);
            if (cache_origin_key(normalized) != self->state->origin_key)
                return rejected_type("Failed to execute 'navigate' on 'WindowClient': the URL must be "
                                     "same-origin with the client.");
            std::shared_ptr<SWWorkerRecord> new_controller;
            if (const auto record = registration_for_client(self->state->origin_key, normalized)) {
                std::lock_guard<std::mutex> lock(record->mutex);
                new_controller = record->active;
            }
            bool changed = false;
            {
                std::lock_guard<std::mutex> lock(self->state->mutex);
                changed = self->state->client_url != normalized ||
                          self->state->controller != new_controller;
                self->state->client_url = normalized;
                self->state->controller = new_controller;
            }
            if (changed) fire_controllerchange(self->state);
            return Promise::make_resolved(client_wrapper(self->state));
        });
    }

    auto dispatch_fetch_event =
        [global_state, self_obj](const std::shared_ptr<FetchDispatchState>& dispatch,
                                 const SWFetchRequestData& reqdata) {
            auto req = std::make_shared<RequestObject>();
            req->url = reqdata.url;
            req->method = reqdata.method;
            req->headers = std::make_shared<HeadersObject>();
            req->headers->map = reqdata.headers;
            if (!reqdata.body.empty()) {
                req->body->present = true;
                req->body->bytes = reqdata.body;
            }
            JsValue request_js = RequestObject::create_js_instance(req);

            JsValue event = JsValue::make_object();
            if (event.object_val) {
                if (SWProtos protos = current_sw_protos(); protos.fetch_event)
                    event.object_val->prototype = protos.fetch_event;
            }
            event.set_property("type", JsValue::make_string("fetch"));
            event.set_property("target", self_obj);
            event.set_property("currentTarget", self_obj);
            event.set_property("bubbles", JsValue::make_boolean(false));
            event.set_property("cancelable", JsValue::make_boolean(true));
            event.set_property("composed", JsValue::make_boolean(false));
            event.set_property("defaultPrevented", JsValue::make_boolean(false));
            event.set_property("request", request_js);
            event.set_property("clientId", JsValue::make_string(reqdata.client_id));
            event.set_property("respondWith", JsValue::make_native_function(
                [dispatch](const std::vector<JsValue>& args) {
                    std::lock_guard<std::mutex> lock(dispatch->mutex);
                    if (!dispatch->dispatching)
                        throw_dom(dom::current_realm(), "InvalidStateError",
                                  "The event has already finished dispatching");
                    if (dispatch->responded)
                        throw_dom(dom::current_realm(), "InvalidStateError",
                                  "respondWith has already been called for this event");
                    if (args.empty() || args[0].is_undefined())
                        js_throw_type_error("Failed to execute 'respondWith' on 'FetchEvent': 1 argument required, but only 0 present");
                    dispatch->responded = true;
                    if (ResponseObject::from_js_value(args[0]))
                        dispatch->respond_value = args[0];
                    else if (Promise::is_promise(args[0]))
                        dispatch->respond_promise = args[0];
                    else
                        dispatch->respond_invalid = true;
                    return JsValue::make_undefined();
                }));
            event.set_property("waitUntil", JsValue::make_native_function(
                [dispatch](const std::vector<JsValue>& args) {
                    if (args.empty()) return JsValue::make_undefined();
                    {
                        std::lock_guard<std::mutex> lock(dispatch->mutex);
                        if (!dispatch->dispatching)
                            throw_dom(dom::current_realm(), "InvalidStateError",
                                      "The event has already finished dispatching");
                        ++dispatch->pending;
                    }
                    Promise::subscribe(Promise::to_promise(args[0]),
                                       [dispatch](bool, const JsValue&) {
                                           std::lock_guard<std::mutex> lock(dispatch->mutex);
                                           --dispatch->pending;
                                       },
                                       js_roots({args[0]}));
                    return JsValue::make_undefined();
                }));
            auto noop = [](const std::vector<JsValue>&) { return JsValue::make_undefined(); };
            event.set_property("preventDefault", js_make_native("preventDefault", 0, noop));
            event.set_property("stopPropagation", js_make_native("stopPropagation", 0, noop));
            event.set_property("stopImmediatePropagation",
                               js_make_native("stopImmediatePropagation", 0, noop));

            std::vector<ListenerEntry> listeners;
            {
                std::lock_guard<std::mutex> lock(global_state->mutex);
                const auto it = global_state->listeners.find("fetch");
                if (it != global_state->listeners.end()) listeners = it->second;
            }
            {
                std::lock_guard<std::mutex> lock(dispatch->mutex);
                dispatch->dispatching = true;
            }
            for (const auto& [fn, held] : listeners) {
                (void)held;
                try {
                    fn.call({event});
                } catch (const JsThrow&) {
                    // A listener's exception is reported, not fatal to the dispatch.
                }
            }
            JsValue respond_value;
            JsValue respond_promise;
            bool responded = false;
            bool invalid = false;
            {
                std::lock_guard<std::mutex> lock(dispatch->mutex);
                dispatch->dispatching = false;
                responded = dispatch->responded;
                invalid = dispatch->respond_invalid;
                respond_value = dispatch->respond_value;
                respond_promise = dispatch->respond_promise;
            }
            if (!responded) {
                finish_fetch_dispatch(dispatch, SWInterceptOutcome::Fallthrough);
                return;
            }
            if (invalid) {
                finish_fetch_dispatch(dispatch, SWInterceptOutcome::Failed);
                return;
            }
            if (!respond_promise.is_undefined()) {
                Promise::subscribe(Promise::state_of(respond_promise),
                                   [dispatch](bool rejected, const JsValue& value) {
                                       if (rejected) {
                                           finish_fetch_dispatch(dispatch, SWInterceptOutcome::Failed);
                                           return;
                                       }
                                       finish_with_worker_response(dispatch, value);
                                   },
                                   js_roots({respond_promise, event}));
                return;
            }
            finish_with_worker_response(dispatch, respond_value);
        };
    // Messages from pages (step 5): decode the page's packet here, in
    // this realm, and dispatch a message event whose source is the
    // sending client.
    auto dispatch_message_event =
        [global_state, self_obj, &client_wrapper](const std::shared_ptr<JsStructuredClone>& packet,
                                                  const std::shared_ptr<SWContainerState>& source,
                                                  const std::string& origin) {
            JsValue data;
            const bool ok = packet && js_read_structured_clone(*packet, data);
            JsValue event = make_event_js(ok ? "message" : "messageerror", self_obj);
            event.set_property("data", ok ? data : JsValue::make_undefined());
            event.set_property("origin", JsValue::make_string(origin));
            event.set_property("source", source ? client_wrapper(source) : JsValue::make_null());
            event.set_property("ports", dom::frozen_ports(
                ok ? packet_message_ports(*packet) : std::vector<JsValue>{}));
            event.set_property("lastEventId", JsValue::make_string(""));
            std::vector<ListenerEntry> listeners;
            {
                std::lock_guard<std::mutex> lock(global_state->mutex);
                const auto it = global_state->listeners.find(ok ? "message" : "messageerror");
                if (it != global_state->listeners.end()) listeners = it->second;
            }
            call_listeners(listeners, event);
        };
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        worker->fetch_dispatcher = dispatch_fetch_event;
        worker->message_dispatcher = dispatch_message_event;
    }

    begin_activation = [worker, record, &dispatch_to_script]() {
        set_worker_state(worker, "activating");
        auto ev = std::make_shared<LifecycleEvent>();
        ev->settled = [worker, record](bool ok) {
            if (!ok) {
                make_worker_redundant(worker, record);
                return;
            }
            // State before publication: the slots are read from page
            // threads under this record's mutex and the state under the
            // worker's, in separate JS reads, so publishing first would
            // let a reader see the active slot holding a worker still
            // "activating". Set the state first and the active slot
            // never holds a worker that is not activated.
            set_worker_state(worker, "activated");
            std::shared_ptr<SWWorkerRecord> previous;
            std::shared_ptr<SWWorkerRecord> replaced_waiting;
            {
                std::lock_guard<std::mutex> lock(record->mutex);
                previous = record->active;
                replaced_waiting =
                    (record->waiting && record->waiting != worker) ? record->waiting : nullptr;
                record->active = worker;
                record->waiting = nullptr;
                record->installing = nullptr;
            }
            persist_origin_registrations(record->origin_key);
            resolve_skip_promises(worker);
            if (previous && previous != worker) {
                make_worker_redundant(previous, record);
            }
            if (replaced_waiting && replaced_waiting != worker) {
                make_worker_redundant(replaced_waiting, record);
            }
            // Claims made for this activation take effect now.
            bool claim = false;
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                claim = worker->claim;
            }
            if (claim) activate_claims(worker, record);
            resolve_ready_containers(record);
        };
        if (dispatch_to_script("activate", ev)) {
            // A listener threw: the event already finished without it.
        }
    };

    maybe_activate = [worker, &begin_activation]() {
        bool waiting = false;
        {
            std::lock_guard<std::mutex> lock(worker->mutex);
            waiting = worker->state == "installed";
        }
        if (waiting) begin_activation();
    };

    env->define("clients", [&]() {
        JsValue clients = JsValue::make_object();
        clients.set_property("claim", JsValue::make_native_function(
            [worker, record](const std::vector<JsValue>&) {
                {
                    std::lock_guard<std::mutex> lock(worker->mutex);
                    worker->claim = true;
                }
                // Claiming after activation applies at once; during
                // activate it is applied when the event settles.
                std::string state;
                EventLoop* worker_loop = nullptr;
                {
                    std::lock_guard<std::mutex> lock(worker->mutex);
                    state = worker->state;
                    worker_loop = worker->loop;
                }
                if (state == "activated" && worker_loop) {
                    worker_loop->post_task([worker, record]() { activate_claims(worker, record); });
                }
                return Promise::make_resolved(JsValue::make_undefined());
            }));
        clients.set_property("matchAll", JsValue::make_native_function(
            [worker, script_url, client_wrapper](const std::vector<JsValue>& args) {
                std::string type = "window";
                bool include_uncontrolled = false;
                if (!args.empty() && args[0].is_object()) {
                    JsValue t = args[0].get_property("type");
                    if (t.type == JsType::String && !t.to_string().empty()) type = t.to_string();
                    include_uncontrolled = args[0].get_property("includeUncontrolled").is_truthy();
                }
                std::vector<JsValue> out;
                if (type == "window" || type == "all") {
                    auto& registry = sw_registry();
                    std::vector<std::shared_ptr<SWContainerState>> states;
                    {
                        std::lock_guard<std::mutex> lock(registry.mutex);
                        const auto it = registry.containers.find(cache_origin_key(script_url));
                        if (it != registry.containers.end()) states = it->second;
                    }
                    for (const auto& state : states) {
                        bool controlled_by_me = false;
                        {
                            std::lock_guard<std::mutex> lock(state->mutex);
                            controlled_by_me = (state->controller == worker);
                        }
                        if (controlled_by_me || include_uncontrolled)
                            out.push_back(client_wrapper(state));
                    }
                }
                return Promise::make_resolved(JsValue::make_array(out));
            }));
        clients.set_property("get", JsValue::make_native_function(
            [script_url, client_wrapper](const std::vector<JsValue>& args) {
                if (args.empty()) return Promise::make_resolved(JsValue::make_undefined());
                const std::string wanted = js_to_string(args[0]);
                auto& registry = sw_registry();
                std::vector<std::shared_ptr<SWContainerState>> states;
                {
                    std::lock_guard<std::mutex> lock(registry.mutex);
                    const auto it = registry.containers.find(cache_origin_key(script_url));
                    if (it != registry.containers.end()) states = it->second;
                }
                for (const auto& state : states) {
                    bool matches = false;
                    {
                        std::lock_guard<std::mutex> lock(state->mutex);
                        matches = (state->id == wanted);
                    }
                    if (matches) return Promise::make_resolved(client_wrapper(state));
                }
                return Promise::make_resolved(JsValue::make_undefined());
            }));
        clients.set_property("openWindow", JsValue::make_native_function(
            [](const std::vector<JsValue>&) {
                return rejected_type("Failed to execute 'openWindow' on 'Clients': openWindow is not implemented.");
            }));
        return clients;
    }());

    env->define("skipWaiting", JsValue::make_native_function(
        [worker, record, maybe_activate](const std::vector<JsValue>&) {
            auto pdata = std::make_shared<PromiseData>();
            JsValue promise = Promise::create_promise_instance(pdata);
            bool activated = false;
            EventLoop* worker_loop = nullptr;
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                worker->skip_waiting = true;
                worker->skip_promises.push_back(pdata);
                activated = worker->state == "activated" || worker->state == "redundant";
                worker_loop = worker->loop;
            }
            if (activated) {
                Promise::resolve(pdata, JsValue::make_undefined());
            } else if (worker_loop) {
                // If the worker is already waiting, wake its lifecycle.
                worker_loop->post_task([maybe_activate]() { maybe_activate(); });
            }
            return promise;
        }));

    env->define("addEventListener", JsValue::make_native_function(
        [global_state](const std::vector<JsValue>& args) {
            add_listener(global_state->listeners, global_state->mutex, args);
            return JsValue::make_undefined();
        }));
    env->define("removeEventListener", JsValue::make_native_function(
        [global_state](const std::vector<JsValue>& args) {
            remove_listener(global_state->listeners, global_state->mutex, args);
            return JsValue::make_undefined();
        }));

    // Mirror the SW globals onto self, as a worker scope does.
    for (const char* name : {"location", "caches", "CacheStorage", "Cache", "registration",
                             "Client", "WindowClient", "clients", "skipWaiting", "importScripts",
                             "addEventListener", "removeEventListener",
                             "ServiceWorkerRegistration", "ServiceWorker", "FetchEvent",
                             "fetch", "Request", "Headers", "Response", "URL", "URLSearchParams",
                             "Blob", "File", "Event", "EventTarget", "CustomEvent", "MessageEvent"}) {
        JsValue value = env->get(name);
        if (!value.is_undefined()) self_obj.set_property(name, value);
    }

    bool eval_ok = true;
    try {
        // run(), not eval(): eval reports a throwing script and answers
        // undefined, but registration must know the script failed.
        interp.run(script_bytes);
    } catch (const JsThrow&) {
        eval_ok = false;
    }

    EventLoop* page_loop = worker->page_loop;
    auto register_promise = worker->register_promise;
    if (page_loop && register_promise) {
        page_loop->post_task(
            [worker, record, register_promise, eval_ok]() {
                if (eval_ok) {
                    Promise::resolve(register_promise, registration_wrapper(record));
                } else {
                    make_worker_redundant(worker, record);
                    Promise::reject(register_promise, type_error_value(
                        "Failed to register a ServiceWorker: evaluating the script failed."));
                }
            },
            {});
    }
    if (!eval_ok) {
        make_worker_redundant(worker, record);
        return;
    }

    if (!worker->restored_state.empty()) {
        // Restored from disk (step 6): this worker already went
        // through install (and activate, if it is the active one)
        // before the restart, so evaluating its script is all that
        // happens -- the lifecycle does not run again.
        set_worker_state(worker, worker->restored_state);
    } else {
    // Install, as the first task after evaluation.
    loop.post_task([worker, record, &dispatch_to_script, &begin_activation]() {
        auto ev = std::make_shared<LifecycleEvent>();
        ev->settled = [worker, record, &begin_activation](bool ok) {
            if (!ok) {
                make_worker_redundant(worker, record);
                return;
            }
            bool activate_now = false;
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                activate_now = worker->skip_waiting;
            }
            if (!activate_now && !registration_controls_any_client(record)) {
                // No active worker, or the active worker controls no
                // client: activating now disturbs nobody.
                activate_now = true;
            }
            std::shared_ptr<SWWorkerRecord> replaced_waiting;
            // As in the activation settle above: state before
            // publication, so the waiting slot never holds a worker
            // whose state is not yet "installed".
            if (!activate_now) set_worker_state(worker, "installed");
            {
                std::lock_guard<std::mutex> lock(record->mutex);
                if (activate_now) {
                    // The installing slot clears when activation
                    // settles and the worker becomes active (the
                    // spec's order): until then this worker is still
                    // the registration's installing worker, state
                    // "activating" -- clearing here would leave a
                    // window with no worker in any slot at all.
                } else {
                    replaced_waiting = record->waiting;
                    record->waiting = worker;
                    record->installing = nullptr;
                }
            }
            persist_origin_registrations(record->origin_key);
            if (replaced_waiting && replaced_waiting != worker)
                make_worker_redundant(replaced_waiting, record);
            if (activate_now) {
                begin_activation();
            }
        };
        dispatch_to_script("install", ev);
    });
    }

    // Pump this worker's loop until it is told to stop, as a dedicated
    // worker's thread does.
    while (!worker->control->terminated.load(std::memory_order_acquire)) {
        loop.tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}


// ------------------------------------------------------------- proto setup

void spawn_worker_thread(const std::shared_ptr<SWWorkerRecord>& worker,
                         const std::shared_ptr<SWRegistrationRecord>& record,
                         const std::string& script_bytes,
                         const std::shared_ptr<PromiseData>& register_promise) {
    worker->control = std::make_shared<SWThreadControl>();
    worker->page_loop = &EventLoop::default_loop();
    worker->register_promise = register_promise;
    std::thread thread([worker, record, script_bytes]() {
        sw_thread_main(worker, record, script_bytes);
    });
    std::lock_guard<std::mutex> lock(worker->mutex);
    worker->thread = std::move(thread);
}

std::shared_ptr<SWWorkerRecord> make_worker(const std::shared_ptr<SWRegistrationRecord>& record,
                                            const std::string& script_url,
                                            const std::string& script_bytes) {
    auto worker = std::make_shared<SWWorkerRecord>();
    worker->script_url = script_url;
    worker->script_bytes = script_bytes;
    worker->registration = record;
    return worker;
}
// ------------------------------------------------------- persistence
// (step 6) One directory per origin under the host's root, one
// registration.bin in it: every registration of the origin with its
// active and waiting workers' script and import bytes (an installing
// worker is mid-flight and is not saved -- a restart discards it, as
// a browser's does). Rewritten on every registration change,
// atomically (a .tmp sibling renamed over); read back at startup,
// respawning each saved worker from its bytes.
std::string& sw_persist_dir() {
    static std::string dir;
    return dir;
}

std::string sw_origin_dir_name(const std::string& key) {
    std::string out;
    for (const unsigned char c : key)
        out += (std::isalnum(c) || c == '.' || c == '-' || c == '_') ? static_cast<char>(c) : '_';
    return out.empty() ? std::string("_") : out;
}

struct SWBinWriter {
    std::string out;
    void u64(uint64_t v) { for (int i = 0; i < 8; ++i) out += static_cast<char>((v >> (8 * i)) & 0xff); }
    void str(const std::string& s) { u64(s.size()); out += s; }
};

struct SWBinReader {
    const std::string& data;
    size_t pos = 0;
    bool ok = true;
    uint64_t u64() {
        if (pos + 8 > data.size()) { ok = false; return 0; }
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(static_cast<unsigned char>(data[pos + i])) << (8 * i);
        pos += 8;
        return v;
    }
    std::string str() {
        const uint64_t n = u64();
        if (!ok || n > data.size() - pos) { ok = false; return {}; }
        std::string s = data.substr(pos, static_cast<size_t>(n));
        pos += static_cast<size_t>(n);
        return s;
    }
};

struct SWPersistedWorker {
    std::string script_url;
    std::string script_bytes;
    std::vector<std::pair<std::string, std::string>> imports;
    std::string slot;    // "active" | "waiting"
};

struct SWPersistedRegistration {
    std::string scope_url;
    std::string script_url;
    std::vector<SWPersistedWorker> workers;
};

SWPersistedWorker snapshot_sw_worker(const std::shared_ptr<SWWorkerRecord>& worker, const char* slot) {
    SWPersistedWorker out;
    out.slot = slot;
    std::lock_guard<std::mutex> lock(worker->mutex);
    out.script_url = worker->script_url;
    out.script_bytes = worker->script_bytes;
    out.imports = worker->imports;
    return out;
}

void persist_origin_registrations(const std::string& origin_key) {
    const std::string& dir = sw_persist_dir();
    if (dir.empty()) return;
    std::vector<SWPersistedRegistration> regs;
    {
        auto& registry = sw_registry();
        std::vector<std::shared_ptr<SWRegistrationRecord>> records;
        {
            std::lock_guard<std::mutex> lock(registry.mutex);
            const auto it = registry.by_origin.find(origin_key);
            if (it != registry.by_origin.end()) records = it->second;
        }
        for (const auto& record : records) {
            SWPersistedRegistration reg;
            std::shared_ptr<SWWorkerRecord> active, waiting;
            {
                std::lock_guard<std::mutex> lock(record->mutex);
                reg.scope_url = record->scope_url;
                reg.script_url = record->script_url;
                active = record->active;
                waiting = record->waiting;
            }
            if (active) reg.workers.push_back(snapshot_sw_worker(active, "active"));
            if (waiting) reg.workers.push_back(snapshot_sw_worker(waiting, "waiting"));
            regs.push_back(std::move(reg));
        }
    }
    SWBinWriter w;
    w.out = "LBSW1";
    w.str(origin_key);
    w.u64(regs.size());
    for (const auto& reg : regs) {
        w.str(reg.scope_url);
        w.str(reg.script_url);
        w.u64(reg.workers.size());
        for (const auto& worker : reg.workers) {
            w.str(worker.slot);
            w.str(worker.script_url);
            w.str(worker.script_bytes);
            w.u64(worker.imports.size());
            for (const auto& [url, body] : worker.imports) { w.str(url); w.str(body); }
        }
    }
    std::error_code ec;
    const std::filesystem::path origin_dir =
        std::filesystem::path(dir) / sw_origin_dir_name(origin_key);
    std::filesystem::create_directories(origin_dir, ec);
    const std::filesystem::path target = origin_dir / "registration.bin";
    const std::filesystem::path tmp = origin_dir / "registration.bin.tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(w.out.data(), static_cast<std::streamsize>(w.out.size()));
    }
    std::filesystem::rename(tmp, target, ec);
}

void load_persisted_registrations_file(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return;
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (bytes.size() < 5 || bytes.compare(0, 5, "LBSW1") != 0) return;
    SWBinReader r{bytes};
    r.pos = 5;
    const std::string origin_key = r.str();
    const uint64_t count = r.u64();
    std::vector<SWPersistedRegistration> regs;
    for (uint64_t i = 0; i < count && r.ok; ++i) {
        SWPersistedRegistration reg;
        reg.scope_url = r.str();
        reg.script_url = r.str();
        const uint64_t workers = r.u64();
        for (uint64_t j = 0; j < workers && r.ok; ++j) {
            SWPersistedWorker worker;
            worker.slot = r.str();
            worker.script_url = r.str();
            worker.script_bytes = r.str();
            const uint64_t imports = r.u64();
            for (uint64_t k = 0; k < imports && r.ok; ++k) {
                std::string url = r.str();
                std::string body = r.str();
                if (r.ok) worker.imports.emplace_back(std::move(url), std::move(body));
            }
            if (r.ok) reg.workers.push_back(std::move(worker));
        }
        if (r.ok) regs.push_back(std::move(reg));
    }
    if (!r.ok) return;
    for (auto& reg : regs) {
        if (reg.workers.empty()) continue;
        auto record = std::make_shared<SWRegistrationRecord>();
        record->origin_key = origin_key;
        record->scope_url = reg.scope_url;
        record->script_url = reg.script_url;
        {
            auto& registry = sw_registry();
            std::lock_guard<std::mutex> lock(registry.mutex);
            auto& list = registry.by_origin[origin_key];
            if (std::find(list.begin(), list.end(), record) == list.end()) list.push_back(record);
        }
        for (const auto& pw : reg.workers) {
            auto worker = make_worker(record, pw.script_url, pw.script_bytes);
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                worker->imports = pw.imports;
                worker->restored_imports = pw.imports;
                for (const auto& [url, body] : pw.imports) {
                    worker->import_urls.push_back(url);
                    worker->import_bytes += "\n" + url + "\n" + body;
                }
                worker->restored_state = pw.slot == "active" ? "activated" : "installed";
                worker->state = worker->restored_state;
            }
            if (pw.slot == "active") record->active = worker;
            else if (pw.slot == "waiting") record->waiting = worker;
            else continue;
            spawn_worker_thread(worker, record, pw.script_bytes, nullptr);
        }
    }
}

void load_persisted_registrations() {
    const std::string& dir = sw_persist_dir();
    if (dir.empty()) return;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.is_directory(ec))
            load_persisted_registrations_file(entry.path() / "registration.bin");
    }
}

void terminate_all_service_workers() {
    std::vector<std::shared_ptr<SWWorkerRecord>> workers;
    {
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        for (auto& [origin, regs] : registry.by_origin) {
            (void)origin;
            for (const auto& reg : regs) {
                std::lock_guard<std::mutex> rlock(reg->mutex);
                for (auto* slot : {&reg->installing, &reg->waiting, &reg->active})
                    if (*slot) workers.push_back(*slot);
            }
        }
    }
    for (const auto& worker : workers)
        if (worker->control) worker->control->terminated.store(true, std::memory_order_release);
    for (const auto& worker : workers) {
        if (worker->thread.joinable()) {
            if (worker->thread.get_id() == std::this_thread::get_id()) worker->thread.detach();
            else worker->thread.join();
        }
    }
}


ResourceRequestContext container_context(const std::shared_ptr<SWContainerState>& state) {
    if (state->context_fn) return state->context_fn();
    ResourceRequestContext context;
    context.document_url = state->client_url;
    context.base_url = state->client_url;
    return context;
}


// ------------------------------------------------------------ postMessage

// The transfer argument of a service-worker postMessage, read the way
// the dictionary form is read elsewhere in the engine: a list, or an
// options object carrying one as `transfer`.
std::vector<JsValue> sw_post_message_transfer(const JsValue& arg) {
    if (arg.is_undefined()) return {};
    if (!arg.is_object_like())
        js_throw_type_error("Optional transferList argument must be an iterable");
    JsValue transfer = arg.get_property("transfer");
    if (!transfer.is_undefined()) {
        if (!transfer.is_object_like())
            js_throw_type_error("Optional options.transfer argument must be an iterable");
        return js_iterable_to_vector(transfer);
    }
    return js_iterable_to_vector(arg);
}

// Encode a postMessage payload while this agent owns it: the receiver
// materializes an inert packet in its own realm, as dedicated
// workers' messages do. A value that will not clone is a
// DataCloneError here, at the sender, before anything is delivered.
std::shared_ptr<JsStructuredClone> sw_clone_post_message(const JsValue& value,
                                                         const JsValue& transfer_arg) {
    auto packet = std::make_shared<JsStructuredClone>();
    std::string error;
    if (!js_write_structured_clone(value, sw_post_message_transfer(transfer_arg), *packet, error))
        throw_dom(dom::current_realm(), "DataCloneError",
                  error.empty() ? "The value could not be cloned." : error);
    return packet;
}

// The ports a packet carried in its transfer list (and not inside its
// data graph, whose nodes the read already spent): materialized here,
// in the receiving realm, the way the clone reader materializes the
// graph's own.
std::vector<JsValue> packet_message_ports(JsStructuredClone& packet) {
    std::vector<JsValue> ports;
    dom::Realm& realm = dom::current_realm();
    for (auto& slot : packet.transferred_ports) {
        if (!slot) continue;
        auto state = std::dynamic_pointer_cast<MessagePortState>(slot);
        if (!state) continue;
        slot.reset();
        JsValue port_obj = realm.make("MessagePort", state);
        {
            std::lock_guard<std::mutex> lock(state->pending_mutex);
            state->realm_id = realm.id;
            state->agent_loop = &EventLoop::default_loop();
            state->post_to_agent = post_to_current_agent();
            state->object = port_obj;
        }
        ports.push_back(port_obj);
    }
    return ports;
}

// The client (container state) of the page realm asking to post a
// message to a worker: the state whose wrapper was made for this
// realm. Null when the asker has no client record (a worker posting
// to a registration's worker, say): the message still goes, with no
// source.
std::shared_ptr<SWContainerState> container_for_current_realm() {
    dom::Realm& realm = dom::current_realm();
    const JsIntrinsics* intr = realm.intrinsics;
    // Intrinsics are per agent, and every page of this process's test
    // thread is one agent: the realm's document URL says which client
    // is asking, and the realm key only breaks any remaining tie.
    std::string doc_url;
    if (realm.document) {
        Url parsed;
        if (Url::parse(realm.document->url(), std::string_view{}, parsed))
            doc_url = parsed.href(true);
    }
    auto& registry = sw_registry();
    std::vector<std::shared_ptr<SWContainerState>> candidates;
    {
        std::lock_guard<std::mutex> lock(registry.mutex);
        bool from_document = false;
        if (realm.document) {
            const auto it = registry.containers.find(cache_origin_key(realm.document->url()));
            if (it != registry.containers.end()) {
                candidates = it->second;
                from_document = true;
            }
        }
        if (!from_document) {
            for (auto& [origin, states] : registry.containers)
                candidates.insert(candidates.end(), states.begin(), states.end());
        }
    }
    if (!doc_url.empty()) {
        for (const auto& state : candidates) {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->client_url == doc_url) return state;
        }
    }
    for (const auto& state : candidates) {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->realm_key && state->realm_key == intr) return state;
    }
    return nullptr;
}

// The newest worker of a registration: the one an update byte-compares
// against (an installing worker is newer than a waiting one, which is
// newer than the active one).
std::shared_ptr<SWWorkerRecord> newest_worker(const std::shared_ptr<SWRegistrationRecord>& record) {
    std::lock_guard<std::mutex> lock(record->mutex);
    if (record->installing) return record->installing;
    if (record->waiting) return record->waiting;
    return record->active;
}

// The bytes an update byte-compares: the worker's script and what it
// imported while evaluating, in evaluation order.
std::string worker_script_key(const std::shared_ptr<SWWorkerRecord>& worker) {
    std::lock_guard<std::mutex> lock(worker->mutex);
    return worker->script_bytes + worker->import_bytes;
}

bool registration_controls_any_client(const std::shared_ptr<SWRegistrationRecord>& record) {
    std::shared_ptr<SWWorkerRecord> active;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        active = record->active;
    }
    if (!active) return false;
    auto& registry = sw_registry();
    std::lock_guard<std::mutex> lock(registry.mutex);
    const auto it = registry.containers.find(record->origin_key);
    if (it == registry.containers.end()) return false;
    for (const auto& state : it->second) {
        std::lock_guard<std::mutex> slock(state->mutex);
        if (state->controller == active) return true;
    }
    return false;
}

// The shared heart of register() and ServiceWorkerRegistration.update()
// once the script -- and the newest worker's imports -- are fetched:
// unchanged bytes leave the registration alone; changed bytes install
// a new worker. `spawn_pdata` settles as the new worker's evaluation
// does (that is register()'s promise); update() passes its own and
// resolves at once, when its check completes, as the spec resolves it.
void compare_and_maybe_spawn(const std::shared_ptr<SWRegistrationRecord>& record,
                             const std::string& script_url,
                             const std::string& main_bytes,
                             const std::string& imports_key,
                             const std::shared_ptr<PromiseData>& spawn_pdata,
                             bool& created) {
    created = false;
    const std::string fetched_key = main_bytes + imports_key;
    std::shared_ptr<SWWorkerRecord> worker;
    std::shared_ptr<SWWorkerRecord> replaced_installing;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        const std::shared_ptr<SWWorkerRecord> newest =
            record->installing ? record->installing
                               : (record->waiting ? record->waiting : record->active);
        // Record lock then worker lock, as everywhere else.
        if (newest && worker_script_key(newest) == fetched_key) return;
        worker = make_worker(record, script_url, main_bytes);
        replaced_installing = record->installing;
        record->installing = worker;
        record->script_url = script_url;
    }
    {
        // An update can revive a registration that had no workers left
        // (its record was erased with the last redundant one): it is
        // findable again from now on.
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        auto& regs = registry.by_origin[record->origin_key];
        if (std::find(regs.begin(), regs.end(), record) == regs.end()) regs.push_back(record);
    }
    created = true;
    spawn_worker_thread(worker, record, main_bytes, spawn_pdata);
    persist_origin_registrations(record->origin_key);
    if (replaced_installing && replaced_installing != worker)
        make_worker_redundant(replaced_installing, record);
    fire_updatefound(record);
}

// Fetch `urls` in order (the newest worker's imports) and hand back
// their bytes in the same shape importScripts records them, so the
// fetched key and a worker's key are built the same way.
void fetch_imports_key(const ResourceRequestContext& ctx,
                       const std::vector<std::string>& urls,
                       size_t index,
                       std::string accumulated,
                       const std::function<void(bool ok, std::string key)>& done) {
    if (index >= urls.size()) {
        done(true, std::move(accumulated));
        return;
    }
    JsValue fetched = FetchAPI::fetch({JsValue::make_string(urls[index])}, ctx);
    Promise::subscribe(
        Promise::state_of(fetched),
        [ctx, urls, index, accumulated = std::move(accumulated), done, fetched](bool rejected,
                                                                                  const JsValue& value) mutable {
            if (rejected) {
                done(false, {});
                return;
            }
            const auto response = ResponseObject::from_js_value(value);
            if (!response || !response->ok) {
                done(false, {});
                return;
            }
            accumulated += "\n" + urls[index] + "\n" +
                           (response->body && response->body->present ? response->body->bytes : std::string());
            fetch_imports_key(ctx, urls, index + 1, std::move(accumulated), done);
        },
        js_roots({fetched}));
}

JsValue registration_update(const std::shared_ptr<SWRegistrationRecord>& record) {
    auto pdata = std::make_shared<PromiseData>();
    JsValue promise = Promise::create_promise_instance(pdata);
    std::string script_url;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        script_url = record->script_url;
    }
    ResourceRequestContext ctx;
    ctx.document_url = script_url;
    ctx.base_url = script_url;
    ctx.bypass_service_worker = true;
    std::vector<std::string> import_urls;
    if (const auto newest = newest_worker(record)) {
        std::lock_guard<std::mutex> lock(newest->mutex);
        import_urls = newest->import_urls;
    }
    JsValue fetched = FetchAPI::fetch({JsValue::make_string(script_url)}, ctx);
    Promise::subscribe(
        Promise::state_of(fetched),
        [record, pdata, ctx, script_url, import_urls, fetched](bool rejected, const JsValue& value) {
            if (rejected) {
                Promise::reject(pdata, type_error_value(
                    "Failed to execute 'update' on 'ServiceWorkerRegistration': "
                    "the script could not be fetched."));
                return;
            }
            const auto response = ResponseObject::from_js_value(value);
            if (!response || !response->ok) {
                Promise::reject(pdata, type_error_value(
                    "Failed to execute 'update' on 'ServiceWorkerRegistration': bad script (" +
                    std::string(response ? "status " + std::to_string(response->status) : "no response") + ")."));
                return;
            }
            const std::string bytes =
                response->body && response->body->present ? response->body->bytes : std::string();
            fetch_imports_key(ctx, import_urls, 0, {},
                [record, pdata, script_url, bytes](bool ok, std::string key) {
                    if (!ok) {
                        Promise::reject(pdata, type_error_value(
                            "Failed to execute 'update' on 'ServiceWorkerRegistration': "
                            "an imported script could not be fetched."));
                        return;
                    }
                    // The spawn's own promise settles with the new
                    // worker's evaluation; nobody awaits it here, so
                    // keep its rejection observed and let update()
                    // resolve with the check, as the spec does.
                    auto spawn_data = std::make_shared<PromiseData>();
                    JsValue spawn_promise = Promise::create_promise_instance(spawn_data);
                    Promise::subscribe(Promise::state_of(spawn_promise),
                                       [](bool, const JsValue&) {}, js_roots({spawn_promise}));
                    bool created = false;
                    compare_and_maybe_spawn(record, script_url, bytes, key, spawn_data, created);
                    Promise::resolve(pdata, registration_wrapper(record));
                });
        },
        js_roots({fetched}));
    return promise;
}

JsValue registration_unregister(const std::shared_ptr<SWRegistrationRecord>& record) {
    std::vector<std::shared_ptr<SWWorkerRecord>> workers;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        if (record->installing) workers.push_back(record->installing);
        if (record->waiting) workers.push_back(record->waiting);
        if (record->active) workers.push_back(record->active);
    }
    // Clients these workers controlled become uncontrolled.
    {
        auto& registry = sw_registry();
        std::vector<std::shared_ptr<SWContainerState>> states;
        {
            std::lock_guard<std::mutex> lock(registry.mutex);
            const auto it = registry.containers.find(record->origin_key);
            if (it != registry.containers.end()) states = it->second;
        }
        for (const auto& state : states) {
            bool cleared = false;
            {
                std::lock_guard<std::mutex> lock(state->mutex);
                if (std::find(workers.begin(), workers.end(), state->controller) != workers.end()) {
                    state->controller = nullptr;
                    cleared = true;
                }
            }
            if (cleared) fire_controllerchange(state);
        }
    }
    // Redundant workers terminate their threads; the last one erases
    // the registration itself.
    for (const auto& worker : workers) make_worker_redundant(worker, record);
    if (workers.empty()) erase_registration(record);
    // Nothing roots the registration any more: without this its
    // wrapper (and the realm graphs it reaches) would be held for the
    // life of the process, as every other registration's is. An
    // update() that revives the record re-registers the provider
    // when a wrapper is next asked for.
    EventLoop::default_loop().remove_gc_root_provider(record.get());
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        record->gc_provider_registered = false;
    }
    return Promise::make_resolved(JsValue::make_boolean(true));
}

JsValue container_register(const std::shared_ptr<SWContainerState>& state,
                           const std::vector<JsValue>& args) {
    if (args.empty())
        return rejected_type("Failed to execute 'register' on 'ServiceWorkerContainer': 1 argument required, but only 0 present.");
    ResourceRequestContext ctx = container_context(state);
    // The script fetch is the registration's own: no worker is asked about it.
    ctx.bypass_service_worker = true;
    Url script;
    const std::string raw_script = url_info_text(args[0]);
    if (!Url::parse(raw_script, ctx.base_url, script))
        return rejected_type("Failed to execute 'register' on 'ServiceWorkerContainer': '" + raw_script +
                             "' is not a valid URL.");
    Url client;
    if (!Url::parse(state->client_url, std::string_view{}, client) || !same_origin(script, client))
        return rejected_type("Failed to execute 'register' on 'ServiceWorkerContainer': The script URL ('" +
                             script.href(true) + "') must be same-origin with the page.");

    JsValue scope_arg;
    if (args.size() > 1 && args[1].is_object()) scope_arg = args[1].get_property("scope");

    auto pdata = std::make_shared<PromiseData>();
    JsValue promise = Promise::create_promise_instance(pdata);
    JsValue fetched = FetchAPI::fetch({JsValue::make_string(script.href(true))}, ctx);
    const std::string origin = state->origin_key;
    Promise::subscribe(
        Promise::state_of(fetched),
        [state, pdata, origin, ctx, script, scope_arg, client](bool rejected, const JsValue& value) {
            if (rejected) {
                Promise::reject(pdata, type_error_value(
                    "Failed to register a ServiceWorker: the script could not be fetched."));
                return;
            }
            const auto response = ResponseObject::from_js_value(value);
            if (!response || !response->ok) {
                Promise::reject(pdata, type_error_value(
                    "Failed to register a ServiceWorker: bad script (" +
                    std::string(response ? "status " + std::to_string(response->status) : "no response") + ")."));
                return;
            }
            // The widest scope this script may claim.
            std::string allowed_path = path_of(with_path(script, dir_segments(script)));
            if (response->headers) {
                if (const std::string* header = header_get(response->headers->map, "service-worker-allowed")) {
                    Url allowed;
                    if (!Url::parse(*header, script.href(true), allowed)) {
                        Promise::reject(pdata, type_error_value(
                            "Failed to register a ServiceWorker: the Service-Worker-Allowed header is not a valid URL."));
                        return;
                    }
                    std::vector<std::string> segments = allowed.path;
                    if (segments.empty() || segments.back() != "") {
                        if (!segments.empty()) segments.pop_back();
                        segments.push_back("");
                    }
                    allowed_path = path_of(with_path(allowed, segments));
                }
            }
            // The scope asked for, defaulting to the script's directory.
            std::vector<std::string> scope_segments;
            if (scope_arg.is_undefined()) {
                scope_segments = dir_segments(script);
            } else {
                Url scope;
                const std::string raw_scope = url_info_text(scope_arg);
                if (!Url::parse(raw_scope, ctx.base_url, scope) || !same_origin(scope, client)) {
                    Promise::reject(pdata, type_error_value(
                        "Failed to execute 'register' on 'ServiceWorkerContainer': The provided scope ('" +
                        raw_scope + "') is not same-origin with the page."));
                    return;
                }
                scope_segments = scope.path;
                if (scope_segments.empty() || scope_segments.back() != "")
                    scope_segments.push_back("");
                const std::string scope_path = path_of(with_path(scope, scope_segments));
                if (scope_path.compare(0, allowed_path.size(), allowed_path) != 0) {
                    Promise::reject(pdata, type_error_value(
                        "Failed to execute 'register' on 'ServiceWorkerContainer': The path of the provided scope ('" +
                        scope_path + "') is not under the maximum scope allowed ('" + allowed_path + "')."));
                    return;
                }
            }
            const std::string scope_url = with_path(script, scope_segments).href(true);
            const std::string script_url = script.href(true);
            const std::string bytes = response->body && response->body->present
                                          ? response->body->bytes
                                          : std::string();

            auto& registry = sw_registry();
            std::shared_ptr<SWRegistrationRecord> record;
            {
                std::lock_guard<std::mutex> lock(registry.mutex);
                auto& regs = registry.by_origin[origin];
                for (const auto& existing : regs) {
                    if (existing->scope_url == scope_url) record = existing;
                }
                if (!record) {
                    record = std::make_shared<SWRegistrationRecord>();
                    record->origin_key = origin;
                    record->scope_url = scope_url;
                    record->script_url = script_url;
                    regs.push_back(record);
                }
            }
            // Byte-compare against the newest worker (step 4):
            // unchanged bytes resolve with the registration as it
            // stands, changed bytes install a new worker. `ctx`
            // already bypasses service workers, as a registration's
            // own fetches must.
            std::vector<std::string> import_urls;
            if (const auto newest = newest_worker(record)) {
                std::lock_guard<std::mutex> lock(newest->mutex);
                import_urls = newest->import_urls;
            }
            fetch_imports_key(ctx, import_urls, 0, {},
                [record, pdata, script_url, bytes](bool ok, std::string key) {
                    if (!ok) {
                        Promise::reject(pdata, type_error_value(
                            "Failed to register a ServiceWorker: an imported script could not be fetched."));
                        return;
                    }
                    bool created = false;
                    compare_and_maybe_spawn(record, script_url, bytes, std::move(key), pdata, created);
                    if (!created) Promise::resolve(pdata, registration_wrapper(record));
                });
        },
        js_roots({args[0], scope_arg}));
    return promise;
}

JsValue container_get_registration(const std::shared_ptr<SWContainerState>& state,
                                   const std::vector<JsValue>& args) {
    try {
        std::string client_url = state->client_url;
        if (!args.empty() && !args[0].is_undefined()) {
            const ResourceRequestContext ctx = container_context(state);
            Url parsed;
            if (!Url::parse(url_info_text(args[0]), ctx.base_url, parsed))
                js_throw_type_error("Failed to execute 'getRegistration' on 'ServiceWorkerContainer': '" +
                                    js_to_string(args[0]) + "' is not a valid URL.");
            client_url = parsed.href(true);
        }
        const auto record = registration_for_client(state->origin_key, client_url);
        return Promise::make_resolved(
            record ? registration_wrapper(record) : JsValue::make_undefined());
    } catch (const JsThrow& err) {
        return rejected_throw(err);
    }
}

void define_event_target_methods(JsObject* proto, const char* what,
                                 const std::function<void(const JsValue&, const std::vector<JsValue>&)>& add,
                                 const std::function<void(const JsValue&, const std::vector<JsValue>&)>& remove) {
    js_define_method(proto, "addEventListener", 3,
                     [add, what](const std::vector<JsValue>& args) {
                         const JsValue self = JsValue::current_this();
                         if (!self.is_object())
                             js_throw_type_error(std::string("Illegal invocation: ") + what +
                                                 ".prototype.addEventListener requires a receiver.");
                         add(self, args);
                         return JsValue::make_undefined();
                     });
    js_define_method(proto, "removeEventListener", 3,
                     [remove, what](const std::vector<JsValue>& args) {
                         const JsValue self = JsValue::current_this();
                         if (!self.is_object())
                             js_throw_type_error(std::string("Illegal invocation: ") + what +
                                                 ".prototype.removeEventListener requires a receiver.");
                         remove(self, args);
                         return JsValue::make_undefined();
                     });
}

void build_sw_protos(JsValue& container_proto, JsValue& registration_proto, JsValue& worker_proto) {
    container_proto = JsValue::make_object();
    set_to_string_tag(container_proto.object_val, "ServiceWorkerContainer");
    registration_proto = JsValue::make_object();
    set_to_string_tag(registration_proto.object_val, "ServiceWorkerRegistration");
    worker_proto = JsValue::make_object();
    set_to_string_tag(worker_proto.object_val, "ServiceWorker");

    // ------------------------------------------------------------- container
    if (JsObject* proto = container_proto.object_val) {
        js_define_method(proto, "register", 1, [](const std::vector<JsValue>& args) {
            const auto self = container_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorkerContainer.prototype.register requires a ServiceWorkerContainer receiver.");
            return container_register(self->state, args);
        });
        js_define_method(proto, "getRegistration", 0, [](const std::vector<JsValue>& args) {
            const auto self = container_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorkerContainer.prototype.getRegistration requires a ServiceWorkerContainer receiver.");
            return container_get_registration(self->state, args);
        });
        js_define_method(proto, "getRegistrations", 0, [](const std::vector<JsValue>&) {
            const auto self = container_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorkerContainer.prototype.getRegistrations requires a ServiceWorkerContainer receiver.");
            std::vector<JsValue> out;
            auto& registry = sw_registry();
            std::lock_guard<std::mutex> lock(registry.mutex);
            const auto it = registry.by_origin.find(self->state->origin_key);
            if (it != registry.by_origin.end()) {
                for (const auto& record : it->second) out.push_back(registration_wrapper(record));
            }
            return Promise::make_resolved(JsValue::make_array(out));
        });
        define_proto_getter(proto, "ready", [](const std::vector<JsValue>&) {
            const auto self = container_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'ready' requires a ServiceWorkerContainer receiver.");
            return self->state->ready_promise;
        });
        define_proto_getter(proto, "controller", [](const std::vector<JsValue>&) {
            const auto self = container_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'controller' requires a ServiceWorkerContainer receiver.");
            std::shared_ptr<SWWorkerRecord> controller;
            {
                std::lock_guard<std::mutex> lock(self->state->mutex);
                controller = self->state->controller;
            }
            return controller ? worker_wrapper(controller) : JsValue::make_null();
        });
        define_event_target_methods(
            proto, "ServiceWorkerContainer",
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = container_of(self_value))
                    add_listener(self->state->listeners, self->state->mutex, args);
            },
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = container_of(self_value))
                    remove_listener(self->state->listeners, self->state->mutex, args);
            });
    }

    // ------------------------------------------------------------ registration
    if (JsObject* proto = registration_proto.object_val) {
        define_proto_getter(proto, "scope", [](const std::vector<JsValue>&) {
            const auto self = registration_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'scope' requires a ServiceWorkerRegistration receiver.");
            std::lock_guard<std::mutex> lock(self->record->mutex);
            return JsValue::make_string(self->record->scope_url);
        });
        auto slot_getter = [](const char* name, std::shared_ptr<SWWorkerRecord> SWRegistrationRecord::*slot) {
            return [name, slot](const std::vector<JsValue>&) {
                const auto self = registration_of(JsValue::current_this());
                if (!self)
                    js_throw_type_error(std::string("Illegal invocation: getter '") + name +
                                        "' requires a ServiceWorkerRegistration receiver.");
                std::shared_ptr<SWWorkerRecord> worker;
                {
                    std::lock_guard<std::mutex> lock(self->record->mutex);
                    worker = self->record.get()->*slot;
                }
                return worker ? worker_wrapper(worker) : JsValue::make_null();
            };
        };
        define_proto_getter(proto, "installing", slot_getter("installing", &SWRegistrationRecord::installing));
        define_proto_getter(proto, "waiting", slot_getter("waiting", &SWRegistrationRecord::waiting));
        define_proto_getter(proto, "active", slot_getter("active", &SWRegistrationRecord::active));
        js_define_method(proto, "update", 0, [](const std::vector<JsValue>&) {
            const auto self = registration_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorkerRegistration.prototype.update requires a ServiceWorkerRegistration receiver.");
            return registration_update(self->record);
        });
        js_define_method(proto, "unregister", 0, [](const std::vector<JsValue>&) {
            const auto self = registration_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorkerRegistration.prototype.unregister requires a ServiceWorkerRegistration receiver.");
            return registration_unregister(self->record);
        });
        define_event_target_methods(
            proto, "ServiceWorkerRegistration",
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = registration_of(self_value))
                    add_listener(self->record->listeners, self->record->mutex, args);
            },
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = registration_of(self_value))
                    remove_listener(self->record->listeners, self->record->mutex, args);
            });
    }

    // ------------------------------------------------------------------ worker
    if (JsObject* proto = worker_proto.object_val) {
        // Page -> worker (step 5): clone here, on the sender's agent,
        // and hand the packet to the worker thread's dispatcher. A
        // redundant worker (or one whose scope is not up yet) drops
        // the message silently, as a terminated worker does.
        js_define_method(proto, "postMessage", 1, [](const std::vector<JsValue>& args) {
            const auto self = worker_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: ServiceWorker.prototype.postMessage requires a ServiceWorker receiver.");
            if (args.empty()) return JsValue::make_undefined();
            auto packet = sw_clone_post_message(
                args[0], args.size() > 1 ? args[1] : JsValue::make_undefined());
            const auto& worker = self->worker;
            std::function<void(const std::shared_ptr<JsStructuredClone>&,
                               const std::shared_ptr<SWContainerState>&,
                               const std::string&)> dispatcher;
            EventLoop* loop = nullptr;
            bool redundant = false;
            {
                std::lock_guard<std::mutex> lock(worker->mutex);
                redundant = worker->state == "redundant";
                dispatcher = worker->message_dispatcher;
                loop = worker->loop;
            }
            if (redundant || !dispatcher || !loop) return JsValue::make_undefined();
            auto source = container_for_current_realm();
            std::string origin;
            if (source) {
                std::string url;
                {
                    std::lock_guard<std::mutex> lock(source->mutex);
                    url = source->client_url;
                }
                Url parsed;
                if (Url::parse(url, std::string_view{}, parsed)) {
                    origin = parsed.origin();
                    if (origin == "null") origin = "";
                }
            }
            loop->post_task([dispatcher, packet, source, origin]() {
                dispatcher(packet, source, origin);
            });
            return JsValue::make_undefined();
        });
        define_proto_getter(proto, "scriptURL", [](const std::vector<JsValue>&) {
            const auto self = worker_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'scriptURL' requires a ServiceWorker receiver.");
            std::lock_guard<std::mutex> lock(self->worker->mutex);
            return JsValue::make_string(self->worker->script_url);
        });
        define_proto_getter(proto, "state", [](const std::vector<JsValue>&) {
            const auto self = worker_of(JsValue::current_this());
            if (!self)
                js_throw_type_error("Illegal invocation: getter 'state' requires a ServiceWorker receiver.");
            std::lock_guard<std::mutex> lock(self->worker->mutex);
            return JsValue::make_string(self->worker->state);
        });
        define_event_target_methods(
            proto, "ServiceWorker",
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = worker_of(self_value))
                    add_listener(self->worker->listeners, self->worker->mutex, args);
            },
            [](const JsValue& self_value, const std::vector<JsValue>& args) {
                if (const auto self = worker_of(self_value))
                    remove_listener(self->worker->listeners, self->worker->mutex, args);
            });
    }
}

void activate_claims(const std::shared_ptr<SWWorkerRecord>& worker,
                     const std::shared_ptr<SWRegistrationRecord>& record) {
    std::vector<std::shared_ptr<SWContainerState>> containers;
    {
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        const auto it = registry.containers.find(record->origin_key);
        if (it != registry.containers.end()) containers = it->second;
    }
    for (const auto& state : containers) {
        bool claimed = false;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->client_url.size() >= record->scope_url.size() &&
                state->client_url.compare(0, record->scope_url.size(), record->scope_url) == 0) {
                state->controller = worker;
                claimed = true;
            }
        }
        if (claimed) fire_controllerchange(state);
    }
}

void resolve_ready_containers(const std::shared_ptr<SWRegistrationRecord>& record) {
    std::vector<std::shared_ptr<SWContainerState>> containers;
    {
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        const auto it = registry.containers.find(record->origin_key);
        if (it != registry.containers.end()) containers = it->second;
    }
    for (const auto& state : containers) {
        bool resolve = false;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (!state->ready_resolved &&
                state->client_url.size() >= record->scope_url.size() &&
                state->client_url.compare(0, record->scope_url.size(), record->scope_url) == 0) {
                state->ready_resolved = true;
                resolve = true;
            }
        }
        if (!resolve) continue;
        auto fire = [state, record]() {
            Promise::resolve(state->ready_data, registration_wrapper(record));
        };
        if (state->loop) {
            state->loop->post_task(fire);
        } else {
            fire();
        }
    }
}

} // namespace

void enable_service_worker_persistence(const std::string& dir) {
    sw_persist_dir() = dir;
    cache_storage_set_persistence_dir(dir);
    if (dir.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    load_persisted_registrations();
}

void restart_service_worker_storage() {
    terminate_all_service_workers();
    {
        auto& registry = sw_registry();
        std::lock_guard<std::mutex> lock(registry.mutex);
        registry.by_origin.clear();
        registry.containers.clear();
    }
    cache_storage_reload_from_disk();
    load_persisted_registrations();
}

void set_service_worker_storage_limit(uint64_t bytes) {
    cache_storage_set_origin_limit(bytes);
}

JsValue make_fetch_event_constructor() {
    JsValue proto = JsValue::make_object();
    set_to_string_tag(proto.object_val, "FetchEvent");
    JsValue ctor = js_make_native("FetchEvent", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Illegal constructor");
            return JsValue::make_undefined();
        });
    ctor.set_property("prototype", proto);
    // Before the constructor is copied anywhere (see JsValue).
    ctor.set_payload_captured({proto});
    if (proto.object_val) js_define_hidden(proto.object_val, "constructor", ctor);
    return ctor;
}

SWInterceptResult service_worker_intercept_fetch(
    const ResourceRequestContext& context,
    const std::string& url,
    const std::string& method,
    const std::unordered_map<std::string, std::string>& headers,
    const std::string& body) {
    if (context.bypass_service_worker) return {};
    Url parsed;
    if (!Url::parse(url, std::string_view{}, parsed) ||
        (parsed.scheme != "http" && parsed.scheme != "https"))
        return {};
    std::shared_ptr<SWContainerState> state;
    const auto worker = controller_for_client(context.document_url, &state);
    if (!worker) return {};
    std::string client_id;
    if (state) {
        std::lock_guard<std::mutex> lock(state->mutex);
        client_id = state->id;
    }
    return dispatch_fetch_to_worker(
        worker, SWFetchRequestData{url, method, body, headers, false, client_id});
}

SWInterceptResult service_worker_intercept_navigation(const std::string& url) {
    Url parsed;
    if (!Url::parse(url, std::string_view{}, parsed) ||
        (parsed.scheme != "http" && parsed.scheme != "https"))
        return {};
    const std::string normalized = parsed.href(true);
    const std::string origin = cache_origin_key(normalized);
    const auto record = registration_for_client(origin, normalized);
    if (!record) return {};
    std::shared_ptr<SWWorkerRecord> worker;
    {
        std::lock_guard<std::mutex> lock(record->mutex);
        worker = record->active;
    }
    if (!worker) return {};
    {
        std::lock_guard<std::mutex> lock(worker->mutex);
        if (worker->state != "activated") return {};
    }
    // The new client is controlled by this worker from its navigation on,
    // whether the worker answers the navigation or lets it fall through.
    auto state = get_or_create_container_state(normalized);
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->controller != worker) {
            state->controller = worker;
            changed = true;
        }
    }
    if (changed) fire_controllerchange(state);
    std::string client_id;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        client_id = state->id;
    }
    return dispatch_fetch_to_worker(
        worker, SWFetchRequestData{normalized, "GET", "", {}, true, client_id});
}

ServiceWorkerGlobals install_service_worker_builtins() {
    JsValue container_proto;
    JsValue registration_proto;
    JsValue worker_proto;
    build_sw_protos(container_proto, registration_proto, worker_proto);
    ServiceWorkerGlobals globals;

    JsValue registration_ctor = js_make_native("ServiceWorkerRegistration", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Illegal constructor");
            return JsValue::make_undefined();
        });
    registration_ctor.set_property("prototype", registration_proto);
    // Before the constructor is copied into any property map: the payload
    // accounting counts owners from when it is set (see JsValue).
    registration_ctor.set_payload_captured({registration_proto, worker_proto, container_proto});
    if (registration_proto.object_val)
        js_define_hidden(registration_proto.object_val, "constructor", registration_ctor);

    JsValue worker_ctor = js_make_native("ServiceWorker", 0,
        [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("Illegal constructor");
            return JsValue::make_undefined();
        });
    worker_ctor.set_property("prototype", worker_proto);
    worker_ctor.set_payload_captured({worker_proto, registration_proto});
    if (worker_proto.object_val)
        js_define_hidden(worker_proto.object_val, "constructor", worker_ctor);

    globals.registration_ctor = registration_ctor;
    globals.worker_ctor = worker_ctor;
    return globals;
}

JsValue make_service_worker_container(const std::string& client_url,
                                      std::function<ResourceRequestContext()> context_fn) {
    auto state = get_or_create_container_state(client_url, std::move(context_fn));
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (state->wrapper.object_val) return state->wrapper;
    }
    SWProtos protos = current_sw_protos();

    JsValue inst = JsValue::make_object();
    if (inst.object_val) {
        if (protos.container) inst.object_val->prototype = protos.container;
        inst.object_val->exotic = std::make_shared<SWContainerExotic>(state);
    }
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (!state->realm_key) state->realm_key = &JsIntrinsics::get();
        state->wrapper = inst;
    }
    {
        const SWContainerState* owner = state.get();
        EventLoop::default_loop().add_gc_root_provider(
            owner, [state](std::vector<JsValue*>& roots) {
                std::lock_guard<std::mutex> lock(state->mutex);
                if (state->wrapper.object_val) roots.push_back(&state->wrapper);
            });
    }
    // Already active for this client: `ready` is resolved at once.
    if (const auto record = registration_for_client(state->origin_key, client_url)) {
        bool active = false;
        {
            std::lock_guard<std::mutex> lock(record->mutex);
            active = record->active != nullptr;
        }
        if (active) {
            state->ready_resolved = true;
            Promise::resolve(state->ready_data, registration_wrapper(record));
        }
    }
    return inst;
}

} // namespace litebird
