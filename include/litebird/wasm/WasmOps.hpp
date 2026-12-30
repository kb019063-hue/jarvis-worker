#pragma once

// The operations of the internal code, and what each numeric one computes.
// The validator (WasmModule.cpp) reads the types out of these lists and the
// interpreter (WasmInstance.cpp) the expressions, so that an instruction is
// written down once.
//
// An instruction with two operands exists five times, by where they come
// from: S is the stack, L a local, C a constant. `local.get 0; i32.const 1;
// i32.add` is one `I32Add_LC`.

#include <cstdint>

// name, opcode, operand type, result type, C type of an operand, expression
#define LITEBIRD_WASM_I32_COMPARE(X) \
    X(I32Eq, 0x46, I32, I32, uint32_t, x == y) \
    X(I32Ne, 0x47, I32, I32, uint32_t, x != y) \
    X(I32LtS, 0x48, I32, I32, int32_t, x < y) \
    X(I32LtU, 0x49, I32, I32, uint32_t, x < y) \
    X(I32GtS, 0x4A, I32, I32, int32_t, x > y) \
    X(I32GtU, 0x4B, I32, I32, uint32_t, x > y) \
    X(I32LeS, 0x4C, I32, I32, int32_t, x <= y) \
    X(I32LeU, 0x4D, I32, I32, uint32_t, x <= y) \
    X(I32GeS, 0x4E, I32, I32, int32_t, x >= y) \
    X(I32GeU, 0x4F, I32, I32, uint32_t, x >= y)

#define LITEBIRD_WASM_BINARY(X) \
    LITEBIRD_WASM_I32_COMPARE(X) \
    X(I64Eq, 0x51, I64, I32, uint64_t, x == y) \
    X(I64Ne, 0x52, I64, I32, uint64_t, x != y) \
    X(I64LtS, 0x53, I64, I32, int64_t, x < y) \
    X(I64LtU, 0x54, I64, I32, uint64_t, x < y) \
    X(I64GtS, 0x55, I64, I32, int64_t, x > y) \
    X(I64GtU, 0x56, I64, I32, uint64_t, x > y) \
    X(I64LeS, 0x57, I64, I32, int64_t, x <= y) \
    X(I64LeU, 0x58, I64, I32, uint64_t, x <= y) \
    X(I64GeS, 0x59, I64, I32, int64_t, x >= y) \
    X(I64GeU, 0x5A, I64, I32, uint64_t, x >= y) \
    X(F32Eq, 0x5B, F32, I32, float, x == y) \
    X(F32Ne, 0x5C, F32, I32, float, x != y) \
    X(F32Lt, 0x5D, F32, I32, float, x < y) \
    X(F32Gt, 0x5E, F32, I32, float, x > y) \
    X(F32Le, 0x5F, F32, I32, float, x <= y) \
    X(F32Ge, 0x60, F32, I32, float, x >= y) \
    X(F64Eq, 0x61, F64, I32, double, x == y) \
    X(F64Ne, 0x62, F64, I32, double, x != y) \
    X(F64Lt, 0x63, F64, I32, double, x < y) \
    X(F64Gt, 0x64, F64, I32, double, x > y) \
    X(F64Le, 0x65, F64, I32, double, x <= y) \
    X(F64Ge, 0x66, F64, I32, double, x >= y) \
    X(I32Add, 0x6A, I32, I32, uint32_t, x + y) \
    X(I32Sub, 0x6B, I32, I32, uint32_t, x - y) \
    X(I32Mul, 0x6C, I32, I32, uint32_t, x * y) \
    X(I32And, 0x71, I32, I32, uint32_t, x & y) \
    X(I32Or, 0x72, I32, I32, uint32_t, x | y) \
    X(I32Xor, 0x73, I32, I32, uint32_t, x ^ y) \
    X(I32Shl, 0x74, I32, I32, uint32_t, x << (y & 31)) \
    X(I32ShrS, 0x75, I32, I32, int32_t, x >> (y & 31)) \
    X(I32ShrU, 0x76, I32, I32, uint32_t, x >> (y & 31)) \
    X(I32Rotl, 0x77, I32, I32, uint32_t, std::rotl(x, static_cast<int>(y & 31))) \
    X(I32Rotr, 0x78, I32, I32, uint32_t, std::rotr(x, static_cast<int>(y & 31))) \
    X(I64Add, 0x7C, I64, I64, uint64_t, x + y) \
    X(I64Sub, 0x7D, I64, I64, uint64_t, x - y) \
    X(I64Mul, 0x7E, I64, I64, uint64_t, x * y) \
    X(I64And, 0x83, I64, I64, uint64_t, x & y) \
    X(I64Or, 0x84, I64, I64, uint64_t, x | y) \
    X(I64Xor, 0x85, I64, I64, uint64_t, x ^ y) \
    X(I64Shl, 0x86, I64, I64, uint64_t, x << (y & 63)) \
    X(I64ShrS, 0x87, I64, I64, int64_t, x >> (y & 63)) \
    X(I64ShrU, 0x88, I64, I64, uint64_t, x >> (y & 63)) \
    X(I64Rotl, 0x89, I64, I64, uint64_t, std::rotl(x, static_cast<int>(y & 63))) \
    X(I64Rotr, 0x8A, I64, I64, uint64_t, std::rotr(x, static_cast<int>(y & 63))) \
    X(F32Add, 0x92, F32, F32, float, x + y) \
    X(F32Sub, 0x93, F32, F32, float, x - y) \
    X(F32Mul, 0x94, F32, F32, float, x * y) \
    X(F32Div, 0x95, F32, F32, float, x / y) \
    X(F32Min, 0x96, F32, F32, float, float_min(x, y)) \
    X(F32Max, 0x97, F32, F32, float, float_max(x, y)) \
    X(F64Add, 0xA0, F64, F64, double, x + y) \
    X(F64Sub, 0xA1, F64, F64, double, x - y) \
    X(F64Mul, 0xA2, F64, F64, double, x * y) \
    X(F64Div, 0xA3, F64, F64, double, x / y) \
    X(F64Min, 0xA4, F64, F64, double, float_min(x, y)) \
    X(F64Max, 0xA5, F64, F64, double, float_max(x, y))

