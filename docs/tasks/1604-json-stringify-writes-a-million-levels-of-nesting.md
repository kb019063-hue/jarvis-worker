# `JSON.stringify` writes a million levels of nesting

**`JSON.stringify` writes a million levels of nesting**: the plain walk (no
replacer, allow list or gap) keeps its containers in a vector, so 1,000,000
nested arrays write as Chromium writes them (2,000,000 characters). The
indented and replacer walks stay recursive and refuse a million levels, as the
browser does — **Phase 1604**
([phase](../phases/1604-json-stringify-writes-a-million-levels-of-nesting.md),
[finding](../findings/1604-the-writer-walked-the-native-stack.md)).

Still open beneath it: an indented document of 10,000 levels is written here
and refused by Chromium; the indented walk's ceiling is not yet the browser's.
