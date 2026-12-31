// IndexedDB, step 1 of docs/tasks/1368-indexeddb-does-not-exist.md: the
// factory, versions and `upgradeneeded`, object stores with a key path and a
// key generator, and `put`/`add`/`get`/`delete`/`clear`/`count` through a
// transaction — in memory, for one origin.
//
// What is deliberately not here, and is the next steps of that row: `IDBKeyRange`
// and `cmp` (keys are compared, but the range object is not built), indexes and
// cursors, transaction scheduling between overlapping scopes, and the disk.
//
// A value and a key are kept as the engine's structured clone — the same
// thread-neutral packet `postMessage` uses — so a stored value is a copy and
// nothing in the store holds a `JsValue` the collector has to know about.
#pragma once

#include "litebird/js/JsValue.hpp"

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
/// a document: the origin, or the URL when it has none). Databases live in
/// memory, in one table for the whole process, keyed by origin and name.
IndexedDbGlobals make_indexed_db_globals(const std::string& origin_key);

}  // namespace litebird
