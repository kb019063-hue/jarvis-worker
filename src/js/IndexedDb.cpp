// IndexedDB, steps 1 to 5 (docs/tasks/1368-indexeddb-does-not-exist.md): the
// factory, versions and `upgradeneeded`, object stores with a key path and a key
// generator, the operations a store answers — `put`, `add`, `get`, `delete`,
// `clear`, `count`, the two `getAll`s — keys and `IDBKeyRange`, transactions
// with a lifetime and an order between overlapping scopes, indexes, cursors,
// and the disk with its per-origin quota.
//
// The standard's order is the part a page can see even when the store is in
// memory, and it is what this file keeps: `open()` is a request whose
// `upgradeneeded` runs before its `success`, every store operation answers on a
// task of its own, and a transaction fires `complete` after the last of its
// requests has been answered.
//
// A value and a key are held as the engine's structured clone — the same
// thread-neutral packet `postMessage` uses — so a stored value is a copy, as
// §"clone a value" asks, and nothing in the store is a `JsValue` the collector
// has to know about. That is also why the file a database is kept in is a
// packet's nodes written down rather than JSON: a `Date`, a `Map` or an
// `ArrayBuffer` comes back as itself.

#include "litebird/js/IndexedDb.hpp"

#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomEventDispatch.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/kernel/Kernel.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace litebird {

using namespace dom;

namespace {

// ---------------------------------------------------------------- the store

struct StoredRecord {
    JsStructuredClone key;
    JsStructuredClone value;
};

/// An index, as the store remembers it: the key path a record's value is asked
/// for a key by, and whether that key must be unique and whether an array at
/// the key path gives one entry for each element. There is no second copy of
/// the records: an index query walks the store and asks each record for its
/// keys, which is why an index cannot disagree with what it indexes.
struct IndexData {
    std::string name;
    bool has_key_path{false};
    std::string key_path;
    bool unique{false};
    bool multi_entry{false};
};

struct StoreData {
    std::string name;
    bool has_key_path{false};
    std::string key_path;
    bool auto_increment{false};
    int64_t next_key{1};
    std::vector<StoredRecord> records;   // kept in key order
    std::vector<IndexData> indexes;      // in creation order
};

struct DatabaseData {
    std::string name;
    int64_t version{0};
    std::vector<StoreData> stores;
};

std::recursive_mutex& registry_mutex() {
    static std::recursive_mutex mutex;
    return mutex;
}

std::map<std::string, DatabaseData>& registry() {
    static std::map<std::string, DatabaseData> databases;
    return databases;
}

std::string database_key(const std::string& origin, const std::string& name) {
    return origin + "\n" + name;
}

StoreData* find_store(DatabaseData& database, const std::string& name) {
    for (StoreData& store : database.stores) {
        if (store.name == name) return &store;
    }
    return nullptr;
}

// ------------------------------------------------------------------- the disk
//
// Step 5: a database is a file, one per origin, and it is read back when that
// origin's first database is opened. The file is the plain data of the store —
// a magic, the origin, then each database's name, version, stores, indexes and
// records — with a record's key and value as the engine's structured clone,
// written node by node. Nothing here is a `JsValue`: a value crosses the disk
// the same way it crosses a `postMessage`.
//
// Every ask of the filesystem goes through the kernel seam, as Storage's does,
// so a test can record what the engine would have written and a sandbox can
// deny it. The per-origin quota is measured in the bytes that file would be,
// which is the number a person means by "how much this site keeps".

std::string& persist_dir() {
    static std::string dir;
    return dir;
}

uint64_t& origin_limit_bytes() {
    static uint64_t limit = 16ull << 20;   // per origin, in bytes of the file
    return limit;
}

/// The origins whose file has been read since the last restart: a file is read
/// once, and written after anything that changes it.
std::set<std::string>& origins_loaded() {
    static std::set<std::string> loaded;
    return loaded;
}

enum class BinKind : uint8_t {
    Undefined = 0,
    Null = 1,
    Boolean = 2,
    Number = 3,
    String = 4,
    Object = 5,
    Array = 6,
    Map = 7,
    Set = 8,
    RegExp = 9,
    Date = 10,
    Error = 11,
    DOMException = 12,
    ArrayBuffer = 13,
    TypedArray = 14,
    DataView = 15,
};

struct BinWriter {
    std::string out;
    void u8(uint8_t v) { out += static_cast<char>(v); }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; ++i) out += static_cast<char>((v >> (8 * i)) & 0xff);
    }
    void u64(uint64_t v) {
        for (int i = 0; i < 8; ++i) out += static_cast<char>((v >> (8 * i)) & 0xff);
    }
    void text(const std::string& s) {
        u64(s.size());
        out += s;
    }
    void number(double v) {
        uint64_t bits = 0;
        static_assert(sizeof(bits) == sizeof(v));
        std::memcpy(&bits, &v, sizeof(bits));
        u64(bits);
    }
};

struct BinReader {
    const std::string& data;
    size_t pos = 0;
    bool ok = true;
    explicit BinReader(const std::string& bytes) : data(bytes) {}
    uint8_t u8() {
        if (pos + 1 > data.size()) { ok = false; return 0; }
        return static_cast<uint8_t>(data[pos++]);
    }
    uint32_t u32() {
        if (pos + 4 > data.size()) { ok = false; return 0; }
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(static_cast<unsigned char>(data[pos + i])) << (8 * i);
        pos += 4;
        return v;
    }
    uint64_t u64() {
        if (pos + 8 > data.size()) { ok = false; return 0; }
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= static_cast<uint64_t>(static_cast<unsigned char>(data[pos + i])) << (8 * i);
        pos += 8;
        return v;
    }
    std::string text() {
        const uint64_t n = u64();
        if (!ok || n > data.size() - pos) { ok = false; return {}; }
        std::string s = data.substr(pos, static_cast<size_t>(n));
        pos += static_cast<size_t>(n);
        return s;
    }
    double number() {
        const uint64_t bits = u64();
        double v = 0;
        std::memcpy(&v, &bits, sizeof(v));
        return v;
    }
    bool enough(size_t n) const { return pos + n <= data.size(); }
};

/// A structured clone, node by node. The four kinds a record cannot hold — a
/// port, a compiled module — are refused rather than written wrong.
bool write_packet(BinWriter& w, const JsStructuredClone& packet) {
    w.u64(packet.nodes.size());
    w.u64(packet.root);
    for (const JsStructuredClone::Node& node : packet.nodes) {
        switch (node.kind) {
            case JsStructuredClone::Kind::Undefined: w.u8(static_cast<uint8_t>(BinKind::Undefined)); break;
            case JsStructuredClone::Kind::Null: w.u8(static_cast<uint8_t>(BinKind::Null)); break;
            case JsStructuredClone::Kind::Boolean:
                w.u8(static_cast<uint8_t>(BinKind::Boolean));
                w.u8(node.boolean ? 1 : 0);
                break;
            case JsStructuredClone::Kind::Number:
                w.u8(static_cast<uint8_t>(BinKind::Number));
                w.number(node.number);
                break;
            case JsStructuredClone::Kind::String:
                w.u8(static_cast<uint8_t>(BinKind::String));
                w.text(node.string);
                break;
            case JsStructuredClone::Kind::Date:
                w.u8(static_cast<uint8_t>(BinKind::Date));
                w.number(node.number);
                break;
            case JsStructuredClone::Kind::RegExp:
                w.u8(static_cast<uint8_t>(BinKind::RegExp));
                w.text(node.string);
                w.text(node.string2);
                break;
            case JsStructuredClone::Kind::DOMException:
                w.u8(static_cast<uint8_t>(BinKind::DOMException));
                w.text(node.string);
                w.text(node.string2);
                break;
            case JsStructuredClone::Kind::Error:
                w.u8(static_cast<uint8_t>(BinKind::Error));
                w.u32(static_cast<uint32_t>(node.aux));
                [[fallthrough]];
            case JsStructuredClone::Kind::Object:
                if (node.kind == JsStructuredClone::Kind::Object) w.u8(static_cast<uint8_t>(BinKind::Object));
                w.u64(node.properties.size());
                for (const auto& [name, index] : node.properties) {
                    w.text(name);
                    w.u64(index);
                }
                break;
            case JsStructuredClone::Kind::Array:
                w.u8(static_cast<uint8_t>(BinKind::Array));
                w.u64(node.aux2);
                w.u64(node.properties.size());
                for (const auto& [name, index] : node.properties) {
                    w.text(name);
                    w.u64(index);
                }
                break;
            case JsStructuredClone::Kind::Map:
                w.u8(static_cast<uint8_t>(BinKind::Map));
                w.u64(node.entries.size());
                for (const auto& [key, value] : node.entries) {
                    w.u64(key);
                    w.u64(value);
                }
                break;
            case JsStructuredClone::Kind::Set:
                w.u8(static_cast<uint8_t>(BinKind::Set));
                w.u64(node.values.size());
                for (const std::size_t index : node.values) w.u64(index);
                break;
            case JsStructuredClone::Kind::ArrayBuffer:
                w.u8(static_cast<uint8_t>(BinKind::ArrayBuffer));
                w.text(node.string);
                w.u64(node.max_byte_length);
                w.u8(node.resizable ? 1 : 0);
                break;
            case JsStructuredClone::Kind::TypedArray:
                w.u8(static_cast<uint8_t>(BinKind::TypedArray));
                w.u32(static_cast<uint32_t>(node.aux));
                w.u64(node.ref);
                w.u64(node.aux2);
                w.u64(node.aux3);
                w.u8(node.length_tracking ? 1 : 0);
                break;
            case JsStructuredClone::Kind::DataView:
                w.u8(static_cast<uint8_t>(BinKind::DataView));
                w.u64(node.ref);
                w.u64(node.aux2);
                w.u64(node.aux3);
                w.u8(node.length_tracking ? 1 : 0);
                break;
            default:
                return false;          // a port or a compiled module: not a record
        }
    }
    return true;
}

bool read_packet(BinReader& r, JsStructuredClone& packet) {
    packet = JsStructuredClone{};
    const uint64_t count = r.u64();
    const uint64_t root = r.u64();
    if (!r.ok || count == 0 || count > r.data.size() || root >= count) return false;
    packet.nodes.resize(static_cast<size_t>(count));
    for (uint64_t i = 0; i < count && r.ok; ++i) {
        JsStructuredClone::Node& node = packet.nodes[static_cast<size_t>(i)];
        switch (static_cast<BinKind>(r.u8())) {
            case BinKind::Undefined: node.kind = JsStructuredClone::Kind::Undefined; break;
            case BinKind::Null: node.kind = JsStructuredClone::Kind::Null; break;
            case BinKind::Boolean:
                node.kind = JsStructuredClone::Kind::Boolean;
                node.boolean = r.u8() != 0;
                break;
            case BinKind::Number:
                node.kind = JsStructuredClone::Kind::Number;
                node.number = r.number();
                break;
            case BinKind::String:
                node.kind = JsStructuredClone::Kind::String;
                node.string = r.text();
                break;
            case BinKind::Date:
                node.kind = JsStructuredClone::Kind::Date;
                node.number = r.number();
                break;
            case BinKind::RegExp:
                node.kind = JsStructuredClone::Kind::RegExp;
                node.string = r.text();
                node.string2 = r.text();
                break;
            case BinKind::DOMException:
                node.kind = JsStructuredClone::Kind::DOMException;
                node.string = r.text();
                node.string2 = r.text();
                break;
            case BinKind::Error:
                node.kind = JsStructuredClone::Kind::Error;
                node.aux = static_cast<int>(r.u32());
                [[fallthrough]];
            case BinKind::Object: {
                if (node.kind != JsStructuredClone::Kind::Error) node.kind = JsStructuredClone::Kind::Object;
                const uint64_t properties = r.u64();
                for (uint64_t p = 0; p < properties && r.ok; ++p) {
                    std::string name = r.text();
                    const uint64_t index = r.u64();
                    if (r.ok) node.properties.emplace_back(std::move(name), static_cast<std::size_t>(index));
                }
                break;
            }
            case BinKind::Array: {
                node.kind = JsStructuredClone::Kind::Array;
                node.aux2 = static_cast<std::size_t>(r.u64());
                const uint64_t properties = r.u64();
                for (uint64_t p = 0; p < properties && r.ok; ++p) {
                    std::string name = r.text();
                    const uint64_t index = r.u64();
                    if (r.ok) node.properties.emplace_back(std::move(name), static_cast<std::size_t>(index));
                }
                break;
            }
            case BinKind::Map: {
                node.kind = JsStructuredClone::Kind::Map;
                const uint64_t entries = r.u64();
                for (uint64_t e = 0; e < entries && r.ok; ++e) {
                    const uint64_t key = r.u64();
                    const uint64_t value = r.u64();
                    if (r.ok) node.entries.emplace_back(static_cast<std::size_t>(key), static_cast<std::size_t>(value));
                }
                break;
            }
            case BinKind::Set: {
                node.kind = JsStructuredClone::Kind::Set;
                const uint64_t values = r.u64();
                for (uint64_t v = 0; v < values && r.ok; ++v) {
                    const uint64_t index = r.u64();
                    if (r.ok) node.values.push_back(static_cast<std::size_t>(index));
                }
                break;
            }
            case BinKind::ArrayBuffer:
                node.kind = JsStructuredClone::Kind::ArrayBuffer;
                node.string = r.text();
                node.max_byte_length = static_cast<std::size_t>(r.u64());
                node.resizable = r.u8() != 0;
                break;
            case BinKind::TypedArray:
                node.kind = JsStructuredClone::Kind::TypedArray;
                node.aux = static_cast<int>(r.u32());
                node.ref = static_cast<std::size_t>(r.u64());
                node.aux2 = static_cast<std::size_t>(r.u64());
                node.aux3 = static_cast<std::size_t>(r.u64());
                node.length_tracking = r.u8() != 0;
                break;
            case BinKind::DataView:
                node.kind = JsStructuredClone::Kind::DataView;
                node.ref = static_cast<std::size_t>(r.u64());
                node.aux2 = static_cast<std::size_t>(r.u64());
                node.aux3 = static_cast<std::size_t>(r.u64());
                node.length_tracking = r.u8() != 0;
                break;
            default:
                return false;
        }
        if (r.ok && i < count) {
            // Every node but the last must name nodes that exist: a packet that
            // does not is a file that is not one of ours.
            for (const auto& [name, index] : node.properties) {
                (void)name;
                if (index >= count) return false;
            }
            for (const auto& [key, value] : node.entries) {
                if (key >= count || value >= count) return false;
            }
            for (const std::size_t index : node.values) {
                if (index >= count) return false;
            }
        }
    }
    if (!r.ok) return false;
    packet.root = static_cast<std::size_t>(root);
    return true;
}