// The ones that only have the form on the stack. `copysign`, `abs`, `neg` and
// the reinterpretations work on the bits: a NaN keeps every one of its own.
#define LITEBIRD_WASM_BINARY_STACK(X) \
    X(I32DivS, 0x6D, I32, I32, int32_t, divide_signed(x, y)) \
    X(I32DivU, 0x6E, I32, I32, uint32_t, divide_unsigned(x, y)) \
    X(I32RemS, 0x6F, I32, I32, int32_t, remainder_signed(x, y)) \
    X(I32RemU, 0x70, I32, I32, uint32_t, remainder_unsigned(x, y)) \
    X(I64DivS, 0x7F, I64, I64, int64_t, divide_signed(x, y)) \
    X(I64DivU, 0x80, I64, I64, uint64_t, divide_unsigned(x, y)) \
    X(I64RemS, 0x81, I64, I64, int64_t, remainder_signed(x, y)) \
    X(I64RemU, 0x82, I64, I64, uint64_t, remainder_unsigned(x, y)) \
    X(F32Copysign, 0x98, F32, F32, uint32_t, (x & 0x7FFFFFFFu) | (y & 0x80000000u)) \
    X(F64Copysign, 0xA6, F64, F64, uint64_t, (x & ~(uint64_t{1} << 63)) | (y & (uint64_t{1} << 63)))

