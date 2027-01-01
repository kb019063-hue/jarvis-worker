// IndexedDB, all five steps of docs/tasks/1368-indexeddb-does-not-exist.md: the
// factory, versions and `upgradeneeded`, object stores with a key path and a
// key generator, keys and `IDBKeyRange`, transactions with a lifetime and an
// order between overlapping scopes, indexes, cursors, and the disk.
//
// What is deliberately not here, each its own piece of work: a sequence key
// path, `versionchange`/`blocked` and `close()`, and a quota that counts what
// the store, the caches and `localStorage` together may use.
//
// A value and a key are kept as the engine's structured clone — the same
// thread-neutral packet `postMessage` uses — so a stored value is a copy and
// nothing in the store holds a `JsValue` the collector has to know about.
#pragma once

#include "litebird/js/JsValue.hpp"

#include <cstdint>
#include <string>

namespace litebird {

/// The interfaces an `indexedDB` needs, built once for a realm: the `indexedDB`
/// object itself and the constructors (illegal to call) whose prototypes the
/// objects it hands out are made with.
struct IndexedDbGlobals {
    JsValue factory;                     ///< `indexedDB`
    JsValue factory_ctor;                ///< `IDBFactory`
    JsValue database_ctor;               ///< `IDBDatabase`
    JsValue transaction_ctor;            ///< `IDBTransaction`
    JsValue store_ctor;                  ///< `IDBObjectStore`
    JsValue index_ctor;                  ///< `IDBIndex`
    JsValue cursor_ctor;                 ///< `IDBCursor`
    JsValue cursor_with_value_ctor;      ///< `IDBCursorWithValue`
    JsValue request_ctor;                ///< `IDBRequest`
    JsValue open_request_ctor;           ///< `IDBOpenDBRequest`
    JsValue version_change_event_ctor;   ///< `IDBVersionChangeEvent`
    JsValue key_range_ctor;              ///< `IDBKeyRange`
};

/// Build them for the origin `origin_key` (what `cache_origin_key` answers for
/// a document: the origin, or the URL when it has none). Databases live in one
/// table for the whole process, keyed by origin and name.
IndexedDbGlobals make_indexed_db_globals(const std::string& origin_key);

/// Persistence (step 5): one directory per origin under `dir`, one
/// `indexeddb.bin` in it, read back the first time that origin's first
/// database is opened and written again whenever a transaction of it commits,
/// aborts or is deleted. The file is the plain data of the databases — the
/// stores, their key paths and key generators, their indexes, and each
/// record's key and value as the engine's structured clone — and every ask of
/// the filesystem goes through the kernel seam, as `Storage`'s does. Empty
/// `dir` turns it off.
void enable_indexeddb_persistence(const std::string& dir);

/// Drop every in-memory database and read the persistence directory again, as
/// a suite simulates a restart (a real restart is this, at process start).
void restart_indexeddb_storage();

/// The per-origin quota in bytes, measured in the size of the origin's file,
/// refused with `QuotaExceededError` where a write would pass it. 16 MiB
/// unless set; 0 turns the quota off.
void set_indexeddb_origin_limit(uint64_t bytes);
uint64_t indexeddb_origin_limit();

}  // namespace litebird