/// A file name for an origin, the way CacheStorage names its directories.
std::string origin_dir_name(const std::string& origin) {
    std::string out;
    for (const unsigned char c : origin) {
        out += (std::isalnum(c) || c == '.' || c == '-' || c == '_') ? static_cast<char>(c) : '_';
    }
    return out.empty() ? std::string("_") : out;
}

std::string origin_file_path(const std::string& origin) {
    if (persist_dir().empty()) return {};
    return persist_dir() + "/" + origin_dir_name(origin) + "/indexeddb.bin";
}

std::string serialize_origin_databases(const std::string& origin) {
    BinWriter w;
    w.out = "LBI1";
    w.text(origin);
    const std::string prefix = origin + "\n";
    size_t databases = 0;
    for (auto it = registry().lower_bound(prefix); it != registry().end(); ++it) {
        if (it->first.compare(0, prefix.size(), prefix) != 0) break;
        ++databases;
    }
    w.u64(databases);
    for (auto it = registry().lower_bound(prefix); it != registry().end(); ++it) {
        if (it->first.compare(0, prefix.size(), prefix) != 0) break;
        const DatabaseData& database = it->second;
        w.text(database.name);
        w.u64(static_cast<uint64_t>(database.version));
        w.u64(database.stores.size());
        for (const StoreData& store : database.stores) {
            w.text(store.name);
            w.u8(store.has_key_path ? 1 : 0);
            w.text(store.key_path);
            w.u8(store.auto_increment ? 1 : 0);
            w.u64(static_cast<uint64_t>(store.next_key));
            w.u64(store.records.size());
            for (const StoredRecord& record : store.records) {
                write_packet(w, record.key);
                write_packet(w, record.value);
            }
            w.u64(store.indexes.size());
            for (const IndexData& index : store.indexes) {
                w.text(index.name);
                w.u8(index.has_key_path ? 1 : 0);
                w.text(index.key_path);
                w.u8(index.unique ? 1 : 0);
                w.u8(index.multi_entry ? 1 : 0);
            }
        }
    }
    return w.out;
}

bool parse_origin_databases(const std::string& bytes, const std::string& origin,
                            std::vector<DatabaseData>& out) {
    if (bytes.size() < 4 || bytes.compare(0, 4, "LBI1") != 0) return false;
    BinReader r(bytes);
    r.pos = 4;
    if (r.text() != origin) return false;
    const uint64_t databases = r.u64();
    for (uint64_t d = 0; d < databases && r.ok; ++d) {
        DatabaseData database;
        database.name = r.text();
        database.version = static_cast<int64_t>(r.u64());
        const uint64_t stores = r.u64();
        for (uint64_t s = 0; s < stores && r.ok; ++s) {
            StoreData store;
            store.name = r.text();
            store.has_key_path = r.u8() != 0;
            store.key_path = r.text();
            store.auto_increment = r.u8() != 0;
            store.next_key = static_cast<int64_t>(r.u64());
            const uint64_t records = r.u64();
            for (uint64_t i = 0; i < records && r.ok; ++i) {
                StoredRecord record;
                if (!read_packet(r, record.key) || !read_packet(r, record.value)) { r.ok = false; break; }
                store.records.push_back(std::move(record));
            }
            const uint64_t indexes = r.u64();
            for (uint64_t i = 0; i < indexes && r.ok; ++i) {
                IndexData index;
                index.name = r.text();
                index.has_key_path = r.u8() != 0;
                index.key_path = r.text();
                index.unique = r.u8() != 0;
                index.multi_entry = r.u8() != 0;
                store.indexes.push_back(std::move(index));
            }
            if (r.ok) database.stores.push_back(std::move(store));
        }
        if (r.ok && !database.name.empty()) out.push_back(std::move(database));
    }
    return r.ok;
}

/// Reads this origin's file, once, into the registry. A database already in
/// the registry — one this process made before the file was there — wins.
void load_origin_databases(const std::string& origin) {
    const std::string path = origin_file_path(origin);
    if (path.empty() || origins_loaded().count(origin) != 0) return;
    origins_loaded().insert(origin);
    std::string bytes;
    if (!kernel().read_whole_file(path, bytes) || bytes.empty()) return;
    std::vector<DatabaseData> databases;
    if (!parse_origin_databases(bytes, origin, databases)) return;
    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
    for (DatabaseData& database : databases) {
        const std::string key = database_key(origin, database.name);
        if (registry().count(key) != 0) continue;
        registry()[key] = std::move(database);
    }
}

/// Writes this origin's file: every database it has, or nothing at all when it
/// has none left and the file should say so.
void persist_origin_databases(const std::string& origin) {
    const std::string path = origin_file_path(origin);
    if (path.empty()) return;
    std::string bytes;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        bytes = serialize_origin_databases(origin);
    }
    std::error_code ignored;
    std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ignored);
    kernel().write_whole_file(path, bytes);
}

/// How many bytes this origin's file would be: the quota, in the unit a person
/// means by "how much this site keeps".
uint64_t origin_cost_locked(const std::string& origin) {
    return serialize_origin_databases(origin).size();
}

// ------------------------------------------------------------------- keys

/// A Date's time value, when `value` is a Date. The engine keeps it in the
/// object's internal slot, and `ObjectClass::Date` is what `Date.prototype.*`
/// checks before answering.
bool date_time(const JsValue& value, double& time) {
    if (value.type != JsType::Object || !value.object_val) return false;
    if (value.object_val->klass != ObjectClass::Date || !value.object_val->internal) return false;
    time = *std::static_pointer_cast<double>(value.object_val->internal);
    return true;
}

/// A binary key's bytes: an `ArrayBuffer`, or a view over one, which is what the
/// standard's "buffer source" means for a key.
bool key_bytes(const JsValue& value, std::string& out) {
    if (!is_buffer_source(value)) return false;
    return typed_array_bytes(value, out);
}

/// A key, in the order IndexedDB 3.0 gives them: number, date, string, binary,
/// array — and an array of keys, nested. Boolean, null, undefined and an
/// ordinary object are not keys.
bool is_key(const JsValue& value, int depth = 0) {
    if (depth > 32) return false;
    if (value.type == JsType::Number) return std::isfinite(value.number_val);
    if (value.type == JsType::String) return true;
    double time = 0;
    if (date_time(value, time)) return std::isfinite(time);
    std::string bytes;
    if (key_bytes(value, bytes)) return true;
    if (value.is_array()) {
        for (const JsValue& element : value.array_elements()) {
            if (!is_key(element, depth + 1)) return false;
        }
        return true;
    }
    return false;
}

/// Which of the five kinds a key is, in the standard's order.
int key_rank(const JsValue& value) {
    if (value.type == JsType::Number) return 0;
    double time = 0;
    if (date_time(value, time)) return 1;
    if (value.type == JsType::String) return 2;
    std::string bytes;
    if (key_bytes(value, bytes)) return 3;
    if (value.is_array()) return 4;
    return 5;                       // not a key; `is_key` has refused it already
}

int compare_strings(const std::string& left, const std::string& right) {
    if (left == right) return 0;
    return left < right ? -1 : 1;
}

/// IndexedDB 3.0 §"compare two keys". Arrays element by element, a prefix before
/// the longer; binary keys byte by byte, a prefix before the longer.
int compare_keys(const JsValue& a, const JsValue& b) {
    const int a_rank = key_rank(a), b_rank = key_rank(b);
    if (a_rank != b_rank) return a_rank < b_rank ? -1 : 1;
    switch (a_rank) {
    case 0:
        if (a.number_val == b.number_val) return 0;
        return a.number_val < b.number_val ? -1 : 1;
    case 1: {
        double left = 0, right = 0;
        date_time(a, left);
        date_time(b, right);
        if (left == right) return 0;
        return left < right ? -1 : 1;
    }
    case 2:
        return compare_strings(js_to_string(a), js_to_string(b));
    case 3: {
        std::string left, right;
        key_bytes(a, left);
        key_bytes(b, right);
        return compare_strings(left, right);
    }
    case 4: {
        const auto left = a.array_elements(), right = b.array_elements();
        const size_t shared = std::min(left.size(), right.size());
        for (size_t i = 0; i < shared; ++i) {
            if (const int order = compare_keys(left[i], right[i]); order != 0) return order;
        }
        if (left.size() == right.size()) return 0;
        return left.size() < right.size() ? -1 : 1;
    }
    default:
        return 0;
    }
}

/// A query of `null` or `undefined` is no query at all: the standard's
/// `IDBKeyRange?` takes `null`, and `getAll(null)` is every record.
bool absent(const JsValue& value) {
    return value.type == JsType::Undefined || value.type == JsType::Null;
}

/// The value a key path names. `'a.b.c'` is a property of a property; a path
/// that runs off the end of an object — or into a primitive — names nothing,
/// which the standard writes as `undefined` (and which is not a key).
JsValue value_at_path(const JsValue& value, const std::string& path) {
    JsValue current = value;
    size_t start = 0;
    while (true) {
        const size_t dot = path.find('.', start);
        const std::string part = dot == std::string::npos ? path.substr(start) : path.substr(start, dot - start);
        if (current.type != JsType::Object) return JsValue::make_undefined();
        current = current.get_property(part);
        if (dot == std::string::npos) break;
        start = dot + 1;
    }
    return current;
}

/// The keys one record's value gives an index: none when what its key path
/// names is not a key, one when it is, and — for a `multiEntry` index over an
/// array — one for each element that is a key, each at most once. The
/// standard's "extract a key from a value using a key path", and its
/// multiEntry variant.
void index_keys_of(const IndexData& index, const JsValue& value, std::vector<JsValue>& out) {
    out.clear();
    if (!index.has_key_path) return;
    const JsValue named = value_at_path(value, index.key_path);
    if (index.multi_entry && named.is_array()) {
        for (const JsValue& element : named.array_elements()) {
            if (!is_key(element)) continue;
            bool already = false;
            for (const JsValue& kept : out) {
                if (compare_keys(kept, element) == 0) { already = true; break; }
            }
            if (!already) out.push_back(element);
        }
        return;
    }
    if (is_key(named)) out.push_back(named);
}

/// A packet read back as a value. The reader spends the transferred slots a
/// packet carries, so it is read from a copy.
JsValue value_of_packet(const JsStructuredClone& packet) {
    JsStructuredClone copy = packet;
    JsValue value = JsValue::make_undefined();
    js_read_structured_clone(copy, value);
    return value;
}

bool clone_of(const JsValue& value, JsStructuredClone& out) {
    std::string error;
    return js_write_structured_clone(value, out, error);
}

// ------------------------------------------------------------- IDBKeyRange

/// A range of keys: the two ends, which of them are open, and which are there
/// at all (`only` has both, `lowerBound` one). Both ends are kept as clones, so
/// a range holds no `JsValue` and outlives any collection.
struct RangeState : JsExotic {
    JsStructuredClone lower;
    JsStructuredClone upper;
    bool has_lower{false};
    bool has_upper{false};
    bool lower_open{false};
    bool upper_open{false};
};

/// Whether `key` is inside `range`, by the standard's own comparisons.
bool in_range(const JsValue& key, const RangeState& range) {
    if (range.has_lower) {
        const int order = compare_keys(key, value_of_packet(range.lower));
        if (order < 0 || (order == 0 && range.lower_open)) return false;
    }
    if (range.has_upper) {
        const int order = compare_keys(key, value_of_packet(range.upper));
        if (order > 0 || (order == 0 && range.upper_open)) return false;
    }
    return true;
}

// ------------------------------------------------------------ JS objects

struct FactoryState : JsExotic {
    std::string origin;
};

struct TransactionState;

struct DatabaseState : JsExotic {
    std::string key;
    std::string origin;
    std::string name;
    bool version_change{false};   // true while this database's upgrade runs
    bool closed{false};           // `close()`; a closed one makes no transaction
    /// The realm that opened it. A connection belongs to its page: when the
    /// page is gone the connection is gone, and a version change stops waiting
    /// for it (see `live_connections`).
    std::uint64_t realm_id{0};
    std::shared_ptr<TransactionState> upgrade_tx;   // the versionchange transaction
    JsValue object;
    /// The open (or `deleteDatabase`) request that is waiting for this
    /// connection to close, so that its handlers stay alive while it is.
    JsValue waiting_on_me;
    void trace(Heap& heap) override {
        heap.mark_value(object);
        heap.mark_value(waiting_on_me);
    }
};

/// What one store held when a transaction first wrote to it: `abort()` puts it
/// back. In memory a store is a vector of records, so the copy is the rollback.
struct Undo {
    std::string store;
    std::vector<StoredRecord> records;
    int64_t next_key{1};
};

/// A task a transaction has asked for that may not run yet because an earlier
/// transaction with an overlapping scope is still going.
struct HeldTask {
    std::function<void()> run;
    JsValue keep;
};

struct TransactionState : JsExotic {
    std::shared_ptr<DatabaseState> db;
    std::vector<std::string> stores;
    std::string mode{"readonly"};
    int pending{0};
    bool complete_fired{false};
    bool aborted{false};
    bool finished{false};
    bool upgrade{false};
    uint64_t creation_task{0};        // the task that made it, and ...
    uint64_t active_task{0};          // ... the task of its last request's answer
    // The transactions this one waits for, the ones waiting for it, and the work
    // it has queued but may not run: a scope is one readwrite transaction at a
    // time, and the second one's requests answer only after the first commits.
    std::vector<std::weak_ptr<TransactionState>> waiting_for;
    std::vector<std::weak_ptr<TransactionState>> successors;
    std::vector<HeldTask> held;
    std::vector<Undo> undo;           // one per store this transaction has written
    std::vector<JsValue> live_requests;
    JsValue error;
    JsValue object;
    void trace(Heap& heap) override {
        heap.mark_value(object);
        heap.mark_value(error);
        for (const JsValue& request : live_requests) heap.mark_value(request);
        for (const HeldTask& task : held) heap.mark_value(task.keep);
    }
};

