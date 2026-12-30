// WebAssembly instances: the interpreter that runs the internal code of
// WasmModule.cpp, and the tables, memories and globals it works on.
//
// Calls between WebAssembly functions do not recurse in C++: frames are in a
// list and the operands on a stack of the interpreter's own, so how deep a
// program may call does not depend on the native stack. A call out to a script
// function does recurse, and the script's own check stops that.

#include "litebird/wasm/Wasm.hpp"
#include "litebird/wasm/WasmOps.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>
#include <type_traits>
#include <unordered_map>

namespace litebird::wasm {

void (*call_host)(Func& func, Cell* cells) = nullptr;
void (*memory_grown)(Memory& memory) = nullptr;

const char* trap_message(TrapKind kind) {
    switch (kind) {
        case TrapKind::Unreachable: return "unreachable";
        case TrapKind::MemoryOutOfBounds: return "memory access out of bounds";
        case TrapKind::TableOutOfBounds: return "table index is out of bounds";
        case TrapKind::ElementOutOfBounds: return "element segment out of bounds";
        case TrapKind::DataOutOfBounds: return "data segment out of bounds";
        case TrapKind::DivideByZero: return "divide by zero";
        case TrapKind::RemainderByZero: return "remainder by zero";
        case TrapKind::DivideOverflow: return "divide result unrepresentable";
        case TrapKind::FloatToInt: return "float unrepresentable in integer range";
        case TrapKind::NullFunction:
        case TrapKind::SignatureMismatch: return "null function or function signature mismatch";
    }
    return "unreachable";
}

// ---------------------------------------------------------------------------
// References
// ---------------------------------------------------------------------------

namespace {

/// What one thread needs to run. A suspended script frame (a generator's) is
/// a thread of its own and so has one of its own.
struct ThreadState {
    static constexpr size_t kCells = size_t{1} << 19;
    static constexpr size_t kFrames = 50000;
    struct Frame {
        const Ins* ip;
        const Code* code;
        Cell* fp;
        Instance* instance;
    };
    std::unique_ptr<Cell[]> cells;  // left uninitialized: untouched pages cost nothing
    std::unique_ptr<Frame[]> frames;
    size_t top{0};    // cells in use by the calls below
    size_t depth{0};  // frames in use by them
};

ThreadState& state() {
    static thread_local ThreadState the_state;
    return the_state;
}

/// What the activations of one agent keep. It is the agent's and not the
/// thread's: an import can resume a generator, whose thread then takes out of a
/// table what the caller's stack still holds. One thread of an agent runs at a
/// time, so only finding it takes a lock.
struct Kept {
    int activations{0};
    std::deque<JsValue> values;
    std::vector<std::unique_ptr<JsValue>> adopted;
    JsObject* last_owner{nullptr};
};
Kept& kept() {
    static thread_local Kept* mine = nullptr;
    static thread_local uint32_t mine_of = 0;
    const uint32_t agent = Heap::current_agent();
    if (mine && mine_of == agent) return *mine;
    static std::mutex lock;
    static std::unordered_map<uint32_t, std::unique_ptr<Kept>> all;
    const std::lock_guard<std::mutex> guard(lock);
    std::unique_ptr<Kept>& entry = all[agent];
    if (!entry) entry = std::make_unique<Kept>();
    mine_of = agent;
    return *(mine = entry.get());
}

[[noreturn]] void trap(TrapKind kind) { throw Trap{kind}; }

}  // namespace

Activation::Activation() { ++kept().activations; }
Activation::~Activation() {
    Kept& here = kept();
    if (--here.activations > 0) return;
    here.last_owner = nullptr;
    // Letting go of the last handle on a value can run code of its own.
    std::deque<JsValue> values;
    std::vector<std::unique_ptr<JsValue>> adopted;
    values.swap(here.values);
    adopted.swap(here.adopted);
}
bool Activation::running() { return kept().activations > 0; }
Cell Activation::keep(const JsValue& value) {
    std::deque<JsValue>& values = kept().values;
    values.push_back(value);
    return static_cast<Cell>(reinterpret_cast<uintptr_t>(&values.back()));
}
void Activation::keep_owner(JsObject* owner) {
    Kept& here = kept();
    if (!owner || owner == here.last_owner) return;
    here.last_owner = owner;
    here.values.push_back(JsValue::make_object(owner));
}
void Activation::adopt(std::unique_ptr<JsValue> value) { kept().adopted.push_back(std::move(value)); }

namespace {
JsValue* as_value(Cell cell) { return reinterpret_cast<JsValue*>(static_cast<uintptr_t>(cell)); }
Func* as_func(Cell cell) { return reinterpret_cast<Func*>(static_cast<uintptr_t>(cell)); }
}  // namespace

RefSlots::~RefSlots() {
    if (m_type != ValType::ExternRef) return;
    for (Cell cell : m_cells) delete as_value(cell);
}
Cell RefSlots::own(Cell value) const {
    if (m_type != ValType::ExternRef || value == 0) return value;
    return static_cast<Cell>(reinterpret_cast<uintptr_t>(new JsValue(*as_value(value))));
}
void RefSlots::set(size_t index, Cell value) {
    const Cell old = m_cells[index];
    if (old == value) return;
    m_cells[index] = own(value);
    if (old == 0) return;
    if (m_type == ValType::ExternRef) {
        std::unique_ptr<JsValue> gone(as_value(old));
        if (Activation::running()) Activation::adopt(std::move(gone));
    } else if (Activation::running()) {
        Activation::keep_owner(as_func(old)->owner);
    }
}
void RefSlots::grow(size_t count, Cell value) {
    if (m_type != ValType::ExternRef || value == 0) {
        m_cells.resize(m_cells.size() + count, value);
        return;
    }
    m_cells.reserve(m_cells.size() + count);
    for (size_t i = 0; i < count; ++i) m_cells.push_back(own(value));
}
void RefSlots::trace(Heap& heap) {
    if (m_type == ValType::ExternRef) {
        for (Cell cell : m_cells) if (cell) heap.mark_value(*as_value(cell));
        return;
    }
    const JsObject* last = nullptr;
    for (Cell cell : m_cells) {
        if (!cell || as_func(cell)->owner == last) continue;
        last = as_func(cell)->owner;
        heap.mark_object(as_func(cell)->owner);
    }
}

int64_t Memory::grow(uint32_t delta) {
    const uint32_t before = pages();
    const uint32_t most = std::min(kEngineMaxPages, limits.has_max ? limits.max : kMaxPages);
    if (before > most || delta > most - before) return -1;
    if (delta > 0) {
        try {
            bytes->resize((static_cast<size_t>(before) + delta) * kPageSize);
        } catch (const std::bad_alloc&) {
            return -1;
        }
        heap_account_spill(static_cast<size_t>(delta) * kPageSize);
    }
    return before;
}
void Memory::trace(Heap& heap) { heap.mark_value(buffer); }

int64_t Table::grow(uint32_t delta, Cell value) {
    const size_t before = slots.size();
    const uint32_t most = std::min(kMaxTableSize, type.limits.has_max ? type.limits.max : kMaxTableSize);
    if (before > most || delta > most - before) return -1;
    slots.grow(delta, value);
    return static_cast<int64_t>(before);
}

void Instance::trace(Heap& heap) {
    if (exports) heap.mark_object(exports);
    for (Func* func : funcs) if (func->owner != owner) heap.mark_object(func->owner);
    for (Table* table : tables) if (table->owner != owner) heap.mark_object(table->owner);
    for (Global* global : globals) if (global->owner != owner) heap.mark_object(global->owner);
    for (Memory* memory : memories) if (memory->owner != owner) heap.mark_object(memory->owner);
    for (Func& func : own_funcs) {
        heap.mark_value(func.host);
        heap.mark_value(func.wrapper);
    }
    for (Table& table : own_tables) {
        table.slots.trace(heap);
        if (table.wrapper) heap.mark_object(table.wrapper);
    }
    for (Global& global : own_globals) {
        global.ref.trace(heap);
        if (global.wrapper) heap.mark_object(global.wrapper);
    }
    for (Memory& memory : own_memories) {
        memory.trace(heap);
        if (memory.wrapper) heap.mark_object(memory.wrapper);
    }
}

// ---------------------------------------------------------------------------
// The numeric instructions' helpers
// ---------------------------------------------------------------------------

namespace {

template <typename Float>
Float float_min(Float x, Float y) {
    if (std::isnan(x) || std::isnan(y)) return x + y;
    if (x == y) return std::signbit(x) ? x : y;
    return x < y ? x : y;
}
template <typename Float>
Float float_max(Float x, Float y) {
    if (std::isnan(x) || std::isnan(y)) return x + y;
    if (x == y) return std::signbit(x) ? y : x;
    return x > y ? x : y;
}

template <typename Int>
Int divide_signed(Int x, Int y) {
    if (y == 0) trap(TrapKind::DivideByZero);
    if (y == -1 && x == std::numeric_limits<Int>::min()) trap(TrapKind::DivideOverflow);
    return x / y;
}
template <typename Int>
Int divide_unsigned(Int x, Int y) {
    if (y == 0) trap(TrapKind::DivideByZero);
    return x / y;
}
template <typename Int>
Int remainder_signed(Int x, Int y) {
    if (y == 0) trap(TrapKind::RemainderByZero);
    return y == -1 ? 0 : x % y;
}
template <typename Int>
Int remainder_unsigned(Int x, Int y) {
    if (y == 0) trap(TrapKind::RemainderByZero);
    return x % y;
}

/// Whether `x`, its fraction cut off, is an `Int`. Both bounds are exact: the
/// upper one is a power of two, and the lower one is compared after cutting.
template <typename Int, typename Float>
bool fits(Float x) {
    constexpr int kBits = std::numeric_limits<Int>::digits;
    const Float cut = std::trunc(x);
    const Float upper = std::ldexp(Float{1}, kBits);
    const Float lower = std::is_signed_v<Int> ? -upper : Float{0};
    return cut >= lower && cut < upper;
}
template <typename Int, typename Float>
Int truncate(Float x) {
    if (!fits<Int>(x)) trap(TrapKind::FloatToInt);
    return static_cast<Int>(x);
}
template <typename Int, typename Float>
Int saturate(Float x) {
    if (std::isnan(x)) return 0;
    if (fits<Int>(x)) return static_cast<Int>(x);
    return x < 0 ? std::numeric_limits<Int>::min() : std::numeric_limits<Int>::max();
}

template <typename T>
inline T from_cell(Cell cell) {
    if constexpr (std::is_same_v<T, float>) return std::bit_cast<float>(static_cast<uint32_t>(cell));
    else if constexpr (std::is_same_v<T, double>) return std::bit_cast<double>(cell);
    else return static_cast<T>(cell);
}
template <typename T>
inline Cell to_cell(T value) {
    if constexpr (std::is_same_v<T, float>) return std::bit_cast<uint32_t>(value);
    else if constexpr (std::is_same_v<T, double>) return std::bit_cast<uint64_t>(value);
    else if constexpr (sizeof(T) == 8) return static_cast<uint64_t>(value);
    else return static_cast<uint32_t>(value);
}

// ---------------------------------------------------------------------------
// Instructions too long to be in the loop
// ---------------------------------------------------------------------------

bool outside(uint32_t start, uint32_t count, size_t size) {
    return static_cast<uint64_t>(start) + count > size;
}

void table_copy(Table& to_table, Table& from_table, uint32_t to, uint32_t from, uint32_t count) {
    if (outside(from, count, from_table.slots.size()) || outside(to, count, to_table.slots.size())) {
        trap(TrapKind::TableOutOfBounds);
    }
    if (to <= from) {
        for (uint32_t i = 0; i < count; ++i) to_table.slots.set(to + i, from_table.slots.get(from + i));
    } else {
        for (uint32_t i = count; i-- > 0;) to_table.slots.set(to + i, from_table.slots.get(from + i));
    }
}
void table_init(Table& table, const std::vector<Cell>& segment, uint32_t to, uint32_t from, uint32_t count) {
    if (outside(to, count, table.slots.size())) trap(TrapKind::TableOutOfBounds);
    if (outside(from, count, segment.size())) trap(TrapKind::ElementOutOfBounds);
    for (uint32_t i = 0; i < count; ++i) table.slots.set(to + i, segment[from + i]);
}
void table_fill(Table& table, uint32_t to, Cell value, uint32_t count) {
    if (outside(to, count, table.slots.size())) trap(TrapKind::TableOutOfBounds);
    for (uint32_t i = 0; i < count; ++i) table.slots.set(to + i, value);
}
void memory_copy(Memory& to_memory, Memory& from_memory, uint32_t to, uint32_t from, uint32_t count) {
    std::vector<uint8_t>& to_bytes = *to_memory.bytes;
    const std::vector<uint8_t>& from_bytes = *from_memory.bytes;
    if (outside(to, count, to_bytes.size()) || outside(from, count, from_bytes.size())) {
        trap(TrapKind::MemoryOutOfBounds);
    }
    if (count) std::memmove(to_bytes.data() + to, from_bytes.data() + from, count);
}
void memory_fill(Memory& target, uint32_t to, uint8_t value, uint32_t count) {
    std::vector<uint8_t>& bytes = *target.bytes;
    if (outside(to, count, bytes.size())) trap(TrapKind::MemoryOutOfBounds);
    if (count) std::memset(bytes.data() + to, value, count);
}
void memory_init(Memory& target, Instance& instance, uint32_t index, uint32_t to, uint32_t from, uint32_t count) {
    const std::string& segment = instance.module->data[index].bytes;
    std::vector<uint8_t>& bytes = *target.bytes;
    if (outside(to, count, bytes.size()) ||
        outside(from, count, instance.data_dropped[index] ? 0 : segment.size())) {
        trap(TrapKind::MemoryOutOfBounds);
    }
    if (count) std::memcpy(bytes.data() + to, segment.data() + from, count);
}

// ---------------------------------------------------------------------------
// The interpreter
// ---------------------------------------------------------------------------

/// Gives the stack back whichever way a call ends.
class StackMark {
public:
    explicit StackMark(ThreadState& here) : m_state(here), m_top(here.top), m_depth(here.depth) {}
    ~StackMark() {
        m_state.top = m_top;
        m_state.depth = m_depth;
    }
    StackMark(const StackMark&) = delete;
    StackMark& operator=(const StackMark&) = delete;

private:
    ThreadState& m_state;
    size_t m_top;
    size_t m_depth;
};

void run(ThreadState& here, Func& entry, Cell* fp) {
    using Frame = ThreadState::Frame;
    static const void* const kLabels[] = {
#define LABEL(name) &&op_##name,
#define LABEL_ONE(name, ...) &&op_##name,
#define LABEL_STORE_TWO(name, ...) &&op_##name, &&op_##name##_M,
#define LABEL_LOAD_THREE(name, ...) &&op_##name##_S, &&op_##name##_L, &&op_##name##_M,
#define LABEL_FIVE(name, ...) &&op_##name##_SS, &&op_##name##_SL, &&op_##name##_SC, &&op_##name##_LL, &&op_##name##_LC,
#define LABEL_JUMPS(name, ...) \
    &&op_Jump##name##_SS, &&op_Jump##name##_SL, &&op_Jump##name##_SC, &&op_Jump##name##_LL, &&op_Jump##name##_LC,
        LITEBIRD_WASM_CONTROL(LABEL)
        LITEBIRD_WASM_BINARY(LABEL_FIVE)
        LITEBIRD_WASM_I32_COMPARE(LABEL_JUMPS)
        LITEBIRD_WASM_BINARY_STACK(LABEL_ONE)
        LITEBIRD_WASM_UNARY(LABEL_ONE)
        LITEBIRD_WASM_UNARY_FC(LABEL_ONE)
        LITEBIRD_WASM_LOAD(LABEL_LOAD_THREE)
        LITEBIRD_WASM_STORE(LABEL_STORE_TWO)
    };
    static_assert(sizeof(kLabels) / sizeof(kLabels[0]) == OpCount);

    Cell* const cells = here.cells.get();
    const Cell* const cells_end = cells + ThreadState::kCells;
    Frame* const frames = here.frames.get();
    const size_t base_depth = here.depth;

    Instance* instance = nullptr;
    const Code* code = nullptr;
    const Ins* start = nullptr;
    const Ins* ip = nullptr;
    const Ins* ins = nullptr;
    Cell* sp = nullptr;       // one past the top of the operand stack
    uint8_t* memory = nullptr;
    uint64_t memory_size = 0;
    const Func* callee = &entry;
    uint32_t return_count = 0;  // `return`, and a tail call into a host function

    const auto reload_memory = [&] {
        if (instance->memories.empty()) return;
        memory = instance->memories[0]->bytes->data();
        memory_size = instance->memories[0]->bytes->size();
    };

// `fp` points at the arguments of `callee`.
enter:
    if (here.depth >= ThreadState::kFrames || cells_end - fp < static_cast<ptrdiff_t>(callee->code->max_cells)) {
        throw JsStackOverflow();
    }
    code = callee->code;
    if (instance != callee->instance) {
        instance = callee->instance;
        reload_memory();
    }
    start = ip = code->ins.data();
    frames[here.depth++] = Frame{nullptr, code, fp, instance};
    std::fill(fp + code->params, fp + code->locals, Cell{0});
    sp = fp + code->locals;

#define NEXT() do { ins = ip++; goto *kLabels[ins->op]; } while (0)
    NEXT();

op_Unreachable: trap(TrapKind::Unreachable);
op_Jump: ip = start + ins->a; NEXT();
op_JumpIf:
    if (static_cast<uint32_t>(*--sp) != 0) ip = start + ins->a;
    NEXT();
op_JumpIfZero:
    if (static_cast<uint32_t>(*--sp) == 0) ip = start + ins->a;
    NEXT();
op_BranchIf:
    if (static_cast<uint32_t>(*--sp) == 0) NEXT();
    goto op_Branch;
op_Branch: {
    const uint32_t count = static_cast<uint32_t>(ins->b >> 32);
    Cell* const to = fp + static_cast<uint32_t>(ins->b);
    std::copy(sp - count, sp, to);
    sp = to + count;
    ip = start + ins->a;
    NEXT();
}
op_BranchTable: {
    const uint32_t which = static_cast<uint32_t>(*--sp);
    ip += std::min(which, ins->a);
    NEXT();
}
op_Return:
    return_count = ins->a;
    goto return_with;
return_with: {
    std::copy(sp - return_count, sp, fp);
    sp = fp + return_count;
    if (--here.depth == base_depth) return;
    const Frame& frame = frames[here.depth - 1];
    fp = frame.fp;
    ip = frame.ip;
    start = frame.code->ins.data();
    code = frame.code;
    if (frame.instance != instance) instance = frame.instance;
    // The callee may have grown the memory.
    reload_memory();
    NEXT();
}
op_Call:
    callee = instance->funcs[ins->a];
    goto call;
op_ReturnCall:
    callee = instance->funcs[ins->a];
    goto tail_call;
op_ReturnCallIndirect: {
    const RefSlots& slots = instance->tables[ins->a]->slots;
    const uint32_t index = static_cast<uint32_t>(*--sp);
    if (index >= slots.size()) trap(TrapKind::TableOutOfBounds);
    callee = as_func(slots.get(index));
    if (!callee) trap(TrapKind::NullFunction);
    const FuncType& type = instance->module->types[ins->b];
    if (callee->type != &type && !(*callee->type == type)) trap(TrapKind::SignatureMismatch);
    if (callee->instance != instance) Activation::keep_owner(callee->owner);
    goto tail_call;
}
// A tail call reuses the frame it was made in: the arguments move down to this
// frame's base, the frame is popped, and `enter` pushes the callee's frame into
// the slot it just freed. Nothing grows, so a chain of these is constant stack.
tail_call: {
    const uint32_t count = static_cast<uint32_t>(callee->type->params.size());
    std::copy(sp - count, sp, fp);
    sp = fp + count;
    if (callee->code) {
        --here.depth;
        goto enter;
    }
    // A host function cannot be entered here: it is called, and its results are
    // already where our caller expects them, so this returns instead.
    here.top = static_cast<size_t>(fp - cells) + code->max_cells;
    call_host(*const_cast<Func*>(callee), fp);
    return_count = static_cast<uint32_t>(callee->type->results.size());
    sp = fp + return_count;
    goto return_with;
}
op_CallIndirect: {
    const RefSlots& slots = instance->tables[ins->a]->slots;
    const uint32_t index = static_cast<uint32_t>(*--sp);
    if (index >= slots.size()) trap(TrapKind::TableOutOfBounds);
    callee = as_func(slots.get(index));
    if (!callee) trap(TrapKind::NullFunction);
    const FuncType& type = instance->module->types[ins->b];
    if (callee->type != &type && !(*callee->type == type)) trap(TrapKind::SignatureMismatch);
    // The table may be a stranger's, and give the function up while it runs.
    if (callee->instance != instance) Activation::keep_owner(callee->owner);
    goto call;
}
call:
    frames[here.depth - 1].ip = ip;
    if (callee->code) {
        fp = sp - callee->type->params.size();
        goto enter;
    } else {
        Cell* const arguments = sp - callee->type->params.size();
        here.top = static_cast<size_t>(fp - cells) + code->max_cells;
        call_host(*const_cast<Func*>(callee), arguments);
        sp = arguments + callee->type->results.size();
        reload_memory();
        NEXT();
    }

op_Drop: --sp; NEXT();
op_Select:
    sp -= 2;
    if (static_cast<uint32_t>(sp[1]) == 0) sp[-1] = sp[0];
    NEXT();
op_LocalGet: *sp++ = fp[ins->a]; NEXT();
op_LocalSet: fp[ins->a] = *--sp; NEXT();
op_LocalTee: fp[ins->a] = sp[-1]; NEXT();
op_LocalCopy: fp[ins->a] = fp[ins->b]; NEXT();
op_LocalConst: fp[ins->a] = ins->b; NEXT();
op_GlobalGet: *sp++ = instance->globals[ins->a]->get(); NEXT();
op_GlobalSet: instance->globals[ins->a]->set(*--sp); NEXT();
op_Const: *sp++ = ins->b; NEXT();

op_TableGet: {
    const RefSlots& slots = instance->tables[ins->a]->slots;
    const uint32_t index = static_cast<uint32_t>(sp[-1]);
    if (index >= slots.size()) trap(TrapKind::TableOutOfBounds);
    sp[-1] = slots.get(index);
    NEXT();
}
op_TableSet: {
    RefSlots& slots = instance->tables[ins->a]->slots;
    sp -= 2;
    const uint32_t index = static_cast<uint32_t>(sp[0]);
    if (index >= slots.size()) trap(TrapKind::TableOutOfBounds);
    slots.set(index, sp[1]);
    NEXT();
}
op_TableGrow:
    --sp;
    sp[-1] = static_cast<uint32_t>(instance->tables[ins->a]->grow(static_cast<uint32_t>(sp[0]), sp[-1]));
    NEXT();
op_TableSize: *sp++ = static_cast<uint32_t>(instance->tables[ins->a]->slots.size()); NEXT();
op_TableFill:
    sp -= 3;
    table_fill(*instance->tables[ins->a], static_cast<uint32_t>(sp[0]), sp[1], static_cast<uint32_t>(sp[2]));
    NEXT();
op_TableCopy:
    sp -= 3;
    table_copy(*instance->tables[ins->a], *instance->tables[ins->b], static_cast<uint32_t>(sp[0]),
               static_cast<uint32_t>(sp[1]), static_cast<uint32_t>(sp[2]));
    NEXT();
op_TableInit:
    sp -= 3;
    table_init(*instance->tables[ins->a], instance->elements[ins->b], static_cast<uint32_t>(sp[0]),
               static_cast<uint32_t>(sp[1]), static_cast<uint32_t>(sp[2]));
    NEXT();
op_ElemDrop: std::vector<Cell>().swap(instance->elements[ins->a]); NEXT();
op_MemorySize:
    *sp++ = ins->a == 0 ? static_cast<uint32_t>(memory_size / kPageSize) : instance->memories[ins->a]->pages();
    NEXT();
op_MemoryGrow: {
    Memory& target = *instance->memories[ins->a];
    sp[-1] = static_cast<uint32_t>(target.grow(static_cast<uint32_t>(sp[-1])));
    if (static_cast<uint32_t>(sp[-1]) != UINT32_MAX) memory_grown(target);
    reload_memory();
    NEXT();
}
op_MemoryFill:
    sp -= 3;
    memory_fill(*instance->memories[ins->a], static_cast<uint32_t>(sp[0]),
                static_cast<uint8_t>(sp[1]), static_cast<uint32_t>(sp[2]));
    NEXT();
op_MemoryCopy:
    sp -= 3;
    memory_copy(*instance->memories[ins->a], *instance->memories[ins->b],
                static_cast<uint32_t>(sp[0]), static_cast<uint32_t>(sp[1]), static_cast<uint32_t>(sp[2]));
    NEXT();
op_MemoryInit:
    sp -= 3;
    memory_init(*instance->memories[ins->a], *instance, static_cast<uint32_t>(ins->b),
                static_cast<uint32_t>(sp[0]), static_cast<uint32_t>(sp[1]), static_cast<uint32_t>(sp[2]));
    NEXT();
op_DataDrop: instance->data_dropped[ins->a] = true; NEXT();
op_RefIsNull: sp[-1] = sp[-1] == 0; NEXT();
op_RefFunc: *sp++ = static_cast<Cell>(reinterpret_cast<uintptr_t>(instance->funcs[ins->a])); NEXT();

#define COMPUTE(ctype, first, second, expression) \
    const ctype x = from_cell<ctype>(first); \
    const ctype y = from_cell<ctype>(second); \
    const Cell result = to_cell(expression);

#define BINARY(name, code, in, out, ctype, expression) \
op_##name##_SS: { --sp; COMPUTE(ctype, sp[-1], sp[0], expression) sp[-1] = result; NEXT(); } \
op_##name##_SL: { COMPUTE(ctype, sp[-1], fp[ins->a], expression) sp[-1] = result; NEXT(); } \
op_##name##_SC: { COMPUTE(ctype, sp[-1], ins->b, expression) sp[-1] = result; NEXT(); } \
op_##name##_LL: { COMPUTE(ctype, fp[ins->a], fp[ins->b], expression) *sp++ = result; NEXT(); } \
op_##name##_LC: { COMPUTE(ctype, fp[ins->a], ins->b, expression) *sp++ = result; NEXT(); }
    LITEBIRD_WASM_BINARY(BINARY)

#define JUMP_WHEN(ctype, first, second, expression) \
    const ctype x = from_cell<ctype>(first); \
    const ctype y = from_cell<ctype>(second); \
    if (expression) ip = start + static_cast<uint32_t>(ins->b); \
    NEXT();
#define COMPARE_JUMP(name, code, in, out, ctype, expression) \
op_Jump##name##_SS: { sp -= 2; JUMP_WHEN(ctype, sp[0], sp[1], expression) } \
op_Jump##name##_SL: { --sp; JUMP_WHEN(ctype, sp[0], fp[ins->b >> 32], expression) } \
op_Jump##name##_SC: { --sp; JUMP_WHEN(ctype, sp[0], ins->b >> 32, expression) } \
op_Jump##name##_LL: { JUMP_WHEN(ctype, fp[ins->a], fp[ins->b >> 32], expression) } \
op_Jump##name##_LC: { JUMP_WHEN(ctype, fp[ins->a], ins->b >> 32, expression) }
    LITEBIRD_WASM_I32_COMPARE(COMPARE_JUMP)

#define BINARY_STACK(name, code, in, out, ctype, expression) \
op_##name: { --sp; COMPUTE(ctype, sp[-1], sp[0], expression) sp[-1] = result; NEXT(); }
    LITEBIRD_WASM_BINARY_STACK(BINARY_STACK)

#define UNARY(name, code, in, out, ctype, expression) \
op_##name: { const ctype x = from_cell<ctype>(sp[-1]); sp[-1] = to_cell(expression); NEXT(); }
    LITEBIRD_WASM_UNARY(UNARY)
    LITEBIRD_WASM_UNARY_FC(UNARY)

#define LOAD_FROM(address_cell, base_ptr, size_val, memory_type, cell_type, to) \
    const uint64_t address = static_cast<uint64_t>(static_cast<uint32_t>(address_cell)) + ins->b; \
    if (address + sizeof(memory_type) > (size_val)) trap(TrapKind::MemoryOutOfBounds); \
    memory_type value; \
    std::memcpy(&value, (base_ptr) + address, sizeof value); \
    to = to_cell(static_cast<cell_type>(value)); \
    NEXT();
#define LOAD(name, code, largest, type, memory_type, cell_type) \
op_##name##_S: { LOAD_FROM(sp[-1], memory, memory_size, memory_type, cell_type, sp[-1]) } \
op_##name##_L: { LOAD_FROM(fp[ins->a], memory, memory_size, memory_type, cell_type, *sp++) } \
op_##name##_M: { \
    const std::vector<uint8_t>& bytes = *instance->memories[ins->a]->bytes; \
    LOAD_FROM(sp[-1], bytes.data(), bytes.size(), memory_type, cell_type, sp[-1]) \
}
    LITEBIRD_WASM_LOAD(LOAD)

#define STORE_TO(base_ptr, size_val, memory_type) \
    sp -= 2; \
    const uint64_t address = static_cast<uint64_t>(static_cast<uint32_t>(sp[0])) + ins->b; \
    if (address + sizeof(memory_type) > (size_val)) trap(TrapKind::MemoryOutOfBounds); \
    const memory_type value = static_cast<memory_type>(sp[1]); \
    std::memcpy((base_ptr) + address, &value, sizeof value); \
    NEXT();
#define STORE(name, code, largest, type, memory_type) \
op_##name: { STORE_TO(memory, memory_size, memory_type) } \
op_##name##_M: { \
    std::vector<uint8_t>& bytes = *instance->memories[ins->a]->bytes; \
    STORE_TO(bytes.data(), bytes.size(), memory_type) \
}
    LITEBIRD_WASM_STORE(STORE)
#undef NEXT
}

}  // namespace

