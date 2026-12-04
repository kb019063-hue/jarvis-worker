# The species accessor was missing, and the number that said it was not

**Finding 775.** Two findings, because the second was found while measuring the
first and is the more important of the two.

## 1. `%TypedArray%` had no `[@@species]`

Array, Map, Set, Promise and RegExp each install one accessor as their
species:

```cpp
JsValue species_getter = js_make_native("get [Symbol.species]", 0, [](Args) {
    return JsValue::current_this();
});
species_getter.function_cell()->not_constructor = true;
ctor.define_accessor(kSymbolSpeciesKey, species_getter,
                     JsValue::make_undefined(), PropertyMap::Configurable);
```

`src/js/TypedArray.cpp` has the same three lines' worth of reasons and never
had the lines. A `grep -rn kSymbolSpeciesKey src/js/*.cpp` listed five
installs and not a sixth; the abstract class the whole typed-array tree hangs
from had `length`, `name` and `prototype` and nothing else own, so every
concrete constructor inherited `undefined`:

```
Int8Array[Symbol.species]   // Node: Int8Array   engine: undefined
```

Four test262 cases fail on that alone. The reason it is worth a finding beyond
"add the property" is the shape of the mistake: it is not a table that was
copied wrong (finding 767) and not a step read out of order. It is a pattern
the engine already implements five times over, on the one built-in that
forgot, and the failure is silent — `Symbol.species` being `undefined` is not
an error in any of the callers that read it, it is the value they then fall
back from. Nothing throws; a subclass just stops being its own species.

## 2. `docs/metrics.json` said 37,833 on a tree that measures 37,872

The ledger's `test262_whole_suite` note reads, in part:

> 37,830 (78.9%) at Phase 763 … 37,833 (78.9%) at Phase 767 on 4 December,
> three more than Phase 763's 37,830 — built-ins/Number's three StringToNumber
> whitespace cases, with fail 10,126 and skip 8

Each of those figures was derived by **adding the phase's own corpus gain to
the previous ledger entry**. No run was taken for the total. This phase took
one before touching the engine, on the exact tree the ledger names —
`dc7f331d`, Phase 767 landed, corpus `2e58f87d8350`, 830 module skips:

```
python3 tools/conformance/run_test262.py --binary /tmp/lb-767 built-ins language annexB
  lb-767     37872 pass (79.0%)  [fail 10087  skip 8]
```

and then twice more, all three agreeing to the test, and once at `--jobs 1` (83 s
apart, so far from the 20-second per-test limit). The gap is **39**, and it
does not come from real conformance gains between #732 and #767: `git log
dc7f331d..3449cbaa -- src/js/` is empty — no phase in that range touched the
engine at all, #766 was the bitmap resampler. It is older than this phase and
cannot be pinned further from here, because #732's own run was not kept: the
one anchor that write-up vouches for, 37,819 at the tree of Phase 722, is not
reproducible now that 39 cases have moved without a `src/js/` change to carry
them.

What this phase does about it:

- the ledger's figure is corrected to what was measured (37,876; delta +4 from
  37,872, exactly the four species cases);
- the note says the older figures were additions, not measurements, and names
  the discrepancy rather than quietly overwriting it;
- the README and ROADMAP markers carry the measured figure.

What it does not do: lower anything's floor (there is no test262 floor — the
CI workflow never runs `run_test262.py`, which is *why* a ledger figure could
drift 39 cases from the tree without a red check), or claim the earlier phases
did not fix what they fixed. Their corpus deltas are each measured against a
base binary at the branch point; it is the **totals** that were arithmetic.
`run_test262.py` supports `--min-pass` and CI does not use it; that is a
suggestion for a later phase, not a change made in passing here.

The lesson is check_numbers.py's own, one level up: "a check that fails is what
an agent cannot forget." A count of what can be enumerated is derived by
`check_numbers.py` and cannot drift. The one figure that had to be *measured*
had no check at all, and it drifted.
