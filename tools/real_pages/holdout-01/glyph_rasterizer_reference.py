#!/usr/bin/env python3
"""Reference port of FreeType 2.13's ftgrays rasterizer (INT64 line walker,
DDA conic flattening, cell sweep), used to validate the engine's glyf
rasterizer in Phase 1773. It consumes FreeType's own scaled outline points
(26.6, from freetype-py) and produces coverage masks in baseline-relative
pixel coordinates; run directly, it checks itself against FreeType's
rendered masks for the H3 label glyphs at 13px and 16px and exits 1 on any
differing byte.

    PYTHONPATH=build/python-deps python3 glyph_rasterizer_reference.py [FONT.ttf]

The integer arithmetic mirrors ftgrays.c exactly: coordinates are upscaled
x4 to 1/256px units, lines walk cell to cell with the `prod` invariant and
FT_UDIV reciprocal divisions, conics flatten by the DDA recurrence in
64-bit fixed point, and the sweep converts cell cover/area with
FT_FILL_RULE (area >> 9, negated when negative, clamped to 255).
Implied midpoints are (a + b) >> 1 on the scaled points, as measured.
"""
import sys
import freetype

ONE = 256


def trunc256(v):
    return v >> 8


def fract256(v):
    return v & (ONE - 1)


def c_div(a, b):
    q = abs(a) // abs(b)
    return q if (a < 0) == (b < 0) else -q


def fill_rule(area):
    coverage = area >> 9
    if coverage < 0:
        coverage = ~coverage
    if coverage > 255:
        coverage = 255
    return coverage & 0xFF


class Raster:
    def __init__(self, min_ex, min_ey, max_ex, max_ey):
        self.min_ex, self.min_ey = min_ex, min_ey
        self.max_ex, self.max_ey = max_ex, max_ey
        self.rows = {}
        self.cell = None
        self.x = 0
        self.y = 0

    def set_cell(self, ex, ey):
        if ey < self.min_ey or ey >= self.max_ey or ex >= self.max_ex:
            self.cell = None
            return
        ex = max(ex, self.min_ex - 1)
        row = self.rows.setdefault(ey, {})
        cell = row.get(ex)
        if cell is None:
            cell = [0, 0]
            row[ex] = cell
        self.cell = cell

    def integrate(self, a, b):
        if self.cell is not None:
            self.cell[0] += a
            self.cell[1] += a * b

    def move_to(self, x26, y26):
        x, y = x26 * 4, y26 * 4
        self.set_cell(trunc256(x), trunc256(y))
        self.x, self.y = x, y

    def line_to(self, to_x, to_y):
        ey1, ey2 = trunc256(self.y), trunc256(to_y)
        if (ey1 >= self.max_ey and ey2 >= self.max_ey) or (ey1 < self.min_ey and ey2 < self.min_ey):
            self.x, self.y = to_x, to_y
            return
        ex1, ex2 = trunc256(self.x), trunc256(to_x)
        fx1, fy1 = fract256(self.x), fract256(self.y)
        dx, dy = to_x - self.x, to_y - self.y
        if ex1 == ex2 and ey1 == ey2:
            pass
        elif dy == 0:
            self.set_cell(ex2, ey2)
            self.x, self.y = to_x, to_y
            return
        elif dx == 0:
            two_fx = fx1 * 2
            if dy > 0:
                while True:
                    self.integrate(ONE - fy1, two_fx)
                    fy1 = 0
                    ey1 += 1
                    self.set_cell(ex1, ey1)
                    if ey1 == ey2:
                        break
            else:
                while True:
                    self.integrate(0 - fy1, two_fx)
                    fy1 = ONE
                    ey1 -= 1
                    self.set_cell(ex1, ey1)
                    if ey1 == ey2:
                        break
        else:
            prod = dx * fy1 - dy * fx1
            dx_r = c_div(0xFFFFFFFF, dx) if ex1 != ex2 else 0
            dy_r = c_div(0xFFFFFFFF, dy) if ey1 != ey2 else 0

            def udiv(a, br):
                return ((a & (2**64 - 1)) * (br & (2**64 - 1))) >> 32

            while True:
                if prod - dx * ONE > 0 and prod <= 0:  # left
                    fy2 = udiv(-prod, -dx_r)
                    prod -= dy * ONE
                    self.integrate(fy2 - fy1, fx1 + 0)
                    fx1, fy1 = ONE, fy2
                    ex1 -= 1
                elif prod - dx * ONE + dy * ONE > 0 and prod - dx * ONE <= 0:  # up
                    prod -= dx * ONE
                    fx2 = udiv(-prod, dy_r)
                    self.integrate(ONE - fy1, fx1 + fx2)
                    fx1, fy1 = fx2, 0
                    ey1 += 1
                elif prod + dy * ONE >= 0 and prod - dx * ONE + dy * ONE <= 0:  # right
                    prod += dy * ONE
                    fy2 = udiv(prod, dx_r)
                    self.integrate(fy2 - fy1, fx1 + ONE)
                    fx1, fy1 = 0, fy2
                    ex1 += 1
                else:  # down
                    fx2 = udiv(prod, -dy_r)
                    prod += dx * ONE
                    self.integrate(0 - fy1, fx1 + fx2)
                    fx1, fy1 = fx2, ONE
                    ey1 -= 1
                self.set_cell(ex1, ey1)
                if ex1 == ex2 and ey1 == ey2:
                    break
        self.integrate(fract256(to_y) - fy1, fx1 + fract256(to_x))
        self.x, self.y = to_x, to_y

    def conic_to(self, cx26, cy26, x26, y26):
        p0x, p0y = self.x, self.y
        p1x, p1y = cx26 * 4, cy26 * 4
        p2x, p2y = x26 * 4, y26 * 4
        bx, by = p1x - p0x, p1y - p0y
        ax, ay = p2x - p1x - bx, p2y - p1y - by
        dx = max(abs(ax), abs(ay))
        if dx <= ONE // 4:
            self.line_to(p2x, p2y)
            return
        shift = 0
        while dx > ONE // 4:
            dx >>= 2
            shift += 1
        rx, ry = ax << (33 - 2 * shift), ay << (33 - 2 * shift)
        qx = (bx << (33 - shift)) + (ax << (32 - 2 * shift))
        qy = (by << (33 - shift)) + (ay << (32 - 2 * shift))
        px, py = p0x << 32, p0y << 32
        for _ in range(1 << shift):
            px += qx
            py += qy
            qx += rx
            qy += ry
            self.line_to(px >> 32, py >> 32)

    def sweep(self):
        out = {}
        for ey in range(self.min_ey, self.max_ey):
            row = self.rows.get(ey)
            x = self.min_ex
            cover = 0
            if row:
                for ex in sorted(row):
                    ccov, carea = row[ex]
                    if cover != 0 and ex > x:
                        b = fill_rule(cover)
                        for xx in range(x, ex):
                            if b:
                                out[(xx, ey)] = b
                    cover += ccov * (ONE * 2)
                    area = cover - carea
                    if area != 0 and ex >= self.min_ex:
                        b = fill_rule(area)
                        if b:
                            out[(ex, ey)] = b
                    x = ex + 1
            if cover != 0:
                b = fill_rule(cover)
                for xx in range(x, self.max_ex):
                    if b:
                        out[(xx, ey)] = b
        return out