void call(Func& func, Cell* cells) {
    if (!func.code) {
        call_host(func, cells);
        return;
    }
    ThreadState& here = state();
    if (!here.cells) {
        here.cells.reset(new Cell[ThreadState::kCells]);
        here.frames.reset(new ThreadState::Frame[ThreadState::kFrames]);
    }
    const size_t params = func.type->params.size();
    if (ThreadState::kCells - here.top < params) throw JsStackOverflow();
    const StackMark mark(here);
    Cell* const fp = here.cells.get() + here.top;
    std::copy(cells, cells + params, fp);
    run(here, func, fp);
    std::copy(fp, fp + func.type->results.size(), cells);
}

Cell evaluate(const ConstExpr& expr, const Instance& instance) {
    std::vector<Cell> stack;
    for (const ConstIns& ins : expr) {
        switch (ins.kind) {
            case ConstIns::Const: stack.push_back(ins.value); continue;
            case ConstIns::GlobalGet: stack.push_back(instance.globals[ins.value]->get()); continue;
            case ConstIns::RefFunc:
                stack.push_back(static_cast<Cell>(reinterpret_cast<uintptr_t>(instance.funcs[ins.value])));
                continue;
            default: break;
        }
        const Cell y = stack.back();
        stack.pop_back();
        Cell& x = stack.back();
        switch (ins.kind) {
            case ConstIns::I32Add: x = static_cast<uint32_t>(x + y); break;
            case ConstIns::I32Sub: x = static_cast<uint32_t>(x - y); break;
            case ConstIns::I32Mul: x = static_cast<uint32_t>(x * y); break;
            case ConstIns::I64Add: x += y; break;
            case ConstIns::I64Sub: x -= y; break;
            case ConstIns::I64Mul: x *= y; break;
            default: break;
        }
    }
    return stack.back();
}

