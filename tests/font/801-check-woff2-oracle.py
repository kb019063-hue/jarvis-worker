#!/usr/bin/env python3
"""Grade a WOFF 2 decoder against the independent oracle contract.

    python3 tests/font/801-check-woff2-oracle.py --decoder build/801-woff2-probe

Two grades run. The fixture grade replays tests/font/801-woff2-oracle.json:
every accept fixture must decode to its byte-exact golden (the oracle's
reconstruction, cross-checked against the reference decoder of the
specification's editors) and every refuse fixture must fail. The corpus
grade replays the W3C's compiled Format tests (downloaded to
build/801-w3c-tests when absent) against the validity contract in
testcaseindex.xht: the decoder must accept exactly the cases marked valid.
The metadata stream families are out of scope (never inflated or
interpreted, as WOFF 1 chose in Phase 652) and are reported separately.
"""
import argparse
import json
import re
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
W3C_COMPILED = ("https://codeload.github.com/w3c/woff2-compiled-tests"
                "/tar.gz/refs/heads/main")
# The metadata stream is never inflated or interpreted; these families test
# its content and belong to the display layer.
OUT_OF_SCOPE_PREFIXES = (
    "metadata-metaOrigLength", "metadata-compression", "metadata-encoding",
    "metadata-well-formed", "metadata-schema",
)


def ensure_corpus(build: Path) -> Path:
    root = build / "801-w3c-tests"
    if (root / "Format/Tests/xhtml1/testcaseindex.xht").exists():
        return root
    root.parent.mkdir(parents=True, exist_ok=True)
    tgz = build / "801-w3c-tests.tar.gz"
    print(f"downloading the W3C compiled tests to {tgz} ...")
    urllib.request.urlretrieve(W3C_COMPILED, tgz)
    with tarfile.open(tgz) as tf:
        tf.extractall(root.parent)
    extracted = root.parent / "woff2-compiled-tests-main"
    extracted.rename(root)
    return root


def grade_fixtures(decoder: Path) -> tuple:
    manifest = json.loads((HERE / "801-woff2-oracle.json").read_text())
    ok = bad = 0
    for f in manifest["fixtures"]:
        path = HERE / f["file"]
        out = Path("/tmp/801-check-out.bin")
        r = subprocess.run([str(decoder), str(path), str(out)],
                           capture_output=True)
        if f["expect"] == "accept":
            want = (HERE / f["golden"]).read_bytes()
            got = out.read_bytes() if r.returncode == 0 else b""
            if got == want:
                ok += 1
            else:
                bad += 1
                print(f"FIXTURE MISMATCH {f['file']}: "
                      f"exit {r.returncode}, want {len(want)} bytes, "
                      f"got {len(got)}")
        else:
            if r.returncode == 1:
                ok += 1
            else:
                bad += 1
                print(f"FIXTURE NOT REFUSED {f['file']}: exit {r.returncode}")
    return ok, bad


def grade_corpus(decoder: Path, corpus: Path) -> tuple:
    index = (corpus / "Format/Tests/xhtml1/testcaseindex.xht").read_text(
        encoding="utf-8", errors="replace")
    validity = dict(re.findall(r'id="([^"]+)-validity">(Yes|No)<', index))
    tests_dir = corpus / "Format/Tests/xhtml1"
    agree = out_of_scope = mismatch = 0
    for case_id, valid in sorted(validity.items()):
        if valid == "No" and case_id.startswith(OUT_OF_SCOPE_PREFIXES):
            # refusing these needs the metadata content, which is never
            # inflated or interpreted here
            out_of_scope += 1
            continue
        path = tests_dir / f"{case_id}.woff2"
        if not path.exists():
            print(f"missing case file: {case_id}")
            mismatch += 1
            continue
        r = subprocess.run([str(decoder), str(path)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        accepted = r.returncode == 0
        if accepted == (valid == "Yes"):
            agree += 1
        else:
            mismatch += 1
            print(f"CORPUS MISMATCH {case_id}: contract says {valid}, "
                  f"decoder {'accepted' if accepted else 'refused'}")
    return agree, out_of_scope, mismatch


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--decoder", required=True, type=Path)
    ap.add_argument("--w3c", type=Path, default=None)
    ap.add_argument("--no-corpus", action="store_true")
    args = ap.parse_args()
    if not args.decoder.exists():
        print(f"no such decoder: {args.decoder}")
        return 2
    ok, bad = grade_fixtures(args.decoder)
    print(f"fixtures: {ok} agree, {bad} mismatched")
    if not args.no_corpus:
        corpus = args.w3c or ensure_corpus(HERE.parent.parent / "build")
        agree, oos, mismatch = grade_corpus(args.decoder, corpus)
        print(f"W3C Format corpus: {agree} agree, {oos} out of scope, "
              f"{mismatch} mismatched")
        bad += mismatch
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
