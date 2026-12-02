#!/usr/bin/env python3
"""A tiny pure-Python GIF89a writer, used to build the animation corpus.

Written out by hand (no Pillow in this sandbox, and the corpus must not depend
on one anyway): the fixtures are four-colour solid/parted canvases whose
intended pixels are known to the byte, so the writer and the reference pixels
in tests/media/gif/corpus.json are two independent statements of the same
intent, and verify_gif_animation.py's decoder is a third.
"""

from __future__ import annotations


def lzw_encode(indices: list[int], min_code_size: int) -> bytes:
    """GIF LZW-compress a row of colour indices (variable-length codes,
    LSB-first packing, 255-byte sub-blocks)."""
    clear = 1 << min_code_size
    eoi = clear + 1
    code_size = min_code_size + 1
    table: dict[bytes, int] = {bytes([i]): i for i in range(clear)}
    next_code = eoi + 1

    out_bits = 0
    out_len = 0
    payload = bytearray()

    def emit(code: int) -> None:
        nonlocal out_bits, out_len
        out_bits |= code << out_len
        out_len += code_size
        while out_len >= 8:
            payload.append(out_bits & 0xFF)
            out_bits >>= 8
            out_len -= 8

    emit(clear)
    phrase = b""
    for idx in indices:
        candidate = phrase + bytes([idx])
        if candidate in table:
            phrase = candidate
        else:
            emit(table[phrase])
            if next_code <= 4095:
                table[candidate] = next_code
                if next_code == (1 << code_size) and code_size < 12:
                    code_size += 1
                next_code += 1
            else:
                emit(clear)
                table = {bytes([i]): i for i in range(clear)}
                code_size = min_code_size + 1
                next_code = eoi + 1
            phrase = bytes([idx])
    if phrase:
        emit(table[phrase])
    emit(eoi)
    if out_len > 0:
        payload.append(out_bits & 0xFF)

    sub_blocks = bytearray()
    for i in range(0, len(payload), 255):
        chunk = payload[i:i + 255]
        sub_blocks.append(len(chunk))
        sub_blocks += chunk
    sub_blocks.append(0)
    return bytes([min_code_size]) + bytes(sub_blocks)


def u16(value: int) -> bytes:
    return bytes([value & 0xFF, (value >> 8) & 0xFF])


class GifBuilder:
    """An animated GIF89a with one global colour table (up to 256 entries)."""

    def __init__(self, width: int, height: int, palette: list[tuple[int, int, int]]) -> None:
        assert 2 <= len(palette) <= 256
        self.width = width
        self.height = height
        self.palette = palette
        table_bits = max(1, (len(palette) - 1).bit_length())
        table_size = 1 << table_bits
        self.table_bits = table_bits
        entries = list(palette) + [(0, 0, 0)] * (table_size - len(palette))
        self.header = b"GIF89a" + u16(width) + u16(height) + bytes([
            0x80 | ((table_bits - 1) & 0x07),  # GCT present, size - 1
            0, 0,
        ]) + b"".join(bytes(c) for c in entries)
        self.body = bytearray()

    def netscape_loop(self, loop_count: int) -> None:
        """The NETSCAPE2.0 application extension: `loop_count` plays after the
        first, 0 meaning loop forever. Absent means one play."""
        self.body += b"\x21\xFF\x0BNETSCAPE2.0" + bytes([3, 1]) + u16(loop_count) + b"\x00"

    def frame(
        self,
        indices: list[int],
        delay_hundredths: int,
        disposal: int = 0,
        transparent_index: int | None = None,
        left: int = 0,
        top: int = 0,
        width: int | None = None,
        height: int | None = None,
    ) -> None:
        w = self.width if width is None else width
        h = self.height if height is None else height
        assert len(indices) == w * h
        packed = ((disposal & 0x07) << 2) | (1 if transparent_index is not None else 0)
        self.body += b"\x21\xF9\x04" + bytes([packed]) + u16(delay_hundredths) + bytes([
            transparent_index if transparent_index is not None else 0
        ]) + b"\x00"
        self.body += b"\x2C" + u16(left) + u16(top) + u16(w) + u16(h) + bytes([0])
        self.body += lzw_encode(indices, max(2, self.table_bits))

    def finish(self) -> bytes:
        return self.header + bytes(self.body) + b"\x3B"
