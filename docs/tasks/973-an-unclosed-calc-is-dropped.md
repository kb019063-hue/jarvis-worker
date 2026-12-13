# An unclosed `calc(` is dropped here, and both references keep it

`style.setProperty('width', 'calc(1px')` was discarded by this engine while
jsdom 31 and Chromium 158 serialize `calc(1px)`. The Phase 973 values
comparison recorded 200 disagreements.

**Done for this measured case in Phase 998** ([phase](../phases/998-recovering-length-calculations-at-eof.md),
[finding](../findings/998-eof-recovery-must-keep-token-boundaries.md)). CSS
Syntax 3's function and simple-block algorithms return at EOF; the earlier
claim here that the engine was right to reject this because CSS Values shows a
closing parenthesis was incorrect. The recovered calculation still needs to
be valid for the property. The phase documents its bounded implementation and
remaining unsupported forms; it is not general EOF recovery for all values.
