# Finding 772 (second) — a refusal witness outlives its refusal

`make verify-bytecode` fails on `main` at `dc7f331`, the merge of #747: eight
witnesses of `tools/conformance/verify_bytecode_agreement.py` were in its
`REFUSES` list and no longer refuse.

```
48/56 still refused, 8 no longer refused
   FAIL  try{throw [1]}catch([a]){const a=3;a} -- the VM compiles it and answers
         compile error: Identifier 'a' has already been declared (line 1),
         where the tree-walker answers threw: Identifier 'a' has already been
         declared (line 1)
```

The tool is right and the witnesses are stale. Both paths still agree; they
agree *one layer earlier*. A `REFUSES` entry means "the **compiler** refuses
this and one day it will not", and after Phase 747 the **parser** refuses it,
so the compiler is never asked. The tool counts a case that stopped refusing as
a failure on purpose — the list is meant to shrink, not to accumulate — which
is why this shows up as eight failures rather than as eight quiet passes.

## Why no CI job could have shown it

`make verify-bytecode` is a step of no job. The target is in the Makefile and
runs in seconds, and the lander ran it in its own sandbox, which is how it was
found. #747's own run was green on all ten jobs.

## What was done, and the judgement behind it

The lander's note left the choice open: **rewrite each witness so the compiler
still refuses it for what it was there for, or take it out where nothing is
refused any more.** All eight were taken out, because all eight are genuine
SyntaxErrors in Node v22.22.3 —

```
try{throw [1]}catch([a]){const a=3;a}      SyntaxError
try{throw [1]}catch([a]){{var [...a]=[3];a}} SyntaxError
try{throw [1]}catch([a]){let [...a]=[3];a}   SyntaxError
try{throw [1]}catch([a]){{var [a]=[3];a}}    SyntaxError
try{throw [1]}catch([a]){{var a=3;a}}        SyntaxError
try{throw [1,2]}catch([a,a]){a}              SyntaxError
try{throw [1]}catch([a]){let a=3;a}          SyntaxError
try{throw [1]}catch([a]){var a=3;a}          SyntaxError
```

— and a `REFUSES` entry exists only for something the language *allows* and
the compiler has not learned yet. None of these is such a thing. Rewriting
them would have meant finding a different unsupported construct for each,
which changes what the corpus measures rather than repairing it.

The list is now **48 of 48 refused**, 798 of 798 agree, 0 failures. A comment
at the head of `REFUSES` says the eight left on 4 December and why, so the next
reader does not have to reconstruct it from git.

## The general lesson

**A test that records which layer refused something becomes wrong the moment
the layer above it learns the rule** — the same failure that took six suites
with Phase 747 (the five `catch(...)` suites and the switch suites), and the
same reason this repository's own phase document lists them. This is the second
time in one phase; it is worth recognising as a pattern rather than an
accident:

- `REFUSES`/`FIXED` lists in an oracle are counted, and a case that starts
  passing fails the run. That is the *right* design — it stops a corpus
  accumulating excuses — but it means an early error added to the parser is a
  change to every oracle that lists code containing that error.
- `grep` for the source text of a `REFUSES` entry, not for the concept, when
  the parser learns a rule. The entries are strings, and they do not name
  themselves as early-error candidates.
- The tools that would notice are the ones no CI job runs, which is exactly
  where a green run means least.
