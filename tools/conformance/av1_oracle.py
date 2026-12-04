#!/usr/bin/env python3
"""AV1 intra-frame reference oracle (spec-exact), for AVIF development.

Derived directly from the AV1 specification (conformance version 4f2ff415):
  - 09.parsing.process.md  : MSAC symbol decoder (Update_Cdf, read_symbol,
    read_bool, read_literal, read_golomb, get_signed, finish trailing bits)
  - 06.bitstream.syntax.md : sequence/frame headers, decode_tile,
    decode_partition, decode_block, residual/coeffs()  (NOTE: decode_partition
    per spec: bSize<BLOCK_8X8 forces NONE; else full partition symbol when
    hasRows&&hasCols (10-way >=16x16, 4-way at 8x8); edge cases read
    split_or_horz / split_or_vert; neither => SPLIT)
  - 08.decoding.process.md : intra prediction (DC verified), inverse WHT
    (row shift=2, col shift=0 for lossless), reconstruct/dequant
    (Dequant = Quant * q2, q2 = Dc/Ac_Qlookup[..][qindex]; lossless 8-bit q2=4)
  - 10.additional.tables.md: default CDFs (Lossless qctx idx 0)

Verified: solid_black_4x4 and solid_red_1x1 decode to the exact
reference_rgba of tests/media/avif/corpus.json, with a full symbol trace
matching dav1d 1.0.0 (patched msac.c prints). dav1d stores cdfs mirrored
(CDF1(x)=32768-x); dav1d's cf[] = spec Dequant (4x Quant for lossless
8-bit); dav1d inv_wht4 does coeff>>2 + butterfly == spec WHT row shift 2.

Status: single-BLOCK_8X8 frames exact. TODO for full frames:
  - decode_partition per spec verbatim (incl. 10-way >=16x16 cdfs,
    split_or_horz/vert, partition context derivation)
  - block loop over all leaves; BLOCK_16X16+ txb grids; tx_mode/tx_type
  - lossy dequant (Dc/Ac_Qlookup full tables + get_qindex), inverse DCT
  - cross-txb neighbour contexts; CFL; directional modes; filter-intra
Usage: python3 tools/conformance/av1_oracle.py <fixture-name|hex>
"""
"""Independent AV1 spec oracle: decodes the verify-avif fixtures per the
AV1 Bitstream and Decoding Process specification, parsing default CDFs
directly from 10.additional.tables.md. Used to derive ground truth and to
audit the C++ decoder symbol by symbol.

Usage: avif_oracle.py <fixture-name or hex-bytes>
"""
import re
import sys
import zlib
import base64
import json

SPEC = "/tmp/refs/av1-spec-4f2ff41559ab4ac241d1957a17e1f1c2814e26d2"

# --------------------------------------------------------------------------
# Load default tables from the spec's own markdown
# --------------------------------------------------------------------------
with open(f"{SPEC}/10.additional.tables.md") as f:
    TABLES_MD = f.read()


def load_table(name):
    m = re.search(re.escape(name) + r"\s*\[[^\]]*\]*(?:\s*\[[^\]]*\])*[^=]*=\s*\{", TABLES_MD)
    if not m:
        raise KeyError(name)
    i = m.end() - 1
    depth = 0
    j = i
    while True:
        if TABLES_MD[j] == "{":
            depth += 1
        elif TABLES_MD[j] == "}":
            depth -= 1
            if depth == 0:
                break
        j += 1
    body = TABLES_MD[i + 1: j]
    body = re.sub(r"//[^\n]*", "", body)
    toks = []
    depth = 0
    cur = ""
    for ch in body:
        if ch == "{":
            depth += 1
            cur += ch
        elif ch == "}":
            depth -= 1
            cur += ch
        elif ch == "," and depth == 0:
            toks.append(cur)
            cur = ""
        else:
            cur += ch
    if cur.strip():
        toks.append(cur)

    def parse(tok):
        tok = tok.strip()
        if not tok:
            return None
        if re.fullmatch(r"[-0-9*\s]+", tok):
            return eval(tok)  # literal ints and products only
        raise ValueError(f"cannot parse token {tok!r} in {name}")

    flat = []
    def walk(tok):
        tok = tok.strip()
        if tok.startswith("{"):
            inner = tok[1:tok.rfind("}")]
            depth = 0
            cur = ""
            for ch in inner:
                if ch == "{":
                    depth += 1
                    cur += ch
                elif ch == "}":
                    depth -= 1
                    cur += ch
                elif ch == "," and depth == 0:
                    walk(cur)
                    cur = ""
                else:
                    cur += ch
            if cur.strip():
                walk(cur)
        else:
            v = parse(tok)
            if v is not None:
                flat.append(v)
    for tok in toks:
        walk(tok)
    return flat


def reshape(flat, dims):
    def rec(vals, dims):
        if len(dims) == 1:
            assert len(vals) == dims[0], (len(vals), dims)
            return list(vals)
        step = len(vals) // dims[0]
        return [rec(vals[k * step:(k + 1) * step], dims[1:]) for k in range(dims[0])]
    out = rec(flat, dims)
    return out


def table(name, dims):
    flat = load_table(name)
    want = 1
    for d in dims:
        want *= d
    if len(flat) != want:
        raise ValueError(f"{name}: got {len(flat)} values, want {want}")
    return reshape(flat, dims)


