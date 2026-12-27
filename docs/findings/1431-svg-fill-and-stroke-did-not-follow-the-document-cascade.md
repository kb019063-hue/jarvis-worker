# Finding 1431: SVG `fill` and `stroke` did not follow the document cascade

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
recorded the separate SVG style path. The painter copied presentation
attributes and inline style, but did not ask the document cascade for `fill`,
`stroke` or `color`. A stylesheet `rect { fill: red; stroke: blue }` therefore
painted the default black fill and no stroke; an inline paint could not lose
to a stylesheet `!important`. A URL fallback containing `currentColor` was
also frozen at the parent instead of following a descendant's color.

Phase 1431 carries paint declarations through renderer-local probes in the
existing document cascade. Presentation hints are below author declarations;
normal inline beats normal stylesheet rules, and `!important` reverses that
order. It retains raw paint values for per-element `currentColor` and URL
fallback resolution, and preserves gradient lookup. The computed parent is
passed through SVG groups, text spans and use/symbol instances. A use instance
copies the referenced subtree beneath a selector boundary: simple selectors
and relations inside the target still apply, but outer selectors cannot cross
the host or see the template's original `<defs>` ancestry. Invalid values are
ignored at parse time; an invalid substituted variable inherits instead of
reviving an earlier hint or declaration.

The pixel suite covers precedence and layers, CSS-wide rollback, variables,
quoted and escaped local URLs, gradients and missing-server fallbacks,
`currentColor` inside color functions, text and use/symbol instances, detached
and standalone SVG, and live stylesheet changes. The use cases include direct
rectangles, groups and symbols, outer versus internal/simple selectors,
structural selectors, host inheritance and href lookup. Run it and the prior
font-size control with:

    make -j2 suite SUITE='tests/suites/1431-svg-fill-and-stroke-follow-the-document-cascade.cpp tests/suites/1366-svg-font-size-follows-the-document-cascade.cpp'
        2 suite(s) passed, each alone
    make -j2 test
        1238 engine test suites passed; 114 cross-origin checks, 0 failures
    make -j2 asan-suite SUITE=tests/suites/1431-svg-fill-and-stroke-follow-the-document-cascade.cpp
        1 suite passed, each alone

Chromium 158's control trial returned 14 matching lines on `main` and this
branch, with 0 lost. A separate rendered-pixel grid compared 35 `<use>` tiles:
`main` differed on 23; this branch matched 35/35, with 0 lost. It includes
Virel's red/green/green regressions, direct targets, groups and symbols, and
outer versus internal/simple selectors. The paint-specific pixel suite also
distinguishes the two: main ignores stylesheet paint, whereas this branch
paints it.

Text spacing is separate work, implemented in
[Phase 1428](../phases/1428-svg-text-spacing-follows-the-document-cascade.md);
its probes coexist with paint on copied use instances. Opacity remains open.
This finding is fixed in
[Phase 1431](../phases/1431-svg-fill-and-stroke-follow-the-document-cascade.md).
