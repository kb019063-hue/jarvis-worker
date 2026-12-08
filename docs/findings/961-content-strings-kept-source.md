# Finding 961 — `content` strings kept the author's source

A declaration block kept a `content` string's quote and escape spelling rather
than its decoded value serialized per CSSOM. On the declaration-list lane,
Chromium 158 and jsdom 31 agree, and 129 answers are healed by the restricted
string-only fix with no new disagreements. [Phase 961](../phases/961-content-string-serialization.md)
records the independent 165-line comparison, the boundaries and what remains.
