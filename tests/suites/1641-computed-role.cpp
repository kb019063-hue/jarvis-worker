// Phase 1641: computed role per HTML-AAM (ROADMAP Tier 3 #34 accessibility).
TEST(computed_role_defaults_and_attribute) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body>"
        "<nav id=n></nav>"
        "<main id=m></main>"
        "<button id=b></button>"
        "<h1 id=h></h1>"
        "<a id=al href=\"/x\">link</a>"
        "<a id=an>no href</a>"
        "<input id=it type=\"checkbox\">"
        "<input id=itb type=\"button\">"
        "<img id=ii alt=\"pic\">"
        "<img id=in>"
        "<div id=d role=\"tab\">tabbed</div>"
        "<div id=e></div>"
        "</body></html>");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var failures = [];
function check(label, fn) {
    try { if (fn() !== true) failures.push(label + ': returned non-true'); }
    catch (e) { failures.push(label + ': unexpected ' + (e && e.name ? e.name + ': ' + e.message : e)); }
}
var r = function(id){ return document.getElementById(id).computedRole; };
check('nav', function(){ return r('n') === 'navigation'; });
check('main', function(){ return r('m') === 'main'; });
check('button', function(){ return r('b') === 'button'; });
check('h1', function(){ return r('h') === 'heading'; });
check('a href', function(){ return r('al') === 'link'; });
check('a nohref', function(){ return r('an') === ''; });
check('input checkbox', function(){ return r('it') === 'checkbox'; });
check('input button', function(){ return r('itb') === 'button'; });
check('img alt', function(){ return r('ii') === 'img'; });
check('img noalt', function(){ return r('in') === ''; });
check('div role=tab', function(){ return r('d') === 'tab'; });
check('div plain', function(){ return r('e') === ''; });
)JS");
    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << "1641 failures:\n" << failed << "\n";
    assert(failed.empty());
}
