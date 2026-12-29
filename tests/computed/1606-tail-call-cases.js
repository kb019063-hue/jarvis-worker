// Phase 1606: the tail-call module the suite holds, and the answers Node
// v22.22.3 gives it. Run this file with Node to regenerate the expectations of
// tests/suites/1606-webassembly-tail-calls.cpp:
//
//   node tests/computed/1606-tail-call-cases.js
//
// The module texts it was assembled from are in `tests/wasm-spec/tail-call.json.gz`
// (the proposal's own scripts) and in the phase document; this file carries the
// bytes so the answers can be reproduced without a wat parser.
var mods = {
  deep: [0,97,115,109,1,0,0,0,1,12,2,96,2,127,127,1,127,96,1,127,1,127,3,3,2,0,1,7,7,1,3,114,117,110,0,1,10,34,2,23,0,32,0,69,4,127,32,1,5,32,0,65,1,107,32,1,65,1,106,18,0,11,11,8,0,32,0,65,0,18,0,11],
  host: [0,97,115,109,1,0,0,0,1,5,1,96,0,1,127,2,9,1,3,101,110,118,1,102,0,0,3,2,1,0,7,7,1,3,114,117,110,0,1,10,6,1,4,0,18,0,11],
  indirect: [0,97,115,109,1,0,0,0,1,6,1,96,1,127,1,127,3,3,2,0,0,4,4,1,112,0,1,7,7,1,3,114,117,110,0,1,9,7,1,0,65,0,11,1,0,10,30,2,21,0,32,0,69,4,127,65,7,5,32,0,65,1,107,65,0,19,0,0,11,11,6,0,32,0,18,0,11],
  plain: [0,97,115,109,1,0,0,0,1,12,2,96,2,127,127,1,127,96,1,127,1,127,3,3,2,0,1,7,7,1,3,114,117,110,0,1,10,34,2,23,0,32,0,69,4,127,32,1,5,32,0,65,1,107,32,1,65,1,106,16,0,11,11,8,0,32,0,65,0,16,0,11],
  bad_results: [0,97,115,109,1,0,0,0,1,9,2,96,0,1,126,96,0,1,127,3,3,2,0,1,10,11,2,4,0,66,1,11,4,0,18,0,11],
  bad_params: [0,97,115,109,1,0,0,0,1,8,2,96,1,127,0,96,0,0,3,3,2,0,1,10,9,2,2,0,11,4,0,18,0,11],
  bad_table: [0,97,115,109,1,0,0,0,1,4,1,96,0,0,3,2,1,0,4,4,1,111,0,1,10,9,1,7,0,65,0,19,0,0,11],
};
function U8(a) { var out = new Uint8Array(a.length); for (var i = 0; i < a.length; i++) out[i] = a[i]; return out; }
function OUT(line) { results.push(String(line)); }
var results = [];

function compile(name) {
  try {
    return ['ok', new WebAssembly.Module(U8(mods[name]))];
  } catch (e) {
    return ['threw', e.name + ': ' + e.message];
  }
}
function instantiate(name) {
  var c = compile(name);
  if (c[0] === 'threw') return ['threw', c[1]];
  try {
    return ['ok', new WebAssembly.Instance(c[1], {env: {f: function () { return 42; }}})];
  } catch (e) {
    return ['threw', e.name + ': ' + e.message];
  }
}

OUT('validate deep=' + WebAssembly.validate(U8(mods.deep)));
OUT('validate host=' + WebAssembly.validate(U8(mods.host)));
OUT('validate indirect=' + WebAssembly.validate(U8(mods.indirect)));
OUT('validate bad results=' + WebAssembly.validate(U8(mods.bad_results)));
OUT('validate bad params=' + WebAssembly.validate(U8(mods.bad_params)));
OUT('validate bad table=' + WebAssembly.validate(U8(mods.bad_table)));

OUT('bad results compile ' + compile('bad_results')[1]);
OUT('bad params compile ' + compile('bad_params')[1]);
OUT('bad table compile ' + compile('bad_table')[1]);

var deep = instantiate('deep');
OUT('deep instantiate ' + deep[0]);
if (deep[0] === 'ok') OUT('deep 100000 -> ' + deep[1].exports.run(100000));
var indirect = instantiate('indirect');
OUT('indirect instantiate ' + indirect[0]);
if (indirect[0] === 'ok') OUT('indirect 100000 -> ' + indirect[1].exports.run(100000));
var host = instantiate('host');
OUT('host instantiate ' + host[0]);
if (host[0] === 'ok') OUT('host -> ' + host[1].exports.run());
var plain = instantiate('plain');
OUT('plain instantiate ' + plain[0]);
if (plain[0] === 'ok') {
  try {
    OUT('plain 100000 -> ' + plain[1].exports.run(100000));
  } catch (e) {
    OUT('plain 100000 threw ' + e.name + ': ' + e.message);
  }
}

// Node answers these itself; the suite asserts that the engine prints the same
// lines. `results` is filled by OUT so the same file serves both.
for (var i = 0; i < results.length; i++) console.log(results[i]);
