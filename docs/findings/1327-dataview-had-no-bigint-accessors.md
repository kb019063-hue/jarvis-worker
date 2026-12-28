# Finding 1327: DataView had no BigInt accessors

After BigInt landed, `DataView.prototype.getBigInt64`, `getBigUint64`,
`setBigInt64` and `setBigUint64` remained undefined. Negative tests that
expected TypeError could pass for the wrong reason: calling an absent method
also throws. The new suite checks names, lengths, constructibility, exact
bytes, BigInt result types and conversion/exception ordering as well.

64-bit integers cannot be losslessly represented by the existing Number-based
DataView machinery. Phase 1327 uses 32-bit BigInt limbs and the DataView's
endian-aware byte assembler directly, with modulo-2^64 writes and signed
reads. Its browser trial, test262 differential and the independent pre-existing
nondecimal parsing gap are detailed in the [phase](../phases/1327-dataview-bigint-accessors.md).
