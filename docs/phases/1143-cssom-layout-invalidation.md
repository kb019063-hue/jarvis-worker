# Phase 1143: CSSOM stylesheet changes reach layout

The script-facing CSSOM and layout had separate stylesheet models. Mutating a
rule changed computed non-geometry values, but did not invalidate layout or
supply its updated rules to `DocumentStyles`. Width and `offsetWidth` could
stay at the old values even on the first geometry read.

An element-owned CSSOM sheet now supplies its rules to its owner document and
invalidates layout on writes. The text is serialized lazily at the next layout,
so a batch of CSSOM writes does not repeatedly serialize the whole sheet.
`DocumentStyles` uses it in the sheet's existing position and origin, without
changing `<style>`'s DOM text.
The sheet's disabled and media state are applied too. A source or child-list
change, including an edit then restoration of the old text, or a disconnection,
invalidates that snapshot; a retained old sheet cannot edit the replacement.
An unchanged `style.textContent` assignment keeps the sheet, while setting a
text child's `data` creates a new sheet, matching Chromium 158. The old unit
assertion that reconnection keeps the same sheet was corrected to the browser.

Adopted sheet records include the sheet-level media and disabled state.
Each document records the adopted generations at layout and checks them before
reusing that layout: a constructed sheet's later edit is visible without
requiring a DOM change. A borrowed rule declaration setter finds the sheet's
owning realm, including for an iframe's sheet.

## Verification

With `origin/main` at `97d3ec46`, `make -j2 all && make -j2 test` passed
1,044 suites and 114 cross-origin checks. A prior concurrent build made a
10-second performance assertion fail; a non-concurrent rerun passed.

The eight independent Chromium 158 pages below use the base binary in
`/tmp/watch/pm/litebird` and the candidate in `build/litebird`:

```
WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/dom/1143-cssom-layout
# replace layout with neighbours, import, frame, source, same-text, adopted, lifetime
```

| page | readings | base wrong | candidate wrong | mended | lost |
| --- | ---: | ---: | ---: | ---: | ---: |
| layout | 94 | 22 | 0 | 22 | 0 |
| neighbours | 50 | 22 | 0 | 22 | 0 |
| import | 8 | 4 | 0 | 4 | 0 |
| frame | 10 | 5 | 0 | 5 | 0 |
| source | 7 | 3 | 0 | 3 | 0 |
| same-text | 12 | 7 | 0 | 7 | 0 |
| adopted | 8 | 3 | 0 | 3 | 0 |
| lifetime | 13 | 5 | 0 | 5 | 0 |

These 202 readings cover deletion, insertion, declarations, selectors,
nested and sheet media, disable and re-enable, cascade order and `!important`,
imports, detached rules and owners, text replacement, an unrelated attribute,
frame writes, and constructed sheets. The independent jsdom comparison is
`python3 tools/conformance/compare_with_jsdom.py tests/dom/1143-cssom-layout.html tests/dom/1143-cssom-layout.js`;
jsdom does not implement layout geometry, so its offsets are not a geometry
oracle. After the change it agrees on 63 of 94 lines.

`make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`,
`xml-conformance`, `wpt`, `diff-trees`, and `diff-xml` passed. WPT was
9,570/9,824 with 0 unlisted failures; DOM was 678/678; URL was 1,188/1,188;
XML was 1,718/1,718; both tree and XML differentials had 0 new differences.
`make diff-rules`, `make diff-style-api`, and `make diff-computed` graded
7,706, 4,340, and 2,646 answers respectively, with zero disagreements and
exact ledgers. `make fuzz` also passed: 400 mutations, 400 pipeline runs,
2,400 media cases, 5,009 color inputs, Brotli and network fuzzing had no findings.

A separate batch timing, run alone with
`python3 tools/watch/1143-cssom-batch-cost.py /tmp/watch/pm/litebird $PWD/build/litebird`,
uses 300 rules, 5,000 writes, then one geometry read. The three base runs were
0.101, 0.082 and 0.081 seconds, with peak RSS 26,584–26,628 KiB. The candidate
runs were 0.090, 0.097 and 0.090 seconds, with peak RSS 28,476–28,896 KiB.
Both read `22px` from the final rule; the base's stale offset was 1 and the
candidate's was 22. Eagerly serializing each write instead took about 1 second
for only 500 writes in an earlier exploratory run.

`make -j2 asan-suite SUITE=tests/suites/1143-cssom-layout-invalidation.cpp`
and `make -j2 asan-suite SUITE=tests/suites/1143-cssom-replacement-gc.cpp`
passed under ASan/UBSan. The latter checks old sheet, rule, declaration,
list, media and cross-frame identity after forced collections; after 200 and
2,000 replacements it found 680 live cells in both cases.

The first implementation recreated a correct sheet on source replacement,
but the realm-wide object cache rooted each old sheet. A collectible GC graph
now holds element-owned sheet wrappers: a live member keeps the same sheet,
rules and media (including expandos), while a graph with no live member is
collected. Constructed sheets retain their existing adoption/cache path.
On 50,000 source replacements, `python3 tools/watch/1143-cssom-replacement-cost.py
/tmp/watch/pm/litebird $PWD/build/litebird` measured 14,544 KiB peak RSS on
main and 31,316 KiB here, down from 140,316 KiB in the earlier draft. Peak
At 500,000 replacements (pass `500000` as the optional third argument), main
used 14,092 KiB and 2.117s, and this version used 31,548 KiB and 4.301s.
The old main reuses a sheet where the browser creates a new one; the candidate
pays for creating and collecting the correct object. Peak RSS includes the
collector's allocation threshold, not just settled live data.
The sheet's disabled state now lives on its parsed sheet rather than in a
raw-pointer map, preventing a collected sheet's address from disabling a
later sheet allocated at the same address.

## Still open

The linked stylesheet's `sheet` and its inclusion in `document.styleSheets`
are a separate existing task, `docs/tasks/853-a-sheets-media-list-is-missing.md`.
CSSOM loading of imported stylesheet objects is separate (Phase 1121). The
nested-rule task #1120 is independent and has not yet landed.
