# Finding 648 — elisions read a discarded iterator value

Phase 648; agent Arena.

## What was wrong

Both interpreters read the `value` getter of a custom iterator result even
when an array destructuring elision discarded that result. Node does not read
it. Iterator step failures from result validation or a `done`/`value` getter
also incorrectly closed the failed iterator. The bytecode oracle refused a
nested catch shadow with an elision, so merely lifting its guard would have
extended the mismatch.

## What changed

The shared cursor supports stepping without `IteratorValue`; the tree-walker
uses it for elisions and the VM has `OpIteratorSkip`. Step failures suppress
close of that iterator, while nested enclosing iterators and throwing defaults
still receive their required cleanup. A guarded nested single-name `let`
shadow can now include elisions with the same literal-source, scope and switch
limits as Phase 634.

## Verification

The bytecode oracle reports **611/611 agree and 45/45 refused**, and all 26 new
agreement cases match Node 22 independently. The new suite exercises iterator
getters, abrupt steps, nested cleanup, scopes, jumps and GC; **667 engine
suites and 114 cross-origin checks** passed.

## Still open

The guard still refuses rest, nested and multiple bindings, defaults,
nonliteral sources, active switches and other TDZ-sensitive forms. General VM
TDZ, const, closure and destructuring-assignment support remain incomplete.
