function OUT(s) { console.log(s); }
function adesc(p, name) {
  const d = Object.getOwnPropertyDescriptor(p, name);
  if (!d) return "none";
  return "get=" + (d.get && d.get.name) + "/" + (d.get && d.get.length) +
    " set=" + (d.set && d.set.name) + "/" + (d.set && d.set.length) +
    " e=" + d.enumerable + " c=" + d.configurable +
    " getHasProto=" + (d.get ? Object.prototype.hasOwnProperty.call(d.get, "prototype") : "-") +
    " setHasProto=" + (d.set ? Object.prototype.hasOwnProperty.call(d.set, "prototype") : "-");
}
function trial(label, fn) {
  try { const r = fn(); OUT(label + " => ok:" + r); }
  catch (e) { OUT(label + " => throw:" + e.name + ":" + e.message); }
}
function trialR(label, fn) {
  try { const r = fn(); OUT(label + " => ok:" + r); }
  catch (e) { OUT(label + " => throw:" + e.name + ":" + e.message + " isTypeErr=" + (e instanceof TypeError)); }
}
function attempt(c, prop, v) {
  try { c[prop] = v; } catch (e) { return "throw " + e.name + " :: " + e.message + " | " + c[prop]; }
  return String(c[prop]);
}
function both(kind) {
  return kind === "html" ? document.createElement("canvas").getContext("2d")
                         : new OffscreenCanvas(10, 10).getContext("2d");
}
// --- descriptor, placement, brand ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  const p = Object.getPrototypeOf(c);
  OUT(kind + " textAlign desc => " + adesc(p, "textAlign"));
  OUT(kind + " textBaseline desc => " + adesc(p, "textBaseline"));
  OUT(kind + " own textAlign => " + Object.prototype.hasOwnProperty.call(c, "textAlign") +
      " textBaseline " + Object.prototype.hasOwnProperty.call(c, "textBaseline"));
  OUT(kind + " defaults => " + c.textAlign + "/" + c.textBaseline);
  const cross = kind === "html" ? both("off") : both("html");
  const ad = Object.getOwnPropertyDescriptor(p, "textAlign") || {};
  const dget = ad.get, dset = ad.set;
  for (const [tag, recv] of [["undef", undefined], ["null", null], ["obj", {}], ["arr", []], ["num", 0], ["str", "x"], ["cross", cross], ["canvasEl", document.createElement("canvas")]]) {
    trial(kind + " get.call(" + tag + ")", () => dget.call(recv));
    trial(kind + " set.call(" + tag + ")", () => dset.call(recv, "left"));
  }
  let ran = 0;
  const bomb = { toString() { ran++; throw new Error("ran"); } };
  trial(kind + " set bad-recv bomb", () => dset.call({}, bomb));
  OUT(kind + " bomb ran => " + ran);
}
// --- enum values, conversion, retention, state participation ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  for (const v of ["start", "end", "left", "right", "center"]) {
    c.textAlign = "start"; OUT(kind + " align<-" + v + " => " + attempt(c, "textAlign", v));
  }
  for (const v of ["top", "hanging", "middle", "alphabetic", "ideographic", "bottom"]) {
    c.textBaseline = "alphabetic"; OUT(kind + " base<-" + v + " => " + attempt(c, "textBaseline", v));
  }
  c.textAlign = "center";
  for (const [tag, v] of [["upper", "CENTER"], ["padded", " center"], ["empty", ""], ["num", 4], ["null", null], ["undef", undefined], ["bool", true], ["bigint", 1n], ["arr2", ["left", "x"]], ["obj", {}]]) {
    OUT(kind + " align reject " + tag + " => " + attempt(c, "textAlign", v));
  }
  c.textBaseline = "middle";
  for (const [tag, v] of [["upper", "TOP"], ["auto", "auto"], ["num", 0], ["null", null]]) {
    OUT(kind + " base reject " + tag + " => " + attempt(c, "textBaseline", v));
  }
  for (const [tag, expr] of [
    ["prim-str", "{[Symbol.toPrimitive](h){return h==='string'?'right':'wrong';}}"],
    ["prim-num", "{[Symbol.toPrimitive](h){return h==='number'?3:'left';}}"],
    ["prim-bad", "{[Symbol.toPrimitive]:5,toString:function(){return 'left';}}"],
    ["toString", "{toString:function(){return 'end';}}"],
    ["valueOf", "{toString:function(){return {};},valueOf:function(){return 'center';}}"],
    ["prim-obj", "{[Symbol.toPrimitive]:function(){return {};}}"],
    ["prim-sym", "{[Symbol.toPrimitive]:function(){return Symbol();}}"],
    ["toString-sym", "{toString:function(){return Symbol();}}"],
  ]) {
    c.textAlign = "start";
    OUT(kind + " align conv " + tag + " => " + attempt(c, "textAlign", eval("(" + expr + ")")));
  }
  OUT(kind + " align conv Symbol => " + attempt(c, "textAlign", Symbol()));
  OUT(kind + " align conv SymbolObj => " + attempt(c, "textAlign", Object(Symbol())));
  const marker = {};
  let caught = "none";
  try { c.textAlign = { toString() { throw marker; } }; } catch (e) { caught = e; }
  OUT(kind + " align authored throw identity => " + (caught === marker) + " retained " + c.textAlign);
  c.textAlign = "right"; c.textBaseline = "bottom"; c.save();
  c.textAlign = "left"; c.textBaseline = "top"; c.restore();
  OUT(kind + " sr roundtrip => " + c.textAlign + "/" + c.textBaseline);
  c.save(); c.textAlign = "center"; c.textBaseline = "middle"; c.reset(); c.restore();
  OUT(kind + " after reset => " + c.textAlign + "/" + c.textBaseline);
  c.textAlign = "right"; c.textBaseline = "bottom"; c.canvas.width = 10;
  OUT(kind + " after resize => " + c.textAlign + "/" + c.textBaseline);
  c.direction = "rtl"; c.textAlign = "start";
  OUT(kind + " rtl start read => " + c.textAlign);
  c.direction = "ltr";
  OUT(kind + " ltr start read => " + c.textAlign);
}
// --- prototype doors ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  const p = Object.getPrototypeOf(c);
  const od = Object.getOwnPropertyDescriptor(p, "textAlign") || { get: undefined, set: undefined };
  c.textAlign = "center";
  Object.defineProperty(c, "textAlign", { value: "left", writable: true, configurable: true });
  OUT(kind + " own shadow read => " + c.textAlign);
  c.textAlign = "right";
  OUT(kind + " own shadow write => " + c.textAlign);
  delete c.textAlign;
  OUT(kind + " shadow deleted reads proto => " + c.textAlign);
  let seen = "none";
  Object.defineProperty(p, "textAlign", { get: od.get, set(v) { seen = v; }, enumerable: true, configurable: true });
  c.textAlign = "end";
  OUT(kind + " replaced setter saw => " + seen + " get-still " + c.textAlign);
  Object.defineProperty(p, "textAlign", od);
  delete p.textAlign;
  OUT(kind + " proto deleted read => " + String(c.textAlign));
  c.textAlign = "center";
  OUT(kind + " proto deleted write own => " + c.textAlign + " own=" + Object.prototype.hasOwnProperty.call(c, "textAlign"));
  delete c.textAlign;
  Object.defineProperty(p, "textAlign", od);
  OUT(kind + " proto restored read => " + c.textAlign);
}
// --- measureText alignment boxes (native rendering unchanged) ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  c.font = "20px serif";
  const box = m => [m.actualBoundingBoxLeft, m.actualBoundingBoxRight].map(v => Math.round(v * 100) / 100).join(",");
  c.textAlign = "left"; const l = box(c.measureText("WW"));
  c.textAlign = "center"; const ce = box(c.measureText("WW"));
  c.textAlign = "right"; const r = box(c.measureText("WW"));
  c.textBaseline = "alphabetic"; const a = c.measureText("WW").actualBoundingBoxAscent;
  OUT(kind + " measure align L/C/R => " + l + " " + ce + " " + r + " ascent-alpha " + a);
}
// --- cross-realm saved accessors ---
const f = document.createElement("iframe");
document.body.appendChild(f);
const W = f.contentWindow;
const bh = W.document.createElement("canvas").getContext("2d");
const bo = new W.OffscreenCanvas(10, 10).getContext("2d");
const ah = both("html"), ao = both("off");
const hsetA = (Object.getOwnPropertyDescriptor(Object.getPrototypeOf(ah), "textAlign") || {}).set;
const hgetA = (Object.getOwnPropertyDescriptor(Object.getPrototypeOf(ah), "textAlign") || {}).get;
const osetB = (Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bo), "textBaseline") || {}).set;
trialR("A set on B html", () => { hsetA.call(bh, "right"); return bh.textAlign; });
trialR("A get on B html", () => hgetA.call(bh));
trialR("B base-set on A off", () => { osetB.call(ao, "bottom"); return ao.textBaseline; });
trialR("A set bad recv realm", () => hsetA.call({}, Symbol()));
trialR("B base-set bad recv realm", () => osetB.call({}, "top"));
trialR("A set Symbol on B (conv realm)", () => hsetA.call(bh, Symbol()));
// --- removed frame: sets and conversions still land (untouched reads are
// the discarded-document reset other members share; not recorded here) ---
const f2 = document.createElement("iframe");
document.body.appendChild(f2);
const W2 = f2.contentWindow;
const rh = W2.document.createElement("canvas").getContext("2d");
const ro = new W2.OffscreenCanvas(10, 10).getContext("2d");
rh.textAlign = "center"; rh.textBaseline = "middle";
f2.remove();
if (globalThis.gc) gc();
trialR("removed html set align", () => { rh.textAlign = "right"; return rh.textAlign; });
trialR("removed html set base", () => { rh.textBaseline = "top"; return rh.textBaseline; });
trialR("removed html set base bad", () => { rh.textBaseline = "bogus"; return rh.textBaseline; });
trialR("removed html set Symbol", () => { rh.textAlign = Symbol(); });
trialR("removed html set conv", () => { rh.textAlign = { toString() { return "end"; } }; return rh.textAlign; });
trialR("removed off read align", () => ro.textAlign);
trialR("removed off set base", () => { ro.textBaseline = "top"; return ro.textBaseline; });
// --- GC reachability ---
function alive(make) {
  let ref;
  { const c = make(); ref = new WeakRef(c); c.textAlign = "center"; }
  if (globalThis.gc) gc();
  return ref.deref() !== undefined;
}
trialR("gc html ctx alive", () => alive(() => document.createElement("canvas").getContext("2d")));
trialR("gc off ctx alive", () => alive(() => new OffscreenCanvas(10, 10).getContext("2d")));
OUT("done");
