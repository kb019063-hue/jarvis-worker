# Finding 1280: the engine ran every script and applied every stylesheet

## What was wrong

Nothing in the engine had ever heard of `X-Content-Type-Options`. A classic
`<script src>` was fetched and executed whatever `Content-Type` came back:
`text/html`, `text/plain`, `application/json`, `image/png`, `audio/mpeg` —
all ran, because the only thing between the fetch and `eval_ast` was the
fetch's own success. A stylesheet was parsed and adopted on the same
condition, plus one narrowing from CSS2.1: a **cross-origin** sheet with a
present non-`text/css` type was refused, so the same-origin case — where
the CSS-scary-data rule does not apply — happily adopted an error page or
an image body as CSS.

Chromium 158 refuses all of it, and refused it before this phase's
question was asked: `python3 tools/nosniff/matrix.py` printed **32 of 64**
agreeing cases with the engine built from `main`. The 32 disagreements
were one story in four parts:

1. every classic script under `X-Content-Type-Options: nosniff` with a
   non-JavaScript type still ran (the header existed nowhere in `src/`),
   including under the value `NOSNIFF`, which the browser treats the same;
2. the blockable types — `image/`, `audio/`, `video/`, `text/csv` — ran
   with no header at all, where the browser never runs them;
3. every same-origin non-CSS stylesheet applied, with or without the
   header (the cross-origin branch refused only those, and only when the
   type parsed);
4. a stylesheet with no Content-Type under nosniff applied, where the
   browser refuses it.

Module scripts were not among the disagreements: all 20 module cases
already matched the browser on `main` (Phase 750's JavaScript-MIME gate
holds regardless of the header), which is why this phase's suite keeps
them as a floor rather than as a change.

## What changed

Phase 1280 reads the header at the two places a response becomes a script
or a stylesheet. `ResourceLoader::has_nosniff` answers whether the
response's `x-content-type-options` is the token `nosniff`, its case
without regard. `classic_script_refused` in `src/js/JsInterpreter.cpp` —
called from both `load_page` and `load_xml_page`, right after the fetch
succeeds — lets a JavaScript MIME type through, refuses a blockable type
whether or not the header is present, and otherwise refuses exactly when
the response is nosniff; the refusal is the fetch's own `false`, so the
element fires `error` and no source runs, which is the browser's
`e_c_html_1` answer. `load_css_resource` in `src/css/DocumentStyles.cpp`
refuses a present non-`text/css` type whatever the origin (the old
cross-origin branch, widened) and, under the header, a missing
Content-Type; both refusals cache the failure the way a 404's does.
`text/css` and headerless missing-Content-Type sheets go on applying.

## Verification

`python3 tools/nosniff/matrix.py` — the committed tool that serves the
matrix, asks Chromium 158 (`build/reference`) and the engine, and prints
both columns — answers **64 of 64 cases agree**, from **32 of 64** with
the engine built from `main`. The suite
`tests/suites/1280-nosniff-refuses-what-the-reference-browser-refuses.cpp`
holds those 64 recorded browser answers as a floor: red on `main` at its
first expect, green with this source, and part of `make -j2 test`'s
**1,139 suites passed**. `python3 tools/ci/check_suites.py` and
`python3 tools/ci/check_docs.py --base origin/main` are run on the branch;
the suite is also run under the sanitizer with
`make -j2 asan-suite SUITE=tests/suites/1280-nosniff-refuses-what-the-reference-browser-refuses.cpp`.

## Still open

- **CSP** and **multi-process isolation / renderer sandbox** remain
  row 33's open work (XL); this phase took only the header.
- Link `load`/`error` events do not exist in the engine — a 404
  stylesheet fires nothing either — while Chromium fires `load` on a
  sheet that applies. Pre-existing; the matrix tool's two link probes
  were dropped for disagreeing on it, with a comment saying why.
- The engine raises an uncaught `TypeError` (`needs an import attribute
  of "type: json"`) for an `application/json` module script where the
  flag answer agrees with the browser but the console's behavior was not
  measured.
- Unmeasured edges: a comma-joined header value, a Content-Type the MIME
  parser rejects, and a blockable type's events. `importScripts` and
  worker script fetches were already strict and were not re-measured.
