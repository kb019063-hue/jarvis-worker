// Phase 1556: a background's position keeps its four-value form. The row
// (`docs/tasks/1155-a-layered-backgrounds-computed-position-is-out-of-order.md`)
// named two pieces — a layered `background`'s computed position out of order
// where a layer names no position, and a one-layer `background` dropping a
// later longhand's list — and both verify against Chromium 158 line for line
// on the main this pull request branched from (the row-172 mends landed after
// the row's tables were taken at `253661e`); the suite pins them so they stay.
// What the verification probe found still open is the position grammar's own
// ground, and that is this phase's work:
//
// A three- or four-word edge-offset form is kept whole and stored horizontal
// part first (`center left 10px` is stored `left 10px center`, `bottom 20px
// left 10px` is `left 10px bottom 20px`), computes to the two components the
// browser answers (`left 10px top 20px` is `10px 20px`, `right 10px bottom
// 20px` is `calc(100% - 10px) calc(100% - 20px)`, `right 10%` is `90%`,
// `right 125%` is `-25%`, a near-edge calc is evaluated — `left calc(10px +
// 1px) top 20px` is `11px 20px`), and feeds the shorthand layer store, which
// used to cut the position to its first two words. `background-position-x`
// and `-y` compute their own edge offsets (`right 10px` is `calc(100% -
// 10px)`) and compose the pair (`background-position-x: right` is `100% 0%`).
// A `background` declaration the grammar refuses — a colour on a layer above
// the bottom, a second colour (`red blue`) — declares no longhand: the six
// list-valued computed reads answer their initial values and the colour is
// transparent, where the engine answered `''` for the lists and kept the last
// colour word it could find. `mask-position`'s four-word form resolves by the
// same rules, its percents as arithmetic (`right 10%` is `90%`).
//
// Every string below was read beside Chromium 158.0.8127.0 through
// tools/watch/chrome.sh, on the probe pages this phase measured (bp1–bp16 in
// the pull request's notes) and on the page of this suite.
TEST(a_background_position_keeps_its_four_values) {
    using namespace litebird;
    TestPage page;
    page.load(R"HTML(
<style>
#r1 { background-position: left 10px center; }
#r2 { background: red blue; color: green; }
#r3 { background: red, none right bottom; }
</style>
<div id="p"></div>
<div id="r1"></div>
<div id="r2"></div>
<div id="r3"></div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var store = {};
var p = document.getElementById('p');
function attrs(html){ p.removeAttribute('style'); p.setAttribute('style', html); }
function sp(prop, v){ p.removeAttribute('style'); p.style.setProperty(prop, v); }
// -- the row's first piece: the position list, three doors each
attrs('background: none, none right bottom');
store['A1'] = getComputedStyle(p).backgroundPosition;
p.style.setProperty('background-image', 'none');
store['A2'] = getComputedStyle(p).backgroundPosition;
sp('background', 'none, none right bottom');
store['A3'] = getComputedStyle(p).backgroundPosition;
attrs('background: none, none center, none blue');
store['B1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none, none center / cover');
store['C1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none, linear-gradient(red, blue) right');
store['D1'] = getComputedStyle(p).backgroundPosition;
// -- the keyword table: one keyword on its own axis, slots in place
attrs('background: none left, none right');
store['E1'] = getComputedStyle(p).backgroundPosition;
sp('background', 'none left, none right');
store['E3'] = getComputedStyle(p).backgroundPosition;
attrs('background: none 10px 20px, none, none');
store['F1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none 1px 2px, none, none 5px 6px');
store['G1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none center, none left, none red');
store['H1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none 1px 2px, none 3px 4px, none 5px 6px');
store['I1'] = getComputedStyle(p).backgroundPosition;
attrs('background: none left, none right');
store['E1r'] = getComputedStyle(p).backgroundRepeat;
// -- the row's second piece: the shorthand after a longhand list
p.removeAttribute('style');
sp('background', 'red');
p.style.setProperty('background-position', 'left top, right bottom');
store['J1'] = p.style.cssText;
store['J2'] = p.style.background;
store['J3'] = getComputedStyle(p).background;
store['J4'] = getComputedStyle(p).backgroundPosition;
p.removeAttribute('style');
sp('background', 'red');
p.style.setProperty('background-repeat', 'no-repeat, repeat-x');
store['K1'] = p.style.cssText;
store['K2'] = p.style.background;
store['K3'] = getComputedStyle(p).background;
// -- the four-value forms, computed and stored
sp('background-position', 'left 10px top 20px');
store['Vc'] = getComputedStyle(p).backgroundPosition;
store['Vd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'right 10px bottom 20px');
store['Wc'] = getComputedStyle(p).backgroundPosition;
store['Wd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'left 10px top');
store['Xc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'center left 10px');
store['Yc'] = getComputedStyle(p).backgroundPosition;
store['Yd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'left 10px, right 20px');
store['Zc'] = getComputedStyle(p).backgroundPosition;
attrs('background-position: left 10px top 20px');
store['AAc'] = getComputedStyle(p).backgroundPosition;
store['AAcss'] = p.style.cssText;
sp('background-position', 'bottom 20px left 10px');
store['AKc'] = getComputedStyle(p).backgroundPosition;
store['AKd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'right 10% bottom 20%');
store['ALc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'left calc(10px + 1px) top 20px');
store['AMc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'right 12% bottom 20px');
store['CAc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'right 12.5% bottom 20px');
store['DAc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'right 125% bottom 20px');
store['DFc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'left 12.5% top');
store['DEc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'bottom 12.5% left 20px');
store['DHc'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'calc(10px + 1px) 20px');
store['ASc'] = getComputedStyle(p).backgroundPosition;
store['ASd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'calc(10% + 5px) center');
store['ATc'] = getComputedStyle(p).backgroundPosition;
store['ATd'] = p.style.getPropertyValue('background-position');
sp('background-position', 'left calc(10px + 1px)');
store['AT2c'] = getComputedStyle(p).backgroundPosition;
store['AT2d'] = p.style.getPropertyValue('background-position');
sp('background-position', 'calc(2 * 5px) 20px');
store['AT3c'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'min(30px, 40px) center');
store['AT4c'] = getComputedStyle(p).backgroundPosition;
sp('background-position', 'calc(10px + 1px)');
store['AT5c'] = getComputedStyle(p).backgroundPosition;
store['AT5d'] = p.style.getPropertyValue('background-position');
sp('background-position', '10px');
store['AT6c'] = getComputedStyle(p).backgroundPosition;
store['AT6d'] = p.style.getPropertyValue('background-position');
sp('background-position', '25%');
store['AT7c'] = getComputedStyle(p).backgroundPosition;
store['AT7d'] = p.style.getPropertyValue('background-position');
sp('background-position', '0');
store['AT8c'] = getComputedStyle(p).backgroundPosition;
store['AT8d'] = p.style.getPropertyValue('background-position');
// -- the four-value form in a shorthand layer, kept and resolved
sp('background', 'none left 10px top 20px, none');
store['Oc'] = getComputedStyle(p).backgroundPosition;
store['Od'] = p.style.background;
sp('background', 'none left 10px top 20px / cover, none');
store['ANc'] = getComputedStyle(p).backgroundPosition;
store['ANd'] = p.style.background;
sp('background', 'none left 10px top 20px, none right bottom');
store['AWc'] = getComputedStyle(p).backgroundPosition;
store['AWd'] = p.style.background;
// -- the single axes and the pair they compose
sp('background-position-x', 'right 10px');
store['AHx'] = getComputedStyle(p).backgroundPositionX;
store['AHp'] = getComputedStyle(p).backgroundPosition;
sp('background-position-y', 'bottom 20px');
store['AIy'] = getComputedStyle(p).backgroundPositionY;
store['AIp'] = getComputedStyle(p).backgroundPosition;
sp('background-position-x', 'right');
store['AXx'] = getComputedStyle(p).backgroundPositionX;
store['AXp'] = getComputedStyle(p).backgroundPosition;
sp('background-position-y', 'bottom');
store['AYy'] = getComputedStyle(p).backgroundPositionY;
store['AYp'] = getComputedStyle(p).backgroundPosition;
// -- a background the grammar refuses declares no longhand
attrs('background: red, none right bottom');
store['R3pos'] = getComputedStyle(p).backgroundPosition;
store['R3img'] = getComputedStyle(p).backgroundImage;
store['R3rep'] = getComputedStyle(p).backgroundRepeat;
store['R3size'] = getComputedStyle(p).backgroundSize;
store['R3col'] = getComputedStyle(p).backgroundColor;
store['R3css'] = p.style.cssText;
attrs('background: red blue');
store['BZ2'] = getComputedStyle(p).background;
store['BZ2col'] = getComputedStyle(p).backgroundColor;
attrs('background: red, none right bottom');
store['AZ1'] = getComputedStyle(p).background;
// -- the same refusals in a rule, and the form a rule stores
store['r1c'] = getComputedStyle(document.getElementById('r1')).backgroundPosition;
store['r2c'] = getComputedStyle(document.getElementById('r2')).backgroundColor;
store['r2img'] = getComputedStyle(document.getElementById('r2')).backgroundImage;
store['r3pos'] = getComputedStyle(document.getElementById('r3')).backgroundPosition;
store['r3img'] = getComputedStyle(document.getElementById('r3')).backgroundImage;
// -- mask-position resolves its four-word form by the same rules
sp('mask-position', 'right 10px bottom 20px');
store['AG'] = getComputedStyle(p).maskPosition;
sp('mask-position', 'right 10% bottom 20%');
store['AU'] = getComputedStyle(p).maskPosition;
sp('mask-position', 'left calc(10px + 1px) top');
store['AV'] = getComputedStyle(p).maskPosition;
)JS");
    // The row's first piece: the position list, three doors each.
    assert(js.eval("store['A1']").to_string() == "0% 0%, 100% 100%");
    assert(js.eval("store['A2']").to_string() == "0% 0%");
    assert(js.eval("store['A3']").to_string() == "0% 0%, 100% 100%");
    assert(js.eval("store['B1']").to_string() == "0% 0%, 50% 50%, 0% 0%");
    assert(js.eval("store['C1']").to_string() == "0% 0%, 50% 50%");
    assert(js.eval("store['D1']").to_string() == "0% 0%, 100% 50%");
    // The keyword table: one keyword on its own axis, slots in place.
    assert(js.eval("store['E1']").to_string() == "0% 50%, 100% 50%");
    assert(js.eval("store['E3']").to_string() == "0% 50%, 100% 50%");
    assert(js.eval("store['F1']").to_string() == "10px 20px, 0% 0%, 0% 0%");
    assert(js.eval("store['G1']").to_string() == "1px 2px, 0% 0%, 5px 6px");
    assert(js.eval("store['H1']").to_string() == "50% 50%, 0% 50%, 0% 0%");
    assert(js.eval("store['I1']").to_string() == "1px 2px, 3px 4px, 5px 6px");
    assert(js.eval("store['E1r']").to_string() == "repeat, repeat");
    // The row's second piece: the shorthand after a longhand list.
    assert(js.eval("store['J1']").to_string() == "background: left top, right bottom red;");
    assert(js.eval("store['J2']").to_string() == "left top, right bottom red");
    assert(js.eval("store['J3']").to_string() ==
           "rgb(255, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box");
    assert(js.eval("store['J4']").to_string() == "0% 0%");
    assert(js.eval("store['K1']").to_string() == "background: no-repeat, repeat-x red;");
    assert(js.eval("store['K2']").to_string() == "no-repeat, repeat-x red");
    assert(js.eval("store['K3']").to_string() ==
           "rgb(255, 0, 0) none no-repeat scroll 0% 0% / auto padding-box border-box");
    // The four-value forms, computed and stored.
    assert(js.eval("store['Vc']").to_string() == "10px 20px");
    assert(js.eval("store['Vd']").to_string() == "left 10px top 20px");
    assert(js.eval("store['Wc']").to_string() == "calc(100% - 10px) calc(100% - 20px)");
    assert(js.eval("store['Wd']").to_string() == "right 10px bottom 20px");
    assert(js.eval("store['Xc']").to_string() == "10px 0%");
    assert(js.eval("store['Yc']").to_string() == "10px 50%");
    assert(js.eval("store['Yd']").to_string() == "left 10px center");
    assert(js.eval("store['Zc']").to_string() == "0% 10px");
    assert(js.eval("store['AAc']").to_string() == "10px 20px");
    assert(js.eval("store['AAcss']").to_string() == "background-position: left 10px top 20px;");
    assert(js.eval("store['AKc']").to_string() == "10px calc(100% - 20px)");
    assert(js.eval("store['AKd']").to_string() == "left 10px bottom 20px");
    assert(js.eval("store['ALc']").to_string() == "90% 80%");
    assert(js.eval("store['AMc']").to_string() == "11px 20px");
    assert(js.eval("store['CAc']").to_string() == "88% calc(100% - 20px)");
    assert(js.eval("store['DAc']").to_string() == "87.5% calc(100% - 20px)");
    assert(js.eval("store['DFc']").to_string() == "-25% calc(100% - 20px)");
    assert(js.eval("store['DEc']").to_string() == "12.5% 0%");
    assert(js.eval("store['DHc']").to_string() == "20px 87.5%");
    // A calc in the pair keeps its store text and answers its value where it
    // holds no percentage; one with a percentage waits for the box.
    assert(js.eval("store['ASc']").to_string() == "11px 20px");
    assert(js.eval("store['ASd']").to_string() == "calc(11px) 20px");
    assert(js.eval("store['ATc']").to_string() == "calc(10% + 5px) 50%");
    assert(js.eval("store['ATd']").to_string() == "calc(10% + 5px) center");
    assert(js.eval("store['AT2c']").to_string() == "0% 11px");
    assert(js.eval("store['AT2d']").to_string() == "left calc(11px)");
    assert(js.eval("store['AT3c']").to_string() == "10px 20px");
    assert(js.eval("store['AT4c']").to_string() == "30px 50%");
    assert(js.eval("store['AT5c']").to_string() == "11px 50%");
    assert(js.eval("store['AT5d']").to_string() == "calc(11px) center");
    // A lone length is the x offset and the y centres, a bare `0` is `0px`.
    assert(js.eval("store['AT6c']").to_string() == "10px 50%");
    assert(js.eval("store['AT6d']").to_string() == "10px center");
    assert(js.eval("store['AT7c']").to_string() == "25% 50%");
    assert(js.eval("store['AT7d']").to_string() == "25% center");
    assert(js.eval("store['AT8c']").to_string() == "0px 50%");
    assert(js.eval("store['AT8d']").to_string() == "0px center");
    // The four-value form in a shorthand layer, kept and resolved.
    assert(js.eval("store['Oc']").to_string() == "10px 20px, 0% 0%");
    assert(js.eval("store['Od']").to_string() == "none left 10px top 20px, none");
    assert(js.eval("store['ANc']").to_string() == "10px 20px, 0% 0%");
    assert(js.eval("store['ANd']").to_string() == "none left 10px top 20px / cover, none");
    assert(js.eval("store['AWc']").to_string() == "10px 20px, 100% 100%");
    assert(js.eval("store['AWd']").to_string() == "none left 10px top 20px, none right bottom");
    // The single axes and the pair they compose.
    assert(js.eval("store['AHx']").to_string() == "calc(100% - 10px)");
    assert(js.eval("store['AHp']").to_string() == "calc(100% - 10px) 0%");
    assert(js.eval("store['AIy']").to_string() == "calc(100% - 20px)");
    assert(js.eval("store['AIp']").to_string() == "0% calc(100% - 20px)");
    assert(js.eval("store['AXx']").to_string() == "100%");
    assert(js.eval("store['AXp']").to_string() == "100% 0%");
    assert(js.eval("store['AYy']").to_string() == "100%");
    assert(js.eval("store['AYp']").to_string() == "0% 100%");
    // A background the grammar refuses declares no longhand.
    assert(js.eval("store['R3pos']").to_string() == "0% 0%");
    assert(js.eval("store['R3img']").to_string() == "none");
    assert(js.eval("store['R3rep']").to_string() == "repeat");
    assert(js.eval("store['R3size']").to_string() == "auto");
    assert(js.eval("store['R3col']").to_string() == "rgba(0, 0, 0, 0)");
    assert(js.eval("store['R3css']").to_string() == "");
    assert(js.eval("store['BZ2']").to_string() ==
           "rgba(0, 0, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box");
    assert(js.eval("store['BZ2col']").to_string() == "rgba(0, 0, 0, 0)");
    assert(js.eval("store['AZ1']").to_string() ==
           "rgba(0, 0, 0, 0) none repeat scroll 0% 0% / auto padding-box border-box");
    // The same refusals in a rule, and the form a rule stores.
    assert(js.eval("store['r1c']").to_string() == "10px 50%");
    assert(js.eval("store['r2c']").to_string() == "rgba(0, 0, 0, 0)");
    assert(js.eval("store['r2img']").to_string() == "none");
    assert(js.eval("store['r3pos']").to_string() == "0% 0%");
    assert(js.eval("store['r3img']").to_string() == "none");
    // mask-position resolves its four-word form by the same rules.
    assert(js.eval("store['AG']").to_string() == "calc(100% - 10px) calc(100% - 20px)");
    assert(js.eval("store['AU']").to_string() == "90% 80%");
    assert(js.eval("store['AV']").to_string() == "0% 0%");
}