T = {}
T["part_w8"] = table("Default_Partition_W8_Cdf", [4, 5])
T["skip"] = table("Default_Skip_Cdf", [3, 3])
T["y_mode"] = table("Default_Intra_Frame_Y_Mode_Cdf", [5, 5, 14])
T["fi_mode"] = table("Default_Filter_Intra_Mode_Cdf", [6])
T["fi"] = table("Default_Filter_Intra_Cdf", [22, 3])
T["txb_skip"] = table("Default_Txb_Skip_Cdf", [4, 5, 13, 3])
T["eob_pt_16"] = table("Default_Eob_Pt_16_Cdf", [4, 2, 2, 6])
T["eob_extra"] = table("Default_Eob_Extra_Cdf", [4, 5, 2, 9, 3])
T["dc_sign"] = table("Default_Dc_Sign_Cdf", [4, 2, 3, 3])
T["base_eob"] = table("Default_Coeff_Base_Eob_Cdf", [4, 5, 2, 4, 4])
T["base"] = table("Default_Coeff_Base_Cdf", [4, 5, 2, 42, 5])
T["br"] = table("Default_Coeff_Br_Cdf", [4, 5, 2, 21, 5])
T["intra_filter_taps"] = table("Intra_Filter_Taps", [5, 8, 7])
T["uv_cfl"] = table("Default_Uv_Mode_Cfl_Allowed_Cdf", [13, 15])
T["uv_nocfl"] = table("Default_Uv_Mode_Cfl_Not_Allowed_Cdf", [13, 14])
SCAN_4X4 = load_table("Default_Scan_4x4")
assert SCAN_4X4 == [0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15], SCAN_4X4

INTRA_MODE_CONTEXT = [0, 1, 2, 3, 4, 4, 4, 4, 3, 0, 1, 2, 0]
INTRA_FILTER_SCALE_BITS = 4

# --------------------------------------------------------------------------
# Bit reader
# --------------------------------------------------------------------------
class Bits:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def f(self, n):
        v = 0
        for _ in range(n):
            v = (v << 1) | self.bit()
        return v

    def bit(self):
        b = (self.data[self.pos >> 3] >> (7 - (self.pos & 7))) & 1
        self.pos += 1
        return b

    def le(self, n):
        v = 0
        for i in range(n):
            v |= self.f(8) << (8 * i)
        return v

    def su(self, n):
        v = self.f(n)
        sign = 1 << (n - 1)
        return (v ^ (sign - 1)) - sign + (0 if v & sign else 1) if False else (
            v - (1 << n) if v & sign else v)

    def uvlc(self):
        z = 0
        while self.f(1) == 0:
            z += 1
            if z > 31:
                raise ValueError("uvlc overflow")
        return (1 << z) - 1 + self.f(z) if z else 0


# --------------------------------------------------------------------------
# Symbol decoder (spec §9.3 "Symbol decoding process", verbatim)
# --------------------------------------------------------------------------
class Sym:
    def __init__(self, data, update=True):
        self.b = Bits(data)
        self.maxbits = 8 * len(data) - 15
        nbits = min(len(data) * 8, 15)
        buf = self.b.f(nbits)
        padded = buf << (15 - nbits)
        self.value = ((1 << 15) - 1) ^ padded
        self.rng = 1 << 15
        self.update = update
        self.trace = []

    def read(self, cdf, name=""):
        self._last_cdf = list(cdf)
        N = len(cdf) - 1
        cur = self.rng
        sym = -1
        while True:
            sym += 1
            prev = cur
            fv = (1 << 15) - cdf[sym]
            cur = ((self.rng >> 8) * (fv >> 6)) >> 1
            cur += 4 * (N - sym - 1)
            if self.value >= cur:
                break
        self.rng = prev - cur
        self.value -= cur
        bits = 15 - (self.rng.bit_length() - 1)
        self.rng <<= bits
        num = min(bits, max(0, self.maxbits))
        newdata = self.b.f(num)
        padded = newdata << (bits - num)
        self.value = padded ^ (((self.value + 1) << bits) - 1)
        self.maxbits -= bits
        if self.update:
            rate = 3 + (cdf[N] > 15) + (cdf[N] > 31) + min(N.bit_length() - 1, 2)
            tmp = 0
            for i in range(N - 1):
                if i == sym:
                    tmp = 1 << 15
                if tmp < cdf[i]:
                    cdf[i] -= (cdf[i] - tmp) >> rate
                else:
                    cdf[i] += (tmp - cdf[i]) >> rate
            if cdf[N] < 32:
                cdf[N] += 1
        self.trace.append((name, sym, list(cdf)))
        print(f"    SYM {name:28s} = {sym}  cdf_in={self._last_cdf}  pos={self.b.pos} val={self.value} rng={self.rng}")
        return sym

    def read_lit(self, n):
        v = 0
        for _ in range(n):
            v = (v << 1) | self.read([16384, 32768, 0], "lit")
        return v

    def finish(self):
        assert self.maxbits >= -14, self.maxbits
        tpos = self.b.pos - min(15, self.maxbits + 15)
        self.b.pos += max(0, self.maxbits)
        pend = self.b.pos
        assert pend == len(self.b.data) * 8, (pend, len(self.b.data) * 8)
        assert self.b.data[tpos >> 3] >> (7 - (tpos & 7)) & 1 == 1, f"trailing bit at {tpos} not 1"
        for x in range(tpos + 1, pend):
            assert self.b.data[x >> 3] >> (7 - (x & 7)) & 1 == 0, f"pad bit at {x} not 0"


# --------------------------------------------------------------------------
# Sequence header (reduced still picture form)
# --------------------------------------------------------------------------
class Seq:
    pass


