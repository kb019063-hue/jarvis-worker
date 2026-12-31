# The danda context is a plan, not a direction

**Finding 1650.** A danda's script plan is decided by the strong script on *either*
side of it in the shaping run, not by the strong script that precedes it. The
layout shapes words one at a time, so the context it can hand a word is not a
direction — "the script before this word" — but the pair of the paragraph's
strong endpoints around it, and the plan that pair resolves to. Passing only the
preceding strong script is wrong in both directions: it gives a Latin plan to a
danda whose *following* word is Devanagari (`A । क`, where the browser keeps
Devanagari), and it cannot express the default plan a context-free run answers
with at all.

The mechanism, as the browser's own itemization reads it: a danda is a Common
codepoint with Devanagari in its Script_Extensions. Inside one shaping run its
plan is Devanagari when the nearest strong script before it *or* after it is
Devanagari; otherwise the run's resolved script answers, and a run with no
strong script at all answers the default. The engine's itemizer already had
this rule for a danda bounded inside a run (Phase 927's correction, which the
browser supplied after a rejected all-Latin draft lost the mixed cases). What
was missing was the run's context at the *word* boundary: layout's step 2a
propagated a strong-script context across the item stream, but the itemizer
ignored it for a danda that stood alone in its word, and fell back to the legacy
Devanagari plan — chosen in Phase 927 to protect the Indic cases, which are all
bounded, and never needed for them.

So the repair is not "make unbounded danda Latin" (that is the rejected draft,
which lost the mixed Devanagari/Latin cases) and not "pass the preceding strong
script" (which loses the following-Devanagari case). It is a *plan*: the layout
resolves, from the paragraph's strong endpoints on both sides, the plan the
browser's whole-run itemization would give the danda, and the itemizer applies
that plan to the unbounded case only. The plan is `dev2` at a Devanagari edge on
either side, the shared neighbour script when both sides agree, and the default
plan when the paragraph has no strong script. Every bounded case keeps its
existing rule, and a direct shaping call that passes no context answers the
default plan — the browser's own answer for a context-free run, and the answer
the two `alone` contract entries now record.

The four digit-policy cases the row also names stay open through this finding:
in `क0।X` and `A।0क` the danda is already Devanagari by the bounded rule (a
Devanagari edge on one side), and the width the browser reads differs in the
digit's own Common-run policy — a separate question, named in the row and not
touched here.
