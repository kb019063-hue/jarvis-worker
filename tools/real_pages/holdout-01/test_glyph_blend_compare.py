#!/usr/bin/env python3
"""Negative and exact controls for the strict RGBA glyph compositor gate."""
import unittest
from unittest.mock import patch
from PIL import Image
import glyph_blend_compare as gate


class BlendControl(unittest.TestCase):
    def fixture(self):
        image = Image.new('RGBA', (576, 240))
        for ci, _ in enumerate(gate.CHARS):
            for pi, (bg, fg, alpha) in enumerate(gate.PAIRS):
                i = ci * 4 + pi
                left, top = i % 12 * 48, i // 12 * 48
                image.paste(gate.blend(bg, fg, alpha, 0), (left, top, left + 48, top + 48))
                image.putpixel((left + 8, top + 32), gate.blend(bg, fg, alpha, 137))
        return image

    def test_exact_and_one_byte_mismatch(self):
        with patch.object(gate, 'reference', return_value=(1, {(0, 0): 137})):
            image = self.fixture()
            self.assertFalse(any(r['different_pixels'] for r in gate.compare(None, image)))
            r, g, b, a = image.getpixel((8, 32))
            image.putpixel((8, 32), (r ^ 1, g, b, a))
            rows = gate.compare(None, image)
            self.assertEqual(rows[0]['different_pixels'], 1)
            self.assertEqual(rows[0]['different_channels'], 1)

    def test_alpha_and_wrong_dimensions(self):
        with patch.object(gate, 'reference', return_value=(1, {(0, 0): 137})):
            image = self.fixture()
            r, g, b, _ = image.getpixel((8, 32))
            image.putpixel((8, 32), (r, g, b, 254))
            self.assertEqual(gate.compare(None, image)[0]['different_pixels'], 1)
            with self.assertRaises(ValueError):
                gate.compare(None, Image.new('RGBA', (1, 1)))

    def test_browser_metadata(self):
        metadata = {'version': 'HeadlessChrome/131.0.6778.0',
                    'span_fonts': [{'postScriptName': 'DejaVuSans', 'isCustomFont': True}]}
        gate.check_browser(metadata)
        metadata['span_fonts'][0]['isCustomFont'] = False
        with self.assertRaises(ValueError):
            gate.check_browser(metadata)
        with self.assertRaises(ValueError):
            gate.check_browser({'version': 'wrong', 'span_fonts': []})

    def test_engine_samples(self):
        rows = [[list(gate.blend(bg, fg, alpha, cov)) for cov in range(256)]
                for bg, fg, alpha in gate.PAIRS]
        self.assertEqual(gate.check_engine(rows), 0)
        rows[2][1][0] ^= 1
        self.assertEqual(gate.check_engine(rows), 1)
        rows[0][0][0] = True
        with self.assertRaises(ValueError):
            gate.check_engine(rows)
        with self.assertRaises(ValueError):
            gate.check_engine([])

    def test_blend_endpoints(self):
        self.assertEqual(gate.blend((12, 34, 56), (90, 80, 70), 255, 0), (12, 34, 56, 255))
        self.assertEqual(gate.blend((12, 34, 56), (90, 80, 70), 255, 255), (90, 80, 70, 255))


if __name__ == '__main__':
    unittest.main()
