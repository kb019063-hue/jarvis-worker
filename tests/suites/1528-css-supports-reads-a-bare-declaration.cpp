namespace {

/// The rows of a probe's answer, without the raw literal's leading and trailing
/// blank line.
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> out;
    std::string current;
    for (const char c : text) {
        if (c == '\n') {
            out.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) out.push_back(current);
    const auto blank = [](const std::string& line) {
        return line.find_first_not_of(' ') == std::string::npos;
    };
    while (!out.empty() && blank(out.front())) out.erase(out.begin());
    while (!out.empty() && blank(out.back())) out.pop_back();
    return out;
}

/// A JavaScript string literal: backslash, quote and the control characters the
/// case table cannot hold raw.
std::string js_string(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '\\' || c == '"') out += '\\';
        if (c == '\n') {
            out += "\\n";
            continue;
        }
        out += c;
    }
    out += '"';
    return out;
}

} // namespace

// Phase 1528, finding 1528: `CSS.supports`'s one-argument form read only half of
// what CSS Conditional 3 §3 asks it to. The argument is a
// `<supports-condition>`, and when it is not one -- `color: red` is a
// declaration, not a condition -- it is read as a `<declaration>`. Until this
// phase the engine answered `false` for every bare declaration a page wrote
// (`CSS.supports('color: red')`), while the parenthesised condition around the
// same declaration answered `true` (`CSS.supports('(color: red)')`), so a page
// that features a rule and then asks for it took the branch the engine would
// not apply.
//
// The rows below pin both halves. The conditions are the rows they were -- the
// engine's own `@supports` evaluator answers them, and they do not move here --
// and the bare declarations now answer what the grammar says: the property has
// to be one the engine knows (`colour: red` and `bogus: 1` are false), the
// value has to parse (`color: nonsense`, `width: calc(1px + )` and
// `margin: 1px 2px 3px 4px 5px` are false), and the text has to be one
// declaration and nothing else (`color: red;`, `;color: red` and
// `(color: red) extra` are false). A custom property is always a declaration —
// `--x: whatever` and `--x:` are true, and `--x` alone declares nothing — and
// a comment is not a token boundary the declaration fails on
// (`margin: 1px/*c*/2px` is true). `content: "a;b"` is true because the `;` is
// inside a string.
//
// `text-decoration-skip-ink` is absent from the engine altogether, so
// `text-decoration-skip-ink: auto` is false here and true in Chromium 158: that
// is the property, not this form, and it stays open in
// docs/tasks/1423-three-text-properties-keep-what-they-are-given.md.
TEST(css_supports_reads_a_bare_declaration) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><body><div id=a></div></body></html>");
    JsInterpreter& js = page.js;

    static const std::vector<std::string> cases = {
        "color: red",
        "color:red",
        "COLOR: red",
        "Color: Red",
        "color: nonsense",
        "colour: red",
        "color",
        "color:",
        ": red",
        "",
        " ",
        "color: red;",
        "color: red ;",
        ";color: red",
        "margin: 1px 2px",
        "margin: 1px 2px 3px",
        "margin: 1px 2px 3px 4px 5px",
        "display: grid",
        "display: nonsense",
        "display: var(--x)",
        "--x: whatever",
        "--x:",
        "--x: ",
        "--x",
        "width: calc(1px + 2px)",
        "width: calc(1px + )",
        "width: 10px",
        "width: bogus",
        "text-decoration-style: wavy",
        "text-decoration-style: red",
        "text-underline-position: under left",
        "text-overflow: ellipsis",
        "text-overflow: clip",
        "text-decoration-skip-ink: auto",
        "font-variant: small-caps",
        "font-variant-ligatures: none",
        "zoom: 2",
        "zoom: normal",
        "bogus: 1",
        "-webkit-unknown-thing: 1",
        "size: a4",
        "-webkit-box-flex: 1",
        "(color: red)",
        "(color: nonsense)",
        "not (color: red)",
        "not (color: nonsense)",
        "(color: red) and (width: 1px)",
        "(color: red) or (bogus: 1)",
        "(display: grid) and (not (color: bogus))",
        "(bogus: 1)",
        "(color: red",
        "color: red)",
        "(color: red) extra",
        "color: rgb(1 2 3)",
        "color: #ff0000",
        "color: rgb(1, 2)",
        "content: \"a;b\"",
        "content: 'a;b'",
        "margin: 1px/*c*/2px",
        "color: red /*c*/",
        "background: url(a.png)",
        "color: red !important",
        "transform: none",
        "transition: all 1s",
        "contain: layout",
        "user-select: none",
        "cursor: pointer",
        "all: initial",
        "pointer-events: none"
    };

    std::string script = "(function () {\n  var cases = [";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        if (i) script += ", ";
        script += js_string(cases[i]);
    }
    script += "];\n  var out = [];\n  for (var i = 0; i < cases.length; i++) {\n"
              "    out.push(JSON.stringify(cases[i]) + \"=\" + CSS.supports(cases[i]));\n"
              "  }\n  return out.join('\\n');\n})()";

    const std::string expected = R"LINES(
"color: red"=true
"color:red"=true
"COLOR: red"=true
"Color: Red"=true
"color: nonsense"=false
"colour: red"=false
"color"=false
"color:"=false
": red"=false
""=false
" "=false
"color: red;"=false
"color: red ;"=false
";color: red"=false
"margin: 1px 2px"=true
"margin: 1px 2px 3px"=true
"margin: 1px 2px 3px 4px 5px"=false
"display: grid"=true
"display: nonsense"=false
"display: var(--x)"=true
"--x: whatever"=true
"--x:"=true
"--x: "=true
"--x"=false
"width: calc(1px + 2px)"=true
"width: calc(1px + )"=false
"width: 10px"=true
"width: bogus"=false
"text-decoration-style: wavy"=true
"text-decoration-style: red"=false
"text-underline-position: under left"=true
"text-overflow: ellipsis"=true
"text-overflow: clip"=true
"text-decoration-skip-ink: auto"=false
"font-variant: small-caps"=true
"font-variant-ligatures: none"=true
"zoom: 2"=true
"zoom: normal"=true
"bogus: 1"=false
"-webkit-unknown-thing: 1"=false
"size: a4"=true
"-webkit-box-flex: 1"=true
"(color: red)"=true
"(color: nonsense)"=false
"not (color: red)"=false
"not (color: nonsense)"=true
"(color: red) and (width: 1px)"=true
"(color: red) or (bogus: 1)"=true
"(display: grid) and (not (color: bogus))"=true
"(bogus: 1)"=false
"(color: red"=false
"color: red)"=false
"(color: red) extra"=false
"color: rgb(1 2 3)"=true
"color: #ff0000"=true
"color: rgb(1, 2)"=false
"content: \"a;b\""=true
"content: 'a;b'"=true
"margin: 1px/*c*/2px"=true
"color: red /*c*/"=true
"background: url(a.png)"=true
"color: red !important"=true
"transform: none"=true
"transition: all 1s"=true
"contain: layout"=true
"user-select: none"=true
"cursor: pointer"=true
"all: initial"=true
"pointer-events: none"=true
)LINES";

    const std::string got_text = js.eval(script).to_string();
    const std::vector<std::string> got = split_lines(got_text);
    const std::vector<std::string> want = split_lines(expected);
    bool ok = got.size() == want.size();
    if (!ok) {
        std::cerr << "CSS.supports suite: " << got.size() << " rows, want " << want.size() << "\n";
    }
    int shown = 0;
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "CSS.supports suite: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }
    assert(ok);
}
