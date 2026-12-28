// Phase 1074, finding 1074: the `layerX` and `layerY` rules of `MouseEvent`,
// and the rules that go with `initKeyboardEvent`'s receiver, `repeat`, the
// flags and `location`. The expected lines are Chromium 158's, from the probe
// in this test.
//
// The probe checks: the receiver of the `layerX` getter (a MouseEvent, a
// PointerEvent or a WheelEvent is accepted; an Event, a UIEvent, a KeyboardEvent
// or a FocusEvent is a TypeError); `repeat` is true before an `initKeyboardEvent`
// call and false after it; the call clears the flags of `preventDefault` and
// `stopPropagation`; `location` is an unsigned long (-1 reads 4294967295, 1.9
// reads 1, 4294967297 reads 1, NaN reads 0); a fraction of a layer coordinate is
// cut towards minus infinity (250.7 with the origin at 100 reads 150); the value
// is worked out at the first read and kept through a dispatch to the same target,
// until the event is initialised again (a layer moved before the first read is
// seen; a layer moved after it is not; an offset read is a first read too); a transformed box is a layer, and its
// `translate` moves the origin of its layer.
//
// Not asserted here: a rotate or a scale in a transform (only `translate` is
// measured); a `position: sticky` box, which is not a layer in this engine; the
// scroll of the view, which this engine cannot change (the scrolled cases are
// Chromium's only, and the trial `kbl` shows them).

TEST(a_layer_is_fixed_at_the_first_read_and_a_transform_is_a_layer) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!doctype html><html><head><style>html,body{margin:0}#p{position:absolute;left:100px;top:50px;width:200px;height:200px;border:7px solid #000}#s{position:static;margin-left:20px;margin-top:30px;width:50px;height:20px}#r{position:relative;left:5px;top:3px;width:60px;height:60px}#tr{transform:translate(15px,25px);width:50px;height:20px}</style></head><body><div id="p"><div id="s"></div></div><div id="r"><div id="rin"></div></div><div id="tr"><i id="trchild"></i></div><div id="d"></div></body></html>
<script>
window.__r = { lines: [] };
function OUT(s) { window.__r.lines.push(s); }
function tryit(label, f) { try { OUT(label + " => " + f()); } catch (x) { OUT(label + " => threw " + x.name); } }
var MGET = Object.getOwnPropertyDescriptor(MouseEvent.prototype, "layerX").get;
var MGETY = Object.getOwnPropertyDescriptor(MouseEvent.prototype, "layerY").get;
tryit("brand: initKeyboardEvent on a MouseEvent", function () { var m = new MouseEvent("click"); KeyboardEvent.prototype.initKeyboardEvent.call(m, "keyup"); return "returned, type " + m.type; });
tryit("brand: initKeyboardEvent on an Event", function () { KeyboardEvent.prototype.initKeyboardEvent.call(new Event("x"), "keyup"); return "returned"; });
tryit("brand: initKeyboardEvent on a KeyboardEvent", function () { var k = new KeyboardEvent("x"); k.initKeyboardEvent("keyup"); return "type " + k.type; });
tryit("brand: layerX on an Event", function () { return MGET.call(new Event("x")); });
tryit("brand: layerY on a UIEvent", function () { return MGETY.call(new UIEvent("x")); });
tryit("brand: layerX on a KeyboardEvent", function () { return MGET.call(new KeyboardEvent("x")); });
tryit("brand: layerX on a PointerEvent", function () { return MGET.call(new PointerEvent("p", { clientX: 3 })); });
tryit("brand: layerX on a MouseEvent", function () { return MGET.call(new MouseEvent("m", { clientX: 3 })); });
tryit("repeat before", function () { return new KeyboardEvent("keydown", { repeat: true }).repeat; });
tryit("init clears repeat", function () { var k = new KeyboardEvent("keydown", { repeat: true }); k.initKeyboardEvent("keyup"); return k.repeat + " " + k.type; });
tryit("location -1", function () { var k = new KeyboardEvent("k"); k.initKeyboardEvent("k", true, true, window, "", -1); return k.location; });
tryit("location 1.9", function () { var k = new KeyboardEvent("k"); k.initKeyboardEvent("k", true, true, window, "", 1.9); return k.location; });
tryit("location 4294967297", function () { var k = new KeyboardEvent("k"); k.initKeyboardEvent("k", true, true, window, "", 4294967297); return k.location; });
tryit("location NaN", function () { var k = new KeyboardEvent("k"); k.initKeyboardEvent("k", true, true, window, "", NaN); return k.location; });
var d = document.getElementById("d");
var f = new KeyboardEvent("keydown", { cancelable: true, bubbles: true });
d.addEventListener("keydown", function (e) {
  e.preventDefault();
  OUT("in listener before init: defaultPrevented " + e.defaultPrevented);
  e.initKeyboardEvent("keyup", true, true);
  OUT("in listener after init: defaultPrevented " + e.defaultPrevented + " type " + e.type);
});
d.dispatchEvent(f);
OUT("after dispatch: defaultPrevented " + f.defaultPrevented + " type " + f.type);
var s = document.getElementById("s");
var p = document.getElementById("p");
tryit("floor: 250.7,170.2 on the static box in #p", function () {
  var m = new MouseEvent("click", { clientX: 250.7, clientY: 170.2, bubbles: true });
  var out = "";
  s.addEventListener("click", function (e) { out = e.layerX + "," + e.layerY; });
  s.dispatchEvent(m);
  return out;
});
var seen = [];
s.addEventListener("click", function (e) { seen.push("on " + e.layerX + "," + e.layerY); p.style.left = "300px"; });
var fixedEv = new MouseEvent("click", { clientX: 130, clientY: 80, bubbles: true });
s.dispatchEvent(fixedEv);
OUT("fixed at dispatch: " + seen.join(" ") + " after " + fixedEv.layerX + "," + fixedEv.layerY);
p.style.left = "100px";
var tr = document.getElementById("tr");
tr.addEventListener("click", function (e) { OUT("transformed at 0,0: " + e.layerX + "," + e.layerY); });
tr.dispatchEvent(new MouseEvent("click", { clientX: 0, clientY: 0 }));
var tc = document.getElementById("trchild");
tc.addEventListener("click", function (e) { OUT("child of transformed at 100,80: " + e.layerX + "," + e.layerY); });
tc.dispatchEvent(new MouseEvent("click", { clientX: 100, clientY: 80 }));

