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

    def read_lit(self, n, name="lit"):
        v = 0
        for _ in range(n):
            v = (v << 1) | self.read([16384, 32768, 0], name)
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



# ===========================================================================
# v2: full-frame spec-exact decoder (partition tree, general tx sizes,
# lossy dequant + inverse DCT).  Derived from spec 06/08/09/10 as noted.
# ===========================================================================

# ---- 03.symbols.md constants ----
BLOCK_4X4, BLOCK_4X8, BLOCK_8X4, BLOCK_8X8, BLOCK_8X16, BLOCK_16X8, \
    BLOCK_16X16, BLOCK_16X32, BLOCK_32X16, BLOCK_32X32, BLOCK_32X64, \
    BLOCK_64X32, BLOCK_64X64, BLOCK_64X128, BLOCK_128X64, BLOCK_128X128, \
    BLOCK_4X16, BLOCK_16X4, BLOCK_8X32, BLOCK_32X8, BLOCK_16X64, \
    BLOCK_64X16 = range(22)

NUM4_W = [1, 1, 2, 2, 2, 4, 4, 4, 8, 8, 8, 16, 16, 16, 32, 32,
          1, 4, 2, 8, 4, 16]
NUM4_H = [1, 2, 1, 2, 4, 2, 4, 8, 4, 8, 16, 8, 16, 32, 16, 32,
          4, 1, 8, 2, 16, 4]
BLOCK_W = [4 * v for v in NUM4_W]
BLOCK_H = [4 * v for v in NUM4_H]
MI_WL = [0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 0, 2, 1, 3, 2, 4]
MI_HL = [0, 1, 0, 1, 2, 1, 2, 3, 2, 3, 4, 3, 4, 5, 4, 5, 2, 0, 3, 1, 4, 2]

TX_4X4, TX_8X8, TX_16X16, TX_32X32, TX_64X64, TX_4X8, TX_8X4, TX_8X16, \
    TX_16X8, TX_16X32, TX_32X16, TX_32X64, TX_64X32, TX_4X16, TX_16X4, \
    TX_8X32, TX_32X8, TX_16X64, TX_64X16 = range(19)
TX_W = [4, 8, 16, 32, 64, 4, 8, 8, 16, 16, 32, 32, 64, 4, 16, 8, 32, 16, 64]
TX_H = [4, 8, 16, 32, 64, 8, 4, 16, 8, 32, 16, 64, 32, 16, 4, 32, 8, 64, 16]
TX_WL = [2, 3, 4, 5, 6, 2, 3, 3, 4, 4, 5, 5, 6, 2, 4, 3, 5, 4, 6]
TX_HL = [2, 3, 4, 5, 6, 3, 2, 4, 3, 5, 4, 6, 5, 4, 2, 5, 3, 6, 4]
TX_SQR = [0, 1, 2, 3, 4, 0, 0, 1, 1, 2, 2, 3, 3, 0, 0, 1, 1, 2, 2]
TX_SQR_UP = [0, 1, 2, 3, 4, 1, 1, 2, 2, 3, 3, 4, 4, 2, 2, 3, 3, 4, 4]
TRANSFORM_ROW_SHIFT = [0, 1, 2, 2, 2, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2]
MAX_TX_SIZE_RECT = [TX_4X4, TX_4X8, TX_8X4, TX_8X8, TX_8X16, TX_16X8,
                    TX_16X16, TX_16X32, TX_32X16, TX_32X32, TX_32X64,
                    TX_64X32, TX_64X64, TX_64X64, TX_64X64, TX_64X64,
                    TX_4X16, TX_16X4, TX_8X32, TX_32X8, TX_16X64, TX_64X16]
SPLIT_TX_SIZE = [TX_4X4, TX_4X4, TX_4X4, TX_4X4, TX_8X8, TX_4X4, TX_4X4,
                 TX_8X8, TX_8X8, TX_16X16, TX_16X16, TX_32X32, TX_32X32,
                 TX_4X4, TX_4X4, TX_8X8, TX_8X8, TX_16X16, TX_16X16]

# intra modes
(DC_PRED, V_PRED, H_PRED, D45_PRED, D67_PRED, D113_PRED, D157_PRED,
 D203_PRED, D247_PRED, SMOOTH_PRED, SMOOTH_V_PRED, SMOOTH_H_PRED,
 PAETH_PRED, UV_CFL_PRED) = range(14)
INTRA_MODE_CTX = [0, 1, 2, 3, 4, 4, 4, 4, 3, 0, 1, 2, 0]
# tx types
(DCT_DCT, ADST_DCT, DCT_ADST, ADST_ADST, FLIPADST_DCT, DCT_FLIPADST,
 FLIPADST_FLIPADST, ADST_FLIPADST, FLIPADST_ADST, IDTX, V_DCT, H_DCT,
 V_ADST, H_ADST, V_FLIPADST, H_FLIPADST) = range(16)
MODE_TO_TXFM = [DCT_DCT, ADST_DCT, DCT_ADST, DCT_DCT, ADST_ADST,
                ADST_DCT, DCT_ADST, DCT_ADST, ADST_DCT, ADST_ADST,
                ADST_DCT, DCT_ADST, ADST_ADST, DCT_DCT]
TX_TYPE_INV_SET1 = [IDTX, DCT_DCT, V_DCT, H_DCT, ADST_ADST, ADST_DCT, DCT_ADST]
TX_TYPE_INV_SET2 = [IDTX, DCT_DCT, ADST_ADST, ADST_DCT, DCT_ADST]
TX_CLASS_2D, TX_CLASS_VERT, TX_CLASS_HORIZ = 0, 1, 2

PARTITION_NONE, PARTITION_HORZ, PARTITION_VERT, PARTITION_SPLIT, \
    PARTITION_HORZ_A, PARTITION_HORZ_B, PARTITION_VERT_A, PARTITION_VERT_B, \
    PARTITION_HORZ_4, PARTITION_VERT_4 = range(10)

# Partition_Subsize[10][22] (03.symbols.md)
def _ps():
    t = [[0] * 22 for _ in range(10)]
    for b in range(22):
        t[PARTITION_NONE][b] = b
    # halves: horz -> same width, half height; vert -> half width, same height
    def h(bs):
        w, h = NUM4_W[bs], NUM4_H[bs]
        for cand in range(22):
            if NUM4_W[cand] == w and NUM4_H[cand] == h // 2:
                return cand
        return BLOCK_INVALID if False else None
    def v(bs):
        w, hh = NUM4_W[bs], NUM4_H[bs]
        for cand in range(22):
            if NUM4_W[cand] == w // 2 and NUM4_H[cand] == hh:
                return cand
        return None
    def q(bs):
        w, hh = NUM4_W[bs], NUM4_H[bs]
        for cand in range(22):
            if NUM4_W[cand] == w // 2 and NUM4_H[cand] == hh // 2:
                return cand
        return None
    for b in range(22):
        t[PARTITION_HORZ][b] = h(b)
        t[PARTITION_VERT][b] = v(b)
        t[PARTITION_SPLIT][b] = q(b)
        sub = q(b)
        hh, vv = h(b), v(b)
        t[PARTITION_HORZ_A][b] = sub  # two split on top... filled below
    # HORZ_A: split, split, horz-half ; HORZ_B: horz-half, split, split
    # VERT_A: split, split, vert-half(?) per spec order; VERT_B: vert-half, split, split
    for b in range(22):
        t[PARTITION_HORZ_A][b] = q(b)
        t[PARTITION_HORZ_B][b] = h(b)
        t[PARTITION_VERT_A][b] = q(b)
        t[PARTITION_VERT_B][b] = v(b)
        t[PARTITION_HORZ_4][b] = h(h(b)) if h(b) is not None else None
        t[PARTITION_VERT_4][b] = v(v(b)) if v(b) is not None else None
    return t
PARTITION_SUBSIZE = _ps()

# Cos128_Lookup (08 7.13.2.1)
COS128 = [
    4096, 4095, 4091, 4085, 4076, 4065, 4052, 4036,
    4017, 3996, 3973, 3948, 3920, 3889, 3857, 3822,
    3784, 3745, 3703, 3659, 3612, 3564, 3513, 3461,
    3406, 3349, 3290, 3229, 3166, 3102, 3035, 2967,
    2896, 2824, 2751, 2675, 2598, 2520, 2440, 2359,
    2276, 2191, 2106, 2019, 1931, 1842, 1751, 1660,
    1567, 1474, 1380, 1285, 1189, 1092, 995, 897,
    799, 700, 601, 501, 401, 301, 201, 101, 0]

def cos128(angle):
    a = angle & 255
    if a <= 64:
        return COS128[a]
    if a <= 128:
        return -COS128[128 - a]
    if a <= 192:
        return -COS128[a - 128]
    return COS128[256 - a]

def sin128(angle):
    return cos128(angle - 64)

def brev(num_bits, x):
    t = 0
    for i in range(num_bits):
        t += ((x >> i) & 1) << (num_bits - 1 - i)
    return t

def _butterfly(T, a, b, angle, flip, r):
    x = T[a] * cos128(angle) - T[b] * sin128(angle)
    y = T[a] * sin128(angle) + T[b] * cos128(angle)
    lo, hi = -(1 << (r - 1)), (1 << (r - 1)) - 1
    va, vb = round2s(x, 12), round2s(y, 12)
    if flip:
        T[a], T[b] = vb, va
    else:
        T[a], T[b] = va, vb

def _hadamard(T, a, b, flip, r):
    if flip:
        a, b = b, a
    x, y = T[a], T[b]
    lo, hi = -(1 << (r - 1)), (1 << (r - 1)) - 1
    T[a] = max(lo, min(hi, x + y))
    T[b] = max(lo, min(hi, x - y))

def round2s(v, n):
    # Round2 for signed: (v + (1<<(n-1))) >> n with arithmetic shift
    if n <= 0:
        return v
    return (v + (1 << (n - 1))) >> n

def inv_dct1d(T, n, r):
    """Spec 7.13.2.3 Inverse DCT process, in place on list T (len 2**n)."""
    N = 1 << n
    copyT = T[:]
    for i in range(N):
        T[i] = copyT[brev(n, i)]
    def Bs(a, b, angle, flip, r=r):
        _butterfly(T, a, b, angle, flip, r)
    def Hs(a, b, flip, r=r):
        _hadamard(T, a, b, flip, r)
    if n == 6:
        for i in range(16):
            Bs(32 + i, 63 - i, 63 - 4 * brev(4, i), 0)
    if n >= 5:
        for i in range(8):
            Bs(16 + i, 31 - i, 6 + (brev(3, 7 - i) << 3), 0)
    if n == 6:
        for i in range(16):
            Hs(32 + i * 2, 33 + i * 2, i & 1)
    if n >= 4:
        for i in range(4):
            Bs(8 + i, 15 - i, 12 + (brev(2, 3 - i) << 4), 0)
    if n >= 5:
        for i in range(8):
            Hs(16 + 2 * i, 17 + 2 * i, i & 1)
    if n == 6:
        for i in range(4):
            for j in range(2):
                Bs(62 - i * 4 - j, 33 + i * 4 + j, 60 - 16 * brev(2, i) + 64 * j, 1)
    if n >= 3:
        for i in range(2):
            Bs(4 + i, 7 - i, 56 - 32 * i, 0)
    if n >= 4:
        for i in range(4):
            Hs(8 + 2 * i, 9 + 2 * i, i & 1)
    if n >= 5:
        for i in range(2):
            for j in range(2):
                Bs(30 - 4 * i - j, 17 + 4 * i + j, 24 + (j << 6) + ((1 - i) << 5), 1)
    if n == 6:
        for i in range(8):
            for j in range(2):
                Hs(32 + i * 4 + j, 35 + i * 4 - j, i & 1)
    for i in range(2):
        Bs(2 * i, 2 * i + 1, 32 + 16 * i, 1 - i)
    if n >= 3:
        for i in range(2):
            Hs(4 + 2 * i, 5 + 2 * i, i)
    if n >= 4:
        for i in range(2):
            Bs(14 - i, 9 + i, 48 + 64 * i, 1)
    if n >= 5:
        for i in range(4):
            for j in range(2):
                Hs(16 + 4 * i + j, 19 + 4 * i - j, i & 1)
    if n == 6:
        for i in range(2):
            for j in range(4):
                Bs(61 - i * 8 - j, 34 + i * 8 + j, 56 - i * 32 + (j >> 1) * 64, 1)
    for i in range(2):
        Hs(i, 3 - i, 0)
    if n >= 3:
        Bs(6, 5, 32, 1)
    if n >= 4:
        for i in range(2):
            for j in range(2):
                Hs(8 + 4 * i + j, 11 + 4 * i - j, i)
    if n >= 5:
        for i in range(4):
            Bs(29 - i, 18 + i, 48 + (i >> 1) * 64, 1)
    if n == 6:
        for i in range(4):
            for j in range(4):
                Hs(32 + 8 * i + j, 39 + 8 * i - j, i & 1)
    if n >= 3:
        for i in range(4):
            Hs(i, 7 - i, 0)
    if n >= 4:
        for i in range(2):
            Bs(13 - i, 10 + i, 32, 1)
    if n >= 5:
        for i in range(2):
            for j in range(4):
                Hs(16 + i * 8 + j, 23 + i * 8 - j, i)
    if n == 6:
        for i in range(8):
            Bs(59 - i, 36 + i, 48 if i < 4 else 112, 1)
    if n >= 4:
        for i in range(8):
            Hs(i, 15 - i, 0)
    if n >= 5:
        for i in range(4):
            Bs(27 - i, 20 + i, 32, 1)
    if n == 6:
        for i in range(8):
            Hs(32 + i, 47 - i, 0)
            Hs(48 + i, 63 - i, 1)
    if n >= 5:
        for i in range(16):
            Hs(i, 31 - i, 0)
    if n == 6:
        for i in range(8):
            Bs(55 - i, 40 + i, 32, 1)
    if n == 6:
        for i in range(32):
            Hs(i, 63 - i, 0)

