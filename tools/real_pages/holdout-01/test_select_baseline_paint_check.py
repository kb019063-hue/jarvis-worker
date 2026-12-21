import unittest
from PIL import Image
import select_baseline_paint_check as p


class PaintCheck(unittest.TestCase):
    def setUp(self):
        self.boxes = {row: (8.0, 20.0 + 40 * i, 784.0, 19.0)
                      for i, row in enumerate(p.ROWS)}
        self.image = Image.new('RGBA', (800, 600), 'white')
        for x, y, _, _ in self.boxes.values():
            self.image.putpixel((int(x) + 10, int(y) + 4), (0, 0, 0, 255))

    def test_exact_and_alpha_difference(self):
        self.assertTrue(all(n == 0 for n in p.compare(self.image, self.boxes).values()))
        self.image.putpixel((18, 24), (0, 0, 0, 254))
        self.assertEqual(p.compare(self.image, self.boxes)['blank-control'], 1)

    def test_empty_fractional_and_bounds_are_rejected(self):
        blank = Image.new('RGBA', (800, 600), 'white')
        with self.assertRaises(ValueError): p.compare(blank, self.boxes)
        self.boxes['blank-control'] = (8.25, 20.0, 784.0, 19.0)
        with self.assertRaises(ValueError): p.compare(self.image, self.boxes)
        self.boxes['blank-control'] = (799.0, 20.0, 784.0, 19.0)
        with self.assertRaises(ValueError): p.compare(self.image, self.boxes)

    def test_layout_dump_requires_each_row_once(self):
        dump = '\n'.join(f'  BlockBox #{row} [x=8 y={20 + 40*i} w=784 h=19]'
                         for i, row in enumerate(p.ROWS))
        self.assertEqual(p.parse_boxes(dump), self.boxes)
        with self.assertRaises(ValueError): p.parse_boxes(dump + '\n' + dump)
        with self.assertRaises(ValueError): p.parse_boxes('')


if __name__ == '__main__':
    unittest.main()