#define LITEBIRD_WASM_UNARY(X) \
    X(I32Eqz, 0x45, I32, I32, uint32_t, uint32_t{x == 0}) \
    X(I64Eqz, 0x50, I64, I32, uint64_t, uint32_t{x == 0}) \
    X(I32Clz, 0x67, I32, I32, uint32_t, static_cast<uint32_t>(std::countl_zero(x))) \
    X(I32Ctz, 0x68, I32, I32, uint32_t, static_cast<uint32_t>(std::countr_zero(x))) \
    X(I32Popcnt, 0x69, I32, I32, uint32_t, static_cast<uint32_t>(std::popcount(x))) \
    X(I64Clz, 0x79, I64, I64, uint64_t, static_cast<uint64_t>(std::countl_zero(x))) \
    X(I64Ctz, 0x7A, I64, I64, uint64_t, static_cast<uint64_t>(std::countr_zero(x))) \
    X(I64Popcnt, 0x7B, I64, I64, uint64_t, static_cast<uint64_t>(std::popcount(x))) \
    X(F32Abs, 0x8B, F32, F32, uint32_t, x & 0x7FFFFFFFu) \
    X(F32Neg, 0x8C, F32, F32, uint32_t, x ^ 0x80000000u) \
    X(F32Ceil, 0x8D, F32, F32, float, std::isnan(x) ? x + x : std::ceil(x)) \
    X(F32Floor, 0x8E, F32, F32, float, std::isnan(x) ? x + x : std::floor(x)) \
    X(F32Trunc, 0x8F, F32, F32, float, std::isnan(x) ? x + x : std::trunc(x)) \
    X(F32Nearest, 0x90, F32, F32, float, std::isnan(x) ? x + x : std::nearbyint(x)) \
    X(F32Sqrt, 0x91, F32, F32, float, std::sqrt(x)) \
    X(F64Abs, 0x99, F64, F64, uint64_t, x & ~(uint64_t{1} << 63)) \
    X(F64Neg, 0x9A, F64, F64, uint64_t, x ^ (uint64_t{1} << 63)) \
    X(F64Ceil, 0x9B, F64, F64, double, std::isnan(x) ? x + x : std::ceil(x)) \
    X(F64Floor, 0x9C, F64, F64, double, std::isnan(x) ? x + x : std::floor(x)) \
    X(F64Trunc, 0x9D, F64, F64, double, std::isnan(x) ? x + x : std::trunc(x)) \
    X(F64Nearest, 0x9E, F64, F64, double, std::isnan(x) ? x + x : std::nearbyint(x)) \
    X(F64Sqrt, 0x9F, F64, F64, double, std::sqrt(x)) \
    X(I32WrapI64, 0xA7, I64, I32, uint64_t, static_cast<uint32_t>(x)) \
    X(I32TruncF32S, 0xA8, F32, I32, float, truncate<int32_t>(x)) \
    X(I32TruncF32U, 0xA9, F32, I32, float, truncate<uint32_t>(x)) \
    X(I32TruncF64S, 0xAA, F64, I32, double, truncate<int32_t>(x)) \
    X(I32TruncF64U, 0xAB, F64, I32, double, truncate<uint32_t>(x)) \
    X(I64ExtendI32S, 0xAC, I32, I64, int32_t, static_cast<int64_t>(x)) \
    X(I64ExtendI32U, 0xAD, I32, I64, uint32_t, static_cast<uint64_t>(x)) \
    X(I64TruncF32S, 0xAE, F32, I64, float, truncate<int64_t>(x)) \
    X(I64TruncF32U, 0xAF, F32, I64, float, truncate<uint64_t>(x)) \
    X(I64TruncF64S, 0xB0, F64, I64, double, truncate<int64_t>(x)) \
    X(I64TruncF64U, 0xB1, F64, I64, double, truncate<uint64_t>(x)) \
    X(F32ConvertI32S, 0xB2, I32, F32, int32_t, static_cast<float>(x)) \
    X(F32ConvertI32U, 0xB3, I32, F32, uint32_t, static_cast<float>(x)) \
    X(F32ConvertI64S, 0xB4, I64, F32, int64_t, static_cast<float>(x)) \
    X(F32ConvertI64U, 0xB5, I64, F32, uint64_t, static_cast<float>(x)) \
    X(F32DemoteF64, 0xB6, F64, F32, double, static_cast<float>(x)) \
    X(F64ConvertI32S, 0xB7, I32, F64, int32_t, static_cast<double>(x)) \
    X(F64ConvertI32U, 0xB8, I32, F64, uint32_t, static_cast<double>(x)) \
    X(F64ConvertI64S, 0xB9, I64, F64, int64_t, static_cast<double>(x)) \
    X(F64ConvertI64U, 0xBA, I64, F64, uint64_t, static_cast<double>(x)) \
    X(F64PromoteF32, 0xBB, F32, F64, float, static_cast<double>(x)) \
    X(I32ReinterpretF32, 0xBC, F32, I32, uint32_t, x) \
    X(I64ReinterpretF64, 0xBD, F64, I64, uint64_t, x) \
    X(F32ReinterpretI32, 0xBE, I32, F32, uint32_t, x) \
    X(F64ReinterpretI64, 0xBF, I64, F64, uint64_t, x) \
    X(I32Extend8S, 0xC0, I32, I32, uint32_t, static_cast<int32_t>(static_cast<int8_t>(x))) \
    X(I32Extend16S, 0xC1, I32, I32, uint32_t, static_cast<int32_t>(static_cast<int16_t>(x))) \
    X(I64Extend8S, 0xC2, I64, I64, uint64_t, static_cast<int64_t>(static_cast<int8_t>(x))) \
    X(I64Extend16S, 0xC3, I64, I64, uint64_t, static_cast<int64_t>(static_cast<int16_t>(x))) \
    X(I64Extend32S, 0xC4, I64, I64, uint64_t, static_cast<int64_t>(static_cast<int32_t>(x)))