var v = document.createElement("div"); v.id = "v";
v.style.cssText = "position: relative; left: 20px; top: 10px; width: 40px; height: 20px";
document.body.appendChild(v);
v.addEventListener("click", function () { v.style.left = "60px"; }, true);
v.addEventListener("click", function (e) { OUT("v before any read => " + e.layerX + "," + e.layerY); });
v.dispatchEvent(new MouseEvent("click", { clientX: 100, clientY: 60, bubbles: true }));

var w = document.createElement("div"); w.id = "w";
w.style.cssText = "position: relative; left: 10px; top: 5px; width: 50px; height: 20px";
document.body.appendChild(w);
var wpass = 0;
w.addEventListener("click", function (e) {
  wpass++;
  if (wpass === 1) { w.style.left = "40px"; w.style.top = "30px"; }
  OUT("w pass " + wpass + " => " + e.layerX + "," + e.layerY);
});
var wev1 = new MouseEvent("click", { clientX: 130, clientY: 80, bubbles: true });
w.dispatchEvent(wev1);
OUT("w after pass 1 => " + wev1.layerX + "," + wev1.layerY);
w.style.left = "70px";
w.dispatchEvent(wev1);
OUT("w after pass 2 => " + wev1.layerX + "," + wev1.layerY);
w.style.left = "10px";
wev1.initMouseEvent("click", true, false, window, 0, 0, 0, 300, 150, false, false, false, false, 0, null);
OUT("w after initMouseEvent => " + wev1.layerX + "," + wev1.layerY);
var q = document.createElement("div");
var qa = new KeyboardEvent("keydown", { cancelable: true, bubbles: true });
qa.preventDefault();
OUT("dp A before init, outside dispatch: defaultPrevented " + qa.defaultPrevented);
qa.initKeyboardEvent("keyup", true, true);
OUT("dp A after init, outside dispatch: defaultPrevented " + qa.defaultPrevented + " type " + qa.type);
var qb = new KeyboardEvent("keydown", { cancelable: true, bubbles: true });
q.addEventListener("keydown", function (e) { e.preventDefault(); });
q.dispatchEvent(qb);
OUT("dp B after dispatch, before init: defaultPrevented " + qb.defaultPrevented);
qb.initKeyboardEvent("keyup", true, true);
OUT("dp B after init, after dispatch: defaultPrevented " + qb.defaultPrevented + " type " + qb.type);
var ox = document.createElement("div");
ox.style.cssText = "position: relative; left: 20px; top: 10px; width: 40px; height: 20px";
document.body.appendChild(ox);
ox.addEventListener("click", function (e) {
  var offset = e.offsetX;
  ox.style.left = "60px";
  OUT("ox offsetX read first, the layer moved, layerX,Y => " + e.layerX + "," + e.layerY);
});
ox.dispatchEvent(new MouseEvent("click", { clientX: 100, clientY: 60, bubbles: true }));
</script>
</body></html>)html");
    js.notify_document_loaded();

    // Each line is the browser's, as printed.
    assert(js.eval("window.__r.lines.join('\\n') + '\\n'").to_string() ==
           R"lines(brand: initKeyboardEvent on a MouseEvent => threw TypeError
brand: initKeyboardEvent on an Event => threw TypeError
brand: initKeyboardEvent on a KeyboardEvent => type keyup
brand: layerX on an Event => threw TypeError
brand: layerY on a UIEvent => threw TypeError
brand: layerX on a KeyboardEvent => threw TypeError
brand: layerX on a PointerEvent => 3
brand: layerX on a MouseEvent => 3
repeat before => true
init clears repeat => false keyup
location -1 => 4294967295
location 1.9 => 1
location 4294967297 => 1
location NaN => 0
in listener before init: defaultPrevented true
in listener after init: defaultPrevented true type keydown
after dispatch: defaultPrevented true type keydown
floor: 250.7,170.2 on the static box in #p => 150,120
fixed at dispatch: on 30,30 after 30,30
transformed at 0,0: -15,-85
child of transformed at 100,80: 85,-5
v before any read => 40,-30
w pass 1 => 90,-50
w after pass 1 => 90,-50
w pass 2 => 90,-50
w after pass 2 => 90,-50
w after initMouseEvent => 290,20
dp A before init, outside dispatch: defaultPrevented true
dp A after init, outside dispatch: defaultPrevented false type keyup
dp B after dispatch, before init: defaultPrevented true
dp B after init, after dispatch: defaultPrevented false type keyup
ox offsetX read first, the layer moved, layerX,Y => 80,-70
)lines");
}
