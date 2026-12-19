# Array destructuring reads the places since Phase 137

**Array destructuring reads the places since Phase 137** ([`docs/phases/137-a-pattern-reads-the-place-not-the-vector.md`](docs/phases/137-a-pattern-reads-the-place-not-the-vector.md), finding 142): `var [x] = a` took the elements of an array whose iterator is the installed one straight from `array_elements`, so a hole was `undefined` to it whatever the index read as — with an accessor on index 0 whose getter returns `"g"`, `var [x] = a` bound `undefined` where `for (x of a)` and `[...a]` gave `"g"` since Phase 108; with `Array.prototype[1] = "p"`, `var [x, y] = [1, , 3]` bound `undefined` to `y` where the language binds `"p"`. `IterationCursor::pull` now reads each place with `js_array_get`, which is what `a[i]` reads: an element costs what it did, and a hole asks `js_array_holes_read_undefined` before looking an index up by name (ten-place patterns 200 → 197 ms over 200,000 iterations on a dense array, 190 → 201 ms where every place is a hole). String and protocol sources were already right, and a replaced `Symbol.iterator` is still asked

## Files

`src/js/JsEval.cpp` (`IterationCursor::pull`, the `Mode::Array` case)

## Described in

[`docs/phases/108-an-accessor-on-an-array-index.md`](docs/phases/108-an-accessor-on-an-array-index.md), section 4, which left it open; the suite is `array_destructuring_reads_the_place_not_the_vector`

## Note

Done: 13 checks, 9 of them failing on `main` at `e1414f6`; 308/308 unit suites, and no corpus moved — js-conformance 1143/1158, DOM 678/678, trees 1973/1973, URL 1188/1188, WPT 9567/9824

## Verified, not struck in Phase 1201

`make verify-done-rows` asks this row's question of the engine — `1,P` (a hole reads `Array.prototype[1]`) — and that is
Node v22.22.3's answer, so the defect this row names is gone. It is left open for room: the strike costs 112 bytes and the merged `AGENTS.md` has 227 to spare, less than a lot on `main` may spend before this one lands.
([phase](../phases/1201-rows-done.md), [finding](../findings/1201-rows-done.md)).
