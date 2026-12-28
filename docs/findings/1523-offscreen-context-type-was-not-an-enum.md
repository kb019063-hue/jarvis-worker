# Finding 1523: The OffscreenCanvas context type was not an enum

A fresh OffscreenCanvas returned null for an unrecognized context type and
accepted case variants or `experimental-webgl`, because it shared HTML
canvas's normalization helper. Web IDL's `OffscreenRenderingContextType` is
case-sensitive: invalid converted values throw `TypeError`.

Phase 1523 validates that enum before context selection. In Chromium 158 the
29-reading trial went from 16 differing answers to 2, with 14 mended and none
lost. Those two remaining answers are unsupported context implementations,
not enum-conversion errors. See [the phase](../phases/1523-offscreen-context-type-is-an-enum.md)
and [the task](../tasks/1489-offscreen-context-type-is-an-enum.md).
