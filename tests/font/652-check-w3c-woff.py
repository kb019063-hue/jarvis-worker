#!/usr/bin/env python3
"""Check WOFF 1 container accept/refuse behavior against W3C's own UA fonts.

    c++ -std=c++20 -O2 -Iinclude tests/font/652-woff-probe.cpp \
        src/render/WoffDecoder.cpp src/net/Deflate.cpp -o build/652-woff-probe
    python3 tests/font/652-check-w3c-woff.py --decoder build/652-woff-probe

Downloads only to ignored build/. Does not grade CFF outline rendering or
metadata presentation, which Litebird does not implement. Expected accept or
reject comes from the original test page: its test glyph P requires loading;
F requires refusing the test font in favor of the installed fallback.
"""
import argparse
import io
from pathlib import Path
import re
import subprocess
import tarfile
import urllib.request

COMMIT = "c509acda9b5e4b976b1f07d268c47b67e1430047"
ROOT = Path(__file__).resolve().parents[2]
TARGET = ROOT / "build" / "652-w3c-ua"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--decoder", required=True)
    args = parser.parse_args()
    decoder = str(Path(args.decoder).resolve())
    if not (TARGET / "manifest.txt").exists():
        url = "https://codeload.github.com/w3c/woff/tar.gz/" + COMMIT
        with urllib.request.urlopen(url, timeout=60) as response:
            archive = response.read()
        with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
            for member in tar.getmembers():
                marker = "/woff1/tests/UserAgent/"
                if marker not in member.name or not member.isfile():
                    continue
                relative = Path(member.name.split(marker, 1)[1])
                if relative.is_absolute() or ".." in relative.parts:
                    raise ValueError("unsafe archive member")
                dest = TARGET / relative
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(tar.extractfile(member).read())
    passed = 0
    failures = []
    skipped = 0
    for font in sorted((TARGET / "Tests/xhtml1/resources").glob("*.woff")):
        page = font.parent.parent / (font.stem + ".xht")
        if not page.exists():
            skipped += 1
            continue
        text = page.read_text()
        glyph = re.search(r'<div class="test">([PF])</div>', text)
        if not glyph:
            skipped += 1
            continue
        expected = glyph[1] == "P"
        result = subprocess.run([decoder, str(font)], capture_output=True, timeout=10)
        if result.returncode not in (0, 1):
            raise RuntimeError(f"probe error {result.returncode}: {font}: {result.stderr!r}")
        actual = result.returncode == 0
        if actual == expected:
            passed += 1
        else:
            failures.append(f"{font.name}: expected {'accept' if expected else 'refuse'}, got {'accept' if actual else 'refuse'}")
    for failure in failures:
        print(failure)
    print(f"W3C WOFF 1 {COMMIT[:12]}: {passed}/{passed+len(failures)} container decisions agree; {skipped} non-standalone resources skipped")
    return bool(failures)


if __name__ == "__main__":
    raise SystemExit(main())