struct StoreState : JsExotic {
    std::shared_ptr<TransactionState> tx;
    std::string name;
};

/// An `IDBIndex` is a name inside a store inside a transaction: it carries no
/// records, and every query it answers reads the store through the transaction,
/// the same way the store's own methods do.
struct IndexState : JsExotic {
    std::shared_ptr<TransactionState> tx;
    std::string store;
    std::string name;
    JsValue store_object;   ///< so that `index.objectStore === store`
    void trace(Heap& heap) override { heap.mark_value(store_object); }
};

/// One record a cursor can be put in front of: the key the cursor is ordered
/// by (the index's key, or the record's own), the record's primary key, and its
/// value.
struct CursorHit {
    JsValue key;
    JsValue primary;
    JsValue value;
};

/// A cursor is a position: the query it walks, the direction, and the key and
/// primary key it last answered with. It holds no copy of the records — every
/// step reads the store again — which is why `continue` sees a write the same
/// transaction made between steps.
struct CursorState : JsExotic {
    std::shared_ptr<TransactionState> tx;
    std::string store;
    std::string index;                 // empty: the store's own keys
    bool keys_only{false};             // `openKeyCursor`
    std::string direction{"next"};
    bool has_range{false};
    RangeState range;
    bool positioned{false};
    bool exhausted{false};             // the last step answered `null`
    bool key_only{false};              // `continue(key)`: no primary key yet
    JsValue key;
    JsValue primary_key;
    JsValue source;                    // the store or index object it came from
    JsValue request;                   // the request it answers through
    JsValue object;                    // the cursor itself
    void trace(Heap& heap) override {
        heap.mark_value(key);
        heap.mark_value(primary_key);
        heap.mark_value(source);
        heap.mark_value(request);
        heap.mark_value(object);
    }
};

template <typename T>
std::shared_ptr<T> idb_state_of(const JsValue& value);
[[noreturn]] void refuse_now(const char* name, const std::string& message);

bool forward_direction(const std::string& direction) {
    return direction == "next" || direction == "nextunique";
}

bool unique_direction(const std::string& direction) {
    return direction == "nextunique" || direction == "prevunique";
}

/// Which way a direction says to walk. A direction the standard does not name
/// is a TypeError where it is asked for, so this is only reached with one of the
/// four; the store's own order — by primary key — is `next`.
std::string direction_argument(const JsValue& value) {
    if (!value.is_object() && value.type != JsType::String) return "next";
    const std::string direction = value.type == JsType::String ? js_to_string(value) : std::string("next");
    if (direction.empty() || direction == "next") return "next";
    if (direction == "nextunique" || direction == "prev" || direction == "prevunique") return direction;
    refuse_now("TypeError", "Failed to execute 'openCursor': The provided value '" + direction +
                                "' is not a valid enum value of type IDBCursorDirection.");
}

/// Every record the cursor may answer with, in the cursor's own order: by its
/// key and then by primary key, reversed for `prev`, one record for each key
/// where the direction says unique.
void cursor_hits(StoreData* store, const IndexData* index, const CursorState& cursor,
                 std::vector<CursorHit>& hits) {
    hits.clear();
    for (const StoredRecord& record : store->records) {
        if (index) {
            std::vector<JsValue> keys;
            index_keys_of(*index, value_of_packet(record.value), keys);
            for (const JsValue& key : keys) {
                if (cursor.has_range && !in_range(key, cursor.range)) continue;
                hits.push_back(CursorHit{key, value_of_packet(record.key), value_of_packet(record.value)});
            }
        } else {
            const JsValue key = value_of_packet(record.key);
            if (cursor.has_range && !in_range(key, cursor.range)) continue;
            hits.push_back(CursorHit{key, key, value_of_packet(record.value)});
        }
    }
    // The records are kept in primary-key order, so a stable sort on the key
    // leaves equal keys in that order; reversing then gives descending key and,
    // within a key, descending primary key, which is what `prev` asks for.
    std::stable_sort(hits.begin(), hits.end(),
                     [](const CursorHit& left, const CursorHit& right) { return compare_keys(left.key, right.key) < 0; });
    if (!forward_direction(cursor.direction)) std::reverse(hits.begin(), hits.end());
    if (unique_direction(cursor.direction)) {
        std::vector<CursorHit> kept;
        for (CursorHit& hit : hits) {
            if (!kept.empty() && compare_keys(kept.back().key, hit.key) == 0) continue;
            kept.push_back(std::move(hit));
        }
        hits.swap(kept);
    }
}

/// A query that is a key is the range of that key alone.
void only_range(const JsValue& key, RangeState& out) {
    out = RangeState{};
    out.has_lower = out.has_upper = true;
    out.lower_open = out.upper_open = false;
    clone_of(key, out.lower);
    out.upper = out.lower;
}

/// Reads the query a cursor was given: nothing, a range, or a key.
void cursor_query(Args& args, bool& has_range, RangeState& range) {
    has_range = false;
    range = RangeState{};
    if (args.empty() || absent(args[0])) return;
    if (auto found = idb_state_of<RangeState>(args[0])) {
        has_range = true;
        range = *found;
        return;
    }
    if (!is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
    has_range = true;
    only_range(args[0], range);
}

/// Whether a hit is past where the cursor stands, in its own direction.
bool hit_after_position(const CursorHit& hit, const CursorState& cursor) {
    if (!cursor.positioned) return true;
    const int by_key = compare_keys(hit.key, cursor.key);
    // A position that is a key alone — `continue(key)` — accepts any record
    // with that key, so only the keys strictly before it are skipped.
    if (cursor.key_only) return forward_direction(cursor.direction) ? by_key >= 0 : by_key <= 0;
    const int by_primary = compare_keys(hit.primary, cursor.primary_key);
    if (forward_direction(cursor.direction)) return by_key > 0 || (by_key == 0 && by_primary > 0);
    return by_key < 0 || (by_key == 0 && by_primary < 0);
}

struct RequestState : JsExotic {
    std::shared_ptr<TransactionState> tx;
    JsValue object;
    void trace(Heap& heap) override { heap.mark_value(object); }
};

struct Prototypes {
    JsObject* database{nullptr};
    JsObject* transaction{nullptr};
    JsObject* store{nullptr};
    JsObject* request{nullptr};
    JsObject* open_request{nullptr};
    JsObject* range{nullptr};
    JsObject* index{nullptr};
    JsObject* cursor{nullptr};
    JsObject* cursor_with_value{nullptr};
};

template <typename T>
std::shared_ptr<T> idb_state_of(const JsValue& value) {
    if (value.type != JsType::Object || !value.object_val || !value.object_val->exotic) return nullptr;
    return std::dynamic_pointer_cast<T>(value.object_val->exotic);
}

JsValue make_instance(JsObject* proto, std::shared_ptr<JsExotic> state) {
    JsValue instance = JsValue::make_object();
    if (instance.object_val) {
        instance.object_val->prototype = proto;
        instance.object_val->exotic = std::move(state);
    }
    return instance;
}

void set_tag(JsValue& proto, const char* tag) {
    if (!proto.object_val) return;
    auto& slot = proto.object_val->properties.entry("@@\x01toStringTag");
    slot.second = JsValue::make_string(tag);
    slot.flags = PropertyMap::Configurable;
}

JsValue make_illegal_constructor(const char* name, JsObject* proto) {
    const std::string message = std::string("Failed to construct '") + name + "': Illegal constructor";
    JsValue ctor = js_make_native(name, 0, [message](Args) -> JsValue {
        js_throw_type_error(message);
        return JsValue::make_undefined();
    });
    if (ctor.object_val) ctor.object_val->prototype = proto;
    ctor.define_property("prototype", JsValue::make_object(proto),
                         PropertyMap::Hidden);
    return ctor;
}

JsValue strings_array(const std::vector<std::string>& names) {
    JsValue array = JsValue::make_array();
    if (array.object_val) {
        for (size_t i = 0; i < names.size(); ++i) {
            array.set_property(std::to_string(i), JsValue::make_string(names[i]));
        }
        array.set_property("length", JsValue::make_number(static_cast<double>(names.size())));
    }
    return array;
}

// ---------------------------------------------------------------- requests


/// The `on<type>` attribute of an object, called with the event. The engine's
/// `dispatch()` walks listeners and handlers alike, but it does so for an event
/// target it knows; an IDB request, database or transaction is a plain object
/// with an `on*` slot, and this is what fires it.
void call_handler(const JsValue& target, const char* type, const JsValue& event) {
    JsValue handler = target.get_property(std::string("on") + type);
    if (handler.type != JsType::Function && handler.type != JsType::NativeFunction) return;
    // `e.target` is how every IndexedDB sample reaches the request, and an event
    // that is only called with a handler has no target unless it is dispatched.
    const bool dispatched = begin_event_dispatch_at_target(event, target, true);
    js_call_guarded(handler, target, {event});
    if (dispatched) end_event_dispatch_at_target(event);
}

// ------------------------------------------------------- the connections
//
// Every open of a database is a connection, and a connection that is still open
// can stop a version change: an `open()` at a higher version, and a
// `deleteDatabase()`, fire `versionchange` on the others and wait for them to
// close. A connection that has not closed by the time the request would have
// answered fires `blocked` on it, and the request answers when the last one
// goes. `close()` is the page's side of that, and a closed connection makes no
// transaction.

struct PendingChange {
    std::function<void()> proceed;   // the version change, once everyone has gone
};

std::map<std::string, std::vector<std::weak_ptr<DatabaseState>>>& connections() {
    static std::map<std::string, std::vector<std::weak_ptr<DatabaseState>>> open_connections;
    return open_connections;
}

/// Whether the realm that opened a connection is still there. A page that has
/// gone took its connections with it, as a browser's document does, whether or
/// not a collection has got round to its objects yet.
bool realm_lives(std::uint64_t id) {
    Realm* realm = find_realm(id);
    return realm && realm->alive;
}

/// The connections to one database that have not been closed (or collected), and
/// whose page is still there.
std::vector<std::shared_ptr<DatabaseState>> live_connections(const std::string& key) {
    std::vector<std::shared_ptr<DatabaseState>> live;
    auto& all = connections()[key];
    all.erase(std::remove_if(all.begin(), all.end(), [](const std::weak_ptr<DatabaseState>& weak) {
                   auto held = weak.lock();
                   return !held || held->closed || !realm_lives(held->realm_id);
               }),
               all.end());
    for (const std::weak_ptr<DatabaseState>& weak : all) {
        if (auto held = weak.lock()) live.push_back(held);
    }
    return live;
}

std::map<std::string, std::vector<std::shared_ptr<PendingChange>>>& pending_changes() {
    static std::map<std::string, std::vector<std::shared_ptr<PendingChange>>> waiting;
    return waiting;
}

void register_connection(const std::shared_ptr<DatabaseState>& db) {
    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
    connections()[db->key].push_back(db);
}

/// `versionchange` says a version is about to be made that this connection
/// cannot use: its stores and its indexes may go. `null` is a delete.
void fire_versionchange(const std::shared_ptr<DatabaseState>& db, const JsValue& new_version) {
    int64_t old_version = 0;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        auto found = registry().find(db->key);
        if (found != registry().end()) old_version = found->second.version;
    }
    JsValue event = make_event(current_realm(), "Event", "versionchange", false, false);
    event.set_property("oldVersion", JsValue::make_number(static_cast<double>(old_version)));
    event.set_property("newVersion", new_version);
    call_handler(db->object, "versionchange", event);
}

/// Runs `proceed` — the version change — now if this database has no other
/// connection, or once they have closed. If they have not closed by the time it
/// is asked, the request fires `blocked` and stays pending.
void when_connections_close(const std::string& key, const JsValue& request, const JsValue& new_version,
                            std::function<void()> proceed) {
    std::vector<std::shared_ptr<DatabaseState>> live;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        live = live_connections(key);
    }
    if (live.empty()) {
        proceed();
        return;
    }
    for (const std::shared_ptr<DatabaseState>& db : live) fire_versionchange(db, new_version);
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        live = live_connections(key);        // a handler may have closed it
    }
    if (live.empty()) {
        proceed();
        return;
    }
    auto pending = std::make_shared<PendingChange>();
    pending->proceed = std::move(proceed);
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        pending_changes()[key].push_back(pending);
        for (const std::shared_ptr<DatabaseState>& db : live) db->waiting_on_me = request;
    }
    call_handler(request, "blocked", make_event(current_realm(), "Event", "blocked", false, false));
}

/// Posts a task to the loop for after the current script has finished.
/// Declared here, defined below: both the connections and the transactions
/// queue work.
void queue_task(std::function<void()> task, const JsValue& keep);

/// A connection has closed: if it was the last one a version change was waiting
/// for, that version change runs, on a task of its own — a `close()` inside a
/// handler must not run an upgrade inside it.
void release_pending_change(const std::string& key) {
    std::vector<std::shared_ptr<PendingChange>> ready;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        if (!live_connections(key).empty()) return;
        auto found = pending_changes().find(key);
        if (found == pending_changes().end()) return;
        ready = std::move(found->second);
        pending_changes().erase(found);
    }
    for (const std::shared_ptr<PendingChange>& pending : ready) {
        queue_task([pending]() {
            if (pending->proceed) pending->proceed();
        }, JsValue::make_undefined());
    }
}

struct TransactionState;
struct RequestState;

void snapshot_store(const std::shared_ptr<TransactionState>& tx, const std::string& name);
void abort_transaction(const std::shared_ptr<TransactionState>& tx, const char* name, const std::string& message);
void abort_unless_prevented(const std::shared_ptr<TransactionState>& tx, const JsValue& event,
                            const char* name, const std::string& message);

void queue_task(std::function<void()> task, const JsValue& keep) {
    EventLoop::default_loop().post_task(std::move(task), {js_roots({keep})});
}

