# Finding 1573: Both JSON readers walked the native stack

A JSON document nests as deeply as its text is long, and the depth the browser
takes is a million levels. Both of this engine's readers — `JSON.parse` and the
private one behind `fetch().json()`, a `type: "json"` module and an import
map — descended one C++ frame per `[` and each `{`, so what refused a document
was the native stack: 30,000 levels with a `RangeError` in the language reader,
20,000 with a `SyntaxError` in the private one.

Nothing in the grammar bounds the depth. The stack was an implementation
detail, and it was the only thing that differed: the answers at the depths that
did parse matched the browser, and the errors at shallow depth are unchanged.

The same walk is what `JSON.stringify` does in the other direction, and that
one is still bounded — 100,000 levels refused here, a million written by
Chromium 158.

Phase [1573](../phases/1573-json-parses-a-million-levels-of-nesting.md) mends
the two readers.
