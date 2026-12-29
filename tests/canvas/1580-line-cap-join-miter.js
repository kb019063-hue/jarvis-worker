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
function attemptNum(c, v) {
  c.miterLimit = 3;
  return attempt(c, "miterLimit", v);
}
function both(kind) {
  return kind === "html" ? document.createElement("canvas").getContext("2d")
                         : new OffscreenCanvas(10, 10).getContext("2d");
}
const PROPS = ["lineCap", "lineJoin", "miterLimit"];
function brandValue(prop) {
  return prop === "miterLimit" ? 2 : (prop === "lineCap" ? "round" : "bevel");
}
// --- descriptor, placement, brand ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  const p = Object.getPrototypeOf(c);
  OUT(kind + " proto ctor => " + (p.constructor && p.constructor.name));
  for (const prop of PROPS) {
    OUT(kind + " " + prop + " desc => " + adesc(p, prop));
    OUT(kind + " own " + prop + " => " + Object.prototype.hasOwnProperty.call(c, prop) + " default " + c[prop]);
  }
  const cross = kind === "html" ? both("off") : both("html");
  for (const prop of PROPS) {
    const ad = Object.getOwnPropertyDescriptor(p, prop) || {};
    const dget = ad.get, dset = ad.set;
    for (const [tag, recv] of [["undef", undefined], ["null", null], ["obj", {}], ["arr", []], ["num", 0], ["str", "x"], ["cross", cross], ["canvasEl", document.createElement("canvas")], ["other", both(kind)]]) {
      trial(kind + " " + prop + " get.call(" + tag + ")", () => tag === "other" ? String(dget.call(recv)) : dget.call(recv));
      trial(kind + " " + prop + " set.call(" + tag + ")", () => dset.call(recv, brandValue(prop)));
    }
    let ran = 0;
    const bomb = prop === "miterLimit"
      ? { [Symbol.toPrimitive]() { ran++; throw new Error("ran"); } }
      : { toString() { ran++; throw new Error("ran"); } };
    trial(kind + " " + prop + " set bad-recv bomb", () => dset.call({}, bomb));
    OUT(kind + " " + prop + " bomb ran => " + ran);
  }
}
// --- lineCap / lineJoin enum values, conversion and retention ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  for (const v of ["butt", "round", "square"]) {
    c.lineCap = "butt"; OUT(kind + " cap<-" + v + " => " + attempt(c, "lineCap", v));
  }
  for (const v of ["miter", "round", "bevel"]) {
    c.lineJoin = "miter"; OUT(kind + " join<-" + v + " => " + attempt(c, "lineJoin", v));
  }
  c.lineCap = "round";
  for (const [tag, v] of [["upper", "ROUND"], ["padded", " round"], ["empty", ""], ["num", 4], ["null", null], ["undef", undefined], ["bool", true], ["bigint", 1n], ["arr1", ["square"]], ["arr2", ["square", "x"]], ["obj", {}], ["strObj", Object("square")], ["newStr", new String("butt")]]) {
    OUT(kind + " cap reject " + tag + " => " + attempt(c, "lineCap", v));
  }
  c.lineJoin = "bevel";
  for (const [tag, v] of [["upper", "BEVEL"], ["padded", " bevel"], ["miter-alias", "mitre"], ["num", 0], ["null", null], ["undef", undefined], ["arr1", ["round"]], ["strObj", Object("round")], ["newStr", new String("miter")]]) {
    OUT(kind + " join reject " + tag + " => " + attempt(c, "lineJoin", v));
  }
  for (const [tag, expr] of [
    ["prim-str", "{[Symbol.toPrimitive](h){return h==='string'?'square':'wrong';}}"],
    ["prim-num", "{[Symbol.toPrimitive](h){return h==='number'?3:'round';}}"],
    ["prim-bad", "{[Symbol.toPrimitive]:5,toString:function(){return 'square';}}"],
    ["toString", "{toString:function(){return 'square';}}"],
    ["valueOf", "{toString:function(){return {};},valueOf:function(){return 'butt';}}"],
    ["prim-obj", "{[Symbol.toPrimitive]:function(){return {};}}"],
    ["prim-sym", "{[Symbol.toPrimitive]:function(){return Symbol();}}"],
    ["toString-sym", "{toString:function(){return Symbol();}}"],
  ]) {
    c.lineCap = "butt";
    OUT(kind + " cap conv " + tag + " => " + attempt(c, "lineCap", eval("(" + expr + ")")));
  }
  OUT(kind + " cap conv Symbol => " + attempt(c, "lineCap", Symbol()));
  OUT(kind + " cap conv SymbolObj => " + attempt(c, "lineCap", Object(Symbol())));
  const marker = {};
  let caught = "none";
  try { c.lineCap = { toString() { throw marker; } }; } catch (e) { caught = e; }
  OUT(kind + " cap authored throw identity => " + (caught === marker) + " retained " + c.lineCap);
  OUT(kind + " join conv toString => " + attempt(c, "lineJoin", { toString() { return "round"; } }));
  OUT(kind + " join conv Symbol => " + attempt(c, "lineJoin", Symbol()));
}
// --- miterLimit numeric values, conversion, retention and state ---
for (const kind of ["html", "off"]) {
  const c = both(kind);
  for (const [tag, expr] of [
    ["one", "1"], ["zero", "0"], ["negzero", "-0"], ["negative", "-2"], ["tiny5e-324", "5e-324"],
    ["point1", "0.1"], ["third", "1/3"], ["int16777217", "16777217"], ["fltmax", "3.4028234663852886e38"],
    ["overflt", "1e39"], ["huge1e308", "1e308"], ["inf", "Infinity"], ["neginf", "-Infinity"],
    ["nan", "NaN"], ["null", "null"], ["undef", "undefined"], ["emptystr", "''"], ["str2.5", "'2.5'"],
    ["strspace", "' 3.25 '"], ["strpx", "'3px'"], ["strhex", "'0x10'"], ["strexp", "'1e2'"],
    ["strplusdot", "'+.5'"], ["strinf", "'Infinity'"], ["strnan", "'NaN'"], ["true", "true"], ["false", "false"],
    ["bigint", "1n"], ["arrEmpty", "[]"], ["arr2.5", "[2.5]"], ["arr2", "[2,3]"], ["objDefault", "{}"],
    ["boxed2.5", "Object(2.5)"], ["date0", "new Date(0)"], ["date2000", "new Date(2000)"],
  ]) {
    OUT(kind + " miter " + tag + " => " + attemptNum(c, eval("(" + expr + ")")));
  }
  for (const [tag, expr] of [
    ["prim-num", "{[Symbol.toPrimitive](h){return h==='number'?2.5:'9';}}"],
    ["prim-str", "{[Symbol.toPrimitive](h){return h==='string'?'2.5':9;}}"],
    ["prim-bad", "{[Symbol.toPrimitive]:5,valueOf:function(){return 2.5;}}"],
    ["valueOf-first", "{valueOf:function(){return 9;},toString:function(){return '2.5';}}"],
    ["valueOf-str", "{valueOf:function(){return '2.5';}}"],
    ["toString-only", "{toString:function(){return '2.5';},valueOf:function(){return {};}}"],
    ["prim-obj", "{[Symbol.toPrimitive]:function(){return {};}}"],
    ["prim-sym", "{[Symbol.toPrimitive]:function(){return Symbol();}}"],
    ["valueOf-sym", "{valueOf:function(){return Symbol();},toString:function(){return '2.5';}}"],
    ["valueOf-bigint", "{valueOf:function(){return 1n;}}"],
  ]) {
    OUT(kind + " miter conv " + tag + " => " + attemptNum(c, eval("(" + expr + ")")));
  }
  OUT(kind + " miter conv Symbol => " + attemptNum(c, Symbol()));
  OUT(kind + " miter conv SymbolObj => " + attemptNum(c, Object(Symbol())));
  const marker = {};
  let caught = "none";
  c.miterLimit = 3;
  try { c.miterLimit = { valueOf() { throw marker; } }; } catch (e) { caught = e; }
  OUT(kind + " miter authored throw identity => " + (caught === marker) + " retained " + c.miterLimit);
  c.lineCap = "round"; c.lineJoin = "bevel"; c.miterLimit = 4; c.save();
  c.lineCap = "square"; c.lineJoin = "round"; c.miterLimit = 7; c.restore();
  OUT(kind + " sr roundtrip => " + c.lineCap + "/" + c.lineJoin + "/" + c.miterLimit);
  c.save(); c.lineCap = "square"; c.lineJoin = "round"; c.miterLimit = 7; c.reset(); c.restore();
  OUT(kind + " after reset => " + c.lineCap + "/" + c.lineJoin + "/" + c.miterLimit);
  c.lineCap = "round"; c.lineJoin = "bevel"; c.miterLimit = 4; c.canvas.width = 10;
  OUT(kind + " after resize => " + c.lineCap + "/" + c.lineJoin + "/" + c.miterLimit);
}
// --- prototype doors ---
const DOORS = [
  { name: "lineCap", before: "round", shadow: "butt", shadowWrite: "square", replaced: "round" },
  { name: "lineJoin", before: "bevel", shadow: "miter", shadowWrite: "round", replaced: "bevel" },
  { name: "miterLimit", before: 3, shadow: 4, shadowWrite: 5, replaced: 6 },
];
for (const kind of ["html", "off"]) {
  for (const door of DOORS) {
    const c = both(kind);
    const p = Object.getPrototypeOf(c);
    const name = door.name;
    const od = Object.getOwnPropertyDescriptor(p, name) || { get: undefined, set: undefined };
    c[name] = door.before;
    Object.defineProperty(c, name, { value: door.shadow, writable: true, configurable: true });
    OUT(kind + " " + name + " own shadow read => " + c[name]);
    c[name] = door.shadowWrite;
    OUT(kind + " " + name + " own shadow write => " + c[name]);
    delete c[name];
    OUT(kind + " " + name + " shadow deleted reads proto => " + c[name]);
    let seen = "none";
    Object.defineProperty(p, name, { get: od.get, set(v) { seen = v; }, enumerable: true, configurable: true });
    c[name] = door.replaced;
    OUT(kind + " " + name + " replaced setter saw => " + seen + " get-still " + c[name]);
    Object.defineProperty(p, name, od);
    delete p[name];
    OUT(kind + " " + name + " proto deleted read => " + String(c[name]));
    c[name] = door.shadowWrite;
    OUT(kind + " " + name + " proto deleted write own => " + c[name] + " own=" + Object.prototype.hasOwnProperty.call(c, name));
    delete c[name];
    Object.defineProperty(p, name, od);
    OUT(kind + " " + name + " proto restored read => " + c[name]);
  }
}
// --- cross-realm saved accessors ---
const f = document.createElement("iframe");
document.body.appendChild(f);
const W = f.contentWindow;
const bh = W.document.createElement("canvas").getContext("2d");
const bo = new W.OffscreenCanvas(10, 10).getContext("2d");
const ah = both("html"), ao = both("off");
const hdescCap = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(ah), "lineCap") || {};
const hsetCap = hdescCap.set, hgetCap = hdescCap.get;
const hdescJoin = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(ah), "lineJoin") || {};
const hsetJoin = hdescJoin.set;
const odescMiter = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(bo), "miterLimit") || {};
const osetMiter = odescMiter.set, ogetMiter = odescMiter.get;
trialR("A cap-set on B html", () => { hsetCap.call(bh, "square"); return bh.lineCap; });
trialR("A cap-get on B html", () => hgetCap.call(bh));
trialR("A join-set on B html", () => { hsetJoin.call(bh, "bevel"); return bh.lineJoin; });
trialR("B miter-set on A off", () => { osetMiter.call(ao, 6); return ao.miterLimit; });
trialR("B miter-get on A off", () => ogetMiter.call(ao));
trialR("A cap-set bad recv realm", () => hsetCap.call({}, Symbol()));
trialR("A join-set bad recv realm", () => hsetJoin.call({}, { toString() { return "round"; } }));
trialR("B miter-set bad recv realm", () => osetMiter.call({}, Symbol()));
trialR("A cap-set Symbol on B (conv realm)", () => hsetCap.call(bh, Symbol()));
trialR("B miter-set Symbol on A (conv realm)", () => osetMiter.call(ao, Symbol()));
// --- removed frame: sets and conversions still land (untouched reads are
// the discarded-document reset other members share; not recorded here) ---
const f2 = document.createElement("iframe");
document.body.appendChild(f2);
const W2 = f2.contentWindow;
const rh = W2.document.createElement("canvas").getContext("2d");
const ro = new W2.OffscreenCanvas(10, 10).getContext("2d");
rh.lineCap = "round"; rh.lineJoin = "bevel"; rh.miterLimit = 4;
ro.lineCap = "round"; ro.lineJoin = "bevel"; ro.miterLimit = 4;
f2.remove();
if (globalThis.gc) gc();
trialR("removed html set cap", () => { rh.lineCap = "square"; return rh.lineCap; });
trialR("removed html set join", () => { rh.lineJoin = "round"; return rh.lineJoin; });
trialR("removed html set miter", () => { rh.miterLimit = 7; return rh.miterLimit; });
trialR("removed html set cap bad", () => { rh.lineCap = "bogus"; return rh.lineCap; });
trialR("removed html set join bad", () => { rh.lineJoin = "bogus"; return rh.lineJoin; });
trialR("removed html set miter bad", () => { rh.miterLimit = -1; return rh.miterLimit; });
trialR("removed html set cap Symbol", () => { rh.lineCap = Symbol(); });
trialR("removed html set miter Symbol", () => { rh.miterLimit = Symbol(); });
trialR("removed html set cap conv", () => { rh.lineCap = { toString() { return "butt"; } }; return rh.lineCap; });
trialR("removed html set join conv", () => { rh.lineJoin = { toString() { return "miter"; } }; return rh.lineJoin; });
trialR("removed html set miter conv", () => { rh.miterLimit = { valueOf() { return 8; } }; return rh.miterLimit; });
trialR("removed off set cap", () => { ro.lineCap = "square"; return ro.lineCap; });
trialR("removed off set join", () => { ro.lineJoin = "round"; return ro.lineJoin; });
trialR("removed off set miter", () => { ro.miterLimit = 9; return ro.miterLimit; });
// --- GC reachability ---
function alive(make) {
  let ref;
  { const c = make(); ref = new WeakRef(c); c.lineCap = "round"; c.lineJoin = "bevel"; c.miterLimit = 4; }
  if (globalThis.gc) gc();
  return ref.deref() !== undefined;
}
trialR("gc html ctx alive", () => alive(() => document.createElement("canvas").getContext("2d")));
trialR("gc off ctx alive", () => alive(() => new OffscreenCanvas(10, 10).getContext("2d")));
OUT("done");
