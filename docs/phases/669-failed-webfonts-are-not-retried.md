# Phase 669: failed webfonts are not retried for every glyph

## Defect and scope

The next slice of ROADMAP Tier 1 fonts / Wave 1, from the existing
[general fallback task](../tasks/656-general-family-list-fallback.md), is
failed-source loading lifecycle. `load_family_entry` cached only successes.
A failed face's entire source list was fetched and parsed on every later
lookup. With eight loaded faces, even an unsuccessful load cleared the
positive cache first. This patch does not claim cluster fallback or a
complete CSS Font Loading API.

## Contract and implementation

A webfont entry has a terminal `load_failed` marker, initially false. A
lookup checks it before source callbacks and before considering eviction.
Only after **all** sources return empty or fail font parsing is it set.
A valid font with a cmap hole is not a failed font. Source order, laziness,
style-before-coverage, reverse composite-member order and named-family
fallback are unchanged.

The marker is a mutable boolean in the existing face registration, not an
unbounded auxiliary map and not a URL/family-wide negative cache. It has
exactly that entry's lifetime. Fresh registrations can succeed even under
the same family, weight, range and URL. `clear_webfonts` destroys failed
entries along with other page declarations. Existing successful faces may
still be reloaded after eviction; their fetch lifecycle is unchanged.

Positive-cache cap eviction now happens only after a candidate font has
parsed successfully. The same eight-entry batch policy and shared face
owners remain. This preserves cached faces when the new load fails. It
also briefly holds the newly parsed face beside the eight existing ones;
it does not promise a strict eight-face peak during a successful load.
Installed-file failures are not negatively cached: they are outside this
webfont loading state, and files may appear/change without re-registration.

## Independent contract and fixtures

CSSWG source commit: **0cbf43ab372183e270a8e84517c3f36e91301fa6** (saved
in ignored `build/669-csswg-commit.txt`). CSS Fonts 4 `#src-desc` requires ordered sources
and the first usable parse; `#font-fetching-requirements` requires visible
fallback on a failed download. CSS Font Loading 3 `FontFace.load()` returns
without restarting when status is anything other than `unloaded`, and
sets `error` when loading fails. This is evidence for treating failure as
state, **not** a claim that Litebird exposes that API or runs asynchronous
loading. The independent observable oracle here is the source-callback
trace derived from that contract.

Reuses the committed independently generated/read-back fontTools 4.69.1
Phase 661 fixtures and manifest: disjoint X/Y cmaps, 20/40/60px advances,
Hebrew/supplementary coverage, and known 20px square outlines. No production
parser output generates the expected advance or call order.

## Validation

At implementation **cdf929a**, the focused standalone suite passes **213
checks**. On saved base **59916d1**, the same suite fails at **check 9**:
a second character has repeated the failed entry's source callbacks instead
of retaining the trace `[1,2,3]`.

The first full plain run exposed a historical assertion in suite 656: after
one invalid font's first supplementary lookup, it **expected a second
fetch** for the other range endpoint (`supplementary == 2`). That asserted
the retry behavior being removed, rather than glyph/range correctness.
Phase 669 changes those two expected counts to **1**, with an inline reason.
The own suite additionally checks **both outside boundaries before the
first failure**, each endpoint as the first eligible lookup of an
independent registration, and no retry on the other endpoint. Those
pre-failure guards ensure terminal state cannot hide broken range matching.
No corpus/floor or expected glyph/layout result changes.
The canonical post-push own-suite ASan/UBSan target also passes all **213
checks**, with no sanitizer report (engine `cdf929a`, harness `0514fed`).
Logs: ignored `build/669-suite-red.log`, `669-suite.log` and
`669-asan-suite.log`.
At test revision **8c0ce87**, the focused plain suite and canonical
post-push own-suite ASan/UBSan repeat both pass **221 checks**, including
those fresh supplementary-boundary guards, with no sanitizer report.
Engine code is unchanged since `cdf929a`. Final logs:
`build/669-suite-final.log`, `build/669-asan-suite-final.log`.

| Local gate | Result |
| --- | --- |
| `make -j1 test` | **697/697** engine suites + **114/114** cross-origin checks |
| `make conformance` | **1,973/1,973** |
| `make js-conformance` | **1,153/1,158**, unchanged; 0 crashes/timeouts |
| `make dom-conformance` | **678/678** |
| `make url-conformance` | **1,188/1,188** |
| `make xml-conformance` | **1,718/1,718**; 261 canonical forms |
| `make wpt` | **9,570/9,824**, 254 listed failures, **0 unlisted** |
| `make diff-trees` | **6,000/6,000** equal corrected parse5 across four modes |
| `make diff-xml` | 4,000 documents, **0 disagreement** where independent oracles agree; **3,000/3,000** round trips |
| `render_check.py --binary build/litebird` | **73/75**, known AVIF and RTL inline-atomic failures, all accounted for |
| `diff_render.py --before build/litebird-before-669 --after build/litebird` | **75 pages, 0 differences**, tolerance 0 |
| `661-check-list-render.py --binary build/litebird` | **12/12** independent known ink/area cases |
| `669-check-failed-font-loading.py --binary build/litebird` | **3/3**, vs saved base **2/3** |

