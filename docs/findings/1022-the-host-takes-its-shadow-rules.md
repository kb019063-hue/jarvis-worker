# The host takes the rules of its own shadow tree

**Finding 1022.** The rules of a shadow root's stylesheet that name `:host` or
`:host(arg)` style the host element. Their effect on the host's computed style
was missing: `compute_block` read the document's sheets for the host and no
shadow root's. The DOM matcher never matches `:host`, so the host's answer is
made where the cascade is built.

The cascade position is from CSS Scoping 1 §3.3: the tree context comes before
the specificity, so a normal shadow `:host` rule loses to the host's document
whatever its specificity, and an `!important` one beats it. CSS Shadow 1 §3.1
gives the specificity: a pseudo-class plus its argument.

The answers are those of jsdom 31 and Chromium 158, and the engine now agrees
with both for every case of the phase. The span inside the shadow tree that
inherits the host's colour is not part of this finding (see the phase's "still
open").
