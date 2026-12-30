#pragma once

// WebAssembly: the core. A module is decoded, validated and turned into a
// compact internal code in one pass (WasmModule.cpp); an instance of it runs
// on an interpreter with a stack of its own (WasmInstance.cpp). What a script
// sees of either is src/js/BuiltinsWebAssembly.cpp.
//
// The core is WebAssembly 2.0 without its vector instructions, with extended
// constant expressions, tail calls and multiple memories. A module that uses
// anything else does not compile.
//
// Who owns what. Functions, tables, memories and globals point at each other
// with plain pointers, in cycles (an instance's table holds the instance's
// own functions), and a script's objects are part of the same cycles (an
// import is a closure over the exports). So nothing here is counted: each of
// the four names the heap cell that owns it (`owner`), and whoever holds a
// pointer to one reports that cell to the collector while it is traced
// (`trace`). A pointer on the interpreter's stack is no such holder; see
// `Activation`.

#include "litebird/js/Heap.hpp"
#include "litebird/js/JsValue.hpp"

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace litebird::wasm {

inline constexpr uint32_t kPageSize = 65536;
/// The most pages a memory type may name (4 GiB).
inline constexpr uint32_t kMaxPages = 65536;
/// The most pages a memory here is given (1 GiB): `memory.grow` past it
/// answers -1, as the standard lets it, and creating one is a RangeError.
/// The bytes are a vector, zeroed when they are made, so a page of memory
/// asked for is a page of memory taken.
inline constexpr uint32_t kEngineMaxPages = 16384;
/// The JavaScript interface's limit on a table's length.
inline constexpr uint32_t kMaxTableSize = 10000000;

enum class ValType : uint8_t {
    Unknown = 0,  // the validator's "any type", in code that cannot be reached
    ExternRef = 0x6F,
    FuncRef = 0x70,
    F64 = 0x7C,
    F32 = 0x7D,
    I64 = 0x7E,
    I32 = 0x7F,
};
inline bool is_ref(ValType type) { return type == ValType::FuncRef || type == ValType::ExternRef; }
const char* type_name(ValType type);

struct FuncType {
    std::vector<ValType> params;
    std::vector<ValType> results;
    bool operator==(const FuncType&) const = default;
};

struct Limits {
    uint32_t min{0};
    bool has_max{false};
    uint32_t max{0};
};

struct TableType {
    ValType element{ValType::FuncRef};
    Limits limits;
};

struct GlobalType {
    ValType type{ValType::I32};
    bool is_mutable{false};
};

enum class ExternKind : uint8_t { Func = 0, Table = 1, Memory = 2, Global = 3 };

struct Import {
    std::string module;
    std::string name;
    ExternKind kind{ExternKind::Func};
    uint32_t type_index{0};
    TableType table;
    Limits memory;
    GlobalType global;
};

struct Export {
    std::string name;
    ExternKind kind{ExternKind::Func};
    uint32_t index{0};
};

/// A constant expression: a few instructions on a stack of its own.
struct ConstIns {
    enum Kind : uint8_t { Const, GlobalGet, RefFunc, I32Add, I32Sub, I32Mul, I64Add, I64Sub, I64Mul };
    Kind kind{Const};
    uint64_t value{0};
};
using ConstExpr = std::vector<ConstIns>;

/// One instruction of the internal code; WasmOps.hpp lists the operations.
struct Ins {
    uint32_t op{0};
    uint32_t a{0};
    uint64_t b{0};
};

struct Code {
    uint32_t params{0};
    uint32_t results{0};
    uint32_t locals{0};      // parameters included
    uint32_t max_cells{0};   // locals and the deepest operand stack
    std::vector<Ins> ins;
};

struct ElementSegment {
    enum Mode : uint8_t { Active, Passive, Declarative };
    Mode mode{Active};
    uint32_t table{0};
    ConstExpr offset;
    ValType type{ValType::FuncRef};
    std::vector<ConstExpr> items;
};

struct DataSegment {
    bool active{true};
    uint32_t memory{0};
    ConstExpr offset;
    std::string bytes;
};

struct Module {
    std::vector<FuncType> types;
    std::vector<Import> imports;
    std::vector<Export> exports;
    // Every index space, the imports first.
    std::vector<uint32_t> functions;  // the type of each
    std::vector<TableType> tables;
    std::vector<Limits> memories;
    std::vector<GlobalType> globals;
    uint32_t imported_functions{0};
    uint32_t imported_tables{0};
    uint32_t imported_memories{0};
    uint32_t imported_globals{0};
    std::vector<ConstExpr> global_inits;
    bool has_start{false};
    uint32_t start{0};
    std::vector<ElementSegment> elements;
    std::vector<DataSegment> data;
    std::vector<Code> code;
    std::vector<std::pair<std::string, std::string>> custom_sections;
};

/// The bytes are not a valid module.
struct CompileFailure {
    std::string message;
    size_t offset{0};
};
/// Decodes and validates; throws CompileFailure.
std::shared_ptr<const Module> compile(const uint8_t* bytes, size_t size);

// ---------------------------------------------------------------------------
// What a module becomes
// ---------------------------------------------------------------------------

struct Instance;

/// A value of any type is one 64-bit cell: an i32 and an f32 in its low half,
/// a funcref a `Func*`, an externref a `JsValue*`. The null reference is 0.
using Cell = uint64_t;

struct Func {
    const FuncType* type{nullptr};
    JsObject* owner{nullptr};
    Instance* instance{nullptr};
    const Code* code{nullptr};     // null for a function of the host's
    uint32_t index{0};             // its place in the instance, which is its name
    JsValue host;                  // the script function an import is
    JsValue wrapper;               // the script function an export is, once made
};

struct Memory {
    JsObject* owner{nullptr};
    JsObject* wrapper{nullptr};    // its WebAssembly.Memory, once made
    Limits limits;
    std::shared_ptr<std::vector<uint8_t>> bytes{std::make_shared<std::vector<uint8_t>>()};
    /// The `ArrayBuffer` over `bytes`, once a script has asked for it. Growing
    /// detaches it.
    JsValue buffer;

    uint32_t pages() const { return static_cast<uint32_t>(bytes->size() / kPageSize); }
    /// The size before, in pages, or -1 when it cannot grow by `delta`.
    int64_t grow(uint32_t delta);
    void trace(Heap& heap);
};

/// Holds references: a funcref as it is, an externref as a copy of the value
/// that is the slot's own.
class RefSlots {
public:
    explicit RefSlots(ValType type) : m_type(type) {}
    RefSlots(const RefSlots&) = delete;
    RefSlots& operator=(const RefSlots&) = delete;
    ~RefSlots();
    size_t size() const { return m_cells.size(); }
    Cell get(size_t index) const { return m_cells[index]; }
    const Cell* data() const { return m_cells.data(); }
    void set(size_t index, Cell value);
    void grow(size_t count, Cell value);
    void trace(Heap& heap);

private:
    Cell own(Cell value) const;
    ValType m_type;
    std::vector<Cell> m_cells;
};

struct Table {
    explicit Table(const TableType& type) : type(type), slots(type.element) {}
    JsObject* owner{nullptr};
    JsObject* wrapper{nullptr};
    TableType type;
    RefSlots slots;
    int64_t grow(uint32_t delta, Cell value);
};

struct Global {
    explicit Global(const GlobalType& type) : type(type), ref(type.type) {
        if (is_ref(type.type)) ref.grow(1, 0);
    }
    JsObject* owner{nullptr};
    JsObject* wrapper{nullptr};
    GlobalType type;
    Cell number{0};    // a number's cell
    RefSlots ref;      // a reference's one slot
    Cell get() const { return is_ref(type.type) ? ref.get(0) : number; }
    void set(Cell value) { if (is_ref(type.type)) ref.set(0, value); else number = value; }
};

struct Instance {
    std::shared_ptr<const Module> module;
    JsObject* owner{nullptr};
    JsObject* exports{nullptr};
    std::vector<Func*> funcs;
    std::vector<Table*> tables;
    std::vector<Global*> globals;
    std::vector<Memory*> memories;
    // The ones of the lists above that are this instance's own.
    std::deque<Func> own_funcs;
    std::deque<Table> own_tables;
    std::deque<Global> own_globals;
    std::deque<Memory> own_memories;
    // Segments, which `elem.drop` and `data.drop` empty.
    std::vector<std::vector<Cell>> elements;
    std::vector<bool> data_dropped;

    void trace(Heap& heap);
};

enum class TrapKind : uint8_t {
    Unreachable,
    MemoryOutOfBounds,
    TableOutOfBounds,
    ElementOutOfBounds,
    DataOutOfBounds,
    DivideByZero,
    RemainderByZero,
    DivideOverflow,
    FloatToInt,
    NullFunction,
    SignatureMismatch,
};
/// What WebAssembly stops with. Calls nested too deep are the engine's own
/// JsStackOverflow instead, which a script sees as the same RangeError.
struct Trap {
    TrapKind kind;
};
/// A memory of more than kEngineMaxPages was asked for.
struct MemoryRefused {
    uint32_t pages;
};
const char* trap_message(TrapKind kind);

/// While one of these stands, WebAssembly is running in this agent. A
/// reference on the interpreter's stack is a plain pointer the collector does
/// not see, and what it points at can lose its last holder meanwhile
/// (`table.set` over the slot it was read from, then an import that
/// collects). So whatever a slot gives up while code runs, and every script
/// value that enters as an externref, is kept until the outermost call has
/// returned.
class Activation {
public:
    Activation();
    ~Activation();
    Activation(const Activation&) = delete;
    Activation& operator=(const Activation&) = delete;
    static bool running();
    /// Keeps a copy of `value` and answers its address: an externref's cell.
    static Cell keep(const JsValue& value);
    /// Keeps the cell `owner` alive.
    static void keep_owner(JsObject* owner);
    /// Takes a slot's old value over.
    static void adopt(std::unique_ptr<JsValue> value);
};

/// Calls `func`. `cells` holds the arguments and takes the results, and has
/// room for the longer of the two. Throws Trap, and whatever a host function
/// throws. An Activation has to stand.
void call(Func& func, Cell* cells);

/// Calls a host function: set by the JavaScript interface.
extern void (*call_host)(Func& func, Cell* cells);
/// Told that `memory.grow` succeeded, by zero pages too: the ArrayBuffer over
/// the bytes is detached. Set by the JavaScript interface.
extern void (*memory_grown)(Memory& memory);

/// Fills in what the module defines, copies its segments and runs its start
/// function. The imports are in the instance's lists already. Throws Trap and
/// MemoryRefused, and what a host function throws. An Activation has to stand.
void initialize(Instance& instance);

Cell evaluate(const ConstExpr& expr, const Instance& instance);

}  // namespace litebird::wasm

namespace litebird {

/// The `WebAssembly` namespace (src/js/BuiltinsWebAssembly.cpp), into the
/// current realm. After the typed arrays, whose ArrayBuffer a memory is.
/// `alive` turns false when the realm's page goes: what is still compiling
/// then answers nobody.
void install_webassembly_builtins(JsEnvironment& global, std::shared_ptr<const std::atomic<bool>> alive);

}  // namespace litebird
