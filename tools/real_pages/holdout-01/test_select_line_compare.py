import copy
import json
import tempfile
import unittest
from pathlib import Path
import select_line_compare as c


def observations():
    return {k: ([15, 0, 0] if k.endswith(' marker') else [1] * c.LENGTHS[k.split()[1]])
            for k in c.KEYS}


class Comparison(unittest.TestCase):
    def test_exact_and_fractional_difference(self):
        a = observations(); b = copy.deepcopy(a)
        self.assertEqual(c.compare(a, b), ([], []))
        b['align marker'][0] += 0.001
        self.assertEqual(c.compare(a, b), ([], ['align marker']))

    def test_invalid_marker_geometry(self):
        a = observations(); b = copy.deepcopy(a)
        b['both label'][4] += 1
        b['text marker'][1] = 1
        self.assertEqual(len(c.compare(a, b)[0]), 2)

    def test_parse_negative_cases(self):
        a = observations()
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 'readings'
            def save(): p.write_text(''.join(f'{k} => {json.dumps(v)}\n' for k, v in a.items()))
            save(); self.assertEqual(c.read(p), a)
            p.write_text(p.read_text() + 'text marker => [1,0,0]\n')
            with self.assertRaises(ValueError): c.read(p)
            del a['text marker']; save()
            with self.assertRaises(ValueError): c.read(p)
            a['text marker'] = [float('nan'), 0, 0]; save()
            with self.assertRaises(ValueError): c.read(p)
            a['text marker'] = [True, 0, 0]; save()
            with self.assertRaises(ValueError): c.read(p)


if __name__ == '__main__':
    unittest.main()
