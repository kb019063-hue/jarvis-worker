#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <functional>
#include <string>
#include <unordered_map>

namespace litebird {

struct ServiceWorkerGlobals {
    JsValue registration_ctor;
    JsValue worker_ctor;
};

/// The `ServiceWorkerRegistration` and `ServiceWorker` constructors for
/// this realm (illegal to call, as in a browser), with the prototypes the
/// container, registration and worker objects are made with. The objects
/// reach those prototypes through these constructors, installed as
/// globals, so a realm's prototypes live and die with the realm.
ServiceWorkerGlobals install_service_worker_builtins();

/// The `FetchEvent` constructor for a worker realm (illegal to call, as
/// in a browser): fetch events are made with its prototype, so
/// `event instanceof FetchEvent` holds in the worker.
JsValue make_fetch_event_constructor();

/// What a service worker answered a fetch with, as plain data: the
/// loader turns it into a response in the requesting realm, so no
/// realm's objects cross over.
struct SWInterceptedResponse {
    int status{200};
    std::string status_text{"OK"};
    std::unordered_map<std::string, std::string> headers;
    std::string body;
    std::string url;
};

enum class SWInterceptOutcome {
    Fallthrough,  // no controller, or the worker did not respondWith: use the network
    Responded,    // the worker answered with `response`
    Failed        // the worker's answer failed: a network error, not a fallthrough
};

struct SWInterceptResult {
    SWInterceptOutcome outcome{SWInterceptOutcome::Fallthrough};
    SWInterceptedResponse response;
};

/// Ask the controlling service worker of the client at
/// `context.document_url` (a page's fetch or subresource load) for its
/// answer before the network. Fallthrough when the client is not
/// controlled, the request is not http(s), the worker does not
/// respondWith, or it does not answer within the limit.
SWInterceptResult service_worker_intercept_fetch(
    const ResourceRequestContext& context,
    const std::string& url,
    const std::string& method,
    const std::unordered_map<std::string, std::string>& headers,
    const std::string& body);

/// The same for a navigation to `url`: dispatch to the active worker
/// whose scope covers it (if any) and make the new client controlled by
/// that worker whether it answers or falls through.
SWInterceptResult service_worker_intercept_navigation(const std::string& url);

/// The `navigator.serviceWorker` container for a client page at
/// `client_url`. Only a potentially trustworthy client has one (Secure
/// Contexts); the caller checks, as the navigator getter does. One
/// container per client: the getter caches it on the navigator.
JsValue make_service_worker_container(
    const std::string& client_url,
    std::function<ResourceRequestContext()> context_fn = {});

/// Persistence (step 6): registrations and caches on disk, one
/// directory per origin under `dir`. When enabled, every registration
/// change (a worker spawning, settling into waiting/active, going
/// redundant) rewrites the origin's `registration.bin`, and the cache
/// store does the same for `caches.bin`; enabling loads both back,
/// respawning the persisted active and waiting workers from their
/// saved bytes (no install/activate events fire for a restored
/// worker -- it was already through them). Empty `dir` disables.
void enable_service_worker_persistence(const std::string& dir);

/// Drop every in-memory registration, client and cache and load the
/// persistence directory again: a restart, as a suite simulates one
/// (a real restart is this, at process start). Worker threads are
/// terminated and joined first.
void restart_service_worker_storage();

/// The per-origin storage quota in bytes (see cache_storage_set_origin_limit).
void set_service_worker_storage_limit(uint64_t bytes);

} // namespace litebird
