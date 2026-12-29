# `JSON.parse` walks a million levels of nesting

**`JSON.parse` walks a million levels of nesting**: both JSON readers keep the
containers under construction in a frame vector rather than on the C++ stack,
so 1,000,000 nested arrays parse (`fetch().json()` too, which refused at
20,000), while the reviver walk stays recursive and refuses at the few thousand
levels the browser refuses at — **Phase 1573**
([phase](../phases/1573-json-parses-a-million-levels-of-nesting.md),
[finding](../findings/1573-both-json-readers-walked-the-native-stack.md)).

Still open beneath it: `JSON.stringify` is bounded the same way — a
100,000-level array is refused here with `RangeError` and written by Chromium
158 as 200,000 characters (2,000,000 at a million).
