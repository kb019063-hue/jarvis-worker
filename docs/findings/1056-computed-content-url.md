# Finding 1056 — URL tokens stopped computed content string runs

On Chromium 158, adjacent string and supported `attr()` tokens combine on
either side of a plain `url()`. Litebird left the whole expression as written.
The computed reader now combines those runs and serializes simple URL tokens,
without scanning URL-shaped text inside strings or changing declarations.

`make -j2 suite SUITE=tests/suites/1056-computed-content-url.cpp` passes.
The independent 891-answer Chromium matrix described in the phase goes from
588 to 423 differences, 165 mended and none lost. Relative URL resolution is
still open: a computed-time document base need not be the declaration's base
at parse time, as the accompanying no-base and mutation probes demonstrate.
Escaped URLs, slash alternatives, declaration grammar and actual rendering
also remain open. See [phase 1056](../phases/1056-computed-content-url.md).
