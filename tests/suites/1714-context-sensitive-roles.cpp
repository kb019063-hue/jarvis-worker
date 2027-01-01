// Phase 1714: context-sensitive HTML-AAM role defaults (ROADMAP Tier 3 #34
// accessibility, step 3 of docs/tasks/1368-the-accessibility-tree-does-not-exist.md).
// header/footer are banner/contentinfo only outside a sectioning root, li is a
// listitem only inside a list, section/form take their landmark role only when
// named, and th is a rowheader only with scope="row".
TEST(context_sensitive_role_defaults) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body>"
        "<header id=h-top>top</header>"
        "<article><header id=h-art>art</header></article>"
        "<section><header id=h-sec>sec</header></section>"
        "<nav><header id=h-nav>nav</header></nav>"
        "<main><header id=h-main>main</header></main>"
        "<aside><header id=h-aside>aside</header></aside>"
        "<footer id=f-top>top</footer>"
        "<article><footer id=f-art>art</footer></article>"
        "<ul><li id=li-ul>ul</li></ul>"
        "<ol><li id=li-ol>ol</li></ol>"
        "<menu><li id=li-menu>menu</li></menu>"
        "<div><li id=li-div>div</li></div>"
        "<li id=li-bare>bare</li>"
        "<section id=s-named aria-label=\"named\">s</section>"
        "<section id=s-labelledby aria-labelledby=\"lbl\">s</section>"
        "<span id=lbl>label</span>"
        "<section id=s-plain>s</section>"
        "<form id=form-named aria-label=\"named\">f</form>"
        "<form id=form-plain>f</form>"
        "<table><tr><th id=th-row scope=\"row\">r</th>"
        "<th id=th-col scope=\"col\">c</th>"
        "<th id=th-plain>p</th></tr></table>"
        "<img id=img-empty alt=\"\">"
        "<img id=img-full alt=\"pic\">"
        "</body></html>");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var failures = [];
function check(label, fn) {
    try { if (fn() !== true) failures.push(label + ': returned non-true'); }
    catch (e) { failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e)); }
}
var r = function(id){ return document.getElementById(id).computedRole; };
check('header top', function(){ return r('h-top') === 'banner'; });
check('header in article', function(){ return r('h-art') === ''; });
check('header in section', function(){ return r('h-sec') === ''; });
check('header in nav', function(){ return r('h-nav') === ''; });
check('header in main', function(){ return r('h-main') === ''; });
check('header in aside', function(){ return r('h-aside') === ''; });
check('footer top', function(){ return r('f-top') === 'contentinfo'; });
check('footer in article', function(){ return r('f-art') === ''; });
check('li in ul', function(){ return r('li-ul') === 'listitem'; });
check('li in ol', function(){ return r('li-ol') === 'listitem'; });
check('li in menu', function(){ return r('li-menu') === 'listitem'; });
check('li in div', function(){ return r('li-div') === ''; });
check('li bare', function(){ return r('li-bare') === ''; });
check('section named', function(){ return r('s-named') === 'region'; });
check('section labelledby', function(){ return r('s-labelledby') === 'region'; });
check('section plain', function(){ return r('s-plain') === ''; });
check('form named', function(){ return r('form-named') === 'form'; });
check('form plain', function(){ return r('form-plain') === ''; });
check('th row', function(){ return r('th-row') === 'rowheader'; });
check('th col', function(){ return r('th-col') === 'columnheader'; });
check('th plain', function(){ return r('th-plain') === 'columnheader'; });
check('img empty alt', function(){ return r('img-empty') === ''; });
check('img full alt', function(){ return r('img-full') === 'img'; });
)JS");
    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << "1714 failures:\n" << failed << "\n";
    assert(failed.empty());
}
