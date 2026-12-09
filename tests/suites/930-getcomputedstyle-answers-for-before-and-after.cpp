// Phase 930, finding 930: `getComputedStyle(el, "::before")` and
// `getComputedStyle(el, "::after")` answer the computed style of the
// generated pseudo-element, with the element as its originating element
// (CSSOM 1 §7).
//
// The oracle is Chromium 158.0.8127.0 and jsdom 31.0.0, measured on 8 December
// 2026 with the two installs `make diff-selectors` uses (`build/jsdom`,
// `build/reference`): every expected answer below is one both give, with three
// exceptions, named where they are: the `@container` rule of part 8, which
// jsdom does not evaluate at all; a name with no colon in part 6, which
// Chromium 158 takes for the box and jsdom 31 does not; the
// `CSSStyleDeclaration` of part 1, whose prototype jsdom 31 does not give;
// and what parts 13 to 16 ask of a laid-out box -- its sizes and the display
// of an item -- which is Chromium 158's alone: jsdom 31 does not lay a page
// out, and does not blockify a pseudo-element.
// The generated box's own cascade, which no script could ask for before this
// phase, is held as well: `resolve_pseudo_element`, which the layout asks for
// the style of the box it generates, has to pick the same rule.
TEST(getcomputedstyle_answers_for_before_and_after) {
    using namespace litebird;

    int wrong = 0;
    int asked = 0;
    int sizes = 0;
    const auto check = [&](const std::string& what, const std::string& got, const std::string& want) {
        ++asked;
        if (got != want) {
            std::cerr << "generated content: " << what << ": got " << got << ", want " << want << "\n";
            ++wrong;
        }
    };

    struct Question {
        const char* what;
        const char* js;
        const char* want;
    };
    // `cs(id)` is the element's own computed style, `cs(id, name)` the computed
    // style of the pseudo-element `name` names.
    const char* const HELPERS =
        "var cs = function(id, p) { return p === undefined ? getComputedStyle(document.getElementById(id))"
        " : getComputedStyle(document.getElementById(id), p); };"
        "var sel = function(s) { try { return 'ok:' + document.querySelectorAll(s).length; }"
        " catch (e) { return 'THREW:' + e.name; } };"
        "var mt = function(s) { try { return 'ok:' + document.getElementById('x').matches(s); }"
        " catch (e) { return 'THREW:' + e.name; } };";
    // A page and its questions: each answer is read from the page itself.
    const auto run = [&](const std::string& name, const std::string& html, const std::vector<Question>& questions) {
        TestPage page;
        page.js.load_page(html);
        page.js.notify_document_loaded();
        page.js.eval(HELPERS);
        for (const auto& q : questions) check(name + ": " + q.what, page.js.eval(q.js).to_string(), q.want);
    };

    // Part 1: the page of the task row. `:is(#x)::before` is (1,0,0) with
    // its pseudo-element, as `#x::before` is, and the later rule wins; the
    // element's own colour is the element's, and what the box does not
    // declare it takes from the element.
    run("task",
        R"HTML(<!doctype html><style>:is(#x)::before{content:"x";color:rgb(1,1,1)} #x{color:rgb(4,4,4)}</style>)HTML"
        R"HTML(<p id=x class="a b">t</p>)HTML",
        {
            {"::before color", "cs('x','::before').color", "rgb(1, 1, 1)"},
            {"::before content", "cs('x','::before').content", "\"x\""},
            {"::before getPropertyValue(color)", "cs('x','::before').getPropertyValue('color')", "rgb(1, 1, 1)"},
            {"::before getPropertyValue(content)", "cs('x','::before').getPropertyValue('content')", "\"x\""},
            {"::after color", "cs('x','::after').color", "rgb(4, 4, 4)"},
            {"::after content", "cs('x','::after').content", "none"},
            {"::after display", "cs('x','::after').display", "inline"},
            {"the element's own color", "cs('x').color", "rgb(4, 4, 4)"},
            {"the element's own content", "cs('x').content", "normal"},
            {"the element's own display", "cs('x').display", "block"},
            {"a new object each call",
             "String(getComputedStyle(document.getElementById('x'),'::before') ==="
             " getComputedStyle(document.getElementById('x'),'::before'))",
             "false"},
            // CSSOM 1 §7: a `CSSStyleDeclaration`, as Chromium 158 gives
            // it; jsdom 31 answers `no`, an object of another prototype.
            {"a CSSStyleDeclaration",
             "Object.getPrototypeOf(cs('x','::before')) === CSSStyleDeclaration.prototype ? 'yes' : 'no'", "yes"},
            {"read-only",
             "(function(){ try { cs('x','::before').color = 'red'; return 'wrote'; } catch (e) { return e.name; } })()",
             "NoModificationAllowedError"},
        });

    // Part 2: what the generated box inherits, and what it does not. An
    // inherited property with no declaration of the box's own is the
    // element's computed value -- the style attribute's included -- and a
    // length in `em` is against the box's own font size, which is itself
    // relative to the element's. `inherit` is the element's value, `initial`
    // the initial one, and `display` is `inline` until a rule says otherwise.
    run("inherit",
        R"HTML(<!doctype html><style>)HTML"
        R"HTML(#x{color:rgb(4,4,4);font-size:20px;font-family:serif;--c:rgb(9,9,9);text-align:center;direction:rtl})HTML"
        R"HTML(#x::before{content:"x"})HTML"
        R"HTML(#y{font-size:20px}#y::before{content:"x";font-size:2em;width:3em;margin-left:1em;padding-left:50%})HTML"
        R"HTML(#z{font-size:20px}#z::before{content:"x";display:block;font-size:2em;width:3em;height:2em;margin-left:1em})HTML"
        R"HTML(#w{font-size:20px;color:rgb(5,5,5)}#w::before{content:"x";font-size:2em;width:3em})HTML"
        R"HTML(#v::before{content:"x";color:inherit;font-size:inherit;text-align:inherit})HTML"
        R"HTML(#u::before{content:"x";color:initial;text-align:initial;width:initial})HTML"
        R"HTML(</style><p id=x>t</p><p id=y>t</p><p id=z>t</p><p id=w>t</p><p id=v>t</p><p id=u>t</p>)HTML",
        {
            {"color", "cs('x','::before').color", "rgb(4, 4, 4)"},
            {"font-size", "cs('x','::before').fontSize", "20px"},
            {"font-family", "cs('x','::before').fontFamily", "serif"},
            {"text-align", "cs('x','::before').textAlign", "center"},
            {"direction", "cs('x','::before').direction", "rtl"},
            {"content", "cs('x','::before').content", "\"x\""},
            {"display", "cs('x','::before').display", "inline"},
            {"a custom property", "cs('x','::before').getPropertyValue('--c')", "rgb(9,9,9)"},
            {"font-size: 2em under 20px", "cs('y','::before').fontSize", "40px"},
            {"width: 3em", "cs('y','::before').width", "120px"},
            {"height", "cs('y','::before').height", "auto"},
            {"margin-left: 1em", "cs('y','::before').marginLeft", "40px"},
            {"padding-left: 50%", "cs('y','::before').paddingLeft", "50%"},
            {"display", "cs('y','::before').display", "inline"},
            {"display: block", "cs('z','::before').display", "block"},
            {"width: 3em of a block", "cs('z','::before').width", "120px"},
            {"height: 2em of a block", "cs('z','::before').height", "80px"},
            {"margin-left: 1em of a block", "cs('z','::before').marginLeft", "40px"},
            {"font-size: 2em under 20px and a colour", "cs('w','::before').fontSize", "40px"},
            {"width: 3em under a colour", "cs('w','::before').width", "120px"},
            {"a colour the box inherits", "cs('w','::before').color", "rgb(5, 5, 5)"},
            {"color: inherit", "cs('v','::before').color", "rgb(0, 0, 0)"},
            {"font-size: inherit", "cs('v','::before').fontSize", "16px"},
            {"text-align: inherit", "cs('v','::before').textAlign", "start"},
            {"color: initial", "cs('u','::before').color", "rgb(0, 0, 0)"},
            {"text-align: initial", "cs('u','::before').textAlign", "start"},
            {"width: initial", "cs('u','::before').width", "auto"},
            {"display with no rule", "cs('u','::before').display", "inline"},
        });

    // Part 3: what the box's cascade takes, and what it does not. Only a
    // selector that names the pseudo-element styles it: not the element's own
    // rule, not its style attribute, not the `content` of the style
    // attribute. The style attribute's inherited values are the box's.
    run("cascade",
        R"HTML(<!doctype html><style>#x::before{content:"x"} p::before{color:rgb(1,1,1)})HTML"
        R"HTML(#k::before{content:"x";font-weight:bolder}#m::before{content:"x";font-size:150%}</style>)HTML"
        R"HTML(<p id=x style="color:rgb(4,4,4);font-size:30px">t</p>)HTML"
        R"HTML(<p id=y style="content:'q';color:rgb(5,5,5)">t</p>)HTML"
        R"HTML(<p id=z style="color:rgb(6,6,6)">t</p>)HTML"
        R"HTML(<p id=k style="font-weight:700">t</p><p id=m style="font-size:20px">t</p>)HTML",
        {
            {"the style attribute does not colour the box", "cs('x','::before').color", "rgb(1, 1, 1)"},
            {"the font size of the style attribute is inherited", "cs('x','::before').fontSize", "30px"},
            {"the content of the style attribute is not the box's", "cs('y','::before').content", "none"},
            {"the colour of the style attribute is not the box's", "cs('y','::before').color", "rgb(1, 1, 1)"},
            {"a box with no rule of its own", "cs('z','::before').content", "none"},
            {"a rule that does not name the box", "cs('z','::before').color", "rgb(1, 1, 1)"},
            {"font-weight: bolder under the style attribute's 700", "cs('k','::before').fontWeight", "900"},
            {"font-size: 150% under the style attribute's 20px", "cs('m','::before').fontSize", "30px"},
        });
    run("bolder",
        R"HTML(<!doctype html><style>#k{font-weight:700}#k::before{content:"x";font-weight:bolder})HTML"
        R"HTML(#l{font-weight:700}#l::before{content:"x";font-weight:lighter})HTML"
        R"HTML(#m{font-weight:400}#m::before{content:"x";font-weight:bolder})HTML"
        R"HTML(#n{font-weight:400}#n::before{content:"x";font-weight:lighter})HTML"
        R"HTML(#o{font-weight:900}#o::before{content:"x";font-weight:bolder})HTML"
        R"HTML(</style><p id=k>t</p><p id=l>t</p><p id=m>t</p><p id=n>t</p><p id=o>t</p>)HTML",
        {
            {"bolder under 700", "cs('k','::before').fontWeight", "900"},
            {"lighter under 700", "cs('l','::before').fontWeight", "400"},
            {"bolder under 400", "cs('m','::before').fontWeight", "700"},
            {"lighter under 400", "cs('n','::before').fontWeight", "100"},
            {"bolder under 900", "cs('o','::before').fontWeight", "900"},
        });

    // Part 4: the state of the originating element. A box is answered for an
    // element that is not displayed, for a replaced element and for a line
    // break, as the two references answer for each; an element outside the
    // document has no computed style at all, and neither has its box.
    run("state",
        R"HTML(<!doctype html><style>)HTML"
        R"HTML(p::before{content:"x";color:rgb(1,1,1)}img::before{content:"x";color:rgb(1,1,1)})HTML"
        R"HTML(input::before{content:"x";color:rgb(1,1,1)}br::before{content:"x";color:rgb(1,1,1)})HTML"
        R"HTML(span::before{content:"x";color:rgb(1,1,1)}#n{display:none})HTML"
        R"HTML(</style><p id=a>t</p><p id=n>t</p><img id=i src="data:image/gif;base64,R0lGODlhAQABAAAAACw=">)HTML"
        R"HTML(<input id=t><br id=b><span id=s>t</span>)HTML",
        {
            {"a paragraph: color", "cs('a','::before').color", "rgb(1, 1, 1)"},
            {"a paragraph: content", "cs('a','::before').content", "\"x\""},
            {"a paragraph: display", "cs('a','::before').display", "inline"},
            {"an element that is not displayed: color", "cs('n','::before').color", "rgb(1, 1, 1)"},
            {"an element that is not displayed: display", "cs('n','::before').display", "inline"},
            {"a replaced element: color", "cs('i','::before').color", "rgb(1, 1, 1)"},
            {"a replaced element: display", "cs('i','::before').display", "inline"},
            {"an input: color", "cs('t','::before').color", "rgb(1, 1, 1)"},
            {"a line break: content", "cs('b','::before').content", "\"x\""},
            {"an inline element: display", "cs('s','::before').display", "inline"},
            {"an element outside the document: the box's color",
             "(function(){ var d = document.createElement('p'); return getComputedStyle(d,'::before').color; })()", ""},
            {"an element outside the document: the box's content",
             "(function(){ var d = document.createElement('p'); return getComputedStyle(d,'::before').content; })()", ""},
            {"an element outside the document: its own color",
             "(function(){ var d = document.createElement('p'); return getComputedStyle(d).color; })()", ""},
            {"an element put into the document",
             "(function(){ var d = document.createElement('p'); d.id = 'd'; document.body.appendChild(d);"
             " return getComputedStyle(d,'::before').color + ' ' + getComputedStyle(d,'::before').content; })()",
             "rgb(1, 1, 1) \"x\""},
        });

    // Part 5: `content`. `normal` computes to `none` on a generated box (CSS
    // Generated Content 3 §1), and so do `inherit` from an element with no
    // content of its own, `initial`, `unset` and `revert`; any other value
    // reads back as it was declared. (`attr()`, `var()`, a single-quoted
    // string, an escape and two strings in a row are not here: the reader
    // answers the declared text for those, as it does for an element's own
    // `content`.)
    run("content",
        R"HTML(<!doctype html><style>body{counter-reset:c 3})HTML"
        R"HTML(#a::before{content:normal}#b::before{content:none}#c::before{content:""}#d::before{content:"x"})HTML"
        R"HTML(#e::before{content:counter(c)}#f::before{content:counter(c, upper-roman)}#g::before{content:counters(c, ".")})HTML"
        R"HTML(#h::before{content:open-quote}#i::before{content:close-quote}#j::before{content:no-open-quote})HTML"
        R"HTML(#k::before{content:open-quote close-quote}#l::before{content:"a" counter(c) "b"})HTML"
        R"HTML(#m::before{content:"x" / "alt"}#n::before{content:inherit}#o::before{content:initial})HTML"
        R"HTML(#p::before{content:unset}#q::before{content:revert}#r::before{content:  "sp"  })HTML"
        R"HTML(#s::after{content:normal}#t::after{content:"y"})HTML"
        R"HTML(</style><p id=a>t</p><p id=b>t</p><p id=c>t</p><p id=d>t</p><p id=e>t</p><p id=f>t</p><p id=g>t</p>)HTML"
        R"HTML(<p id=h>t</p><p id=i>t</p><p id=j>t</p><p id=k>t</p><p id=l>t</p><p id=m>t</p><p id=n>t</p>)HTML"
        R"HTML(<p id=o>t</p><p id=p>t</p><p id=q>t</p><p id=r>t</p><p id=s>t</p><p id=t>t</p>)HTML",
        {
            {"normal", "cs('a','::before').content", "none"},
            {"none", "cs('b','::before').content", "none"},
            {"the empty string", "cs('c','::before').content", "\"\""},
            {"a string", "cs('d','::before').content", "\"x\""},
            {"counter(c)", "cs('e','::before').content", "counter(c)"},
            {"counter(c, upper-roman)", "cs('f','::before').content", "counter(c, upper-roman)"},
            {"counters(c, \".\")", "cs('g','::before').content", "counters(c, \".\")"},
            {"open-quote", "cs('h','::before').content", "open-quote"},
            {"close-quote", "cs('i','::before').content", "close-quote"},
            {"no-open-quote", "cs('j','::before').content", "no-open-quote"},
            {"open-quote close-quote", "cs('k','::before').content", "open-quote close-quote"},
            {"a string, a counter and a string", "cs('l','::before').content", "\"a\" counter(c) \"b\""},
            {"a string with its alternative text", "cs('m','::before').content", "\"x\" / \"alt\""},
            {"inherit", "cs('n','::before').content", "none"},
            {"initial", "cs('o','::before').content", "none"},
            {"unset", "cs('p','::before').content", "none"},
            {"revert", "cs('q','::before').content", "none"},
            {"a string with spaces around it", "cs('r','::before').content", "\"sp\""},
            {"normal on ::after", "cs('s','::after').content", "none"},
            {"a string on ::after", "cs('t','::after').content", "\"y\""},
            {"the element's own content", "cs('d').content", "normal"},
        });

    // Part 6: the forms of the second argument. `::before` and `::after` are
    // ASCII case-insensitive and keep their legacy single-colon spellings
    // (Selectors 4 §3.6.1), as this engine's own selector parser reads them.
    // What is not a string, and what is a string that is none of the six
    // spellings, is the element's own style, as it was before this phase;
    // `before`, with no colon, is one of those: jsdom 31 answers the
    // element's own style for it and Chromium 158 the box. `::backdrop` is
    // still a pseudo-element of its own, with a cascade of its own: what a
    // rule says of it is read back, and it is not a generated box. What the
    // other pseudo-elements answer is not this phase's: both references
    // compute `::first-line`, `::selection` and `::marker`, and answer an
    // empty declaration for a name they do not know.
    run("argument",
        R"HTML(<!doctype html><style>#x::before{content:"x";color:rgb(1,1,1)})HTML"
        R"HTML(#x::after{content:"y";color:rgb(2,2,2)}#x::backdrop{background-color:rgb(3,3,3)}#x{color:rgb(9,9,9)}</style>)HTML"
        R"HTML(<p id=x>t</p>)HTML",
        {
            {"::before", "cs('x','::before').color", "rgb(1, 1, 1)"},
            {"::BEFORE", "cs('x','::BEFORE').color", "rgb(1, 1, 1)"},
            {"::Before", "cs('x','::Before').color", "rgb(1, 1, 1)"},
            {":before", "cs('x',':before').color", "rgb(1, 1, 1)"},
            {"::after", "cs('x','::after').color", "rgb(2, 2, 2)"},
            {"::AFTER", "cs('x','::AFTER').color", "rgb(2, 2, 2)"},
            {":after", "cs('x',':after').color", "rgb(2, 2, 2)"},
            {"::before content", "cs('x','::before').content", "\"x\""},
            {"::after content", "cs('x','::after').content", "\"y\""},
            {"null", "cs('x',null).color", "rgb(9, 9, 9)"},
            {"undefined", "cs('x',undefined).color", "rgb(9, 9, 9)"},
            {"the empty string", "cs('x','').color", "rgb(9, 9, 9)"},
            {"a type selector", "cs('x','x').color", "rgb(9, 9, 9)"},
            {"a name with no colon", "cs('x','before').color", "rgb(9, 9, 9)"},
            {"a name with a space before it", "cs('x',' ::before').color", "rgb(9, 9, 9)"},
            {"a number", "cs('x',0).color", "rgb(9, 9, 9)"},
            {"an object", "cs('x',{}).color", "rgb(9, 9, 9)"},
            {"an array", "cs('x',[]).color", "rgb(9, 9, 9)"},
            {"::backdrop background-color", "cs('x','::backdrop').backgroundColor", "rgb(3, 3, 3)"},
            {"::backdrop content", "cs('x','::backdrop').content", "normal"},
            {"::backdrop is not the element",
             "cs('x','::backdrop').backgroundColor !== cs('x').backgroundColor ? 'no' : 'yes'", "no"},
        });

    // Part 7: changes between two reads. The object a script holds is live:
    // it answers for the box as the box is now, after a sheet is added or
    // removed and after a class changes. A sheet goes after the page's own
    // `<style>`, in the element that holds it: a document that was loaded
    // twice -- as `TestPage` loads one -- answers `document.head` with the
    // first page's, and a sheet appended there comes before the page's.
    {
        TestPage page;
        page.js.load_page(R"HTML(<!doctype html><style>.a::before{content:"x";color:rgb(1,1,1)}</style>)HTML"
                          R"HTML(<p id=x class="a">t</p>)HTML");
        page.js.notify_document_loaded();
        JsInterpreter& js = page.js;
        js.eval(HELPERS);
        js.eval("var held = cs('x','::before');");
        check("changes: the first read", js.eval("held.color + ' ' + held.content").to_string(), "rgb(1, 1, 1) \"x\"");
        js.eval("var s2 = document.createElement('style'); s2.id = 's2';"
                "s2.textContent = '.z::before{content:\"y\";color:rgb(3,3,3)}';"
                "document.getElementsByTagName('style')[0].parentNode.appendChild(s2);");
        check("changes: a rule that does not match yet", js.eval("held.color + ' ' + held.content").to_string(),
              "rgb(1, 1, 1) \"x\"");
        js.eval("document.getElementById('x').className = 'a z';");
        check("changes: the class the new rule matches", js.eval("held.color + ' ' + held.content").to_string(),
              "rgb(3, 3, 3) \"y\"");
        check("changes: a new object says the same", js.eval("cs('x','::before').color + ' ' + cs('x','::before').content").to_string(),
              "rgb(3, 3, 3) \"y\"");
        js.eval("document.getElementById('x').className = 'a';");
        check("changes: the class is taken off", js.eval("held.color + ' ' + held.content").to_string(), "rgb(1, 1, 1) \"x\"");
        js.eval("var s3 = document.createElement('style'); s3.id = 's3';"
                "s3.textContent = '#x::before{content:\"z\";color:rgb(4,4,4)}';"
                "document.getElementsByTagName('style')[0].parentNode.appendChild(s3);");
        check("changes: an id in a later sheet", js.eval("held.color + ' ' + held.content").to_string(),
              "rgb(4, 4, 4) \"z\"");
        js.eval("document.getElementById('x').style.color = 'rgb(9,9,9)';");
        check("changes: the style attribute is the element's",
              js.eval("cs('x').color + ' ' + held.color").to_string(), "rgb(9, 9, 9) rgb(4, 4, 4)");
        js.eval("var s4 = document.createElement('style'); s4.id = 's4';"
                "s4.textContent = '#x::before{color:rgb(5,5,5)}';"
                "document.getElementsByTagName('style')[0].parentNode.appendChild(s4);");
        check("changes: a later rule keeps the content of the earlier one",
              js.eval("held.color + ' ' + held.content").to_string(), "rgb(5, 5, 5) \"z\"");
        js.eval("document.getElementById('s4').remove();");
        check("changes: that sheet is removed", js.eval("held.color + ' ' + held.content").to_string(), "rgb(4, 4, 4) \"z\"");
        js.eval("document.getElementById('s3').remove();");
        check("changes: the id's sheet is removed", js.eval("held.color + ' ' + held.content").to_string(),
              "rgb(1, 1, 1) \"x\"");
        js.eval("document.getElementById('s2').remove();");
        check("changes: the last sheet is removed", js.eval("held.color + ' ' + held.content").to_string(),
              "rgb(1, 1, 1) \"x\"");
    }

    // Part 8: at-rules. A rule inside a `@media` block whose query holds is
    // in the cascade, one whose query does not is not; a `@container` rule is
    // asked of the originating element's query container (CSS Containment 3
    // §5; jsdom has no container queries and answers the initial colour for
    // the two questions below, so these two are held to Chromium 158 alone),
    // and `@supports` holds its rules.
    run("at-rules",
        R"HTML(<!doctype html><style>)HTML"
        R"HTML(@media screen{#a::before{content:"x";color:rgb(1,1,1)}})HTML"
        R"HTML(@media print{#a::before{content:"x";color:rgb(2,2,2)}})HTML"
        R"HTML(@media screen and (min-width: 100px){#b::before{content:"x";color:rgb(3,3,3)}})HTML"
        R"HTML(#c{container-type:inline-size;width:300px})HTML"
        R"HTML(@container (min-width: 200px){#c #d::before{content:"x";color:rgb(4,4,4)}})HTML"
        R"HTML(@container (min-width: 900px){#c #e::before{content:"x";color:rgb(5,5,5)}})HTML"
        R"HTML(@supports (color: red){#f::before{content:"x";color:rgb(6,6,6)}})HTML"
        R"HTML(</style><p id=a>t</p><p id=b>t</p><div id=c><p id=d>t</p><p id=e>t</p></div><p id=f>t</p>)HTML",
        {
            {"@media screen", "cs('a','::before').color + ' ' + cs('a','::before').content", "rgb(1, 1, 1) \"x\""},
            {"@media screen and (min-width: 100px)", "cs('b','::before').color", "rgb(3, 3, 3)"},
            {"@container (min-width: 200px)", "cs('d','::before').color + ' ' + cs('d','::before').content",
             "rgb(4, 4, 4) \"x\""},
            {"@container (min-width: 900px)", "cs('e','::before').color + ' ' + cs('e','::before').content",
             "rgb(0, 0, 0) none"},
            {"@supports (color: red)", "cs('f','::before').color", "rgb(6, 6, 6)"},
        });

    // Part 9: custom properties. A custom property the box declares is the
    // box's own; one it does not declare it inherits from the element.
    run("custom",
        R"HTML(<!doctype html><style>#x{--a:rgb(1,1,1);--b:5px;color:rgb(4,4,4)})HTML"
        R"HTML(#x::before{content:"x";--a:rgb(2,2,2)})HTML"
        R"HTML(#y{--b:7px}#y::before{content:"x"})HTML"
        R"HTML(</style><p id=x>t</p><p id=y>t</p>)HTML",
        {
            {"a custom property of the box", "cs('x','::before').getPropertyValue('--a')", "rgb(2,2,2)"},
            {"a custom property of the element", "cs('x','::before').getPropertyValue('--b')", "5px"},
            {"the element's own", "cs('x').getPropertyValue('--a')", "rgb(1,1,1)"},
            {"a custom property of another element", "cs('y','::before').getPropertyValue('--b')", "7px"},
            {"one the box does not have", "cs('y','::before').getPropertyValue('--a')", ""},
        });

    // Part 10: selectors that name a generated pseudo-element. A
    // pseudo-element is the subject of its selector, so a compound that
    // names one matches no element, and nothing may follow it; `:is()` and
    // `:where()` take one and match nothing with it, `:not()` and `:has()`
    // do not take one at all. The legacy one-colon spellings are the same
    // two pseudo-elements (Selectors 4 §3.6.1).
    run("selectors",
        R"HTML(<!doctype html><style>#x::before{content:"x"}</style>)HTML"
        R"HTML(<p id=x class="a">t<span>s</span></p><dialog id=d>d</dialog>)HTML",
        {
            {"p::before", "sel('p::before')", "ok:0"},
            {"::before", "sel('::before')", "ok:0"},
            {"span::before", "sel('span::before')", "ok:0"},
            {"p::after", "sel('p::after')", "ok:0"},
            {"p::BEFORE", "sel('p::BEFORE')", "ok:0"},
            {"p:before", "sel('p:before')", "ok:0"},
            {"p::backdrop", "sel('p::backdrop')", "ok:0"},
            {"p::first-line", "sel('p::first-line')", "ok:0"},
            {"div ::before", "sel('div ::before')", "ok:0"},
            {"p::before, p", "sel('p::before, p')", "ok:1"},
            {":is(p)::before", "sel(':is(p)::before')", "ok:0"},
            {":where(p)::before", "sel(':where(p)::before')", "ok:0"},
            {":not(p)::before", "sel(':not(p)::before')", "ok:0"},
            {":has(span)::before", "sel(':has(span)::before')", "ok:0"},
            {":is(p::before, p)", "sel(':is(p::before, p)')", "ok:1"},
            {"p:is(::before, ::after)", "sel('p:is(::before, ::after)')", "ok:0"},
            {":is(p::before)::after", "sel(':is(p::before)::after')", "ok:0"},
            {":is(p::before) span", "sel(':is(p::before) span')", "ok:0"},
            {":where(p::before)", "sel(':where(p::before)')", "ok:0"},
            {":has(:is(p::before))", "sel(':has(:is(p::before))')", "ok:0"},
            {"every element, for :not(:is(p::before))",
             "(function(){ var a = document.querySelectorAll(':not(:is(p::before))').length,"
             " b = document.querySelectorAll('*').length; return a === b ? 'same' : a + ' vs ' + b; })()",
             "same"},
            {"p::before span", "sel('p::before span')", "THREW:SyntaxError"},
            {"p::before > span", "sel('p::before > span')", "THREW:SyntaxError"},
            {"p::after span", "sel('p::after span')", "THREW:SyntaxError"},
            {"p:not(::before)", "sel('p:not(::before)')", "THREW:SyntaxError"},
            {":not(p::before)", "sel(':not(p::before)')", "THREW:SyntaxError"},
            {"p:not(::before, ::after)", "sel('p:not(::before, ::after)')", "THREW:SyntaxError"},
            {"p:has(::before)", "sel('p:has(::before)')", "THREW:SyntaxError"},
            {":has(p::before)", "sel(':has(p::before)')", "THREW:SyntaxError"},
            {"p:has(> span::before)", "sel('p:has(> span::before)')", "THREW:SyntaxError"},
            {"p::before(", "sel('p::before(')", "THREW:SyntaxError"},
            {"p::before.x", "sel('p::before.x')", "THREW:SyntaxError"},
            {"p::before::after", "sel('p::before::after')", "THREW:SyntaxError"},
            {"p:before span", "sel('p:before span')", "THREW:SyntaxError"},
            {"p:before > span", "sel('p:before > span')", "THREW:SyntaxError"},
            {"p:not(:before)", "sel('p:not(:before)')", "THREW:SyntaxError"},
            {":not(p:before)", "sel(':not(p:before)')", "THREW:SyntaxError"},
            {"p:not(::before, :after)", "sel('p:not(::before, :after)')", "THREW:SyntaxError"},
            {"p:has(:before)", "sel('p:has(:before)')", "THREW:SyntaxError"},
            {":has(p:before)", "sel(':has(p:before)')", "THREW:SyntaxError"},
            {"p:is(:before)", "sel('p:is(:before)')", "ok:0"},
            {":is(p:before)", "sel(':is(p:before)')", "ok:0"},
            {"p:where(:before)", "sel('p:where(:before)')", "ok:0"},
            {":where(p:before)", "sel(':where(p:before)')", "ok:0"},
            {"p:before.x", "sel('p:before.x')", "THREW:SyntaxError"},
            {"p:before::after", "sel('p:before::after')", "THREW:SyntaxError"},
            {"p:before(", "sel('p:before(')", "THREW:SyntaxError"},
            {"matches(p::before)", "mt('p::before')", "ok:false"},
            {"matches(p)", "mt('p')", "ok:true"},
            {"matches(p::before span)", "mt('p::before span')", "THREW:SyntaxError"},
        });

    // Part 11: the cascade of the box the layout generates. Two rules, one
    // painting rgb(1, 1, 1) and the other rgb(2, 2, 2) -- a third, rgb(3, 3,
    // 3), where a row has one -- and the winner read twice: `getComputedStyle`
    // answers it for a script, and `resolve_pseudo_element` gives the layout
    // the style of the box. A cascade nobody can read is still a cascade.
    // Every row's rules name its own paragraph, so that no row's winner is
    // another row's; the `p::before` of the list in row 22 is the one rule
    // that reaches them all, and no row's winner has a specificity that low.
    struct Row {
        const char* css;
        const char* want;
    };
    const std::vector<Row> rows = {
        // Specificity: a type and a class against a class; an id against a
        // class; `:is()` takes the specificity of its most specific argument;
        // `:not()` the same, matched or not; `:where()` takes nothing;
        // `:has()` takes the specificity of its most specific argument too
        // (Selectors 4 §15), which is not a pseudo-class's own.
        {"p.c1::before{color:rgb(1,1,1)} .c1::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        {".c2::before{color:rgb(1,1,1)} #e2::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e3::before{color:rgb(1,1,1)} :is(#e3)::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e4:not(.c4)::before{color:rgb(1,1,1)} #e4.c4::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e5:not(.zz)::before{color:rgb(1,1,1)} #e5::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        {":where(#e6)::before{color:rgb(1,1,1)} p.c6::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {".c7::before{color:rgb(1,1,1)} .c7:has(> i)::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {".c8:has(> i)::before{color:rgb(1,1,1)} p.c8::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e9::before{color:rgb(1,1,1)} #e9:has(> b)::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        // Order: the later of two rules of the same specificity wins, and
        // `!important` wins over a later rule that is not important.
        {"#e10::before{color:rgb(1,1,1)} #e10::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e11::before{color:rgb(1,1,1)} #e11::before{color:rgb(2,2,2) !important}", "rgb(2, 2, 2)"},
        {"#e12::before{color:rgb(1,1,1)} #e12::before{color:rgb(2,2,2)} #e12::before{color:rgb(3,3,3)}", "rgb(3, 3, 3)"},
        {"#e13::before{color:rgb(1,1,1) !important} #e13::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        {"#e14::before{color:rgb(1,1,1)} #e14::before{color:rgb(2,2,2) !important} #e14::before{color:rgb(3,3,3)}",
         "rgb(2, 2, 2)"},
        // A negated list: no argument matches, and the most specific one
        // counts; an argument matches, and the rule does not apply.
        {"#e15::before{color:rgb(1,1,1)} #e15:not(.zz, #nope)::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e16::before{color:rgb(1,1,1)} #e16:not(.c16, #nope)::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        // A rule whose subject is a descendant's box, not this one; a
        // position among the siblings; a part that is not the subject.
        {"#e17::before{color:rgb(1,1,1)} #e17 .q::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        {".c18::before{color:rgb(1,1,1)} .c18:nth-child(1)::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {".c19::before{color:rgb(1,1,1)} .c19:nth-child(2)::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        {"div p.c20::before{color:rgb(1,1,1)} p.c20::before{color:rgb(2,2,2)}", "rgb(1, 1, 1)"},
        // A selector list, and a `@media` block that holds or does not.
        {"#e21::before{color:rgb(1,1,1)} :is(.c21, #e21)::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e22::before{color:rgb(1,1,1)} #e22::before, p::before{color:rgb(2,2,2)}", "rgb(2, 2, 2)"},
        {"#e23::before{color:rgb(1,1,1)} @media screen{#e23::before{color:rgb(2,2,2)}}", "rgb(2, 2, 2)"},
        {"#e24::before{color:rgb(1,1,1)} @media print{#e24::before{color:rgb(2,2,2)}}", "rgb(1, 1, 1)"},
    };
    // One paragraph for each row, each in a `div` of its own, so that every
    // paragraph is the first child of its parent and row 18's `:nth-child(1)`
    // is the only position that matches. The paragraphs of rows 7 and 8 have
    // the `i` that `:has(> i)` asks for, and row 17's the `.q` span that the
    // second rule of that row styles.
    std::string row_page = "<!doctype html><style>p::before{content:\"x\";color:rgb(9,9,9)}";
    std::string row_body;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        row_page += rows[i].css;
        row_body += "<div id=w" + std::to_string(i + 1) + "><p id=e" + std::to_string(i + 1) + " class=c" +
                    std::to_string(i + 1) + ">t";
        if (i == 6 || i == 7) row_body += "<i></i>";
        if (i == 16) row_body += "<span id=q class=q>s</span>";
        row_body += "</p></div>";
    }
    row_page += "</style>" + row_body;
    {
        TestPage page;
        page.js.load_page(row_page);
        page.js.notify_document_loaded();
        page.js.eval(HELPERS);
        auto doc = HtmlParser::parse(row_page);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const std::string id = "e" + std::to_string(i + 1);
            const std::string name = "row " + std::to_string(i + 1) + " (" + rows[i].css + ")";
            check(name + ": getComputedStyle",
                  page.js.eval("cs('" + id + "','::before').color").to_string(), rows[i].want);
            auto el = doc->get_element_by_id(id);
            assert(el);
            const ComputedStyle base = resolver.resolve_style(el, nullptr);
            const ComputedStyle before = resolver.resolve_pseudo_element(el, 1, base);
            std::string painted = "rgb(" + std::to_string(before.color.r) + ", " + std::to_string(before.color.g) +
                                  ", " + std::to_string(before.color.b) + ")";
            check(name + ": the generated box", painted, rows[i].want);
        }
        // The descendant's own box, which row 17's second rule styles.
        check("row 17: the descendant's box", page.js.eval("cs('q','::before').color").to_string(), "rgb(2, 2, 2)");
        auto q = doc->get_element_by_id("q");
        assert(q);
        const ComputedStyle q_base = resolver.resolve_style(q, nullptr);
        const ComputedStyle q_before = resolver.resolve_pseudo_element(q, 1, q_base);
        check("row 17: the descendant's generated box",
              "rgb(" + std::to_string(q_before.color.r) + ", " + std::to_string(q_before.color.g) + ", " +
                  std::to_string(q_before.color.b) + ")",
              "rgb(2, 2, 2)");
    }

    // Part 12: the task's page through `::after`, and the box's `content`,
    // which the layout reads from the same style: one rule gives it, a later
    // rule of the same specificity does not take it away.
    {
        const std::string page_html =
            R"HTML(<!doctype html><style>:is(#x)::before{content:"one";color:rgb(1,1,1)}#x::before{color:rgb(2,2,2)})HTML"
            R"HTML(#x::after{content:"two";color:rgb(3,3,3)}:is(#x){color:rgb(4,4,4)}</style>)HTML"
            R"HTML(<div id=p><div id=q><p id=x class="a b">t</p></div></div>)HTML";
        TestPage page;
        page.js.load_page(page_html);
        page.js.notify_document_loaded();
        page.js.eval(HELPERS);
        check("the task's page through ::after",
              page.js.eval("cs('x','::after').color + ' ' + cs('x','::after').content").to_string(),
              "rgb(3, 3, 3) \"two\"");
        auto doc = HtmlParser::parse(page_html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800, 600);
        auto x = doc->get_element_by_id("x");
        assert(x);
        const ComputedStyle base = resolver.resolve_style(x, nullptr);
        const ComputedStyle before = resolver.resolve_pseudo_element(x, 1, base);
        const ComputedStyle after = resolver.resolve_pseudo_element(x, 2, base);
        check("the box's content", before.content, "one");
        check("the box's colour", std::to_string(before.color.r) + "," + std::to_string(before.color.g) + "," +
                                      std::to_string(before.color.b),
              "2,2,2");
        check("the after box's content", after.content, "two");
        check("the after box's colour", std::to_string(after.color.r) + "," + std::to_string(after.color.g) + "," +
                                            std::to_string(after.color.b),
              "3,3,3");
        check("the element's own colour", std::to_string(base.color.r) + "," + std::to_string(base.color.g) + "," +
                                              std::to_string(base.color.b),
              "4,4,4");
    }

    // Part 13: the size of a box that is laid out. CSSOM's resolved `width`
    // and `height` are the used size of a `::before` or `::after` box, which
    // is laid out as a child of its originating element: a block `::before` is
    // as wide as the element's content box, a clearfix `::after` is as wide
    // and has no height, an overlay with four insets of 0 fills its containing
    // block. An inline box keeps the computed value, as an inline element
    // does. These are Chromium 158's answers: jsdom 31 does not lay a page
    // out, and answers the computed value for each (`auto`, the percentage, or
    // the length as declared). A width that is the measure of the text (`i`,
    // `j`, `y`, `aa`, `am`, `ar`) and a `line-height: normal` (`af`) are left
    // out: the engine's own measures of text are not Chromium's, for an
    // element as for a box.
    {
        const std::string size_page = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#a::after { content: ""; display: block; clear: both }
#b::before { content: "x"; display: block }
#c { padding: 0 10px } #c::before { content: "x"; display: block }
#d::before { content: "x"; display: block; padding: 5px; box-sizing: border-box }
#e::before { content: "x"; display: list-item }
#f { height: 50px } #f::before { content: ""; display: block; height: 100% }
#g { position: relative } #g::before { content: ""; position: absolute; top: 0; left: 0; right: 0; bottom: 0 }
#h { position: relative } #h::before { content: ""; position: absolute; width: 100%; height: 100% }
#i { position: relative } #i::before { content: "xx"; position: absolute }
#j::before { content: "x"; float: left } #j::after { content: "x"; float: right }
#k { display: grid } #k::after { content: "x" }
#l::before { content: "x" }
#m::before { content: "x"; width: 40px; height: 8px }
#n::before { content: "x"; display: block; width: 50% }
#o::before { content: "x"; display: block; width: 100px; padding: 10px; border: 5px solid }
#p::before { content: "x"; display: block; margin: 0 20px }
#q::before { content: "x"; display: block; width: 400px }
#r::before { content: "x"; display: block; max-width: 100px }
#s::before { content: "x"; display: block; min-width: 400px }
#t::before { content: none; display: block }
#u::before { content: "x"; display: none }
#v::before { content: "x"; display: block; height: 50% }
#w::before { content: "x"; display: block; height: 2em }
#x { position: relative } #x::before { content: "xx"; position: absolute; left: 10px; right: 20px }
#y::before { content: "x"; float: left }
#z::before { content: "hello world"; display: block; width: 30px }
#aa::before { content: "x"; display: inline-block }
#ab::before { content: "x"; display: block; box-sizing: border-box; width: 50%; padding: 5px; border: 2px solid }
#ac::before { content: "x"; display: block; width: 50%; padding: 5px; border: 2px solid }
#ad { height: 50px } #ad::before { content: "x"; display: block; height: 50% }
#ae::before { content: "x"; display: flex }
#af::before { content: "x"; display: block; line-height: normal }
#ag { display: inline } #ag::before { content: "x"; display: block }
#ah::before { content: "x"; display: block; height: 0 }
#ai::before { content: "x"; display: block; min-height: 40px }
#aj::before { content: "x"; display: block; max-height: 5px }
#ak::before { content: "x"; display: block; box-sizing: border-box; height: 40px; padding: 5px; border: 2px solid }
#al::before { content: "x"; display: block; margin-left: auto; margin-right: auto; width: 100px }
#am::before { content: "x"; display: block; position: absolute }
#an::before { content: "x"; display: block; width: 50%; margin: 0 10px }
#ao::before { content: "x"; display: block; height: auto; padding: 3px; border: 1px solid }
#ap::before { content: "x"; display: block; width: calc(50% - 10px) }
#aq::before { content: "x y z"; display: block; width: 20px; line-height: 20px }
#ar { position: relative; height: 100px } #ar::before { content: "x"; position: absolute; top: 10px; bottom: 20px; margin: 5px 0; padding: 2px; border: 1px solid }
#as::before { content: "x"; display: block; width: 50%; height: 50%; }
#at { height: 50px } #at::before { content: "x"; display: block; height: 50%; box-sizing: border-box; padding: 5px }
</style>
<div class="c">
<div id="a">a</div><div id="b">b</div><div id="c">c</div><div id="d">d</div><div id="e">e</div>
<div id="f">f</div><div id="g">g</div><div id="h">h</div><div id="i">i</div><div id="j">j</div>
<div id="k">k</div><div id="l">l</div><div id="m">m</div><div id="n">n</div><div id="o">o</div>
<div id="p">p</div><div id="q">q</div><div id="r">r</div><div id="s">s</div><div id="t">t</div>
<div id="u">u</div><div id="v">v</div><div id="w">w</div><div id="x">x</div><div id="y">y</div>
<div id="z">z</div><div id="aa">aa</div><div id="ab">ab</div><div id="ac">ac</div><div id="ad">ad</div><div id="ae">ae</div>
<div id="af">af</div><div id="ag">ag</div><div id="ah">ah</div><div id="ai">ai</div><div id="aj">aj</div>
<div id="ak">ak</div><div id="al">al</div><div id="am">am</div><div id="an">an</div><div id="ao">ao</div>
<div id="ap">ap</div><div id="aq">aq</div><div id="ar">ar</div><div id="as">as</div><div id="at">at</div>
</div>
)HTML";
        const std::vector<Question> size_questions = {
            {"a clearfix ::after, width", "cs('a','::after').width", "300px"},
            {"a clearfix ::after, height", "cs('a','::after').height", "0px"},
            {"a block ::before, width", "cs('b','::before').width", "300px"},
            {"a block ::before, height", "cs('b','::before').height", "12px"},
            {"under padding 0 10px, width", "cs('c','::before').width", "280px"},
            {"under padding 0 10px, height", "cs('c','::before').height", "12px"},
            {"border-box with padding, width", "cs('d','::before').width", "300px"},
            {"border-box with padding, height", "cs('d','::before').height", "22px"},
            {"display: list-item, width", "cs('e','::before').width", "300px"},
            {"display: list-item, height", "cs('e','::before').height", "12px"},
            {"height 100% of a 50px element, width", "cs('f','::before').width", "300px"},
            {"height 100% of a 50px element, height", "cs('f','::before').height", "50px"},
            {"absolute with four insets of 0, width", "cs('g','::before').width", "300px"},
            {"absolute with four insets of 0, height", "cs('g','::before').height", "12px"},
            {"absolute with width and height 100%, width", "cs('h','::before').width", "300px"},
            {"absolute with width and height 100%, height", "cs('h','::before').height", "12px"},
            {"absolute with no inset, height", "cs('i','::before').height", "12px"},
            {"float: left, height", "cs('j','::before').height", "12px"},
            {"float: right, height", "cs('j','::after').height", "12px"},
            {"an inline box of a grid container, width", "cs('k','::after').width", "300px"},
            {"an inline box of a grid container, height", "cs('k','::after').height", "12px"},
            {"an inline box, width", "cs('l','::before').width", "auto"},
            {"an inline box, height", "cs('l','::before').height", "auto"},
            {"an inline box with a width", "cs('m','::before').width", "40px"},
            {"an inline box with a height", "cs('m','::before').height", "8px"},
            {"width: 50%", "cs('n','::before').width", "150px"},
            {"width: 100px with padding and border", "cs('o','::before').width", "100px"},
            {"width: 100px with padding and border, height", "cs('o','::before').height", "12px"},
            {"margin: 0 20px", "cs('p','::before').width", "260px"},
            {"width: 400px", "cs('q','::before').width", "400px"},
            {"max-width: 100px", "cs('r','::before').width", "100px"},
            {"min-width: 400px", "cs('s','::before').width", "400px"},
            {"content: none", "cs('t','::before').width", "auto"},
            {"display: none", "cs('u','::before').width", "auto"},
            {"height: 50% of a height that is auto", "cs('v','::before').height", "12px"},
            {"height: 2em", "cs('w','::before').height", "20px"},
            {"absolute with left 10 and right 20", "cs('x','::before').width", "270px"},
            {"two lines in 30px", "cs('z','::before').height", "24px"},
            {"border-box width 50% with padding and border", "cs('ab','::before').width", "150px"},
            {"border-box width 50% with padding and border, height", "cs('ab','::before').height", "26px"},
            {"content-box width 50% with padding and border", "cs('ac','::before').width", "150px"},
            {"height: 50% of a 50px element", "cs('ad','::before').height", "25px"},
            {"display: flex, width", "cs('ae','::before').width", "300px"},
            {"display: flex, height", "cs('ae','::before').height", "12px"},
            {"a block box of an inline element", "cs('ag','::before').width", "300px"},
            {"height: 0", "cs('ah','::before').height", "0px"},
            {"min-height: 40px", "cs('ai','::before').height", "40px"},
            {"max-height: 5px", "cs('aj','::before').height", "5px"},
            {"border-box height: 40px", "cs('ak','::before').height", "40px"},
            {"auto margins with width: 100px", "cs('al','::before').width", "100px"},
            {"width: 50% with margins", "cs('an','::before').width", "150px"},
            {"auto width with padding and border", "cs('ao','::before').width", "292px"},
            {"width: calc(50% - 10px)", "cs('ap','::before').width", "140px"},
            {"two lines of 20px", "cs('aq','::before').height", "40px"},
            {"absolute with top 10 and bottom 20", "cs('ar','::before').height", "54px"},
            {"width: 50%, height: 50% of auto", "cs('as','::before').width + ' ' + cs('as','::before').height",
             "150px 12px"},
            {"border-box height: 50% of a 50px element", "cs('at','::before').height", "25px"},
        };
        // A document that holds this page and nothing else: the page `TestPage`
        // loads for itself would leave a second `html` element behind, which
        // the layout does not build, and a box that is not laid out has no
        // used size to answer with.
        TestPage page(TestPage::WithUrl{});
        page.load(size_page);
        page.js.eval(HELPERS);
        for (const auto& q : size_questions) {
            check(std::string("size: ") + q.what, page.js.eval(q.js).to_string(), q.want);
            ++sizes;
        }
    }

    // Part 14: the boxes a page lays out as flex and grid items, the
    // `min()`, `max()` and `clamp()` of a width, the elements that have no
    // generated box, and the boxes that are not laid out. A flex item in a
    // row is as wide as its `flex-basis`, a grid item fills its area, a
    // replaced element and a form control that draws itself have no
    // `::before` or `::after` box at all (CSS Pseudo-Elements 4 §4.1), and a
    // box under `display: none` or in the head has no used size. The widths
    // that are the measure of the text, and a box in a container of the
    // viewport's width, are left out, as they are in part 13.
    {
        const std::string item_page = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#a1::before { content: "x"; flex-basis: 100px }
#a2::before { content: "x"; flex-basis: 50% }
#a3::before { content: "x" }
#a4::before { content: "x" }
#a5::before { content: "x"; align-self: flex-start }
#a6::before { content: "x" }
#a7::before { content: "x"; flex-grow: 1 }
#a8::before { content: "x"; flex-shrink: 0; flex-basis: 400px }
#a9::before { content: "x"; align-self: end }
#a10::before { content: "x" }
#a11::before { content: "x"; display: block; width: min(3em, 100px); font-size: 40px }
#a12::before { content: "x"; display: block; width: max(50%, 60px) }
#a13::before { content: "x"; display: block; width: clamp(10px, 50%, 100px) }
#a14::before { content: "x"; display: block }
#a15::before { content: "x"; display: block }
#a16::before { content: "x"; display: block }
#a17::before { content: "x"; display: block }
#a18::before { content: "x"; display: block }
#a19::before { content: "x"; display: block }
#a20::before { content: "x"; display: block }
#a21::before { content: "x"; display: block }
#a22::before { content: "x"; display: block }
#a23::before { content: "x"; display: block }
#a24::before { content: "x"; display: block }
#a25::before { content: "x"; display: block }
#a26::before { content: "x"; display: block }
#a27::before { content: "x"; display: block }
#a28::before { content: "x"; display: block }
#a29::before { content: "x"; display: ruby }
#a30::before { content: "x"; display: table-column }
#a31::before { content: "x"; display: inline list-item }
#a32::before { content: "x"; display: contents }
#a33::before { content: "x"; display: block; writing-mode: vertical-rl }
#a34::before { content: "x"; position: absolute; height: 50% }
#a35::before { content: "x"; display: block }
#a36::before { content: ""; display: block }
#a37::before { content: "" }
#a38::before { content: ""; float: left }
#a39::before { content: ""; position: absolute; left: 10px; right: 20px }
#a40::before { content: ""; display: inline-block }
#a41::before { content: "x"; display: block; height: 50% }
#a42::before { content: "x"; display: block; height: 50% }
head::before { content: "x"; display: block }
</style>
<div class="c"><div id="a1" style="display:flex">t</div></div>
<div class="c"><div id="a2" style="display:flex">t</div></div>
<div class="c"><div id="a3" style="display:flex;flex-direction:column">t</div></div>
<div class="c"><div id="a4" style="display:flex;height:50px">t</div></div>
<div class="c"><div id="a5" style="display:flex;height:40px">t</div></div>
<div class="c"><div id="a6" style="display:flex;height:40px;align-items:flex-start">t</div></div>
<div class="c"><div id="a7" style="display:flex">t</div></div>
<div class="c"><div id="a8" style="display:flex">t</div></div>
<div class="c"><div id="a9" style="display:grid;height:40px">t</div></div>
<div class="c"><div id="a10" style="display:grid;height:50px"></div></div>
<div class="c"><div id="a11">t</div></div>
<div class="c"><div id="a12">t</div></div>
<div class="c"><div id="a13">t</div></div>
<div class="c"><input id="a14" value="v"></div>
<div class="c"><img id="a15" width="20" height="20"></div>
<div class="c"><textarea id="a16">t</textarea></div>
<div class="c"><select id="a17"><option>o</option></select></div>
<div class="c"><canvas id="a18" width="20" height="20"></canvas></div>
<div class="c"><video id="a19" width="20" height="20"></video></div>
<div class="c"><iframe id="a20"></iframe></div>
<div class="c"><object id="a21"></object></div>
<div class="c"><embed id="a22"></div>
<div class="c"><audio id="a23"></audio></div>
<div class="c"><div id="a24" style="display:none">t</div></div>
<div class="c"><details id="a25"><summary>s</summary><div id="a26">t</div></details></div>
<div class="c"><details id="a27" open><summary>s</summary><div id="a28">t</div></details></div>
<div class="c"><div id="a29">t</div></div>
<div class="c"><div id="a30">t</div></div>
<div class="c"><div id="a31">t</div></div>
<div class="c"><div id="a32">t</div></div>
<div class="c"><div id="a33">t</div></div>
<div class="c"><div id="a34" style="position:relative">t</div></div>
<div class="c" style="display:contents"><div id="a35">t</div></div>
<div class="c"><div id="a36" style="display:flex">t</div></div>
<div class="c"><div id="a37" style="display:flex">t</div></div>
<div class="c"><div id="a38">t</div></div>
<div class="c"><div id="a39" style="position:relative">t</div></div>
<div class="c"><div id="a40">t</div></div>
<div class="c" style="height:100px"><div id="a41" style="height:50%">t</div></div>
<div class="c"><div id="a42" style="height:50%">t</div></div>
)HTML";
        const std::vector<Question> item_questions = {
            {"a flex item with flex-basis: 100px, width", "cs('a1','::before').width", "100px"},
            {"a flex item with flex-basis: 100px, height", "cs('a1','::before').height", "12px"},
            {"a flex item with flex-basis: 50%", "cs('a2','::before').width", "150px"},
            {"a flex item in a column", "cs('a3','::before').width + ' ' + cs('a3','::before').height", "300px 12px"},
            {"a flex item in a container 50px high", "cs('a4','::before').height", "50px"},
            {"a flex item with align-self: flex-start", "cs('a5','::before').height", "12px"},
            {"a flex item in a container with align-items: flex-start", "cs('a6','::before').height", "12px"},
            {"a flex item that does not shrink", "cs('a8','::before').width + ' ' + cs('a8','::before').height",
             "400px 12px"},
            {"a grid item with align-self: end", "cs('a9','::before').width + ' ' + cs('a9','::before').height",
             "300px 12px"},
            {"a grid item alone in a container 50px high", "cs('a10','::before').width + ' ' + cs('a10','::before').height",
             "300px 50px"},
            {"width: min(3em, 100px) at 40px", "cs('a11','::before').width", "100px"},
            {"width: max(50%, 60px)", "cs('a12','::before').width", "150px"},
            {"width: clamp(10px, 50%, 100px)", "cs('a13','::before').width", "100px"},
            {"the box of an input", "cs('a14','::before').width + ' ' + cs('a14','::before').height", "auto auto"},
            {"the box of an img", "cs('a15','::before').width + ' ' + cs('a15','::before').height", "auto auto"},
            {"the box of a textarea", "cs('a16','::before').width + ' ' + cs('a16','::before').height", "auto auto"},
            {"the box of a select", "cs('a17','::before').width + ' ' + cs('a17','::before').height", "auto auto"},
            {"the box of a canvas", "cs('a18','::before').width + ' ' + cs('a18','::before').height", "auto auto"},
            {"the box of a video", "cs('a19','::before').width + ' ' + cs('a19','::before').height", "auto auto"},
            {"the box of an iframe", "cs('a20','::before').width + ' ' + cs('a20','::before').height", "auto auto"},
            {"the box of an object", "cs('a21','::before').width + ' ' + cs('a21','::before').height", "auto auto"},
            {"the box of an embed", "cs('a22','::before').width + ' ' + cs('a22','::before').height", "auto auto"},
            {"the box of an audio", "cs('a23','::before').width + ' ' + cs('a23','::before').height", "auto auto"},
            {"a box in an element with display: none", "cs('a24','::before').width + ' ' + cs('a24','::before').height",
             "auto auto"},
            {"the box of a details that is not open", "cs('a25','::before').width + ' ' + cs('a25','::before').height",
             "300px 12px"},
            {"a box in a details that is not open", "cs('a26','::before').width + ' ' + cs('a26','::before').height",
             "300px 12px"},
            {"a box in a details that is open", "cs('a28','::before').width + ' ' + cs('a28','::before').height",
             "300px 12px"},
            {"display: ruby", "cs('a29','::before').width + ' ' + cs('a29','::before').height", "auto auto"},
            {"display: table-column", "cs('a30','::before').width + ' ' + cs('a30','::before').height", "0px 0px"},
            {"display: inline list-item", "cs('a31','::before').width + ' ' + cs('a31','::before').height",
             "auto auto"},
            {"display: contents", "cs('a32','::before').width + ' ' + cs('a32','::before').height", "auto auto"},
            {"an absolute box with height: 50% of a height that is auto", "cs('a34','::before').height", "6px"},
            {"an empty float", "cs('a38','::before').width + ' ' + cs('a38','::before').height", "0px 0px"},
            {"an empty absolute box with left and right", "cs('a39','::before').width + ' ' + cs('a39','::before').height",
             "270px 0px"},
            {"an empty inline-block", "cs('a40','::before').width + ' ' + cs('a40','::before').height", "0px 0px"},
            {"height: 50% of a height that is 50% of 100px", "cs('a41','::before').width + ' ' + cs('a41','::before').height",
             "300px 25px"},
            {"height: 50% of a height that is 50% of auto", "cs('a42','::before').width + ' ' + cs('a42','::before').height",
             "300px 12px"},
            {"the box of the head element", "getComputedStyle(document.head, '::before').width + ' ' + getComputedStyle(document.head, '::before').height",
             "auto auto"},
        };
        TestPage page(TestPage::WithUrl{});
        page.load(item_page);
        page.js.eval(HELPERS);
        for (const auto& q : item_questions) {
            check(std::string("items: ") + q.what, page.js.eval(q.js).to_string(), q.want);
            ++sizes;
        }
    }

    // Part 15: the lengths of a box in its own font: `em` is the box's font
    // size, `rem` the root's, and the two are told apart where the box sets
    // its own `font-size`; a margin, a padding, a border width, an inset and
    // a `flex-basis` in `em` as well. `ch` and `ex` are left out: the engine
    // takes them for half the font size, as it does for every element, where
    // Chromium 158 uses the font's own metrics; and so are `lh`, `cap` and
    // `ic`, which the engine's cascade does not know at all.
    {
        const std::string unit_page = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#u1::before { content: "x"; display: block; width: 3em }
#u2::before { content: "x"; display: block; width: 2rem }
#u3::before { content: "x"; display: block; width: 10ch }
#u4::before { content: "x"; display: block; width: 2ex }
#u5::before { content: "x"; display: block; height: 2em }
#u6::before { content: "x"; display: block; margin-left: 2em }
#u7::before { content: "x"; display: block; padding: 1em }
#u8::before { content: "x"; display: block; width: calc(2em + 10px) }
#u9::before { content: "x"; display: block; width: min(2em, 100px) }
#u10::before { content: "x"; display: block; width: max(1em, 50px) }
#u11::before { content: "x"; display: block; width: clamp(10px, 2em, 100px) }
#u12::before { content: "x"; display: block; font-size: 2em; width: 3em }
#u13::before { content: "x"; display: block; font-size: 20px; width: 3em; height: 2em }
#u14::before { content: "x"; display: block; width: 3em; padding-left: 1em; border-left: 1em solid; box-sizing: border-box }
#u15::before { content: "x"; display: block; width: 50%; margin-left: 1em }
#u16::before { content: "x"; display: block; width: calc(50% - 2em) }
#u17::before { content: "x"; display: block; width: 10lh }
#u18::before { content: "x"; display: block; width: 5cap }
#u19::before { content: "x"; display: block; width: 5ic }
#u20::before { content: "x"; display: block; width: 3em; max-width: 2em }
#u21::before { content: "x"; display: block; width: 1em; min-width: 3em }
#u22::before { content: "x"; position: absolute; left: 1em; right: 2em; height: 1em }
#u23::before { content: "x"; float: left; width: 3em }
#u24::before { content: "x"; display: inline-block; width: 3em }
#u25::before { content: "x"; display: block; width: 3em; font-size: 150% }
#u26::before { content: "x"; display: block; width: 3em; box-sizing: border-box; padding: 1em }
#u27::before { content: "x"; display: block; width: 2.5em; height: 1.5em }
#u28::before { content: "x"; display: block; width: 1rem }
#u29::before { content: "x"; display: block; width: 3em; margin: 0 auto }
#u30::before { content: "x"; display: block; width: 4em; max-width: 50% }
</style>
<div class="c"><div id="u1">t</div></div>
<div class="c"><div id="u2">t</div></div>
<div class="c"><div id="u3">t</div></div>
<div class="c"><div id="u4">t</div></div>
<div class="c"><div id="u5">t</div></div>
<div class="c"><div id="u6">t</div></div>
<div class="c"><div id="u7">t</div></div>
<div class="c"><div id="u8">t</div></div>
<div class="c"><div id="u9">t</div></div>
<div class="c"><div id="u10">t</div></div>
<div class="c"><div id="u11">t</div></div>
<div class="c"><div id="u12">t</div></div>
<div class="c"><div id="u13">t</div></div>
<div class="c"><div id="u14">t</div></div>
<div class="c"><div id="u15">t</div></div>
<div class="c"><div id="u16">t</div></div>
<div class="c"><div id="u17">t</div></div>
<div class="c"><div id="u18">t</div></div>
<div class="c"><div id="u19">t</div></div>
<div class="c"><div id="u20">t</div></div>
<div class="c"><div id="u21">t</div></div>
<div class="c"><div id="u22" style="position: relative; height: 40px">t</div></div>
<div class="c"><div id="u23">t</div></div>
<div class="c"><div id="u24">t</div></div>
<div class="c"><div id="u25">t</div></div>
<div class="c"><div id="u26">t</div></div>
<div class="c"><div id="u27">t</div></div>
<div class="c"><div id="u28">t</div></div>
<div class="c"><div id="u29">t</div></div>
<div class="c"><div id="u30">t</div></div>
)HTML";
        const std::vector<Question> unit_questions = {
            {"a width of 3em", "cs('u1','::before').width", "30px"},
            {"a width of 2rem", "cs('u2','::before').width", "32px"},
            {"a height of 2em", "cs('u5','::before').height", "20px"},
            {"a margin-left of 2em", "cs('u6','::before').width", "280px"},
            {"a padding of 1em", "cs('u7','::before').width + ' ' + cs('u7','::before').height", "280px 12px"},
            {"a width of calc(2em + 10px)", "cs('u8','::before').width", "30px"},
            {"a width of min(2em, 100px)", "cs('u9','::before').width", "20px"},
            {"a width of max(1em, 50px)", "cs('u10','::before').width", "50px"},
            {"a width of clamp(10px, 2em, 100px)", "cs('u11','::before').width", "20px"},
            {"a width of 3em at a font-size of 2em", "cs('u12','::before').width + ' ' + cs('u12','::before').fontSize",
             "60px 20px"},
            {"a width of 3em and a height of 2em at 20px", "cs('u13','::before').width + ' ' + cs('u13','::before').height",
             "60px 40px"},
            {"a border-box of 3em with a padding and a border of 1em", "cs('u14','::before').width + ' ' + cs('u14','::before').height",
             "30px 12px"},
            {"a width of 50% with a margin-left of 1em", "cs('u15','::before').width", "150px"},
            {"a width of calc(50% - 2em)", "cs('u16','::before').width", "130px"},
            {"a width of 3em with max-width: 2em", "cs('u20','::before').width", "20px"},
            {"a width of 1em with min-width: 3em", "cs('u21','::before').width", "30px"},
            {"an absolute box with left: 1em, right: 2em, height: 1em", "cs('u22','::before').width + ' ' + cs('u22','::before').height",
             "270px 10px"},
            {"a float of 3em", "cs('u23','::before').width + ' ' + cs('u23','::before').height", "30px 12px"},
            {"an inline-block of 3em", "cs('u24','::before').width + ' ' + cs('u24','::before').height", "30px 12px"},
            {"a width of 3em at a font-size of 150%", "cs('u25','::before').width", "45px"},
            {"a border-box of 3em with a padding of 1em", "cs('u26','::before').width + ' ' + cs('u26','::before').height",
             "30px 32px"},
            {"a width of 2.5em and a height of 1.5em", "cs('u27','::before').width + ' ' + cs('u27','::before').height",
             "25px 15px"},
            {"a width of 1rem", "cs('u28','::before').width", "16px"},
            {"a width of 3em with auto margins", "cs('u29','::before').width", "30px"},
            {"a width of 4em with max-width: 50%", "cs('u30','::before').width", "40px"},
        };
        TestPage page(TestPage::WithUrl{});
        page.load(unit_page);
        page.js.eval(HELPERS);
        for (const auto& q : unit_questions) {
            check(std::string("units: ") + q.what, page.js.eval(q.js).to_string(), q.want);
            ++sizes;
        }
    }

    // Part 16: the computed `display` of a box that is blockified, which is
    // what an item of a flex or grid container is, and what a float and an
    // out-of-flow box are (CSS Display 3 §2.7). The originating element is
    // the container, so the box is an item when that element is a flex or a
    // grid container; a table-internal box, which cannot be an item outside
    // a table, reads `block` there. A grid item that stretches is as wide
    // as its area whatever its inner display type. Chromium 158 alone
    // answers these: jsdom 31 does not blockify a pseudo-element.
    {
        const std::string blockify_page = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#v1::before { content: "x" }
#v2::before { content: "x"; display: inline-block }
#v3::before { content: "x"; display: inline-flex }
#v4::before { content: "x"; display: inline-grid }
#v5::before { content: "x"; display: inline-table }
#v6::before { content: "x"; display: inline list-item }
#v7::before { content: "x"; float: left }
#v8::before { content: "x"; position: absolute }
#v9::before { content: "x"; float: left; display: inline-block }
#v10::before { content: "x"; position: absolute; display: inline-flex }
#v11::before { content: "x" }
#v12::before { content: "x"; display: inline-block }
#v13::before { content: "x" }
#v14::before { content: "x"; display: inline-block }
#v15::before { content: "x"; float: left }
#v16::before { content: "x"; position: absolute }
</style>
<div class="c"><div id="v1" style="display:flex">t</div></div>
<div class="c"><div id="v2" style="display:flex">t</div></div>
<div class="c"><div id="v3" style="display:flex">t</div></div>
<div class="c"><div id="v4" style="display:flex">t</div></div>
<div class="c"><div id="v5" style="display:flex">t</div></div>
<div class="c"><div id="v6" style="display:flex">t</div></div>
<div class="c"><div id="v7" style="display:flex">t</div></div>
<div class="c"><div id="v8" style="display:flex">t</div></div>
<div class="c"><div id="v9" style="display:flex">t</div></div>
<div class="c"><div id="v10" style="display:flex">t</div></div>
<div class="c"><div id="v11" style="display:grid">t</div></div>
<div class="c"><div id="v12" style="display:grid">t</div></div>
<div class="c"><div id="v13">t</div></div>
<div class="c"><div id="v14">t</div></div>
<div class="c"><div id="v15">t</div></div>
<div class="c"><div id="v16">t</div></div>
<div class="c"><div id="v17" style="display:flex"><span id="e1">s</span><span id="e2" style="display:inline-block">s</span><span id="e3" style="display:inline-flex">s</span><span id="e4" style="display:inline-table">s</span></div></div>
<div class="c"><div id="v18" style="display:grid"><span id="e5">s</span><span id="e6" style="display:inline-block">s</span></div></div>
)HTML";
        const std::string blockify_page_two = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>
