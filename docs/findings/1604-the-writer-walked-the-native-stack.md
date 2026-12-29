# Finding 1604: the writer walked the native stack

`JSON.stringify` recursed through `write_value` — one C++ frame per container —
for every value, so a document nested deeper than the native stack allows was
refused at about 30,000 levels for an array and at about 100,000 in the form
measured here. Chromium 158.0.8127.0 writes a million levels of plain nesting
(2,000,000 characters) and refuses the same million in the indented and
replacer forms.

The reader side was fixed in [phase 1573](../phases/1573-json-parses-a-million-levels-of-nesting.md),
which moved both JSON readers' containers into a frame vector. The writer is
the same problem the other way round, and the same fix applies to its plain
walk.

What the finding turned up along the way: a member written straight into the
output, before its key is decided, left a key with no value behind when the
member had no JSON form (`{"0":1,"1":2,"2":}`). Writing the member into a
buffer first, and emitting the key only once the member has text, keeps the
output right; the `arguments` line of the suite pins it.

The indented and replacer walks are kept recursive. The browser refuses them at
a million levels too, so a rewrite there would move the ceiling without matching
the browser's.

See [phase 1604](../phases/1604-json-stringify-writes-a-million-levels-of-nesting.md).
