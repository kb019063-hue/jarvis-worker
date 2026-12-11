// Phase 1074, finding 1074: the three open items of row 101 of AGENTS.md, the
// rest of Phase 1061's `init…Event` work, which the mend in finding 1061 left
// out. The first is `KeyboardEvent.prototype.initKeyboardEvent`, and the other
// two are `layerX` and `layerY` on `MouseEvent.prototype`.
//
// A refused argument must leave the event as it was, as Phase 1061 holds the
// other `init…Event` methods to. This suite runs the refusals of
// `initKeyboardEvent` at the positions that can refuse (the type, `view`, the
// `keyIdentifier` in position five, and `location`), a call with no arguments,
// a call with one argument, and a call on an event that is being dispatched.
// The four positions that are booleans cannot refuse, so they are not refused
// here. `layerX` and `layerY` are read on a target inside an absolutely
// positioned element, on a target in a relatively positioned root-level box, on
// a target with no positioned ancestor, and on an event with no target.
//
// The lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the
// two outputs were identical before this suite was written. A line is what the
// probe printed, with the event's state before and after each refusal.
//
// Not asserted here, and not claimed. The page's scroll: `window.scrollTo` is
// a no-op in this engine, so the scrolled case of `layerX` cannot be set up
// (Chromium answers 30 for `clientY` 80 over a positioned element at top 50 with
// the view scrolled to 100, which the engine cannot reproduce). `offsetX` on a
// target inside a positioned element: Chromium answers 10, this engine answers
// the page coordinate 130, a gap of its own that this phase does not touch.
TEST(an_init_event_keeps_its_event_on_a_refused_argument) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!doctype html><html><head><style>html,body{margin:0}#p{position:absolute;left:100px;top:50px;width:200px;height:200px;border:7px solid #000}#s{position:static;margin-left:20px;margin-top:30px;width:50px;height:20px}#r{position:relative;left:5px;top:3px;width:60px;height:60px}</style></head><body><div id="p"><div id="s"></div></div><div id="r"><div id="rin"></div></div><div id="d"></div></body></html>
<script>
window.__r = { lines: [] }; function OUT(s) { window.__r.lines.push(s); }
function snap(e) {
  var out = [];
  var names = ["type", "bubbles", "cancelable", "key", "code", "location", "ctrlKey", "altKey", "shiftKey", "metaKey", "repeat", "keyCode", "charCode", "which", "isComposing"];
  for (var i = 0; i < names.length; i++) {
    var v;
    try { v = e[names[i]]; } catch (x) { v = "THREW"; }
    out.push(names[i] + "=" + String(v));
  }
  try { out.push("view=" + (e.view === window ? "window" : String(e.view))); } catch (x) { out.push("view=THREW"); }
  try { out.push("detail=" + e.detail); } catch (x) { out.push("detail=THREW"); }
  return out.join(" ");
}
function refused(label, fn) {
  var e = document.createEvent("KeyboardEvent");
  e.initEvent("pre", false, false);
  var before = snap(e);
  var err = "none";
  try { fn(e); } catch (x) { err = x.name; }
  OUT("kb " + label + " | err=" + err + " | before " + before + " | after " + snap(e));
}
refused("normal", function (e) { e.initKeyboardEvent("keydown", true, true, window, "a", 1, true, false, true, false); });
refused("view not window", function (e) { e.initKeyboardEvent("keyup", true, false, 5, "b", 0, false, true, false, true); });
refused("no args", function (e) { e.initKeyboardEvent(); });
refused("one arg", function (e) { e.initKeyboardEvent("keypress"); });
refused("keyIdentifier toString throws", function (e) {
  var bad = { toString: function () { throw new TypeError("boom"); } };
  e.initKeyboardEvent("keydown", true, true, window, bad, 0, false, false, false, false);
});
refused("location valueOf throws", function (e) {
  var bad = { valueOf: function () { throw new TypeError("boom"); } };
  e.initKeyboardEvent("keydown", true, true, window, "c", bad, false, false, false, false);
});
OUT("kb has initKeyboardEvent: " + (typeof KeyboardEvent.prototype.initKeyboardEvent));

