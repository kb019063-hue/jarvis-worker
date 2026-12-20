#!/usr/bin/env python3
"""Exact and negative controls for translucent-glyph comparisons."""
import unittest
from unittest.mock import patch
from PIL import Image
import glyph_alpha_compare as gate


class AlphaControl(unittest.TestCase):
    def fixture(self):
        image = Image.new('RGBA', (576, 480))
        for ci, _ in enumerate(gate.CHARS):
            for pi, pair in enumerate(gate.PAIRS):
                i = ci * len(gate.PAIRS) + pi
                x, y = i % 12 * 48, i // 12 * 48
                image.paste(gate.expected('engine', *pair, 0), (x, y, x + 48, y + 48))
                image.putpixel((x + 8, y + 32), gate.expected('engine', *pair, 137))
        return image

    def test_exact_and_one_byte_loss(self):
        with patch.object(gate, 'reference', return_value=(1, {(0, 0): 137})):
            image = self.fixture()
            rows = gate.compare(None, image)
            self.assertFalse(any(r['models']['engine']['different_pixels'] for r in rows))
            r, g, b, a = image.getpixel((8, 32))
            image.putpixel((8, 32), (r ^ 1, g, b, a))
            row = gate.compare(None, image)[0]['models']['engine']
            self.assertEqual(row['different_pixels'], 1)
            self.assertEqual(row['different_channels'], 1)

    def test_alpha_and_bad_size(self):
        with patch.object(gate, 'reference', return_value=(1, {(0, 0): 137})):
            image = self.fixture()
            r, g, b, _ = image.getpixel((8, 32))
            image.putpixel((8, 32), (r, g, b, 254))
            self.assertEqual(gate.compare(None, image)[0]['models']['engine']['different_pixels'], 1)
            with self.assertRaises(ValueError):
                gate.compare(None, Image.new('RGBA', (1, 1)))

    def test_mended_and_lost_are_reported(self):
        with patch.object(gate, 'reference', return_value=(1, {(0, 0): 137})):
            image = self.fixture()
            rows = gate.compare(None, image)
            # Any model byte that differs from this engine-exact synthetic
            # image must count as lost, never as mended.
            lost = sum(r['models']['single_byte']['lost'] for r in rows)
            self.assertGreater(lost, 0)
            self.assertEqual(sum(r['models']['single_byte']['mended'] for r in rows), 0)

    def test_arithmetic_endpoints_and_refusals(self):
        pair = gate.PAIRS[3]
        for name in gate.MODELS:
            self.assertEqual(gate.expected(name, *pair, 0), (*pair[0], 255))
        with self.assertRaises(ValueError):
            gate.expected('unknown', *pair, 17)
        with patch.object(gate, 'reference', return_value=(1, {(-9, 0): 1})):
            with self.assertRaises(ValueError):
                gate.compare(None, self.fixture())


if __name__ == '__main__':
    unittest.main()
