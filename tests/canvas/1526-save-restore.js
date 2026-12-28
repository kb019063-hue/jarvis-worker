function OUT(s) { console.log(s); }
function desc(p, name) {
  const d = Object.getOwnPropertyDescriptor(p, name);
  if (!d) return "none";
  const v = d.value;
  return "w=" + d.writable + " e=" + d.enumerable + " c=" + d.configurable +
    " name=" + (v && v.name) + " len=" + (v && v.length) +
    " hasProto=" + (v ? Object.prototype.hasOwnProperty.call(v, "prototype") : "-") +
    " ctor=" + (v && v.constructor && v.constructor.name);
}
function trial(label, fn) {
  try { const r = fn(); OUT(label + " => ok:" + r); }
  catch (e) { OUT(label + " => throw:" + e.name + ":" + e.message); }
}
function trialR(label, fn) {
  try { const r = fn(); OUT(label + " => ok:" + r); }
  catch (e) { OUT(label + " => throw:" + e.name + ":" + e.message + " isTypeErr=" + (e instanceof TypeError)); }
}
function snap(tag, c) {
  OUT(tag + " => fill=" + c.fillStyle + " stroke=" + c.strokeStyle + " lw=" + c.lineWidth +
    " ga=" + c.globalAlpha + " font=" + c.font + " dir=" + c.direction +
    " tx=" + c.getTransform().e + "," + c.getTransform().f + " gco=" + c.globalCompositeOperation);
}
function both(kind) {
  return kind === "html" ? document.createElement("canvas").getContext("2d")
                         : new OffscreenCanvas(10, 10).getContext("2d");
}
// --- descriptor, placement, brand (both interfaces) ---
const hc0 = both("html"), oc0 = both("off");
const hp0 = Object.getPrototypeOf(hc0), op0 = Object.getPrototypeOf(oc0);
OUT("html save desc => " + desc(hp0, "save"));
OUT("html restore desc => " + desc(hp0, "restore"));
OUT("off save desc => " + desc(op0, "save"));
OUT("off restore desc => " + desc(op0, "restore"));
OUT("html own save => " + Object.prototype.hasOwnProperty.call(hc0, "save") + " restore " + Object.prototype.hasOwnProperty.call(hc0, "restore"));
OUT("off own save => " + Object.prototype.hasOwnProperty.call(oc0, "save") + " restore " + Object.prototype.hasOwnProperty.call(oc0, "restore"));
OUT("html save===proto => " + (hc0.save === hp0.save) + " off " + (oc0.save === op0.save));
OUT("html save name/len => " + hc0.save.name + "/" + hc0.save.length + " restore " + hc0.restore.name + "/" + hc0.restore.length);
OUT("off save name/len => " + oc0.save.name + "/" + oc0.save.length + " restore " + oc0.restore.name + "/" + oc0.restore.length);
const receivers = [["undef", undefined], ["null", null], ["obj", {}], ["arr", []], ["num", 0], ["str", "x"], ["bool", true], ["canvasEl", document.createElement("canvas")]];
for (const [tag, recv] of receivers) {
  trial("html.save.call(" + tag + ")", () => hp0.save.call(recv));
  trial("off.save.call(" + tag + ")", () => op0.save.call(recv));
}
trial("html.save on off-ctx", () => hp0.save.call(oc0));
trial("off.save on html-ctx", () => op0.save.call(hc0));
trial("html.restore on off-ctx", () => hp0.restore.call(oc0));
trial("off.restore on html-ctx", () => op0.restore.call(hc0));
trial("html.save via ctx bad", () => hc0.save.call({}));
trial("off.save via ctx bad", () => oc0.save.call({}));
// --- stack semantics ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  snap(kind + " init", c);
  trial(kind + " empty restore", () => c.restore());
  snap(kind + " after-empty", c);
  c.fillStyle = "#ff0000"; c.lineWidth = 5; c.globalAlpha = 0.5; c.font = "20px serif";
  c.direction = "rtl"; c.translate(10, 20); c.globalCompositeOperation = "multiply";
  trial(kind + " save ret", () => c.save());
  c.fillStyle = "#00ff00"; c.lineWidth = 9; c.globalAlpha = 0.25; c.font = "30px monospace";
  c.direction = "ltr"; c.translate(1, 2); c.globalCompositeOperation = "screen";
  snap(kind + " changed", c);
  trial(kind + " restore ret", () => c.restore());
  snap(kind + " restored", c);
  c.save(); c.fillStyle = "#000001"; c.save(); c.fillStyle = "#000002"; c.save(); c.fillStyle = "#000003";
  c.restore(); OUT(kind + " nest1 => " + c.fillStyle);
  c.restore(); OUT(kind + " nest2 => " + c.fillStyle);
  c.restore(); OUT(kind + " nest3 => " + c.fillStyle);
  c.restore(); OUT(kind + " nest4-underflow => " + c.fillStyle);
  const bomb = { valueOf() { throw new Error("valueOf-ran"); }, toString() { throw new Error("toString-ran"); },
                 [Symbol.toPrimitive]() { throw new Error("prim-ran"); } };
  trial(kind + " save(bomb)", () => { c.save(bomb); return "ran"; });
  trial(kind + " restore(bomb)", () => { c.restore(bomb); return "ran"; });
  trial(kind + " save(Symbol)", () => { c.save(Symbol()); return "ran"; });
  trial(kind + " restore(Symbol)", () => { c.restore(Symbol()); return "ran"; });
  const g = c.createLinearGradient(0, 0, 1, 1); g.addColorStop(0, "#ffffff");
  c.fillStyle = g; c.save(); c.fillStyle = "#123456"; c.restore();
  OUT(kind + " gradient identity => " + (c.fillStyle === g));
  c.fillStyle = "rgba(255,0,0,0.5)"; c.save(); c.fillStyle = "#00ff00"; c.restore();
  OUT(kind + " translucent => " + c.fillStyle);
  c.fillStyle = "#ff0000"; c.save(); c.fillStyle = "#00ff00"; c.reset(); c.restore();
  OUT(kind + " after reset+restore => " + c.fillStyle + " font=" + c.font);
  // resize clears state and stack
  c.fillStyle = "#ff0000"; c.save(); c.fillStyle = "#00ff00";
  c.canvas.width = 10;
  OUT(kind + " after resize fill => " + c.fillStyle);
  c.restore();
  OUT(kind + " after resize+restore fill => " + c.fillStyle);
}
// --- prototype doors, shadows, offscreen mirrors ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  const p = Object.getPrototypeOf(c);
  const origSave = p.save;
  let stubCalls = 0;
  p.save = function () { stubCalls++; };
  c.save();
  OUT(kind + " proto-stub calls => " + stubCalls + " ownAfterReplace " + Object.prototype.hasOwnProperty.call(c, "save"));
  p.save = origSave;
  c.save = function () { return "mine"; };
  p.save = function () { stubCalls += 100; };
  OUT(kind + " shadow wins => " + c.save() + " calls " + stubCalls);
  delete p.save;
  OUT(kind + " shadow after proto delete => " + c.save());
  delete c.save;
  OUT(kind + " after shadow delete, save is => " + typeof c.save);
  p.save = origSave;
  trial(kind + " proto save writable", () => { p.save = origSave; return "set"; });
}
{
  const c = both("off");
  Object.defineProperty(c, "fillStyle", { value: "rgb(9, 9, 9)", writable: true, configurable: true });
  c.save(); c.restore();
  OUT("off shadow fillStyle after sr => " + c.fillStyle);
  delete c.fillStyle;
  c.save(); c.fillStyle = "#010203"; c.restore();
  OUT("off mirror fillStyle after sr => " + c.fillStyle);
  let setterRan = 0;
  Object.defineProperty(c, "lineWidth", { get() { return 42; }, set(v) { setterRan++; }, configurable: true });
  c.save(); c.restore();
  OUT("off lineWidth setter => ran " + setterRan + " get " + c.lineWidth);
  delete c.lineWidth;
  c.lineWidth = 6; c.save(); c.lineWidth = 2; c.restore();
  OUT("off lineWidth mirror after sr => " + c.lineWidth);
}
// --- cross-realm saved methods ---
const f = document.createElement("iframe");
document.body.appendChild(f);
const W = f.contentWindow;
const bh = W.document.createElement("canvas").getContext("2d");
const bo = new W.OffscreenCanvas(10, 10).getContext("2d");
const Ahtml = both("html"), Aoff = both("off");
trialR("A saved html.save on B ctx", () => { Ahtml.save.call(bh); bh.fillStyle = "#ff0000"; bh.restore.call(bh); return bh.fillStyle; });
trialR("A saved off.save on B ctx", () => { Aoff.save.call(bo); return "saved"; });
trialR("B saved html.save on A ctx", () => { bh.save.call(Ahtml); return "saved"; });
trialR("A saved html.save bad recv realm", () => { Ahtml.save.call({}); });
trialR("A saved off.save bad recv realm", () => { Aoff.save.call({}); });
trialR("B saved html.save bad recv realm", () => { bh.save.call({}); });
trialR("B saved off.save bad recv realm", () => { bo.save.call({}); });
// --- removed frame ---
const f2 = document.createElement("iframe");
document.body.appendChild(f2);
const W2 = f2.contentWindow;
const rh = W2.document.createElement("canvas").getContext("2d");
const ro = new W2.OffscreenCanvas(10, 10).getContext("2d");
ro.fillStyle = "#ff0000"; ro.save(); ro.fillStyle = "#00ff00"; ro.restore();
f2.remove();
if (globalThis.gc) gc();
trialR("removed html save", () => { rh.save(); return "did"; });
trialR("removed html restore", () => { rh.restore(); return "did"; });
rh.fillStyle = "#0000ff"; rh.save(); rh.fillStyle = "#00ff00"; rh.restore();
OUT("removed html inert fill => " + rh.fillStyle);
trialR("removed html save bad recv", () => { rh.save.call({}); });
OUT("removed off restore => fill=" + ro.fillStyle);
// --- GC reachability ---
function alive(make) {
  let ref;
  {
    const c = make();
    ref = new WeakRef(c);
    c.fillStyle = "#ff0000"; c.save();
  }
  if (globalThis.gc) gc();
  return ref.deref() !== undefined;
}
trial("gc html ctx alive", () => alive(() => document.createElement("canvas").getContext("2d")));
trial("gc off ctx alive", () => alive(() => new OffscreenCanvas(10, 10).getContext("2d")));
OUT("done");
