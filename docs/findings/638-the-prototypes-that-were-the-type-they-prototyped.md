# Finding 638 — The prototypes that were the type they were the prototype of

**Severity:** quiet and wide. The four wrapper prototypes threw a `TypeError`
on the operations they exist to serve — arithmetic and concatenation on the
prototype itself, and every method reached through it — and reported the wrong
brand to `Object.prototype.toString` and to `JSON`. It never showed up in a
program that built its wrappers (`new Number(5)` was always fine), so it
survived every suite that tested a wrapper by constructing one, which is what
the suites did.

`ECMA-262` is explicit that these are objects *of* the type: §20.1.3.7 makes
`Number.prototype` "an ordinary object that has a [[NumberData]] internal slot
whose value is +0", §20.3.3 gives `Boolean.prototype` [[BooleanData]] `false`,
§22.1.3 gives `String.prototype` [[StringData]] `""`, and §20.5.1.2 says
`Symbol.prototype` "is not a Symbol value, and does not have a [[SymbolData]]
internal slot" while carrying the tag that brands it.

The engine built all four with the same call it builds plain objects with:

    string_proto = make(object_proto);
    number_proto = make(object_proto);
    boolean_proto = make(object_proto);
    symbol_proto  = make(object_proto);

`make` gives an object a prototype and nothing else, and no later code filled
in a class or a slot. So `js_wrapped_primitive`, which reads a wrapper's
internal value — the one function every `valueOf`, `toString`, `toFixed`,
`charAt` and `toPrimitive` path goes through — fell to its `default:` and
threw, and the brand table answered `Object`.

What that cost, in twelve expressions, measured against Node v22.22.3:

- `Number.prototype + 0` — `TypeError` instead of `0`.
- `Boolean.prototype + ''` — `TypeError` instead of `"false"`.
- `String.prototype + ''` — `TypeError` instead of `""`.
- `Number.prototype.valueOf()`, `.toFixed(2)`, `.toString()` — `TypeError`
  instead of `0`, `"0.00"`, `"0"`.
- `Boolean.prototype.valueOf()`, `.toString()` — `TypeError` instead of
  `false`, `"false"`.
- `String.prototype.toString()`, `.charAt(0)`, `.toUpperCase()` — `TypeError`
  instead of `""`, `""`, `""`.
- `String.prototype.length` — `undefined` instead of `0`.
- `Object.prototype.toString.call` of each of the four — `[object Object]`
  instead of `[object Number]`, `[object Boolean]`, `[object String]`,
  `[object Symbol]`.
- `JSON.stringify(Number.prototype)` — `{}` instead of `0`.

The fix is four lines at creation plus the two properties the standard puts on
`String.prototype` and `Symbol.prototype` — `length` of 0, and the
`"Symbol"` tag. **+57 test262 tests** in `built-ins/Boolean`,
`built-ins/Number` and `built-ins/String` (1,536 → 1,593 of 1,614), and one
more in the object-shaped suites, with none lost.

The lesson is a specific one about where a defect hides: a wrapper prototype
is a wrapper, and the tests that check a wrapper build one. The four objects
that are their own type were never among the things a suite constructed, and
so the slot they were missing was never read.