// Opcodes behind the 0xFC prefix.
#define LITEBIRD_WASM_UNARY_FC(X) \
    X(I32TruncSatF32S, 0, F32, I32, float, saturate<int32_t>(x)) \
    X(I32TruncSatF32U, 1, F32, I32, float, saturate<uint32_t>(x)) \
    X(I32TruncSatF64S, 2, F64, I32, double, saturate<int32_t>(x)) \
    X(I32TruncSatF64U, 3, F64, I32, double, saturate<uint32_t>(x)) \
    X(I64TruncSatF32S, 4, F32, I64, float, saturate<int64_t>(x)) \
    X(I64TruncSatF32U, 5, F32, I64, float, saturate<uint64_t>(x)) \
    X(I64TruncSatF64S, 6, F64, I64, double, saturate<int64_t>(x)) \
    X(I64TruncSatF64U, 7, F64, I64, double, saturate<uint64_t>(x))

// name, opcode, largest alignment (a power of two), type, C type in memory,
// C type it becomes in the cell
#define LITEBIRD_WASM_LOAD(X) \
    X(I32Load, 0x28, 2, I32, uint32_t, uint32_t) \
    X(I64Load, 0x29, 3, I64, uint64_t, uint64_t) \
    X(F32Load, 0x2A, 2, F32, uint32_t, uint32_t) \
    X(F64Load, 0x2B, 3, F64, uint64_t, uint64_t) \
    X(I32Load8S, 0x2C, 0, I32, int8_t, int32_t) \
    X(I32Load8U, 0x2D, 0, I32, uint8_t, uint32_t) \
    X(I32Load16S, 0x2E, 1, I32, int16_t, int32_t) \
    X(I32Load16U, 0x2F, 1, I32, uint16_t, uint32_t) \
    X(I64Load8S, 0x30, 0, I64, int8_t, int64_t) \
    X(I64Load8U, 0x31, 0, I64, uint8_t, uint64_t) \
    X(I64Load16S, 0x32, 1, I64, int16_t, int64_t) \
    X(I64Load16U, 0x33, 1, I64, uint16_t, uint64_t) \
    X(I64Load32S, 0x34, 2, I64, int32_t, int64_t) \
    X(I64Load32U, 0x35, 2, I64, uint32_t, uint64_t)

