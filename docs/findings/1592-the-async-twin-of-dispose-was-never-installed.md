# Finding 1592: the async twin of dispose was never installed

Finding 1592, from Phase 1592.

## What was wrong

`%IteratorPrototype%` had `[@@dispose]`; `%AsyncIteratorPrototype%`
had only `[@@asyncIterator]`. The two prototypes were built in
different places by different phases — the sync one's method table in
`install_iterator_builtins`, the async one's single self-returning
method inline in the interpreter's builtin setup — and the explicit
resource management proposal added dispose to both at once. This
engine implemented the proposal's sync half when the iterator helpers
landed (Phase 1101's family) and never came back for the async half,
because nothing in the engine's own corpora disposed an async
iterator: `using` declarations are not parsed here either, so the
method had no internal caller to notice its absence. Only test262's
`Symbol.asyncDispose` directory, outside the graded directories,
measured it: nine failures, one missing function.

## Where it came from

The well-known symbols were all installed together — `Symbol.dispose`
and `Symbol.asyncDispose` sit side by side in the symbol table with
their fixed attributes, and a comment there even notes that "a `using`
declaration looks a disposer up by" them. The symbols existed; the
method that answers to one of them on the async prototype did not.
Installation followed the prototypes: whoever wired
`%AsyncIteratorPrototype%` in the interpreter added the one method
async generators need to be iterable and stopped, and the dispose
method — which exists for `using await` and explicit
`[@@asyncDispose]()` calls, neither of which the engine's early
corpora exercised — was simply never in anyone's checklist for that
prototype.

## Why it survived

The graded test262 directories do not include
`built-ins/AsyncIteratorPrototype`, so the absence cost nothing in
the numbers every phase quotes. And the failure mode is quiet: a
missing prototype method reads as `undefined`, not as a wrong answer
anywhere — the sync twin's presence makes the pair look complete at a
glance (`typeof Iterator.prototype[Symbol.dispose]` is `"function"`),
and nobody probed the async side until the directory was scanned
outside the graded set, the same way Phase 1535 found its 25.

## What the fix does

One method installed beside the sync twin, in the same install
function, with the async half of the contract the sync half cannot
express: abrupt completions reject instead of throwing (captured and
rebuilt as a rejected promise), the result is adopted through
`PromiseResolve` and its value discarded. The `return()` call itself
stays synchronous, zero-argument, `this`-bound — the part of the
shape a `using await` block would observe first.

## Lesson

Prototype pairs (`%IteratorPrototype%` / `%AsyncIteratorPrototype%`)
are installed in different rooms of the engine, and a feature that
lands on one prototype reads as done for both. When a proposal adds a
method to a pair, the checklist has to name both prototypes — or the
missing twin surfaces years later as a one-line directory of failures
nobody was grading.
