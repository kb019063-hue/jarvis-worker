# Finding 1265 — excluded shadow pseudo arguments returned the element

`getComputedStyle(element, '::part(x)')` and
`getComputedStyle(element, '::slotted(p)')` returned the element's own color,
content, display and custom properties. Chromium 158 and jsdom 31 return an
empty declaration: CSSOM specifically excludes these pseudo-elements from
this API. The error was not shadow-tree matching; the second-argument reader
only recognized `before`, `after`, and `backdrop`, and silently used the
element for everything else.

Phase 1265 routes the literal function spellings to a permanently empty,
read-only computed declaration. Its browser trial has 142 readings, 88 mended
and no lost readings. See [the phase](../phases/1265-shadow-pseudo-computed-style-is-empty.md)
for the reproduction and the deliberately limited syntax; the rest of the
[task](../tasks/930-getcomputedstyle-answers-the-elements-own-style-for-every-other.md)
remains open.
