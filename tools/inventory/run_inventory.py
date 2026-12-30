#!/usr/bin/env python3
"""The kernel-call inventory: step 1 of docs/tasks/
1368-a-page-is-parsed-and-run-with-the-users-own-rights.md.

Runs the engine over the page corpora under the syscall-counting interposer
(`tools/inventory/libcount.c`, an LD_PRELOAD, because `strace -f -c` needs
ptrace and the measure has to work unprivileged) and prints the table: which
calls come from the network, the fonts, the disk, the threads. One empty page
runs first, so the engine's start-up alone has a line of its own.

Usage:
  python3 tools/inventory/run_inventory.py                  # tests/reference/corpus
  python3 tools/inventory/run_inventory.py --pages DIR      # another corpus
  python3 tools/inventory/run_inventory.py --json PATH      # also write the aggregate
  python3 tools/inventory/run_inventory.py --self-test      # the table's arithmetic, on fixed numbers
"""

import argparse
import glob
import json
import os
import resource
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# The families the table reports: the task asks which calls come from the
# network, the fonts, the disk, the threads.
FAMILIES = [
    ("disk read", ["open", "open64", "openat", "openat64", "fopen", "fopen64",
                   "stat", "stat64", "lstat", "lstat64", "fstatat", "fstatat64",
                   "statx", "opendir", "readlink"]),
    ("disk write", ["open-w", "open64-w", "openat-w", "openat64-w", "fopen-w",
                    "fopen64-w", "unlink", "unlinkat", "mkdir", "mkdirat", "rmdir",
                    "rename", "renameat", "chmod", "fchmodat", "link", "symlink",
                    "truncate"]),
    ("network", ["socket", "socketpair", "connect", "bind", "listen", "accept",
                 "accept4", "getaddrinfo", "gethostbyname"]),
    ("threads", ["pthread_create"]),
    ("process start", ["exec-execve", "exec-execvp", "exec-posix_spawn",
                       "exec-posix_spawnp", "exec-fork", "system", "popen"]),
    ("dynamic load", ["dlopen", "dlclose"]),
    ("memory map", ["mmap-anon", "mmap-file", "mmap-exec"]),
    ("event loop", ["pipe", "pipe2", "eventfd", "epoll_create", "epoll_create1"]),
]

FAMILY_OF = {call: family for family, calls in FAMILIES for call in calls}

CLASS_ORDER = ["page", "cwd", "out", "fonts", "etc", "usr", "var", "proc",
               "sys", "dev", "tmp", "home", "relative", "other"]

WHERE_CAP = 24   # how many "where outside the page and the fonts" lines to print


def compile_shim(source: str, shim: str) -> None:
    if os.path.exists(shim) and os.path.getmtime(shim) >= os.path.getmtime(source):
        return
    os.makedirs(os.path.dirname(shim), exist_ok=True)
    subprocess.run(["cc", "-shared", "-fPIC", "-O2", "-Wall", "-o", shim, source],
                   check=True)


def run_page(binary: str, page: str, label: str, shim: str, out_dir: str,
             bmp_dir: str, timeout: int, limit_kb: int) -> dict | None:
    report = os.path.join(out_dir, f"{label}.json")
    if os.path.exists(report):
        os.unlink(report)
    env = dict(os.environ)
    env.update({
        "LD_PRELOAD": shim,
        "LITEBIRD_INVENTORY_OUT": report,
        "LITEBIRD_INVENTORY_LABEL": label,
        "LITEBIRD_INVENTORY_PAGE_DIR": os.path.dirname(os.path.abspath(page)),
        "LITEBIRD_INVENTORY_OUT_DIR": os.path.abspath(out_dir),
    })
    os.makedirs(bmp_dir, exist_ok=True)
    bmp = os.path.join(bmp_dir, f"{label}.bmp")
    if os.path.exists(bmp):
        os.unlink(bmp)
    cmd = [binary, "--render-bmp", bmp, page]

    def limit():
        resource.setrlimit(resource.RLIMIT_AS, (limit_kb * 1024, limit_kb * 1024))

    try:
        proc = subprocess.run(cmd, env=env, cwd=REPO, timeout=timeout,
                              stdout=subprocess.DEVNULL, stderr=subprocess.PIPE,
                              preexec_fn=limit)
    except subprocess.TimeoutExpired:
        print(f"  {label}: TIMEOUT after {timeout}s", file=sys.stderr)
        return None
    if proc.returncode != 0 or not os.path.exists(report):
        print(f"  {label}: exit {proc.returncode}, no report", file=sys.stderr)
        if proc.stderr:
            tail = proc.stderr.decode(errors="replace").strip().splitlines()[-3:]
            for line in tail:
                print(f"    {line}", file=sys.stderr)
        return None
    with open(report) as f:
        data = json.load(f)
    data["label"] = label
    return data


