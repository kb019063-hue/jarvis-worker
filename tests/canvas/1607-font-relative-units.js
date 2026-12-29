function OUT(s) { console.log(s); }
function trial(c, tag, v) {
  c.font = "16px serif";
  try { c.font = v; } catch (e) { OUT(tag + " [" + v + "] => THROW " + e.name + ":" + e.message); return; }
  OUT(tag + " [" + v + "] => " + c.font);
}
function both(kind) {
  return kind === "off" ? new OffscreenCanvas(10, 10).getContext("2d")
                        : document.createElement("canvas").getContext("2d");
}
document.documentElement.style.cssText = "font-size:40px;font-family:serif;line-height:50px;";
document.body.style.cssText = "font-family:monospace;font-size:20px;line-height:30px;";
// --- Detached canvases before any connected assignment: the document's
// root slot captures the phantom 16px default root at the first detached
// root-relative resolution, and detached element units use a surrogate
// 10px sans. A lone generic `monospace` shorthand scales the surrogate
// and the bare root values by 13/16, but not `rem`, not percentages
// inside calc(), and not lengths inside calc() (except calc(100%)).
{
  const c = both("det");
  for (const v of ["1em serif", "1ch serif", "1ex serif", "1cap serif", "1ic serif", "1lh serif",
    "1ch monospace", "1ex monospace", "1cap monospace", "1ic monospace", "1lh monospace", "1em monospace",
    "1ch sans-serif", "1ch cursive", "1ch fantasy", "1ch system-ui", "1ch ui-monospace",
    "1ch \"monospace\"", "1ch monospace, monospace", "1ch ZZNonexistentZZ",
    "bold 1ch serif", "italic 1ex serif", "bold 1ch monospace", "2ch monospace", "0.5ex serif",
    "100% serif", "100% monospace",
    "calc(1em) serif", "calc(1ch) serif", "calc(1ex) serif", "calc(1lh) serif",
    "calc(1em) monospace", "calc(1ch) monospace", "calc(1ex) monospace", "calc(1lh) monospace", "calc(1ic) monospace",
    "calc(100%) monospace", "calc(100%) serif", "calc(50% + 1em) monospace",
    "calc(50%) monospace", "calc(50% * 2) monospace", "calc(100% + 0px) monospace",
    "calc(50% + 50%) monospace", "min(50%, 30px) monospace", "min(50%, 4.5px) monospace",
    "clamp(10%, 50%, 30%) monospace",
    "1rem serif", "1rlh serif", "1rex serif", "1rch serif", "1rcap serif", "1ric serif",
    "calc(1rem) serif", "calc(1rlh) serif", "calc(1rex) serif", "calc(1rch) serif", "calc(1rcap) serif", "calc(1ric) serif",
    "calc(1rem + 1px) serif",
    "1rem monospace", "1rlh monospace", "1rex monospace", "1rch monospace", "1rcap monospace", "1ric monospace",
    "calc(1rem) monospace", "calc(1rlh) monospace", "calc(1rex) monospace", "calc(1rch) monospace", "calc(1rcap) monospace", "calc(1ric) monospace",
    "10vw serif", "10vh serif"]) {
    trial(c, "det", v);
  }
}
// --- Connected: viewport units resolve against the 800x600 window.
{
  const c = both("conn");
  document.body.appendChild(c.canvas);
  for (const v of ["10vw serif", "10vh serif", "10vmin serif", "10vmax serif", "1vw serif", "1vh serif",
    "10svw serif", "10svh serif", "10svmin serif", "10svmax serif",
    "10lvw serif", "10lvh serif", "10lvmin serif", "10lvmax serif",
    "10dvw serif", "10dvh serif", "10dvmin serif", "10dvmax serif",
    "10vi serif", "10vb serif", "1rem serif"]) {
    trial(c, "conn-vp", v);
  }
  c.canvas.remove();
}
// Connected scenario divs: the element's font is the determinant.
function scenario(label, style, vals) {
  const div = document.createElement("div");
  div.style.cssText = style;
  document.body.appendChild(div);
  const c = document.createElement("canvas").getContext("2d");
  div.appendChild(c.canvas);
  for (const v of vals) trial(c, label, v);
  div.remove();
}
scenario("serif16", "font-family:serif;font-size:16px;", ["1ch serif", "1ex serif", "1cap serif", "1ic serif", "1lh serif", "1ch monospace"]);
scenario("serif24", "font-family:serif;font-size:24px;", ["1ex serif", "1cap serif", "1ch serif"]);
scenario("serif40-italic", "font-family:serif;font-size:40px;font-style:italic;", ["1ex serif", "1cap serif", "1ch serif"]);
scenario("serif20-bold", "font-family:serif;font-size:20px;font-weight:700;", ["1ch serif", "1ex serif"]);
scenario("sans16", "font-family:sans-serif;font-size:16px;", ["1ch serif", "1ex serif", "1cap serif", "1lh serif"]);
scenario("mono40", "font-family:monospace;font-size:40px;", ["1ch serif", "1ex serif", "1cap serif"]);
scenario("mono20-italic", "font-family:monospace;font-size:20px;font-style:italic;", ["1ex serif", "1cap serif", "1ch serif"]);
scenario("unset40", "font-size:40px;", ["1ex serif", "1cap serif", "1ch serif", "1lh serif"]);
scenario("nonexist40", "font-family:ZZNonexistentZZ;font-size:40px;", ["1ex serif", "1cap serif", "1ch serif"]);
scenario("vert", "font-family:monospace;font-size:20px;writing-mode:vertical-rl;", ["10vi serif", "10vb serif"]);
// Root-relative units follow the root element. Each group sets the root
// style wholesale and uses a freshly appended canvas, so the reading is
// the root's current font (Chromium resolves against its cached root
// style, refreshed when a new element's style is computed).
function rootScenario(label, cssText, vals) {
  document.documentElement.style.cssText = cssText;
  const c = document.createElement("canvas").getContext("2d");
  document.body.appendChild(c.canvas);
  for (const v of vals) trial(c, label, v);
  c.canvas.remove();
}
rootScenario("root40", "font-size:40px;font-family:serif;line-height:50px;",
  ["1rch serif", "1ric serif", "1rlh serif", "1rem serif", "calc(1rch + 1px) serif"]);
