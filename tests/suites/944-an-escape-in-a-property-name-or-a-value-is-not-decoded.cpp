// Phase 944, finding 944: an escape in a property name or a value is decoded.
//
// CSS Syntax 3 §4.3.8 consumes an identifier with its escapes decoded, and
// §4.3.6 does the same for a string's source. Both references therefore read
// `\63 olor: red` as the declaration `color: red` and `color: \72 ed` as
// `color: red`, while this engine kept the source text: the name was nobody's
// property, the value was nobody's keyword, and the declaration was dropped as
// if the page had not written it. The probes that fixed the row's inventory
// said where the decode belongs and where it does not: a style attribute, a
// stylesheet rule, a `cssText` write, an attribute set from script and a value
// handed to `setProperty` all decode; a property name handed to `setProperty`
// or `removeProperty` does not (both references refuse the name as written),
// and a quoted string keeps its source (its serialisation is the other half
// of finding 847's cause 2, a different row).
TEST(an_escape_in_a_property_name_or_a_value_is_decoded) {
    using namespace litebird;

    TestPage page;
    page.load("<!DOCTYPE html><body>"
              "<style>#f { \\63 olor: red; } #g { color: \\72 ed; }</style>"
              "<div id=\"f\"></div><div id=\"g\"></div>"
              "</body>");
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            function mk(style) {
                var d = document.createElement('div');
                d.setAttribute('style', style);
                document.body.appendChild(d);
                return d;
            }
            function state(el) {
                var s = el.style;
                return s.cssText + '/' + s.length;
            }

            // A style attribute: the escaped property name, the escaped bare
            // value, and the same name written in another case with its value
            // escaped -- all three are one declaration to the references.
            var a = mk('\\63 olor: red');
            var b = mk('color: \\72 ed');
            var c = mk('COLOR: \\52 ed');
            out.push(state(a), state(b), state(c));
            out.push(a.style.getPropertyValue('color'));
            out.push(c.style.getPropertyValue('COLOR'));
            out.push(getComputedStyle(a).color);
            out.push(getComputedStyle(b).color);
            // The attribute itself keeps the source the page wrote: only the
            // declaration block decodes.
            out.push(a.getAttribute('style'));

            // A custom property's name decodes too, so var() finds it.
            var d = mk('--\\78 : 7px; width: var(--x)');
            out.push(state(d), getComputedStyle(d).width);

            // A quoted string is not decoded by this row: `"\22 x"` stays the
            // source here (the references serialise it as `"\"x"`, finding 847
            // cause 2 -- the row that owns serialisation will change this).
            var e = mk('content: "\\22 x"');
            out.push(state(e));

            // A stylesheet rule, both halves.
            var f = document.getElementById('f');
            var g = document.getElementById('g');
            out.push(getComputedStyle(f).color, getComputedStyle(g).color);

            // A cssText write is a declaration list like any other.
            var w = mk('color: blue');
            w.style.cssText = '\\63 olor: red';
            out.push(state(w));

            // A value handed to setProperty decodes; a property name handed to
            // it does not -- both references take the first and refuse the
            // second, and removeProperty's name is refused the same way.
            var p = mk('color: blue');
            p.style.setProperty('color', '\\72 ed');
            out.push(state(p), p.style.getPropertyValue('color'));
            var q = mk('color: blue');
            q.style.setProperty('\\63 olor', 'green');
            out.push(state(q));
            q.style.removeProperty('\\63 olor');
            out.push(state(q));

            // setAttribute's style is parsed from the attribute it is given.
            var s = document.createElement('div');
            s.setAttribute('style', '\\63 olor: red');
            document.body.appendChild(s);
            out.push(state(s), getComputedStyle(s).color);

            // A grid value keeps its source: GridGrammar reads the escapes
            // itself, which is how `\31st` (the ident `1st`) and `1st` (a
            // number and an ident, invalid) stay distinguishable -- WPT's
            // grid-area-valid takes the first and grid-area-invalid refuses
            // the second.
            var g = mk('grid-column-end: 0');
            g.style['grid-column-end'] = '\\31st';
            out.push(state(g), getComputedStyle(g).gridColumnEnd);
            var h = mk('');
            h.style['grid-column-end'] = '1st';
            out.push(state(h));

            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "color: red;/1"           // a
           "|color: red;/1"          // b
           "|color: red;/1"          // c
           "|red"                    // a's declared value
           "|red"                    // c asked in its written case
           "|rgb(255, 0, 0)"         // a computed
           "|rgb(255, 0, 0)"         // b computed
           "|\\63 olor: red"         // the attribute keeps its source
           "|--x: 7px; width: var(--x);/2|7px"  // the custom property
           "|content: \"\\22 x\";/1" // the string keeps its source
           "|rgb(255, 0, 0)|rgb(255, 0, 0)"     // both rules
           "|color: red;/1"          // cssText write
           "|color: red;/1|red"      // setProperty's value decodes
           "|color: blue;/1"         // setProperty's name does not
           "|color: blue;/1"         // removeProperty's name does not
           "|color: red;/1|rgb(255, 0, 0)"      // setAttribute
           "|grid-column-end: \\31 st;/1|\\31 st"  // the grid value keeps its source
           "|/0");                         // and the literal digit ident is refused
}
