#!/usr/bin/env python3
"""Negative controls for the holdout evidence verifier (stdlib; Pillow optional)."""

import copy
import importlib.util
from pathlib import Path
import tempfile
import unittest

import verify
import worker_probe


class VerifyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ids = {}
        cls.steps = {}
        cls.reference = {}
        cls.native = {}
        for holdout in verify.HOLDOUTS:
            directory = verify.HERE / f"holdout-{holdout}"
            cls.ids[holdout], cls.steps[holdout] = verify.frozen(holdout)
            cls.reference[holdout] = verify.load(directory / "reference.json")
            cls.native[holdout] = verify.load(directory / "litebird.json")

    def test_committed_checkpoint(self):
        for holdout, score in (("01", (4, 3)), ("02", (4, 2))):
            with self.subTest(holdout=holdout):
                self.assertEqual(verify.verify(holdout, verify.HERE / f"holdout-{holdout}"), score)

    def test_reference_must_pass_all_gates(self):
        data = copy.deepcopy(self.reference["01"])
        data["rows"][0]["trace"][0]["got"] = "wrong"
        with self.assertRaisesRegex(verify.EvidenceError, "H1 trace 1"):
            verify.reference(data, self.ids["01"], self.steps["01"], "reference")

    def test_reference_rejects_page_errors_missing_assets_and_wrong_browser(self):
        for field, bad in (("errors", ["page error"]), ("missing", ["asset"]), ("pass", False)):
            with self.subTest(field=field):
                data = copy.deepcopy(self.reference["02"])
                data["rows"][0][field] = bad
                with self.assertRaises(verify.EvidenceError):
                    verify.reference(data, self.ids["02"], self.steps["02"], "reference")
        data = copy.deepcopy(self.reference["02"])
        data["browser"] = "other"
        with self.assertRaisesRegex(verify.EvidenceError, "browser"):
            verify.reference(data, self.ids["02"], self.steps["02"], "reference")

    def test_native_failure_cannot_be_silently_promoted(self):
        data = copy.deepcopy(self.native["01"])
        data[3]["pass"] = True
        data[3]["failures"] = []
        with self.assertRaisesRegex(verify.EvidenceError, "wrong checkpoint pass flag"):
            verify.native(data, self.ids["01"], self.steps["01"], "01", "native")

    def test_native_wrong_target_and_missing_gate_are_not_ignored(self):
        data = copy.deepcopy(self.native["01"])
        data[3]["trace"][-1]["hit"] = data[3]["trace"][-1]["hit"].replace("label#", "input#")
        with self.assertRaisesRegex(verify.EvidenceError, "label#"):
            verify.native(data, self.ids["01"], self.steps["01"], "01", "native")
        data = copy.deepcopy(self.native["01"])
        data[0]["trace"].pop()
        with self.assertRaisesRegex(verify.EvidenceError, "missing or extra native trace"):
            verify.native(data, self.ids["01"], self.steps["01"], "01", "native")

    def test_popover_and_worker_failures_are_not_hidden(self):
        for index, old, new in ((0, "false", "true"), (1, "Result: 0", "Result: 42")):
            data = copy.deepcopy(self.native["02"])
            position = 0 if index == 0 else -1
            data[index]["trace"][position]["got"] = new
            self.assertNotEqual(old, new)
            with self.subTest(index=index), self.assertRaises(verify.EvidenceError):
                verify.native(data, self.ids["02"], self.steps["02"], "02", "native")

    def test_native_rows_order_and_process_exit_are_strict(self):
        data = copy.deepcopy(self.native["02"])
        data.reverse()
        with self.assertRaisesRegex(verify.EvidenceError, "row IDs/order"):
            verify.native(data, self.ids["02"], self.steps["02"], "02", "native")
        data = copy.deepcopy(self.native["02"])
        data[0]["exit"] = 2
        with self.assertRaisesRegex(verify.EvidenceError, "did not exit 0"):
            verify.native(data, self.ids["02"], self.steps["02"], "02", "native")

    def test_log_must_end_and_agree_with_json(self):
        directory = verify.HERE / "holdout-01"
        raw = (directory / "H4.log").read_text()
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "H4.log"
            path.write_text(raw.replace("READ\t<empty>\n", "READ\t\n"))
            trace, blocked = verify.trace_log(path, self.steps["01"]["H4"], "log")
            self.assertEqual(trace[-2], {"check": "input cleared", "got": ""})
            self.assertEqual(blocked, ["no clickable target: .todo-list .toggle"])
            path.write_text(raw.replace("END\n", ""))
            with self.assertRaisesRegex(verify.EvidenceError, "END marker"):
                verify.trace_log(path, self.steps["01"]["H4"], "log")

    def test_review_rejects_inexact_pixel_summary(self):
        directory = verify.HERE / "holdout-01"
        text = (directory / "review.json").read_text()
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "review.json"
            path.write_text(text.replace('"exact": false', '"exact": true', 1))
            with self.assertRaisesRegex(verify.EvidenceError, "pixel review"):
                verify.frames(Path(temporary), "01", self.ids["01"], self.steps["01"], False)
            path.write_text(text.replace('"different_pixels": 18815', '"different_pixels": 18814'))
            with self.assertRaisesRegex(verify.EvidenceError, "pixel review"):
                verify.frames(Path(temporary), "01", self.ids["01"], self.steps["01"], False)
            path.write_text(text.replace('"exact": false', '"exact": 0', 1))
            with self.assertRaisesRegex(verify.EvidenceError, "pixel review"):
                verify.frames(Path(temporary), "01", self.ids["01"], self.steps["01"], False)

    def test_worker_diagnostic_rejects_an_unproven_result(self):
        directory = verify.HERE / "holdout-02"
        text = (directory / "worker-diagnostic.log").read_text()
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary) / "worker-diagnostic.log"
            path.write_text(text.replace("Result: 0", "Result: 42"))
            with self.assertRaisesRegex(verify.EvidenceError, "observations"):
                verify.worker_diagnostic(Path(temporary))
            lines = text.splitlines()
            lines[1], lines[2] = lines[2], lines[1]
            path.write_text("\n".join(lines) + "\n")
            with self.assertRaisesRegex(verify.EvidenceError, "event order"):
                verify.worker_diagnostic(Path(temporary))

    def test_worker_probe_is_read_only_and_normalizes_empty(self):
        self.assertEqual([op for op, arg in worker_probe.COMMANDS if op not in ("read", "click", "type", "key")], [])
        self.assertEqual(worker_probe.normalized("READ\t\nEND\n"), "READ\t<empty>\nEND\n")
        self.assertEqual(worker_probe.normalized("READ\t06\nEND\n"), "READ\t06\nEND\n")

    @unittest.skipUnless(importlib.util.find_spec("PIL"), "Pillow is optional; PNGs are checked separately with --runs")
    def test_pixels_include_alpha_and_reject_wrong_dimensions(self):
        from PIL import Image
        from pixel_diff import compare
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            reference = root / "reference.png"
            native = root / "native.png"
            Image.new("RGBA", verify.SIZE, (10, 20, 30, 0)).save(reference)
            Image.new("RGBA", verify.SIZE, (10, 20, 30, 1)).save(native)
            self.assertEqual(compare(reference, native), {"different_pixels": 480000, "pixels": 480000, "exact": False})
            Image.new("RGBA", verify.SIZE, (10, 20, 30, 0)).save(native)
            self.assertEqual(compare(reference, native), {"different_pixels": 0, "pixels": 480000, "exact": True})
            Image.new("RGBA", (1, 1), (10, 20, 30, 0)).save(native)
            with self.assertRaisesRegex(ValueError, "unexpected dimensions"):
                compare(reference, native)


if __name__ == "__main__":
    unittest.main()
