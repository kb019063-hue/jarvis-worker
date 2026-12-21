import unittest
import select_line_paint as p


class PaintPositions(unittest.TestCase):
    def setUp(self):
        self.layout = '\n'.join(f' BlockBox #{row} [x=8 y={i * 30} w=784 h=20]'
                                for i, row in enumerate(p.ROWS))
        self.paint = '\n'.join(f' DrawText: (8, {i * 30 + 2}) "Favorite" Color: #222222'
                               for i, _ in enumerate(p.ROWS))

    def test_positions_and_change(self):
        result = p.positions(self.layout, self.paint)
        self.assertEqual(list(result.values()), [2.0] * 10)
        altered = self.paint.replace('(8, 2)', '(8, 3)', 1)
        self.assertEqual(p.positions(self.layout, altered)['default-control'], 3.0)

    def test_missing_duplicate_and_wrong_commands(self):
        with self.assertRaises(ValueError): p.positions('', self.paint)
        with self.assertRaises(ValueError): p.positions(self.layout + '\n' + self.layout, self.paint)
        with self.assertRaises(ValueError): p.positions(self.layout, self.paint.replace('Favorite', 'Other', 1))
        with self.assertRaises(ValueError): p.positions(self.layout, self.paint.replace('#222222', '#ffffff', 1))
        with self.assertRaises(ValueError): p.positions(self.layout, self.paint.replace('(8, 2)', '(9, 2)', 1))


if __name__ == '__main__':
    unittest.main()