// name, opcode, largest alignment, type, C type in memory
#define LITEBIRD_WASM_STORE(X) \
    X(I32Store, 0x36, 2, I32, uint32_t) \
    X(I64Store, 0x37, 3, I64, uint64_t) \
    X(F32Store, 0x38, 2, F32, uint32_t) \
    X(F64Store, 0x39, 3, F64, uint64_t) \
    X(I32Store8, 0x3A, 0, I32, uint8_t) \
    X(I32Store16, 0x3B, 1, I32, uint16_t) \
    X(I64Store8, 0x3C, 0, I64, uint8_t) \
    X(I64Store16, 0x3D, 1, I64, uint16_t) \
    X(I64Store32, 0x3E, 2, I64, uint32_t)

// Everything that is not a table row above. The operands `a` and `b`:
//   Jump*       a: where to
//   Branch*     a: where to; b: how many values go along, and the height they
//               go to (from the first local), as two halves
//   BranchTable a: how many targets before the default one; the instructions
//               behind it are those targets, a Jump or a Branch each
//   Return      a: how many results
//   Call        a: the function; CallIndirect a: the table, b: the type
//   ReturnCall  the same fields as Call and CallIndirect: the call replaces
//               the caller's frame instead of pushing one (tail call)
//   Memory*     a: the memory; MemoryCopy b: the source memory; MemoryInit b:
//               the data segment; Load*_M and Store*_M a: the memory (when not
//               0), b: the offset
#define LITEBIRD_WASM_CONTROL(X) \
    X(Unreachable) X(Jump) X(JumpIf) X(JumpIfZero) X(Branch) X(BranchIf) X(BranchTable) \
    X(Return) X(Call) X(CallIndirect) X(ReturnCall) X(ReturnCallIndirect) X(Drop) X(Select) \
    X(LocalGet) X(LocalSet) X(LocalTee) X(LocalCopy) X(LocalConst) X(GlobalGet) X(GlobalSet) X(Const) \
    X(TableGet) X(TableSet) X(TableGrow) X(TableSize) X(TableFill) X(TableCopy) X(TableInit) X(ElemDrop) \
    X(MemorySize) X(MemoryGrow) X(MemoryFill) X(MemoryCopy) X(MemoryInit) X(DataDrop) \
    X(RefIsNull) X(RefFunc)

namespace litebird::wasm {

#define LITEBIRD_WASM_FIVE(name, ...) name##_SS, name##_SL, name##_SC, name##_LL, name##_LC,
// `br_if` on an i32 comparison is one instruction. The target is the low half
// of `b`, and the second operand, when it is no value of the stack, the high.
#define LITEBIRD_WASM_FIVE_JUMPS(name, ...) \
    Jump##name##_SS, Jump##name##_SL, Jump##name##_SC, Jump##name##_LL, Jump##name##_LC,
#define LITEBIRD_WASM_ONE(name, ...) name,
#define LITEBIRD_WASM_STORE_TWO(name, ...) name, name##_M,
#define LITEBIRD_WASM_LOAD_THREE(name, ...) name##_S, name##_L, name##_M,
enum Op : uint32_t {
    LITEBIRD_WASM_CONTROL(LITEBIRD_WASM_ONE)
    LITEBIRD_WASM_BINARY(LITEBIRD_WASM_FIVE)
    LITEBIRD_WASM_I32_COMPARE(LITEBIRD_WASM_FIVE_JUMPS)
    LITEBIRD_WASM_BINARY_STACK(LITEBIRD_WASM_ONE)
    LITEBIRD_WASM_UNARY(LITEBIRD_WASM_ONE)
    LITEBIRD_WASM_UNARY_FC(LITEBIRD_WASM_ONE)
    LITEBIRD_WASM_LOAD(LITEBIRD_WASM_LOAD_THREE)
    LITEBIRD_WASM_STORE(LITEBIRD_WASM_STORE_TWO)
    OpCount
};

}  // namespace litebird::wasm
