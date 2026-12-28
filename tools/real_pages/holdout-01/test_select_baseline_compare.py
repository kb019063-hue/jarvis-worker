import copy
import json
import tempfile
import unittest
from pathlib import Path

import select_baseline_compare as c


def observations():
    result = {}
    for key in c.KEYS:
        kind = key.split()[1]
        if key == 'select computed':
            result[key] = ['baseline', '0px', '19px', 'normal', '13px']
        elif kind == 'baseline':
            result[key] = [15, 0, 0]
        else:
            result[key] = [1] * c.LENGTHS[kind]
    return result


class TestGeometry(unittest.TestCase):
    def test_exact_and_one_coordinate(self):
        a = observations()
        self.assertEqual(c.compare(a, a), ([], []))
        b = copy.deepcopy(a)
        b['blank baseline'][0] += 0.001
        self.assertEqual(c.compare(a, b), ([], ['blank baseline']))

    def test_marker_must_not_change_geometry_or_have_size(self):
        a = observations()
        b = copy.deepcopy(a)
        b['blank label'][4] += 1
        b['text baseline'][1] = 1
        errors, _ = c.compare(a, b)
        self.assertEqual(len(errors), 2)

    def test_file_validation(self):
        a = observations()
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 'data'
            def save(data):
                p.write_text(''.join(f'{k} => {json.dumps(v)}\n' for k, v in data.items()))
            save(a)
            self.assertEqual(c.read(p), a)
            p.write_text(p.read_text() + 'blank baseline => [1,0,0]\n')
            with self.assertRaises(ValueError): c.read(p)
            del a['text baseline']
            save(a)
            with self.assertRaises(ValueError): c.read(p)
            a['text baseline'] = [float('nan'), 0, 0]
            save(a)
            with self.assertRaises(ValueError): c.read(p)


if __name__ == '__main__':
    unittest.main()
