function OUT(s) { console.log(s); }
// Phase 1687: WebAssembly multiple memories (3.0 multi-memory).
// Graded against Chromium 158 via tools/watch/try.sh and runnable standalone
// with Node (node tests/computed/1687-multi-memory-cases.js).

var MODS = {
  core: [0,97,115,109,1,0,0,0,1,23,5,96,1,127,1,127,96,0,1,126,96,0,1,127,96,3,127,127,127,0,96,0,0,3,15,14,0,0,0,1,2,0,0,0,3,3,3,3,3,4,5,10,3,1,1,4,1,2,3,1,0,4,7,168,1,18,8,109,49,95,97,103,97,105,110,2,1,2,109,48,2,0,2,109,49,2,1,2,109,50,2,2,8,114,101,97,100,48,95,117,56,0,0,8,114,101,97,100,49,95,117,56,0,1,8,114,101,97,100,50,95,117,56,0,2,6,119,105,100,116,104,115,0,3,5,115,105,122,101,115,0,4,5,103,114,111,119,48,0,5,5,103,114,111,119,49,0,6,5,103,114,111,119,50,0,7,5,102,105,108,108,50,0,8,11,99,111,112,121,95,49,95,116,111,95,50,0,9,11,99,111,112,121,95,50,95,116,111,95,48,0,10,5,105,110,105,116,49,0,11,5,105,110,105,116,50,0,12,12,100,114,111,112,95,112,97,115,115,105,118,101,0,13,12,1,3,10,236,1,14,7,0,32,0,45,0,0,11,8,0,32,0,45,64,1,8,11,8,0,32,0,45,64,2,0,11,100,0,65,4,66,136,142,152,168,192,224,128,129,1,55,67,1,64,65,0,68,0,0,0,0,0,0,12,64,57,67,1,80,65,0,67,0,0,16,192,56,66,1,88,65,0,65,240,255,3,59,65,1,92,65,196,0,65,255,0,58,0,0,65,4,41,67,1,64,65,0,43,67,1,80,65,0,42,66,1,88,187,160,176,65,0,46,65,1,92,65,196,0,44,0,0,106,172,124,124,11,16,0,63,0,65,16,116,63,1,65,8,116,63,2,114,114,11,6,0,32,0,64,0,11,6,0,32,0,64,1,11,6,0,32,0,64,2,11,11,0,32,0,32,1,32,2,252,11,2,11,12,0,32,0,32,1,32,2,252,10,2,1,11,12,0,32,0,32,1,32,2,252,10,0,2,11,12,0,32,0,32,1,32,2,252,8,2,1,11,12,0,32,0,32,1,32,2,252,8,2,2,11,5,0,252,9,2,11,11,32,3,0,65,0,11,5,65,76,80,72,65,2,1,65,8,11,6,66,82,65,86,79,33,1,7,80,65,83,83,73,86,69],
  alias: [0,97,115,109,1,0,0,0,1,17,3,96,0,0,96,2,127,127,1,127,96,3,127,127,127,1,127,2,37,3,3,101,110,118,2,109,48,2,1,1,4,3,101,110,118,2,109,49,2,1,1,4,3,101,110,118,7,111,110,95,103,114,111,119,0,0,3,4,3,1,2,1,5,4,1,1,1,2,7,74,6,2,101,48,2,0,2,101,49,2,1,2,101,50,2,2,18,97,108,105,97,115,95,115,116,111,114,101,49,95,108,111,97,100,48,0,1,14,103,114,111,119,49,95,116,104,101,110,95,114,119,48,0,2,17,104,111,115,116,95,103,114,111,119,95,116,104,101,110,95,114,119,0,3,10,55,3,15,0,32,0,32,1,54,66,1,0,32,0,40,2,0,11,19,0,32,0,64,1,26,32,1,32,2,54,2,0,32,1,40,2,0,11,17,0,16,0,32,0,32,1,54,2,0,32,0,40,66,1,0,11],
  explicitMem0: [0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,3,2,1,0,5,3,1,0,1,7,5,1,1,114,0,0,10,10,1,8,0,65,0,40,64,0,0,11],
  badLoadMemIdx: [0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,3,2,1,0,5,5,2,0,0,0,0,10,10,1,8,0,65,0,40,66,2,0,11],
  badLoadAlign: [0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,3,2,1,0,5,5,2,0,0,0,0,10,10,1,8,0,65,0,40,69,1,0,11],
  badCopyMemIdx: [0,97,115,109,1,0,0,0,1,4,1,96,0,0,3,2,1,0,5,5,2,0,0,0,0,10,14,1,12,0,65,0,65,0,65,0,252,10,0,2,11],
  badDataMemIdx: [0,97,115,109,1,0,0,0,5,5,2,0,1,0,1,11,7,1,2,2,65,0,11,0]
};

