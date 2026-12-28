// Phase 1368, finding 1368: WebAssembly. What each instruction answers is
// `make wasm-conformance`'s to check (27,284 commands of the specification's own
// scripts); this suite holds what those cannot ask: memory and references that
// outlive what made them, errors that cross between script and WebAssembly,
// a worker, a page that goes while something compiles, and damaged modules.
//
// kModule is this text, assembled by wabt 1.0.39:
//
//   (module
//    (import "env" "f" (func $f (param i32) (result i32)))
//    (memory (export "memory") 1 3)
//    (table $t (export "table") 4 externref)
//    (global (export "g") (mut i64) (i64.const 7))
//    (func (export "call") (param i32) (result i32) (call $f (local.get 0)))
//    (func $deep (export "deep") (param i32) (result i32) (i32.add (call $deep (i32.add (local.get 0) (i32.const 1))) (i32.const 1)))
//    (func (export "div") (param i32 i32) (result i32) (i32.div_s (local.get 0) (local.get 1)))
//    (func (export "swap") (param i32 i64) (result i64 i32) (local.get 1) (local.get 0))
//    (func (export "grow") (param i32) (result i32) (memory.grow (local.get 0)))
//    (func (export "load") (param i32) (result i32) (i32.load8_u (local.get 0)))
//    (func (export "stop") unreachable)
//    (func (export "through") (param i32) (result externref) (table.get $t (local.get 0)) (drop (call $f (local.get 0))))
//    (func (export "clear") (param i32) (table.set $t (local.get 0) (ref.null extern))))
static const char* const kModule =
    "0061736d01000000011f0660017f017f60027f7f017f60027f7e027e7f60000060017f016f60017f0002090103656e760166"
    "0000030a090000010200000304050404016f00040504010101030606017e0142070b07580c066d656d6f7279020005746162"
    "6c650100016703000463616c6c000104646565700002036469760003047377617000040467726f770005046c6f6164000604"
    "73746f700007077468726f756768000805636c65617200090a4c090600200010000b0c00200041016a100241016a0b070020"
    "0020016d0b0600200120000b0600200040000b070020002d00000b0300000b0b0020002500200010001a0b08002000d06f26"
    "000b";

