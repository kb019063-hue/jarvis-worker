// Phase 1177, finding 1177: a string's buffer on the collector's byte budget —
// the numbers it moves, and the answers it must not.
//
// A string is not a cell. The `JsValue` that holds it is one, and the buffer
// behind it — `sizeof(Buffer) + capacity` bytes, made by `JsString::allocate` —
// was counted by nothing, so a page that throws away a batch of long strings
// asked the automatic collector for nothing at all. Row 1051's array half
// landed in Phase 1091 and its property maps in Phase 1165; this is the third
// kind of storage the row names.
//
// The first two lines are the bite, and they are counts the engine gives
// script (`gc().collections_count`), not timings: the same loop of twenty
// rounds of twenty values, done once over 100 KB strings (forty megabytes) and
// once over numbers. On `main` at the parent commit both provokes one
// collection; here the strings provoke three and the numbers one, because only
// the strings are eighteen megabytes over the budget.
//
// The other thirteen lines are the answers that must not move, and they are
// Node v22.22.3's and Chromium 158's, line for line: the length and the edges of
// a 100,000-character string, `repeat`, `at`, `codePointAt`, the length of `é`
// and of an emoji and their normalisation, `toUpperCase`'s `STRASSE`, the
// Turkish `İ` lowering to two units, `split` on a string and on a regular
// expression, `replace`/`replaceAll`, the three trims, concatenation with
// `null` and `undefined`, comparison and `localeCompare`, `JSON` with quotes and
// a newline, a thousand `+=`, a template literal and `String.raw`, the five
// searching methods, and `padStart`/`padEnd`.
TEST(a_strings_text_counts_toward_the_budget) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
        </script>
        </body></html>)html");
    js.notify_document_loaded();

    // ---- the bite: text the collector could not see ----------------------
    const auto base = std::stoll(js.eval("String(gc().collections_count)").to_string());
    js.eval("var kept = 0;"
            "for (var r = 0; r < 20; r++) { var k = [];"
            "  for (var i = 0; i < 20; i++) k.push('q'.repeat(100000)); kept += k.length; }");
    const auto strings = std::stoll(js.eval("String(gc().collections_count)").to_string()) - base;
    const auto after = std::stoll(js.eval("String(gc().collections_count)").to_string());
    js.eval("var kept2 = 0;"
            "for (var r = 0; r < 20; r++) { var k2 = [];"
            "  for (var i = 0; i < 20; i++) k2.push(i); kept2 += k2.length; }");
    const auto numbers = std::stoll(js.eval("String(gc().collections_count)").to_string()) - after;
    assert(js.eval("kept + ' ' + kept2").to_string() == "400 400");
    assert(strings > numbers);

    // ---- the answers, which the accounting must not touch -----------------
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
// string answers that must not move, beside a buffer now counted
var long = 'x'.repeat(100000);
OUT('len ' + long.length + ' ' + long[0] + long[99999] + ' ' + long.slice(0, 3) + long.slice(-3));
OUT('repeat ' + 'ab'.repeat(3) + ' ' + 'a'.repeat(0).length + ' ' + 'abc'.at(-1) + ' ' + 'abc'.codePointAt(1));
OUT('unicode ' + 'é'.length + ' ' + '\u00e9'.normalize('NFD').length + ' ' + '😀'.length + ' ' + Array.from('😀').length);
OUT('case ' + 'Straße'.toUpperCase() + ' ' + 'İ'.toLowerCase().length + ' ' + 'ǅ'.toLowerCase());
OUT('split ' + 'a,b,,c'.split(',').length + ' ' + 'abc'.split('').join('-') + ' ' + 'a1b2'.split(/\d/).join('|'));
OUT('replace ' + 'aaa'.replace(/a/g, 'b') + ' ' + 'x-y'.replace('-', '+') + ' ' + 'aXbXc'.replaceAll('X', '.'));
OUT('trim ' + JSON.stringify('  a  b \n'.trim()) + ' ' + '  x'.trimStart() + '|' + 'x  '.trimEnd() + '|');
OUT('concat ' + ('foo' + 1 + null + undefined) + ' ' + ''.concat('a', 'b', 3));
OUT('compare ' + ('a' < 'b') + ' ' + ('10' < '9') + ' ' + 'abc'.localeCompare('abd'));
OUT('json ' + JSON.stringify({ s: 'quote " and \\ and \n' }) + ' ' + JSON.parse('{"s":"\\u00e9"}').s.length);
OUT('big ' + (function () { var t = ''; for (var i = 0; i < 1000; i++) t += 'ab'; return t.length + ' ' + t.slice(-1); })());
OUT('interp ' + `a${1 + 1}b${'c'}` + ' ' + String.raw`a\nb`);
OUT('indexOf ' + 'hello'.indexOf('l') + ' ' + 'hello'.lastIndexOf('l') + ' ' + 'hello'.includes('ell') + ' ' + 'abc'.startsWith('ab') + ' ' + 'abc'.endsWith('bc'));
OUT('pad ' + '5'.padStart(3, '0') + ' ' + 'ab'.padEnd(4, '-') + ' ' + 'x'.padStart(1, 'y'));

        </script>
        </body></html>)html");
    js.notify_document_loaded();
    assert(js.eval("window.__r.lines.join('\\n')").to_string() ==
           "len 100000 xx xxxxxx\nrepeat ababab 0 c 98\nunicode 1 2 2 1\ncase STRASSE 2 ǆ\nsplit 4 a-b-c a|b|\nreplace bbb x+y a.b.c\ntrim \"a  b\" x|x|\nconcat foo1nullundefined ab3\ncompare true true -1\njson {\"s\":\"quote \\\" and \\\\ and \\n\"} 1\nbig 2000 b\ninterp a2bc a\\nb\nindexOf 2 3 true true true\npad 005 ab-- x");
}
