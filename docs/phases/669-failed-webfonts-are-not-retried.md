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
Pending: full plain/conformance/differential/render; real-CLI HTTP count
oracle; isolated fuzz; controlled base / identical-base-copy / current wall
time, peak RSS and exact pixels.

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