TEST(webassembly_runs_in_a_page) {
    const auto collect = [] { Heap::default_heap().collect_garbage(); };
    const auto settle = [](JsInterpreter& js, const std::string& done) {
        const auto start = std::chrono::steady_clock::now();
        while (!js.eval(done).is_truthy()) {
            assert(std::chrono::steady_clock::now() - start < std::chrono::seconds(20));
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    const std::string prelude =
        "var hex = '" + std::string(kModule) + "';"
        "var bytes = new Uint8Array(hex.match(/../g).map(function (h) { return parseInt(h, 16); }));"
        "var hook = function (x) { return x; };"
        "function make() { return new WebAssembly.Instance(new WebAssembly.Module(bytes),"
        "  { env: { f: function (x) { return hook(x); } } }).exports; }"
        "function kind(run) { try { return 'answered ' + run(); } catch (e) { return e.constructor.name; } }";

    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(prelude + "var x = make();");
    const auto says = [&](const std::string& script, const std::string& expected) {
        const std::string actual = js.eval(script).to_string();
        if (actual != expected) std::cerr << script << "\n  expected " << expected << "\n  got      " << actual << "\n";
        assert(actual == expected);
    };

    // Values both ways, an i64 as a BigInt and two results as an array.
    says("String(x.call(41.9) + 1)", "42");
    says("x.swap(3, 2n ** 63n).map(String).join()", "-9223372036854775808,3");
    says("kind(function () { return x.swap(3, 4); })", "TypeError");
    says("x.g.value += 1n; String(x.g.value)", "8");

    // Each trap is a RuntimeError, and the instance goes on after it.
    says("kind(x.stop)", "RuntimeError");
    says("kind(function () { return x.div(1, 0); })", "RuntimeError");
    says("kind(function () { return x.div(-2147483648, -1); })", "RuntimeError");
    says("kind(function () { return x.load(65536); })", "RuntimeError");
    says("kind(function () { return x.load(-1); })", "RuntimeError");
    says("kind(function () { return x.load(65535); })", "answered 0");

    // Too deep is the RangeError a script's own recursion gets, whether the
    // calls stay inside or go in and out.
    says("kind(function () { return x.deep(0); })", "RangeError");
    says("hook = function (n) { return x.call(n + 1); }; kind(function () { return x.call(0); })", "RangeError");
    says("hook = function (n) { return n ? x.call(n - 1) + 1 : 0; }; String(x.call(50))", "50");

    // What an import throws comes out unchanged.
    says("var mine = { mine: true }; hook = function () { throw mine; };"
         "try { x.call(1); 'none' } catch (e) { String(e === mine) }", "true");

    // The buffer is the memory; growing detaches it, and nothing else may.
    says("var before = x.memory.buffer; new Uint8Array(before)[5] = 200; String(x.load(5))", "200");
    says("kind(function () { structuredClone(before, { transfer: [before] }); })", "DOMException");
    says("[x.grow(1), before.byteLength, x.memory.buffer.byteLength, x.load(5), x.memory.buffer === x.memory.buffer].join()",
         "1,0,131072,200,true");
    says("[x.grow(2), x.memory.buffer.byteLength].join()", "-1,131072");
    says("kind(function () { return x.memory.grow(2); })", "RangeError");
    says("kind(function () { return new WebAssembly.Memory({ initial: 65536 }); })", "RangeError");

    // A reference read from a table and then dropped from it by a generator the
    // import resumes: the generator has a thread of its own.
    says("var kept = { name: 'kept' }; x.table.set(0, { name: 'first' });"
         "hook = function () { var g = (function* () { x.clear(0); yield 1; })(); g.next(); g.return();"
         "  for (var i = 0, waste = []; i < 2000; i++) waste.push({ name: 'waste' + i }); return 0; };"
         "x.through(0).name + ' ' + x.table.get(0)", "first null");

    // What is reached only through WebAssembly lives, and holds what it needs.
    js.eval("x.table.set(1, { name: 'in the table' });"
            "var call = make().call;"                                              // its instance is reached no other way
            "var view = new Uint8Array(new WebAssembly.Memory({ initial: 1 }).buffer);"  // nor this memory
            "var global = new WebAssembly.Global({ value: 'externref' }, { name: 'in the global' });"
            "hook = function (n) { return n + 1; };");
    collect();
    collect();
    says("x.table.get(1).name + ', ' + global.value.name + ', ' + call(1)", "in the table, in the global, 2");
    says("view[65535] = 9; view.fill(3); String(view[65535])", "3");

    // And what is not reached goes, its cycle through an import with it.
    js.eval("function churn() { for (var i = 0; i < 20; i++) { var e = make(); e.table.set(0, e); } }  churn();");
    collect();
    const auto settled = Heap::default_heap().stats().alive_cells;
    for (int i = 0; i < 5; ++i) js.eval("churn();");
    collect();
    assert(Heap::default_heap().stats().alive_cells <= settled + 64);

    // A module cut short or with a byte changed is refused or is another
    // module (41 and 52 are the ends of the first two sections, which are a
    // module by themselves). It is never run: some of these loop for ever.
    says("var refused = 0, odd = '';"
         "for (var i = 0; i < bytes.length; i++) {"
         "  if (i > 8 && WebAssembly.validate(bytes.slice(0, i))) odd += i + ' ';"
         "  [0, 0x7f, 0x80, 0xff, bytes[i] ^ 1, bytes[i] ^ 0x40].forEach(function (value) {"
         "    var copy = bytes.slice(); copy[i] = value;"
         "    var valid = WebAssembly.validate(copy);"
         "    if (!valid) refused++;"
         "    var made = kind(function () { new WebAssembly.Module(copy); });"
         "    if (made !== (valid ? 'answered undefined' : 'CompileError')) odd += i + '=' + value + ':' + made + ' ';"
         "  });"
         "}"
         "odd + (refused > bytes.length ? 'most refused' : 'only ' + refused)", "41 52 most refused");

    // The streaming functions: the content type, the status, the bytes.
    js.eval("var answers = {}, asked = 0, answered = 0;"
            "function ask(name, body, init) { asked++;"
            "  WebAssembly.compileStreaming(new Response(body, init)).then("
            "    function (m) { answers[name] = m.constructor.name; answered++; },"
            "    function (e) { answers[name] = e.constructor.name; answered++; }); }"
            "var type = function (t) { return { 'Content-Type': t }; };"
            "ask('right', bytes, { headers: type('application/wasm') });"
            "ask('buffer', bytes.buffer, { headers: type(' Application/WASM ') });"
            "ask('blob', new Blob([bytes]), { headers: type('application/wasm') });"
            "ask('parameter', bytes, { headers: type('application/wasm;x') });"
            "ask('other', bytes, { headers: type('text/wasm') });"
            "ask('none', bytes);"
            "ask('missing', bytes, { status: 404, headers: type('application/wasm') });"
            "ask('damaged', bytes.slice(0, 30), { headers: type('application/wasm') });");
    settle(js, "answered === asked");
    says("Object.keys(answers).sort().map(function (k) { return k + ' ' + answers[k]; }).join(', ')",
         "blob Module, buffer Module, damaged CompileError, missing TypeError, none TypeError, "
         "other TypeError, parameter TypeError, right Module");

    // In a worker, over bytes the page posted.
    js.eval("var reply = null; var worker = new Worker('data:text/javascript,' + encodeURIComponent("
            "'onmessage = function (e) { WebAssembly.instantiate(e.data, { env: { f: function (x) { return x * 2; } } }).then('"
            "+ 'function (r) { postMessage(r.instance.exports.call(21)); }, function (e) { postMessage(String(e)); }); };'));"
            "worker.onerror = function (e) { reply = e.message; };"
            "worker.onmessage = function (e) { reply = e.data; }; worker.postMessage(bytes);");
    settle(js, "reply !== null");
    says("String(reply)", "42");
    js.eval("worker.terminate();");
    WorkerObject::shutdown_all_workers();

    // A page that goes before its module is compiled.
    {
        TestPage gone;
        gone.js.eval(prelude + "WebAssembly.compile(bytes).then(function () { throw 1; });"
                               "WebAssembly.instantiate(bytes, { env: { f: hook } });");
    }
    EventLoop::default_loop().tick();
    collect();
    says("hook = function (n) { return n; }; String(x.call(7))", "7");
}
