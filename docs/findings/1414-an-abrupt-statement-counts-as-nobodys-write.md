# Finding 1414: An abrupt statement counts as nobody's write

`exec_switch` decided what a clause left by counting the statements that
returned `Flow::Normal`. A statement that returned `Flow::Break` was, by that
count, no statement at all — so `switch(1){case 1:try{10;break}finally{…}}`,
whose clause contains nothing else, decided its clause had written nothing
and answered `undefined`, over the `10` that was sitting in the completion
slot with `completion_empty=false`.

The count was never the question. §14.12.11's UpdateEmpty asks the slot:
empty supplies `undefined`, non-empty keeps the value — and the value an
abrupt statement left behind is in the slot precisely because `exec_try`'s
`ArmCompletion` save/restore put it there before propagating the flow. Both
halves of the machinery were correct; the consumer between them read the
wrong evidence.

The correction is to delete the count from that branch and read the slot
(`src/js/JsEval.cpp`, `exec_switch`). The count's other job — the
fall-through path where a clause ran no statements — is untouched, because
no reported bug reached it and the fix's job was to stop lying about one
path without re-deciding another.

The general shape: when two pieces of bookkeeping describe the same fact,
pick the one the standard's operation reads, not the one that was convenient
to maintain. `written` was maintained by the loop; `completion_empty` is
maintained by every construct that has an UpdateEmpty of its own, which is
exactly the set of constructs whose answers this branch must respect.
