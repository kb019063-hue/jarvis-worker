# Finding 902 — `OS/2.usWidthClass` was not selected for Canvas text

## 1. What was wrong

A Canvas context could read back all nine `fontStretch` keywords, but its text
path never asked the font registry to match a width. The registry's face record
held weight and slant only; it discarded `OS/2.usWidthClass`. Thus, when a
family offered distinct condensed, normal or expanded faces, Canvas measurement
and painting could not select among them based on `fontStretch`.

## 2. What changed

The registry now retains valid OpenType width classes (1–9, with missing or
invalid metadata treated as normal class 5), and face selection applies the
requested width before style and weight using the directional CSS width search.
Canvas maps its nine keywords to those classes and supplies the request through
shared shaping, measurement, metrics and painting paths. The test gives three
faces distinct advances and verifies both measurement and drawn pen movement.

## 3. How it is verified

`make -j1 suite SUITE=tests/suites/902-canvas-font-stretch-selects-width-faces.cpp`
prints **Canvas font-stretch: 61 checks passed**.

## 4. What is still open

CSS `font-stretch` remains outside this change: its separate style cascade and
layout path still needs width-aware selection. The CSS `@font-face`
`font-stretch` descriptor is not modeled, so webfont entries keep the normal
width default. Other open Canvas text properties and shaping gaps were not
changed.
