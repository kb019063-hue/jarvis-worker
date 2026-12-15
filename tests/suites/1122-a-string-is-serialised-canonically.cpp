// Phase 1122, finding 1122: a string in a declaration is serialised the
// way CSSOM §6.2 writes it — escapes decoded, double quotes, a bad string
// stopping the list where Chromium 158 stops it — and every other grammar
// the probes covered keeps its strings as written.
TEST(a_string_is_serialised_canonically) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, expected) {
            if (String(got) !== String(expected)) failures.push(label + ': [' + got + '] != [' + expected + ']');
        }
        function read(css) {
            var d = document.createElement('div');
            d.setAttribute('style', css);
            return d.style.cssText;
        }
        // A mixed content value is kept as written; two adjacent strings
        // are each canonicalised.
        eq('mixed dq', read('content: "a" attr(x) "b"'), 'content: "a" attr(x) "b";');
        eq('mixed sq', read("content: 'a' attr(x) 'b'"), "content: 'a' attr(x) 'b';");
        eq('mixed esc', read('content: "a\\22 b" attr(x)'), 'content: "a\\22 b" attr(x);');
        eq('adjacent', read("content: 'a\\27 b' 'c'"), 'content: "a\'b" "c";');
        eq('control', read('content: "a\\a b"'), 'content: "a\\a b";');
        // font-family: the string is the name it spells, bare when the
        // name is an identifier, quoted when it is not.
        eq('fam sq', read("font-family: 'Arial', sans-serif"), 'font-family: Arial, sans-serif;');
        eq('fam esc', read('font-family: "Ar\\69 al"'), 'font-family: Arial;');
        eq('fam times', read("font-family: Arial, 'Times New Roman'"),
           'font-family: Arial, "Times New Roman";');
        eq('fam spaces', read('font-family: "A B", \'C D\', serif'),
           'font-family: "A B", "C D", serif;');
        eq('fam nonascii', read("font-family: 'Mémoire', serif"),
           'font-family: Mémoire, serif;');
        // The bare word would mean something else where it names a generic
        // family, a CSS-wide keyword or `default`, or is a dashed
        // identifier: the quotes stay (Chromium 158).
        eq('fam generic', read('font-family: "sans-serif"'), 'font-family: "sans-serif";');
        eq('fam generic sq', read("font-family: 'serif'"), 'font-family: "serif";');
        eq('fam wide', read("font-family: 'inherit'"), 'font-family: "inherit";');
        eq('fam default', read("font-family: 'DEFAULT'"), 'font-family: "DEFAULT";');
        eq('fam dashed', read("font-family: '--a'"), 'font-family: "--a";');
        // A lone hyphen, or a hyphen and then a digit, is no identifier
        // (Chromium 158; Lander's second trial, 15 December).
        eq('fam hyphen digit', read("font-family: '-1'"), 'font-family: "-1";');
        eq('fam hyphen', read("font-family: '-'"), 'font-family: "-";');
        eq('font generic', read("font: 12px 'serif'"), 'font: 12px "serif";');
        eq('fam keyword', read('font-family: inherit'), 'font-family: inherit;');
        // The font shorthand takes the same rule for its families.
        eq('font sq', read("font: 12px 'Arial', sans-serif"), 'font: 12px Arial, sans-serif;');
        eq('font bold', read("font: bold 12px 'Arial'"), 'font: bold 12px Arial;');
        eq('font slash', read('font: 12px/1.2 Arial'), 'font: 12px / 1.2 Arial;');
        // quotes: escapes are the characters they spell.
        eq('quotes esc', read('quotes: "\\2018" "\\2019"'), 'quotes: "\u2018" "\u2019";');
        eq('quotes esc sq', read("quotes: '\\2018' '\\2019'"), 'quotes: "\u2018" "\u2019";');
        eq('quotes kept', read('quotes: "<<" ">>"'), 'quotes: "<<" ">>";');
        eq('quotes none', read('quotes: none'), 'quotes: none;');
        // grid-template-areas: the string is read whole, escapes decoded.
        eq('grid sq', read("grid-template-areas: 'a b' 'c d'"),
           'grid-template-areas: "a b" "c d";');
        eq('grid esc', read('grid-template-areas: "a\\31 b"'), 'grid-template-areas: "a1b";');
        // A url() is written with double quotes; an escaped `)` is part of
        // the address and does not end it.
        eq('url sq', read("background: url('x.png')"), 'background: url("x.png");');
        eq('url bare', read('background: url(x.png)'), 'background: url("x.png");');
        eq('url dq', read('background: url("x.png")'), 'background: url("x.png");');
        eq('url esc', read('background: url(x\\).png)'), 'background: url("x).png");');
        eq('url data', read('background: url(data:image/png;base64,AA)'),
           'background: url("data:image/png;base64,AA");');
        eq('url space', read('background: url( "sp ace.png" )'), 'background: url("sp ace.png");');
        eq('list url', read("list-style-image: url('i.png')"), 'list-style-image: url("i.png");');
        eq('cursor url', read("cursor: url('a.cur'), auto"), 'cursor: url("a.cur"), auto;');
        eq('cursor url esc', read('cursor: url(x\\).png), auto'),
           'cursor: url("x).png"), auto;');
        // A raw newline inside a string ends it; the declaration is
        // invalid and so is every one after it, while the ones before
        // survive. A newline between declarations is ordinary whitespace.
        eq('nl first', read('content: "a' + '\n' + 'b"'), '');
        eq('nl first semicolon', read('content: "a' + '\n' + 'b"; color: red'), '');
        eq('nl after color', read('color: red; content: "a' + '\n' + 'b"'), 'color: red;');
        eq('nl kills the rest', read('color: red; content: "a' + '\n' + 'b"; background: blue'),
           'color: red;');
        eq('nl between decls', read('color: red;' + '\n' + 'background: blue'),
           'color: red; background: blue;');
        eq('nl fam', read('font-family: "a' + '\n' + 'b"'), '');
        eq('nl custom', read('--x: "a' + '\n' + 'b"'), '');
        // The declaration is bad up to the next `;` outside a string, and
        // the list goes on after it — unless the `;` itself is swallowed
        // by a string the recovery opens.
        eq('nl to semicolon', read('content: "a' + '\n' + 'b; color: red'), 'color: red;');
        eq('nl segment', read('content: "a' + '\n' + '" "; color: red'), 'color: red;');
        eq('nl keeps width', read('color: red; content: "a' + '\n' + 'b; width: 1px'),
           'color: red; width: 1px;');
        eq('nl swallows', read('content: "a' + '\n' + 'b"; color: red'), '');
        // An EOF-closed string keeps its trailing whitespace; a plain or
        // backslash-ended one has none to keep.
        eq('eof space', read('content: "x '), 'content: "x ";');
        eq('eof plain', read('content: "x'), 'content: "x";');
        eq('eof bs', read('content: "x\\'), 'content: "x";');
        // A custom property keeps its text and is trimmed: the whitespace
        // an EOF-closed string holds is content for `content`, not here.
        eq('custom eof space', read('--x: "x '), '--x: "x;');
        // A custom property and a var() keep their contents as written.
        eq('custom sq', read("--x: 'a'"), "--x: 'a';");
        eq('custom esc', read('--x: "a" \\22 b'), '--x: "a" \\22 b;');
        eq('var', read('width: var(--x)'), 'width: var(--x);');
        eq('var fb', read("width: var(--x, '3px')"), "width: var(--x, '3px');");
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    assert(failures.empty());
}
