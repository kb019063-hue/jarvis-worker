# Phase 1461 — atomic inline placement across soft-wrapped bidi lines

## Finding

[`docs/findings/1461-soft-wraps-closed-css-isolates.md`](../findings/1461-soft-wraps-closed-css-isolates.md)

## What changed

Phase 1446 resolved a paragraph across soft-wrapped lines, but collected each
physical line with fresh CSS isolate/override controls. At a soft wrap that
closed an isolate which was still open in the logical inline stream, and the
next line opened it again. An atomic inline's U+FFFC could therefore receive a
different embedding level from the text following it.

For multi-line segments with bidi or atomic-inline context, Phase 1461 collects
the forced-break segment as one continuous inline stream before resolving UAX
#9. The collection retains the source fragment and character mapping for every
character. Each physical line then uses the corresponding range of that
paragraph, including its own L1 trailing-whitespace handling, and the existing
run splitter places the atomic inline. A soft wrap does not close a CSS isolate;
`<br>` and preserved newlines still end the segment and close its controls.
Single-line segments and ordinary LTR segments that cannot need bidi
reordering retain the previous path, avoiding a second copy of every fragment.
If a source mapping cannot be validated, the previous per-line collection is
retained as a fallback.

The regression suite uses fixed-size inline-block markers and element
rectangles. It checks both sides of the distinction: an isolated marker at a
soft wrap stays at the RTL paragraph edge, while the same marker before an
explicit `<br>` is placed on the other side.

## Verification

- `make -j2 test`: **1,268/1,268 engine suites** and **114/114 cross-origin
  checks** passed.
- `python3 tools/ci/one_suite.py build/test_suite tests/suites/1461-atomic-inline-soft-wrap.cpp tests/suites/1446-wrapped-bidi-paragraph-context.cpp`:
  both suites passed.
- `make bench-styles`: **3 cases, 0 failures**; peak RSS was **424.8,
  430.4, and 386.0 MiB** for `word_100k`, `link_100k`, and `span_bg_100k`.
- `make reference-diff`: **36 pages / 321 boxes, 0 disagreements** against
  Chromium 158.0.8127.0.
- A diagnostic atomic-marker matrix of **128 pages / 240 boxes** covered both
  directions, nested isolates/overrides, soft wraps, and `<br>` boundaries.
  The patched engine had four differences, all text-only literal U+FFFC
  line-breaking cases; the baseline had those four plus ten atomic-marker
  differences. Every atomic-marker case agreed after the patch.
- A second diagnostic matrix of **258 pages / 516 boxes** covered nested
  isolates, embed/override/isolate-override/plaintext variants, multiple soft
  wraps, and forced breaks: **258 pages agreed, 0 boxes disagreed**. The
  baseline had ten atomic-marker differences in this matrix.
- `git diff --check`, `python3 tools/ci/check_suites.py --base 77a4027`,
  and `python3 tools/ci/check_docs.py --base 77a4027` passed.

The diagnostic corpora and Chromium measurements are temporary `/tmp`
artifacts, not repository fixtures. No sanitizer or deep run is claimed.

## Still open

The exact historical `/tmp/atomic-wrap` probes named by the 1446 task are no
longer present, so this phase does not claim to have rerun those two files.
Recreated `ascii-pre` and `text-fffc-no-space` fixtures agree. General
`white-space: pre-wrap` preserved-space wrapping, general RTL overflow
alignment, text-only literal U+FFFC line breaking, and the separate
`ltr-bdo`/`rtl-iso` issues remain outside this scoped fix.
