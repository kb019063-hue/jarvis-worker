// Phase 1721, finding 1721: a custom property whose value holds braces
// keeps its rule — including braces inside an unquoted `url(...)` and an
// escaped brace. Measured in Chromium 158.0.0.0 (`tools/watch/chrome.sh`)
// against this engine on 31 December 2026, one rule per page to keep the
// recovery cascades apart:
//
//   --x: url(a{b);   Chromium: the rule lives (40px box, blue, --x reads
//                    back `url(a{b)`); here: the whole rule was lost —
//                    the value scan counted the `{` inside the url's
//                    parentheses as a block opener, so no `;` ever ended
//                    the declaration and every declaration after it went
//                    with it. The script-facing sheet reader agreed in
//                    the loss: its bracket stack took the url's `{` for a
//                    block and the `)` for a mismatched closer.
//   --x: \{;         Chromium: kept, and the declarations after it apply;
//                    here: layout lost them (the escape was read as a
//                    block opener), while `getComputedStyle` read it
//                    right — the two cascades disagreed, the shape the
//                    1120 file recorded for balanced braces, which since
//                    Phase 1453 both parsers do read whole.
//
// One readback is left open, named in finding 1721: `--x: url(a(b)`
// reads back empty in Chromium (the bad-url token serialises to nothing)
// and as its source text here; the box and the declarations after it
// agree, which is what this suite asserts for that case.
//
// The neighbours delimit it: a balanced block, braces in strings, an
// empty block and a `;` in a string were already read whole by both
// parsers; a `{` in a bare parenthesised value and a lone `}` still lose
// their rule in Chromium and here (the last case below, kept last in the
// sheet because Chromium's recovery eats what follows it).
TEST(a_custom_property_whose_value_holds_braces_keeps_its_rule) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0 }
#a { --x: url(a{b); width: 40px; height: 40px; background: blue }
#b { --x: url({); width: 40px; height: 40px; background: blue }
#c { --x: \{; width: 40px; height: 40px; background: blue }
#d { background: blue url(a{b); width: 40px; height: 40px }
#e { --x: url(a[b); width: 40px; height: 40px; background: blue }
#f { --x: url(a(b); width: 40px; height: 40px; background: blue }
#g { --x: url(a\)b); width: 40px; height: 40px; background: blue }
#h { content: \{; width: 40px; height: 40px; background: blue }
#j .c { width: 10px; height: 10px; background: url(a{b) red }
#j { width: 40px; height: 40px; background: blue }
#k { width: 40px; height: 40px; background: blue; @media (min-width: 1px) { background: url(a{b) red } }
#l { --x: { a: b }; width: 40px; height: 40px; background: blue }
#m { --x: "{}"; width: 40px; height: 40px; background: blue }
#n { --x: (a{b); width: 40px; height: 40px; background: blue }
</style>
<div id="a"></div><div id="b"></div><div id="c"></div><div id="d"></div><div id="e"></div><div id="f"></div><div id="g"></div><div id="h"></div>
<div id="j"><div class="c" id="jc"></div></div>
<div id="k"></div><div id="l"></div><div id="m"></div><div id="n"></div>
<div id="i" style="--x: url(a{b); width: 40px; height: 40px; background: blue"></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var out = [];
  ['a','b','c','d','e','f','g','h','jc','j','k','l','m','n','i'].forEach(function (id) {
    var el = document.getElementById(id);
    var r = el.getBoundingClientRect();
    var cs = getComputedStyle(el);
    out.push(id + ':' + r.width + 'x' + r.height + ' ' + cs.backgroundColor + ' ' + cs.width + ' ' + cs.getPropertyValue('--x'));
  });
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto line = [&](const char* id) -> std::string {
        const std::string prefix = std::string(id) + ":";
        std::size_t at = 0;
        while (at < got.size()) {
            std::size_t end = got.find('\n', at);
            std::string row = got.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (row.compare(0, prefix.size(), prefix) == 0) return row;
            if (end == std::string::npos) break;
            at = end + 1;
        }
        assert(false && "missing test row");
        return {};
    };

    const std::string blue = "rgb(0, 0, 255)";

    // The defect: braces an unquoted url( token holds, and an escaped brace.
    assert(line("a") == "a:40x40 " + blue + " 40px url(a{b)");
    assert(line("b") == "b:40x40 " + blue + " 40px url({)");
    assert(line("c") == "c:40x40 " + blue + " 40px \\{");
    assert(line("d") == "d:40x40 " + blue + " 40px ");
    assert(line("e") == "e:40x40 " + blue + " 40px url(a[b)");
    // `url(a(b)`: the inner `(` ends the url token at the first `)` in
    // Chromium, so the declarations after it live there and here; its
    // --x readback is empty there (a bad-url token serialises to nothing)
    // where this engine still answers the source text — asserted on the
    // box and the width only, the readback named open in the finding.
    assert(line("f").compare(0, std::string("f:40x40 " + blue + " 40px").size(),
                             "f:40x40 " + blue + " 40px") == 0);
    assert(line("g") == "g:40x40 " + blue + " 40px url(a\\)b)");
    assert(line("h") == "h:40x40 " + blue + " 40px ");
    assert(line("i") == "i:40x40 " + blue + " 40px url(a{b)");

    // The same brace inside a nested rule and a nested at-rule.
    assert(line("jc") == "jc:10x10 rgb(255, 0, 0) 10px ");
    assert(line("j") == "j:40x40 " + blue + " 40px ");
    assert(line("k") == "k:40x40 rgb(255, 0, 0) 40px ");

    // Controls both parsers already read whole.
    assert(line("l") == "l:40x40 " + blue + " 40px { a: b }");
    assert(line("m") == "m:40x40 " + blue + " 40px \"{}\"");

    // The neighbour Chromium also drops: a `{` in a bare parenthesised
    // value loses its rule (and, kept last, nothing after it to lose).
    // Its width is the viewport's, so the drop is read off the height.
    assert(line("n").find("x0 rgba(0, 0, 0, 0) ") != std::string::npos &&
           line("n").compare(2, 2, "40") != 0);
}
