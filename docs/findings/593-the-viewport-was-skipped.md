# Finding 593: the nested viewport was skipped

A group's box around a nested SVG reported the child's untranslated geometry
with the SVG transform applied, rather than applying the SVG viewport position.
A percentage in the nested viewport could also resolve against 300 by 150
instead of the enclosing SVG. Phase 593 walks nested viewports and resolves
their percentages through the ancestor chain; its [phase](../phases/593-nested-viewport-boxes.md)
records independent Chromium comparisons and remaining limits.
