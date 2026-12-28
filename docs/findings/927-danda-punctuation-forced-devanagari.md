# Finding 927: shared danda forced a Devanagari plan in local Latin text

Unicode17 Script assigns U+0964/U+0965 to Common, with Devanagari among their
Script_Extensions. The old whole-core predicate forces Dev2 even inside
Latin/Greek/Cyrillic text. But plain Common fallback is not sufficient:
Chromium retains the supported Indic plan at mixed Devanagari/Latin
boundaries too.

The final bounded repair makes the core Script predicate exact and resolves
only these two punctuation scalars with a Dev2 preference at either Dev2
boundary. With neither boundary available it preserves their legacy plan,
because layout also shapes isolated words; losing surrounding Indic context
would break main's already-correct spaced Indic cases. Other Common,
Inherited and digit policy is unchanged. This is not general ScriptExtensions
or full paragraph-context propagation.

Independent exhaustive Node/fontTools Unicode17 data guards all164
Devanagari scalars and the four Inherited core signs. Four deterministic
fonts and explicit HarfBuzz runs specify211 contracts. Same-main CLI
**201/211 →211/211**, final native **5917 checks** pass. The rejected draft
had passed its narrower oracle but lost four browser cases; it was caught
before landing, corrected and expanded. The final independent Chromium158
trial reports **209 questions, main18 wrong →8 wrong, ten mended, zero LOST**.
No browser regression is accepted in exchange for an improvement.

**Still open:** ten pre-existing nukta-normalization mismatches
([task](../tasks/927-devanagari-nukta-normalization.md)); standalone, word-spaced
and digit-containing context gaps
([task](../tasks/927-danda-loses-paragraph-context.md)); general
ScriptExtensions/Indic reordering and broader cluster matching. The rich-font
normalization diagnostic remains0/10 and the Latin word-context diagnostic
0/2, exit1, not passing floors. The compatibility fallback is not browser
parity. No matching/discovery/loading/cache/API/allocation change.

Final published production `3f81a426d` passes canonical exclusive own
**5917 ASan/UBSan checks**, no report; **895 suites**, broad conformance/
differentials, strict119-page pixels and exclusive full fuzz pass. All24 earlier font CLI controls pass on the corrected candidate. Two
exclusive31-repetition cost runs retain ten invariant RGBA rows; slower
controls (including first-run Devanagari Inherited+6.2%, second-run+0.2%)
are recorded without a speedup/zero-overhead or memory-saving claim. The
bounded task is complete. See
[Phase 927](../phases/927-devanagari-script-itemization.md) for exact commits,
reproduction, rejected-trial evidence, remaining wrong cases and status.
