// Runs one script of tests/wasm-spec through the JavaScript interface of
// WebAssembly. run_wasm_spec.py puts `const COMMANDS = [...]` in front of this
// file and hands it to the engine; Node runs the same text, which is how the
// harness itself is checked. The last line printed is the result.
"use strict";
(function () {
    const failures = [];
    let passed = 0, line = 0, current = null;
    const named = {}, registered = {};

    const alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const digit = {};
    for (let i = 0; i < 64; i++) digit[alphabet[i]] = i;
    function decode(text) {
        const out = [];
        let held = 0, count = 0;
        for (const c of text) {
            if (c === "=") break;
            held = (held << 6 | digit[c]) & 0xffff;
            count += 6;
            if (count >= 8) { count -= 8; out.push(held >> count & 255); }
        }
        return new Uint8Array(out);
    }

    // What the specification's scripts may import without registering it.
    const quiet = () => {};
    registered.spectest = {
        print: quiet, print_i32: quiet, print_i64: quiet, print_i32_f32: quiet,
        print_f64_f64: quiet, print_f32: quiet, print_f64: quiet,
        global_i32: 666, global_i64: 666n, global_f32: 666.6, global_f64: 666.6,
        table: new WebAssembly.Table({ initial: 10, maximum: 20, element: "anyfunc" }),
        memory: new WebAssembly.Memory({ initial: 1, maximum: 2 }),
    };

    const externs = [];
    const extern = (n) => externs[n] || (externs[n] = { extern: n });

    function instantiate(module) {
        const imports = {};
        for (const { module: name } of WebAssembly.Module.imports(module)) imports[name] = registered[name] || {};
        return new WebAssembly.Instance(module, imports);
    }

    // A NaN loses its bits on the way through JavaScript, so a call with a float
    // in it goes through a small module that has integers on the outside.
    const code = { i32: 0x7f, i64: 0x7e, f32: 0x7d, f64: 0x7c, funcref: 0x70, externref: 0x6f };
    const outside = (t) => t === "f32" ? "i32" : t === "f64" ? "i64" : t;
    function wrap(f, params, results) {
        const size = (n) => n < 128 ? [n] : [n & 127 | 128, n >> 7];
        const section = (id, body) => [id, ...size(body.length), ...body];
        const vec = (items) => [items.length, ...items.map((t) => code[t])];
        const body = [];
        params.forEach((t, i) => {
            body.push(0x20, i);
            if (t === "f32") body.push(0xbe);
            if (t === "f64") body.push(0xbf);
        });
        body.push(0x10, 0);
        for (let i = results.length - 1; i >= 0; i--) body.push(0x21, params.length + i);
        results.forEach((t, i) => {
            body.push(0x20, params.length + i);
            if (t === "f32") body.push(0xbc);
            if (t === "f64") body.push(0xbd);
        });
        const locals = [results.length, ...results.flatMap((t) => [1, code[t]])];
        const func = [...locals, ...body, 0x0b];
        const bytes = [0, 0x61, 0x73, 0x6d, 1, 0, 0, 0,
            ...section(1, [2, 0x60, ...vec(params), ...vec(results),
                0x60, ...vec(params.map(outside)), ...vec(results.map(outside))]),
            ...section(2, [1, 1, 0x6d, 1, 0x66, 0, 0]),
            ...section(3, [1, 1]),
            ...section(7, [1, 1, 0x67, 0, 1]),
            ...section(10, [1, ...size(func.length), ...func])];
        return new WebAssembly.Instance(new WebAssembly.Module(new Uint8Array(bytes)), { m: { f } }).exports.g;
    }

    const view = new DataView(new ArrayBuffer(8));
    const isFloat = ([type]) => type[0] === "f" && type !== "funcref";
    function toJs([type, value]) {
        if (value === null) return null;
        if (type === "externref") return extern(value);
        if (outside(type) === "i64") return BigInt("0x" + value);
        return parseInt(value, 16);
    }
    function toFloat([type, value]) {
        if (type === "f32") { view.setUint32(0, parseInt(value, 16)); return view.getFloat32(0); }
        view.setBigUint64(0, BigInt("0x" + value));
        return view.getFloat64(0);
    }

    function act([kind, name, field, args], expected) {
        const target = (name ? named[name] : current).exports[field];
        if (kind === "get") return target.value;
        const floats = args.some(isFloat) || (expected || []).some(isFloat);
        const types = (values) => values.map((v) => v[0]);
        if (!floats || !expected) return target(...args.map((v) => isFloat(v) ? toFloat(v) : toJs(v)));
        return wrap(target, types(args), types(expected))(...args.map(toJs));
    }

    function matches(actual, [type, value], global) {
        if (value === null) return actual === null;
        if (type === "funcref") return typeof actual === "function";
        if (type === "externref") return value === "any" ? actual !== null : actual === extern(value);
        const wide = outside(type) === "i64";
        let bits;
        if (global && isFloat([type])) {
            wide ? view.setFloat64(0, actual) : view.setFloat32(0, actual);
            bits = wide ? view.getBigUint64(0) : BigInt(view.getUint32(0));
        } else {
            if (typeof actual !== (wide ? "bigint" : "number")) return false;
            bits = BigInt.asUintN(wide ? 64 : 32, BigInt(actual));
        }
        if (value.slice(0, 4) !== "nan:") return bits === BigInt("0x" + value);
        const canonical = wide ? 0x7ff8000000000000n : 0x7fc00000n;
        if (value === "nan:canonical") return BigInt.asUintN(wide ? 63 : 31, bits) === canonical;
        return (bits & canonical) === canonical;
    }

    function throws(type, run) {
        try { run(); } catch (e) {
            if (e instanceof type) return;
            throw new Error("expected a " + type.name + ", got " + e);
        }
        throw new Error("expected a " + type.name + ", got none");
    }

    const compile = (text) => new WebAssembly.Module(decode(text));
    const kinds = {
        module(name, text) {
            current = null;
            current = instantiate(compile(text));
            if (name) named[name] = current;
        },
        register(as, name) { registered[as] = (name ? named[name] : current).exports; },
        do(action) { act(action); },
        return(action, expected) {
            const actual = act(action, expected);
            const list = expected.length === 0 ? [] : expected.length === 1 ? [actual] : actual;
            if (expected.length === 0 ? actual !== undefined : !Array.isArray(list) || list.length !== expected.length ||
                !list.every((v, i) => matches(v, expected[i], action[0] === "get")))
                throw new Error("expected " + JSON.stringify(expected) + ", got " + list.map(String));
        },
        trap(action) { throws(WebAssembly.RuntimeError, () => act(action)); },
        exhaustion(action) { throws(RangeError, () => act(action)); },
        invalid(text) {
            if (WebAssembly.validate(decode(text))) throw new Error("validate() accepts it");
            throws(WebAssembly.CompileError, () => compile(text));
        },
        unlinkable(text) { throws(WebAssembly.LinkError, () => instantiate(compile(text))); },
        "start-trap"(text) { throws(WebAssembly.RuntimeError, () => instantiate(compile(text))); },
    };
    kinds.malformed = kinds.invalid;

    for (const [kind, at, ...rest] of COMMANDS) {
        line = at;
        try { kinds[kind](...rest); passed++; } catch (e) { failures.push([line, kind, String(e).slice(0, 300)]); }
    }
    console.log("WASM-SPEC " + JSON.stringify({ passed, failures }));
})();