The real-CLI loading oracle serves HTTP with `Cache-Control: no-store` so
HTTP caching cannot conceal font-renderer retries. On `XYX` with a failed
404+invalid pair then a valid named fallback, base requests **each failing
source 11 times**, current **once**. The good font is loaded once in both.
All three cases require the known ink extent and 1,200 black pixels. A
fresh process/document can load a newly valid resource under the same URLs;
ordered 404/invalid/success stops before an unused fourth source. It is a
source/state+independent-pixel oracle, not an external-browser screenshot.

Logs: ignored `build/669-gate-*.log`, `669-gates-status.log`,
`669-render-*.log`, `669-list-render.log`, `669-loading-{red,green}.log`.
`make -j1 fuzz` completed **alone**, with **zero findings/crashes**
(`build/669-fuzz.log`): 400 parser mutations; 400 pipeline runs; 1,927 XML
round-trip inputs plus 600 XML mutations; 2,400 media cases; 5,009 color
inputs; Brotli 53 valid / 49 bomb-cap / 6 invalid / 2,000 mutations. The
parser/pipeline/XML checks use the sanitizer CLI; stock media/color/Brotli
helpers use the normal build. Bounded fuzzing is not proof of input safety.

## Controlled cost

Measured **alone** on engine **cdf929a**, suite/docs revision **4748236**,
saved base **59916d1**. The committed harness (`0514fed`, unchanged since)
uses the native Phase 652 monotonic-clock / `wait4` helper, one warmup then
**11 rotating repetitions** of base, an identical copy of base, and current.
Each workload lays out 200 twelve-character text blocks and includes process
startup, font loading, layout, rasterization and PNG output. Data URLs avoid
network-latency noise. All four workloads require **exact full RGBA parity**
across all three binaries. Log: ignored `build/669-cost.log`.

| Workload | Base ms / peak RSS KiB | Identical base copy | Current |
| --- | ---: | ---: | ---: |
| Successful font control | 40.683 / 25,988 | 40.335 / 25,992 | 42.149 / 25,860 |
| Failed rule declared but unused | 41.362 / 26,008 | 42.429 / 26,004 | 41.301 / 25,948 |
| All three sources fail, next named family works | 523.683 / 25,944 | 521.032 / 25,988 | 42.452 / 25,824 |
| First source fails, second works | 41.434 / 26,000 | 40.258 / 26,032 | 41.492 / 26,004 |

The failure-heavy identical-output workload improves **523.683 → 42.452ms**
(**−91.9%, 12.34×**); the copy control is −0.5%. Each failed source contains
1,024 rejected bytes; avoiding repeated URL decoding/copying/parsing, not
faster glyph drawing, is the intended gain. This is not a prediction of
network performance and not a general rendering speed claim.
The three unchanged/short-circuit controls are **+3.6%, −0.1%, +0.1%** vs
base, with identical-base controls **−0.9%, +2.6%, −2.8%**. Those small
whole-process differences do not establish a general speedup or slowdown.
No meaningful RSS improvement is claimed from these small pages.

Binary **16,359,768 → 16,359,792 bytes**, **+24 bytes**. The failure boolean
is stored in each existing face entry, with no growing negative-cache map.
Deferring positive eviction until successful parse temporarily keeps the
candidate beside the eight old faces; this is an acknowledged peak-memory
tradeoff, not a stricter resident-font bound. No production code changed
after the measured implementation.

```sh
make -j2 suite SUITE=tests/suites/669-failed-webfonts-are-not-retried.cpp
make -j2 asan-suite SUITE=tests/suites/669-failed-webfonts-are-not-retried.cpp
python3 tests/font/661-check-list-render.py --binary build/litebird
python3 tests/font/669-check-failed-font-loading.py --binary build/litebird
python3 tests/font/669-measure-failed-font-cost.py --before build/litebird-before-669
```

The standalone suite snapshots/restores the font singleton. It checks
ordered empty/invalid/null sources; terminal failure across metrics,
shaping and glyph rasterization; recovery only with fresh registration;
composite/range/style isolation; eight live faces plus a failed ninth;
failure surviving genuine positive eviction; pinned glyph lifetime; and
repeated clear/fail/re-register/succeed cycles. Timing has no test threshold.
Full local `make asan`, `make asan-unit` and `make deep` are prohibited;
full sanitizer/deep remains CI's before landing.

## Still open

Grapheme/variation and broader shaping-run fallback; asynchronous loading,
FontFaceSet and explicit retry/invalidation; repeated successful fetches
after eviction; installed-file negative caching; bounded family and
list-resolution storage and wider lifecycle. The synchronous singleton and
positive batch-eviction policy remain. Throwing/reentrant arbitrary C++
fetch callbacks are not turned into a new supported loading protocol.
