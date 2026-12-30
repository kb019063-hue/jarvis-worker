// WebAssembly modules: the binary format (§5), validation (§3) by the
// algorithm of the specification's appendix, and the internal code each
// function becomes. The three are one pass over the bytes: the validator
// knows the height of the operand stack everywhere, which is what the
// internal code needs a branch to say, and nothing is emitted for code that
// cannot be reached.

#include "litebird/wasm/Wasm.hpp"
#include "litebird/wasm/WasmOps.hpp"

#include <algorithm>
#include <cstring>
#include <unordered_set>

namespace litebird::wasm {

const char* type_name(ValType type) {
    switch (type) {
        case ValType::I32: return "i32";
        case ValType::I64: return "i64";
        case ValType::F32: return "f32";
        case ValType::F64: return "f64";
        case ValType::FuncRef: return "funcref";
        case ValType::ExternRef: return "externref";
        case ValType::Unknown: break;
    }
    return "<bot>";
}

namespace {

// Limits every engine shares (the JavaScript interface's §"Limits"): a module
// past one is refused rather than run out of memory on.
constexpr uint32_t kMaxTypes = 1000000;
constexpr uint32_t kMaxFunctions = 1000000;
constexpr uint32_t kMaxImports = 1000000;
constexpr uint32_t kMaxExports = 1000000;
constexpr uint32_t kMaxGlobals = 1000000;
constexpr uint32_t kMaxDataSegments = 100000;
constexpr uint32_t kMaxElementSegments = 10000000;
constexpr uint32_t kMaxTables = 100000;
constexpr uint32_t kMaxMemories = 100000;
constexpr uint32_t kMaxParams = 1000;
constexpr uint32_t kMaxResults = 1000;
constexpr uint32_t kMaxLocals = 50000;
constexpr uint32_t kMaxFunctionSize = 7654321;

std::string hex_byte(uint8_t byte) {
    static const char digits[] = "0123456789abcdef";
    return {digits[byte >> 4], digits[byte & 15]};
}

bool is_utf8(const uint8_t* p, size_t size) {
    size_t i = 0;
    while (i < size) {
        const uint8_t lead = p[i++];
        if (lead < 0x80) continue;
        int more = 0;
        uint32_t value = 0;
        uint32_t least = 0;
        if ((lead & 0xE0) == 0xC0) { more = 1; value = lead & 0x1Fu; least = 0x80; }
        else if ((lead & 0xF0) == 0xE0) { more = 2; value = lead & 0x0Fu; least = 0x800; }
        else if ((lead & 0xF8) == 0xF0) { more = 3; value = lead & 0x07u; least = 0x10000; }
        else return false;
        for (; more > 0; --more) {
            if (i >= size || (p[i] & 0xC0) != 0x80) return false;
            value = (value << 6) | (p[i++] & 0x3Fu);
        }
        if (value < least || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return false;
    }
    return true;
}

class Reader {
public:
    Reader(const uint8_t* bytes, size_t pos, size_t end) : m_bytes(bytes), m_pos(pos), m_end(end) {}

    size_t pos() const { return m_pos; }
    size_t end() const { return m_end; }
    size_t left() const { return m_end - m_pos; }
    bool done() const { return m_pos >= m_end; }
    const uint8_t* here() const { return m_bytes + m_pos; }
    const uint8_t* bytes() const { return m_bytes; }

    [[noreturn]] void fail(const std::string& message) const { fail_at(message, m_pos); }
    [[noreturn]] static void fail_at(const std::string& message, size_t offset) {
        throw CompileFailure{message, offset};
    }

    uint8_t byte(const char* what) {
        if (done()) fail(std::string("expected 1 byte (") + what + ")");
        return m_bytes[m_pos++];
    }
    void skip(size_t count, const char* what) {
        if (count > left()) {
            fail("expected " + std::to_string(count) + " bytes, fell off end (" + what + ")");
        }
        m_pos += count;
    }

    // A LEB128 number of `Bits` bits: at most ceil(Bits / 7) bytes, and the
    // bits of the last one that do not fit have to be zero, or copies of the
    // sign.
    template <typename Int, int Bits, bool Signed>
    Int leb(const char* what) {
        using Unsigned = std::make_unsigned_t<Int>;
        constexpr int kMaxBytes = (Bits + 6) / 7;
        const size_t start = m_pos;
        Unsigned value = 0;
        for (int i = 0; i < kMaxBytes; ++i) {
            if (done()) fail(std::string("expected more bytes in LEB128 (") + what + ")");
            const uint8_t next = m_bytes[m_pos++];
            value |= static_cast<Unsigned>(next & 0x7F) << (7 * i);
            if (next & 0x80) continue;
            const int used = 7 * (i + 1);
            if (i == kMaxBytes - 1) {
                constexpr int kFit = Bits - 7 * (kMaxBytes - 1);  // bits of the last byte that count
                if constexpr (Signed) {
                    const int rest = static_cast<int8_t>(static_cast<uint8_t>(next << 1)) >> kFit;
                    if (rest != 0 && rest != -1) fail_at(std::string("extra bits in varint (") + what + ")", start);
                } else {
                    if (((next & 0x7F) >> kFit) != 0) fail_at(std::string("extra bits in varint (") + what + ")", start);
                }
            }
            if constexpr (Signed) {
                constexpr int kWidth = static_cast<int>(sizeof(Int) * 8);
                if (used < kWidth && (next & 0x40)) value |= ~Unsigned{0} << used;
            }
            return static_cast<Int>(value);
        }
        fail_at(std::string("invalid LEB128, length overflow while decoding ") + what, start);
    }
    uint32_t u32(const char* what) { return leb<uint32_t, 32, false>(what); }
    int32_t s32(const char* what) { return leb<int32_t, 32, true>(what); }
    int64_t s33(const char* what) { return leb<int64_t, 33, true>(what); }
    int64_t s64(const char* what) { return leb<int64_t, 64, true>(what); }

    uint32_t count(const char* what, uint32_t limit) {
        const size_t start = m_pos;
        const uint32_t value = u32(what);
        if (value > limit) {
            fail_at(std::string(what) + " of " + std::to_string(value) + " exceeds internal limit of " +
                        std::to_string(limit), start);
        }
        return value;
    }

    template <typename Int>
    Int fixed(const char* what) {
        const size_t start = m_pos;
        skip(sizeof(Int), what);
        Int value = 0;
        std::memcpy(&value, m_bytes + start, sizeof(Int));
        return value;
    }

    std::string string(const char* what) {
        const uint32_t size = u32(what);
        const size_t start = m_pos;
        skip(size, what);
        return std::string(reinterpret_cast<const char*>(m_bytes + start), size);
    }
    std::string name(const char* what) {
        const size_t start = m_pos;
        std::string text = string(what);
        if (!is_utf8(reinterpret_cast<const uint8_t*>(text.data()), text.size())) {
            fail_at(std::string("invalid UTF-8 string (") + what + ")", start);
        }
        return text;
    }

    ValType value_type() {
        const size_t start = m_pos;
        const uint8_t code = byte("value type");
        ValType type = ValType::Unknown;
        if (!to_value_type(code, type)) {
            fail_at("invalid value type 0x" + hex_byte(code) +
                        (code == 0x7B ? " (vector instructions are not supported)" : ""), start);
        }
        return type;
    }
    static bool to_value_type(uint8_t code, ValType& out) {
        switch (code) {
            case 0x7F: case 0x7E: case 0x7D: case 0x7C: case 0x70: case 0x6F:
                out = static_cast<ValType>(code);
                return true;
            default:
                return false;
        }
    }
    ValType reference_type() {
        const size_t start = m_pos;
        const ValType type = value_type();
        if (!is_ref(type)) fail_at(std::string("expected a reference type, found ") + type_name(type), start);
        return type;
    }

private:
    const uint8_t* m_bytes;
    size_t m_pos;
    size_t m_end;
};

/// What function bodies may name, beyond the module itself.
struct Context {
    Module& module;
    std::unordered_set<uint32_t> declared;  // functions `ref.func` may name in a body
    bool has_data_count{false};
    uint32_t data_count{0};
};

// ---------------------------------------------------------------------------
// Function bodies
// ---------------------------------------------------------------------------

class FunctionCompiler {
public:
    FunctionCompiler(Context& context, Reader& reader, const FuncType& type, Code& out)
        : m_context(context), m_module(context.module), m_reader(reader), m_type(type), m_code(out) {}

    void run() {
        m_locals = m_type.params;
        const uint32_t groups = m_reader.u32("local decls count");
        for (uint32_t i = 0; i < groups; ++i) {
            const size_t at = m_reader.pos();
            const uint32_t count = m_reader.u32("local count");
            if (count > kMaxLocals || m_locals.size() + count > kMaxLocals) Reader::fail_at("local count too large", at);
            const ValType type = m_reader.value_type();
            m_locals.insert(m_locals.end(), count, type);
        }
        m_code.params = static_cast<uint32_t>(m_type.params.size());
        m_code.results = static_cast<uint32_t>(m_type.results.size());
        m_code.locals = static_cast<uint32_t>(m_locals.size());

        push_control(Kind::Function, {}, m_type.results);
        while (!m_controls.empty()) {
            if (m_reader.done()) m_reader.fail("function body must end with \"end\" opcode");
            instruction();
        }
        if (!m_reader.done()) m_reader.fail("operators remaining after end of function");
        m_code.max_cells = m_code.locals + m_max_height + 1;
        m_code.ins.shrink_to_fit();
    }

private:
    enum class Kind : uint8_t { Function, Block, Loop, If, Else };
    /// A target not known yet: the instruction, and which operand it is in.
    struct Patch {
        uint32_t at;
        bool in_b;
    };
    struct Control {
        Kind kind;
        std::vector<ValType> params;
        std::vector<ValType> results;
        uint32_t height;          // operands under the block
        bool unreachable;         // the rest of the block cannot be reached
        bool dead;                // nor could its beginning: nothing is emitted
        uint32_t start;           // a loop's first instruction
        std::vector<Patch> patches;
        bool has_else_patch{false};
        Patch else_patch{};
    };

    [[noreturn]] void fail(const std::string& message) const { Reader::fail_at(message, m_at); }

    // --- The operand stack ----------------------------------------------------

    void push(ValType type) {
        m_operands.push_back(type);
        m_max_height = std::max(m_max_height, static_cast<uint32_t>(m_operands.size()));
    }
    void push_all(const std::vector<ValType>& types) { for (ValType type : types) push(type); }

    ValType pop() {
        const Control& frame = m_controls.back();
        if (m_operands.size() == frame.height) {
            if (frame.unreachable) return ValType::Unknown;
            fail("not enough arguments on the stack for " + m_name);
        }
        const ValType type = m_operands.back();
        m_operands.pop_back();
        return type;
    }
    ValType pop(ValType expected) {
        const ValType actual = pop();
        if (actual != expected && actual != ValType::Unknown && expected != ValType::Unknown) {
            fail(m_name + " expected type " + type_name(expected) + ", found type " + type_name(actual));
        }
        return actual;
    }
    void pop_all(const std::vector<ValType>& types) {
        for (size_t i = types.size(); i-- > 0;) pop(types[i]);
    }

    void push_control(Kind kind, std::vector<ValType> params, std::vector<ValType> results) {
        const bool dead = !m_controls.empty() && !live();
        m_controls.push_back(Control{kind, params, std::move(results), static_cast<uint32_t>(m_operands.size()),
                                     false, dead, here(), {}, false, {}});
        push_all(params);
    }
    Control pop_control() {
        Control& frame = m_controls.back();
        pop_all(frame.results);
        if (m_operands.size() != frame.height) {
            fail("expected " + std::to_string(frame.results.size()) +
                 " elements on the stack for fallthru, found " +
                 std::to_string(m_operands.size() - frame.height + frame.results.size()));
        }
        Control done = std::move(frame);
        m_controls.pop_back();
        return done;
    }
    void set_unreachable() {
        m_operands.resize(m_controls.back().height);
        m_controls.back().unreachable = true;
    }
    const std::vector<ValType>& label_types(const Control& frame) const {
        return frame.kind == Kind::Loop ? frame.params : frame.results;
    }
    Control& control(uint32_t depth) {
        if (depth >= m_controls.size()) fail("invalid branch depth: " + std::to_string(depth));
        return m_controls[m_controls.size() - 1 - depth];
    }

    // --- The internal code ----------------------------------------------------

    bool live() const { return !m_controls.back().unreachable && !m_controls.back().dead; }
    uint32_t here() const { return static_cast<uint32_t>(m_code.ins.size()); }
    void emit(uint32_t op, uint32_t a = 0, uint64_t b = 0) {
        if (live()) m_code.ins.push_back(Ins{op, a, b});
    }
    /// Something can jump to the next instruction, so it is not made one with
    /// the instruction before it.
    void barrier() { m_barrier = here(); }
    /// The last instruction, when it may still be made part of the next one.
    Ins* last(uint32_t back = 1) {
        return here() >= m_barrier + back ? &m_code.ins[here() - back] : nullptr;
    }
    bool last_is(uint32_t op, uint32_t back = 1) {
        const Ins* ins = last(back);
        return ins && ins->op == op;
    }

    /// `base` is the operation's form with both operands on the stack; the
    /// other four follow it.
    void emit_binary(uint32_t base) {
        if (!live()) return;
        uint32_t form = 0, a = 0;
        uint64_t b = 0;
        if (last_is(Const)) {
            form = 2;
            b = last()->b;
            m_code.ins.pop_back();
            if (last_is(LocalGet)) {
                form = 4;
                a = last()->a;
                m_code.ins.pop_back();
            }
        } else if (last_is(LocalGet)) {
            form = 1;
            a = last()->a;
            m_code.ins.pop_back();
            if (last_is(LocalGet)) {
                form = 3;
                b = a;
                a = last()->a;
                m_code.ins.pop_back();
            }
        }
        emit(base + form, a, b);
    }

    /// A jump taken when the condition on the stack is `sense`. The target is
    /// left open; what is returned names the operand it goes into.
    Patch emit_conditional_jump(bool sense) {
        while (last_is(I32Eqz)) {
            m_code.ins.pop_back();
            sense = !sense;
        }
        const Ins* compare = last();
        constexpr uint32_t kCompares = 10 * 5;
        if (compare && compare->op >= I32Eq_SS && compare->op < I32Eq_SS + kCompares) {
            static constexpr uint32_t kOpposite[10] = {1, 0, 8, 9, 6, 7, 4, 5, 2, 3};
            const Ins ins = *compare;
            const uint32_t form = (ins.op - I32Eq_SS) % 5;
            uint32_t which = (ins.op - I32Eq_SS) / 5;
            if (!sense) which = kOpposite[which];
            const uint64_t second = form == 1 ? ins.a : static_cast<uint32_t>(ins.b);
            m_code.ins.pop_back();
            emit(JumpI32Eq_SS + which * 5 + form, ins.a, second << 32);
            return Patch{here() - 1, true};
        }
        emit(sense ? JumpIf : JumpIfZero);
        return Patch{here() - 1, false};
    }

    void set_target(const Patch& patch, uint32_t target) {
        Ins& ins = m_code.ins[patch.at];
        if (patch.in_b) ins.b |= target;
        else ins.a = target;
    }
    void aim(const Patch& patch, Control& frame) {
        if (frame.kind == Kind::Loop) set_target(patch, frame.start);
        else frame.patches.push_back(patch);
    }

    /// The jump to `frame`, whose values are on the stack's top. `height` is
    /// how high the stack is with them. When nothing lies between them and
    /// where they go, they need not move.
    void emit_branch(Control& frame, size_t height) {
        if (!live()) return;
        const uint32_t arity = static_cast<uint32_t>(label_types(frame).size());
        if (height == frame.height + arity) emit(Jump);
        else emit(Branch, 0, branch_operand(frame, arity));
        aim(Patch{here() - 1, false}, frame);
    }
    uint64_t branch_operand(const Control& frame, uint32_t arity) const {
        return (static_cast<uint64_t>(arity) << 32) | (m_code.locals + frame.height);
    }

    // --- Instructions -----------------------------------------------------------

    void block_type(std::vector<ValType>& params, std::vector<ValType>& results) {
        const size_t at = m_reader.pos();
        const int64_t code = m_reader.s33("block type");
        if (code >= 0) {
            if (static_cast<uint64_t>(code) >= m_module.types.size()) {
                Reader::fail_at("block type index " + std::to_string(code) + " is not a signature definition", at);
            }
            const FuncType& type = m_module.types[static_cast<size_t>(code)];
            params = type.params;
            results = type.results;
            return;
        }
        if (code == -64) return;
        ValType type = ValType::Unknown;
        if (code < -64 || !Reader::to_value_type(static_cast<uint8_t>(code & 0x7F), type)) {
            Reader::fail_at("invalid block type " + std::to_string(code), at);
        }
        results.push_back(type);
    }

    uint32_t index(const char* what, size_t count) {
        const size_t at = m_reader.pos();
        const uint32_t value = m_reader.u32(what);
        if (value >= count) {
            Reader::fail_at(std::string(what) + " " + std::to_string(value) + " out of bounds (" +
                                std::to_string(count) + " entries)", at);
        }
        return value;
    }
    void need_memory() {
        if (m_module.memories.empty()) fail("memory index 0 exceeds number of declared memories (0)");
    }
    uint32_t memory_index() {
        const size_t at = m_reader.pos();
        const uint32_t value = m_reader.u32("memory index");
        if (value >= m_module.memories.size()) {
            Reader::fail_at("memory index " + std::to_string(value) + " exceeds number of declared memories (" +
                                std::to_string(m_module.memories.size()) + ")", at);
        }
        return value;
    }
    struct MemArg {
        uint32_t memory;
        uint32_t offset;
    };
    MemArg memarg(uint32_t largest) {
        const size_t at = m_reader.pos();
        uint32_t alignment = m_reader.u32("alignment");
        const bool has_memory = alignment >= 0x40 && alignment < 0x80;
        if (has_memory) alignment -= 0x40;
        if (alignment > largest) {
            Reader::fail_at("invalid alignment; expected maximum alignment is " + std::to_string(largest) +
                                ", actual alignment is " + std::to_string(alignment), at);
        }
        const uint32_t memory = has_memory ? memory_index() : (need_memory(), 0u);
        return MemArg{memory, m_reader.u32("offset")};
    }

    void unary(uint32_t op, ValType in, ValType out) {
        pop(in);
        push(out);
        emit(op);
    }
    void binary_stack(uint32_t op, ValType in, ValType out) {
        pop(in);
        pop(in);
        push(out);
        emit(op);
    }
    void binary(uint32_t base, ValType in, ValType out) {
        pop(in);
        pop(in);
        push(out);
        emit_binary(base);
    }
    void load(uint32_t base, uint32_t largest, ValType type) {
        const MemArg arg = memarg(largest);
        pop(ValType::I32);
        push(type);
        if (!live()) return;
        if (arg.memory != 0) {
            emit(base + 2, arg.memory, arg.offset);
        } else if (last_is(LocalGet)) {
            const uint32_t local = last()->a;
            m_code.ins.pop_back();
            emit(base + 1, local, arg.offset);
        } else {
            emit(base, 0, arg.offset);
        }
    }
    void store(uint32_t base, uint32_t largest, ValType type) {
        const MemArg arg = memarg(largest);
        pop(type);
        pop(ValType::I32);
        emit(arg.memory ? base + 1 : base, arg.memory, arg.offset);
    }
    void constant(ValType type, uint64_t value) {
        push(type);
        emit(Const, 0, value);
    }
    void call(const FuncType& type) {
        pop_all(type.params);
        push_all(type.results);
    }

    void end_block() {
        Control frame = pop_control();
        const bool emitting = !frame.dead;
        if (frame.kind == Kind::If) {
            if (frame.params != frame.results) {
                fail("type error in fallthru: an if without else has to have the types it starts with");
            }
            if (emitting && frame.has_else_patch) frame.patches.push_back(frame.else_patch);
        }
        for (const Patch& patch : frame.patches) set_target(patch, here());
        barrier();
        if (frame.kind == Kind::Function) {
            // Reached by falling off the end and by every branch to the
            // outermost label.
            m_code.ins.push_back(Ins{Return, m_code.results, 0});
            return;
        }
        push_all(frame.results);
    }

    void instruction() {
        m_at = m_reader.pos();
        const uint8_t opcode = m_reader.byte("opcode");
        switch (opcode) {
#define X(name, code, in, out, ctype, expression) \
            case code: m_name = #name; return binary(name##_SS, ValType::in, ValType::out);
            LITEBIRD_WASM_BINARY(X)
#undef X
#define X(name, code, in, out, ctype, expression) \
            case code: m_name = #name; return binary_stack(name, ValType::in, ValType::out);
            LITEBIRD_WASM_BINARY_STACK(X)
#undef X
#define X(name, code, in, out, ctype, expression) \
            case code: m_name = #name; return unary(name, ValType::in, ValType::out);
            LITEBIRD_WASM_UNARY(X)
#undef X
#define X(name, code, largest, type, memory, cell) \
            case code: m_name = #name; return load(name##_S, largest, ValType::type);
            LITEBIRD_WASM_LOAD(X)
#undef X
#define X(name, code, largest, type, memory) \
            case code: m_name = #name; return store(name, largest, ValType::type);
            LITEBIRD_WASM_STORE(X)
#undef X
            case 0x00:
                emit(Unreachable);
                set_unreachable();
                return;
            case 0x01: return;
            case 0x02:
            case 0x03:
            case 0x04: {
                m_name = opcode == 0x04 ? "if" : opcode == 0x03 ? "loop" : "block";
                std::vector<ValType> params, results;
                block_type(params, results);
                Patch else_patch{};
                const bool was_live = live();
                if (opcode == 0x04) {
                    pop(ValType::I32);
                    if (was_live) else_patch = emit_conditional_jump(false);
                }
                pop_all(params);
                push_control(opcode == 0x02 ? Kind::Block : opcode == 0x03 ? Kind::Loop : Kind::If,
                             std::move(params), std::move(results));
                if (opcode == 0x03) barrier();
                if (opcode == 0x04 && was_live) {
                    m_controls.back().has_else_patch = true;
                    m_controls.back().else_patch = else_patch;
                }
                return;
            }
            case 0x05: {
                m_name = "else";
                if (m_controls.back().kind != Kind::If) fail("else does not match an if");
                const bool falls_through = live();
                Control frame = pop_control();
                if (falls_through) {
                    m_code.ins.push_back(Ins{Jump, 0, 0});
                    frame.patches.push_back(Patch{here() - 1, false});
                }
                if (frame.has_else_patch) set_target(frame.else_patch, here());
                barrier();
                frame.kind = Kind::Else;
                frame.unreachable = false;
                frame.has_else_patch = false;
                m_controls.push_back(std::move(frame));
                push_all(m_controls.back().params);
                return;
            }
            case 0x0B:
                m_name = "end";
                return end_block();
            case 0x0C: {
                m_name = "br";
                Control& frame = control(m_reader.u32("branch depth"));
                const size_t height = m_operands.size();
                pop_all(label_types(frame));
                emit_branch(frame, height);
                set_unreachable();
                return;
            }
            case 0x0D: {
                m_name = "br_if";
                Control& frame = control(m_reader.u32("branch depth"));
                pop(ValType::I32);
                const size_t height = m_operands.size();
                const std::vector<ValType> types = label_types(frame);
                pop_all(types);
                push_all(types);
                if (!live()) return;
                const uint32_t arity = static_cast<uint32_t>(types.size());
                if (height == frame.height + arity) {
                    aim(emit_conditional_jump(true), frame);
                } else {
                    emit(BranchIf, 0, branch_operand(frame, arity));
                    aim(Patch{here() - 1, false}, frame);
                }
                return;
            }
            case 0x0E: return branch_table();
            case 0x0F: {
                m_name = "return";
                pop_all(m_type.results);
                emit(Return, m_code.results);
                set_unreachable();
                return;
            }
            case 0x10: {
                m_name = "call";
                const uint32_t function = index("function index", m_module.functions.size());
                call(m_module.types[m_module.functions[function]]);
                emit(Call, function);
                return;
            }
            case 0x11: {
                m_name = "call_indirect";
                const uint32_t type = index("type index", m_module.types.size());
                const uint32_t table = index("table index", m_module.tables.size());
                if (m_module.tables[table].element != ValType::FuncRef) fail("call_indirect: a table of externref cannot be called through");
                pop(ValType::I32);
                call(m_module.types[type]);
                emit(CallIndirect, table, type);
                return;
            }
            case 0x12: {
                // return_call: the callee's results are the function's, and its
                // frame replaces ours. The proposal requires them to be equal
                // as types, not merely as counts.
                m_name = "return_call";
                const uint32_t function = index("function index", m_module.functions.size());
                const FuncType& type = m_module.types[m_module.functions[function]];
                if (type.results != m_type.results) fail("return_call: the callee's results are not the function's");
                call(type);
                pop_all(m_type.results);
                emit(ReturnCall, function);
                set_unreachable();
                return;
            }
            case 0x13: {
                m_name = "return_call_indirect";
                const uint32_t type = index("type index", m_module.types.size());
                const uint32_t table = index("table index", m_module.tables.size());
                if (m_module.tables[table].element != ValType::FuncRef) fail("return_call_indirect: a table of externref cannot be called through");
                if (m_module.types[type].results != m_type.results) fail("return_call_indirect: the callee's results are not the function's");
                pop(ValType::I32);
                call(m_module.types[type]);
                pop_all(m_type.results);
                emit(ReturnCallIndirect, table, type);
                set_unreachable();
                return;
            }
            case 0x1A:
                m_name = "drop";
                pop();
                emit(Drop);
                return;
            case 0x1B: {
                m_name = "select";
                pop(ValType::I32);
                const ValType second = pop();
                const ValType first = pop();
                if (is_ref(second) || is_ref(first)) fail("select without type is restricted to number types");
                if (first != second && first != ValType::Unknown && second != ValType::Unknown) {
                    fail(std::string("select expected type ") + type_name(first) + ", found type " + type_name(second));
                }
                push(first == ValType::Unknown ? second : first);
                emit(Select);
                return;
            }
            case 0x1C: {
                m_name = "select";
                const uint32_t count = m_reader.u32("number of select types");
                if (count != 1) fail("Invalid number of types. Select accepts exactly one type");
                const ValType type = m_reader.value_type();
                pop(ValType::I32);
                pop(type);
                pop(type);
                push(type);
                emit(Select);
                return;
            }
            case 0x20: {
                m_name = "local.get";
                const uint32_t local = index("local index", m_locals.size());
                push(m_locals[local]);
                emit(LocalGet, local);
                return;
            }
            case 0x21: {
                m_name = "local.set";
                const uint32_t local = index("local index", m_locals.size());
                pop(m_locals[local]);
                if (!live()) return;
                if (last_is(LocalGet)) {
                    const uint32_t from = last()->a;
                    m_code.ins.pop_back();
                    emit(LocalCopy, local, from);
                } else if (last_is(Const)) {
                    const uint64_t value = last()->b;
                    m_code.ins.pop_back();
                    emit(LocalConst, local, value);
                } else {
                    emit(LocalSet, local);
                }
                return;
            }
            case 0x22: {
                m_name = "local.tee";
                const uint32_t local = index("local index", m_locals.size());
                pop(m_locals[local]);
                push(m_locals[local]);
                emit(LocalTee, local);
                return;
            }
            case 0x23: {
                m_name = "global.get";
                const uint32_t global = index("global index", m_module.globals.size());
                push(m_module.globals[global].type);
                emit(GlobalGet, global);
                return;
            }
            case 0x24: {
                m_name = "global.set";
                const uint32_t global = index("global index", m_module.globals.size());
                if (!m_module.globals[global].is_mutable) fail("immutable global #" + std::to_string(global) + " cannot be assigned");
                pop(m_module.globals[global].type);
                emit(GlobalSet, global);
                return;
            }
            case 0x25: {
                m_name = "table.get";
                const uint32_t table = index("table index", m_module.tables.size());
                pop(ValType::I32);
                push(m_module.tables[table].element);
                emit(TableGet, table);
                return;
            }
            case 0x26: {
                m_name = "table.set";
                const uint32_t table = index("table index", m_module.tables.size());
                pop(m_module.tables[table].element);
                pop(ValType::I32);
                emit(TableSet, table);
                return;
            }
            case 0x3F:
            case 0x40: {
                m_name = opcode == 0x3F ? "memory.size" : "memory.grow";
                const uint32_t memory = memory_index();
                if (opcode == 0x40) pop(ValType::I32);
                push(ValType::I32);
                emit(opcode == 0x3F ? MemorySize : MemoryGrow, memory);
                return;
            }
            case 0x41: return constant(ValType::I32, static_cast<uint32_t>(m_reader.s32("immi32")));
            case 0x42: return constant(ValType::I64, static_cast<uint64_t>(m_reader.s64("immi64")));
            case 0x43: return constant(ValType::F32, m_reader.fixed<uint32_t>("immf32"));
            case 0x44: return constant(ValType::F64, m_reader.fixed<uint64_t>("immf64"));
            case 0xD0: {
                m_name = "ref.null";
                return constant(m_reader.reference_type(), 0);
            }
            case 0xD1: {
                m_name = "ref.is_null";
                const ValType type = pop();
                if (type != ValType::Unknown && !is_ref(type)) {
                    fail(std::string("ref.is_null expected reference type, found ") + type_name(type));
                }
                push(ValType::I32);
                emit(RefIsNull);
                return;
            }
            case 0xD2: {
                m_name = "ref.func";
                const uint32_t function = index("function index", m_module.functions.size());
                if (!m_context.declared.count(function)) fail("undeclared reference to function #" + std::to_string(function));
                push(ValType::FuncRef);
                emit(RefFunc, function);
                return;
            }
            case 0xFC: return prefixed();
            case 0xFD: fail("vector instructions are not supported");
            default: fail("invalid opcode 0x" + hex_byte(opcode));
        }
    }

    void prefixed() {
        const uint32_t opcode = m_reader.u32("prefixed opcode index");
        const auto pop_three = [this] {
            pop(ValType::I32);
            pop(ValType::I32);
            pop(ValType::I32);
        };
        const auto data_index = [this] {
            const size_t at = m_reader.pos();
            const uint32_t segment = m_reader.u32("data segment index");
            if (!m_context.has_data_count) Reader::fail_at("data count section required", at);
            if (segment >= m_context.data_count) Reader::fail_at("invalid data segment index: " + std::to_string(segment), at);
            return segment;
        };
        switch (opcode) {
#define X(name, code, in, out, ctype, expression) \
            case code: m_name = #name; return unary(name, ValType::in, ValType::out);
            LITEBIRD_WASM_UNARY_FC(X)
#undef X
            case 8: {
                m_name = "memory.init";
                const uint32_t segment = data_index();
                const uint32_t memory = memory_index();
                pop_three();
                emit(MemoryInit, memory, segment);
                return;
            }
            case 9:
                m_name = "data.drop";
                emit(DataDrop, data_index());
                return;
            case 10: {
                m_name = "memory.copy";
                const uint32_t to = memory_index();
                const uint32_t from = memory_index();
                pop_three();
                emit(MemoryCopy, to, from);
                return;
            }
            case 11: {
                m_name = "memory.fill";
                const uint32_t memory = memory_index();
                pop_three();
                emit(MemoryFill, memory);
                return;
            }
            case 12: {
                m_name = "table.init";
                const uint32_t segment = index("element segment index", m_module.elements.size());
                const uint32_t table = index("table index", m_module.tables.size());
                if (m_module.elements[segment].type != m_module.tables[table].element) {
                    fail("table.init: the segment's type is not the table's");
                }
                pop_three();
                emit(TableInit, table, segment);
                return;
            }
            case 13:
                m_name = "elem.drop";
                emit(ElemDrop, index("element segment index", m_module.elements.size()));
                return;
            case 14: {
                m_name = "table.copy";
                const uint32_t to = index("table index", m_module.tables.size());
                const uint32_t from = index("table index", m_module.tables.size());
                if (m_module.tables[to].element != m_module.tables[from].element) {
                    fail("table.copy: the two tables' types differ");
                }
                pop_three();
                emit(TableCopy, to, from);
                return;
            }
            case 15: {
                m_name = "table.grow";
                const uint32_t table = index("table index", m_module.tables.size());
                pop(ValType::I32);
                pop(m_module.tables[table].element);
                push(ValType::I32);
                emit(TableGrow, table);
                return;
            }
            case 16: {
                m_name = "table.size";
                const uint32_t table = index("table index", m_module.tables.size());
                push(ValType::I32);
                emit(TableSize, table);
                return;
            }
            case 17: {
                m_name = "table.fill";
                const uint32_t table = index("table index", m_module.tables.size());
                pop(ValType::I32);
                pop(m_module.tables[table].element);
                pop(ValType::I32);
                emit(TableFill, table);
                return;
            }
            default: fail("invalid numeric opcode 0xfc" + hex_byte(static_cast<uint8_t>(opcode)));
        }
    }

    void branch_table() {
        m_name = "br_table";
        const size_t at = m_reader.pos();
        const uint32_t count = m_reader.u32("table count");
        if (count > m_reader.left()) Reader::fail_at("br_table: more targets than bytes left", at);
        std::vector<uint32_t> depths(static_cast<size_t>(count) + 1);
        for (uint32_t& depth : depths) depth = m_reader.u32("branch depth");
        pop(ValType::I32);
        const size_t height = m_operands.size();
        const size_t arity = label_types(control(depths.back())).size();
        // Every target takes the same number of values, each of which has to
        // be of the type that target wants; the default one is done last.
        for (const uint32_t depth : depths) {
            const std::vector<ValType>& types = label_types(control(depth));
            if (types.size() != arity) fail("br_table: label arity inconsistent with previous " + std::to_string(arity));
            std::vector<ValType> popped;
            for (size_t i = types.size(); i-- > 0;) popped.push_back(pop(types[i]));
            for (size_t i = popped.size(); i-- > 0;) push(popped[i]);
        }
        emit(BranchTable, count);
        for (const uint32_t depth : depths) emit_branch(control(depth), height);
        pop_all(label_types(control(depths.back())));
        set_unreachable();
    }

    Context& m_context;
    Module& m_module;
    Reader& m_reader;
    const FuncType& m_type;
    Code& m_code;
    std::vector<ValType> m_locals;
    std::vector<ValType> m_operands;
    std::vector<Control> m_controls;
    uint32_t m_max_height{0};
    uint32_t m_barrier{0};
    size_t m_at{0};
    std::string m_name;
};

// ---------------------------------------------------------------------------
// The module around them
// ---------------------------------------------------------------------------

class ModuleDecoder {
public:
    ModuleDecoder(const uint8_t* bytes, size_t size)
        : m_module(std::make_shared<Module>()), m_context{*m_module, {}}, m_reader(bytes, 0, size), m_size(size) {}

    std::shared_ptr<const Module> run() {
        if (m_size == 0) Reader::fail_at("BufferSource argument is empty", 0);
        header(0, 0x6D736100u, "magic word");
        header(4, 1, "version");
        int previous = 0;
        while (!m_reader.done()) {
            const size_t at = m_reader.pos();
            const uint8_t id = m_reader.byte("section kind");
            const uint32_t size = m_reader.u32("section length");
            const size_t start = m_reader.pos();
            if (size > m_reader.left()) {
                Reader::fail_at("section (code " + std::to_string(id) + ") extends past end of the module (length " +
                                    std::to_string(size) + ", remaining bytes " + std::to_string(m_reader.left()) + ")", start);
            }
            Reader section(m_reader.bytes(), start, start + size);
            if (id == 0) {
                std::string name = section.name("section name");
                m_module->custom_sections.emplace_back(
                    std::move(name), std::string(reinterpret_cast<const char*>(section.here()), section.left()));
            } else {
                const int rank = order_of(id);
                if (rank == 0) Reader::fail_at("unknown section code #0x" + hex_byte(id), at);
                if (rank <= previous) Reader::fail_at("unexpected section <" + section_name(id) + ">", at);
                previous = rank;
                decode(id, section);
                if (!section.done()) {
                    Reader::fail_at("section was shorter than expected size (" + std::to_string(size) +
                                        " bytes expected, " + std::to_string(section.pos() - start) + " decoded)", section.pos());
                }
            }
            m_reader.skip(size, "section");
        }
        const size_t defined = m_module->functions.size() - m_module->imported_functions;
        if (m_module->code.size() != defined) {
            m_reader.fail("function count is " + std::to_string(defined) + ", but code section is absent");
        }
        if (m_context.has_data_count && m_module->data.size() != m_context.data_count) {
            m_reader.fail("data segments count " + std::to_string(m_module->data.size()) + " mismatch (" +
                          std::to_string(m_context.data_count) + " expected)");
        }
        return m_module;
    }

private:
    void header(size_t at, uint32_t expected, const char* what) {
        const auto text = [](uint32_t word) {
            std::string out;
            for (int i = 0; i < 4; ++i) {
                if (i) out += ' ';
                out += hex_byte(static_cast<uint8_t>(word >> (8 * i)));
            }
            return out;
        };
        if (m_reader.left() < 4) {
            m_reader.fail("expected 4 bytes, fell off end");
        }
        const uint32_t word = m_reader.fixed<uint32_t>(what);
        if (word != expected) {
            Reader::fail_at(std::string("expected ") + what + " " + text(expected) + ", found " + text(word), at);
        }
    }

    // The data count comes before the code, whatever its number says.
    static int order_of(uint8_t id) {
        static constexpr int kOrder[13] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 10};
        return id < 13 ? kOrder[id] : 0;
    }
    static std::string section_name(uint8_t id) {
        static const char* const kNames[13] = {"Custom", "Type", "Import", "Function", "Table", "Memory", "Global",
                                               "Export", "Start", "Element", "Code", "Data", "DataCount"};
        return kNames[id];
    }

    void decode(uint8_t id, Reader& in) {
        switch (id) {
            case 1: return types(in);
            case 2: return imports(in);
            case 3: return functions(in);
            case 4: return tables(in);
            case 5: return memories(in);
            case 6: return globals(in);
            case 7: return exports(in);
            case 8: return start(in);
            case 9: return elements(in);
            case 10: return code(in);
            case 11: return data(in);
            case 12:
                m_context.has_data_count = true;
                m_context.data_count = in.count("data segments count", kMaxDataSegments);
                return;
            default: return;
        }
    }

    void types(Reader& in) {
        const uint32_t count = in.count("types count", kMaxTypes);
        for (uint32_t i = 0; i < count; ++i) {
            const size_t at = in.pos();
            const uint8_t form = in.byte("type kind");
            if (form != 0x60) Reader::fail_at("unknown type form: " + std::to_string(form) + ", expected 0x60", at);
            FuncType type;
            const uint32_t params = in.count("param count", kMaxParams);
            for (uint32_t p = 0; p < params; ++p) type.params.push_back(in.value_type());
            const uint32_t results = in.count("return count", kMaxResults);
            for (uint32_t r = 0; r < results; ++r) type.results.push_back(in.value_type());
            m_module->types.push_back(std::move(type));
        }
    }

    uint32_t type_index(Reader& in) {
        const size_t at = in.pos();
        const uint32_t index = in.u32("signature index");
        if (index >= m_module->types.size()) {
            Reader::fail_at("no signature at index " + std::to_string(index) + " (" +
                                std::to_string(m_module->types.size()) + " types)", at);
        }
        return index;
    }

    Limits limits(Reader& in, const char* what, uint64_t most) {
        const size_t at = in.pos();
        const uint8_t flags = in.byte("flags");
        if (flags > 1) Reader::fail_at(std::string("invalid ") + what + " limits flags 0x" + hex_byte(flags), at);
        Limits out;
        const size_t min_at = in.pos();
        out.min = in.u32("initial size");
        if (out.min > most) {
            Reader::fail_at(std::string("initial ") + what + " size (" + std::to_string(out.min) +
                                ") is larger than implementation limit (" + std::to_string(most) + ")", min_at);
        }
        if (flags & 1) {
            const size_t max_at = in.pos();
            out.has_max = true;
            out.max = in.u32("maximum size");
            if (what[0] == 'm' && out.max > most) {
                Reader::fail_at(std::string("maximum ") + what + " size (" + std::to_string(out.max) +
                                    ") is larger than implementation limit (" + std::to_string(most) + ")", max_at);
            }
            if (out.max < out.min) {
                Reader::fail_at(std::string("maximum ") + what + " size (" + std::to_string(out.max) +
                                    ") is lower than the minimum (" + std::to_string(out.min) + ")", max_at);
            }
        }
        return out;
    }
    TableType table_type(Reader& in) {
        TableType type;
        type.element = in.reference_type();
        type.limits = limits(in, "table", kMaxTableSize);
        return type;
    }
    Limits memory_type(Reader& in) { return limits(in, "memory", kMaxPages); }
    GlobalType global_type(Reader& in) {
        GlobalType type;
        type.type = in.value_type();
        const size_t at = in.pos();
        const uint8_t mutability = in.byte("mutability");
        if (mutability > 1) Reader::fail_at("invalid mutability bit 0x" + hex_byte(mutability), at);
        type.is_mutable = mutability == 1;
        return type;
    }
    void add_memory(const Limits& type, size_t at) {
        if (m_module->memories.size() >= kMaxMemories) {
            Reader::fail_at("Exceeding maximum number of memories (" + std::to_string(kMaxMemories) + ")", at);
        }
        m_module->memories.push_back(type);
    }

    void imports(Reader& in) {
        const uint32_t count = in.count("imports count", kMaxImports);
        for (uint32_t i = 0; i < count; ++i) {
            Import import;
            import.module = in.name("module name");
            import.name = in.name("field name");
            const size_t at = in.pos();
            const uint8_t kind = in.byte("kind");
            if (kind > 3) Reader::fail_at("unknown import desc code 0x" + hex_byte(kind), at);
            import.kind = static_cast<ExternKind>(kind);
            switch (import.kind) {
                case ExternKind::Func:
                    import.type_index = type_index(in);
                    m_module->functions.push_back(import.type_index);
                    ++m_module->imported_functions;
                    break;
                case ExternKind::Table:
                    import.table = table_type(in);
                    m_module->tables.push_back(import.table);
                    ++m_module->imported_tables;
                    break;
                case ExternKind::Memory:
                    import.memory = memory_type(in);
                    add_memory(import.memory, at);
                    ++m_module->imported_memories;
                    break;
                case ExternKind::Global:
                    import.global = global_type(in);
                    m_module->globals.push_back(import.global);
                    ++m_module->imported_globals;
                    break;
            }
            m_module->imports.push_back(std::move(import));
        }
    }

    void functions(Reader& in) {
        const uint32_t count = in.count("functions count", kMaxFunctions);
        for (uint32_t i = 0; i < count; ++i) m_module->functions.push_back(type_index(in));
    }
    void tables(Reader& in) {
        const uint32_t count = in.count("table count", kMaxTables);
        for (uint32_t i = 0; i < count; ++i) m_module->tables.push_back(table_type(in));
    }
    void memories(Reader& in) {
        const uint32_t count = in.count("memory count", kMaxMemories);
        for (uint32_t i = 0; i < count; ++i) {
            const size_t at = in.pos();
            add_memory(memory_type(in), at);
        }
    }
    void globals(Reader& in) {
        const uint32_t count = in.count("globals count", kMaxGlobals);
        for (uint32_t i = 0; i < count; ++i) {
            const GlobalType type = global_type(in);
            // It may name the globals before it, and not itself.
            m_module->global_inits.push_back(constant_expression(in, type.type));
            m_module->globals.push_back(type);
        }
    }

    ConstExpr constant_expression(Reader& in, ValType expected) {
        ConstExpr out;
        std::vector<ValType> stack;
        const auto binary = [&](ValType type, ConstIns::Kind kind, size_t at) {
            if (stack.size() < 2 || stack.back() != type || stack[stack.size() - 2] != type) {
                Reader::fail_at(std::string("type error in constant expression: expected two of ") + type_name(type), at);
            }
            stack.pop_back();
            out.push_back({kind, 0});
        };
        for (;;) {
            const size_t at = in.pos();
            const uint8_t opcode = in.byte("opcode");
            switch (opcode) {
                case 0x41: stack.push_back(ValType::I32); out.push_back({ConstIns::Const, static_cast<uint32_t>(in.s32("immi32"))}); break;
                case 0x42: stack.push_back(ValType::I64); out.push_back({ConstIns::Const, static_cast<uint64_t>(in.s64("immi64"))}); break;
                case 0x43: stack.push_back(ValType::F32); out.push_back({ConstIns::Const, in.fixed<uint32_t>("immf32")}); break;
                case 0x44: stack.push_back(ValType::F64); out.push_back({ConstIns::Const, in.fixed<uint64_t>("immf64")}); break;
                case 0xD0: stack.push_back(in.reference_type()); out.push_back({ConstIns::Const, 0}); break;
                case 0x6A: binary(ValType::I32, ConstIns::I32Add, at); break;
                case 0x6B: binary(ValType::I32, ConstIns::I32Sub, at); break;
                case 0x6C: binary(ValType::I32, ConstIns::I32Mul, at); break;
                case 0x7C: binary(ValType::I64, ConstIns::I64Add, at); break;
                case 0x7D: binary(ValType::I64, ConstIns::I64Sub, at); break;
                case 0x7E: binary(ValType::I64, ConstIns::I64Mul, at); break;
                case 0x23: {
                    const uint32_t index = in.u32("global index");
                    if (index >= m_module->globals.size()) Reader::fail_at("Invalid global index: " + std::to_string(index), at + 1);
                    if (m_module->globals[index].is_mutable) {
                        Reader::fail_at("mutable globals cannot be used in constant expressions", at + 1);
                    }
                    stack.push_back(m_module->globals[index].type);
                    out.push_back({ConstIns::GlobalGet, index});
                    break;
                }
                case 0xD2: {
                    const uint32_t index = function_index(in);
                    m_context.declared.insert(index);
                    stack.push_back(ValType::FuncRef);
                    out.push_back({ConstIns::RefFunc, index});
                    break;
                }
                case 0x0B:
                    if (stack.size() != 1) {
                        Reader::fail_at("expected 1 elements on the stack for constant expression, found " +
                                            std::to_string(stack.size()), at);
                    }
                    if (stack[0] != expected) {
                        Reader::fail_at(std::string("type error in constant expression[0] (expected ") + type_name(expected) +
                                            ", got " + type_name(stack[0]) + ")", at);
                    }
                    return out;
                default:
                    Reader::fail_at("opcode 0x" + hex_byte(opcode) + " is not allowed in constant expressions", at);
            }
        }
    }

    uint32_t function_index(Reader& in) {
        const size_t at = in.pos();
        const uint32_t index = in.u32("function index");
        if (index >= m_module->functions.size()) {
            Reader::fail_at("function index " + std::to_string(index) + " out of bounds (" +
                                std::to_string(m_module->functions.size()) + " entries)", at);
        }
        return index;
    }

    void exports(Reader& in) {
        const uint32_t count = in.count("exports count", kMaxExports);
        std::unordered_set<std::string> names;
        for (uint32_t i = 0; i < count; ++i) {
            const size_t name_at = in.pos();
            Export item;
            item.name = in.name("field name");
            const size_t at = in.pos();
            const uint8_t kind = in.byte("kind");
            if (kind > 3) Reader::fail_at("invalid export kind 0x" + hex_byte(kind), at);
            item.kind = static_cast<ExternKind>(kind);
            const size_t index_at = in.pos();
            if (item.kind == ExternKind::Func) {
                item.index = function_index(in);
                m_context.declared.insert(item.index);
            } else {
                item.index = in.u32("item index");
                const size_t bound = item.kind == ExternKind::Table ? m_module->tables.size()
                                     : item.kind == ExternKind::Memory ? m_module->memories.size()
                                                                       : m_module->globals.size();
                if (item.index >= bound) {
                    Reader::fail_at("export index " + std::to_string(item.index) + " out of bounds (" +
                                        std::to_string(bound) + " entries)", index_at);
                }
            }
            if (!names.insert(item.name).second) Reader::fail_at("Duplicate export name '" + item.name + "'", name_at);
            m_module->exports.push_back(std::move(item));
        }
    }

    void start(Reader& in) {
        const size_t at = in.pos();
        const uint32_t index = function_index(in);
        const FuncType& type = m_module->types[m_module->functions[index]];
        if (!type.params.empty() || !type.results.empty()) {
            Reader::fail_at("invalid start function: non-zero parameter or return count", at);
        }
        m_module->has_start = true;
        m_module->start = index;
    }

    void elements(Reader& in) {
        const uint32_t count = in.count("segment count", kMaxElementSegments);
        for (uint32_t i = 0; i < count; ++i) {
            // Bit 0: passive or declarative; bit 1: a table index (or, without
            // a table, declarative); bit 2: expressions rather than indices.
            const size_t at = in.pos();
            const uint32_t flags = in.u32("flag");
            if (flags > 7) Reader::fail_at("illegal flag value " + std::to_string(flags), at);
            ElementSegment segment;
            const bool expressions = flags & 4;
            segment.mode = !(flags & 1) ? ElementSegment::Active
                           : (flags & 2) ? ElementSegment::Declarative : ElementSegment::Passive;
            if (segment.mode == ElementSegment::Active) {
                const size_t table_at = in.pos();
                if (flags & 2) segment.table = in.u32("table index");
                if (segment.table >= m_module->tables.size()) {
                    Reader::fail_at("out of bounds table index " + std::to_string(segment.table), table_at);
                }
                segment.offset = constant_expression(in, ValType::I32);
            }
            if (flags & 3) {
                const size_t type_at = in.pos();
                if (expressions) segment.type = in.reference_type();
                else if (in.byte("element kind") != 0) Reader::fail_at("illegal element kind. Must be 0x00", type_at);
            }
            if (segment.mode == ElementSegment::Active && m_module->tables[segment.table].element != segment.type) {
                Reader::fail_at(std::string("Element segment of type ") + type_name(segment.type) +
                                    " is not a subtype of referenced table " + std::to_string(segment.table), at);
            }
            const uint32_t items = in.count("number of elements", kMaxTableSize);
            for (uint32_t item = 0; item < items; ++item) {
                if (expressions) {
                    segment.items.push_back(constant_expression(in, segment.type));
                } else {
                    const uint32_t index = function_index(in);
                    m_context.declared.insert(index);
                    segment.items.push_back({{ConstIns::RefFunc, index}});
                }
            }
            m_module->elements.push_back(std::move(segment));
        }
    }

    void code(Reader& in) {
        const uint32_t count = in.u32("functions count");
        const size_t defined = m_module->functions.size() - m_module->imported_functions;
        if (count != defined) {
            in.fail("function body count " + std::to_string(count) + " mismatch (" + std::to_string(defined) + " expected)");
        }
        m_module->code.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t size = in.count("body size", kMaxFunctionSize);
            const size_t start = in.pos();
            in.skip(size, "function body");
            Reader body(in.bytes(), start, start + size);
            const uint32_t index = m_module->imported_functions + i;
            try {
                FunctionCompiler(m_context, body, m_module->types[m_module->functions[index]], m_module->code[i]).run();
            } catch (CompileFailure& failure) {
                failure.message = "Compiling function #" + std::to_string(index) + function_label(index) +
                                  " failed: " + failure.message;
                throw;
            }
        }
    }
    std::string function_label(uint32_t index) const {
        for (const Export& item : m_module->exports) {
            if (item.kind == ExternKind::Func && item.index == index) return ":\"" + item.name + "\"";
        }
        return "";
    }

    void data(Reader& in) {
        const uint32_t count = in.count("data segments count", kMaxDataSegments);
        for (uint32_t i = 0; i < count; ++i) {
            const size_t at = in.pos();
            const uint32_t flags = in.u32("flag");
            if (flags > 2) Reader::fail_at("illegal flag value " + std::to_string(flags), at);
            DataSegment segment;
            segment.active = flags != 1;
            if (segment.active) {
                const uint32_t memory = flags == 2 ? in.u32("memory index") : 0;
                if (memory >= m_module->memories.size()) {
                    Reader::fail_at("invalid memory index " + std::to_string(memory) + " for data segment (having " +
                                        std::to_string(m_module->memories.size()) + " memories)", at);
                }
                segment.memory = memory;
                segment.offset = constant_expression(in, ValType::I32);
            }
            segment.bytes = in.string("source size");
            m_module->data.push_back(std::move(segment));
        }
    }

    std::shared_ptr<Module> m_module;
    Context m_context;
    Reader m_reader;
    size_t m_size;
};

}  // namespace

std::shared_ptr<const Module> compile(const uint8_t* bytes, size_t size) {
    return ModuleDecoder(bytes, size).run();
}

}  // namespace litebird::wasm