def aggregate_runs(runs: list) -> dict:
    """One aggregate of per-run reports: totals over the corpus runs (the
    start-up run, labelled startup-empty, is kept apart in `startup_empty`)."""
    corpus = [r for r in runs if r["label"] != "startup-empty"]
    aggregate = {"pages": len(corpus), "per_page": {}, "paths": {}, "details": {},
                 "startup_empty": {}, "per_page_calls": {}}
    for run in runs:
        if run["label"] == "startup-empty":
            aggregate["startup_empty"] = dict(run["calls"])
            continue
        for call, count in run["calls"].items():
            aggregate["per_page"][call] = aggregate["per_page"].get(call, 0) + count
            aggregate["per_page_calls"].setdefault(call, []).append(
                {"page": run["label"], "count": count})
        for key, count in run["paths"].items():
            aggregate["paths"][key] = aggregate["paths"].get(key, 0) + count
        for table in ("dlopen", "socket", "connect", "getaddrinfo", "exec", "where"):
            for key, count in (run.get(table) or {}).items():
                aggregate["details"].setdefault(table, {})
                aggregate["details"][table][key] = \
                    aggregate["details"][table].get(key, 0) + count
    return aggregate


def total(calls: dict, names: tuple) -> int:
    return sum(calls.get(name, 0) for name in names)


def relative(path: str) -> str:
    if path.startswith(REPO):
        return path[len(REPO):].lstrip("/") or "."
    return path


def build_markdown(aggregate: dict, corpus_label: str) -> str:
    """The table the task doc asks for, from an aggregate of aggregate_runs."""
    pages = aggregate["pages"] or 1
    lines = []
    lines.append(f"# Kernel-call inventory ({corpus_label})")
    lines.append("")
    start = aggregate["startup_empty"]
    lines.append("Start-up alone (an empty page): "
                 + (", ".join(f"{k} {v}" for k, v in sorted(start.items()))
                    if start else "nothing counted"))
    lines.append("")
    lines.append("## Families")
    lines.append("")
    lines.append("| family | calls | per page | pages with |")
    lines.append("| :--- | ---: | ---: | ---: |")
    for family, calls in FAMILIES:
        t = total(aggregate["per_page"], tuple(calls))
        pages_with = len({p["page"] for call in calls
                          for p in aggregate["per_page_calls"].get(call, [])})
        if t == 0 and pages_with == 0:
            lines.append(f"| {family} | 0 | 0 | 0 |")
        else:
            lines.append(f"| {family} | {t} | {t / pages:.1f} | {pages_with} |")
    lines.append("")

    # Path classes: where the pathname of each call lived. The page's own
    # directory is `$PAGE`; fonts have their class; `out` is the inventory's
    # own writes; the rest is what reached into the user's disk.
    classes = set()
    for key in aggregate["paths"]:
        classes.add(key.split("@", 1)[1])
    ordered = [c for c in CLASS_ORDER if c in classes] + sorted(classes - set(CLASS_ORDER))
    lines.append("## Path classes")
    lines.append("")
    lines.append("| call | " + " | ".join(ordered) + " |")
    lines.append("| :--- | " + " | ".join(["---:"] * len(ordered)) + " |")
    calls_with_paths = sorted({k.split("@", 1)[0] for k in aggregate["paths"]})
    for call in calls_with_paths:
        row = [str(aggregate["paths"].get(f"{call}@{c}", 0)) for c in ordered]
        if all(v == "0" for v in row):
            continue
        lines.append(f"| {call} | " + " | ".join(row) + " |")
    lines.append("")

    lines.append("## Details")
    lines.append("")
    for table, title in (("socket", "Sockets asked for"),
                         ("connect", "Connects"),
                         ("getaddrinfo", "Name lookups"),
                         ("dlopen", "Libraries loaded"),
                         ("exec", "Process starts"),
                         ("where", "Where outside the page, the fonts and the inventory's own output")):
        items = aggregate["details"].get(table) or {}
        if not items:
            lines.append(f"{title}: none")
            lines.append("")
            continue
        if table == "where":
            lines.append(f"{title} ({len(items)} distinct pathnames, {WHERE_CAP} shown):")
            lines.append("")
            for key in sorted(items)[:WHERE_CAP]:
                call, _, path = key.partition(": ")
                lines.append(f"- `{call}` {relative(path)}")
            if len(items) > WHERE_CAP:
                lines.append(f"- … and {len(items) - WHERE_CAP} more")
            lines.append("")
        else:
            lines.append(f"{title}: " + ", ".join(f"{k} ×{v}" for k, v in sorted(items.items())))
            lines.append("")
    return "\n".join(lines).rstrip() + "\n"


