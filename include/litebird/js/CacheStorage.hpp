#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <functional>
#include <string>

namespace litebird {

/// The storage key for `url`'s origin: the caches of one origin are one
/// store, shared by its pages and workers, and no other origin's.
std::string cache_origin_key(const std::string& url);

struct CacheStorageGlobals {
    JsValue caches;
    JsValue storage_ctor;
    JsValue cache_ctor;
};

/// `CacheStorage`, `Cache` and the `caches` object for one realm, bound to
/// `origin_key`'s store. `context_fn` is the realm's fetch context: cache
/// requests are resolved against it, and `add` fetches through it. The
/// constructors are illegal to call, as in a browser.
CacheStorageGlobals make_cache_storage_globals(
    std::string origin_key,
    std::function<ResourceRequestContext()> context_fn);

} // namespace litebird