body { margin: 0; font: 10px/12px monospace; }
.c { width: 300px; }
#w1::before { content: "x"; float: left; display: inline list-item }
#w2::before { content: "x"; float: left; display: inline flow-root }
#w3::before { content: "x"; position: absolute; display: inline list-item }
#w4::before { content: "x"; position: absolute; display: inline flow-root }
#w5::before { content: "x"; display: inline list-item }
#w6::before { content: "x"; display: inline flow-root }
#w7::before { content: "x"; display: inline flow }
#w8::before { content: "x"; display: inline flex }
#w9::before { content: "x"; display: inline grid }
#w10::before { content: "x"; display: inline table }
#w11::before { content: "x"; float: left; display: inline flow }
#w12::before { content: "x"; position: absolute; display: inline flow }
#w13::before { content: "x"; display: inline table-cell }
#w14::before { content: "x"; display: table-cell }
#w15::before { content: "x"; display: table-row }
#w16::before { content: "x"; display: table-caption }
#w17::before { content: "x"; display: table-column }
#w18::before { content: "x"; display: ruby }
#w19::before { content: "x"; display: inline-block; width: auto }
#w20::before { content: "x"; display: table }
</style>
<div class="c"><div id="w1">t</div></div>
<div class="c"><div id="w2">t</div></div>
<div class="c"><div id="w3">t</div></div>
<div class="c"><div id="w4">t</div></div>
<div class="c"><div id="w5" style="display:flex">t</div></div>
<div class="c"><div id="w6" style="display:flex">t</div></div>
<div class="c"><div id="w7" style="display:flex">t</div></div>
<div class="c"><div id="w8" style="display:grid">t</div></div>
<div class="c"><div id="w9" style="display:grid">t</div></div>
<div class="c"><div id="w10" style="display:grid">t</div></div>
<div class="c"><div id="w11">t</div></div>
<div class="c"><div id="w12">t</div></div>
<div class="c"><div id="w13" style="display:grid">t</div></div>
<div class="c"><div id="w14" style="display:grid">t</div></div>
<div class="c"><div id="w15" style="display:grid">t</div></div>
<div class="c"><div id="w16" style="display:grid">t</div></div>
<div class="c"><div id="w17" style="display:grid">t</div></div>
<div class="c"><div id="w18" style="display:grid">t</div></div>
<div class="c"><div id="w19" style="display:grid">t</div></div>
<div class="c"><div id="w20" style="display:grid">t</div></div>
)HTML";
        const std::vector<Question> blockify_questions = {
            {"an inline box in a flex container", "cs('v1','::before').display", "block"},
            {"an inline-block in a flex container", "cs('v2','::before').display", "block"},
            {"an inline-flex in a flex container", "cs('v3','::before').display", "flex"},
            {"an inline-grid in a flex container", "cs('v4','::before').display", "grid"},
            {"an inline-table in a flex container", "cs('v5','::before').display", "table"},
            {"an inline list-item in a flex container", "cs('v6','::before').display", "list-item"},
            {"a float in a flex container", "cs('v7','::before').display", "block"},
            {"an absolute box in a flex container", "cs('v8','::before').display", "block"},
            {"a floated inline-block in a flex container", "cs('v9','::before').display", "block"},
            {"an absolute inline-flex in a flex container", "cs('v10','::before').display", "flex"},
            {"an inline box in a grid container", "cs('v11','::before').display", "block"},
            {"an inline-block in a grid container", "cs('v12','::before').display", "block"},
            {"an inline box in a block container", "cs('v13','::before').display", "inline"},
            {"an inline-block in a block container", "cs('v14','::before').display", "inline-block"},
            {"a float in a block container", "cs('v15','::before').display", "block"},
            {"an absolute box in a block container", "cs('v16','::before').display", "block"},
            {"a floated inline list-item", "cs('w1','::before').display", "list-item"},
            {"a floated inline flow-root", "cs('w2','::before').display", "block"},
            {"an absolute inline list-item", "cs('w3','::before').display", "list-item"},
            {"an absolute inline flow-root", "cs('w4','::before').display", "block"},
            {"an inline list-item in a flex container", "cs('w5','::before').display", "list-item"},
            {"an inline flow-root in a flex container", "cs('w6','::before').display", "block"},
            {"an inline flow in a flex container", "cs('w7','::before').display", "block"},
            {"an inline flex in a grid container", "cs('w8','::before').display", "flex"},
            {"an inline grid in a grid container", "cs('w9','::before').display", "grid"},
            {"an inline table in a grid container", "cs('w10','::before').display", "table"},
            {"a floated inline flow", "cs('w11','::before').display", "block"},
            {"an absolute inline flow", "cs('w12','::before').display", "block"},
            {"an inline table-cell in a grid container", "cs('w13','::before').display", "block"},
            {"a table-cell in a grid container", "cs('w14','::before').display", "block"},
            {"a table-row in a grid container", "cs('w15','::before').display", "block"},
            {"a table-caption in a grid container", "cs('w16','::before').display", "block"},
            {"a table-column in a grid container", "cs('w17','::before').display", "block"},
            {"an inline-block of auto width in a grid container", "cs('w19','::before').display", "block"},
            {"a table in a grid container", "cs('w20','::before').display", "table"},
            {"the size of v12", "cs('v12','::before').width + ' ' + cs('v12','::before').height", "300px 12px"},
            {"the size of w8", "cs('w8','::before').width + ' ' + cs('w8','::before').height", "300px 12px"},
            {"the size of w9", "cs('w9','::before').width + ' ' + cs('w9','::before').height", "300px 12px"},
            {"the size of w10", "cs('w10','::before').width + ' ' + cs('w10','::before').height", "300px 12px"},
            {"the size of w14", "cs('w14','::before').width + ' ' + cs('w14','::before').height", "300px 12px"},
            {"the size of w15", "cs('w15','::before').width + ' ' + cs('w15','::before').height", "300px 12px"},
            {"the size of w16", "cs('w16','::before').width + ' ' + cs('w16','::before').height", "300px 12px"},
            {"the size of w17", "cs('w17','::before').width + ' ' + cs('w17','::before').height", "300px 12px"},
            {"the size of w19", "cs('w19','::before').width + ' ' + cs('w19','::before').height", "300px 12px"},
            {"the size of w20", "cs('w20','::before').width + ' ' + cs('w20','::before').height", "300px 12px"},
        };
        for (const std::string& html : {blockify_page, blockify_page_two}) {
            TestPage page(TestPage::WithUrl{});
            page.load(html);
            page.js.eval(HELPERS);
            for (const auto& q : blockify_questions) {
                // Each page answers only for the ids it holds: the question's
                // first quoted word is the id it asks about.
                const std::string js = q.js;
                const std::size_t open = js.find('\'');
                const std::size_t close = js.find('\'', open + 1);
                const std::string id = js.substr(open + 1, close - open - 1);
                const std::string got =
                    page.js.eval("(function(){var e=document.getElementById('" + id + "');return e?(" + js + "):''})()")
                        .to_string();
                if (got.empty()) continue;
                check(std::string("blockify: ") + q.what, got, q.want);
                ++sizes;
            }
        }
    }

    assert(wrong == 0);
    std::printf("      [930] %d answers on the generated boxes, %zu of them rules read by getComputedStyle and by"
                " the layout, agree with Chromium 158 and jsdom 31, and %d of a laid-out box with Chromium alone\n",
                asked, rows.size(), sizes);
}
