# Phase 1143: CSSOM stylesheet changes reach layout (draft)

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
1,043 suites and 114 cross-origin checks. A prior concurrent build made a
10-second performance assertion fail; a non-concurrent rerun passed.

The seven independent Chromium 158 pages below use the base binary in
`/tmp/watch/pm/litebird` and the candidate in `build/litebird`:

```
WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/dom/1143-cssom-layout
# replace layout with neighbours, import, frame, source, same-text, adopted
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

These 189 readings cover deletion, insertion, declarations, selectors,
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
exact ledgers.

A separate batch timing, run alone with
`python3 tools/watch/1143-cssom-batch-cost.py /tmp/watch/pm/litebird $PWD/build/litebird`,
uses 300 rules, 5,000 writes, then one geometry read. The three base runs were
0.119, 0.122 and 0.151 seconds, with peak RSS 26,340–26,392 KiB. The candidate
runs were 0.160, 0.144 and 0.150 seconds, with peak RSS 26,660–26,740 KiB.
Both read `22px` from the final rule; the base's stale offset was 1 and the
candidate's was 22. Eagerly serializing each write instead took about 1 second
for only 500 writes in an earlier exploratory run.

`make -j2 asan-suite SUITE=tests/suites/1143-cssom-layout-invalidation.cpp`
passed under ASan/UBSan. `make fuzz` passed: 400 mutations, 400 pipeline runs,
2,400 media mutations, CSS color, Brotli and network fuzzing had 0 findings.
Final CI and landing have not run: this is still a draft because of the
memory regression below.

## Still open

**Blocking: old CSSOM objects accumulate.** The correct new sheet identity on
source replacement exposes the existing realm-wide `RuleObjectsPart` caches,
which root every sheet/rule object ever made. The script retains only its last
sheet, yet `python3 tools/watch/1143-cssom-replacement-cost.py /tmp/watch/pm/litebird $PWD/build/litebird`
on 50,000 replacements used 14,464 KiB peak RSS on main and 140,316 KiB with
this draft. Both finished correctly. A fix must allow unreachable old CSSOM
objects to be collected without breaking identity of retained old sheets,
rules, or media lists; merely deleting the cache entries is not sufficient.
The PR must stay a draft until this is fixed and all checks rerun.

The linked stylesheet's `sheet` and its inclusion in `document.styleSheets`
are a separate existing task, `docs/tasks/853-a-sheets-media-list-is-missing.md`.
CSSOM loading of imported stylesheet objects is separate (Phase 1121). The
nested-rule task #1120 is independent and has not yet landed.