function u8(arr) { return new Uint8Array(arr); }
function leb(v) {
  var out = [];
  do { var b = v & 0x7f; v >>>= 7; if (v) b |= 0x80; out.push(b); } while (v);
  return out;
}
function manyMemoriesModule(n) {
  var countBytes = leb(n);
  var secLen = countBytes.length + 2 * n;
  var lenBytes = leb(secLen);
  var out = new Uint8Array(9 + lenBytes.length + secLen);
  out.set([0x00,0x61,0x73,0x6d, 0x01,0x00,0x00,0x00, 0x05], 0);
  out.set(lenBytes, 9);
  out.set(countBytes, 9 + lenBytes.length);
  return out;
}
function errTag(fn) {
  try { fn(); return "ok"; }
  catch (e) {
    if (e instanceof WebAssembly.CompileError) return "CompileError";
    if (e instanceof WebAssembly.LinkError) return "LinkError";
    if (e instanceof WebAssembly.RuntimeError) return "RuntimeError";
    return e.name;
  }
}

// 1. Validation & binary format
OUT("validate | 3-memory module => " + WebAssembly.validate(u8(MODS.core)));
OUT("validate | 2-import + 1-defined module => " + WebAssembly.validate(u8(MODS.alias)));
OUT("validate | explicit mem0 flag 0x40 => " + WebAssembly.validate(u8(MODS.explicitMem0)));
OUT("validate | load mem2 of 2 => " + WebAssembly.validate(u8(MODS.badLoadMemIdx)) + ":" + errTag(function () { new WebAssembly.Module(u8(MODS.badLoadMemIdx)); }));
OUT("validate | load bad align 0x45 => " + WebAssembly.validate(u8(MODS.badLoadAlign)) + ":" + errTag(function () { new WebAssembly.Module(u8(MODS.badLoadAlign)); }));
OUT("validate | memory.copy mem2 of 2 => " + WebAssembly.validate(u8(MODS.badCopyMemIdx)) + ":" + errTag(function () { new WebAssembly.Module(u8(MODS.badCopyMemIdx)); }));
OUT("validate | data segment mem2 of 2 => " + WebAssembly.validate(u8(MODS.badDataMemIdx)) + ":" + errTag(function () { new WebAssembly.Module(u8(MODS.badDataMemIdx)); }));
OUT("validate | 100000 memories => " + WebAssembly.validate(manyMemoriesModule(100000)));
OUT("validate | 100001 memories => " + WebAssembly.validate(manyMemoriesModule(100001)) + ":" + errTag(function () { new WebAssembly.Module(manyMemoriesModule(100001)); }));

// 2. Explicit mem0 load execution
OUT("explicit-mem0 | run => " + errTag(function () {
  var inst = new WebAssembly.Instance(new WebAssembly.Module(u8(MODS.explicitMem0)));
  if (inst.exports.r() !== 0) throw new Error("unexpected");
}));