void initialize(Instance& instance) {
    const Module& module = *instance.module;
    for (size_t i = module.imported_functions; i < module.functions.size(); ++i) {
        Func& func = instance.own_funcs.emplace_back();
        func.type = &module.types[module.functions[i]];
        func.owner = instance.owner;
        func.instance = &instance;
        func.code = &module.code[i - module.imported_functions];
        func.index = static_cast<uint32_t>(i);
        instance.funcs.push_back(&func);
    }
    for (size_t i = module.imported_tables; i < module.tables.size(); ++i) {
        Table& table = instance.own_tables.emplace_back(module.tables[i]);
        table.owner = instance.owner;
        table.slots.grow(module.tables[i].limits.min, 0);
        instance.tables.push_back(&table);
    }
    for (size_t i = module.imported_memories; i < module.memories.size(); ++i) {
        const Limits& limits = module.memories[i];
        Memory& memory = instance.own_memories.emplace_back();
        memory.owner = instance.owner;
        memory.limits = limits;
        if (memory.grow(limits.min) < 0) throw MemoryRefused{limits.min};
        instance.memories.push_back(&memory);
    }
    for (size_t i = module.imported_globals; i < module.globals.size(); ++i) {
        Global& global = instance.own_globals.emplace_back(module.globals[i]);
        global.owner = instance.owner;
        global.set(evaluate(module.global_inits[i - module.imported_globals], instance));
        instance.globals.push_back(&global);
    }
    for (const ElementSegment& segment : module.elements) {
        std::vector<Cell>& cells = instance.elements.emplace_back();
        cells.reserve(segment.items.size());
        for (const ConstExpr& item : segment.items) cells.push_back(evaluate(item, instance));
    }
    instance.data_dropped.assign(module.data.size(), false);

    for (size_t i = 0; i < module.elements.size(); ++i) {
        const ElementSegment& segment = module.elements[i];
        if (segment.mode == ElementSegment::Active) {
            table_init(*instance.tables[segment.table], instance.elements[i],
                       static_cast<uint32_t>(evaluate(segment.offset, instance)), 0,
                       static_cast<uint32_t>(segment.items.size()));
        }
        if (segment.mode != ElementSegment::Passive) std::vector<Cell>().swap(instance.elements[i]);
    }
    for (size_t i = 0; i < module.data.size(); ++i) {
        const DataSegment& segment = module.data[i];
        if (!segment.active) continue;
        Memory& target = *instance.memories[segment.memory];
        const uint32_t to = static_cast<uint32_t>(evaluate(segment.offset, instance));
        if (outside(to, static_cast<uint32_t>(segment.bytes.size()), target.bytes->size())) {
            trap(TrapKind::DataOutOfBounds);
        }
        memory_init(target, instance, static_cast<uint32_t>(i), to, 0, static_cast<uint32_t>(segment.bytes.size()));
        instance.data_dropped[i] = true;
    }
    if (module.has_start) {
        Cell none = 0;
        call(*instance.funcs[module.start], &none);
    }
}

}  // namespace litebird::wasm