def render_outline(contours, dims):
    """contours: [(x, y, on_curve)] in 26.6 ints; dims: (left, top, width, rows)
    from FreeType's preset bitmap. Returns {(x, y): byte} in baseline-relative
    pixel coordinates (y up), the oracle's keying."""
    left, top, width, rows = dims
    r = Raster(left, top - rows, left + width, top)
    for cont in contours:
        pts = cont
        start_idx = next((k for k, p in enumerate(pts) if p[2]), None)
        if start_idx is None:
            sx = (pts[-1][0] + pts[0][0]) >> 1
            sy = (pts[-1][1] + pts[0][1]) >> 1
            seq = pts + [(sx, sy, True)]
            r.move_to(sx, sy)
            i = 0
        else:
            seq = pts[start_idx:] + pts[:start_idx]
            r.move_to(seq[0][0], seq[0][1])
            seq = seq + [seq[0]]
            i = 1
        while i < len(seq):
            x, y, on = seq[i]
            if on:
                r.line_to(x * 4, y * 4)
                i += 1
            else:
                nx, ny, non = seq[i + 1]
                if non:
                    end = (nx, ny)
                    i += 2
                else:
                    end = ((x + nx) >> 1, (y + ny) >> 1)
                    i += 1
                r.conic_to(x, y, end[0], end[1])
    mask = r.sweep()
    return {(ex, -ey - 1): v for (ex, ey), v in mask.items()}


def freetype_glyph(face, cp, px):
    face.set_char_size(px * 64)
    gid = face.get_char_index(cp)
    face.load_glyph(gid, freetype.FT_LOAD_NO_HINTING | freetype.FT_LOAD_NO_BITMAP)
    ol = face.glyph.outline
    pts = list(ol.points)
    contours, start = [], 0
    for end in ol.contours:
        contours.append([(pts[i][0], pts[i][1], bool(ol.tags[i] & 1)) for i in range(start, end + 1)])
        start = end + 1
    face.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
    bm = face.glyph.bitmap
    dims = (face.glyph.bitmap_left, face.glyph.bitmap_top, bm.width, bm.rows)
    ref = {}
    for rr in range(bm.rows):
        for c in range(bm.width):
            v = bm.buffer[rr * bm.pitch + c]
            if v:
                ref[(face.glyph.bitmap_left + c, -face.glyph.bitmap_top + rr)] = v
    return contours, dims, ref


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
    face = freetype.Face(font)
    bad = 0
    for px in (13, 16):
        for cp in (0x55, 0x70, 0x64, 0x61, 0x74, 0x65, 0x43, 0x6E, 0x63, 0x6C, 0x6F, 0x66, 0x69, 0x72, 0x6D):
            contours, dims, ref = freetype_glyph(face, cp, px)
            got = render_outline(contours, dims)
            diff = sum(1 for k in ref.keys() | got.keys() if ref.get(k, 0) != got.get(k, 0))
            bad += diff
            print(f'U+{cp:04X} px={px}: differing={diff}')
    print(f'total differing bytes: {bad}')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