def self_test() -> int:
    runs = [
        {"label": "startup-empty", "calls": {"openat": 1}, "paths": {},
         "dlopen": {}, "socket": {}, "connect": {}, "getaddrinfo": {}, "exec": {}, "where": {}},
        {"label": "a", "calls": {"openat": 3, "openat-w": 1, "socket": 1, "fopen64": 2},
         "paths": {"openat@page": 2, "openat@fonts": 1, "openat-w@tmp": 1,
                   "fopen64@page": 1},
         "dlopen": {}, "socket": {"AF_INET SOCK_STREAM": 1}, "connect": {},
         "getaddrinfo": {}, "exec": {}, "where": {"openat: /x/y": 1}},
        {"label": "b", "calls": {"openat": 1, "stat": 2, "pthread_create": 1},
         "paths": {"openat@page": 1, "stat@fonts": 2},
         "dlopen": {}, "socket": {}, "connect": {}, "getaddrinfo": {}, "exec": {}, "where": {}},
    ]
    aggregate = aggregate_runs(runs)
    text = build_markdown(aggregate, "2 pages of `tests/reference/corpus`")
    checks = [
        "# Kernel-call inventory (2 pages of `tests/reference/corpus`)" in text,
        "Start-up alone (an empty page): openat 1" in text,
        "| disk read | 8 | 4.0 | 2 |" in text,      # openat 3+1, fopen64 2, stat 2
        "| disk write | 1 | 0.5 | 1 |" in text,     # openat-w 1
        "| network | 1 | 0.5 | 1 |" in text,
        "| threads | 1 | 0.5 | 1 |" in text,
        "| memory map | 0 | 0 | 0 |" in text,
        # The openat path-class row: the fake has only page, fonts and tmp
        # classes, so the columns are (page, fonts, tmp).
        "| openat | 3 | 1 | 0 |" in text,
        "- `openat` /x/y" in text,
        "Sockets asked for: AF_INET SOCK_STREAM ×1" in text,
    ]
    ok = all(checks)
    if not ok:
        for line in text.splitlines():
            if line.startswith(("| disk", "| network", "| threads", "| memory", "| openat")):
                print(line, file=sys.stderr)
        print("self-test: a check failed", file=sys.stderr)
    else:
        print("self-test: ok")
    return 0 if ok else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--binary", default=os.path.join(REPO, "build", "litebird"))
    ap.add_argument("--pages", default=os.path.join(REPO, "tests", "reference", "corpus"))
    ap.add_argument("--out-dir", default=os.path.join(REPO, "build", "inventory"))
    ap.add_argument("--timeout", type=int, default=30, help="seconds per page")
    ap.add_argument("--limit-kb", type=int, default=1500000,
                    help="address-space limit per run, like tools/watch/try.sh")
    ap.add_argument("--json", help="write the aggregate JSON here too")
    ap.add_argument("--self-test", action="store_true",
                    help="the table's arithmetic, on fixed numbers")
    args = ap.parse_args()

    if args.self_test:
        return self_test()

    source = os.path.join(REPO, "tools", "inventory", "libcount.c")
    shim = os.path.join(args.out_dir, "libcount.so")
    if not os.path.exists(args.binary):
        print(f"no engine binary at {args.binary} (make -j2 all)", file=sys.stderr)
        return 9
    compile_shim(source, shim)

    pages = sorted(glob.glob(os.path.join(args.pages, "*.html")))
    if not pages:
        print(f"no pages under {args.pages}", file=sys.stderr)
        return 9
    print(f"corpus {args.pages}: {len(pages)} pages; "
          f"binary {args.binary}; shim {shim}", file=sys.stderr)

    # The empty page: what start-up alone costs.
    empty_html = os.path.join(args.out_dir, "empty.html")
    os.makedirs(args.out_dir, exist_ok=True)
    with open(empty_html, "w") as f:
        f.write("<!doctype html><html><body><p></p></body></html>\n")

    runs = []
    empty = run_page(args.binary, empty_html, "startup-empty", shim, args.out_dir,
                     os.path.join(args.out_dir, "bmp"), args.timeout, args.limit_kb)
    if empty:
        runs.append(empty)
    for page in pages:
        label = os.path.basename(page)[: -len(".html")]
        data = run_page(args.binary, page, label, shim, args.out_dir,
                        os.path.join(args.out_dir, "bmp"), args.timeout, args.limit_kb)
        if data:
            runs.append(data)

    if not runs:
        print("no run produced a report", file=sys.stderr)
        return 1

    aggregate = aggregate_runs(runs)
    text = build_markdown(aggregate, f"{len(pages)} pages of `{args.pages}`")
    print(text)
    if args.json:
        with open(args.json, "w") as f:
            json.dump(aggregate, f, indent=1)
    return 0


if __name__ == "__main__":
    sys.exit(main())