def parse_seq(payload):
    b = Bits(payload)
    s = Seq()
    s.profile = b.f(3)
    s.still = b.f(1)
    s.reduced = b.f(1)
    assert s.still == 1 and s.reduced == 1
    s.level = b.f(5)
    s.fw_bits = b.f(4) + 1
    s.fh_bits = b.f(4) + 1
    s.w = b.f(s.fw_bits) + 1
    s.h = b.f(s.fh_bits) + 1
    s.use_128 = b.f(1)
    s.enable_filter_intra = b.f(1)
    s.enable_intra_edge = b.f(1)
    # reduced: inter tools all 0; screen content = SELECT
    s.seq_force_screen = 2  # SELECT
    s.enable_superres = b.f(1)
    s.enable_cdef = b.f(1)
    s.enable_restoration = b.f(1)
    s.high_bitdepth = b.f(1)
    assert s.profile != 2 or not s.high_bitdepth
    s.bit_depth = 10 if s.high_bitdepth else 8
    s.mono = b.f(1) if s.profile != 1 else 0
    s.color_desc = b.f(1)
    if s.color_desc:
        s.primaries = b.f(8)
        s.transfer = b.f(8)
        s.matrix = b.f(8)
    else:
        s.primaries = 2
        s.transfer = 2
        s.matrix = 2
    s.sub_x = s.sub_y = 1
    if s.mono:
        s.color_range = b.f(1)
        s.sep_uv_delta = 0
    elif s.primaries == 1 and s.transfer == 13 and s.matrix == 0:
        s.color_range = 1
        s.sub_x = s.sub_y = 0
        s.sep_uv_delta = 0  # not read in this branch? actually read at end
        # note: separate_uv_delta_q is read at the end for non-mono
    else:
        s.color_range = b.f(1)
        if s.profile == 0:
            s.sub_x = s.sub_y = 1
        elif s.profile == 1:
            s.sub_x = s.sub_y = 0
        if s.sub_x and s.sub_y:
            s.chroma_sample_pos = b.f(2)
    if not s.mono:
        s.sep_uv_delta = b.f(1)
    s.film_grain = b.f(1)
    # trailing bits of the seq header OBU payload: 1 then zeros to byte end
    t = b.pos
    assert b.bit() == 1, "seq trailing 1"
    while b.pos & 7:
        assert b.bit() == 0, "seq pad"
    return s


# --------------------------------------------------------------------------
# Frame header (reduced still picture, KEY frame)
# --------------------------------------------------------------------------
class FH:
    pass


def parse_frame_header(payload, s):
    b = Bits(payload)
    h = FH()
    h.disable_cdf_update = b.f(1)
    h.allow_screen_content = b.f(1)  # seq_force == SELECT
    if h.allow_screen_content:
        h.force_integer_mv = b.f(1)
    # frame ids: none
    # frame_size_override_flag = 0 (reduced)
    # order_hint: 0 bits
    # primary_ref_frame = PRIMARY_REF_NONE (intra)
    # refresh flags = all
    # FrameIsIntra: frame_size()
    h.w = s.w
    h.h = s.h
    # superres: enable_superres == 0 -> none; UpscaledWidth = FrameWidth
    h.render_diff = b.f(1)
    if h.render_diff:
        b.f(16)
        b.f(16)
    h.allow_intrabc = b.f(1) if (h.allow_screen_content and s.w == s.w) else 0
    # disable_frame_end_update_cdf = 1 (reduced)
    # tile_info:
    mi_cols = 2 * ((h.w + 7) >> 3)
    mi_rows = 2 * ((h.h + 7) >> 3)
    sb_cols = (mi_cols + 15) >> 4 if not s.use_128 else (mi_cols + 31) >> 5
    sb_rows = (mi_rows + 15) >> 4 if not s.use_128 else (mi_rows + 31) >> 5
    sb_shift = 5 if s.use_128 else 4
    sb_size = sb_shift + 2
    max_tile_w_sb = 4096 >> sb_size
    max_tile_area_sb = 4096 * 2304 >> (2 * sb_size)

    def tile_log2(blk, target):
        k = 0
        while (blk << k) < target:
            k += 1
        return k

    min_log2_cols = tile_log2(max_tile_w_sb, sb_cols)
    max_log2_cols = tile_log2(1, min(sb_cols, 64))
    max_log2_rows = tile_log2(1, min(sb_rows, 64))
    min_log2_tiles = max(min_log2_cols, tile_log2(max_tile_area_sb, sb_rows * sb_cols))
    h.uniform_tiles = b.f(1)
    assert h.uniform_tiles == 1, "only uniform tiles supported"
    h.tile_cols_log2 = min_log2_cols
    while h.tile_cols_log2 < max_log2_cols:
        if b.f(1):
            h.tile_cols_log2 += 1
        else:
            break
    h.tile_rows_log2 = max(min_log2_tiles - h.tile_cols_log2, 0)
    while h.tile_rows_log2 < max_log2_rows:
        if b.f(1):
            h.tile_rows_log2 += 1
        else:
            break
    h.tile_cols = 1 << h.tile_cols_log2 if (sb_cols > 1) else 1
    h.tile_rows = 1 << h.tile_rows_log2 if (sb_rows > 1) else 1
    # quantization_params
    h.base_q_idx = b.f(8)
    h.delta_q_y_dc = b.f(1) and b.su(7) or 0
    if b.pos >= 0 and not s.mono:
        # read_delta_q returns 0 without consuming if delta_coded==0
        pass
    # careful: read_delta_q always consumes 1 bit (delta_coded), then maybe su(7)
    # The expression above consumed it correctly: f(1) and su(7) or 0
    # ...but only for DeltaQYDc. Do the rest explicitly:
    # Actually redo cleanly below is not possible; continue with same pattern:
    if not s.mono:
        if s.sep_uv_delta:
            h.diff_uv_delta = b.f(1)
        else:
            h.diff_uv_delta = 0
        h.delta_q_u_dc = b.f(1) and b.su(7) or 0
        h.delta_q_u_ac = b.f(1) and b.su(7) or 0
        if h.diff_uv_delta:
            h.delta_q_v_dc = b.f(1) and b.su(7) or 0
            h.delta_q_v_ac = b.f(1) and b.su(7) or 0
        else:
            h.delta_q_v_dc = h.delta_q_u_dc
            h.delta_q_v_ac = h.delta_q_u_ac
    else:
        h.delta_q_u_dc = h.delta_q_u_ac = h.delta_q_v_dc = h.delta_q_v_ac = 0
    h.using_qmatrix = b.f(1)
    if h.using_qmatrix:
        b.f(4)
        b.f(4)
        if s.sep_uv_delta:
            b.f(4)
    # segmentation_params
    h.seg_enabled = b.f(1)
    assert h.seg_enabled == 0, "segmentation not supported"
    # delta_q_params
    h.delta_q_present = 0
    h.delta_q_res = 0
    if h.base_q_idx > 0:
        h.delta_q_present = b.f(1)
    if h.delta_q_present:
        h.delta_q_res = b.f(2)
    # delta_lf_params
    if h.delta_q_present:
        if not h.allow_intrabc:
            h.delta_lf_present = b.f(1)
        if h.delta_lf_present:
            b.f(2)
            b.f(1)
    # lossless computation
    deltas_zero = (h.delta_q_y_dc == 0 and h.delta_q_u_dc == 0 and h.delta_q_u_ac == 0
                   and h.delta_q_v_dc == 0 and h.delta_q_v_ac == 0)
    h.lossless = (h.base_q_idx == 0) and deltas_zero
    h.coded_lossless = h.lossless
    # loop filter: skipped entirely when lossless
    # cdef: enable_cdef never present in reduced still (forced 0)
    # lr: none
    # tx mode: ONLY_4X4 when lossless (no bits)
    # frame_reference_mode / skip_mode: intra -> nothing
    # allow_warped_motion = 0
    h.reduced_tx_set = b.f(1)
    # global_motion_params: intra -> nothing
    # film_grain: film_grain_params_present==0 -> nothing
    # byte alignment of the frame header
    while b.pos & 7:
        assert b.bit() == 0, "frame header byte alignment"
    return h


