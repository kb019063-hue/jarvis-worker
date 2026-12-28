# Finding 1128: computed cssText used the writable block serializer

The `CSSStyleDeclaration.cssText` getter called `StyleState::load()` and then
`block_text()` for every style. The latter serializes a computed block as
well as inline and rule blocks, although CSSOM's computed declaration has an
empty `cssText`. Returning `""` from the getter for `computed` alone leaves
that internal serializer and the live computed block untouched, and preserves
receiver checks, writable CSSOM declarations, and the setter's refusal.

Chromium 158's first independent trial moved from 12 differences to one,
11 mended and zero lost; a second moved from six to zero, zero lost.
Reproduce with `WATCH_SANDBOX=$PWD TRY_LOT=$PWD/build/litebird bash
 tools/watch/try.sh tests/dom/1128-computed-csstext` and the same command for
`tests/dom/1128-cssom-neighbours`, with baseline at `/tmp/watch/pm/litebird`.
The remaining dead-realm getter limitation and the focused suite are in the
[phase](../phases/1128-computed-csstext.md).
