# Finding 807: Georgian block holes selected Georgian features

**Cause.** The script itemizer treated three Georgian block spans as strong
Georgian. In addition to the 173 actual Unicode 17 Georgian characters, it
included Common U+10FB and 18 unassigned holes. These 19 non-Georgian values
could activate Georgian-only substitutions in Latin or unlike-script contexts.

**Repair.** Replace the three approximations with 10 exact Georgian ranges.
The non-Georgian values then use the existing Common resolver; Georgian
neighbors still select Georgian, unlike/Latin neighbors retain existing
Latin policy. Actual Georgian and Inherited identities are unchanged.
No matcher, normalization, font loader, WOFF2 or public API is changed.

**Independent evidence.** Node and fontTools exhaust the positive inventory
and independently enumerate all 19 negatives. HarfBuzz explicitly shapes
255 contracts using Ahem-derived Georgian-only features: all positives,
every negative in four contexts, ordinary/Inherited controls and named/
installed Georgian + Inherited matching. The configured CLI invokes
unmodified `src/main.cpp`; independent known ink/area is not copied from
another engine rendering. Baseline CLI **198/255** and native check **6244**
at U+10C6 reproduce the defect; corrected **9261 normal + 9261 canonical
ASan/UBSan checks**, no report, and CLI **255/255** pass. All **809 engine
suites** and required conformance/differential/fuzz gates pass; strict
**119-page** comparison changes **zero RGBA pixels**. All fifteen earlier
font CLI checks pass. Isolated main/copy/current costs are reported without
a speedup or memory-saving claim. See the
[phase write-up](../phases/807-georgian-script-identity.md) for reproduction,
results, costs and limitations.