rootScenario("root20", "font-size:20px;font-family:serif;line-height:50px;",
  ["1rex serif", "1rcap serif", "1rch serif"]);
rootScenario("root-unsetfam", "font-size:40px;line-height:50px;",
  ["1rex serif", "1rcap serif", "1rch serif", "1rlh serif"]);
document.documentElement.style.cssText = "font-size:40px;font-family:serif;line-height:50px;";
// --- calc() sizes, connected (element 20px monospace lh30, root 40px).
{
  const c = both("conn");
  document.body.appendChild(c.canvas);
  for (const v of [
    "calc(20px) serif", "calc(1em + 5px) serif", "calc(2 * 10px) serif", "calc(10px * 2) serif",
    "calc(10px / 2 / 5) serif", "calc(10px + 5px * 2) serif", "calc(20px / 2 * 3) serif",
    "calc(100% / 2) serif", "calc(10px + 50%) serif", "calc(50% * 2) serif",
    "calc(10vw + 5%) serif", "calc(1lh + 10%) serif", "calc(1ch + 1ex) serif",
    "calc((10px + 5px) * 2) serif", "calc(20px - -5px) serif", "CALC(20PX) serif", "calc(1e2px) serif",
    "min(30px, 1em) serif", "max(30px, 1em) serif", "min(20px) serif",
    "clamp(5px, 1em, 15px) serif", "clamp(5px, 100px, 15px) serif", "clamp(50px, 100px, 15px) serif",
    "calc(min(30px, 1em) + 2px) serif", "min(calc(10px), calc(20px)) serif",
    "min(calc(1px * infinity), 5px) serif", "calc(1px * infinity) serif", "calc(10px / 0) serif",
    "calc(1px * NaN) serif", "max(calc(1px * NaN), 5px) serif", "calc(-5px) serif", "calc(5px - 10px) serif",
    "calc(infinity * 0px) serif", "calc(-infinity * 1px) serif", "calc(10px / (1 - 1)) serif",
    "150% serif", "larger serif", "smaller serif",
    // Invalid: previous font (16px serif after the preset) is retained.
    "calc(1em+5px) serif", "calc(1em +5px) serif", "calc(1em+ 5px) serif", "calc(-(5px)) serif",
    "clamp(1px, 2px) serif", "calc(2 * 3) serif", "calc(20) serif", "calc(1px + 2) serif",
    "calc(10px + (2 * 3px)) serif", "calc() serif", "calc(10px +) serif", "calc(10px 5px) serif",
    "calc(var(--x)) serif", "calc(small) serif", "calc(10px * 2px) serif", "calc(10px / 2px) serif",
    "-5px serif", "75% 20px serif",
  ]) trial(c, "conn-calc", v);
  c.canvas.remove();
}
// Weight (bare fractions quantise to quarters for serialisation; calc
// weights clamp to 1..1000) and oblique calc().
{
  const c = both("conn");
  document.body.appendChild(c.canvas);
  for (const v of [
    "700.9 20px serif", "700.1 20px serif", "700.5 20px serif", "700.24 20px serif", "700.25 20px serif",
    "400.24 20px serif", "400.26 20px serif", "399.99 20px serif", "0.5 20px serif", "1001 20px serif",
    "calc(700) 20px serif", "calc(700.9) 20px serif", "calc(700.24) 20px serif", "calc(400 + 300) 20px serif",
    "calc(0) 20px serif", "calc(-100) 20px serif", "calc(1001) 20px serif", "calc(NaN) 20px serif",
    "calc(infinity) 20px serif", "min(700, 800) 20px serif", "clamp(100, 700, 900) 20px serif",
    "calc(700) calc(20px) serif", "bold calc(700) 20px serif", "calc(10px) serif",
    "oblique 20px serif", "oblique 20deg 20px serif", "oblique -20deg 20px serif", "oblique 100deg 20px serif",
    "oblique calc(14deg) 20px serif", "oblique calc(20deg) 20px serif", "oblique calc(100deg) 20px serif",
    "oblique calc(-14deg) 20px serif", "oblique calc(20px) serif", "oblique min(14deg, 20deg) 20px serif",
    "italic 20px serif",
  ]) trial(c, "conn-weight", v);
  for (const v of [
    "20px/1.5 serif", "20px/30px serif", "20px/calc(1.5) serif", "20px/calc(1px * 2) serif",
    "20px/calc(14deg) serif", "20px/calc(10px + 2) serif", "20px/1rlh serif", "20px/1vi serif",
    "20px/calc(-1) serif", "20px/min(1.5, 2) serif", "20px/normal serif",
  ]) trial(c, "conn-lh", v);
  c.canvas.remove();
}
// --- Offscreen: fixed references, percentages against zero.
{
  const c = both("off");
  for (const v of ["1em serif", "1rem serif", "1ic serif", "1ric serif", "1ex serif", "1rex serif",
    "1ch serif", "1cap serif", "1lh serif", "1rch serif", "1rcap serif", "1rlh serif",
    "100% serif", "larger serif", "smaller serif", "10vw serif", "10vh serif",
    "calc(1em + 1rem) serif", "calc(1ex + 1rex) serif", "calc(1ic + 1ric) serif", "calc(100%) serif",
    "calc(1ch) serif", "calc(10vw) serif", "min(20px, 1em) serif", "calc(700) 20px serif"]) {
    trial(c, "off", v);
  }
}
// --- Iframe document (fresh slot): a connected assignment there captures
// the live root snapshot; detached reads use it frozen, even after the
// root later changes size.
{
  const f = document.createElement("iframe");
  document.body.appendChild(f);
  const w = f.contentWindow;
  w.document.documentElement.style.cssText = "font-size:40px;font-family:serif;line-height:50px;";
  w.document.body.style.cssText = "font-family:monospace;font-size:15px;line-height:22px;";
  const cc = w.document.createElement("canvas").getContext("2d");
  w.document.body.appendChild(cc.canvas);
  trial(cc, "iframe-conn", "20px serif");
  trial(cc, "iframe-conn", "1rem serif");
  trial(cc, "iframe-conn", "1rlh serif");
  trial(cc, "iframe-conn", "1em serif");
  trial(cc, "iframe-conn", "1ch serif");
  const dc = w.document.createElement("canvas").getContext("2d");
  trial(dc, "iframe-det", "1rem serif");
  trial(dc, "iframe-det", "1rlh serif");
  trial(dc, "iframe-det", "1rch serif");
  trial(dc, "iframe-det", "1ric serif");
  trial(dc, "iframe-det", "1rlh monospace");
  trial(dc, "iframe-det", "calc(1rlh) monospace");
  trial(dc, "iframe-det", "1em serif");
  trial(dc, "iframe-det", "1ch serif");
  w.document.documentElement.style.fontSize = "24px";
  trial(dc, "iframe-det24", "1rem serif");
  const cc2 = w.document.createElement("canvas").getContext("2d");
  w.document.body.appendChild(cc2.canvas);
  trial(cc2, "iframe-conn24", "1rem serif");
}
OUT("done");