SINPI = [1321, 2482, 3344, 3803]

def inv_adst4(T, r):
    s = [0] * 7
    s[0] = SINPI[0] * T[0]
    s[1] = SINPI[1] * T[0]
    s[2] = SINPI[2] * T[1]
    s[3] = SINPI[3] * T[2]
    s[4] = SINPI[0] * T[2]
    s[5] = SINPI[1] * T[3]
    s[6] = SINPI[3] * T[3]
    a7 = T[0] - T[2]
    b7 = a7 + T[3]
    s[0] = s[0] + s[3]
    s[1] = s[1] - s[4]
    s[3] = s[2]
    s[2] = SINPI[2] * b7
    s[0] = s[0] + s[5]
    s[1] = s[1] - s[6]
    x0 = s[0] + s[3]
    x1 = s[1] + s[3]
    x2 = s[2]
    x3 = s[0] + s[1]
    x3 = x3 - s[3]
    T[0] = round2s(x0, 12)
    T[1] = round2s(x1, 12)
    T[2] = round2s(x2, 12)
    T[3] = round2s(x3, 12)

def _adst_in_perm(T, n):
    n0 = 1 << n
    copyT = T[:]
    for i in range(n0):
        idx = (i - 1) if (i & 1) else (n0 - i - 1)
        T[i] = copyT[idx]

def _adst_out_perm(T, n):
    n0 = 1 << n
    copyT = T[:]
    for i in range(n0):
        a = (i >> 3) & 1
        b = ((i >> 2) & 1) ^ ((i >> 3) & 1)
        c = ((i >> 1) & 1) ^ ((i >> 2) & 1)
        d = (i & 1) ^ ((i >> 1) & 1)
        idx = ((d << 3) | (c << 2) | (b << 1) | a) >> (4 - n)
        T[i] = (-copyT[idx]) if (i & 1) else copyT[idx]

def inv_adst(T, n, r):
    if n == 2:
        inv_adst4(T, r)
        return
    def Bs(a, b, angle, flip=1):
        _butterfly(T, a, b, angle, flip, r)
    def Hs(a, b):
        _hadamard(T, a, b, 0, r)
    if n == 3:
        _adst_in_perm(T, 3)
        for i in range(4):
            Bs(2 * i, 2 * i + 1, 60 - 16 * i)
        for i in range(4):
            Hs(i, 4 + i)
        for i in range(2):
            Bs(4 + 3 * i, 5 + i, 48 - 32 * i)
        for j in range(2):
            for i in range(2):
                Hs(4 * j + i, 2 + 4 * j + i)
        for i in range(2):
            Bs(2 + 4 * i, 3 + 4 * i, 32)
        _adst_out_perm(T, 3)
    else:
        _adst_in_perm(T, 4)
        for i in range(8):
            Bs(2 * i, 2 * i + 1, 62 - 8 * i)
        for i in range(8):
            Hs(i, 8 + i)
        for i in range(2):
            Bs(8 + 2 * i, 9 + 2 * i, 56 - 32 * i)
            Bs(13 + 2 * i, 12 + 2 * i, 8 + 32 * i)
        for j in range(2):
            for i in range(4):
                Hs(8 * j + i, 4 + 8 * j + i)
        for j in range(2):
            for i in range(2):
                Bs(4 + 8 * j + 3 * i, 5 + 8 * j + i, 48 - 32 * i)
        for j in range(4):
            for i in range(2):
                Hs(4 * j + i, 2 + 4 * j + i)
        for i in range(4):
            Bs(2 + 4 * i, 3 + 4 * i, 32)
        _adst_out_perm(T, 4)

def inv_identity(T, n):
    if n == 2:
        for i in range(4):
            T[i] = round2s(T[i] * 5793, 12)
    elif n == 3:
        for i in range(8):
            T[i] = T[i] * 2
    elif n == 4:
        for i in range(16):
            T[i] = round2s(T[i] * 11586, 12)
    elif n == 5:
        for i in range(32):
            T[i] = T[i] * 4

def inv_wht1d_spec(T, shift, r):
    # spec 7.13.2.10: same butterfly as iwht1d with input shift + clamp
    a = T[0] >> shift; c = T[1] >> shift; d = T[2] >> shift; b = T[3] >> shift
    a += c
    d -= b
    e = (a - d) >> 1
    b = e - b
    c = e - c
    a -= b
    d += c
    lo, hi = -(1 << (r - 1)), (1 << (r - 1)) - 1
    T[0] = max(lo, min(hi, a))
    T[1] = max(lo, min(hi, b))
    T[2] = max(lo, min(hi, c))
    T[3] = max(lo, min(hi, d))

# ---- extra cdf tables ----
T["part_w16"] = table("Default_Partition_W16_Cdf", [4, 11])
T["part_w32"] = table("Default_Partition_W32_Cdf", [4, 11])
T["part_w64"] = table("Default_Partition_W64_Cdf", [4, 11])
T["part_w128"] = table("Default_Partition_W128_Cdf", [4, 9])
T["eob_pt_32"] = table("Default_Eob_Pt_32_Cdf", [4, 2, 2, 7])
T["eob_pt_64"] = table("Default_Eob_Pt_64_Cdf", [4, 2, 2, 8])
T["eob_pt_128"] = table("Default_Eob_Pt_128_Cdf", [4, 2, 2, 9])
T["eob_pt_256"] = table("Default_Eob_Pt_256_Cdf", [4, 2, 2, 10])
T["eob_pt_512"] = table("Default_Eob_Pt_512_Cdf", [4, 2, 11])
T["eob_pt_1024"] = table("Default_Eob_Pt_1024_Cdf", [4, 2, 12])
T["txtp_intra1"] = table("Default_Intra_Tx_Type_Set1_Cdf", [2, 13, 8])
T["txtp_intra2"] = table("Default_Intra_Tx_Type_Set2_Cdf", [3, 13, 6])
T["angle_delta"] = table("Default_Angle_Delta_Cdf", [8, 8])
T["scan_8x8"] = table("Default_Scan_8x8", [64])
T["scan_4x8"] = table("Default_Scan_4x8", [32])
T["scan_8x4"] = table("Default_Scan_8x4", [32])
T["scan_8x16"] = table("Default_Scan_8x16", [128])
T["scan_16x8"] = table("Default_Scan_16x8", [128])
T["scan_16x32"] = table("Default_Scan_16x32", [512])
T["scan_32x16"] = table("Default_Scan_32x16", [512])
T["scan_32x32"] = table("Default_Scan_32x32", [1024])
T["scan_4x16"] = table("Default_Scan_4x16", [64])
T["scan_16x4"] = table("Default_Scan_16x4", [64])
T["scan_8x32"] = table("Default_Scan_8x32", [256])
T["scan_32x8"] = table("Default_Scan_32x8", [256])
T["scan_16x16"] = table("Default_Scan_16x16", [256])
T["sig_ref_off"] = table("Sig_Ref_Diff_Offset", [3, 5, 2])
T["adj_tx_size"] = [0, 1, 2, 3, 3, 5, 6, 7, 8, 9, 10, 3, 3, 13, 14, 15, 16, 9, 10]

with open(f"{SPEC}/09.parsing.process.md") as f:
    TABLES_MD09 = f.read()

def load_table09(name):
    global TABLES_MD
    saved = TABLES_MD
    TABLES_MD = TABLES_MD09
    try:
        return load_table(name)
    finally:
        TABLES_MD = saved

T["base_off_2d"] = reshape(load_table09("Coeff_Base_Ctx_Offset"), [19, 5, 5])
T["cfl_sign"] = table("Default_Cfl_Sign_Cdf", [9])
T["cfl_alpha"] = table("Default_Cfl_Alpha_Cdf", [6, 17])
T["tx8"] = table("Default_Tx_8x8_Cdf", [3, 3])
T["tx16"] = table("Default_Tx_16x16_Cdf", [3, 4])
T["tx32"] = table("Default_Tx_32x32_Cdf", [3, 4])
T["tx64"] = table("Default_Tx_64x64_Cdf", [3, 4])
T["filter_taps"] = table("Intra_Filter_Taps", [5, 8, 7])
T["mag_ref_off"] = [[(0, 1), (1, 0), (1, 1)],
                    [(0, 1), (1, 0), (0, 2)],
                    [(0, 1), (1, 0), (2, 0)]]

# Qlookup from 08.decoding.process.md
with open(f"{SPEC}/08.decoding.process.md") as f:
    TABLES_MD08 = f.read()

def load_table08(name):
    global TABLES_MD
    saved = TABLES_MD
    TABLES_MD = TABLES_MD08
    try:
        return load_table(name)
    finally:
        TABLES_MD = saved

DC_Q = reshape(load_table08("Dc_Qlookup"), [3, 256])
AC_Q = reshape(load_table08("Ac_Qlookup"), [3, 256])

def dc_q(bd, b):
    return DC_Q[(bd - 8) >> 1][max(0, min(255, b))]

def ac_q(bd, b):
    return AC_Q[(bd - 8) >> 1][max(0, min(255, b))]

def get_qctx(base_q_idx):
    if base_q_idx <= 20:
        return 0
    if base_q_idx <= 60:
        return 1
    if base_q_idx <= 120:
        return 2
    return 3

# ---- scans ----
def get_default_scan(txSz):
    if txSz == TX_4X4:
        return SCAN4X4
    key = {TX_8X8: "scan_8x8", TX_16X16: "scan_16x16", TX_32X32: "scan_32x32",
           TX_64X64: "scan_32x32", TX_4X8: "scan_4x8", TX_8X4: "scan_8x4",
           TX_8X16: "scan_8x16", TX_16X8: "scan_16x8", TX_16X32: "scan_16x32",
           TX_32X16: "scan_32x16", TX_32X64: "scan_32x32", TX_64X32: "scan_32x32",
           TX_4X16: "scan_4x16", TX_16X4: "scan_16x4", TX_8X32: "scan_8x32",
           TX_32X8: "scan_32x8", TX_16X64: "scan_16x32", TX_64X16: "scan_32x16"}[txSz]
    return T[key]

SCAN4X4 = [0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15]

def get_tx_class(txType):
    if txType in (V_DCT, V_ADST, V_FLIPADST):
        return TX_CLASS_VERT
    if txType in (H_DCT, H_ADST, H_FLIPADST):
        return TX_CLASS_HORIZ
    return TX_CLASS_2D

