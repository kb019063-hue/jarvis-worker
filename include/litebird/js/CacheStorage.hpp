#pragma once

#include "litebird/js/JsValue.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include <cstdint>
#include <functional>
#include <string>

namespace litebird {

/// The storage key for `url`'s origin: the caches of one origin are one
/// store, shared by its pages and workers, and no other origin's.
std::string cache_origin_key(const std::string& url);

/// Persistence (step 6): when a directory is set, each origin's caches
/// are written under `<dir>/<one directory per origin>/` on every
/// change and read back when the directory is set or reloaded, so
/// they survive a restart. Empty (the default) is in-memory only.
/// `cache_storage_reload_from_disk` drops the in-memory registry and
/// loads the directory again -- how a suite simulates a restart.
void cache_storage_set_persistence_dir(std::string dir);
void cache_storage_reload_from_disk();

/// The per-origin quota, in bytes of stored entries (bodies, URLs and
/// headers): a `put`/`add` past it rejects with QuotaExceededError and
/// stores nothing. The host sets it; suites set it small to measure it.
void cache_storage_set_origin_limit(uint64_t bytes);
uint64_t cache_storage_origin_limit();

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
