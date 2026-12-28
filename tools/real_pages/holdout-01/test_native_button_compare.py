#!/usr/bin/env python3
"""Synthetic negative controls for the per-row regression gate."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from PIL import Image

SCRIPT = Path(__file__).with_name('native_button_compare.py')
class CompareTest(unittest.TestCase):
    def test_row_and_outside_regressions_are_not_hidden(self):
        with tempfile.TemporaryDirectory() as tmp:
            ref, old, new = (Path(tmp)/name for name in ('ref.png', 'old.png', 'new.png'))
            img = Image.new('RGBA', (800, 600), (255, 255, 255, 255))
            img.save(ref)
            img.putpixel((10, 10), (0, 0, 0, 255)); img.save(old)
            def run():
                return subprocess.run([sys.executable, str(SCRIPT), str(ref), str(old), str(new)],
                                      text=True, capture_output=True)
            img.save(new)
            self.assertEqual(run().returncode, 0)
            # Remove the old mismatch but add an alpha-only change in another row.
            img.putpixel((10, 10), (255, 255, 255, 255))
            img.putpixel((10, 160), (255, 255, 255, 254)); img.save(new)
            result = run()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('probe regression', result.stderr)
            img.putpixel((10, 160), (255, 255, 255, 255))
            img.putpixel((300, 500), (0, 0, 0, 255)); img.save(new)
            self.assertNotEqual(run().returncode, 0)
            Image.new('RGBA', (1, 1)).save(new)
            self.assertNotEqual(run().returncode, 0)

if __name__ == '__main__': unittest.main()