def get_coeff_base_ctx(txSz, plane, blockX, blockY, pos, c, isEob, Quant, txType):
    adj = T["adj_tx_size"][txSz]
    bwl = TX_WL[adj]
    width = 1 << bwl
    height = TX_H[adj]
    if isEob:
        if c == 0:
            return 42 - 4
        if c <= (height << bwl) // 8:
            return 42 - 3
        if c <= (height << bwl) // 4:
            return 42 - 2
        return 42 - 1
    txClass = get_tx_class(txType)
    row = pos >> bwl
    col = pos - (row << bwl)
    mag = 0
    for idx in range(5):
        rr = row + T["sig_ref_off"][txClass][idx][0]
        cc = col + T["sig_ref_off"][txClass][idx][1]
        if 0 <= rr < height and 0 <= cc < width:
            mag += min(abs(Quant[(rr << bwl) + cc]), 3)
    ctx = min((mag + 1) >> 1, 4)
    if txClass == TX_CLASS_2D:
        if row == 0 and col == 0:
            return 0
        return ctx + T["base_off_2d"][txSz][min(row, 4)][min(col, 4)]
    idx = row if txClass == TX_CLASS_VERT else col
    return ctx + [26, 31, 36][min(idx, 2)]

def get_br_ctx(txSz, plane, x4, y4, pos, Quant, txType):
    adj = T["adj_tx_size"][txSz]
    bwl = TX_WL[adj]
    txw = TX_W[adj]
    txh = TX_H[adj]
    row = pos >> bwl
    col = pos - (row << bwl)
    mag = 0
    txClass = get_tx_class(txType)
    for idx in range(3):
        rr = row + T["mag_ref_off"][txClass][idx][0]
        cc = col + T["mag_ref_off"][txClass][idx][1]
        if 0 <= rr < txh and 0 <= cc < (1 << bwl):
            mag += min(abs(Quant[rr * txw + cc]), 12 + 2 + 1)
    mag = min((mag + 1) >> 1, 6)
    if pos == 0:
        ctx = mag
    elif txClass == TX_CLASS_2D:
        if row < 2 and col < 2:
            ctx = mag + 7
        else:
            ctx = mag + 14
    elif txClass == TX_CLASS_HORIZ:
        ctx = mag + (7 if col == 0 else 14)
    else:
        ctx = mag + (7 if row == 0 else 14)
    return ctx



# ---- v2 decoder ----
DIRECTIONAL = set(range(V_PRED, D247_PRED + 1))
CFL_SIGN_ZERO, CFL_SIGN_NEG, CFL_SIGN_POS = 0, 1, 2

def get_plane_residual_size_v2(subsize, plane, s):
    subx = s.sub_x if plane > 0 else 0
    suby = s.sub_y if plane > 0 else 0
    # Subsampled_Size from 06: derive by halving dims at least 1 in 4x4 units
    w = max(1, NUM4_W[subsize] >> subx)
    h = max(1, NUM4_H[subsize] >> suby)
    for cand in range(22):
        if NUM4_W[cand] == w and NUM4_H[cand] == h:
            return cand
    raise ValueError("no subsampled size")

def get_tx_size_v2(plane, txSz, subSize, s):
    if plane == 0:
        return txSz
    uvTx = MAX_TX_SIZE_RECT[get_plane_residual_size_v2(subSize, plane, s)]
    if TX_W[uvTx] == 64 or TX_H[uvTx] == 64:
        if TX_W[uvTx] == 16:
            return TX_16X32
        if TX_H[uvTx] == 16:
            return TX_32X16
        return TX_32X32
    return uvTx

def get_tx_set(txSz, reduced):
    sq = TX_SQR[txSz]
    squ = TX_SQR_UP[txSz]
    if squ > TX_32X32:
        return 0
    if squ == TX_32X32:
        return 0
    if reduced:
        return 2
    if sq == TX_16X16:
        return 2
    return 1

def compute_tx_type_v2(plane, txSz, tx_types, x4, y4, uv_mode, s):
    squ = TX_SQR_UP[txSz]
    if squ > TX_32X32:
        return DCT_DCT
    if plane == 0:
        return tx_types[y4][x4]
    tt = MODE_TO_TXFM[uv_mode]
    return tt

def split_or_cdf(part_cdf, bSize, horz):
    # 09: psum over chosen partitions; cdf = [32768 - psum, 32768, 0]
    if horz:
        p = [PARTITION_VERT, PARTITION_SPLIT, PARTITION_HORZ_A,
             PARTITION_VERT_A, PARTITION_VERT_B]
        if bSize != BLOCK_128X128:
            p.append(PARTITION_VERT_4)
    else:
        p = [PARTITION_HORZ, PARTITION_SPLIT, PARTITION_HORZ_A,
             PARTITION_HORZ_B, PARTITION_VERT_A]
        if bSize != BLOCK_128X128:
            p.append(PARTITION_HORZ_4)
    psum = 0
    for k in p:
        psum += part_cdf[k] - part_cdf[k - 1] if k > 0 else part_cdf[k]
    return [(1 << 15) - psum, 1 << 15, 0]

def predict_block(plane, x4, y4, bw4, bh4, rec, mode, use_fi, fi_mode, s,
                  ady, fw4=0, fh4=0):
    """Intra prediction (7.11.2) for a txb region. fw4/fh4: frame dims in 4px units."""
    bd = s.bit_depth
    w, h = bw4 * 4, bh4 * 4
    x, y = x4 * 4, y4 * 4
    if fw4 == 0:
        fw4 = (s.w + 3) >> 2
        fh4 = (s.h + 3) >> 2
    have_top = y4 > 0
    have_left = x4 > 0
    have_topright = have_top and (x4 + bw4 < fw4)
    have_bottomleft = have_left and (y4 + bh4 < fh4)
    n = w + h
    above = [0] * (2 * w + h)
    left = [0] * (2 * h + w)
    # above row i = 0..(have_topright ? 2w : w) - 1, extended to w+h for generic use
    if have_top:
        limit = x + (2 * w if have_topright else w) - 1
        limit = min(limit, fw4 * 4 - 1)
        for i in range(2 * w + h):
            above[i] = rec[y - 1][min(limit, x + i)]
    elif have_left:
        for i in range(2 * w + h):
            above[i] = rec[y][x - 1]
    else:
        v = (1 << (bd - 1)) - 1
        for i in range(2 * w + h):
            above[i] = v
    if have_left:
        limit = y + (2 * h if have_bottomleft else h) - 1
        limit = min(limit, fh4 * 4 - 1)
        for i in range(2 * h + w):
            left[i] = rec[min(limit, y + i)][x - 1]
    elif have_top:
        for i in range(2 * h + w):
            left[i] = rec[y - 1][x]
    else:
        v = (1 << (bd - 1)) + 1
        for i in range(2 * h + w):
            left[i] = v
    # corner
    if have_top and have_left:
        corner = rec[y - 1][x - 1]
    elif have_top:
        corner = rec[y - 1][x]
    elif have_left:
        corner = rec[y][x - 1]
    else:
        corner = 1 << (bd - 1)
    if use_fi and plane == 0:
        return _filter_intra_rect(fi_mode, left, above, corner, h, w, bd)
    if mode == UV_CFL_PRED:
        mode = DC_PRED  # CFL: DC first, adjustment applied by caller
    if mode == DC_PRED:
        return _pred_dc(have_left, have_top, w, h, left, above, bd)
    if mode == V_PRED:
        return [[above[j] for j in range(w)] for _ in range(h)]
    if mode == H_PRED:
        return [[left[i] for _ in range(w)] for i in range(h)]
    if mode == PAETH_PRED:
        pred = [[0] * w for _ in range(h)]
        for i in range(h):
            for j in range(w):
                base = above[j] + left[i] - corner
                pa = abs(base - above[j])
                pl = abs(base - left[i])
                pc = abs(base - corner)
                if pa <= pl and pa <= pc:
                    pred[i][j] = above[j]
                elif pl <= pc:
                    pred[i][j] = left[i]
                else:
                    pred[i][j] = corner
        return pred
    if mode in (SMOOTH_PRED, SMOOTH_V_PRED, SMOOTH_H_PRED):
        return _sm_pred(mode, left, above, corner, w, h)
    if 0 <= mode <= 8:
        A = Edge(above[:w + h])
        L = Edge(left[:w + h])
        A[-1] = corner
        L[-1] = corner
        return _pred_directional(mode, ady, plane, A, L, w, h,
                                 x4, y4, s, maxX, maxY)
    raise NotImplementedError(f"intra mode {mode} prediction")