// 3. Core multi-memory instantiation, reflection, active data, loads/stores, bulk ops, grow
(function () {
  var mod;
  try { mod = new WebAssembly.Module(u8(MODS.core)); }
  catch (e) {
    OUT("core | compile => " + e.name);
    return;
  }
  OUT("core | compile => ok");

  var expKinds = WebAssembly.Module.exports(mod).filter(function (d) { return d.kind === "memory"; }).map(function (d) { return d.name; }).join(",");
  OUT("core | module memory exports => " + expKinds);

  var inst = new WebAssembly.Instance(mod);
  var x = inst.exports;
  OUT("core | distinct exported memories => " + [x.m0 instanceof WebAssembly.Memory, x.m1 instanceof WebAssembly.Memory, x.m2 instanceof WebAssembly.Memory, x.m0 !== x.m1, x.m1 !== x.m2, x.m1 === x.m1_again].join(","));
  OUT("core | initial byteLengths => " + [x.m0.buffer.byteLength, x.m1.buffer.byteLength, x.m2.buffer.byteLength].join(","));

  var s0 = String.fromCharCode(x.read0_u8(0), x.read0_u8(1), x.read0_u8(2), x.read0_u8(3), x.read0_u8(4));
  var s1 = String.fromCharCode(x.read1_u8(0), x.read1_u8(1), x.read1_u8(2), x.read1_u8(3), x.read1_u8(4), x.read1_u8(5));
  OUT("core | active data segments => " + s0 + "|" + s1 + "|m0[8]=" + x.read0_u8(8));
  OUT("core | empty m2 bulk oob traps => " + errTag(function () { x.fill2(0, 1, 1); }) + ":" + errTag(function () { x.copy_1_to_2(0, 0, 1); }));
  OUT("core | scalar widths across m0/m1 => " + String(x.widths()));
  OUT("core | initial memory.size => 0x" + x.sizes().toString(16));

  var b0 = x.m0.buffer;
  var b1 = x.m1.buffer;
  var old1 = x.grow1(1);
  var over1 = x.grow1(1);
  OUT("core | grow m1 isolation => old=" + old1 + ",over=" + over1 + ",b0.det=" + b0.detached + ",b1.det=" + b1.detached + ",sizes=0x" + x.sizes().toString(16));

  if (typeof x.m2.toResizableBuffer === "function") {
    var rb2 = x.m2.toResizableBuffer();
    var old2 = x.grow2(2);
    OUT("core | grow m2 resizable => old=" + old2 + ",rb2.det=" + rb2.detached + ",rb2.len=" + rb2.byteLength);
  } else {
    var old2f = x.grow2(2);
    OUT("core | grow m2 resizable => old=" + old2f + ",rb2.det=false,rb2.len=" + x.m2.buffer.byteLength);
  }

  x.fill2(100, 0x5a, 4);
  OUT("core | memory.fill m2 => " + [x.read2_u8(99), x.read2_u8(100), x.read2_u8(103), x.read2_u8(104), x.read0_u8(100)].join(","));

  x.copy_1_to_2(200, 8, 6);
  var copied2 = String.fromCharCode(x.read2_u8(200), x.read2_u8(201), x.read2_u8(202), x.read2_u8(203), x.read2_u8(204), x.read2_u8(205));
  x.copy_2_to_0(300, 200, 5);
  var copied0 = String.fromCharCode(x.read0_u8(300), x.read0_u8(301), x.read0_u8(302), x.read0_u8(303), x.read0_u8(304));
  OUT("core | cross-memory copy => " + copied2 + "|" + copied0);

  x.init1(40, 0, 7);
  x.init2(50, 3, 4);
  var p1 = String.fromCharCode(x.read1_u8(32), x.read1_u8(33), x.read1_u8(34), x.read1_u8(35));
  var p2 = String.fromCharCode(x.read2_u8(50), x.read2_u8(51), x.read2_u8(52), x.read2_u8(53));
  x.drop_passive();
  var dropZero = errTag(function () { x.init1(40, 0, 0); });
  var dropNonZero = errTag(function () { x.init2(50, 0, 1); });
  OUT("core | passive init + data.drop => " + p1 + "|" + p2 + "|zero=" + dropZero + "|nonzero=" + dropNonZero);

  var cloned = structuredClone(mod);
  var cx = new WebAssembly.Instance(cloned).exports;
  OUT("core | structuredClone module => " + (cloned instanceof WebAssembly.Module) + ":" + String.fromCharCode(cx.read1_u8(0), cx.read1_u8(1), cx.read1_u8(2), cx.read1_u8(3), cx.read1_u8(4), cx.read1_u8(5)));
})();

// 4. Imports, LinkError on second memory, and same-Memory aliasing across slots 0 and 1
(function () {
  var mod;
  try { mod = new WebAssembly.Module(u8(MODS.alias)); }
  catch (e) { OUT("alias | compile => " + e.name); return; }
  OUT("alias | compile => ok");

  var impNames = WebAssembly.Module.imports(mod).map(function (d) { return d.name + ":" + d.kind; }).join(",");
  OUT("alias | module imports => " + impNames);

  var good0 = new WebAssembly.Memory({initial: 1, maximum: 4});
  var badMin = new WebAssembly.Memory({initial: 0, maximum: 4});
  var badMax = new WebAssembly.Memory({initial: 1, maximum: 5});
  var noop = function () {};
  OUT("alias | 2nd import min LinkError => " + errTag(function () { new WebAssembly.Instance(mod, {env: {m0: good0, m1: badMin, on_grow: noop}}); }));
  OUT("alias | 2nd import max LinkError => " + errTag(function () { new WebAssembly.Instance(mod, {env: {m0: good0, m1: badMax, on_grow: noop}}); }));

  var shared = new WebAssembly.Memory({initial: 1, maximum: 4});
  var inst = new WebAssembly.Instance(mod, {
    env: {
      m0: shared,
      m1: shared,
      on_grow: function () { shared.grow(1); }
    }
  });
  var x = inst.exports;
  OUT("alias | re-exported identity => " + [x.e0 === shared, x.e1 === shared, x.e2 !== shared].join(","));
  OUT("alias | store m1 load m0 => " + x.alias_store1_load0(16, 0x12345678));
  OUT("alias | grow m1 then rw m0 page 2 => " + x.grow1_then_rw0(2, 131072, 0x2468ace0) + ":pages=" + (shared.buffer.byteLength / 65536));
  OUT("alias | host grow then rw page 3 => " + x.host_grow_then_rw(196608, 0x13579bdf) + ":pages=" + (shared.buffer.byteLength / 65536));
})();
