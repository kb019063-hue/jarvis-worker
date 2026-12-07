#!/usr/bin/env python3
"""Negative controls for exact RGBA and regional probe gates."""
import tempfile
from pathlib import Path
from PIL import Image
from fractional_size_compare import report

with tempfile.TemporaryDirectory() as d:
    root = Path(d)
    def save(name, pixels=(), size=(800, 600)):
        image = Image.new('RGBA', size, (255, 255, 255, 255))
        for x, y, color in pixels:
            image.putpixel((x, y), color)
        path = root / (name + '.png')
        image.save(path)
        return path
    white = save('white')
    one = save('one', [(10, 10, (0, 0, 0, 255))])
    moved = save('moved', [(10, 45, (0, 0, 0, 255))])
    alpha = save('alpha', [(10, 10, (255, 255, 255, 254))])
    outside = save('outside', [(700, 500, (0, 0, 0, 255))])
    wrong = save('wrong', size=(1, 1))
    assert not report(white, one, one)[1]
    assert report(white, one, one, True)[1]
    assert not report(white, one, white, True)[1]
    assert report(white, one, moved)[1]  # improvement in row 10 cannot mask row 45
    assert report(white, white, alpha)[1]
    assert report(white, white, outside)[1]
    try:
        report(white, white, wrong)
        raise AssertionError('wrong size accepted')
    except ValueError:
        pass
print('fractional-size comparison controls pass')