def _pred_dc(have_left, have_above, w, h, left, above, bd):
    if have_left and have_above:
        ssum = sum(above[:w]) + sum(left[:h])
        r = (w + h) >> 1
        return [[(ssum + r) // (w + h)] * w for _ in range(h)]
    if have_above:
        ssum = sum(above[:w])
        r = (w + 1) >> 1  # hmm: spec DC
        return [[(ssum + r) // w] * w for _ in range(h)]
    if have_left:
        ssum = sum(left[:h])
        r = (h + 1) >> 1
        return [[(ssum + r) // h] * w for _ in range(h)]
    return [[1 << (bd - 1)] * w for _ in range(h)]

def _filter_intra_rect(fi_mode, left, above, corner, h, w, bd):
    """Spec 7.11.2.3 recursive filter intra prediction (w x h)."""
    taps = T["filter_taps"]
    pred = [[0] * w for _ in range(h)]
    w4 = w >> 2
    h2 = h >> 1
    for i2 in range(h2):
        for j4 in range(w4):
            p = [0] * 7
            for i in range(7):
                if i < 5:
                    if i2 == 0:
                        idx = (j4 << 2) + i - 1
                        p[i] = corner if idx < 0 else above[idx]
                    elif j4 == 0 and i == 0:
                        p[i] = left[(i2 << 1) - 1] if i2 > 0 else corner
                    else:
                        p[i] = pred[(i2 << 1) - 1][(j4 << 2) + i - 1]
                else:
                    if j4 == 0:
                        p[i] = left[(i2 << 1) + i - 5]
                    else:
                        p[i] = pred[(i2 << 1) + i - 5][(j4 << 2) - 1]
            for i1 in range(2):
                for j1 in range(4):
                    pr = 0
                    for i in range(7):
                        pr += taps[fi_mode][(i1 << 2) + j1][i] * p[i]
                    pred[(i2 << 1) + i1][(j4 << 2) + j1] = clip1(round2s(pr, 4), bd)
    return pred

def reconstruct_v2(Quant, txSz, txType, bd, lossless, q2dc, q2ac):
    w, h = TX_W[txSz], TX_H[txSz]
    dqDenom = 2 if txSz in (TX_32X32, TX_16X32, TX_32X16, TX_16X64, TX_64X16) else \
        (4 if txSz in (TX_64X64, TX_32X64, TX_64X32) else 1)
    deq = [[0] * w for _ in range(h)]
    for i in range(h):
        for j in range(w):
            qv = Quant[i * w + j]
            if qv == 0:
                continue
            q2 = q2dc if (i == 0 and j == 0) else q2ac
            dq = qv * q2
            sign = -1 if dq < 0 else 1
            dq2 = sign * (abs(dq) & 0xFFFFFF) // dqDenom
            deq[i][j] = max(-(1 << (7 + bd)), min((1 << (7 + bd)) - 1, dq2))
    rowShift = 0 if lossless else TRANSFORM_ROW_SHIFT[txSz]
    colShift = 0 if lossless else 4
    rowClampRange = bd + 8
    colClampRange = max(bd + 6, 16)
    M = [row[:] for row in deq]
    tw2 = 1 if abs(TX_WL[txSz] - TX_HL[txSz]) == 1 else 0
    for i in range(h):
        T = [M[i][j] if (i < 32 and j < 32) else 0 for j in range(w)]
        if tw2:
            T = [round2s(v * 2896, 12) for v in T]
        if lossless:
            inv_wht1d_spec(T, 2, colClampRange)
        else:
            rowtype = _row_tx_type(txType)
            if rowtype == 0:
                inv_dct1d(T, TX_WL[txSz], rowClampRange)
            elif rowtype == 1:
                inv_adst(T, TX_WL[txSz], rowClampRange)
                if txType in (DCT_FLIPADST, FLIPADST_FLIPADST, ADST_FLIPADST, H_FLIPADST):
                    T.reverse()
            else:
                inv_identity(T, TX_WL[txSz])
        for j in range(w):
            M[i][j] = max(-(1 << (colClampRange - 1)),
                          min((1 << (colClampRange - 1)) - 1, round2s(T[j], rowShift)))
    out = [[0] * w for _ in range(h)]
    for j in range(w):
        T = [M[i][j] for i in range(h)]
        if tw2:
            T = [round2s(v * 2896, 12) for v in T]
        if lossless:
            inv_wht1d_spec(T, 0, colClampRange)
        else:
            coltype = _col_tx_type(txType)
            if coltype == 0:
                inv_dct1d(T, TX_HL[txSz], colClampRange)
            elif coltype == 1:
                inv_adst(T, TX_HL[txSz], colClampRange)
                if txType in (FLIPADST_DCT, FLIPADST_FLIPADST, FLIPADST_ADST, V_FLIPADST):
                    T.reverse()
            else:
                inv_identity(T, TX_HL[txSz])
        for i in range(h):
            out[i][j] = round2s(T[i], colShift)
    return out

def _row_tx_type(txType):
    if txType in (DCT_DCT, ADST_DCT, FLIPADST_DCT, V_DCT):
        return 0  # DCT
    if txType in (DCT_ADST, ADST_ADST, DCT_FLIPADST, FLIPADST_FLIPADST,
                  ADST_FLIPADST, FLIPADST_ADST, H_ADST, H_FLIPADST):
        return 1  # ADST
    return 2  # identity

def _col_tx_type(txType):
    if txType in (DCT_DCT, DCT_ADST, DCT_FLIPADST, V_DCT):
        return 0
    if txType in (ADST_DCT, ADST_ADST, FLIPADST_DCT, FLIPADST_FLIPADST,
                  ADST_FLIPADST, FLIPADST_ADST, V_ADST, V_FLIPADST):
        return 1
    return 2

def decode_coeffs_v2(sym, plane, txSz, txType, qctx, name, txb_ctx, ctxs,
                     x4, y4, bw4, bh4, mode=DC_PRED, reduced=False, lossless=False):
    above_level, left_level, above_dc, left_dc = ctxs
    ptype = 1 if plane > 0 else 0
    tw4, th4 = TX_W[txSz] >> 2, TX_H[txSz] >> 2
    txSzCtx = (TX_SQR[txSz] + TX_SQR_UP[txSz] + 1) >> 1
    w, h = TX_W[txSz], TX_H[txSz]
    all_zero = sym.read(T["txb_skip"][qctx][txSzCtx][txb_ctx], f"{name}all_zero")
    Quant = [0] * (w * h)
    if all_zero:
        return Quant, 0, True, DCT_DCT
    if plane == 0:
        setv = get_tx_set(txSz, reduced)
        if setv > 0 and not lossless:
            mn = TX_SQR[txSz]
            if reduced or mn == TX_16X16:
                idx = sym.read(T["txtp_intra2"][mn][mode], f"{name}intra_tx_type")
                txType = TX_TYPE_INV_SET2[idx]
            else:
                idx = sym.read(T["txtp_intra1"][mn][mode], f"{name}intra_tx_type")
                txType = TX_TYPE_INV_SET1[idx]
        else:
            txType = DCT_DCT
    tx_class = get_tx_class(txType)
    if tx_class != TX_CLASS_2D:
        raise NotImplementedError("1D tx class scans")
    scan = get_default_scan(txSz)
    ems = min(TX_WL[txSz], 5) + min(TX_HL[txSz], 5) - 4
    eob_tabs = [T["eob_pt_16"], T["eob_pt_32"], T["eob_pt_64"],
                T["eob_pt_128"], T["eob_pt_256"], T["eob_pt_512"],
                T["eob_pt_1024"]]
    if ems <= 4:
        eobPt = sym.read(eob_tabs[ems][qctx][ptype][0], f"{name}eob_pt") + 1
    else:
        eobPt = sym.read(eob_tabs[ems][qctx][ptype], f"{name}eob_pt") + 1
    eob = eobPt if eobPt < 2 else (1 << (eobPt - 2)) + 1
    eobShift = max(-1, eobPt - 3)
    if eobShift >= 0:
        eob_extra = sym.read(T["eob_extra"][qctx][txSzCtx][ptype][eobPt - 3],
                             f"{name}eob_extra")
        if eob_extra:
            eob += 1 << eobShift
        for i in range(eobShift - 1, -1, -1):
            bit = sym.read([16384, 32768, 0], f"{name}eob_extra_bit")
            eob += bit << i
    for c in range(eob - 1, -1, -1):
        pos = scan[c]
        row, col = pos >> TX_WL[txSz], pos & ((1 << TX_WL[txSz]) - 1)
        if c == eob - 1:
            bctx = get_coeff_base_ctx(txSz, plane, x4, y4, pos, c, 1, Quant, txType) - 38
            level = sym.read(T["base_eob"][qctx][txSzCtx][ptype][bctx],
                             f"{name}coeff_base_eob") + 1
        else:
            bctx = get_coeff_base_ctx(txSz, plane, x4, y4, pos, c, 0, Quant, txType)
            level = sym.read(T["base"][qctx][txSzCtx][ptype][bctx],
                             f"{name}coeff_base")
        if level > 2:
            for _ in range(4):
                brc = get_br_ctx(txSz, plane, x4, y4, pos, Quant, txType)
                br = sym.read(T["br"][qctx][min(txSzCtx, 3)][ptype][brc],
                              f"{name}coeff_br")
                level += br
                if br < 3:
                    break
        Quant[pos] = level
    for c in range(eob):
        pos = scan[c]
        if Quant[pos] != 0:
            if c == 0:
                # dc_sign ctx from above/left dc contexts over the txb span
                maxX4 = len(above_dc[plane])
                maxY4 = len(left_dc[plane])
                dcSign = 0
                for k in range(tw4):
                    if x4 + k < maxX4:
                        v = above_dc[plane][x4 + k]
                        if v == 1:
                            dcSign -= 1
                        elif v == 2:
                            dcSign += 1
                for k in range(th4):
                    if y4 + k < maxY4:
                        v = left_dc[plane][y4 + k]
                        if v == 1:
                            dcSign -= 1
                        elif v == 2:
                            dcSign += 1
                sctx = 1 if dcSign < 0 else (2 if dcSign > 0 else 0)
                sign = sym.read(T["dc_sign"][qctx][ptype][sctx], f"{name}dc_sign")
            else:
                sign = sym.read([16384, 32768, 0], f"{name}sign_bit")
        else:
            sign = 0
        if Quant[pos] > 14:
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
            Quant[pos] = x + 14
        if sign:
            Quant[pos] = -Quant[pos]
    return Quant, eob, False, txType

_T_SNAPSHOT = None

def restore_cdfs():
    """Reset all default cdf tables to pristine values (Sym.read adapts in place)."""
    global _T_SNAPSHOT
    import copy as _copy
    if _T_SNAPSHOT is None:
        _T_SNAPSHOT = _copy.deepcopy(T)
    else:
        T.clear()
        T.update(_copy.deepcopy(_T_SNAPSHOT))

def decode_frame_v2(mdat, verbose=True):
    restore_cdfs()
    # split OBUs
    i = 0
    seq_payload = None
    frame_payload = None
    while i < len(mdat):
        h0 = mdat[i]
        obu_type = (h0 >> 3) & 15
        ext = (h0 >> 2) & 1
        has_size = (h0 >> 1) & 1
        i += 1
        if ext:
            i += 1
        size = 0
        shift = 0
        while True:
            b0 = mdat[i]
            i += 1
            size |= (b0 & 0x7f) << shift
            shift += 7
            if not (b0 & 0x80):
                break
        payload = mdat[i:i + size]
        i += size
        if obu_type == 1:
            seq_payload = payload
        elif obu_type == 6:
            frame_payload = payload
    s = parse_seq(seq_payload)
    return decode_frame_tracked_v2(frame_payload, s, seq_payload)

def decode_frame_tracked_v2(frame_payload, s, seq_payload):
    b = Bits(frame_payload)
    h = FH()
    h.disable_cdf_update = b.f(1)
    h.allow_screen_content = b.f(1)
    if h.allow_screen_content:
        h.force_integer_mv = b.f(1)
    h.render_diff = b.f(1)
    if h.render_diff:
        b.f(16); b.f(16)
    h.allow_intrabc = b.f(1) if h.allow_screen_content else 0

    mi_cols = 2 * ((s.w + 7) >> 3)
    mi_rows = 2 * ((s.h + 7) >> 3)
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
    min_log2_tiles = max(min_log2_cols,
                         tile_log2((4096 * 2304) >> (2 * sb_size), sb_rows * sb_cols))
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

    def rdq():
        return b.su(7) if b.f(1) else 0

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
        h.delta_q_u_dc = h.delta_q_u_ac = 0
        h.delta_q_v_dc = h.delta_q_v_ac = 0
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
    coded_lossless = h.lossless  # seg disabled
    all_lossless = coded_lossless and not s.enable_superres

    # loop_filter_params
    if not (coded_lossless or h.allow_intrabc):
        l0 = b.f(6)
        l1 = b.f(6)
        if (l0 or l1) and not s.mono:
            b.f(6); b.f(6)
        b.f(3)  # sharpness
        de = b.f(1)
        if de:
            du = b.f(1)
            assert du == 0, "loop_filter_delta_update not implemented"
            for _ in range(8):
                pass  # no update: defaults kept
    # cdef_params
    if not (coded_lossless or h.allow_intrabc or not s.enable_cdef):
        b.f(2)  # damping-3
        cdef_bits = b.f(2)
        for _ in range(1 << cdef_bits):
            b.f(4); b.f(2)
            if not s.mono:
                b.f(4); b.f(2)
    # lr_params
    if not (all_lossless or h.allow_intrabc or not s.enable_restoration):
        uses_lr = 0
        for plane in range(1 + 2 * (not s.mono)):
            lr_type = b.f(2)
            if lr_type:
                uses_lr = 1
        if uses_lr:
            raise NotImplementedError("loop restoration units")
    # read_tx_mode
    if coded_lossless:
        h.tx_mode = "only4"
    else:
        h.tx_mode = "select" if b.f(1) else "largest"
    # frame_reference_mode / skip_mode_params / warped: intra -> nothing
    h.reduced_tx_set = b.f(1)
    assert s.film_grain == 0, "film grain not implemented"
    while b.pos & 7:
        assert b.bit() == 0
    header_bytes = b.pos // 8
    tile_data = frame_payload[header_bytes:]
    print(f"frame hdr v2: q={h.base_q_idx} lossless={h.lossless} "
          f"tx_mode={h.tx_mode} reduced_tx={h.reduced_tx_set} "
          f"header={header_bytes}B tile={len(tile_data)}B")

    qctx = get_qctx(h.base_q_idx)
    sym = Sym(tile_data, update=not h.disable_cdf_update)

    above_level = [[0] * (mi_cols * 4) for _ in range(3)]
    left_level = [[0] * (mi_rows * 4) for _ in range(3)]
    above_dc = [[0] * (mi_cols * 4) for _ in range(3)]
    left_dc = [[0] * (mi_rows * 4) for _ in range(3)]

    mi_sizes = [[BLOCK_4X4] * mi_cols for _ in range(mi_rows)]
    skips = [[0] * mi_cols for _ in range(mi_rows)]
    y_modes = [[DC_PRED] * mi_cols for _ in range(mi_rows)]
    uv_modes = [[0] * mi_cols for _ in range(mi_rows)]
    PRED_STATE.update({'ym': y_modes, 'uvm': uv_modes})

    Yw, Yh = mi_cols * 4, mi_rows * 4
    padW = ((mi_cols + 7) & ~7) * 4
    padH = ((mi_rows + 7) & ~7) * 4
    Cw = (padW + s.sub_x) >> s.sub_x
    Ch = (padH + s.sub_y) >> s.sub_y
    recs = [[[128] * padW for _ in range(padH)],
            [[128] * Cw for _ in range(Ch)],
            [[128] * Cw for _ in range(Ch)]]
    tx_types = [[DCT_DCT] * Yw for _ in range(Yh)]

    def is_inside(r, c):
        return 0 <= r < mi_rows and 0 <= c < mi_cols

    def skip_ctx_luma(x4, y4, w4, h4, bw4, bh4):
        if bw4 == w4 and bh4 == h4:
            return 0
        top = 0
        left = 0
        for k in range(w4):
            if x4 + k < len(above_level[0]):
                top = max(top, min(above_level[0][x4 + k], 255))
        for k in range(h4):
            if y4 + k < len(left_level[0]):
                left = max(left, min(left_level[0][y4 + k], 255))
        if top == 0 and left == 0:
            return 1
        if top == 0 or left == 0:
            return 2 + (1 if max(top, left) > 3 else 0)
        if max(top, left) <= 3:
            return 4
        if min(top, left) <= 3:
            return 5
        return 6

    def skip_ctx_chroma(plane, x4, y4, w4, h4, bw4, bh4):
        above = 0
        left = 0
        for k in range(w4):
            if x4 + k < len(above_level[plane]):
                above |= above_level[plane][x4 + k] | above_dc[plane][x4 + k]
        for k in range(h4):
            if y4 + k < len(left_level[plane]):
                left |= left_level[plane][y4 + k] | left_dc[plane][y4 + k]
        ctx = (1 if above else 0) + (1 if left else 0)
        ctx += 7
        if bw4 * bh4 > w4 * h4:
            ctx += 3
        return ctx

    def update_txb_ctx(plane, x4, y4, tw4, th4, cul, dccat):
        for k in range(tw4):
            if x4 + k < len(above_level[plane]):
                above_level[plane][x4 + k] = cul
                above_dc[plane][x4 + k] = dccat
        for k in range(th4):
            if y4 + k < len(left_level[plane]):
                left_level[plane][y4 + k] = cul
                left_dc[plane][y4 + k] = dccat

    def do_txb(plane, txSz, x4, y4, name, bw4, bh4, mode, use_fi, fi_mode,
               uv_mode, ady, cflU=0, cflV=0):
        subX = s.sub_x if plane else 0
        subY = s.sub_y if plane else 0
        maxX = (mi_cols * 4) >> subX
        maxY = (mi_rows * 4) >> subY
        if x4 * 4 >= maxX or y4 * 4 >= maxY:
            return  # 06 transform_block: outside the frame -> no syntax
        if plane == 0:
            tctx = skip_ctx_luma(x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2, bw4, bh4)
        else:
            tctx = skip_ctx_chroma(plane, x4, y4, TX_W[txSz] >> 2,
                                   TX_H[txSz] >> 2, bw4, bh4)
        # initial tx type guess (chroma from mode; luma refined inside coeffs)
        tt_guess = DCT_DCT if plane == 0 else MODE_TO_TXFM[uv_mode]
        Quant, eob, az, txType = decode_coeffs_v2(
            sym, plane, txSz, tt_guess, qctx, name, tctx,
            (above_level, left_level, above_dc, left_dc), x4, y4, bw4, bh4,
            mode=mode, reduced=h.reduced_tx_set, lossless=h.lossless)
        if plane == 0:
            for jj in range(TX_H[txSz] >> 2):
                for ii in range(TX_W[txSz] >> 2):
                    if y4 + jj < Yh and x4 + ii < Yw:
                        tx_types[y4 + jj][x4 + ii] = txType
        cul = 0 if az else min(63, sum(abs(v) for v in Quant))
        dccat = 0
        if not az and Quant[0] != 0:
            dccat = 1 if Quant[0] < 0 else 2
        update_txb_ctx(plane, x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2, cul, dccat)
        # reconstruct + predict
        rec = recs[plane]
        subX = s.sub_x if plane else 0
        subY = s.sub_y if plane else 0
        pred = pal_pred(plane, x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2)
        if pred is None:
            pred = predict_block(plane, x4, y4, TX_W[txSz] >> 2, TX_H[txSz] >> 2,
                                 rec, mode, use_fi, fi_mode, s, ady,
                                 (mi_cols * 4) >> (s.sub_x if plane else 0),
                                 (mi_rows * 4) >> (s.sub_y if plane else 0))
        if plane > 0 and mode == UV_CFL_PRED:
            # 7.11.2.4 predict chroma from luma
            alpha = cflU if plane == 1 else cflV
            w = TX_W[txSz]
            hgt = TX_H[txSz]
            subX = s.sub_x
            subY = s.sub_y
            Yrec = recs[0]
            L = [[0] * w for _ in range(hgt)]
            lumaAvg = 0
            for i in range(hgt):
                lumaY = (y4 * 4 + i) << subY
                lumaY = min(lumaY, Yh - (1 << subY))
                for j in range(w):
                    lumaX = (x4 * 4 + j) << subX
                    lumaX = min(lumaX, Yw - (1 << subX))
                    t = 0
                    for dy in range(subY + 1):
                        for dx in range(subX + 1):
                            t += Yrec[lumaY + dy][lumaX + dx]
                    v = t << (3 - subX - subY)
                    L[i][j] = v
                    lumaAvg += v
            lumaAvg = round2s(lumaAvg, TX_WL[txSz] + TX_HL[txSz])
            for i in range(hgt):
                for j in range(w):
                    pred[i][j] = clip1(pred[i][j] + round2s(alpha * (L[i][j] - lumaAvg), 6), s.bit_depth)
        if h.lossless:
            resid = reconstruct_v2(Quant, txSz, txType, s.bit_depth, True,
                                   4, 4)
        else:
            qidx = h.base_q_idx
            q2dc = dc_q(s.bit_depth, qidx + (h.delta_q_y_dc if plane == 0 else
                        (h.delta_q_u_dc if plane == 1 else h.delta_q_v_dc)))
            q2ac = ac_q(s.bit_depth, qidx + (0 if plane == 0 else
                        (h.delta_q_u_ac if plane == 1 else h.delta_q_v_ac)))
            resid = reconstruct_v2(Quant, txSz, txType, s.bit_depth, False,
                                   q2dc, q2ac)
        for i in range(TX_H[txSz]):
            for j in range(TX_W[txSz]):
                rec[y4 * 4 + i][x4 * 4 + j] = clip1(pred[i][j] + resid[i][j], s.bit_depth)
        print(f"{name} tx={txSz} at ({x4*4},{y4*4}): az={az} eob={eob} "
              f"q0={Quant[0]} pred0={pred[0][0]} rec0={rec[y4*4][x4*4]}")

    pal_sizes = [[[0] * 32 for _ in range(32)] for _ in range(2)]
    pal_colors = [[[None] * 32 for _ in range(32)] for _ in range(2)]
    pal = {}

    def get_pal_cache(plane, r, c, AvailL):
        aboveN = pal_sizes[plane][r - 1][c] if (r * 4) % 64 and r > 0 else 0
        leftN = pal_sizes[plane][r][c - 1] if AvailL else 0
        ai = li = 0
        cache = []
        while ai < aboveN and li < leftN:
            aC = pal_colors[plane][r - 1][c][ai]
            lC = pal_colors[plane][r][c - 1][li]
            if lC < aC:
                if not cache or lC != cache[-1]:
                    cache.append(lC)
                li += 1
            else:
                if not cache or aC != cache[-1]:
                    cache.append(aC)
                ai += 1
                if lC == aC:
                    li += 1
        while ai < aboveN:
            v = pal_colors[plane][r - 1][c][ai]
            ai += 1
            if not cache or v != cache[-1]:
                cache.append(v)
        while li < leftN:
            v = pal_colors[plane][r][c - 1][li]
            li += 1
            if not cache or v != cache[-1]:
                cache.append(v)
        return cache

    def read_pal_plane_colors(plane, r, c, size, AvailL, tag):
        cache = get_pal_cache(plane, r, c, AvailL)
        cols = []
        for i in range(len(cache)):
            if len(cols) >= size:
                break
            use = sym.read_lit(1, f"use_pal_cache_{tag}")
            if use:
                cols.append(cache[i])
        if len(cols) < size:
            cols.append(sym.read_lit(8, f"pal_color0_{tag}"))
        if len(cols) < size:
            min_bits = 8 - 3
            num_extra = sym.read_lit(2, f"pal_nextra_{tag}")
            pal_bits = min_bits + num_extra
        while len(cols) < size:
            delta = sym.read_lit(pal_bits, f"pal_delta_{tag}")
            if plane == 0:
                delta += 1  # 06: palette_delta_y++ (U/V loops have no increment)
            cols.append(min(255, cols[-1] + delta))
            rng = (256 - cols[-1] - 1) if plane == 0 else (256 - cols[-1])
            pw = 0
            while (1 << pw) < max(rng, 2):
                pw += 1
            pal_bits = min(pal_bits, pw)
        cols.sort()
        return cols

    def read_palette_uv(r, c, size, AvailL, tag):
        cols_u = read_pal_plane_colors(1, r, c, size, AvailL, tag)
        # V colors (06 palette_mode_info tail)
        delta_encode_v = sym.read_lit(1, f"pal_v_deltaenc_{tag}")
        cols_v = []
        if delta_encode_v:
            min_bits = 8 - 4
            num_extra = sym.read_lit(2, f"pal_v_nextra_{tag}")
            pal_bits = min_bits + num_extra
            cols_v.append(sym.read_lit(8, f"pal_v_color0_{tag}"))
            for idx in range(1, size):
                delta = sym.read_lit(pal_bits, f"pal_v_delta_{tag}")
                if delta:
                    if sym.read_lit(1, f"pal_v_sign_{tag}"):
                        delta = -delta
                val = cols_v[idx - 1] + delta
                if val < 0:
                    val += 256
                if val >= 256:
                    val -= 256
                cols_v.append(min(255, val))
        else:
            for idx in range(size):
                cols_v.append(sym.read_lit(8, f"pal_v_color_{tag}"))
        return cols_u, cols_v

    def palette_tokens(plane, colors, subX, subY, r, c, bw4, bh4, is_uv):
        size = len(colors)
        blockH = bh4 * 4
        blockW = bw4 * 4
        onH = min(blockH, (mi_rows - r) * 4)
        onW = min(blockW, (mi_cols - c) * 4)
        if is_uv:
            blockH = blockH >> subY
            blockW = blockW >> subX
            onH = onH >> subY
            onW = onW >> subX
            if blockW < 4:
                blockW += 2
                onW += 2
            if blockH < 4:
                blockH += 2
                onH += 2
        cmap = [[0] * blockW for _ in range(blockH)]
        cmap[0][0] = ns_read(sym.read_lit, size)
        for i in range(1, onH + onW - 1):
            for j in range(min(i, onW - 1), max(0, i - onH + 1) - 1, -1):
                ctx, order = pal_color_context(cmap, i - j, j, size)
                tbl = T["pal_uv_c"] if is_uv else T["pal_y_c"]
                idx = sym.read(tbl[size - 2][ctx], f"pal_idx_{plane}")
                cmap[i - j][j] = order[idx]
        for i in range(onH):
            for j in range(onW, blockW):
                cmap[i][j] = cmap[i][onW - 1]
        for i in range(onH, blockH):
            for j in range(blockW):
                cmap[i][j] = cmap[onH - 1][j]
        return cmap

    def pal_pred(plane, x4, y4, w4, h4):
        """08 predict_palette: returns pred grid or None."""
        key = "y" if plane == 0 else "uv"
        if not pal.get(key):
            return None
        if plane == 0:
            colors, cmap = pal["y"]
        elif plane == 1:
            colors, cmap = pal["uv"][0], pal["uv"][2]
        else:
            colors, cmap = pal["uv"][1], pal["uv"][2]
        subX = s.sub_x if plane else 0
        subY = s.sub_y if plane else 0
        bx = (pal["c"] >> subX)
        by = (pal["r"] >> subY)
        col0 = (x4 - bx) * 4
        row0 = (y4 - by) * 4
        grid = []
        for i in range(h4 * 4):
            rr = min(max(row0 + i, 0), len(cmap) - 1)
            row = []
            for j in range(w4 * 4):
                cc = min(max(col0 + j, 0), len(cmap[0]) - 1)
                row.append(colors[cmap[rr][cc]])
            grid.append(row)
        return grid

    def residual_v2(r, c, subSize, TxSize, mode, uv_mode, use_fi, fi_mode,
                    cflU=0, cflV=0):
        for plane in range(1 + 2 * (not s.mono)):
            txSz = TX_4X4 if h.lossless else get_tx_size_v2(plane, TxSize, subSize, s)
            stepX = TX_W[txSz] >> 2
            stepY = TX_H[txSz] >> 2
            planeSz = get_plane_residual_size_v2(subSize, plane, s)
            num4x4W = NUM4_W[planeSz]
            num4x4H = NUM4_H[planeSz]
            subX = s.sub_x if plane else 0
            subY = s.sub_y if plane else 0
            baseXBlock = (c >> subX) * 4
            baseYBlock = (r >> subY) * 4
            mode_p = mode if plane == 0 else uv_mode
            for y in range(0, num4x4H, stepY):
                for x in range(0, num4x4W, stepX):
                    startX = (baseXBlock >> 2) + x
                    startY = (baseYBlock >> 2) + y
                    do_txb(plane, txSz, startX, startY,
                           f"p{plane}[{startX},{startY}] ",
                           num4x4W, num4x4H, mode_p, use_fi, fi_mode, uv_mode, 0,
                           cflU, cflV)

    InterTx = [[TX_4X4] * (mi_cols * 4) for _ in range(mi_rows * 4)]

    def get_above_tx_width(row, col):
        if row == 0:
            return 64
        return TX_W[InterTx[(row - 1) * 4][col * 4]]

    def get_left_tx_height(row, col):
        if col == 0:
            return 64
        return TX_H[InterTx[row * 4][(col - 1) * 4]]

    def read_tx_size_v2(subSize, AvailU, AvailL, r, c):
        maxRect = MAX_TX_SIZE_RECT[subSize]
        if h.tx_mode == "only4":
            return TX_4X4
        if h.tx_mode == "largest":
            TxSize = maxRect
        else:
            if subSize > BLOCK_4X4:
                aboveW = get_above_tx_width(r, c) if AvailU else 0
                leftH = get_left_tx_height(r, c) if AvailL else 0
                ctx = (1 if aboveW >= TX_W[maxRect] else 0) + (1 if leftH >= TX_H[maxRect] else 0)
                maxTxDepth = TX_SQR_UP[maxRect]
                if maxTxDepth == 4:
                    cdf = T["tx64"][ctx]
                elif maxTxDepth == 3:
                    cdf = T["tx32"][ctx]
                elif maxTxDepth == 2:
                    cdf = T["tx16"][ctx]
                else:
                    cdf = T["tx8"][ctx]
                tx_depth = sym.read(cdf, f"tx_depth@{r},{c}")
                TxSize = maxRect
                for _ in range(tx_depth):
                    TxSize = SPLIT_TX_SIZE[TxSize]
            else:
                TxSize = TX_4X4
        for yy in range(TX_H[TxSize] >> 2):
            for xx in range(TX_W[TxSize] >> 2):
                if r * 4 + yy < len(InterTx) and c * 4 + xx < len(InterTx[0]):
                    InterTx[r * 4 + yy][c * 4 + xx] = TxSize
        return TxSize

    def read_cfl_alphas():
        signs = sym.read(T["cfl_sign"], "cfl_alpha_signs")
        sign = signs + 1
        signU = sign // 3
        signV = sign % 3
        alphaU = 0
        alphaV = 0
        if signU != CFL_SIGN_ZERO:
            ctx = (signU - 1) * 3 + signV
            alphaU = 1 + sym.read(T["cfl_alpha"][ctx], "cfl_alpha_u")
            if signU == CFL_SIGN_NEG:
                alphaU = -alphaU
        if signV != CFL_SIGN_ZERO:
            ctx = signU + 3 * (signV - 1)
            alphaV = 1 + sym.read(T["cfl_alpha"][ctx], "cfl_alpha_v")
            if signV == CFL_SIGN_NEG:
                alphaV = -alphaV
        return alphaU, alphaV

    def decode_block(r, c, subSize):
        bw4, bh4 = NUM4_W[subSize], NUM4_H[subSize]
        if bh4 == 1 and s.sub_y and (r & 1) == 0:
            has_chroma = False
        elif bw4 == 1 and s.sub_x and (c & 1) == 0:
            has_chroma = False
        else:
            has_chroma = not s.mono
        AvailU = is_inside(r - 1, c)
        AvailL = is_inside(r, c - 1)
        # read_skip
        skctx = (skips[r - 1][c] if AvailU else 0) + (skips[r][c - 1] if AvailL else 0)
        skip = sym.read(T["skip"][skctx], f"skip@{r},{c}")
        # y_mode
        am = INTRA_MODE_CTX[y_modes[r - 1][c]] if AvailU else INTRA_MODE_CTX[DC_PRED]
        lm = INTRA_MODE_CTX[y_modes[r][c - 1]] if AvailL else INTRA_MODE_CTX[DC_PRED]
        y_mode = sym.read(T["y_mode"][am][lm], f"intra_frame_y_mode@{r},{c}")
        ady = 0
        if subSize >= BLOCK_8X8 and y_mode in DIRECTIONAL:
            ady = sym.read(T["angle_delta"][y_mode - V_PRED], "angle_delta_y") - 3
        uv_mode = 0
        cflU = cflV = 0
        if has_chroma:
            pres = get_plane_residual_size_v2(subSize, 1, s)
            if (h.lossless and pres == BLOCK_4X4) or (
                    not h.lossless and max(BLOCK_W[subSize], BLOCK_H[subSize]) <= 32):
                uv_mode = sym.read(T["uv_cfl"][y_mode], f"uv_mode@{r},{c}")
            else:
                uv_mode = sym.read(T["uv_nocfl"][y_mode], f"uv_mode@{r},{c}")
            if uv_mode == UV_CFL_PRED:
                cflU, cflV = read_cfl_alphas()
            if subSize >= BLOCK_8X8 and uv_mode in DIRECTIONAL:
                ady2 = sym.read(T["angle_delta"][uv_mode - V_PRED], "angle_delta_uv")
        palY = palUV = None
        if (h.allow_screen_content and subSize >= BLOCK_8X8
                and BLOCK_W[subSize] <= 64 and BLOCK_H[subSize] <= 64):
            bsizeCtx = (NUM4_W[subSize].bit_length() - 1) + (NUM4_H[subSize].bit_length() - 1) - 2
            if y_mode == DC_PRED:
                ctx = ((1 if (AvailU and pal_sizes[0][r - 1][c] > 0) else 0)
                       + (1 if (AvailL and pal_sizes[0][r][c - 1] > 0) else 0))
                has = sym.read(T["pal_ymode"][bsizeCtx][ctx], f"has_palette_y@{r},{c}")
                if has:
                    sz = sym.read(T["pal_y_sz"][bsizeCtx], f"pal_size_y@{r},{c}") + 2
                    palY = read_pal_plane_colors(0, r, c, sz, AvailL, f"y@{r},{c}")
            if has_chroma and uv_mode == DC_PRED:
                ctx = 1 if palY is not None else 0  # 09: ctx = (PaletteSizeY > 0)
                has = sym.read(T["pal_uvmode"][ctx], f"has_palette_uv@{r},{c}")
                if has:
                    sz = sym.read(T["pal_uv_sz"][bsizeCtx], f"pal_size_uv@{r},{c}") + 2
                    palUV = read_palette_uv(r, c, sz, AvailL, f"uv@{r},{c}")
        use_fi = 0
        fi_mode = 0
        if (s.enable_filter_intra and y_mode == DC_PRED and palY is None
                and max(BLOCK_W[subSize], BLOCK_H[subSize]) <= 32):
            use_fi = sym.read(T["fi"][subSize], f"use_filter_intra@{r},{c}")
            if use_fi:
                fi_mode = sym.read(T["fi_mode"], "filter_intra_mode")
        pal["y"] = pal["uv"] = None
        pal["r"], pal["c"] = r, c
        if palY is not None:
            pal["y"] = (palY, palette_tokens(0, palY, s.sub_x, s.sub_y, r, c, bw4, bh4, False))
        if palUV is not None:
            cmap_uv = palette_tokens(1, palUV[0], s.sub_x, s.sub_y, r, c, bw4, bh4, True)
            pal["uv"] = (palUV[0], palUV[1], cmap_uv)
        # store PaletteSizes / PaletteColors for the whole block (06 L2029)
        for yy in range(bh4):
            for xx in range(bw4):
                if r + yy < mi_rows and c + xx < mi_cols:
                    pal_sizes[0][r + yy][c + xx] = len(palY) if palY else 0
                    pal_colors[0][r + yy][c + xx] = palY
                    if has_chroma:
                        # spec 06 L2029: full mi coords for both planes
                        pal_sizes[1][r + yy][c + xx] = len(palUV[0]) if palUV else 0
                        pal_colors[1][r + yy][c + xx] = palUV[0] if palUV else None
        print(f"block({r},{c},{subSize}) skip={skip} y={y_mode} uv={uv_mode} "
              f"fi={use_fi}")
        # read_block_tx_size
        TxSize = read_tx_size_v2(subSize, AvailU, AvailL, r, c)
        if skip:
            for plane in range(3):
                pass
            # reset_block_context: above/left contexts zeroed for the block span
            for plane in range(1 + 2 * has_chroma):
                subX = s.sub_x if plane else 0
                subY = s.sub_y if plane else 0
                x4 = (c >> subX)
                y4 = (r >> subY)
                for k in range(bw4 >> subX):
                    if x4 + k < len(above_level[plane]):
                        above_level[plane][x4 + k] = 0
                        above_dc[plane][x4 + k] = 0
                for k in range(bh4 >> subY):
                    if y4 + k < len(left_level[plane]):
                        left_level[plane][y4 + k] = 0
                        left_dc[plane][y4 + k] = 0
        for y in range(bh4):
            for x in range(bw4):
                if r + y < mi_rows and c + x < mi_cols:
                    mi_sizes[r + y][c + x] = subSize
                    skips[r + y][c + x] = skip
                    y_modes[r + y][c + x] = y_mode
                    uv_modes[r + y][c + x] = uv_mode
        if not skip:
            residual_v2(r, c, subSize, TxSize, y_mode, uv_mode, use_fi, fi_mode,
                        cflU, cflV)
        else:
            # prediction-only reconstruction
            for plane in range(1 + 2 * has_chroma):
                subX = s.sub_x if plane else 0
                subY = s.sub_y if plane else 0
                x4 = c >> subX
                y4 = r >> subY
                w4 = bw4 >> subX
                h4 = bh4 >> subY
                rec = recs[plane]
                mode = y_mode if plane == 0 else uv_mode
                pred = pal_pred(plane, x4, y4, w4, h4)
                if pred is None:
                    pred = predict_block(plane, x4, y4, w4, h4, rec, mode,
                                         use_fi, fi_mode, s, ady,
                                         (mi_cols * 4) >> (s.sub_x if plane else 0),
                                         (mi_rows * 4) >> (s.sub_y if plane else 0))
                if plane > 0 and mode == UV_CFL_PRED:
                    alpha = cflU if plane == 1 else cflV
                    L = [[0] * (w4 * 4) for _ in range(h4 * 4)]
                    lumaAvg = 0
                    for i in range(h4 * 4):
                        lumaY = min((y4 * 4 + i) << s.sub_y, Yh - (1 << s.sub_y))
                        for j in range(w4 * 4):
                            lumaX = min((x4 * 4 + j) << s.sub_x, Yw - (1 << s.sub_x))
                            t = 0
                            for dy in range(s.sub_y + 1):
                                for dx in range(s.sub_x + 1):
                                    t += recs[0][lumaY + dy][lumaX + dx]
                            v = t << (3 - s.sub_x - s.sub_y)
                            L[i][j] = v
                            lumaAvg += v
                    lumaAvg = round2s(lumaAvg, 6)  # block 64x64? use w4+h4 logs
                    lumaAvg = round2s(sum(sum(rw) for rw in L), (w4 * 4 * h4 * 4).bit_length() - 1)
                    for i in range(h4 * 4):
                        for j in range(w4 * 4):
                            pred[i][j] = clip1(pred[i][j] + round2s(alpha * (L[i][j] - lumaAvg), 6), s.bit_depth)
                for i in range(h4 * 4):
                    for j in range(w4 * 4):
                        rec[y4 * 4 + i][x4 * 4 + j] = pred[i][j]

    def decode_partition(r, c, bSize):
        if r >= mi_rows or c >= mi_cols:
            return
        AvailU = is_inside(r - 1, c)
        AvailL = is_inside(r, c - 1)
        num4x4 = NUM4_W[bSize]
        half = num4x4 >> 1
        quarter = half >> 1
        hasRows = (r + half) < mi_rows
        hasCols = (c + half) < mi_cols
        if bSize < BLOCK_8X8:
            part = PARTITION_NONE
        else:
            bsl = MI_WL[bSize]
            above = AvailU and (MI_WL[mi_sizes[r - 1][c]] < bsl)
            left = AvailL and (MI_HL[mi_sizes[r][c - 1]] < bsl)
            pctx = (1 if left else 0) * 2 + (1 if above else 0)
            if hasRows and hasCols:
                tabs = {1: T["part_w8"], 2: T["part_w16"], 3: T["part_w32"],
                        4: T["part_w64"], 5: T["part_w128"]}
                nsym = {1: 4, 2: 10, 3: 10, 4: 10, 5: 8}[bsl]
                part = sym.read(tabs[bsl][pctx], f"partition@{r},{c},bs{bSize}")
                if part >= nsym:
                    raise ValueError("bad partition")
            elif hasCols:
                v = sym.read(split_or_cdf(tabs_cdf(bsl, pctx), bSize, True),
                             f"split_or_horz@{r},{c}")
                part = PARTITION_SPLIT if v else PARTITION_HORZ
            elif hasRows:
                v = sym.read(split_or_cdf(tabs_cdf(bsl, pctx), bSize, False),
                             f"split_or_vert@{r},{c}")
                part = PARTITION_SPLIT if v else PARTITION_VERT
            else:
                part = PARTITION_SPLIT
        subSize = PARTITION_SUBSIZE[part][bSize]
        splitSize = PARTITION_SUBSIZE[PARTITION_SPLIT][bSize]
        if part == PARTITION_NONE:
            decode_block(r, c, subSize)
        elif part == PARTITION_HORZ:
            decode_block(r, c, subSize)
            if hasRows:
                decode_block(r + half, c, subSize)
        elif part == PARTITION_VERT:
            decode_block(r, c, subSize)
            if hasCols:
                decode_block(r, c + half, subSize)
        elif part == PARTITION_SPLIT:
            decode_partition(r, c, subSize)
            decode_partition(r, c + half, subSize)
            decode_partition(r + half, c, subSize)
            decode_partition(r + half, c + half, subSize)
        elif part == PARTITION_HORZ_A:
            decode_block(r, c, splitSize)
            decode_block(r, c + half, splitSize)
            decode_block(r + half, c, subSize)
        elif part == PARTITION_HORZ_B:
            decode_block(r, c, subSize)
            decode_block(r + half, c, splitSize)
            decode_block(r + half, c + half, splitSize)
        elif part == PARTITION_VERT_A:
            decode_block(r, c, splitSize)
            decode_block(r + half, c, splitSize)
            decode_block(r, c + half, subSize)
        elif part == PARTITION_VERT_B:
            decode_block(r, c, subSize)
            decode_block(r, c + half, splitSize)
            decode_block(r + half, c + half, splitSize)
        elif part == PARTITION_HORZ_4:
            for i in range(4):
                if r + quarter * i < mi_rows:
                    decode_block(r + quarter * i, c, subSize)
        else:
            for i in range(4):
                if c + quarter * i < mi_cols:
                    decode_block(r, c + quarter * i, subSize)

    def tabs_cdf(bsl, pctx):
        tabs = {1: T["part_w8"], 2: T["part_w16"], 3: T["part_w32"],
                4: T["part_w64"], 5: T["part_w128"]}
        return tabs[bsl][pctx]

    decode_partition(0, 0, BLOCK_128X128 if s.use_128 else BLOCK_64X64)

    Y = [[recs[0][i][j] for j in range(s.w)] for i in range(s.h)]
    U = [[recs[1][i][j] for j in range((s.w + s.sub_x) >> s.sub_x)]
         for i in range((s.h + s.sub_y) >> s.sub_y)]
    V = [[recs[2][i][j] for j in range((s.w + s.sub_x) >> s.sub_x)]
         for i in range((s.h + s.sub_y) >> s.sub_y)]
    try:
        sym.finish()
        print("trailing check: OK")
    except AssertionError as e:
        print("trailing check FAILED:", e)
    rgba = yuv_to_rgba(Y, U, V, s.w, s.h, s.color_range, s.sub_x, s.sub_y)
    print("Y plane:", Y)
    print("RGBA:", list(rgba))
    return rgba, sym.trace


# ================ PALETTE (10 tables + 06 syntax) ================
PAL_COLOR_CTX = [-1, -1, 0, -1, -1, 4, 3, 2, 1]     # Palette_Color_Context
PAL_HASH_MUL = [1, 2, 2]                            # Palette_Color_Hash_Multipliers

T["pal_ymode"] = [                                  # Default_Palette_Y_Mode_Cdf[7][3]
    [[31676, 32768, 0], [3419, 32768, 0], [1261, 32768, 0]],
    [[31912, 32768, 0], [2859, 32768, 0], [980, 32768, 0]],
    [[31823, 32768, 0], [3400, 32768, 0], [781, 32768, 0]],
    [[32030, 32768, 0], [3561, 32768, 0], [904, 32768, 0]],
    [[32309, 32768, 0], [7337, 32768, 0], [1462, 32768, 0]],
    [[32265, 32768, 0], [4015, 32768, 0], [1521, 32768, 0]],
    [[32450, 32768, 0], [7946, 32768, 0], [129, 32768, 0]],
]
T["pal_uvmode"] = [[32461, 32768, 0], [21488, 32768, 0]]   # Default_Palette_Uv_Mode_Cdf

T["pal_y_sz"] = [                                   # Default_Palette_Y_Size_Cdf[7][8]
    [7952, 13000, 18149, 21478, 25527, 29241, 32768, 0],
    [7139, 11421, 16195, 19544, 23666, 28073, 32768, 0],
    [7788, 12741, 17325, 20500, 24315, 28530, 32768, 0],
    [8271, 14064, 18246, 21564, 25071, 28533, 32768, 0],
    [12725, 19180, 21863, 24839, 27535, 30120, 32768, 0],
    [9711, 14888, 16923, 21052, 25661, 27875, 32768, 0],
    [14940, 20797, 21678, 24186, 27033, 28999, 32768, 0],
]
T["pal_uv_sz"] = [                                  # Default_Palette_Uv_Size_Cdf[7][8]
    [8713, 19979, 27128, 29609, 31331, 32272, 32768, 0],
    [5839, 15573, 23581, 26947, 29848, 31700, 32768, 0],
    [4426, 11260, 17999, 21483, 25863, 29430, 32768, 0],
    [3228, 9464, 14993, 18089, 22523, 27420, 32768, 0],
    [3768, 8886, 13091, 17852, 22495, 27207, 32768, 0],
    [2464, 8451, 12861, 21632, 25525, 28555, 32768, 0],
    [1269, 5435, 10433, 18963, 21700, 25865, 32768, 0],
]

# Default_Palette_Size_{2..8}_Y_Color_Cdf[5][k+1]
T["pal_y_c"] = [
    [[28710, 32768, 0], [16384, 32768, 0], [10553, 32768, 0], [27036, 32768, 0], [31603, 32768, 0]],
    [[27877, 30490, 32768, 0], [11532, 25697, 32768, 0], [6544, 30234, 32768, 0], [23018, 28072, 32768, 0], [31915, 32385, 32768, 0]],
    [[25572, 28046, 30045, 32768, 0], [9478, 21590, 27256, 32768, 0], [7248, 26837, 29824, 32768, 0], [19167, 24486, 28349, 32768, 0], [31400, 31825, 32250, 32768, 0]],
    [[24779, 26955, 28576, 30282, 32768, 0], [8669, 20364, 24073, 28093, 32768, 0], [4255, 27565, 29377, 31067, 32768, 0], [19864, 23674, 26716, 29530, 32768, 0], [31646, 31893, 32147, 32426, 32768, 0]],
    [[23132, 25407, 26970, 28435, 30073, 32768, 0], [7443, 17242, 20717, 24762, 27982, 32768, 0], [6300, 24862, 26944, 28784, 30671, 32768, 0], [18916, 22895, 25267, 27435, 29652, 32768, 0], [31270, 31550, 31808, 32059, 32353, 32768, 0]],
    [[23105, 25199, 26464, 27684, 28931, 30318, 32768, 0], [6950, 15447, 18952, 22681, 25567, 28563, 32768, 0], [7560, 23474, 25490, 27203, 28921, 30708, 32768, 0], [18544, 22373, 24457, 26195, 28119, 30045, 32768, 0], [31198, 31451, 31670, 31882, 32123, 32391, 32768, 0]],
    [[21689, 23883, 25163, 26352, 27506, 28827, 30195, 32768, 0], [6892, 15385, 17840, 21606, 24287, 26753, 29204, 32768, 0], [5651, 23182, 25042, 26518, 27982, 29392, 30900, 32768, 0], [19349, 22578, 24418, 25994, 27524, 29031, 30448, 32768, 0], [31028, 31270, 31504, 31705, 31927, 32153, 32392, 32768, 0]],
]
# Default_Palette_Size_{2..8}_Uv_Color_Cdf[5][k+1]
T["pal_uv_c"] = [
    [[29089, 32768, 0], [16384, 32768, 0], [8713, 32768, 0], [29257, 32768, 0], [31610, 32768, 0]],
    [[25257, 29145, 32768, 0], [12287, 27293, 32768, 0], [7033, 27960, 32768, 0], [20145, 25405, 32768, 0], [30608, 31639, 32768, 0]],
    [[24210, 27175, 29903, 32768, 0], [9888, 22386, 27214, 32768, 0], [5901, 26053, 29293, 32768, 0], [18318, 22152, 28333, 32768, 0], [30459, 31136, 31926, 32768, 0]],
    [[22980, 25479, 27781, 29986, 32768, 0], [8413, 21408, 24859, 28874, 32768, 0], [2257, 29449, 30594, 31598, 32768, 0], [19189, 21202, 25915, 28620, 32768, 0], [31844, 32044, 32281, 32518, 32768, 0]],
    [[22217, 24567, 26637, 28683, 30548, 32768, 0], [7307, 16406, 19636, 24632, 28424, 32768, 0], [4441, 25064, 26879, 28942, 30919, 32768, 0], [17210, 20528, 23319, 26750, 29582, 32768, 0], [30674, 30953, 31396, 31735, 32207, 32768, 0]],
    [[21239, 23168, 25044, 26962, 28705, 30506, 32768, 0], [6545, 15012, 18004, 21817, 25503, 28701, 32768, 0], [3448, 26295, 27437, 28704, 30126, 31442, 32768, 0], [15889, 18323, 21704, 24698, 26976, 29690, 32768, 0], [30988, 31204, 31479, 31734, 31983, 32325, 32768, 0]],
    [[21442, 23288, 24758, 26246, 27649, 28980, 30563, 32768, 0], [5863, 14933, 17552, 20668, 23683, 26411, 29273, 32768, 0], [3415, 25810, 26877, 27990, 29223, 30394, 31618, 32768, 0], [17965, 20084, 22232, 23974, 26274, 28402, 30390, 32768, 0], [31190, 31329, 31516, 31679, 31825, 32026, 32322, 32768, 0]],
]


def ns_read(lit_fn, n):
    """04 NS(n): arithmetically coded (equi-literals)."""
    import math
    w = (n.bit_length() - 1) + 1  # FloorLog2(n) + 1
    m = (1 << w) - n
    v = lit_fn(w - 1)
    if v < m:
        return v
    extra = lit_fn(1)
    return (v << 1) - m + extra


def pal_color_context(cmap, r, c, n):
    """06 get_palette_color_context -> (ctx, ColorOrder)."""
    scores = [0] * 8
    order = list(range(8))
    if c > 0:
        scores[cmap[r][c - 1]] += 2
    if r > 0 and c > 0:
        scores[cmap[r - 1][c - 1]] += 1
    if r > 0:
        scores[cmap[r - 1][c]] += 2
    for i in range(3):
        max_score = scores[i]
        max_idx = i
        for j in range(i + 1, n):
            if scores[j] > max_score:
                max_score = scores[j]
                max_idx = j
        if max_idx != i:
            max_score = scores[max_idx]
            max_color_order = order[max_idx]
            for k in range(max_idx, i, -1):
                scores[k] = scores[k - 1]
                order[k] = order[k - 1]
            scores[i] = max_score
            order[i] = max_color_order
    hsh = 0
    for i in range(3):
        hsh += scores[i] * PAL_HASH_MUL[i]
    return PAL_COLOR_CTX[hsh], order

# ============ intra prediction: directional + smooth (08 7.11.2.4/.6-.12) ============
MODE_TO_ANGLE = [0, 90, 180, 45, 135, 113, 157, 203, 67, 0, 0, 0, 0]
ANGLE_STEP = 3
DR_INTRA_DERIV = [
    0, 0, 0, 1023, 0, 0, 547, 0, 0, 372, 0, 0, 0, 0,
    273, 0, 0, 215, 0, 0, 178, 0, 0, 151, 0, 0, 132, 0, 0,
    116, 0, 0, 102, 0, 0, 0, 90, 0, 0, 80, 0, 0, 71, 0, 0,
    64, 0, 0, 57, 0, 0, 51, 0, 0, 45, 0, 0, 0, 40, 0, 0,
    35, 0, 0, 31, 0, 0, 27, 0, 0, 23, 0, 0, 19, 0, 0,
    15, 0, 0, 0, 0, 11, 0, 0, 7, 0, 0, 3, 0, 0,
]
SM_W = {
    4: [255, 149, 85, 64],
    8: [255, 197, 146, 105, 73, 50, 37, 32],
    16: [255, 225, 196, 170, 145, 123, 102, 84, 68, 54, 43, 33, 26, 20, 17, 16],
    32: [255, 240, 225, 210, 196, 182, 169, 157, 145, 133, 122, 111, 101, 92, 83, 74,
         66, 59, 52, 45, 39, 34, 29, 25, 21, 17, 14, 12, 10, 9, 8, 8],
    64: [255, 248, 240, 233, 225, 218, 210, 203, 196, 189, 182, 176, 169, 163, 156,
         150, 144, 138, 133, 127, 121, 116, 111, 106, 101, 96, 91, 86, 82, 77, 73, 69,
         65, 61, 57, 54, 50, 47, 44, 41, 38, 35, 32, 29, 27, 25, 22, 20, 18, 16, 15,
         13, 12, 10, 9, 8, 7, 6, 6, 5, 5, 4, 4, 4],
}
INTRA_EDGE_KERNEL = [[0, 4, 8, 4, 0], [0, 5, 6, 5, 0], [2, 4, 4, 4, 2]]
PRED_STATE = {}   # ym/uvm grids + dims for get_filter_type


class Edge:
    """1D edge array allowing small negative indices."""
    def __init__(self, vals, off=8):
        self.off = off
        self.d = [0] * (len(vals) + 2 * off + 8)
        for i, v in enumerate(vals):
            self.d[i + off] = v

    def __getitem__(self, i):
        return self.d[i + self.off]

    def __setitem__(self, i, v):
        self.d[i + self.off] = v


def _round2(v, n):
    if n <= 0:
        return v
    return (v + (1 << (n - 1))) >> n


def _sm_pred(mode, left, above, corner, w, h):
    """08 7.11.2.6 smooth intra prediction."""
    lgw = (w - 1).bit_length()
    lgh = (h - 1).bit_length()
    wx = SM_W[1 << min(max(lgw, 2), 6)]
    wy = SM_W[1 << min(max(lgh, 2), 6)]
    pred = [[0] * w for _ in range(h)]
    for i in range(h):
        for j in range(w):
            if mode == SMOOTH_PRED:
                v = (wy[i] * above[j] + (256 - wy[i]) * left[h - 1]
                     + wx[j] * left[i] + (256 - wx[j]) * above[w - 1])
                pred[i][j] = _round2(v, 9)
            elif mode == SMOOTH_V_PRED:
                v = wy[i] * above[j] + (256 - wy[i]) * left[h - 1]
                pred[i][j] = _round2(v, 8)
            else:  # SMOOTH_H_PRED
                v = wx[j] * left[i] + (256 - wx[j]) * above[w - 1]
                pred[i][j] = _round2(v, 8)
    return pred


def _edge_filter(buf, sz, strength, is_left):
    """08 7.11.2.12 intra edge filter (entries -1..sz-2 in buf)."""
    if strength == 0:
        return
    edge = [buf[i - 1] for i in range(sz)]
    for i in range(1, sz):
        ssum = 0
        for j in range(5):
            k = min(max(i - 2 + j, 0), sz - 1)
            ssum += INTRA_EDGE_KERNEL[strength - 1][j] * edge[k]
        buf[i - 1] = (ssum + 8) >> 4


def _edge_upsample(buf, numPx):
    """08 7.11.2.11 intra edge upsample (entries -1..numPx-1 valid in)."""
    dup = [0] * (numPx + 3)
    dup[0] = buf[-1]
    for i in range(-1, numPx):
        dup[i + 2] = buf[i]
    dup[numPx + 2] = buf[numPx - 1]
    buf[-2] = dup[0]
    for i in range(numPx):
        ssum = -dup[i] + 9 * dup[i + 1] + 9 * dup[i + 2] - dup[i + 3]
        ssum = min(max(_round2(ssum, 4), 0), 255)
        buf[2 * i - 1] = ssum
        buf[2 * i] = dup[i + 2]


def _get_filter_type(plane, x4, y4, s):
    """08 7.11.2.8."""
    ym = PRED_STATE.get("ym")
    uvm = PRED_STATE.get("uvm")

    def is_smooth(rr, cc):
        if rr < 0 or cc < 0 or rr >= len(ym) or cc >= len(ym[0]):
            return 0
        mode = ym[rr][cc] if plane == 0 else (uvm[rr][cc] if uvm else 0)
        return 1 if mode in (SMOOTH_PRED, SMOOTH_V_PRED, SMOOTH_H_PRED) else 0

    above_s = left_s = 0
    avail_u = y4 > 0
    avail_l = x4 > 0
    if (avail_u if plane == 0 else avail_u):
        r = y4 - 1
        c = x4
        if plane > 0:
            if s.sub_x and not (x4 & 1):
                c += 1
            if s.sub_y and (y4 & 1):
                r -= 1
        above_s = is_smooth(r, c)
    if avail_l:
        r = y4
        c = x4 - 1
        if plane > 0:
            if s.sub_x and (x4 & 1):
                c -= 1
            if s.sub_y and not (y4 & 1):
                r += 1
        left_s = is_smooth(r, c)
    return 1 if (above_s or left_s) else 0


def _pred_directional(mode, ady, plane, A, L, w, h, x4, y4, s, frameW, frameH):
    """08 7.11.2.4 directional intra prediction. A/L are Edge arrays."""
    pAngle = MODE_TO_ANGLE[mode] + ady * ANGLE_STEP
    upA = upL = 0
    ftype = 0
    if s.enable_intra_edge:
        if pAngle != 90 and pAngle != 180:
            if 90 < pAngle < 180 and (w + h) >= 24:
                c = _round2(L[0] * 5 + A[-1] * 6 + A[0] * 5, 4)
                L[-1] = c
                A[-1] = c
            ftype = _get_filter_type(plane, x4, y4, s)
            if y4 > 0:  # haveAbove
                d = abs(pAngle - 90)
                blk = w + h
                if ftype == 0:
                    strength = 0
                    if blk <= 8:
                        if d >= 56:
                            strength = 1
                    elif blk <= 12:
                        if d >= 40:
                            strength = 1
                    elif blk <= 16:
                        if d >= 40:
                            strength = 1
                    elif blk <= 24:
                        if d >= 8:
                            strength = 1
                        if d >= 16:
                            strength = 2
                        if d >= 32:
                            strength = 3
                    elif blk <= 32:
                        strength = 1
                        if d >= 4:
                            strength = 2
                        if d >= 32:
                            strength = 3
                    else:
                        strength = 3
                else:
                    strength = 0
                    if blk <= 8:
                        if d >= 40:
                            strength = 1
                        if d >= 64:
                            strength = 2
                    elif blk <= 16:
                        if d >= 20:
                            strength = 1
                        if d >= 48:
                            strength = 2
                    elif blk <= 24:
                        if d >= 4:
                            strength = 3
                    else:
                        strength = 3
                numPx = min(w, frameW - x4 * 4) + (h if pAngle < 90 else 0) + 1
                _edge_filter(A, numPx, strength, 0)
            if x4 > 0:  # haveLeft
                d = abs(pAngle - 180)
                blk = w + h
                if ftype == 0:
                    strength = 0
                    if blk <= 8:
                        if d >= 56:
                            strength = 1
                    elif blk <= 12:
                        if d >= 40:
                            strength = 1
                    elif blk <= 16:
                        if d >= 40:
                            strength = 1
                    elif blk <= 24:
                        if d >= 8:
                            strength = 1
                        if d >= 16:
                            strength = 2
                        if d >= 32:
                            strength = 3
                    elif blk <= 32:
                        strength = 1
                        if d >= 4:
                            strength = 2
                        if d >= 32:
                            strength = 3
                    else:
                        strength = 3
                else:
                    strength = 0
                    if blk <= 8:
                        if d >= 40:
                            strength = 1
                        if d >= 64:
                            strength = 2
                    elif blk <= 16:
                        if d >= 20:
                            strength = 1
                        if d >= 48:
                            strength = 2
                    elif blk <= 24:
                        if d >= 4:
                            strength = 3
                    else:
                        strength = 3
                numPx = min(h, frameH - y4 * 4) + (w if pAngle > 180 else 0) + 1
                _edge_filter(L, numPx, strength, 1)
        # upsample selection
        d = abs(pAngle - 90)
        blk = w + h
        if d <= 0 or d >= 40:
            upA = 0
        elif ftype == 0:
            upA = 1 if blk <= 16 else 0
        else:
            upA = 1 if blk <= 8 else 0
        numPx = w + (h if pAngle < 90 else 0)
        if upA:
            _edge_upsample(A, numPx)
        d = abs(pAngle - 180)
        if d <= 0 or d >= 40:
            upL = 0
        elif ftype == 0:
            upL = 1 if blk <= 16 else 0
        else:
            upL = 1 if blk <= 8 else 0
        numPx = h + (w if pAngle > 180 else 0)
        if upL:
            _edge_upsample(L, numPx)
    # dx / dy
    if pAngle < 90:
        dx = DR_INTRA_DERIV[pAngle]
    elif 90 < pAngle < 180:
        dx = DR_INTRA_DERIV[180 - pAngle]
    else:
        dx = 0
    if 90 < pAngle < 180:
        dy = DR_INTRA_DERIV[pAngle - 90]
    elif pAngle > 180:
        dy = DR_INTRA_DERIV[270 - pAngle]
    else:
        dy = 0
    pred = [[0] * w for _ in range(h)]
    if pAngle < 90:
        maxBaseX = (w + h - 1) << upA
        for i in range(h):
            for j in range(w):
                idx = (i + 1) * dx
                base = (idx >> (6 - upA)) + (j << upA)
                if base < maxBaseX:
                    shift = ((idx << upA) >> 1) & 0x1F
                    pred[i][j] = _round2(A[base] * (32 - shift) + A[base + 1] * shift, 5)
                else:
                    pred[i][j] = A[maxBaseX]
    elif 90 < pAngle < 180:
        for i in range(h):
            for j in range(w):
                idx = (j << 6) - (i + 1) * dx
                base = idx >> (6 - upA)
                if base >= -(1 << upA):
                    shift = ((idx << upA) >> 1) & 0x1F
                    pred[i][j] = _round2(A[base] * (32 - shift) + A[base + 1] * shift, 5)
                else:
                    idx = (i << 6) - (j + 1) * dy
                    base = idx >> (6 - upL)
                    shift = ((idx << upL) >> 1) & 0x1F
                    pred[i][j] = _round2(L[base] * (32 - shift) + L[base + 1] * shift, 5)
    elif pAngle > 180:
        for i in range(h):
            for j in range(w):
                idx = (j + 1) * dy
                base = (idx >> (6 - upL)) + (i << upL)
                shift = ((idx << upL) >> 1) & 0x1F
                pred[i][j] = _round2(L[base] * (32 - shift) + L[base + 1] * shift, 5)
    elif pAngle == 90:
        for i in range(h):
            for j in range(w):
                pred[i][j] = A[j]
    else:  # 180
        for i in range(h):
            for j in range(w):
                pred[i][j] = L[i]
    return pred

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
    rgba, trace = decode_frame_v2(mdat)
    if item:
        ref = zlib.decompress(base64.b64decode(item["reference_rgba_zlib_base64"]))
        print("match reference:", rgba == ref)
        if rgba != ref:
            for i in range(0, min(len(ref), len(rgba)), 4):
                if rgba[i:i+4] != ref[i:i+4]:
                    print(f"  first diff at {i//4}: got {list(rgba[i:i+4])} want {list(ref[i:i+4])}")
                    break
