# November browsing holdouts — December 23, 2026 rerun

I reran **both** November four-task holdouts because both had a recorded 1/4
Litebird baseline. They are separate sets; do not pool their denominators.
The frozen manifests, steps, observers and native drivers were not changed.
No engine change was made for this measurement.

## Result

| Holdout | November Litebird | December 23 Litebird | Fresh Chromium |
| --- | ---: | ---: | ---: |
| [01: Rust, W3C tabs, MDN dialog, TodoMVC](../holdout-01/README.md) | 1/4 | **3/4** | **4/4** |
| [02: popover, worker, insertion, URL navigation](../holdout-02/README.md) | 1/4 | **2/4** | **4/4** |

The November holdout-01 baseline here is its November 23 rerun on `a76e893`,
not the original first-exposure 0/4. Holdout-02's baseline is its November 23
result on `5df54f88`. The current engine tree was `main` at
`2fcd5e95f99ed8ee7c931b09f3658ffc4a49a3e3`; the draft-claim commit above it
was empty. The reference was freshly run for both sets using
`HeadlessChrome/131.0.6778.0` (`@sparticuz/chromium@131.0.1`). All eight
reference tasks passed; none recorded missing assets or page errors. All eight
native processes exited 0 without a timeout; the three failures below are
frozen gate failures, not crashes.

## Holdout 01

| Task | November | Now | After-frame pixels different / 480,000 |
| --- | --- | --- | ---: |
| H1 · Rust Book: Next chapter | Blocked | **Pass** — reached `/ch01-01-installation.html`; Installation visible | 110,980 |
| H2 · W3C APG: ArrowRight switches tabs | Geometry gate failed | **Pass** — tab 2 focused/selected, old panel hidden, biography visible | 101,424 |
| H3 · MDN: open and cancel modal | Pass | **Pass** — closed/hidden, return value and restored focus all correct | 638 |
| H4 · TodoMVC: add and complete | Failed | **Fail** — item added and visible, then the checkbox center hit `label` instead of the checkbox | 153,438 |

H3's intermediate open frame differs on **6,199** pixels; H4's intermediate
added frame differs on **153,910**. H4's driver deliberately refuses to
redirect a hit on `label` to `.todo-list .toggle`. The frozen trace stops at
that click; it does not assert completion after an invalid target. See the
[H4 trace](holdout-01/H4.log).

Evidence: [Chromium](holdout-01/reference.json),
[Litebird](holdout-01/litebird.json), [pixel review](holdout-01/review.json),
[H1 log](holdout-01/H1.log), [H2 log](holdout-01/H2.log),
[H3 log](holdout-01/H3.log).

## Holdout 02

| Task | November | Now | After-frame pixels different / 480,000 |
| --- | --- | --- | ---: |
| H1 · Declarative popover | Failed | **Fail** — visible before Show and still visible after Hide | 3,620 |
| H2 · Worker multiply | Failed | **Fail** — `Result: 0`, expected `Result: 42` | 29,431 |
| H3 · `insertAdjacentElement` | Pass | **Pass** — first box selected; count goes from four to five | 11,349 |
| H4 · URL parameter navigation | Blocked | **Pass** — query navigation, sorted rows and percent-decoded `rice pudding` | 59,202 |

H1's “shown with text” check passes because the content was already visible;
its initial-hidden and hidden-again checks fail. H2's separate, read-only
[diagnostic](holdout-02/worker-diagnostic.log) shows `typeof Worker` is
`function`; Tab now moves focus from `number1` to `number2` and then to an
empty ID. The values were `06` and `07`, as in Chromium, but the output stayed
`Result: 0`. The frozen test does not distinguish `change` delivery from the
worker/message path; it proves only that the result never updated. The original
November “Tab never moves focus” symptom is no longer what the diagnostic saw.

Evidence: [Chromium](holdout-02/reference.json),
[Litebird](holdout-02/litebird.json), [pixel review](holdout-02/review.json),
[H1 log](holdout-02/H1.log), [H2 log](holdout-02/H2.log),
[H3 log](holdout-02/H3.log), [H4 log](holdout-02/H4.log).

## Visual scope and reproducibility

All **eight** post-action pairs were reviewed and were **not pixel-identical**.
The counts compare every RGBA channel at 800×600 with zero tolerance. They are
not a visual-parity score: some failures end on different states (TodoMVC,
popover and worker), so their pixel differences are not pure rendering drift.
Full-resolution PNGs were reviewed locally but are not committed; the commands
below regenerate them. The small JSON and logs above are committed. Empty
`READ` values in those logs are written as `<empty>` to avoid trailing
whitespace; the JSON preserves the original empty strings.

The native driver is byte-identical between the two holdouts and was linked
once against the same production engine objects. SHA-256:

- `build/litebird`: `663a9d7e1f33ca97be655890756537e65ee31d663a4641f9c7255ce0b5318fd5`
- native driver: `b900430b98d4a206603ff39d6c057c8c2d729be5ffa400c9c71a4704e5f6f88a`

Additional checks: `make -j2 test` passed **1,202 engine suites** and
**114 cross-origin checks**; `check_docs.py --base origin/main` and
`check_suites.py` passed. The pixel script reproduced both committed reviews
byte-for-byte.

From repository root, in a fresh scratch directory:

```sh
R=$(mktemp -d)
npm install --prefix "$R/node" @sparticuz/chromium@131.0.1 puppeteer-core@23.11.1
mkdir -p "$R/runtime"
node -e "require('fs').createReadStream(process.argv[1]).pipe(require('zlib').createBrotliDecompress()).pipe(process.stdout)" \
  "$R/node/node_modules/@sparticuz/chromium/bin/al2023.tar.br" | tar x -C "$R/runtime"
export NODE_PATH="$R/node/node_modules"
export LD_LIBRARY_PATH="$R/runtime/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
make -j2 build/litebird
g++ -std=c++20 -Iinclude tools/real_pages/holdout-01/drive.cpp \
  $(find build -mindepth 2 -name '*.o') -o "$R/driver"
for n in 01 02; do
  python3 tools/real_pages/holdout-$n/capture.py "$R/sites-$n"
  node tools/real_pages/holdout-$n/oracle.cjs "$R/sites-$n" "$R/results-$n"
  python3 tools/real_pages/holdout-$n/run.py "$R/sites-$n" "$R/results-$n" "$R/driver"
done
# Optional pixel comparison; Pillow is needed only here.
python3 -m pip install Pillow
for n in 01 02; do
  python3 tools/real_pages/holdout-rerun-2026-12-23/pixel_diff.py "$n" "$R/results-$n" \
    --output "$R/results-$n/review.json"
done
```

The capture scripts download only the pinned public snapshots. The native
driver denies new sockets; Chromium replays the saved origin. No live site or
third-party analytics is needed for the measurement.
