#!/usr/bin/env python3
"""Emit the normative AV1 spec tables as C++ for the intra-frame decoder.

Imports tools/conformance/av1_oracle.py (which loads Default_* CDFs, scans,
Qlookup and the coefficient-context offsets from the AV1 v1.0.0 Errata 1
spec markdown) and writes src/render/Av1SpecTables.{hpp,cpp}. Run from the
repository root after unpacking the spec under $AV1_SPEC (see SPEC in the
oracle). Output is deterministic; commit it with the decoder.
"""
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import av1_oracle as o  # noqa: E402


def dims(x):
    d = []
    while isinstance(x, list):
        d.append(len(x))
        x = x[0]
    return d


def flatten(x):
    if isinstance(x, list):
        out = []
        for v in x:
            out.extend(flatten(v))
        return out
    return [x]


def main():
    body = []
    body.append("// Generated from the AV1 v1.0.0 Errata 1 normative spec tables by")
    body.append("// tools/conformance/gen_cpp_tables.py (the oracle loads the same tables")
    body.append("// from 08/09/10.parsing.process.md). Do not edit by hand.")
    body.append("#include \"litebird/render/Av1SpecTables.hpp\"")
    body.append("")
    body.append("namespace litebird::av1spec {")
    body.append("")
    body.append("const uint16_t* Table::at(int i0, int i1, int i2, int i3, int i4, int i5) const {")
    body.append("    const int idx[6] = {i0, i1, i2, i3, i4, i5};")
    body.append("    std::size_t off = 0;")
    body.append("    for (int d = 0; d < ndims; ++d) {")
    body.append("        off = off * std::size_t(dims[d]) + std::size_t(idx[d]);")
    body.append("    }")
    body.append("    return data + off;")
    body.append("}")
    body.append("")

    head = []
    head.append("#pragma once")
    head.append("")
    head.append("// Generated from the AV1 v1.0.0 Errata 1 normative spec tables. Do not")
    head.append("// edit by hand; regenerate with tools/conformance/gen_cpp_tables.py.")
    head.append("#include <cstddef>")
    head.append("#include <cstdint>")
    head.append("")
    head.append("namespace litebird::av1spec {")
    head.append("")
    head.append("struct Table {")
    head.append("    const uint16_t* data;")
    head.append("    std::size_t count;")
    head.append("    int dims[6];")
    head.append("    int ndims;")
    head.append("    const uint16_t* at(int i0 = 0, int i1 = 0, int i2 = 0,")
    head.append("                       int i3 = 0, int i4 = 0, int i5 = 0) const;")
    head.append("};")
    head.append("")
    head.append("struct QTable {")
    head.append("    const int16_t* data;  // rows x cols, row = 8/10/12-bit")
    head.append("    int rows;")
    head.append("    int cols;")
    head.append("    int at(int row, int col) const { return data[row * cols + col]; }")
    head.append("};")
    head.append("")

    for k in sorted(o.T):
        t = o.T[k]
        if k in ("adj_tx_size", "mag_ref_off"):
            continue
        d = dims(t)
        flat = flatten(t)
        name = "kT_" + k
        body.append(f"// dims {d}")
        body.append(f"constexpr uint16_t {name}[{len(flat)}] = {{")
        for i in range(0, len(flat), 12):
            body.append("    " + " ".join(f"{v & 0xFFFF}," for v in flat[i:i+12]))
        body.append("};")
        body.append(f"const Table t_{k} = {{ {name}, {len(flat)}, "
                    f"{{{', '.join(str(x) for x in d)}}}, {len(d)} }};")
        body.append("")
        head.append(f"extern const Table t_{k};")

    head.append("")
    for nm, arr in [("DcQ", o.DC_Q), ("AcQ", o.AC_Q)]:
        flat = flatten(arr)
        body.append(f"constexpr int16_t k{nm}[{len(flat)}] = {{")
        for i in range(0, len(flat), 12):
            body.append("    " + " ".join(f"{v & 0xFFFF}," for v in flat[i:i+12]))
        body.append("};")
        body.append(f"const QTable {nm[0].lower() + nm[1:]} = {{ k{nm}, "
                    f"{dims(arr)[0]}, {dims(arr)[1]} }};")
        body.append("")
        head.append(f"extern const QTable {nm[0].lower() + nm[1:]};")

    body.append("}  // namespace litebird::av1spec")
    head.append("")
    head.append("}  // namespace litebird::av1spec")

    with open("src/render/Av1SpecTables.cpp", "w") as f:
        f.write("\n".join(body) + "\n")
    with open("include/litebird/render/Av1SpecTables.hpp", "w") as f:
        f.write("\n".join(head) + "\n")
    print("wrote Av1SpecTables.{hpp,cpp}")


if __name__ == "__main__":
    main()
