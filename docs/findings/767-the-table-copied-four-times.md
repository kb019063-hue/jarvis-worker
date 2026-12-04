# The table copied four times, and the copy that was wrong

**Finding 767.** ECMAScript's `WhiteSpace` is seven ASCII control characters
and the whole of Unicode's `Zs` category. It is needed in four places in this
engine — the lexer, `String.prototype.trim`, the numeric-literal reader, and
`StringToNumber` — and it is written out four times, in four shapes. Three
were right. The fourth is the one every implicit numeric conversion of a
string goes through, and it was missing two code points:

```
Number("\u1680")    // Node 0,    engine NaN   (OGHAM SPACE MARK)
Number("12\u205F")  // Node 12,   engine NaN   (MEDIUM MATHEMATICAL SPACE)
"\u205F" < 1        // Node true, engine false
```

**Why the two were the ones missed.** The copy in `src/js/JsOps.cpp` decodes
UTF-8 by byte prefix rather than by code point. Every code point in
U+2000–U+200A and the three line terminators begin with the same two bytes,
`E2 80`, so they were handled together in one clause; U+202F and U+3000 were
added to it beside them, and U+00A0 and U+FEFF have sequences of their own.
The two characters that are *not* in that block and *not* three bytes
beginning `E3 80` are U+1680 (`E1 9A 80`) and U+205F (`E2 81 9F`), and they
were the two left over. A table written as code points — as `JsLexer.cpp`'s
and `BuiltinsString.cpp`'s are — had no such gap; a table written as byte
prefixes has a gap wherever the prefix changes.

**Why it mattered more than one builtin.** `js_string_to_number` is the single
path for `Number(x)`, `+x`, `==`, the relational operators, `Array.prototype.
sort`'s default comparator and every other implicit conversion of a string to
a number. U+205F is what a word processor emits for a thin space and U+1680
what a Gaelic or Ogham text uses as a word separator, so a page that had
copied a number out of a document with either in it read `NaN` where every
browser reads the number — and `NaN` propagates: a `sort` order, an `==`, an
`if (x < limit)` all silently went the other way.

**Measured.** test262 `built-ins/Number` **334 → 337** of 340 (the three that
remain need `BigInt` and `$262`), and the whole suite **37,830 → 37,833** with
nothing fewer; js-conformance 1154/1158 and
dom-conformance 678/678 unchanged, which is what says the change reached
nothing it should not have.

**The rule it leaves.** *A table written twice is a table that will disagree
with itself; a table written as a byte prefix has a gap wherever the prefix
changes.* The fix here adds the two code points and a comment naming the other
three copies. What it does not do is remove the copies: there are five now
(`BuiltinsRegExp.cpp` has one for `\s`), and the honest fix is one
`js_is_whitespace(uint32_t)` that the lexer and the three trim sites all call.
That is not this phase's work, and it is the task this finding leaves open.
