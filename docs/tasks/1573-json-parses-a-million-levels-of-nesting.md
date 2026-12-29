# `JSON.parse` walks a million levels of nesting

**`JSON.parse` walks a million levels of nesting**: both JSON readers keep the
containers under construction in a frame vector rather than on the C++ stack,
so 1,000,000 nested arrays parse (`fetch().json()` too, which refused at
20,000), while the reviver walk stays recursive and refuses at the few thousand
levels the browser refuses at — **Phase 1573**
([phase](../phases/1573-json-parses-a-million-levels-of-nesting.md),
[finding](../findings/1573-both-json-readers-walked-the-native-stack.md)).

Done beneath it in **Phase 1596**
([phase](../phases/1596-json-stringify-walks-its-value-not-the-stack.md),
[finding](../findings/1596-json-stringify-was-bounded-by-the-native-stack.md)):
`JSON.stringify` walks its value on a frame stack like the readers, so
100,000 nested arrays write 200,001 characters here (Phase 1573's
200,000 counted the brackets; the leaf digit stands beside them) and
1,000,000 write 2,000,001. Nothing of this task is still open.
