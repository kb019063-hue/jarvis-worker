// Phase 1423, finding 1423: three text properties kept whatever value they were
// handed, and answered no to every value they were asked about.
//
// `text-decoration-style` (CSS Text Decoration 3 §2.3), `text-underline-position`
// (CSS Text Decoration 4 §2.3) and `text-overflow` (CSS Overflow 3 §5.1) had no
// grammar in the CSSOM's property table, so a declaration of any text was a
// declaration: `text-decoration-style: red`, `text-underline-position: 0` and
// `text-overflow: clip ellipsis` all read back where Chromium 158 refuses them.
// `text-underline-position: left under` was kept in the order it was written,
// where the browser serializes `under left`.
//
// The oracle is Chromium 158.0.0, measured through `tools/watch/chrome.sh` on
// 25 December 2026: every expected line below is its answer to the same page,
// and the suite fails on the pre-change tree.
TEST(three_text_properties_keep_whatever_value_they_are_handed) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    page.js.load_page("<!doctype html><html><body></body></html>");
    page.js.notify_document_loaded();

    js.eval(R"JS(
        function probe(prop, values) {
            var d = document.createElement('div');
            document.body.appendChild(d);
            var s = d.style, out = [];
            for (var i = 0; i < values.length; i++) {
                s.setProperty(prop, '');
                s.setProperty(prop, values[i]);
                out.push(values[i] + '=>' + s.getPropertyValue(prop));
            }
            return out.join(' | ');
        }
        function styles() {
            return [
                probe('text-decoration-style', ['solid', 'double', 'dotted', 'dashed', 'wavy', 'WAVY',
                                                'none', 'red', '2px', 'solid dashed']),
                probe('text-underline-position', ['auto', 'from-font', 'under', 'left', 'right', 'under left',
                                                  'left under', 'under right', 'right under', 'under under',
                                                  'left right', 'right left', 'under left right', 'from-font under',
                                                  '0', '2px', 'red', 'under 2px']),
                probe('text-overflow', ['clip', 'ellipsis', 'ELLIPSIS', '"x"', '"..."', 'clip ellipsis',
                                        'ellipsis ellipsis', 'clip clip', '"x" "y"', '"x" clip',
                                        'clip clip clip', '2px', 'red'])
            ].join('\n');
        }
        // A refused declaration leaves the value the property had, and a
        // stylesheet drops the declaration so the property keeps its initial.
        function kept() {
            var d = document.createElement('div');
            document.body.appendChild(d);
            d.style.textOverflow = 'ellipsis';
            d.style.textOverflow = 'red';
            d.style.textUnderlinePosition = 'under';
            d.style.textUnderlinePosition = 'left';
            d.style.textDecorationStyle = 'dashed';
            d.style.textDecorationStyle = 'red';
            return d.style.textOverflow + ' ' + d.style.textUnderlinePosition + ' ' +
                   d.style.textDecorationStyle;
        }
        function sheet() {
            var st = document.createElement('style');
            st.textContent =
                '#r-b{text-decoration-style:red;text-underline-position:0;text-overflow:clip ellipsis}' +
                '#r-c{text-underline-position:right under;text-decoration-style:WAVY;text-overflow:"..."}';
            document.head.appendChild(st);
            var b = document.createElement('div');
            b.id = 'r-b';
            b.textContent = 'x';
            document.body.appendChild(b);
            var c = document.createElement('div');
            c.id = 'r-c';
            c.textContent = 'y';
            document.body.appendChild(c);
            function read(id) {
                var cs = getComputedStyle(document.getElementById(id));
                return cs.getPropertyValue('text-decoration-style') + ' ' +
                       cs.getPropertyValue('text-underline-position') + ' ' +
                       cs.getPropertyValue('text-overflow');
            }
            return read('r-b') + '\n' + read('r-c');
        }
        function supports() {
            return [['text-decoration-style', 'wavy'], ['text-decoration-style', 'red'],
                    ['text-underline-position', 'under right'], ['text-underline-position', 'left'],
                    ['text-underline-position', 'red'], ['text-overflow', 'ellipsis'],
                    ['text-overflow', 'clip ellipsis']]
                .map(function (p) { return p[0] + ':' + p[1] + '=' + CSS.supports(p[0], p[1]); })
                .join(' ');
        }
    )JS");

    // A — the five styles, case-insensitively, and nothing else.
    assert(js.eval("styles()").to_string() ==
           "solid=>solid | double=>double | dotted=>dotted | dashed=>dashed | wavy=>wavy | WAVY=>wavy | "
           "none=> | red=> | 2px=> | solid dashed=>\n"
           // B — `under` beside one of `left`/`right`, in either order, with the
           // browser's `under left` / `under right` serialization; `left right`,
           // a repeated word and a third word are no value.
           "auto=>auto | from-font=>from-font | under=>under | left=>left | right=>right | "
           "under left=>under left | left under=>under left | under right=>under right | "
           "right under=>under right | under under=> | left right=> | right left=> | "
           "under left right=> | from-font under=> | 0=> | 2px=> | red=> | under 2px=>\n"
           // C — one of `clip`, `ellipsis` or one string, and no second value.
           "clip=>clip | ellipsis=>ellipsis | ELLIPSIS=>ellipsis | \"x\"=>\"x\" | \"...\"=>\"...\" | "
           "clip ellipsis=> | ellipsis ellipsis=> | clip clip=> | \"x\" \"y\"=> | \"x\" clip=> | "
           "clip clip clip=> | 2px=> | red=>");

    // A value a page is refused keeps the one before it.
    assert(js.eval("kept()").to_string() == "ellipsis left dashed");

    // In a stylesheet the declaration is dropped: the initials are `solid`,
    // `auto` and `clip`; the valid ones are kept, in the browser's spelling.
    assert(js.eval("sheet()").to_string() == "solid auto clip\nwavy under right \"...\"");

    // And `CSS.supports` answers for the same grammars.
    assert(js.eval("supports()").to_string() ==
           "text-decoration-style:wavy=true text-decoration-style:red=false "
           "text-underline-position:under right=true text-underline-position:left=true "
           "text-underline-position:red=false text-overflow:ellipsis=true "
           "text-overflow:clip ellipsis=false");
}
