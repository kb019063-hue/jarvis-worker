# Finding 1069 — an absent dense index was written while closed

Sealed and non-extensible arrays let writes create dense holes, and frozen
arrays skipped existing index setters. The array property write path now
checks whether an index is absent before creating it, after own and inherited
setters have had their turn. The independent Chromium/Node matrix of 352
answers goes from 66 differences to zero with none lost; a 3,276-answer
neighbour matrix mends 446 with none lost. See
[phase 1069](../phases/1069-nonextensible-array-holes.md).

Sealed length shrinking across holes and other unrelated array method and
length defects remain open.
