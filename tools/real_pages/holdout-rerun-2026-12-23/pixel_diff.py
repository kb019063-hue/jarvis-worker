#!/usr/bin/env python3
"""Compare frozen holdout reference/native PNGs at 800x600, without tolerance."""

import argparse
import json
from pathlib import Path

from PIL import Image, ImageChops


TASKS = ("H1", "H2", "H3", "H4")
SIZE = (800, 600)


def stages(holdout, task):
    result = ["before", "after"]
    if holdout == "01" and task == "H3":
        result.insert(1, "open")
    if holdout == "01" and task == "H4":
        result.insert(1, "added")
    return result


def compare(reference, native):
    with Image.open(reference) as ref, Image.open(native) as lite:
        if ref.size != SIZE or lite.size != SIZE:
            raise ValueError(f"unexpected dimensions: {reference}: {ref.size}, {native}: {lite.size}")
        diff = ImageChops.difference(ref.convert("RGBA"), lite.convert("RGBA"))
        rgb = ImageChops.lighter(diff.getchannel("R"), diff.getchannel("G"))
        alpha_blue = ImageChops.lighter(diff.getchannel("A"), diff.getchannel("B"))
        mask = ImageChops.lighter(rgb, alpha_blue)
        pixels = SIZE[0] * SIZE[1]
        different = pixels - mask.histogram()[0]
        return {"different_pixels": different, "pixels": pixels, "exact": different == 0}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("holdout", choices=("01", "02"))
    parser.add_argument("run", type=Path, help="directory holding reference.json, litebird.json and PNGs")
    parser.add_argument("--output", type=Path, help="write JSON here instead of stdout")
    args = parser.parse_args()
    rows = []
    for task in TASKS:
        frames = {}
        for stage in stages(args.holdout, task):
            reference = args.run / f"{task}-ref-{stage}.png"
            native = args.run / f"{task}-lite-{stage}.png"
            if not reference.is_file() or not native.is_file():
                parser.error(f"missing frame for {task}/{stage}: {reference}, {native}")
            frames[stage] = compare(reference, native)
        rows.append({"id": task, "frames": frames})
    text = json.dumps(rows, indent=2) + "\n"
    if args.output:
        args.output.write_text(text)
    else:
        print(text, end="")


if __name__ == "__main__":
    main()
