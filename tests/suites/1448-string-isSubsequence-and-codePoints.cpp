// Phase 1448, finding 1448: String.prototype.isSubsequence and String.prototype.codePoints
// (ECMA-262 §22.1.3, the ES2024 additions). Both live in src/js/BuiltinsString.cpp.

TEST(string_issubsequence_and_codepoints) {
    TestPage page;
    JsInterpreter& js = page.js;

    // ---- isSubsequence: the code-unit walk --------------------------------
    assert(js.eval(R"("".isSubsequence(""))").to_string() == "true");
    assert(js.eval(R"("abc".isSubsequence("a"))").to_string() == "true");
    assert(js.eval(R"("abc".isSubsequence("ac"))").to_string() == "true");
    assert(js.eval(R"("abc".isSubsequence("ca"))").to_string() == "false");
    // search longer than the string can never match
    assert(js.eval(R"("abc".isSubsequence("abcd"))").to_string() == "false");
    // an empty search matches everywhere
    assert(js.eval(R"("a".isSubsequence(""))").to_string() == "true");

    // position clamps like ToIntegerOrInfinity
    assert(js.eval(R"("abc".isSubsequence("abc", 1))").to_string() == "false");
    assert(js.eval(R"("abc".isSubsequence("abc", -1))").to_string() == "true");
    assert(js.eval(R"("abc".isSubsequence("abc", NaN))").to_string() == "true");
    assert(js.eval(R"("abc".isSubsequence("abc", Infinity))").to_string() == "false");
    assert(js.eval(R"("abc".isSubsequence("abc", 100))").to_string() == "false");
    // position skips the consumed prefix
    assert(js.eval(R"("XABC".isSubsequence("ABC", 1))").to_string() == "true");
    // a missing second argument coerces to the string "undefined"
    assert(js.eval(R"("".isSubsequence())").to_string() == "false");

    // the walk is over UTF-16 code units, so a surrogate pair is one step
    assert(js.eval(R"("\uD83C\uDC70\uD83C\uDC71\uD83C\uDC72".isSubsequence("\uD83C\uDC70\uD83C\uDC72"))").to_string() == "true");
    assert(js.eval(R"("\uD83C\uDC70\uD83C\uDC71\uD83C\uDC72".isSubsequence("\uD83C\uDC70\uD83C\uDC72", 1))").to_string() == "false");

    // ---- codePoints: yields each code point as its own string --------------
    assert(js.eval(R"(Array.from("abc".codePoints()).join(","))").to_string() == "a,b,c");
    assert(js.eval(R"(Array.from("a\u0301b".codePoints()).length)").to_string() == "3");
    // a surrogate pair is one code point, so the iterator has one entry for it
    assert(js.eval(R"(Array.from("\uD83C\uDC70\uD83C\uDC71".codePoints()).length)").to_string() == "2");
    assert(js.eval(R"(typeof "abc".codePoints())").to_string() == "object");
    assert(js.eval(R"("abc".codePoints().next().value)").to_string() == "a");
    assert(js.eval(R"("abc".codePoints().next().done)").to_string() == "false");
    assert(js.eval(R"("".codePoints().next().done)").to_string() == "true");
    assert(js.eval(R"(Object.prototype.toString.call("abc".codePoints()))").to_string() == "[object String Iterator]");
    assert(js.eval(R"("abc".codePoints()[Symbol.toStringTag])").to_string() == "String Iterator");
}
