#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <functional>
#include <string>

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

/// The `navigator.serviceWorker` container for a client page at
/// `client_url`. Only a potentially trustworthy client has one (Secure
/// Contexts); the caller checks, as the navigator getter does. One
/// container per client: the getter caches it on the navigator.
JsValue make_service_worker_container(
    const std::string& client_url,
    std::function<ResourceRequestContext()> context_fn = {});

} // namespace litebird