JsValue make_request(const std::shared_ptr<TransactionState>& tx, JsObject* proto) {
    auto state = std::make_shared<RequestState>();
    state->tx = tx;
    JsValue request = make_instance(proto, state);
    state->object = request;
    request.set_property("result", JsValue::make_undefined());
    request.set_property("error", JsValue::make_undefined());
    request.set_property("readyState", JsValue::make_string("pending"));
    if (tx) {
        ++tx->pending;
        tx->live_requests.push_back(request);
    }
    return request;
}

/// The request has its answer: it is no longer one an abort has to fail.
void forget(const JsValue& request) {
    auto state = idb_state_of<RequestState>(request);
    if (!state || !state->tx) return;
    auto& live = state->tx->live_requests;
    live.erase(std::remove_if(live.begin(), live.end(), [&](const JsValue& held) {
                   return held.object_val.get() == request.object_val.get();
               }),
               live.end());
}

void answer(JsValue request, const JsValue& result) {
    auto asking = idb_state_of<RequestState>(request);
    if (asking && asking->tx && asking->tx->finished) return;   // the transaction is gone, and so is the answer
    forget(request);
    request.set_property("result", result);
    request.set_property("error", JsValue::make_undefined());
    request.set_property("readyState", JsValue::make_string("done"));
    call_handler(request, "success", make_event(current_realm(), "Event", "success", false, false));
}

void refuse(JsValue request, const char* name, const std::string& message) {
    auto asking = idb_state_of<RequestState>(request);
    if (asking && asking->tx && asking->tx->finished) return;
    Realm& realm = current_realm();
    const std::shared_ptr<TransactionState> tx = asking ? asking->tx : nullptr;
    forget(request);
    request.set_property("result", JsValue::make_undefined());
    request.set_property("error", make_dom_exception(realm, name, message));
    request.set_property("readyState", JsValue::make_string("done"));
    // `error` is cancelable: a page that calls `preventDefault()` keeps its
    // transaction, and one that does not loses it — the standard's own step,
    // and what a duplicate `add` does to a page that never asked for it.
    JsValue event = make_event(realm, "Event", "error", false, true);
    call_handler(request, "error", event);
    abort_unless_prevented(tx, event, "AbortError", "The transaction was aborted because a request failed.");
}

void finish_transaction(const std::shared_ptr<TransactionState>& tx);

/// The transaction is over: `complete` fires on a task of its own, and the
/// transactions that were waiting on its scope may run — after that task, so
/// that a later transaction never answers before the earlier one is complete.
void commit_now(const std::shared_ptr<TransactionState>& tx) {
    if (!tx || tx->complete_fired || tx->finished || tx->upgrade) return;
    tx->complete_fired = true;
    JsValue object = tx->object;
    if (object.type == JsType::Object) {
        call_handler(object, "complete", make_event(current_realm(), "Event", "complete", false, false));
    }
    if (tx->db) persist_origin_databases(tx->db->origin);
    finish_transaction(tx);
}

void fire_complete(const std::shared_ptr<TransactionState>& tx) {
    if (!tx || tx->complete_fired || tx->finished || tx->upgrade) return;
    queue_task([tx]() { commit_now(tx); }, tx->object);
}

/// One of a transaction's requests is answered. The transaction fires
/// `complete` on a task of its own when the last one is.
void settle(const std::shared_ptr<TransactionState>& tx) {
    if (!tx || tx->complete_fired || tx->finished) return;
    if (tx->pending > 0) --tx->pending;
    if (tx->pending > 0) return;
    if (tx->upgrade) {                // the upgrade's own `complete` is the open request's
        tx->complete_fired = true;
        return;
    }
    fire_complete(tx);
}

/// Whether a transaction may be used where the script is now: in the task that
/// made it, or in the task one of its requests is being answered in
/// (`EventLoop::current_task`, and the design in docs/tasks/1368-...). A
/// microtask runs inside its task and is neither.
bool may_be_used(const std::shared_ptr<TransactionState>& tx) {
    if (!tx || tx->finished) return false;
    const uint64_t now = EventLoop::default_loop().current_task();
    return now == tx->creation_task || now == tx->active_task;
}

/// A write in a transaction that cannot write. The mode is the whole of it:
/// `readonly` reads and nothing else, `readwrite` does both, and the version
/// change transaction makes and drops stores and indexes.
void refuse_readonly(const std::shared_ptr<TransactionState>& tx, const char* method, const char* interface) {
    if (!tx || tx->mode != "readonly") return;
    refuse_now("ReadOnlyError", std::string("Failed to execute '") + method + "' on '" + interface +
                                    "': The transaction is read-only.");
}

/// Every transaction that has not finished, per database. Only the ordering of
/// overlapping scopes uses it, and it holds weak pointers: a transaction that
/// was never released leaks nothing.
std::map<std::string, std::vector<std::weak_ptr<TransactionState>>>& live_transactions() {
    static std::map<std::string, std::vector<std::weak_ptr<TransactionState>>> live;
    return live;
}

bool scopes_overlap(const TransactionState& a, const TransactionState& b) {
    for (const std::string& left : a.stores) {
        for (const std::string& right : b.stores) {
            if (left == right) return true;
        }
    }
    return false;
}

/// Whether `later` has to wait for `earlier`: they overlap and one of them
/// writes. Two `readonly` transactions may run together; nothing else may.
bool conflicts(const TransactionState& later, const TransactionState& earlier) {
    if (!scopes_overlap(later, earlier)) return false;
    return later.mode == "readwrite" || earlier.mode == "readwrite";
}

/// Queues a task for a transaction: now if it may run, or when the transactions
/// it waits for have finished.

/// Registers a new transaction against the ones already live on its database,
/// and returns whether it may run at once. The versionchange transaction is not
/// registered: it runs before any other can be made.
void begin_ordering(const std::shared_ptr<TransactionState>& tx) {
    if (!tx || tx->upgrade || tx->mode == "versionchange") return;
    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
    auto& live = live_transactions()[tx->db->key];
    live.erase(std::remove_if(live.begin(), live.end(), [](const std::weak_ptr<TransactionState>& weak) {
                   auto held = weak.lock();
                   return !held || held->finished;
               }),
               live.end());
    for (const std::weak_ptr<TransactionState>& weak : live) {
        std::shared_ptr<TransactionState> earlier = weak.lock();
        if (!earlier || earlier->finished || earlier.get() == tx.get()) continue;
        if (!conflicts(*tx, *earlier)) continue;
        tx->waiting_for.push_back(earlier);
        earlier->successors.push_back(tx);
    }
    live.push_back(tx);
}

void queue_or_hold(const std::shared_ptr<TransactionState>& tx, std::function<void()> task, const JsValue& keep) {
    if (tx && !tx->waiting_for.empty()) {
        tx->held.push_back(HeldTask{std::move(task), keep});
        return;
    }
    queue_task(std::move(task), keep);
}

/// The transaction's work is done and its `complete` is queued: whatever was
/// waiting for it may run now, and in the order the tasks were asked for.
void finish_transaction(const std::shared_ptr<TransactionState>& tx) {
    if (!tx) return;
    std::vector<std::shared_ptr<TransactionState>> ready;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        auto found = live_transactions().find(tx->db->key);
        if (found != live_transactions().end()) {
            auto& live = found->second;
            live.erase(std::remove_if(live.begin(), live.end(), [&](const std::weak_ptr<TransactionState>& weak) {
                           auto held = weak.lock();
                           return !held || held->finished || held.get() == tx.get();
                       }),
                       live.end());
        }
        for (const std::weak_ptr<TransactionState>& weak : tx->successors) {
            std::shared_ptr<TransactionState> later = weak.lock();
            if (!later) continue;
            auto& waits = later->waiting_for;
            waits.erase(std::remove_if(waits.begin(), waits.end(), [&](const std::weak_ptr<TransactionState>& other) {
                            auto held = other.lock();
                            return !held || held->finished || held.get() == tx.get();
                        }),
                        waits.end());
            if (waits.empty()) ready.push_back(later);
        }
        tx->successors.clear();
        tx->waiting_for.clear();
    }
    for (const std::shared_ptr<TransactionState>& later : ready) {
        std::vector<HeldTask> released;
        released.swap(later->held);
        for (HeldTask& task : released) queue_task(std::move(task.run), task.keep);
    }
}

/// The stores a transaction has written, copied once, before it writes.
void snapshot_store(const std::shared_ptr<TransactionState>& tx, const std::string& name) {
    if (!tx) return;
    for (const Undo& undo : tx->undo) {
        if (undo.store == name) return;
    }
    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
    auto found = registry().find(tx->db->key);
    if (found == registry().end()) return;
    StoreData* store = find_store(found->second, name);
    if (!store) return;
    Undo undo;
    undo.store = name;
    undo.records = store->records;
    undo.next_key = store->next_key;
    tx->undo.push_back(std::move(undo));
}

/// Undoes what the transaction wrote and tells everything that was waiting on
/// it: the page, with `abort`; each request still in it, with `AbortError`.
void abort_transaction(const std::shared_ptr<TransactionState>& tx, const char* name, const std::string& message) {
    if (!tx || tx->finished) return;
    tx->finished = true;
    tx->aborted = true;
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        auto found = registry().find(tx->db->key);
        if (found != registry().end()) {
            for (auto undo = tx->undo.rbegin(); undo != tx->undo.rend(); ++undo) {
                StoreData* store = find_store(found->second, undo->store);
                if (!store) continue;
                store->records = undo->records;
                store->next_key = undo->next_key;
            }
        }
    }
    tx->undo.clear();
    Realm& realm = current_realm();
    tx->error = make_dom_exception(realm, name, message);
    if (tx->db) persist_origin_databases(tx->db->origin);
    std::vector<JsValue> live = tx->live_requests;
    tx->live_requests.clear();
    tx->pending = 0;
    tx->complete_fired = true;
    for (JsValue request : live) {
        request.set_property("result", JsValue::make_undefined());
        request.set_property("error", make_dom_exception(realm, "AbortError", "The transaction was aborted."));
        request.set_property("readyState", JsValue::make_string("done"));
        call_handler(request, "error", make_event(realm, "Event", "error", false, true));
    }
    call_handler(tx->object, "abort", make_event(realm, "Event", "abort", false, false));
}

/// A request that has failed on its own takes its transaction with it, unless
/// the page called `preventDefault()` on the event.
void abort_unless_prevented(const std::shared_ptr<TransactionState>& tx, const JsValue& event,
                            const char* name, const std::string& message) {
    if (!tx || tx->finished) return;
    if (event.type == JsType::Object && event_default_prevented(event)) return;
    abort_transaction(tx, name, message);
}

JsValue make_transaction(const std::shared_ptr<DatabaseState>& db, const std::vector<std::string>& stores,
                         const std::string& mode, const Prototypes& protos, bool upgrade = false) {
    auto state = std::make_shared<TransactionState>();
    state->db = db;
    state->stores = stores;
    state->mode = mode;
    // The transaction an `open` makes is the version change transaction, and
    // must be one *before* it is registered: an upgrade transaction is never
    // finished, so one that joined the queue would hold every later `readwrite`
    // of its database for ever.
    state->upgrade = upgrade;
    state->creation_task = EventLoop::default_loop().current_task();
    JsValue transaction = make_instance(protos.transaction, state);
    state->object = transaction;
    begin_ordering(state);
    // Nothing asked of a transaction, nothing to wait for: it commits when the
    // task that made it is over, and `complete` fires in a task after that. A
    // transaction that is asked for something is answered by `settle` instead.
    queue_task([state]() {
        if (state->pending == 0) commit_now(state);
    }, transaction);
    return transaction;
}

JsValue make_index_object(const std::shared_ptr<TransactionState>& tx, const std::string& store,
                          const std::string& name, const JsValue& store_object, const Prototypes& protos) {
    auto state = std::make_shared<IndexState>();
    state->tx = tx;
    state->store = store;
    state->name = name;
    state->store_object = store_object;
    return make_instance(protos.index, state);
}

JsValue make_cursor_object(const std::shared_ptr<TransactionState>& tx, const std::shared_ptr<CursorState>& state,
                           const Prototypes& protos) {
    JsValue cursor = make_instance(state->keys_only ? protos.cursor : protos.cursor_with_value, state);
    state->object = cursor;
    (void)tx;
    return cursor;
}

/// One step of a cursor: the next hit in its direction, or `null` when there is
/// none left. `steps` is 1 for an open and a `continue`, and what `advance` was
/// asked for.
void step_cursor(const std::shared_ptr<CursorState>& cursor, const JsValue& request, int steps) {
    if (!cursor || !cursor->tx || cursor->tx->finished) return;
    JsValue answering = JsValue::make_null();
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        auto found = registry().find(cursor->tx->db->key);
        StoreData* store = found == registry().end() ? nullptr : find_store(found->second, cursor->store);
        if (!store) {
            refuse(request, "InvalidStateError", "The object store is not in the transaction's scope.");
            settle(cursor->tx);
            return;
        }
        const IndexData* index = nullptr;
        if (!cursor->index.empty()) {
            for (const IndexData& candidate : store->indexes) {
                if (candidate.name == cursor->index) index = &candidate;
            }
            if (!index) {
                refuse(request, "InvalidStateError", "The index is not in the transaction's scope.");
                settle(cursor->tx);
                return;
            }
        }
        std::vector<CursorHit> hits;
        cursor_hits(store, index, *cursor, hits);
        std::vector<const CursorHit*> walked;
        for (const CursorHit& hit : hits) {
            if (hit_after_position(hit, *cursor)) walked.push_back(&hit);
        }
        const CursorHit* chosen =
            static_cast<int>(walked.size()) >= steps ? walked[static_cast<size_t>(steps) - 1] : nullptr;
        if (chosen) {
            cursor->key = chosen->key;
            cursor->primary_key = chosen->primary;
            cursor->positioned = true;
            cursor->key_only = false;
            cursor->exhausted = false;
            answering = cursor->object;
        } else {
            cursor->exhausted = true;
        }
    }
    answer(request, answering);
    settle(cursor->tx);
}

