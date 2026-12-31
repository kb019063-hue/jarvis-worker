// Phase 1606, finding 1606: WebAssembly's tail calls.
//
// `return_call` and `return_call_indirect` were unknown opcodes: a module that
// used one failed to compile, which is every module a compiler built with
// `-mtail-call` makes (the functional-language toolchains, and LLVM's tailcc).
// The interpreter already kept its frames in an array, so a tail call moves the
// arguments down to the frame it was made in and lets `enter` reuse the slot.
//
// The answers below are Node v22.22.3's, recorded through
// `tests/computed/1606-tail-call-cases.js`, and the engine prints them back:
// what a call answers (100,000 deep with `return_call`, 100,000 deep with
// `return_call_indirect`, 42 through a tail call into a JS import), what
// `WebAssembly.validate` says, and that a plain `call` 100,000 deep still
// overflows -- the tail call is what saves the stack, not a bigger one.
//
// Three lines are the engine's own words and not Node's: the refusals say
// "the callee's results are not the function's" where V8 says "return_call:
// tail call type error", "not enough arguments on the stack for return_call"
// where V8 adds "(need 1, got 0)", and "a table of externref cannot be called
// through" where V8 says "immediate table #0 is not of a function type". What
// has to agree is the class (`CompileError`), the refusal, and the byte offset
// they share with V8.
TEST(webassembly_tail_calls_reuse_the_frame) {
    struct Case {
        const char* name;
        const char* expected;
    };
    static const Case kCases[] = {
        {"validate deep=true", ""},
        {"validate host=true", ""},
        {"validate indirect=true", ""},
        {"validate bad results=false", ""},
        {"validate bad params=false", ""},
        {"validate bad table=false", ""},
        {"bad results compile CompileError: WebAssembly.Module(): Compiling function #1 failed: return_call: the callee's results are not the function's @+34", ""},
        {"bad params compile CompileError: WebAssembly.Module(): Compiling function #1 failed: not enough arguments on the stack for return_call @+31", ""},
        {"bad table compile CompileError: WebAssembly.Module(): Compiling function #0 failed: return_call_indirect: a table of externref cannot be called through @+31", ""},
        {"deep instantiate ok", ""},
        {"deep 100000", "100000"},
        {"indirect instantiate ok", ""},
        {"indirect 100000", "7"},
        {"host instantiate ok", ""},
        {"host", "42"},
        {"plain instantiate ok", ""},
        {"plain 100000 threw RangeError: Maximum call stack size exceeded", ""},
    };
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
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


)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(60));
    const std::string got = js.eval("results.join('\\n')").to_string();
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= got.size()) {
        const std::size_t end = got.find('\n', start);
        lines.push_back(got.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    assert(lines.size() == sizeof(kCases) / sizeof(kCases[0]));
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string want = std::string(kCases[i].name) + (kCases[i].expected[0] ? " -> " : "") + kCases[i].expected;
        if (lines[i] != want) {
            std::fprintf(stderr, "case %zu %s\n  want [%s]\n  got  [%s]\n", i, kCases[i].name,
                         want.c_str(), lines[i].c_str());
        }
        assert(lines[i] == want);
    }
}
