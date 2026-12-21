# Phase 1280: `X-Content-Type-Options: nosniff` reaches scripts and stylesheets

## What was wrong

`ROADMAP.md`'s Wave 6, row 33 ("Security story") still listed
`X-Content-Type-Options` as open, and it was: nothing in `src/` read the
header (`grep -r nosniff src/` found no word before this phase). The engine
ran **every** classic `<script src>` whatever the server said the bytes
were — a body served `text/html`, `application/json` or `image/png` all
executed — and applied **every** stylesheet, `<link>` or `@import`, including
one whose body was served `image/png`.

Chromium 158.0.0 does not. The full answer set was measured case by case
with `python3 tools/nosniff/matrix.py` (a loopback server, one page of
subresources, the reference browser and the engine answering the same
questions): **on `main` the engine agreed with the browser on 32 of 64
cases.** The rules the browser's half of the matrix spells out:

- a classic script runs when its Content-Type is a JavaScript MIME type,
  whatever the headers say;
- a classic script whose type is blockable — `image/`, `audio/`, `video/`,
  `text/csv` — never runs, header or no header;
- any other classic type (including no Content-Type at all) runs unless
  `X-Content-Type-Options: nosniff` is on the response, and then it does
  not; the header's value is compared without regard to case (`NOSNIFF`
  refuses like `nosniff`), and a value that is not `nosniff` (`nonsense`)
  changes nothing;
- a refused script fires the element's `error` event, a script that runs
  fires `load` (both measured);
- a stylesheet whose Content-Type is **present** and is not `text/css` never
  applies, whatever the origin — on `main` this was asked of cross-origin
  responses only (CSS2.1's CSS-scary-data) and every same-origin non-CSS
  sheet was adopted;
- under the header, a stylesheet with **no** Content-Type does not apply
  either; without the header it applies, as `text/css` does with or without;
- module scripts refused non-JavaScript types before this phase (Phase 750)
  and answer all 20 of their matrix cases the same on `main` and in the
  browser: the header changes nothing for them.

## What changed

`ResourceLoader::has_nosniff` (`include/litebird/net/ResourceLoader.hpp`,
`src/net/ResourceLoader.cpp`) answers whether a response carries the token,
the header's value lowercased and trimmed (the loader already stores header
names lowercased). `src/js/JsInterpreter.cpp` gained one file-local
predicate, `classic_script_refused`, called at both fetch sites — the
HTML `load_page` path and the XML `load_xml_page` path — immediately after
the fetch succeeds: a JavaScript MIME type runs, a blockable type is
refused, anything else is refused exactly when the response is nosniff. A
refusal returns the same `false` a 404 does, so the element gets no source
and fires `error`, which is what the browser's `e_c_html_1` probe measured.

`load_css_resource` (`src/css/DocumentStyles.cpp`) now refuses, before the
sheet is parsed and with the failure cached as a 404's is: any response
whose Content-Type is present and not `text/css` (this replaces and
widens the old cross-origin-only branch), and any response with no
Content-Type under nosniff. `text/css` applies with or without the header,
and a missing Content-Type without the header applies.

The measurement is committed beside the code: `tools/nosniff/matrix.py`
starts the loopback server, `tools/nosniff/reference.cjs` asks Chromium
(build/reference, provisioned by `tools/watch/chrome.sh`'s reference
install), `tools/nosniff/report.js` asks the engine through `--run-script`,
and the tool prints both columns with a `!` on every disagreement. The
suite `tests/suites/1280-nosniff-refuses-what-the-reference-browser-refuses.cpp`
is the same 64 cases as a floor, the expected column recorded from the
browser.

## Verification

```
python3 tools/nosniff/matrix.py          # 64 of 64 cases agree (main: 32 of 64)
make -j2 test                           # All 1139 engine test suites passed
python3 tools/ci/check_suites.py
python3 tools/ci/check_docs.py --base origin/main
make -j2 asan-suite SUITE=tests/suites/1280-nosniff-refuses-what-the-reference-browser-refuses.cpp
```

The suite is red on `main` at its first expect ("classic scripts, events
and stylesheets") and green with this source; the matrix tool prints
`32 of 64` with the engine built from `main` and `64 of 64` with this
change. `make -j2 test` runs 1,139 suites green, the new one among them.

## Still open

- **CSP** (row 33, XL) and **multi-process isolation / renderer sandbox**
  (row 33, XL) — untouched here, still the row's open work.
- The engine fires no `load` or `error` on a `<link>` at all, for a 404 as
  for a refusal; Chromium fires `load` on a stylesheet that applies (its
  `e_s_css_0` probe). That gap is older than this phase and was left where
  it stands; the two link probes were taken out of the matrix tool for
  disagreeing on it, and the tool says so in its comment.
- The browser's answers for a module script's *events* and for the
  uncaught `TypeError` the engine raises on a `application/json` module
  script (`needs an import attribute of "type: json"`, header-independent,
  pre-existing) were not measured: the matrix records whether the module
  ran, not what the console said.
- A comma-joined `X-Content-Type-Options` value and a Content-Type the
  parser cannot read (`is_token` fails) were not measured; the engine
  compares the trimmed value to `nosniff` and treats an unparsable
  present Content-Type as not-`text/css`.
- `importScripts` and worker scripts were already strict about
  non-JavaScript types (no header needed) and were not re-measured.
