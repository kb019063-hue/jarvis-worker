#!/usr/bin/env python3
"""Synthetic controls: alpha, overlap, fractional bounds, clipping, size refusal."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
from PIL import Image

spec = importlib.util.spec_from_file_location('pixel_diagnostic', Path(__file__).with_name('pixel_diagnostic.py'))
pixels = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pixels)

class PixelDiagnosticTest(unittest.TestCase):
    def test_exact_rgba_and_overlap(self):
        with tempfile.TemporaryDirectory() as directory:
            a, b = Path(directory)/'a.png', Path(directory)/'b.png'
            img = Image.new('RGBA', (4, 3), (0, 0, 0, 255))
            img.save(a)
            img.putpixel((1, 0), (0, 0, 0, 254))
            img.putpixel((2, 1), (5, 6, 7, 255))
            img.putpixel((3, 2), (1, 1, 1, 1))
            img.save(b)
            result = pixels.compare(a, b, {'first': [1.1, 0, 3, 2], 'second': [2, 1, 10, 10]})
            self.assertEqual(result['different_pixels'], 3)
            self.assertEqual(result['bounding_box'], [1, 0, 4, 3])
            self.assertEqual(result['different_channels'], {'r': 2, 'g': 2, 'b': 2, 'a': 2})
            self.assertEqual(result['regions']['first']['different_pixels'], 2)
            self.assertEqual(result['regions']['second']['different_pixels'], 2)
            self.assertEqual(result['outside_region_union'], 0)
            self.assertEqual(pixels.compare(a, a, {})['bounding_box'], None)
            self.assertEqual(pixels.compare(a, b, {})['outside_region_union'], 3)
            empty = pixels.compare(a, b, {'zero-width': [1.2, 0, 1.2, 1], 'zero-height': [1, 0.2, 2, 0.2]})
            self.assertEqual(empty['regions']['zero-width']['different_pixels'], 0)
            self.assertEqual(empty['regions']['zero-height']['different_pixels'], 0)
            self.assertEqual(empty['outside_region_union'], 3)
            with self.assertRaises(ValueError): pixels.compare(a, b, {'bad': [2, 0, 1, 2]})
            with self.assertRaises(ValueError): pixels.compare(a, b, {'bad': [0, 0, float('nan'), 2]})
            Image.new('RGBA', (1, 1)).save(b)
            with self.assertRaises(ValueError): pixels.compare(a, b, {})

if __name__ == '__main__': unittest.main()
