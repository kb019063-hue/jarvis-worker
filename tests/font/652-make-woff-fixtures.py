#!/usr/bin/env python3
"""Regenerate the Phase 652 WOFF 1 oracle with independent fontTools + zlib.

    python3 -m pip install --target build/652-python-deps fonttools==4.69.1
    PYTHONPATH=build/652-python-deps python3 tests/font/652-make-woff-fixtures.py

Only generated small font fixtures are kept. Ahem's public-domain/CC0 notice
is in its name table and README.md. No engine code participates in generation.
"""
from io import BytesIO
from pathlib import Path
import hashlib
import json
import struct
import zlib

from fontTools import version
from fontTools.ttLib import TTFont
from fontTools.ttLib.sfnt import WOFFFlavorData

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SOURCE = ROOT / "tests/wpt/fonts/Ahem.ttf"

font = TTFont(SOURCE, recalcTimestamp=False)
font.flavor = "woff"
font.flavorData = WOFFFlavorData()
font.flavorData.metaData = b'<?xml version="1.0"?><metadata version="1.0"><description><text>Phase 652</text></description></metadata>'
font.flavorData.privData = b"opaque-private-data-652"
stream = BytesIO()
font.save(stream, reorderTables=False)
compressed = stream.getvalue()
(HERE / "652-ahem.woff").write_bytes(compressed)

# fontTools reconstructs the SFNT independently of Litebird. Preserve original
# physical order (reorderTables=False) for exact comparison, not only metrics.
font = TTFont(BytesIO(compressed), recalcTimestamp=False)
font.flavor = None
stream = BytesIO()
font.save(stream, reorderTables=False)
sfnt = stream.getvalue()
(HERE / "652-ahem-decoded.ttf").write_bytes(sfnt)

# Exercise raw tables without relying on a second WOFF writer in the engine.
# This packer is deliberately Python-only, uses the independently decoded
# SFNT's directory, and is cross-read by fontTools below.
count = struct.unpack_from(">H", sfnt, 4)[0]
entries = [struct.unpack_from(">4sIII", sfnt, 12 + 16 * i) for i in range(count)]
off = 44 + count * 20
payload = bytearray()
records = {}
for tag, checksum, start, length in sorted(entries, key=lambda e: e[2]):
    records[tag] = struct.pack(">4sIIII", tag, off, length, length, checksum)
    table = sfnt[start:start + length]
    payload += table + b"\0" * (-length % 4)
    off += (length + 3) & ~3
header = struct.pack(">4sIIHHIHHIIIII", b"wOFF", struct.unpack_from(">I", sfnt)[0],
                     off, count, 0, len(sfnt), 1, 0, 0, 0, 0, 0, 0)
raw = header + b"".join(records[tag] for tag in sorted(records)) + payload
(HERE / "652-ahem-raw.woff").write_bytes(raw)

for data in (compressed, raw):
    f = TTFont(BytesIO(data), checkChecksums=2, recalcTimestamp=False)
    for tag in f.reader.keys():
        # Forces fontTools' independent decompression and checksum checks.
        assert f.reader[tag] == TTFont(BytesIO(sfnt), recalcTimestamp=False).reader[tag]
    assert f["hmtx"].metrics[f.getBestCmap()[ord("X")]][0] == f["head"].unitsPerEm

manifest = {
    "fonttools": version,
    "source": str(SOURCE.relative_to(ROOT)),
    "source_sha256": hashlib.sha256(SOURCE.read_bytes()).hexdigest(),
    "zlib": zlib.ZLIB_VERSION,
    "tables": count,
    "files": {name: {"bytes": len((HERE/name).read_bytes()),
                     "sha256": hashlib.sha256((HERE/name).read_bytes()).hexdigest()}
              for name in ("652-ahem.woff", "652-ahem-raw.woff", "652-ahem-decoded.ttf")},
}
(HERE / "652-woff-oracle.json").write_text(json.dumps(manifest, indent=2) + "\n")
print(json.dumps(manifest, indent=2))