var d = document.getElementById("d");
var first = new KeyboardEvent("keydown", { key: "x", bubbles: true, cancelable: true });
function dsnap(e) {
  return "type=" + e.type + " bubbles=" + e.bubbles + " cancelable=" + e.cancelable + " key=" + e.key +
    " location=" + e.location + " ctrl=" + e.ctrlKey + " alt=" + e.altKey + " shift=" + e.shiftKey + " meta=" + e.metaKey +
    " view=" + (e.view === window ? "window" : String(e.view));
}
d.addEventListener("keydown", function (e) {
  var err = "none";
  try { e.initKeyboardEvent("keyup", false, false, window, "y", 2, true, true, true, true); } catch (x) { err = x.name; }
  OUT("valid during dispatch: err=" + err + " | " + dsnap(e));
  err = "none";
  try { e.initKeyboardEvent(); } catch (x) { err = x.name; }
  OUT("no args during dispatch: err=" + err + " | " + dsnap(e));
  err = "none";
  var bad = { toString: function () { throw new TypeError("boom"); } };
  try { e.initKeyboardEvent("keyup", false, false, window, bad, 2, true, true, true, true); } catch (x) { err = x.name; }
  OUT("refused during dispatch: err=" + err + " | " + dsnap(e));
});
d.dispatchEvent(first);
OUT("after dispatch: " + dsnap(first));

var p = document.getElementById("p");
var s = document.getElementById("s");
var rin = document.getElementById("rin");
s.addEventListener("click", function (e) {
  OUT("static in positioned p: clientX=" + e.clientX + " clientY=" + e.clientY + " layerX=" + e.layerX + " layerY=" + e.layerY);
});
s.dispatchEvent(new MouseEvent("click", { clientX: 130, clientY: 80, bubbles: true }));
rin.addEventListener("click", function (e) {
  OUT("in relative root-level box: clientX=" + e.clientX + " clientY=" + e.clientY + " layerX=" + e.layerX + " layerY=" + e.layerY);
});
rin.dispatchEvent(new MouseEvent("click", { clientX: 30, clientY: 20 }));
var plain = new MouseEvent("click", { clientX: 30, clientY: 20 });
s.dispatchEvent(plain);
OUT("plain after dispatch to static: layerX=" + plain.layerX + " layerY=" + plain.layerY);
var fresh = new MouseEvent("click", { clientX: 30, clientY: 20 });
OUT("fresh: layerX=" + fresh.layerX + " layerY=" + fresh.layerY + " pageX=" + fresh.pageX + " pageY=" + fresh.pageY);
var init = document.createEvent("MouseEvent");
init.initMouseEvent("click", true, true, window, 0, 44, 55, 44, 55, false, false, false, false, 0, null);
OUT("initMouseEvent no target: layerX=" + init.layerX + " layerY=" + init.layerY);

</script>
</body></html>)html");
    js.notify_document_loaded();
    auto ask = [&](const char* expression) {
        return js.eval(std::string("window.__r.") + expression).to_string();
    };

    // Each line is the browser's, as printed; a refused argument's line shows
    // the same state before and after the call.
    assert(ask("lines.join('\\n') + '\\n'") ==
           R"lines(kb normal | err=none | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=keydown bubbles=true cancelable=true key= code= location=1 ctrlKey=true altKey=false shiftKey=true metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=window detail=0
kb view not window | err=TypeError | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0
kb no args | err=TypeError | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0
kb one arg | err=none | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=keypress bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0
kb keyIdentifier toString throws | err=TypeError | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0
kb location valueOf throws | err=TypeError | before type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0 | after type=pre bubbles=false cancelable=false key= code= location=0 ctrlKey=false altKey=false shiftKey=false metaKey=false repeat=false keyCode=0 charCode=0 which=0 isComposing=false view=null detail=0
kb has initKeyboardEvent: function
valid during dispatch: err=none | type=keydown bubbles=true cancelable=true key=x location=0 ctrl=false alt=false shift=false meta=false view=null
no args during dispatch: err=TypeError | type=keydown bubbles=true cancelable=true key=x location=0 ctrl=false alt=false shift=false meta=false view=null
refused during dispatch: err=TypeError | type=keydown bubbles=true cancelable=true key=x location=0 ctrl=false alt=false shift=false meta=false view=null
after dispatch: type=keydown bubbles=true cancelable=true key=x location=0 ctrl=false alt=false shift=false meta=false view=null
static in positioned p: clientX=130 clientY=80 layerX=30 layerY=30
in relative root-level box: clientX=30 clientY=20 layerX=25 layerY=17
static in positioned p: clientX=30 clientY=20 layerX=-70 layerY=-30
plain after dispatch to static: layerX=-70 layerY=-30
fresh: layerX=30 layerY=20 pageX=30 pageY=20
initMouseEvent no target: layerX=44 layerY=55
)lines");
}
