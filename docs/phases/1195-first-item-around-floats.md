# Phase 1195: A first inline item moves below floats

CSS 2.1 §9.5.1 lets a line box be shortened by floats, but if the first
unbreakable item cannot fit in that shortened line, it moves down until there
is room. Previously wrapping was attempted only after a line already had a
fragment: a 38px word beside a 47px float in a 50px block stayed at x=47,
instead of starting below the float.

The line breaker now seeks successive float-band bottoms for the first item,
keeping the first fitting position. If nothing fits even after all floats end,
the word overflows at the unobstructed edge instead of looping. A linear suffix
width table combines adjacent text fragments of the same unbroken run across
inline boundaries. The final placement pass keeps the selected line starts,
without inserting artificial empty line boxes. It also uses actual completed
line heights when asking which floats cover the next line. Leading out-of-flow
or floated siblings no longer consume the parent's first-line `text-indent`.
`nowrap` and `pre` retain their non-wrapping behavior.

## Verification

Base `e310ba642` against Chromium 158 and this branch's `build/litebird`:

```
WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh tests/dom/1195-float-first-item
# substitute float-matrix, float-sequences, float-edges, float-unicode
```

| Page | readings | base wrong | candidate wrong | mended | lost |
| --- | ---: | ---: | ---: | ---: | ---: |
| float-first-item | 29 | 20 | 2 | 18 | 0 |
| float-matrix | 577 | 316 | 0 | 316 | 0 |
| float-sequences | 43 | 15 | 0 | 15 | 0 |
| float-edges | 19 | 15 | 0 | 15 | 0 |
| float-unicode | 11 | 10 | 8 | 2 | 0 |
| Total | 679 | 376 | 10 | 366 | 0 |

These ask left and right floats, two sides ending at different heights,
margin-box bands, relative offsets, empty floats, long and split words, atomic
inlines, line breaks and alignment, indentation, `nowrap` and `pre`. The
remaining ten are intra-word breaks (`word-break:break-all`,
`overflow-wrap:anywhere`, CJK, emoji, hyphens and zero-width opportunities),
not implemented by the existing item collector. They are still wrong on base;
they are not claimed as fixed and are tracked by
[the min-content and line-breaking task](../tasks/990-the-widest-word-is-estimated-at-0-55em-a-character.md).

`make -j2 test`: 1,075 engine suites and 114 cross-origin checks passed.
`make -j2 -l1 asan-suite SUITE=tests/suites/1195-first-item-around-floats.cpp`
passed ASan/UBSan. The first `-j2` attempt ran the large style and HTML
bindings compilers at once and the sandbox killed one for memory; the load
limit on the retry avoided the parallel peak.

`make conformance`, `js-conformance`, `dom-conformance`, `url-conformance`,
`xml-conformance`, `wpt`, `diff-trees`, `diff-xml`, and `fuzz` passed.
WPT was 9,570/9,824 with all 254 failures listed; DOM 678/678; URL 1,188/1,188;
XML 1,718/1,718; JS 1,154/1,158 (existing). Tree and XML differential runs
found no new differences. Fuzz covered 400 mutations, 400 pipeline runs,
2,400 media cases, 5,009 colors, Brotli, XML and network cases with no findings.

A synthetic stress run, alone, is reproducible with
`python3 tools/watch/1195-float-band-cost.py /tmp/watch/pm/litebird $PWD/build/litebird`.
At 1,000, 2,000 and 4,000 staggered floats, base took 0.049, 0.167 and 0.671s;
the candidate took 0.063, 0.156 and 0.722s. Both stay under 30 MiB peak RSS.
This measures float placement plus searching for the overwide first word, not
a microbenchmark of band lookup alone. The candidate's resulting heights are
1,020, 2,020 and 4,020 rather than the base's stale 20.