JsValue make_store_object(const std::shared_ptr<TransactionState>& tx, const std::string& name,
                          const Prototypes& protos) {
    auto state = std::make_shared<StoreState>();
    state->tx = tx;
    state->name = name;
    return make_instance(protos.store, state);
}

// ------------------------------------------------------------------ errors

[[noreturn]] void refuse_now(const char* name, const std::string& message) {
    throw_dom(current_realm(), name, message);
}

std::string name_argument(Args args, const char* method) {
    if (args.empty() || args[0].type == JsType::Undefined) {
        refuse_now("TypeError", std::string("Failed to execute '") + method +
                                    "' on 'IDBFactory': 1 argument required, but only 0 present.");
    }
    return js_to_string(args[0]);
}

}  // namespace

// ---------------------------------------------------------------------------

IndexedDbGlobals make_indexed_db_globals(const std::string& origin_key) {
    IndexedDbGlobals globals;

    JsValue factory_proto = JsValue::make_object();
    JsValue database_proto = JsValue::make_object();
    JsValue transaction_proto = JsValue::make_object();
    JsValue store_proto = JsValue::make_object();
    JsValue request_proto = JsValue::make_object();
    JsValue open_request_proto = JsValue::make_object();
    JsValue version_change_event_proto = JsValue::make_object();
    JsValue index_proto = JsValue::make_object();
    JsValue cursor_proto = JsValue::make_object();
    JsValue cursor_with_value_proto = JsValue::make_object();
    set_tag(factory_proto, "IDBFactory");
    set_tag(database_proto, "IDBDatabase");
    set_tag(transaction_proto, "IDBTransaction");
    set_tag(store_proto, "IDBObjectStore");
    set_tag(request_proto, "IDBRequest");
    set_tag(open_request_proto, "IDBOpenDBRequest");
    set_tag(version_change_event_proto, "IDBVersionChangeEvent");
    set_tag(index_proto, "IDBIndex");
    set_tag(cursor_proto, "IDBCursor");
    set_tag(cursor_with_value_proto, "IDBCursorWithValue");

    auto protos = std::make_shared<Prototypes>();
    protos->database = database_proto.object_val.get();
    protos->transaction = transaction_proto.object_val.get();
    protos->store = store_proto.object_val.get();
    protos->request = request_proto.object_val.get();
    protos->open_request = open_request_proto.object_val.get();

    // ------------------------------------------------------- IDBRequest
    //
    // `result`, `error`, `readyState`, `source` and `transaction` are own data
    // properties of the request, set by the task that answers it, and not
    // accessors on the prototype. A getter on the prototype would shadow the
    // own property that has to hold the answer: an ordinary assignment to a
    // name whose accessor is in the prototype and has no setter does nothing in
    // sloppy code, which is how the first draft of this file answered
    // `undefined` for every key it had just stored.

    // -------------------------------------------------- IDBObjectStore

    if (store_proto.object_val) {
        JsObject* proto = store_proto.object_val.get();
        js_define_getter(proto, "name", [](Args) {
            auto state = idb_state_of<StoreState>(JsValue::current_this());
            if (!state) return JsValue::make_undefined();
            return JsValue::make_string(state->name);
        });
        js_define_getter(proto, "keyPath", [](Args) {
            auto state = idb_state_of<StoreState>(JsValue::current_this());
            if (!state || !state->tx) return JsValue::make_null();
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->tx->db->key);
            if (found == registry().end()) return JsValue::make_null();
            StoreData* store = find_store(found->second, state->name);
            if (!store || !store->has_key_path) return JsValue::make_null();
            return JsValue::make_string(store->key_path);
        });
        js_define_getter(proto, "autoIncrement", [](Args) {
            auto state = idb_state_of<StoreState>(JsValue::current_this());
            if (!state || !state->tx) return JsValue::make_boolean(false);
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->tx->db->key);
            if (found == registry().end()) return JsValue::make_boolean(false);
            StoreData* store = find_store(found->second, state->name);
            return JsValue::make_boolean(store && store->auto_increment);
        });
        js_define_getter(proto, "transaction", [](Args) {
            auto state = idb_state_of<StoreState>(JsValue::current_this());
            if (!state || !state->tx) return JsValue::make_undefined();
            return state->tx->object;
        });

        /// `put` and `add` differ in one step: `add` refuses a key that is
        /// already there with ConstraintError.
        auto write = [protos](Args args, bool only_add) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            refuse_readonly(tx, only_add ? "add" : "put", "IDBObjectStore");
            if (args.empty()) refuse_now("TypeError", "Failed to execute 'put' on 'IDBObjectStore': 1 argument required, but only 0 present.");

            StoreData* store = nullptr;
            std::string key_path;
            bool has_key_path = false, auto_increment = false;
            {
                std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                auto found = registry().find(tx->db->key);
                if (found == registry().end()) refuse_now("InvalidStateError", "The database is not open.");
                store = find_store(found->second, state->name);
                if (!store) refuse_now("InvalidStateError", "The object store is not in the transaction's scope.");
                key_path = store->key_path;
                has_key_path = store->has_key_path;
                auto_increment = store->auto_increment;
            }

            JsValue key = args.size() > 1 ? args[1] : JsValue::make_undefined();
            if (has_key_path && key.type != JsType::Undefined) {
                refuse_now("DataError", "The object store uses in-line keys and the key parameter was provided.");
            }
            if (has_key_path) key = value_at_path(args[0], key_path);
            const bool no_key = key.type == JsType::Undefined;
            if (no_key && !auto_increment) {
                refuse_now("DataError", "The object store uses out-of-line keys and has no key generator and the key parameter was not provided.");
            }
            if (!no_key && !is_key(key)) refuse_now("DataError", "The parameter is not a valid key.");

            JsStructuredClone value_clone;
            if (!clone_of(args[0], value_clone)) {
                refuse_now("DataError", "The value could not be cloned.");
            }
            JsStructuredClone key_clone;
            if (!no_key) clone_of(key, key_clone);

            const std::string name = state->name;
            snapshot_store(tx, name);
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, name, value_clone, key_clone, no_key, auto_increment, only_add]() mutable {
                if (tx->finished) return;       // aborted before this task ran
                tx->active_task = EventLoop::default_loop().current_task();
                JsStructuredClone key_clone_used = key_clone;
                JsValue stored_key = no_key ? JsValue::make_undefined() : value_of_packet(key_clone_used);
                JsValue answer_key = stored_key;
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    if (found == registry().end()) {
                        refuse(request, "InvalidStateError", "The database is not open.");
                        settle(tx);
                        return;
                    }
                    StoreData* store = find_store(found->second, name);
                    if (!store) {
                        refuse(request, "InvalidStateError", "The object store is not in the transaction's scope.");
                        settle(tx);
                        return;
                    }
                    // A write is measured against the origin's quota in the bytes
                    // its file would be, so what a page is refused is the size a
                    // person means by what the site keeps — and the record it was
                    // refused for is not in the store afterwards.
                    const bool watching_quota = origin_limit_bytes() != 0;
                    const std::vector<StoredRecord> before_records = watching_quota ? store->records
                                                                                    : std::vector<StoredRecord>{};
                    const int64_t before_next_key = store->next_key;
                    if (no_key) {
                        answer_key = JsValue::make_number(static_cast<double>(store->next_key++));
                    }
                    JsStructuredClone real_key;
                    clone_of(answer_key, real_key);
                    const int order_search = 0;
                    (void)order_search;
                    auto at = std::find_if(store->records.begin(), store->records.end(), [&](const StoredRecord& record) {
                        return compare_keys(value_of_packet(record.key), answer_key) == 0;
                    });
                    // A unique index refuses a second record whose key path gives
                    // a key one of the records already in the store has — the
                    // record this write replaces not being one of them.
                    for (const IndexData& index : store->indexes) {
                        if (!index.unique) continue;
                        std::vector<JsValue> wanted;
                        index_keys_of(index, value_of_packet(value_clone), wanted);
                        bool clash = false;
                        for (size_t i = 0; i < store->records.size() && !clash; ++i) {
                            if (store->records.begin() + static_cast<std::ptrdiff_t>(i) == at) continue;
                            std::vector<JsValue> held;
                            index_keys_of(index, value_of_packet(store->records[i].value), held);
                            for (const JsValue& mine : wanted) {
                                for (const JsValue& theirs : held) {
                                    if (compare_keys(mine, theirs) == 0) { clash = true; break; }
                                }
                                if (clash) break;
                            }
                        }
                        if (clash) {
                            refuse(request, "ConstraintError",
                                   "A mutation operation in the transaction failed because a constraint was not satisfied.");
                            settle(tx);
                            return;
                        }
                    }
                    if (at != store->records.end()) {
                        if (only_add) {
                            refuse(request, "ConstraintError", "A mutation operation in the transaction failed because a constraint was not satisfied.");
                            settle(tx);
                            return;
                        }
                        at->value = value_clone;
                        at->key = real_key;
                    } else {
                        StoredRecord record;
                        record.key = real_key;
                        record.value = value_clone;
                        store->records.push_back(std::move(record));
                        std::stable_sort(store->records.begin(), store->records.end(), [](const StoredRecord& left, const StoredRecord& right) {
                            return compare_keys(value_of_packet(left.key), value_of_packet(right.key)) < 0;
                        });
                    }
                    if (watching_quota && origin_cost_locked(tx->db->origin) > origin_limit_bytes()) {
                        store->records = before_records;
                        store->next_key = before_next_key;
                        refuse(request, "QuotaExceededError",
                               "The quota for this origin in IndexedDB has been exceeded.");
                        settle(tx);
                        return;
                    }
                }
                answer(request, answer_key);
                settle(tx);
            }, request);
            return request;
        };

        js_define_method(proto, "put", 2, [write](Args args) { return write(args, false); });
        js_define_method(proto, "add", 2, [write](Args args) { return write(args, true); });

        /// The one-key operations: `get`, `delete` and `count` read a key, and
        /// answer with the value, with nothing, and with how many records match.
        auto keyed = [protos](Args args, int what) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            // The argument of `get`, `delete` and `count` is a query: a key, or
            // a range a key falls in. `count()` with nothing is every record.
            const std::shared_ptr<RangeState> found_range =
                args.empty() ? nullptr : idb_state_of<RangeState>(args[0]);
            const bool has_key = !found_range && !args.empty() && !absent(args[0]);
            if (!found_range && has_key && !is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
            if (!found_range && what != 2 && !has_key) {
                refuse_now("DataError", "The parameter is not a valid key.");
            }
            if (what == 1) refuse_readonly(tx, "delete", "IDBObjectStore");
            JsStructuredClone key_clone;
            if (has_key) clone_of(args[0], key_clone);
            const bool ranged = found_range != nullptr;
            const RangeState range = found_range ? *found_range : RangeState{};
            const std::string name = state->name;
            if (what == 1) snapshot_store(tx, name);
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, name, key_clone, has_key, what, ranged, range]() mutable {
                if (tx->finished) return;
                tx->active_task = EventLoop::default_loop().current_task();
                JsValue key = has_key ? value_of_packet(key_clone) : JsValue::make_undefined();
                auto accepts = [&](const JsValue& candidate) {
                    if (ranged) return in_range(candidate, range);
                    return !has_key || compare_keys(candidate, key) == 0;
                };
                JsValue result = JsValue::make_undefined();
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    StoreData* store = found == registry().end() ? nullptr : find_store(found->second, name);
                    if (!store) {
                        refuse(request, "InvalidStateError", "The object store is not in the transaction's scope.");
                        settle(tx);
                        return;
                    }
                    size_t matches = 0;
                    for (const StoredRecord& record : store->records) {
                        if (!accepts(value_of_packet(record.key))) continue;
                        ++matches;
                        if (what == 0) {
                            result = value_of_packet(record.value);
                            break;          // `get` answers the first record in the range
                        } else if (what == 1) {
                            store->records.erase(std::remove_if(store->records.begin(), store->records.end(),
                                                                [&](const StoredRecord& candidate) {
                                                                    return accepts(value_of_packet(candidate.key));
                                                                }),
                                                 store->records.end());
                            break;
                        }
                    }
                    if (what == 2) result = JsValue::make_number(static_cast<double>(matches));
                }
                answer(request, result);
                settle(tx);
            }, request);
            return request;
        };

        js_define_method(proto, "get", 1, [keyed](Args args) { return keyed(args, 0); });
        js_define_method(proto, "delete", 1, [keyed](Args args) { return keyed(args, 1); });
        js_define_method(proto, "count", 1, [keyed](Args args) { return keyed(args, 2); });

        js_define_method(proto, "clear", 0, [protos](Args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            refuse_readonly(tx, "clear", "IDBObjectStore");
            const std::string name = state->name;
            snapshot_store(tx, name);
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, name]() {
                if (tx->finished) return;
                tx->active_task = EventLoop::default_loop().current_task();
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    if (StoreData* store = found == registry().end() ? nullptr : find_store(found->second, name)) {
                        store->records.clear();
                    }
                }
                answer(request, JsValue::make_undefined());
                settle(tx);
            }, request);
            return request;
        });

        js_define_getter(proto, "indexNames", [](Args) {
            auto state = idb_state_of<StoreState>(JsValue::current_this());
            if (!state || !state->tx) return strings_array({});
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->tx->db->key);
            std::vector<std::string> names;
            if (found != registry().end()) {
                if (StoreData* store = find_store(found->second, state->name)) {
                    for (const IndexData& index : store->indexes) names.push_back(index.name);
                }
            }
            return strings_array(names);
        });

        /// `createIndex` and `deleteIndex` change what the store *is*, so they
        /// are the version change transaction's alone — every other transaction
        /// gets `InvalidStateError`, as the standard says.
        js_define_method(proto, "createIndex", 2, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!tx->upgrade) {
                refuse_now("InvalidStateError", "The database is not running a version change transaction.");
            }
            if (args.empty()) {
                refuse_now("TypeError", "Failed to execute 'createIndex' on 'IDBObjectStore': 2 arguments required, but only 0 present.");
            }
            const std::string name = js_to_string(args[0]);
            if (args.size() < 2) {
                refuse_now("TypeError", "Failed to execute 'createIndex' on 'IDBObjectStore': 2 arguments required, but only 1 present.");
            }
            IndexData index;
            index.name = name;
            if (args[1].type == JsType::String) {
                index.has_key_path = true;
                index.key_path = js_to_string(args[1]);
            } else if (args[1].is_array()) {
                refuse_now("NotSupportedError", "A sequence key path is not implemented.");
            } else {
                refuse_now("SyntaxError", "The keyPath argument contains an invalid key path.");
            }
            if (index.key_path.empty()) index.has_key_path = false;
            if (args.size() > 2 && args[2].type == JsType::Object) {
                JsValue options = args[2];
                JsValue unique = options.get_property("unique");
                index.unique = unique.type == JsType::Boolean && unique.bool_val;
                JsValue multi = options.get_property("multiEntry");
                index.multi_entry = multi.type == JsType::Boolean && multi.bool_val;
            }
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(tx->db->key);
            StoreData* store = found == registry().end() ? nullptr : find_store(found->second, state->name);
            if (!store) refuse_now("InvalidStateError", "The object store is not in the transaction's scope.");
            for (const IndexData& present : store->indexes) {
                if (present.name == name) {
                    refuse_now("ConstraintError", "An index with the specified name already exists.");
                }
            }
            if (index.unique) {
                // A unique index over records that already clash could never be
                // satisfied; the standard aborts the transaction with
                // ConstraintError, and this refuses where it was asked, which is
                // the one place the fault can still be seen (see the phase).
                std::vector<std::vector<JsValue>> keys_of_records;
                for (const StoredRecord& record : store->records) {
                    std::vector<JsValue> keys;
                    index_keys_of(index, value_of_packet(record.value), keys);
                    for (const JsValue& mine : keys) {
                        for (const std::vector<JsValue>& earlier : keys_of_records) {
                            for (const JsValue& theirs : earlier) {
                                if (compare_keys(mine, theirs) == 0) {
                                    refuse_now("ConstraintError",
                                               "The object store has records that a unique index could not hold.");
                                }
                            }
                        }
                    }
                    keys_of_records.push_back(std::move(keys));
                }
            }
            store->indexes.push_back(index);
            return make_index_object(tx, state->name, name, self, *protos);
        });

        js_define_method(proto, "deleteIndex", 1, [](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!tx->upgrade) {
                refuse_now("InvalidStateError", "The database is not running a version change transaction.");
            }
            const std::string name = args.empty() ? std::string() : js_to_string(args[0]);
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(tx->db->key);
            StoreData* store = found == registry().end() ? nullptr : find_store(found->second, state->name);
            if (!store) refuse_now("InvalidStateError", "The object store is not in the transaction's scope.");
            auto at = std::remove_if(store->indexes.begin(), store->indexes.end(),
                                     [&](const IndexData& index) { return index.name == name; });
            if (at == store->indexes.end()) refuse_now("NotFoundError", "The specified index was not found.");
            store->indexes.erase(at, store->indexes.end());
            return JsValue::make_undefined();
        });

        js_define_method(proto, "index", 1, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            const std::string name = args.empty() ? std::string() : js_to_string(args[0]);
            {
                std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                auto found = registry().find(tx->db->key);
                StoreData* store = found == registry().end() ? nullptr : find_store(found->second, state->name);
                if (!store) refuse_now("InvalidStateError", "The object store is not in the transaction's scope.");
                bool present = false;
                for (const IndexData& index : store->indexes) present = present || index.name == name;
                if (!present) refuse_now("NotFoundError", "The specified index was not found.");
            }
            return make_index_object(tx, state->name, name, self, *protos);
        });

        /// `getAll` and `getAllKeys`: every value, or every key, whose key is in
        /// the query, in key order, at most `count` of them.
        auto bulk = [protos](Args args, bool keys_only) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            const std::shared_ptr<RangeState> found_range =
                args.empty() ? nullptr : idb_state_of<RangeState>(args[0]);
            const bool has_key = !found_range && !args.empty() && !absent(args[0]);
            if (!found_range && has_key && !is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
            JsStructuredClone key_clone;
            if (has_key) clone_of(args[0], key_clone);
            double limit = -1;
            if (args.size() > 1 && args[1].type != JsType::Undefined) {
                limit = js_to_number(args[1]);
                if (!(limit > 0)) {
                    refuse_now("TypeError", "Failed to execute 'getAll': The count argument must be a positive integer.");
                }
            }
            const bool ranged = found_range != nullptr;
            const RangeState range = found_range ? *found_range : RangeState{};
            const std::string name = state->name;
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, name, key_clone, has_key, ranged, range, limit, keys_only]() mutable {
                if (tx->finished) return;
                tx->active_task = EventLoop::default_loop().current_task();
                JsValue key = has_key ? value_of_packet(key_clone) : JsValue::make_undefined();
                auto accepts = [&](const JsValue& candidate) {
                    if (ranged) return in_range(candidate, range);
                    return !has_key || compare_keys(candidate, key) == 0;
                };
                JsValue result = JsValue::make_array();
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    StoreData* store = found == registry().end() ? nullptr : find_store(found->second, name);
                    if (!store) {
                        refuse(request, "InvalidStateError", "The object store is not in the transaction's scope.");
                        settle(tx);
                        return;
                    }
                    double taken = 0;
                    for (const StoredRecord& record : store->records) {
                        if (limit >= 0 && taken >= limit) break;
                        if (!accepts(value_of_packet(record.key))) continue;
                        result.set_property(std::to_string(static_cast<int64_t>(taken++)),
                                            keys_only ? value_of_packet(record.key) : value_of_packet(record.value));
                    }
                    result.set_property("length", JsValue::make_number(taken));
                }
                answer(request, result);
                settle(tx);
            }, request);
            return request;
        };

        js_define_method(proto, "getAll", 2, [bulk](Args args) { return bulk(args, false); });
        js_define_method(proto, "getAllKeys", 2, [bulk](Args args) { return bulk(args, true); });

        /// `openCursor` and `openKeyCursor`: a request that answers with the
        /// first record in the query (or `null`), and then again on every
        /// `continue` — the same request, answered again, which is what a cursor
        /// is in the standard.
        auto open_cursor = [protos](Args args, bool keys_only) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<StoreState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            bool has_range = false;
            RangeState range;
            cursor_query(args, has_range, range);
            auto cursor = std::make_shared<CursorState>();
            cursor->tx = tx;
            cursor->store = state->name;
            cursor->keys_only = keys_only;
            cursor->source = self;
            cursor->has_range = has_range;
            cursor->range = range;
            if (args.size() > 1 && !absent(args[1])) cursor->direction = direction_argument(args[1]);
            JsValue object = make_cursor_object(tx, cursor, *protos);
            cursor->object = object;
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            cursor->request = request;
            queue_or_hold(tx, [cursor, request]() {
                if (cursor->tx->finished) return;
                cursor->tx->active_task = EventLoop::default_loop().current_task();
                step_cursor(cursor, request, 1);
            }, request);
            return request;
        };

        js_define_method(proto, "openCursor", 2, [open_cursor](Args args) { return open_cursor(args, false); });
        js_define_method(proto, "openKeyCursor", 2, [open_cursor](Args args) { return open_cursor(args, true); });
    }

    // ------------------------------------------------------- IDBIndex

    if (index_proto.object_val) {
        JsObject* proto = index_proto.object_val.get();
        /// The index as the store keeps it, copied out — the store's vector may
        /// be changed by another task, and a pointer into it would not be one.
        auto definition = [](const std::shared_ptr<IndexState>& state, IndexData& out) -> bool {
            if (!state || !state->tx) return false;
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->tx->db->key);
            if (found == registry().end()) return false;
            StoreData* store = find_store(found->second, state->store);
            if (!store) return false;
            for (const IndexData& index : store->indexes) {
                if (index.name == state->name) { out = index; return true; }
            }
            return false;
        };
        js_define_getter(proto, "name", [](Args) {
            auto state = idb_state_of<IndexState>(JsValue::current_this());
            return JsValue::make_string(state ? state->name : std::string());
        });
        js_define_getter(proto, "objectStore", [protos](Args) {
            auto state = idb_state_of<IndexState>(JsValue::current_this());
            if (!state || !state->tx) return JsValue::make_undefined();
            if (state->store_object.type == JsType::Object) return state->store_object;
            return make_store_object(state->tx, state->store, *protos);
        });
        js_define_getter(proto, "keyPath", [definition](Args) {
            auto state = idb_state_of<IndexState>(JsValue::current_this());
            IndexData index;
            if (!definition(state, index) || !index.has_key_path) return JsValue::make_null();
            return JsValue::make_string(index.key_path);
        });
        js_define_getter(proto, "unique", [definition](Args) {
            auto state = idb_state_of<IndexState>(JsValue::current_this());
            IndexData index;
            return JsValue::make_boolean(definition(state, index) && index.unique);
        });
        js_define_getter(proto, "multiEntry", [definition](Args) {
            auto state = idb_state_of<IndexState>(JsValue::current_this());
            IndexData index;
            return JsValue::make_boolean(definition(state, index) && index.multi_entry);
        });

        /// One walk of the store through this index, in index-key order. `what`
        /// is 0 `get`, 1 `getKey`, 2 `count`, 3 `getAll`, 4 `getAllKeys`.
        auto ask = [protos](Args args, int what) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<IndexState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            const std::shared_ptr<RangeState> found_range =
                args.empty() ? nullptr : idb_state_of<RangeState>(args[0]);
            const bool has_key = !found_range && !args.empty() && !absent(args[0]);
            if (!found_range && has_key && !is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
            // `get` and `getKey` ask for one record, so they need a query; a
            // `count` with none counts everything, as `getAll` with none lists it.
            if (what <= 1 && !found_range && !has_key) {
                refuse_now("DataError", "The parameter is not a valid key.");
            }
            JsStructuredClone key_clone;
            if (has_key) clone_of(args[0], key_clone);
            double limit = -1;
            if (what >= 3 && args.size() > 1 && args[1].type != JsType::Undefined) {
                limit = js_to_number(args[1]);
                if (!(limit > 0)) {
                    refuse_now("TypeError", "Failed to execute 'getAll': The count argument must be a positive integer.");
                }
            }
            const bool ranged = found_range != nullptr;
            const RangeState range = found_range ? *found_range : RangeState{};
            const std::string store_name = state->store, index_name = state->name;
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, store_name, index_name, key_clone, has_key, ranged, range, limit,
                               what]() mutable {
                if (tx->finished) return;
                tx->active_task = EventLoop::default_loop().current_task();
                JsValue wanted = has_key ? value_of_packet(key_clone) : JsValue::make_undefined();
                auto accepts = [&](const JsValue& candidate) {
                    if (ranged) return in_range(candidate, range);
                    return !has_key || compare_keys(candidate, wanted) == 0;
                };
                struct Hit {
                    JsValue key;
                    JsValue primary;
                    JsValue value;
                };
                std::vector<Hit> hits;
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    StoreData* store = found == registry().end() ? nullptr : find_store(found->second, store_name);
                    const IndexData* index = nullptr;
                    if (store) {
                        for (const IndexData& candidate : store->indexes) {
                            if (candidate.name == index_name) index = &candidate;
                        }
                    }
                    if (!store || !index) {
                        refuse(request, "InvalidStateError", "The index is not in the transaction's scope.");
                        settle(tx);
                        return;
                    }
                    // The records are kept in primary-key order, so a stable sort
                    // on the index's key leaves equal keys in that order, which is
                    // the order the standard asks a cursor for.
                    for (const StoredRecord& record : store->records) {
                        std::vector<JsValue> keys;
                        index_keys_of(*index, value_of_packet(record.value), keys);
                        for (const JsValue& key : keys) {
                            if (!accepts(key)) continue;
                            hits.push_back(Hit{key, value_of_packet(record.key), value_of_packet(record.value)});
                        }
                    }
                    std::stable_sort(hits.begin(), hits.end(),
                                     [](const Hit& left, const Hit& right) { return compare_keys(left.key, right.key) < 0; });
                }
                if (what == 2) {
                    answer(request, JsValue::make_number(static_cast<double>(hits.size())));
                    settle(tx);
                    return;
                }
                if (what == 0 || what == 1) {
                    if (hits.empty()) {
                        answer(request, JsValue::make_undefined());
                    } else {
                        answer(request, what == 0 ? hits.front().value : hits.front().primary);
                    }
                    settle(tx);
                    return;
                }
                JsValue result = JsValue::make_array();
                double taken = 0;
                for (const Hit& hit : hits) {
                    if (limit >= 0 && taken >= limit) break;
                    result.set_property(std::to_string(static_cast<int64_t>(taken++)),
                                        what == 3 ? hit.value : hit.primary);
                }
                result.set_property("length", JsValue::make_number(taken));
                answer(request, result);
                settle(tx);
            }, request);
            return request;
        };

        js_define_method(proto, "get", 1, [ask](Args args) { return ask(args, 0); });
        js_define_method(proto, "getKey", 1, [ask](Args args) { return ask(args, 1); });
        js_define_method(proto, "count", 1, [ask](Args args) { return ask(args, 2); });
        js_define_method(proto, "getAll", 2, [ask](Args args) { return ask(args, 3); });
        js_define_method(proto, "getAllKeys", 2, [ask](Args args) { return ask(args, 4); });

        /// The same two over this index: a cursor ordered by the index's key,
        /// answering the record behind each one.
        auto open_cursor = [protos](Args args, bool keys_only) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<IndexState>(self);
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            auto tx = state->tx;
            if (!may_be_used(tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            bool has_range = false;
            RangeState range;
            cursor_query(args, has_range, range);
            auto cursor = std::make_shared<CursorState>();
            cursor->tx = tx;
            cursor->store = state->store;
            cursor->index = state->name;
            cursor->keys_only = keys_only;
            cursor->source = self;
            cursor->has_range = has_range;
            cursor->range = range;
            if (args.size() > 1 && !absent(args[1])) cursor->direction = direction_argument(args[1]);
            JsValue object = make_cursor_object(tx, cursor, *protos);
            cursor->object = object;
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", self);
            request.set_property("transaction", tx->object);
            cursor->request = request;
            queue_or_hold(tx, [cursor, request]() {
                if (cursor->tx->finished) return;
                cursor->tx->active_task = EventLoop::default_loop().current_task();
                step_cursor(cursor, request, 1);
            }, request);
            return request;
        };

        js_define_method(proto, "openCursor", 2, [open_cursor](Args args) { return open_cursor(args, false); });
        js_define_method(proto, "openKeyCursor", 2, [open_cursor](Args args) { return open_cursor(args, true); });
    }

    // -------------------------------------------------------- IDBCursor

    if (cursor_proto.object_val) {
        JsObject* proto = cursor_proto.object_val.get();
        auto cursor_of = [](Args) -> std::shared_ptr<CursorState> {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            if (!state || !state->tx) refuse_now("TransactionInactiveError", "The transaction is not active.");
            return state;
        };
        js_define_getter(proto, "source", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            return state ? state->source : JsValue::make_undefined();
        });
        js_define_getter(proto, "direction", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            return JsValue::make_string(state ? state->direction : std::string("next"));
        });
        js_define_getter(proto, "key", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            return state && state->positioned ? state->key : JsValue::make_undefined();
        });
        js_define_getter(proto, "primaryKey", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            return state && state->positioned ? state->primary_key : JsValue::make_undefined();
        });
        js_define_getter(proto, "request", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            return state ? state->request : JsValue::make_undefined();
        });

        /// `continue`, `advance` and `continuePrimaryKey` move the cursor: the
        /// same request answers again from a task of the transaction.
        auto move = [cursor_of](Args args, int what) -> JsValue {
            auto cursor = cursor_of(args);
            if (!may_be_used(cursor->tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            if (!cursor->positioned || cursor->exhausted) {
                refuse_now("InvalidStateError", "The cursor is not positioned on a record.");
            }
            int steps = 1;
            if (what == 1) {
                if (args.empty() || absent(args[0])) {
                    refuse_now("TypeError", "Failed to execute 'advance' on 'IDBCursor': 1 argument required, but only 0 present.");
                }
                steps = static_cast<int>(js_to_number(args[0]));
                if (steps <= 0) {
                    refuse_now("TypeError", "Failed to execute 'advance' on 'IDBCursor': The count argument must be greater than 0.");
                }
            } else if (what == 0 && args.size() > 0 && !absent(args[0])) {
                if (!is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
                const int by_key = compare_keys(args[0], cursor->key);
                const bool past = forward_direction(cursor->direction) ? by_key > 0 : by_key < 0;
                if (!past) {
                    refuse_now("DataError", "Failed to execute 'continue' on 'IDBCursor': The parameter is not greater than the cursor's key.");
                }
                cursor->key = args[0];
                cursor->key_only = true;
            } else if (what == 2) {
                if (args.size() < 2 || !is_key(args[0]) || !is_key(args[1])) {
                    refuse_now("DataError", "The parameter is not a valid key.");
                }
                const int by_key = compare_keys(args[0], cursor->key);
                const bool past = forward_direction(cursor->direction)
                                      ? by_key > 0 || (by_key == 0 && compare_keys(args[1], cursor->primary_key) > 0)
                                      : by_key < 0 || (by_key == 0 && compare_keys(args[1], cursor->primary_key) < 0);
                if (!past) {
                    refuse_now("DataError", "Failed to execute 'continuePrimaryKey' on 'IDBCursor': The parameters do not come after the cursor.");
                }
                cursor->key = args[0];
                cursor->primary_key = args[1];
                cursor->key_only = false;
            }
            cursor->exhausted = false;
            queue_or_hold(cursor->tx, [cursor, steps]() {
                if (cursor->tx->finished) return;
                cursor->tx->active_task = EventLoop::default_loop().current_task();
                step_cursor(cursor, cursor->request, steps);
            }, cursor->object);
            return JsValue::make_undefined();
        };

        js_define_method(proto, "continue", 1, [move](Args args) { return move(args, 0); });
        js_define_method(proto, "advance", 1, [move](Args args) { return move(args, 1); });
        js_define_method(proto, "continuePrimaryKey", 2, [move](Args args) { return move(args, 2); });

        /// `update` writes a value over the record the cursor is on, and
        /// `delete` removes it — both as requests of their own, in the
        /// cursor's transaction, keeping the cursor where it is.
        auto touch = [protos, cursor_of](Args args, bool removing) -> JsValue {
            auto cursor = cursor_of(args);
            if (!may_be_used(cursor->tx)) {
                refuse_now("TransactionInactiveError", "The transaction is not active: this is not the task that made it.");
            }
            if (!cursor->positioned || cursor->exhausted) {
                refuse_now("InvalidStateError", "The cursor is not positioned on a record.");
            }
            refuse_readonly(cursor->tx, removing ? "delete" : "update", "IDBCursor");
            if (cursor->keys_only) {
                refuse_now("InvalidStateError",
                           "The cursor is a key cursor: it has no value to update or delete.");
            }
            if (!removing && args.empty()) {
                refuse_now("TypeError", "Failed to execute 'update' on 'IDBCursor': 1 argument required, but only 0 present.");
            }
            JsStructuredClone value_clone;
            if (!removing && !clone_of(args[0], value_clone)) {
                refuse_now("DataError", "The value could not be cloned.");
            }
            auto tx = cursor->tx;
            const std::string store_name = cursor->store;
            // A value whose in-line key is not the cursor's key is refused where
            // it is asked and not on a task: the standard checks the key path of
            // a cursor's `update` before it makes a request of it.
            if (!removing) {
                std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                auto found = registry().find(tx->db->key);
                StoreData* store = found == registry().end() ? nullptr : find_store(found->second, store_name);
                if (store && store->has_key_path) {
                    const JsValue named = value_at_path(value_of_packet(value_clone), store->key_path);
                    if (!is_key(named) || compare_keys(named, cursor->primary_key) != 0) {
                        refuse_now("DataError",
                                   "The object store uses in-line keys and the key path of the value is not the cursor's key.");
                    }
                }
            }
            JsStructuredClone key_clone;
            clone_of(cursor->primary_key, key_clone);
            snapshot_store(tx, store_name);
            JsValue request = make_request(tx, protos->request);
            request.set_property("source", cursor->object);
            request.set_property("transaction", tx->object);
            queue_or_hold(tx, [request, tx, store_name, key_clone, value_clone, removing]() mutable {
                if (tx->finished) return;
                tx->active_task = EventLoop::default_loop().current_task();
                const JsValue key = value_of_packet(key_clone);
                JsValue answering = JsValue::make_undefined();
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    auto found = registry().find(tx->db->key);
                    StoreData* store = found == registry().end() ? nullptr : find_store(found->second, store_name);
                    if (!store) {
                        refuse(request, "InvalidStateError", "The object store is not in the transaction's scope.");
                        settle(tx);
                        return;
                    }
                    auto at = std::find_if(store->records.begin(), store->records.end(), [&](const StoredRecord& record) {
                        return compare_keys(value_of_packet(record.key), key) == 0;
                    });
                    if (at == store->records.end()) {
                        // The record went out from under the cursor: the standard
                        // refuses the request rather than writing nothing.
                        refuse(request, "InvalidStateError", "The cursor's record is no longer in the store.");
                        settle(tx);
                        return;
                    }
                    std::vector<StoredRecord> before_records;
                    const bool watching_quota = !removing && origin_limit_bytes() != 0;
                    if (watching_quota) before_records = store->records;
                    if (removing) {
                        store->records.erase(at);
                    } else {
                        at->value = value_clone;
                        answering = key;
                    }
                    if (watching_quota && origin_cost_locked(tx->db->origin) > origin_limit_bytes()) {
                        store->records = before_records;
                        refuse(request, "QuotaExceededError",
                               "The quota for this origin in IndexedDB has been exceeded.");
                        settle(tx);
                        return;
                    }
                }
                answer(request, answering);
                settle(tx);
            }, request);
            return request;
        };

        js_define_method(proto, "update", 1, [touch](Args args) { return touch(args, false); });
        js_define_method(proto, "delete", 0, [touch](Args args) { return touch(args, true); });
    }

    if (cursor_with_value_proto.object_val) {
        JsObject* proto = cursor_with_value_proto.object_val.get();
        js_define_getter(proto, "value", [](Args) {
            auto state = idb_state_of<CursorState>(JsValue::current_this());
            if (!state || !state->positioned) return JsValue::make_undefined();
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->tx->db->key);
            StoreData* store = found == registry().end() ? nullptr : find_store(found->second, state->store);
            if (!store) return JsValue::make_undefined();
            for (const StoredRecord& record : store->records) {
                if (compare_keys(value_of_packet(record.key), state->primary_key) == 0) {
                    return value_of_packet(record.value);
                }
            }
            return JsValue::make_undefined();
        });
    }

    // -------------------------------------------------- IDBTransaction

    if (transaction_proto.object_val) {
        JsObject* proto = transaction_proto.object_val.get();
        js_define_getter(proto, "db", [](Args) {
            auto state = idb_state_of<TransactionState>(JsValue::current_this());
            return state && state->db ? state->db->object : JsValue::make_undefined();
        });
        js_define_getter(proto, "mode", [](Args) {
            auto state = idb_state_of<TransactionState>(JsValue::current_this());
            return JsValue::make_string(state ? state->mode : "readonly");
        });
        js_define_getter(proto, "objectStoreNames", [](Args) {
            auto state = idb_state_of<TransactionState>(JsValue::current_this());
            return strings_array(state ? state->stores : std::vector<std::string>{});
        });
        js_define_method(proto, "objectStore", 1, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<TransactionState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            const std::string name = args.empty() ? std::string() : js_to_string(args[0]);
            if (std::find(state->stores.begin(), state->stores.end(), name) == state->stores.end()) {
                refuse_now("NotFoundError", "The specified object store was not found.");
            }
            return make_store_object(state, name, *protos);
        });
        js_define_method(proto, "abort", 0, [](Args) -> JsValue {
            auto state = idb_state_of<TransactionState>(JsValue::current_this());
            abort_transaction(state, "AbortError", "The transaction was aborted.");
            return JsValue::make_undefined();
        });
        js_define_getter(proto, "error", [](Args) {
            // From the state, not from a property of this object: a getter on
            // the prototype makes an ordinary assignment to `error` do nothing
            // (finding 1588), and an abort sets it from C++.
            auto state = idb_state_of<TransactionState>(JsValue::current_this());
            return state ? state->error : JsValue::make_undefined();
        });
    }

    // ----------------------------------------------------- IDBDatabase

    if (database_proto.object_val) {
        JsObject* proto = database_proto.object_val.get();
        js_define_getter(proto, "name", [](Args) {
            auto state = idb_state_of<DatabaseState>(JsValue::current_this());
            return JsValue::make_string(state ? state->name : std::string());
        });
        js_define_getter(proto, "version", [](Args) {
            auto state = idb_state_of<DatabaseState>(JsValue::current_this());
            if (!state) return JsValue::make_number(0);
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->key);
            return JsValue::make_number(found == registry().end() ? 0 : static_cast<double>(found->second.version));
        });
        js_define_getter(proto, "objectStoreNames", [](Args) {
            auto state = idb_state_of<DatabaseState>(JsValue::current_this());
            if (!state) return strings_array({});
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->key);
            std::vector<std::string> names;
            if (found != registry().end()) {
                for (const StoreData& store : found->second.stores) names.push_back(store.name);
            }
            return strings_array(names);
        });
        js_define_method(proto, "createObjectStore", 1, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<DatabaseState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            if (state->closed) refuse_now("InvalidStateError", "The database connection is closed.");
            if (!state->version_change) {
                refuse_now("InvalidStateError", "The database is not running a version change transaction.");
            }
            const std::string name = args.empty() ? std::string() : js_to_string(args[0]);
            StoreData store;
            store.name = name;
            if (args.size() > 1 && args[1].type == JsType::Object) {
                JsValue options = args[1];
                JsValue key_path = options.get_property("keyPath");
                if (key_path.type == JsType::String) {
                    store.has_key_path = true;
                    store.key_path = js_to_string(key_path);
                    if (store.key_path.empty()) store.has_key_path = false;
                } else if (key_path.is_array()) {
                    refuse_now("NotSupportedError", "A sequence key path is not implemented.");
                }
                JsValue auto_increment = options.get_property("autoIncrement");
                store.auto_increment = auto_increment.type == JsType::Boolean && auto_increment.bool_val;
            }
            {
                std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                auto found = registry().find(state->key);
                if (found == registry().end()) refuse_now("InvalidStateError", "The database is not open.");
                if (find_store(found->second, name)) {
                    refuse_now("ConstraintError", "An object store with the specified name already exists.");
                }
                found->second.stores.push_back(store);
            }
            return make_store_object(state->upgrade_tx, name, *protos);
        });
        js_define_method(proto, "deleteObjectStore", 1, [](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<DatabaseState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            if (state->closed) refuse_now("InvalidStateError", "The database connection is closed.");
            if (!state->version_change) {
                refuse_now("InvalidStateError", "The database is not running a version change transaction.");
            }
            const std::string name = args.empty() ? std::string() : js_to_string(args[0]);
            std::lock_guard<std::recursive_mutex> guard(registry_mutex());
            auto found = registry().find(state->key);
            if (found == registry().end()) refuse_now("InvalidStateError", "The database is not open.");
            auto& stores = found->second.stores;
            stores.erase(std::remove_if(stores.begin(), stores.end(),
                                        [&](const StoreData& store) { return store.name == name; }),
                         stores.end());
            return JsValue::make_undefined();
        });
        js_define_method(proto, "transaction", 1, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<DatabaseState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            if (state->closed) {
                refuse_now("InvalidStateError", "Failed to execute 'transaction' on 'IDBDatabase': The database connection is closed.");
            }
            std::vector<std::string> names;
            if (args.empty()) {
                refuse_now("TypeError", "Failed to execute 'transaction' on 'IDBDatabase': 1 argument required, but only 0 present.");
            }
            if (args[0].is_array()) {
                for (const JsValue& element : args[0].array_elements()) names.push_back(js_to_string(element));
            } else if (args[0].type != JsType::Undefined) {
                names.push_back(js_to_string(args[0]));
            }
            std::string mode = "readonly";
            if (args.size() > 1 && args[1].type != JsType::Undefined) {
                mode = js_to_string(args[1]);
                if (mode != "readonly" && mode != "readwrite") {
                    refuse_now("TypeError", "Failed to execute 'transaction' on 'IDBDatabase': The provided value '" +
                                                mode + "' is not a valid enum value of type IDBTransactionMode.");
                }
            }
            {
                std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                auto found = registry().find(state->key);
                if (found == registry().end()) refuse_now("InvalidStateError", "The database is not open.");
                for (const std::string& name : names) {
                    if (!find_store(found->second, name)) {
                        refuse_now("NotFoundError", "One of the specified object stores was not found.");
                    }
                }
            }
            return make_transaction(state, names, mode, *protos);
        });
        /// `close()`: this connection is done. Its own transactions finish —
        /// the standard closes the connection, not their work — and a version
        /// change that was waiting for it may go ahead.
        js_define_method(proto, "close", 0, [](Args) -> JsValue {
            auto state = idb_state_of<DatabaseState>(JsValue::current_this());
            if (!state) refuse_now("TypeError", "Illegal invocation");
            if (state->closed) return JsValue::make_undefined();
            state->closed = true;
            state->waiting_on_me = JsValue::make_undefined();
            release_pending_change(state->key);
            return JsValue::make_undefined();
        });
    }

    // ------------------------------------------------------ IDBKeyRange

    JsValue range_proto = JsValue::make_object();
    set_tag(range_proto, "IDBKeyRange");
    protos->range = range_proto.object_val.get();
    protos->index = index_proto.object_val.get();
    protos->cursor = cursor_proto.object_val.get();
    protos->cursor_with_value = cursor_with_value_proto.object_val.get();

    auto key_argument = [](Args args, const char* method, const char* iface) -> JsValue {
        if (args.empty() || args[0].type == JsType::Undefined) {
            refuse_now("TypeError", std::string("Failed to execute '") + method + "' on '" + iface +
                                        "': 1 argument required, but only 0 present.");
        }
        if (!is_key(args[0])) refuse_now("DataError", "The parameter is not a valid key.");
        return args[0];
    };
    auto make_range = [protos](RangeState state) -> JsValue {
        return make_instance(protos->range, std::make_shared<RangeState>(std::move(state)));
    };
    auto open_flag = [](Args args, size_t index) {
        return args.size() > index && args[index].type != JsType::Undefined && args[index].is_truthy();
    };

    if (range_proto.object_val) {
        JsObject* proto = range_proto.object_val.get();
        js_define_getter(proto, "lower", [](Args) {
            auto state = idb_state_of<RangeState>(JsValue::current_this());
            if (!state || !state->has_lower) return JsValue::make_undefined();
            return value_of_packet(state->lower);
        });
        js_define_getter(proto, "upper", [](Args) {
            auto state = idb_state_of<RangeState>(JsValue::current_this());
            if (!state || !state->has_upper) return JsValue::make_undefined();
            return value_of_packet(state->upper);
        });
        js_define_getter(proto, "lowerOpen", [](Args) {
            auto state = idb_state_of<RangeState>(JsValue::current_this());
            return JsValue::make_boolean(state && state->lower_open);
        });
        js_define_getter(proto, "upperOpen", [](Args) {
            auto state = idb_state_of<RangeState>(JsValue::current_this());
            return JsValue::make_boolean(state && state->upper_open);
        });
        js_define_method(proto, "contains", 1, [key_argument](Args args) -> JsValue {
            auto state = idb_state_of<RangeState>(JsValue::current_this());
            if (!state) refuse_now("TypeError", "Illegal invocation");
            const JsValue key = key_argument(args, "contains", "IDBKeyRange");
            return JsValue::make_boolean(in_range(key, *state));
        });
    }

    JsValue range_ctor = make_illegal_constructor("IDBKeyRange", range_proto.object_val.get());
    {
        js_define_method(range_ctor, "only", 1, [key_argument, make_range](Args args) -> JsValue {
            const JsValue key = key_argument(args, "only", "IDBKeyRange");
            RangeState state;
            state.has_lower = state.has_upper = true;
            clone_of(key, state.lower);
            state.upper = state.lower;
            return make_range(std::move(state));
        });
        js_define_method(range_ctor, "lowerBound", 2, [key_argument, make_range, open_flag](Args args) -> JsValue {
            const JsValue key = key_argument(args, "lowerBound", "IDBKeyRange");
            RangeState state;
            state.has_lower = true;
            state.lower_open = open_flag(args, 1);
            clone_of(key, state.lower);
            return make_range(std::move(state));
        });
        js_define_method(range_ctor, "upperBound", 2, [key_argument, make_range, open_flag](Args args) -> JsValue {
            const JsValue key = key_argument(args, "upperBound", "IDBKeyRange");
            RangeState state;
            state.has_upper = true;
            state.upper_open = open_flag(args, 1);
            clone_of(key, state.upper);
            return make_range(std::move(state));
        });
        js_define_method(range_ctor, "bound", 4, [key_argument, make_range, open_flag](Args args) -> JsValue {
            const JsValue lower = key_argument(args, "bound", "IDBKeyRange");
            if (args.size() < 2 || args[1].type == JsType::Undefined) {
                refuse_now("TypeError", "Failed to execute 'bound' on 'IDBKeyRange': 2 arguments required, but only 1 present.");
            }
            if (!is_key(args[1])) refuse_now("DataError", "The parameter is not a valid key.");
            const JsValue upper = args[1];
            const int order = compare_keys(lower, upper);
            RangeState state;
            state.has_lower = state.has_upper = true;
            state.lower_open = open_flag(args, 2);
            state.upper_open = open_flag(args, 3);
            if (order > 0 || (order == 0 && (state.lower_open || state.upper_open))) {
                refuse_now("DataError", "The lower key is greater than the upper key.");
            }
            clone_of(lower, state.lower);
            clone_of(upper, state.upper);
            return make_range(std::move(state));
        });
    }

    // ------------------------------------------------------- IDBFactory

    auto factory_state = std::make_shared<FactoryState>();
    factory_state->origin = origin_key;
    JsValue factory = make_instance(factory_proto.object_val.get(), factory_state);
    if (factory_proto.object_val) {
        JsObject* proto = factory_proto.object_val.get();
        js_define_method(proto, "open", 2, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<FactoryState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            const std::string name = name_argument(args, "open");
            bool asked = args.size() > 1 && args[1].type != JsType::Undefined;
            double version_argument = 0;
            if (asked) {
                version_argument = js_to_number(args[1]);
                if (!(version_argument > 0) || version_argument != std::floor(version_argument)) {
                    refuse_now("TypeError", "Failed to execute 'open' on 'IDBFactory': The version provided must be a positive integer.");
                }
            }
            JsValue request = make_request(nullptr, protos->open_request);
            queue_task([request, protos, origin = state->origin, name, asked,
                        version_argument]() mutable {
                // The origin's file is read before its database is looked for,
                // so a page that opens a database it made last time gets it back
                // at the version it left, with no `upgradeneeded` to run.
                load_origin_databases(origin);
                const std::string key = database_key(origin, name);
                // Everything the open does once it may: by value, because it
                // may run later, from a `close()` of another connection.
                auto finish = [request, protos, origin, name, asked, version_argument, key]() mutable {
                    Realm& realm = current_realm();
                    JsValue database_object;
                    int64_t old_version = 0;
                    int64_t new_version = 0;
                    bool upgrade = false;
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    DatabaseData& data = registry()[key];
                    data.name = name;
                    const int64_t target = asked ? static_cast<int64_t>(version_argument)
                                                 : (data.version == 0 ? 1 : data.version);
                    if (target < data.version) {
                        JsValue error = make_dom_exception(realm, "VersionError",
                                                           "The requested version (" + std::to_string(target) +
                                                               ") is less than the existing version (" +
                                                               std::to_string(data.version) + ").");
                        request.set_property("error", error);
                        request.set_property("readyState", JsValue::make_string("done"));
                        call_handler(request, "error", make_event(realm, "Event", "error", false, false));
                        return;
                    }
                    old_version = data.version;
                    upgrade = target > data.version;
                    data.version = target;
                    new_version = target;

                    auto database_state = std::make_shared<DatabaseState>();
                    database_state->key = key;
                    database_state->origin = origin;
                    database_state->name = name;
                    database_state->version_change = upgrade;
                    database_state->realm_id = realm.id;
                    database_object = make_instance(protos->database, database_state);
                    database_state->object = database_object;
                    request.set_property("result", database_object);

                    std::vector<std::string> store_names;
                    for (const StoreData& store : data.stores) store_names.push_back(store.name);
                    JsValue transaction = make_transaction(database_state, store_names,
                                                           upgrade ? "versionchange" : "readonly", *protos, true);
                    auto transaction_state = idb_state_of<TransactionState>(transaction);
                    request.set_property("transaction", transaction);
                    database_state->upgrade_tx = idb_state_of<TransactionState>(transaction);

                    if (upgrade) {
                        // The event an upgrade fires is `IDBVersionChangeEvent`,
                        // whose two fields are its whole reason for existing.
                        // The engine's event interfaces are registered by name in
                        // the DOM bindings, and this one is not among them yet,
                        // so the event is made as `Event` and carries the two
                        // fields as its own properties: `e.oldVersion` and
                        // `e.newVersion` answer, `instanceof
                        // IDBVersionChangeEvent` does not. Registering the
                        // interface is a step for the phase that needs it.
                        JsValue event = make_event(realm, "Event", "upgradeneeded", false, false);
                        event.set_property("oldVersion", JsValue::make_number(static_cast<double>(old_version)));
                        event.set_property("newVersion", JsValue::make_number(static_cast<double>(new_version)));
                        call_handler(request, "upgradeneeded", event);
                        database_state->version_change = false;
                    }
                    request.set_property("transaction", JsValue::make_undefined());
                    register_connection(database_state);
                }
                answer(request, database_object);
                };
                // A version that is higher than the one on disk is a version
                // change, and a connection that still has the database open
                // holds it: `versionchange` on each of them, `blocked` on this
                // request, and the upgrade when the last of them has gone.
                int64_t target = 0;
                int64_t current = 0;
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    DatabaseData& data = registry()[key];
                    if (data.name.empty()) data.name = name;
                    current = data.version;
                    target = asked ? static_cast<int64_t>(version_argument)
                                   : (data.version == 0 ? 1 : data.version);
                }
                if (target > current) {
                    when_connections_close(key, request, JsValue::make_number(static_cast<double>(target)), finish);
                } else {
                    finish();
                }
            }, request);
            return request;
        });

        js_define_method(proto, "cmp", 2, [](Args args) -> JsValue {
            if (args.size() < 2) {
                refuse_now("TypeError", "Failed to execute 'cmp' on 'IDBFactory': 2 arguments required, but only " +
                                            std::to_string(args.size()) + " present.");
            }
            if (!is_key(args[0]) || !is_key(args[1])) refuse_now("DataError", "The parameter is not a valid key.");
            return JsValue::make_number(static_cast<double>(compare_keys(args[0], args[1])));
        });

        js_define_method(proto, "deleteDatabase", 1, [protos](Args args) -> JsValue {
            const JsValue self = JsValue::current_this();
            auto state = idb_state_of<FactoryState>(self);
            if (!state) refuse_now("TypeError", "Illegal invocation");
            const std::string name = name_argument(args, "deleteDatabase");
            JsValue request = make_request(nullptr, protos->open_request);
            queue_task([request, origin = state->origin, name]() {
                load_origin_databases(origin);
                const std::string key = database_key(origin, name);
                auto erase_now = [request, origin, key]() {
                    {
                        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                        registry().erase(key);
                    }
                    persist_origin_databases(origin);
                    answer(request, JsValue::make_undefined());
                };
                // A connection that has the database open holds the delete, as
                // it holds an upgrade: `versionchange` with no new version,
                // `blocked` on this request, and the delete when it has gone.
                bool held = false;
                {
                    std::lock_guard<std::recursive_mutex> guard(registry_mutex());
                    held = !live_connections(key).empty();
                }
                if (held) {
                    when_connections_close(key, request, JsValue::make_null(), erase_now);
                } else {
                    erase_now();
                }
            }, request);
            return request;
        });
    }

    globals.factory = factory;
    globals.factory_ctor = make_illegal_constructor("IDBFactory", factory_proto.object_val.get());
    globals.database_ctor = make_illegal_constructor("IDBDatabase", database_proto.object_val.get());
    globals.transaction_ctor = make_illegal_constructor("IDBTransaction", transaction_proto.object_val.get());
    globals.store_ctor = make_illegal_constructor("IDBObjectStore", store_proto.object_val.get());
    globals.request_ctor = make_illegal_constructor("IDBRequest", request_proto.object_val.get());
    globals.open_request_ctor = make_illegal_constructor("IDBOpenDBRequest", open_request_proto.object_val.get());
    globals.index_ctor = make_illegal_constructor("IDBIndex", index_proto.object_val.get());
    if (cursor_with_value_proto.object_val) cursor_with_value_proto.object_val->prototype = cursor_proto.object_val.get();
    globals.cursor_ctor = make_illegal_constructor("IDBCursor", cursor_proto.object_val.get());
    globals.cursor_with_value_ctor =
        make_illegal_constructor("IDBCursorWithValue", cursor_with_value_proto.object_val.get());
    globals.key_range_ctor = range_ctor;
    globals.version_change_event_ctor =
        make_illegal_constructor("IDBVersionChangeEvent", version_change_event_proto.object_val.get());
    return globals;
}

// ---------------------------------------------------------------- the disk
//
// What the engine itself asks of the disk (a page cannot reach these): the
// browser a person uses keeps its databases between sessions, and every other
// mode is one run of one page and starts empty.

void enable_indexeddb_persistence(const std::string& dir) {
    persist_dir() = dir;
    origins_loaded().clear();
}

void restart_indexeddb_storage() {
    {
        std::lock_guard<std::recursive_mutex> guard(registry_mutex());
        registry().clear();
    }
    origins_loaded().clear();
}

void set_indexeddb_origin_limit(uint64_t bytes) {
    origin_limit_bytes() = bytes;
}

uint64_t indexeddb_origin_limit() {
    return origin_limit_bytes();
}

}  // namespace litebird
