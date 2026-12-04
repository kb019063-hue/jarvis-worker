# The one line that read the value first and the key second

**Finding 740.** `Object.fromEntries` was one statement long and broke three
rules of the standard in it.

**The line.** `src/js/BuiltinsObject.cpp`, before this phase:

```cpp
result.set_property(js_to_property_key(entry.get_property("0")),
                    entry.get_property("1"));
```

**The three rules, and what each did.**

1. **`[[Set]]` is not `[[DefineOwnProperty]]`.** The standard's adder is
   `CreateDataPropertyOnObject`; `set_property` walks the prototype chain and
   calls setters, so an inherited setter ran. A page could make
   `Object.fromEntries` throw by defining a setter on `Object.prototype`,
   and a library that uses `fromEntries` to build a result was exposed to
   anything that had touched `Object.prototype`.

2. **C++ argument order is right to left.** `Get(entry, "0")` and
   `Get(entry, "1")` are two steps of §7.3.14; as two arguments of one call
   they became one step that ran backwards. Both are script-visible reads.
   The tell is that the same mistake is invisible when the entry is an array,
   which is every example in the documentation and 23 of the 25 test262 cases:
   only an entry whose fields are getters can see it.

3. **`ToPropertyKey` belongs to the adder.** Hoisting it in front of the call
   splits the pair the standard keeps together, and the conversion's effects
   land between the two reads instead of after them. Reading left to right
   and converting early still fails `evaluation-order.js`; the order that
   passes is get, get, convert.

**Why it mattered.** test262's `built-ins/Object/fromEntries` went **23/25 →
25/25**, and the whole suite **37,819 → 37,829** with nothing fewer — the eight
besides these two being phases that landed on `main` after the last measure.
No other corpus moved.

**What this says about the shape of the bug.** Two of the three defects are
invisible to any test whose entries are arrays, and the third needs a getter
on `'0'` **and** `'1'`. A test written from the documentation's examples
finds none of them. This is the argument for the corpora the repository runs
— the cases were written by somebody who had never seen this engine, and two
of them are about an entry object nobody would write by hand.

**The rule it leaves.** *A call that runs script is a sequence, not an
expression.* Every `get_property` and `js_to_property_key` can run a getter,
a `toString`, or a proxy trap; two of them in one argument list have no order
the standard agrees with. Write the reads as statements, in the order the
standard numbers them, and pass the results.

**Not the same bug.** `new Map(...)` and `new WeakMap(...)` keep their reads
as statements already, and were run to prove it. The rest of the entry-reading
builtins (`Object.entries`, `Object.groupBy`, the `Array` methods that take
entries) do not read `'0'` and `'1'` of a foreign object, so they have no
equivalent.
