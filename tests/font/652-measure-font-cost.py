#!/usr/bin/env python3
"""Measure whole-process font/layout/render cost with an identical-base control.

python3 tests/font/652-measure-font-cost.py --before build/litebird-before-652 \
    --after build/litebird

Run alone, without builds/fuzzers. Reports median wall time and peak RSS of
three interleaved binaries; the control is an exact copy of --before. TTF
and no-webfont pages must retain exact pixels. A new WOFF decode is measured
beside the same SFNT in the new binary, not called a regression against the
old binary silently skipping the requested font. Includes process startup.
"""
import argparse
import os
from pathlib import Path
import shutil
import signal
import statistics
import subprocess
import sys

import importlib.util
spec = importlib.util.spec_from_file_location("woff652render", Path(__file__).with_name("652-check-woff-render.py"))
render = importlib.util.module_from_spec(spec)
spec.loader.exec_module(render)


def measure_process(helper, command, log):
    # A native helper forks after exec, avoiding inherited Python PNG-buffer
    # RSS in the measured child. GNU time is not installed in the sandbox.
    report = log.with_suffix(".rss")
    with log.open("wb") as output:
        with subprocess.Popen([str(helper), str(report), *command], stdout=output,
                              stderr=subprocess.STDOUT, start_new_session=True) as process:
            try:
                process.wait(timeout=60)
            except BaseException:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()
                raise
    if process.returncode:
        raise RuntimeError(log.read_text(errors="replace"))
    wall, rss = report.read_text().split()
    return float(wall), int(rss)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--before", required=True)
    parser.add_argument("--after", default="build/litebird")
    parser.add_argument("--reps", type=int, default=11)
    args = parser.parse_args()
    directory = render.ROOT / "build/652-cost"
    directory.mkdir(parents=True, exist_ok=True)
    helper = directory / "measure-process"
    subprocess.run(["cc", "-O2", "-Wall", "-Wextra", str(Path(__file__).with_name("652-measure-process.c")), "-o", str(helper)], check=True)
    before = Path(args.before).resolve()
    control = directory / "base-copy"
    shutil.copy2(before, control)
    binaries = {"base": str(before), "base-copy": str(control), "now": str(Path(args.after).resolve())}
    source = render.ROOT / "tests/font"
    pages = {
        "system": "<!doctype html><style>body{margin:0}div{font-size:20px}</style>" + "<div>Font layout and raster control 0123456789</div>" * 200,
        "sfnt": render.page((source / "652-ahem-decoded.ttf").read_bytes(), "truetype").replace("<div>XXXX</div>", "<div>XXXX</div>" * 200),
        "woff": render.page((source / "652-ahem.woff").read_bytes(), "woff").replace("<div>XXXX</div>", "<div>XXXX</div>" * 200),
    }
    print(f"repetitions={args.reps}; median process wall ms / peak RSS KiB; order rotates; run alone")
    for name, text in pages.items():
        html = directory / (name + ".html")
        html.write_text(text)
        labels = ["now"] if name == "woff" else list(binaries)
        measures = {label: [] for label in labels}
        images = {}
        for iteration in range(args.reps + 1):
            order = labels[iteration % len(labels):] + labels[:iteration % len(labels)]
            for label in order:
                output = directory / (name + "-" + label + ".png")
                measurement = measure_process(helper, [binaries[label], "--render-png", str(output), str(html)], directory / "process.log")
                if iteration:  # one warmup per binary and workload
                    measures[label].append(measurement)
                images[label] = render.read_png(output).pixels
        if name != "woff" and len(set(images.values())) != 1:
            raise AssertionError(f"unchanged-page pixels differ: {name}")
        for label, values in measures.items():
            print(f"{name:8} {label:9} wall_ms={statistics.median(v[0] for v in values):.3f} peak_rss_KiB={statistics.median(v[1] for v in values):.0f}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
