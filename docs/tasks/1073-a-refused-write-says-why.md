# A refused property write does not say why it was refused

`[[Set]]` has five ways to refuse, and Chrome and Node word each one
differently, because a page's error log is where a reader finds out which
one happened. This engine said `Cannot assign to read only property 'x' of
object` for four of them — read-only data, a getter with no setter, a
non-extensible object, and a read-only array `length` — and left the object
out of the sentence. A strict assignment said `Cannot set property 'x' of
this object`, which no engine says.

Done in Phase 1073.