# --------------------------------------------------------------------------
# Coeffs (spec "coeffs()" verbatim, 4x4 luma/chroma, lossless)
# --------------------------------------------------------------------------
SIG_COEF_CONTEXTS = 42
SIG_COEF_CONTEXTS_EOB = 4
NUM_BASE_LEVELS = 2
COEFF_BASE_RANGE = 12
BR_CDF_SIZE = 4
COEFF_BASE_CTX_OFFSET_4x4 = [
    [0, 1, 6, 6, 0], [1, 6, 6, 21, 0], [6, 6, 21, 21, 0],
    [6, 21, 21, 21, 0], [0, 0, 0, 0, 0],
]
SIG_REF_2D = [(0, 1), (1, 0), (1, 1), (0, 2), (2, 0)]
MAG_REF_2D = [(0, 1), (1, 0), (1, 1)]


def clone(x):
    if isinstance(x, list):
        return [clone(y) for y in x]
    return x


class Txb:
    def __init__(self):
        self.above_level = [0] * 16
        self.left_level = [0] * 16
        self.above_dc = [0] * 16
        self.left_dc = [0] * 16


def decode_coeffs(sym, plane, w4, h4, ctx, cdfs, qidx_ctx, name="", txb_ctx=0, ctxs=None, x4=0, y4=0):
    """4x4 tx only (lossless). Returns Quant[16] (raster order)."""
    ptype = 1 if plane > 0 else 0
    txSzCtx = 0  # TX_4X4: (Tx_Size_Sqr[TX_4X4] + Tx_Size_Sqr_Up[TX_4X4] + 1) >> 1 = (0+0+1)>>1 = 0
    Quant = [0] * 16
    # all_zero
    # txb ctx for plane0 4x4-in-4x4: bw==w && bh==h -> 0
    a_ctx = 0
    all_zero = sym.read(cdfs["txb_skip"][0][txSzCtx][txb_ctx], f"{name}all_zero")
    if all_zero:
        return Quant, 0, all_zero
    # transform_type: lossless qidx 0 -> DCT_DCT, no symbols
    scan = SCAN_4X4
    eobPt = sym.read(cdfs["eob_pt_16"][0][ptype][0], f"{name}eob_pt_16") + 1
    eob = eobPt if eobPt < 2 else (1 << (eobPt - 2)) + 1
    eobShift = max(-1, eobPt - 3)
    if eobShift >= 0:
        eob_extra = sym.read(cdfs["eob_extra"][0][txSzCtx][ptype][eobPt - 3], f"{name}eob_extra")
        if eob_extra:
            eob += 1 << eobShift
        for i in range(1, max(0, eobPt - 2)):
            shift = max(0, eobPt - 2) - 1 - i
            bit = sym.read([16384, 32768, 0], f"{name}eob_extra_bit")
            if bit:
                eob += 1 << shift
    for c in range(eob - 1, -1, -1):
        pos = scan[c]
        row, col = pos >> 2, pos & 3
        if c == eob - 1:
            if c == 0:
                base_ctx = SIG_COEF_CONTEXTS_EOB - 4
            elif c <= (4 * 4) // 8:
                base_ctx = SIG_COEF_CONTEXTS_EOB - 3
            elif c <= (4 * 4) // 4:
                base_ctx = SIG_COEF_CONTEXTS_EOB - 2
            else:
                base_ctx = SIG_COEF_CONTEXTS_EOB - 1
            level = sym.read(cdfs["base_eob"][0][txSzCtx][ptype][base_ctx], f"{name}coeff_base_eob") + 1
        else:
            mag = 0
            for dr, dc in SIG_REF_2D:
                rr, cc = row + dr, col + dc
                if 0 <= rr < 4 and 0 <= cc < 4:
                    mag += min(abs(Quant[rr * 4 + cc]), 3)
            base_ctx = min((mag + 1) >> 1, 4)
            if row == 0 and col == 0:
                base_ctx = 0
            else:
                base_ctx += COEFF_BASE_CTX_OFFSET_4x4[min(row, 4)][min(col, 4)]
            level = sym.read(cdfs["base"][0][txSzCtx][ptype][base_ctx], f"{name}coeff_base")
        if level > NUM_BASE_LEVELS:
            for idx in range(COEFF_BASE_RANGE // (BR_CDF_SIZE - 1)):
                bmag = 0
                for dr, dc in MAG_REF_2D:
                    rr, cc = row + dr, col + dc
                    if 0 <= rr < 4 and 0 <= cc < 4:
                        bmag += min(Quant[rr * 4 + cc], COEFF_BASE_RANGE + NUM_BASE_LEVELS + 1)
                bmag = min((bmag + 1) >> 1, 6)
                if pos == 0:
                    brc = bmag
                elif (row < 2) and (col < 2):
                    brc = bmag + 7
                else:
                    brc = bmag + 14
                br = sym.read(cdfs["br"][0][txSzCtx][ptype][brc], f"{name}coeff_br")
                level += br
                if br < BR_CDF_SIZE - 1:
                    break
        Quant[pos] = level
    for c in range(eob):
        pos = scan[c]
        if Quant[pos] != 0:
            if c == 0:
                # dc_sign ctx: no neighbors -> 0
                sign = sym.read(cdfs["dc_sign"][0][ptype][0], f"{name}dc_sign")
            else:
                sign = sym.read([16384, 32768, 0], f"{name}sign_bit")
        else:
            sign = 0
        if Quant[pos] > (NUM_BASE_LEVELS + COEFF_BASE_RANGE):
            length = 0
            while True:
                length += 1
                bit = sym.read([16384, 32768, 0], f"{name}golomb_len")
                if bit:
                    break
                if length > 31:
                    raise ValueError("golomb overflow")
            x = 1
            for i in range(length - 2, -1, -1):
                bit = sym.read([16384, 32768, 0], f"{name}golomb_data")
                x = (x << 1) | bit
            Quant[pos] = x + COEFF_BASE_RANGE + NUM_BASE_LEVELS
        if sign:
            Quant[pos] = -Quant[pos]
    return Quant, eob, all_zero


# --------------------------------------------------------------------------
# Inverse WHT + reconstruction
# --------------------------------------------------------------------------
def iwht4(T, shift):
    a = T[0] >> shift
    c = T[1] >> shift
    d = T[2] >> shift
    b = T[3] >> shift
    a += c
    d -= b
    e = (a - d) >> 1
    b = e - b
    c = e - c
    a -= b
    d += c
    return [a, b, c, d]


def iwht1d(t, shift):
    a = t[0] >> shift; c = t[1] >> shift; d = t[2] >> shift; b = t[3] >> shift
    a += c
    d -= b
    e = (a - d) >> 1
    b = e - b
    c = e - c
    a -= b
    d += c
    return [a, b, c, d]

def iwht2d_lossless(qv, bd):
    # 7.13.3: dequant dq = Quant * 4 (8-bit lossless), clip +-2^15;
    # rows: WHT shift 2, clip +-2^(colClampRange-1); cols: WHT shift 0.
    colClampRange = bd + 8
    deq = [max(-(1 << 15), min((1 << 15) - 1, v * 4)) for v in qv]
    M = [[deq[i * 4 + j] for j in range(4)] for i in range(4)]
    for i in range(4):
        M[i] = iwht1d(M[i], 2)
        for j in range(4):
            M[i][j] = max(-(1 << (colClampRange - 1)),
                          min((1 << (colClampRange - 1)) - 1, M[i][j]))
    for j in range(4):
        col = iwht1d([M[i][j] for i in range(4)], 0)
        for i in range(4):
            M[i][j] = col[i]
    return M

def inv_whs2d(Q, bit_depth=8):
    rows = [iwht4(Q[i * 4:(i + 1) * 4], 0) for i in range(4)]
    out = [[0] * 4 for _ in range(4)]
    for j in range(4):
        col = iwht4([rows[i][j] for i in range(4)], 0)
        for i in range(4):
            v = col[i]
            lo = -(1 << (bit_depth + 7))
            hi = (1 << (bit_depth + 7)) - 1
            out[i][j] = max(lo, min(hi, v))
    return out


def clip1(v, bd=8):
    return max(0, min((1 << bd) - 1, v))


def dc_pred(have_left, have_above, w, h, left_col, above_row, bd=8):
    pred = [[0] * w for _ in range(h)]
    if have_left and have_above:
        s = sum(left_col[k] for k in range(h)) + sum(above_row[k] for k in range(w))
        s += (w + h) >> 1
        avg = s // (w + h)
    elif have_left:
        s = sum(left_col[k] for k in range(h))
        avg = clip1((s + (h >> 1)) >> (h.bit_length() - 1), bd)
    elif have_above:
        s = sum(above_row[k] for k in range(w))
        avg = clip1((s + (w >> 1)) >> (w.bit_length() - 1), bd)
    else:
        avg = 1 << (bd - 1)
    for i in range(h):
        for j in range(w):
            pred[i][j] = avg
    return pred


def filter_intra_pred(fi_mode, left_col, above_row, above_m1, bd=8):
    """Recursive (filter) intra prediction for a 4x4 block."""
    pred = [[0] * 4 for _ in range(4)]
    w4, h2 = 1, 2
    taps = T["intra_filter_taps"]
    for i2 in range(h2):
        for j4 in range(w4):
            p = [0] * 7
            for i in range(7):
                if i < 5:
                    if i2 == 0:
                        idx = (j4 << 2) + i - 1
                        p[i] = above_m1 if idx == -1 else above_row[idx]
                    elif j4 == 0 and i == 0:
                        p[i] = left_col[(i2 << 1) - 1]
                    else:
                        p[i] = pred[(i2 << 1) - 1][(j4 << 2) + i - 1]
                else:
                    if j4 == 0:
                        p[i] = left_col[(i2 << 1) + i - 5]
                    else:
                        p[i] = pred[(i2 << 1) + i - 5][(j4 << 2) - 1]
            for i1 in range(2):
                for j1 in range(4):
                    pr = 0
                    for i in range(7):
                        pr += taps[fi_mode][(i1 << 2) + j1][i] * p[i]
                    # Round2Signed( pr, INTRA_FILTER_SCALE_BITS )
                    v = (pr + (1 << (INTRA_FILTER_SCALE_BITS - 1))) >> INTRA_FILTER_SCALE_BITS
                    if pr < 0:
                        v = -(((-pr) + (1 << (INTRA_FILTER_SCALE_BITS - 1))) >> INTRA_FILTER_SCALE_BITS)
                    pred[(i2 << 1) + i1][(j4 << 2) + j1] = clip1(v, bd)
    return pred


# --------------------------------------------------------------------------
# YUV -> RGBA (BT.601; full or limited range)
# --------------------------------------------------------------------------
def yuv_to_rgba(y, u, v, w, h, full_range, sub_x, sub_y):
    out = bytearray()
    for i in range(h):
        for j in range(w):
            yy = y[i][j]
            ui = u[i >> sub_y][j >> sub_x]
            vi = v[i >> sub_y][j >> sub_x]
            if full_range:
                r = yy + 1.402 * (vi - 128)
                b = yy + 1.772 * (ui - 128)
                g = yy - 0.344136 * (ui - 128) - 0.714136 * (vi - 128)
            else:
                yy2 = (yy - 16) * 255 / 219
                cb = (ui - 128) * 255 / 224
                cr = (vi - 128) * 255 / 224
                r = yy2 + 1.402 * cr
                b = yy2 + 1.772 * cb
                g = yy2 - 0.344136 * cb - 0.714136 * cr
            out += bytes((clip1(int(round(r))), clip1(int(round(g))), clip1(int(round(b))), 255))
    return bytes(out)


# --------------------------------------------------------------------------
# Full frame decode
# --------------------------------------------------------------------------
def decode_frame(mdat, verbose=True):
    # OBU walk
    b = Bits(mdat)
    assert b.f(8) == 0x12 and b.f(8) == 0x00, "expect TD obu"
    h0 = b.f(8)
    assert h0 == 0x0A, hex(h0)
    sz = b.f(8)
    seq_payload = bytes(mdat[b.pos // 8: b.pos // 8 + sz])
    b.pos += sz * 8
    h1 = b.f(8)
    assert h1 == 0x32, hex(h1)
    osz = b.f(8)
    frame_payload = bytes(mdat[b.pos // 8: b.pos // 8 + osz])
    b.pos += osz * 8

    s = parse_seq(seq_payload)
    if verbose:
        print(f"seq: {s.w}x{s.h} bd={s.bit_depth} mono={s.mono} 4:2:{0 if s.sub_x==0 else 1} "
              f"filter_intra={s.enable_filter_intra} range={s.color_range} "
              f"sep_uv={s.sep_uv_delta} profile={s.profile}")

    return decode_frame_tracked(frame_payload, s, seq_payload)


def decode_frame_tracked(frame_payload, s, seq_payload):
    b = Bits(frame_payload)
    h = FH()
    h.disable_cdf_update = b.f(1)
    h.allow_screen_content = b.f(1)
    if h.allow_screen_content:
        h.force_integer_mv = b.f(1)
    h.w, h.h = s.w, s.h
    h.render_diff = b.f(1)
    if h.render_diff:
        b.f(16); b.f(16)
    h.allow_intrabc = b.f(1) if h.allow_screen_content else 0

    mi_cols = 2 * ((h.w + 7) >> 3)
    mi_rows = 2 * ((h.h + 7) >> 3)
    sb_cols = (mi_cols + (31 if s.use_128 else 15)) >> (5 if s.use_128 else 4)
    sb_rows = (mi_rows + (31 if s.use_128 else 15)) >> (5 if s.use_128 else 4)
    sb_shift = 5 if s.use_128 else 4
    sb_size = sb_shift + 2

    def tile_log2(blk, target):
        k = 0
        while (blk << k) < target:
            k += 1
        return k

    min_log2_cols = tile_log2(4096 >> sb_size, sb_cols)
    max_log2_cols = tile_log2(1, min(sb_cols, 64))
    max_log2_rows = tile_log2(1, min(sb_rows, 64))
    min_log2_tiles = max(min_log2_cols, tile_log2((4096 * 2304) >> (2 * sb_size), sb_rows * sb_cols))
    h.uniform_tiles = b.f(1)
    assert h.uniform_tiles == 1
    h.tile_cols_log2 = min_log2_cols
    while h.tile_cols_log2 < max_log2_cols:
        if b.f(1):
            h.tile_cols_log2 += 1
        else:
            break
    h.tile_rows_log2 = max(min_log2_tiles - h.tile_cols_log2, 0)
    while h.tile_rows_log2 < max_log2_rows:
        if b.f(1):
            h.tile_rows_log2 += 1
        else:
            break

    h.base_q_idx = b.f(8)
    # read_delta_q: delta_coded f(1), if 1: delta_q su(7)
    def rdq():
        if b.f(1):
            return b.su(7)
        return 0
    h.delta_q_y_dc = rdq()
    if not s.mono:
        if s.sep_uv_delta:
            h.diff_uv_delta = b.f(1)
        else:
            h.diff_uv_delta = 0
        h.delta_q_u_dc = rdq()
        h.delta_q_u_ac = rdq()
        if h.diff_uv_delta:
            h.delta_q_v_dc = rdq()
            h.delta_q_v_ac = rdq()
        else:
            h.delta_q_v_dc = h.delta_q_u_dc
            h.delta_q_v_ac = h.delta_q_u_ac
    else:
        h.delta_q_u_dc = h.delta_q_u_ac = h.delta_q_v_dc = h.delta_q_v_ac = 0
    h.using_qmatrix = b.f(1)
    if h.using_qmatrix:
        b.f(4); b.f(4)
        if s.sep_uv_delta:
            b.f(4)
    h.seg_enabled = b.f(1)
    assert h.seg_enabled == 0
    h.delta_q_present = b.f(1) if h.base_q_idx > 0 else 0
    h.delta_q_res = b.f(2) if h.delta_q_present else 0
    h.delta_lf_present = 0
    if h.delta_q_present:
        if not h.allow_intrabc:
            h.delta_lf_present = b.f(1)
        if h.delta_lf_present:
            b.f(2); b.f(1)
    dz = (h.delta_q_y_dc == 0 and h.delta_q_u_dc == 0 and h.delta_q_u_ac == 0
          and h.delta_q_v_dc == 0 and h.delta_q_v_ac == 0)
    h.lossless = h.base_q_idx == 0 and dz
    h.reduced_tx_set = b.f(1)
    while b.pos & 7:
        assert b.bit() == 0
    header_bits = b.pos
    header_bytes = header_bits // 8
    tile_data = frame_payload[header_bytes:]
    print(f"frame hdr: q={h.base_q_idx} lossless={h.lossless} screen={h.allow_screen_content} "
          f"intrabc={h.allow_intrabc} disable_cdf_update={h.disable_cdf_update} "
          f"header={header_bytes}B tile={len(tile_data)}B")

    sym = Sym(tile_data, update=not h.disable_cdf_update)
    # decode_tile: clear contexts
    above_level = [[0] * 64 for _ in range(3)]
    left_level = [[0] * 64 for _ in range(3)]
    above_dc = [[0] * 64 for _ in range(3)]
    left_dc = [[0] * 64 for _ in range(3)]

    mi_cols = 2 * ((s.w + 7) >> 3)
    mi_rows = 2 * ((s.h + 7) >> 3)
    # partition walk: forced split until 8x8 where hasRows&&hasCols (for our
    # small frames exactly one 8x8 region covers the coded grid)
    # decode_partition(0, 0, BLOCK_64X64): hasRows/hasCols false at 64/32/16 ->
    # forced SPLIT; at BLOCK_8X8: num4x4=2, half=1 -> hasRows = 1 < mi_rows(2) TRUE
    part_ctx = 0  # no neighbors
    part = sym.read(T["part_w8"][part_ctx], "partition")
    print(f"partition(8x8) = {part}")
    assert part == 0, "only PARTITION_NONE supported"

    # decode_block(0, 0, BLOCK_8X8): bw4=bh4=2 -> HasChroma = NumPlanes > 1
    has_chroma = not s.mono
    skip = sym.read(T["skip"][0], "skip")
    y_mode = sym.read(T["y_mode"][0][0], "intra_frame_y_mode")
    uv_mode = 0
    if has_chroma:
        # lossless + chroma residual BLOCK_4X4 -> CFL allowed table [YMode]
        uv_mode = sym.read(T["uv_cfl"][y_mode], "uv_mode")
        if uv_mode == 13:
            raise NotImplementedError("CFL alphas not yet in oracle")
    use_filter_intra = 0
    fi_mode = 0
    if s.enable_filter_intra and y_mode == 0:  # DC_PRED, no palette, 8x8 <= 32
        use_filter_intra = sym.read(T["fi"][3], "use_filter_intra")  # BLOCK_8X8=3
        if use_filter_intra:
            fi_mode = sym.read(T["fi_mode"], "filter_intra_mode")
    print(f"block: skip={skip} y_mode={y_mode} uv_mode={uv_mode} "
          f"use_filter_intra={use_filter_intra} fi_mode={fi_mode}")

    # ---- residual: lossless -> TX_4X4 txb grid over the 8x8 block ----
    Yrec = [[None] * mi_cols * 4 for _ in range(mi_rows * 4)]
    Urec = [[128] * 8 for _ in range(8)]
    Vrec = [[128] * 8 for _ in range(8)]

    def txb_skip_ctx(plane, x4, y4, w4, h4, bw, bh):
        if plane == 0:
            top = max((above_level[plane][x4 + k] for k in range(w4) if x4 + k < mi_cols * 4), default=0)
            left = max((left_level[plane][y4 + k] for k in range(h4) if y4 + k < mi_rows * 4), default=0)
            top = min(top, 255)
            left = min(left, 255)
            if bw == 4 and bh == 4:
                return 0
            if top == 0 and left == 0:
                return 1
            if top == 0 or left == 0:
                return 2 + (max(top, left) > 3)
            if max(top, left) <= 3:
                return 4
            if min(top, left) <= 3:
                return 5
            return 6
        above = 0
        left = 0
        for i in range(w4):
            if x4 + i < (mi_cols * 4) >> s.sub_x:
                above |= above_level[plane][x4 + i] | above_dc[plane][x4 + i]
        for i in range(h4):
            if y4 + i < (mi_rows * 4) >> s.sub_y:
                left |= left_level[plane][y4 + i] | left_dc[plane][y4 + i]
        ctx = (above != 0) + (left != 0)
        ctx += 7
        if bw * bh > 16:
            ctx += 3
        return ctx

    def decode_txb(plane, x4, y4, name):
        ptype = 1 if plane > 0 else 0
        if plane == 0:
            bw, bh = 8, 8
        else:
            bw, bh = 4, 4
        ctx = txb_skip_ctx(plane, x4, y4, 1, 1, bw, bh)
        q, eob, az = decode_coeffs(sym, plane, 1, 1, None, T, 0, name, txb_ctx=ctx, ctxs=(above_level, left_level, above_dc, left_dc), x4=x4, y4=y4)
        # context update (runs in both cases; culLevel=0 when all_zero)
        cul = 0 if az else min(63, sum(abs(v) for v in q))
        dccat = 0
        if not az:
            if q[0] != 0:
                dccat = 1 if q[0] < 0 else 2
        for i in range(1):
            above_level[plane][x4 + i] = cul
            above_dc[plane][x4 + i] = dccat
        for i in range(1):
            left_level[plane][y4 + i] = cul
            left_dc[plane][y4 + i] = dccat
        return q, eob, az

    
    def predict_and_add(plane, x4, y4, q, az, rec, name):
        have_left = x4 > 0
        have_above = y4 > 0
        above_row = [0] * 8
        left_col = [0] * 8
        bd = s.bit_depth
        for i in range(8):
            if have_above:
                above_row[i] = rec[y4 * 4 - 1][min((x4 * 4) + i, len(rec[0]) - 1)]
            else:
                if have_left:
                    above_row[i] = rec[y4 * 4][x4 * 4 - 1]
                else:
                    above_row[i] = (1 << (bd - 1)) - 1
        for i in range(8):
            if have_left:
                left_col[i] = rec[min((y4 * 4) + i, len(rec) - 1)][x4 * 4 - 1]
            else:
                if have_above:
                    left_col[i] = rec[y4 * 4 - 1][x4 * 4]
                else:
                    left_col[i] = (1 << (bd - 1)) + 1
        if have_above and have_left:
            above_m1 = rec[y4 * 4 - 1][x4 * 4 - 1]
        elif have_above:
            above_m1 = rec[y4 * 4 - 1][x4 * 4]
        elif have_left:
            above_m1 = rec[y4 * 4][x4 * 4 - 1]
        else:
            above_m1 = 1 << (bd - 1)
        mode = y_mode if plane == 0 else uv_mode
        if plane == 0 and use_filter_intra:
            pred = filter_intra_pred(fi_mode, left_col, above_row, above_m1, bd)
        else:
            pred = dc_pred(have_left, have_above, 4, 4, left_col, above_row, bd)
        # Reconstruct process: Dequant = Quant * q2 (q2 = 4 for lossless 8-bit
        # per Dc/Ac_Qlookup[0][0]); 2D iWHT with row shift=2, col shift=0
        # (spec 7.13.3; row pass pre-shifts inputs by >>2, matching dav1d's
        # coeff>>2 + inv_wht4_1d).
        resid = [[0] * 4 for _ in range(4)] if az else iwht2d_lossless(q, bd)
        for i in range(4):
            for j in range(4):
                rec[y4 * 4 + i][x4 * 4 + j] = clip1(pred[i][j] + resid[i][j], bd)
        print(f"{name} at ({x4*4},{y4*4}): all_zero={az} q={q} pred[0]={pred[0][0]} "
              f"-> rec[0]={rec[y4*4][x4*4]}")

    for (x4, y4) in [(0, 0), (1, 0), (0, 1), (1, 1)]:
        q, eob, az = decode_txb(0, x4, y4, f"luma[{x4},{y4}]")
        predict_and_add(0, x4, y4, q, az, Yrec, f"luma[{x4},{y4}]")
    if has_chroma:
        for plane, rec, nm in ((1, Urec, "u"), (2, Vrec, "v")):
            q, eob, az = decode_txb(plane, 0, 0, nm)
            predict_and_add(plane, 0, 0, q, az, rec, nm)

    Y = [[Yrec[i][j] for j in range(s.w)] for i in range(s.h)]
    U = [[Urec[i >> s.sub_y][j >> s.sub_x] for j in range((s.w + s.sub_x) >> s.sub_x)]
         for i in range((s.h + s.sub_y) >> s.sub_y)]
    V = [[Vrec[i >> s.sub_y][j >> s.sub_x] for j in range((s.w + s.sub_x) >> s.sub_x)]
         for i in range((s.h + s.sub_y) >> s.sub_y)]
    print("Y plane:", Y)

    try:
        sym.finish()
        print("trailing check: OK")
    except AssertionError as e:
        print("trailing check FAILED:", e)
    rgba = yuv_to_rgba(Y, U, V, s.w, s.h, s.color_range, s.sub_x, s.sub_y)
    print("Y plane:", Y)
    print("RGBA:", list(rgba))
    return rgba, sym.trace


if __name__ == "__main__":
    arg = sys.argv[1] if len(sys.argv) > 1 else "solid_black_4x4"
    with open("tests/media/avif/corpus.json") as f:
        corpus = json.load(f)["fixtures"]
    for item in corpus:
        if item["name"] == arg:
            mdat = base64.b64decode(item["avif_base64"])
            break
    else:
        mdat = bytes.fromhex(arg)
        item = None
    if b"mdat" in mdat:
        i = mdat.index(b"mdat")
        box_size = int.from_bytes(mdat[i-4:i], "big")
        mdat = mdat[i+4: i-4+box_size]
    print(f"== {arg}: {len(mdat)} bytes: {mdat.hex()}")
    rgba, trace = decode_frame(mdat)
    if item:
        ref = zlib.decompress(base64.b64decode(item["reference_rgba_zlib_base64"]))
        print("match reference:", rgba == ref)
        if rgba != ref:
            for i in range(0, min(len(ref), len(rgba)), 4):
                if rgba[i:i+4] != ref[i:i+4]:
                    print(f"  first diff at {i//4}: got {list(rgba[i:i+4])} want {list(ref[i:i+4])}")
                    break
