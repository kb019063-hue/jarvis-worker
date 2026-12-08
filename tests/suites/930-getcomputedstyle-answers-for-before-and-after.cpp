// Phase 930, finding 930: `getComputedStyle(el, "::before")` and
// `getComputedStyle(el, "::after")` answer the computed style of the
// generated pseudo-element, with the element as its originating element
// (CSSOM 1 §6.5).
//
// The oracle is Chromium 158.0.8127.0 and jsdom 31.0.0, measured on 8 December
// 2026 with the two installs `make diff-selectors` uses (`build/jsdom`,
// `build/reference`): every expected answer below is one both give, with three
// exceptions, named where they are: the `@container` rule of part 8, which
// jsdom does not evaluate at all; a name with no colon in part 6, which
// Chromium 158 takes for the box and jsdom 31 does not; and the
// `CSSStyleDeclaration` of part 1, whose prototype jsdom 31 does not give.
// The generated box's own cascade, which no script could ask for before this
// phase, is held as well: `resolve_pseudo_element`, which the layout asks for
// the style of the box it generates, has to pick the same rule.
TEST(getcomputedstyle_answers_for_before_and_after) {
    using namespace litebird;

    int wrong = 0;
    int asked = 0;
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
            // CSSOM 1 §6.5: a `CSSStyleDeclaration`, as Chromium 158 gives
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
    // Generated Content 3 §2.1), and so do `inherit` from an element with no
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
    // (Selectors 4 §3.2.2), as this engine's own selector parser reads them.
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
    // two pseudo-elements (Selectors 4 §3.2.2).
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
        // (Selectors 4 §17), which is not a pseudo-class's own.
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

    assert(wrong == 0);
    std::printf("      [930] %d answers on the generated boxes, %zu of them rules read by getComputedStyle and by"
                " the layout, agree with Chromium 158 and jsdom 31\n",
                asked, rows.size());
}
