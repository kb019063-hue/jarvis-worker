# Phase 812 — authored button border styles are not native chrome

The button theme shortcut recognized the UA's default color, radius and 2px
width but did not check style. Thus an authored `border: 2px dashed #767676`
was emitted as a one-pixel themed border, despite its computed dashed style.
The shortcut now also requires all four styles to be solid. Other borders use
the ordinary CSS border path. This deliberately leaves the default native
button path unchanged.

`tests/suites/812-native-button-authored-border.cpp` checks the actual display
commands for default button and submit input, authored dashed, dotted and double
button borders, a dashed reset input, mixed edge styles and a different solid
color. The authored-width assertion failed before the guard and passes after.
Finding 812 records an independent Chromium control. The fix is not a claim of
exact Chromium rasterization or H3 dialog parity; finding 517 remains open.

## Checks

Focused normal and ASan/UBSan suites pass. `make test`, `conformance`,
`js-conformance`, `dom-conformance`, `url-conformance`, `xml-conformance`,
`wpt`, `diff-trees`, `diff-xml` and `fuzz` pass locally. H3's six interaction
observations pass, but its full-frame RGBA differences remain 747 / 4,609 /
747 against fresh Chromium 131. Full CI, including the heavy sanitizer and deep
jobs, is required before landing.
