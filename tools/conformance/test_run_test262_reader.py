#!/usr/bin/env python3
"""Checks on the test262 runner's reading of a file; no engine and no suite.

The runner hands a test's own text to the binary, and the language makes that
text observable: `Function.prototype.toString` (§20.1.3.6) must answer a
function's source *as written*, so the file's bytes reach the engine and reach
a comparison. Two tests in `built-ins/Function/prototype/toString/` are written
with CR alone for exactly that reason.

`Path.read_text` opens in universal-newline mode, which turns `\r\n` and `\r`
into `\n`. On 4 December 2026 this runner read with it, so
`line-terminator-normalisation-CR.js` and `-CR-LF.js` both asked the engine for
`\n` and compared the answer with `\r`, and both were reported as failures the
engine does not have — two of the 244 failures the documents quoted. The
engine was right: with the file read as it stands, both pass.

So the property to keep is small and worth a check of its own: a reader either
keeps a line terminator or it does not, and it is invisible until something
puts the text next to a constant.

    python3 tools/conformance/test_run_test262_reader.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_test262  # noqa: E402  (the runner under test)

# What a file with each line-terminator convention is, and what a reader that
# keeps the text must answer. `\r\n` is the suite's usual ending and `\n` its
# usual body; `\r` alone is the two tests above.
CASES = {
    "lf": (b"var a = 1;\nvar b = 2;\n", "var a = 1;\nvar b = 2;\n"),
    "crlf": (b"var a = 1;\r\nvar b = 2;\r\n", "var a = 1;\r\nvar b = 2;\r\n"),
    "cr": (b"function\rf\r()\r{\r}\r", "function\rf\r()\r{\r}\r"),
    "mixed": (b"a;\rb;\nc;\r\nd;\n", "a;\rb;\nc;\r\nd;\n"),
}


class ReadsItsFileAsItStands(unittest.TestCase):
    def test_every_line_terminator_survives(self):
        with tempfile.TemporaryDirectory() as directory:
            for name, (raw, expected) in CASES.items():
                path = Path(directory) / (name + ".js")
                path.write_bytes(raw)
                self.assertEqual(
                    run_test262.read_source(path), expected,
                    "%s: the reader changed the line terminators of its file" % name)

    def test_a_cr_only_file_is_not_turned_into_a_lf_one(self):
        # The finding, stated the way it was found: the two are different, and
        # the runner must be able to tell them apart.
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cr.js"
            path.write_bytes(b"function\rf\r()\r{\r}\r")
            self.assertNotEqual(run_test262.read_source(path),
                                "function\nf\n()\n{\n}\n")
            self.assertIn("\r", run_test262.read_source(path))

    def test_universal_newlines_would_have_failed_these(self):
        # A negative control: the reader that was there before this one fails
        # every CR case, so the tests above are reading something real.
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "cr.js"
            path.write_bytes(CASES["cr"][0])
            self.assertNotEqual(path.read_text(encoding="utf-8"), CASES["cr"][1])

    def test_a_non_ascii_test_is_read_as_utf8(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "u.js"
            path.write_bytes("var \u00e9 = 1;\r\n".encode("utf-8"))
            self.assertEqual(run_test262.read_source(path), "var \u00e9 = 1;\r\n")


class FrontMatterSurvivesTheSameNewlines(unittest.TestCase):
    """The block that says `includes:` must be read from a CR-only file too.

    The reader above was the first half of the finding. The second: the block
    was split on `\n` alone, so a file written with CR was one long line and
    **no** field of it was read. `line-terminator-normalisation-CR.js` then ran
    with no harness and failed on `assertToStringOrNativeFunction is not
    defined` — a failure about the runner, reported as one about the engine.
    """

    BLOCK = (
        "// header\r/*---\r"
        "description: a CR-only test\r"
        "includes: [nativeFunctionMatcher.js]\r"
        "flags: [noStrict]\r"
        "features: [arrow-function]\r"
        "---*/\r"
        "body();\r"
    )

    def test_includes_are_read_from_a_cr_only_file(self):
        meta = run_test262.front_matter(self.BLOCK)
        self.assertEqual(meta["includes"], ["nativeFunctionMatcher.js"])
        self.assertEqual(meta["flags"], ["noStrict"])
        self.assertEqual(meta["features"], ["arrow-function"])

    def test_the_same_block_with_lf_reads_the_same(self):
        self.assertEqual(run_test262.front_matter(self.BLOCK.replace("\r", "\n")),
                         run_test262.front_matter(self.BLOCK))

    def test_a_negative_block_of_a_cr_only_file(self):
        block = self.BLOCK.replace("includes: [nativeFunctionMatcher.js]\r",
                                   "negative:\r  phase: parse\r  type: SyntaxError\r")
        self.assertEqual(run_test262.front_matter(block)["negative"],
                         {"phase": "parse", "type": "SyntaxError"})


class TheSuiteItself(unittest.TestCase):
    """The two tests that found this, read the way the runner now reads them."""

    def setUp(self):
        root = Path(run_test262.ROOT) / "build" / "test262"
        found = sorted(root.glob("test262-*")) if root.exists() else []
        if not found:
            self.skipTest("no test262 is unpacked under build/test262")
        self.suite = found[0] / "test" / "built-ins" / "Function" / "prototype" / "toString"

    def test_the_two_cr_tests_keep_their_cr(self):
        names = ["line-terminator-normalisation-CR.js",
                 "line-terminator-normalisation-CR-LF.js"]
        for name in names:
            path = self.suite / name
            if not path.exists():
                self.skipTest("%s is not in this test262" % name)
            text = run_test262.read_source(path)
            self.assertIn("\r", text, "%s has no CR once read" % name)
            # ... and its harness is found, which needs the block read as lines.
            self.assertEqual(run_test262.front_matter(text)["includes"],
                             ["nativeFunctionMatcher.js"],
                             "%s ran without its harness" % name)


def main() -> int:
    unittest.main(argv=[sys.argv[0], "-v"], exit=False)
    return 0


if __name__ == "__main__":
    sys.exit(main())
