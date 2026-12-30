// Turns the WebAssembly specification's test scripts (test/core/*.wast) into
// tests/wasm-spec/core.json.gz. Needed only to renew that file; running it
// needs nothing but the binary (tools/conformance/run_wasm_spec.py).
//
//   node wasm_spec_convert.mjs WABT_DIR SPEC_CORE_DIR OUT.json.gz [FEATURES] [PREFIX]
//
// WABT_DIR is an unpacked `wabt` or `watr` npm package: it assembles the module
// texts. (`wabt` 1.0.39 omits the memory index of an active data segment, so
// `multi-memory.json.gz` is assembled with `watr`.) This file splits the
// scripts into commands and turns constants into bits.
//
// FEATURES is a comma-separated list of the proposal features wabt must allow
// while it assembles, for a suite that is a proposal's own (the core suite needs
// none and keeps `simd` off): `tail_call` turns on `return_call` and
// `return_call_indirect`, which is how tests/wasm-spec/tail-call.json.gz was
// made.
import { existsSync, readdirSync, readFileSync, writeFileSync } from "node:fs";
import { gzipSync } from "node:zlib";
import { createRequire } from "node:module";
import { join, resolve } from "node:path";
import { pathToFileURL } from "node:url";

const [wabtDir, coreDir, outFile, featureList, keyPrefix = ""] = process.argv.slice(2);
const features = { simd: false };
for (const name of (featureList || "").split(",").filter(Boolean)) features[name] = true;
const watrPath = resolve(wabtDir, "watr.js");
const watr = existsSync(watrPath) ? await import(pathToFileURL(watrPath).href) : null;
const wabt = watr ? null : await createRequire(import.meta.url)(resolve(wabtDir, "index.js"))();

// A node is a string (atom), {s: Buffer} (string) or {l: [...], line, a, b}.
function read(src) {
    let i = 0, line = 1;
    const newlines = (from, to) => { for (let k = from; k < to; k++) if (src[k] === "\n") line++; };
    function skip() {
        for (;;) {
            const start = i;
            while (i < src.length && /\s/.test(src[i])) i++;
            if (src.startsWith(";;", i)) while (i < src.length && src[i] !== "\n") i++;
            else if (src.startsWith("(;", i)) {
                let depth = 0;
                do {
                    if (src.startsWith("(;", i)) { depth++; i += 2; }
                    else if (src.startsWith(";)", i)) { depth--; i += 2; }
                    else i++;
                } while (depth);
            }
            newlines(start, i);
            if (i === start) return;
        }
    }
    function string() {
        const bytes = [];
        for (i++; src[i] !== '"'; ) {
            if (src[i] !== "\\") {
                const c = String.fromCodePoint(src.codePointAt(i));
                bytes.push(...Buffer.from(c)); i += c.length; continue;
            }
            const e = src[i + 1];
            const simple = { t: 9, n: 10, r: 13, '"': 34, "'": 39, "\\": 92 }[e];
            if (simple !== undefined) { bytes.push(simple); i += 2; }
            else if (e === "u") {
                const end = src.indexOf("}", i);
                bytes.push(...Buffer.from(String.fromCodePoint(parseInt(src.slice(i + 3, end), 16)))); i = end + 1;
            } else { bytes.push(parseInt(src.slice(i + 1, i + 3), 16)); i += 3; }
        }
        i++;
        return { s: Buffer.from(bytes) };
    }
    function node() {
        skip();
        if (src[i] === '"') return string();
        if (src[i] !== "(") { const a = i; while (!/[\s()";]/.test(src[i])) i++; return src.slice(a, i); }
        const out = { l: [], line, a: i++ };
        for (skip(); src[i] !== ")"; skip()) out.l.push(node());
        out.b = ++i;
        return out;
    }
    const all = [];
    for (skip(); i < src.length; skip()) all.push(node());
    return all;
}

function assemble(text) {
    if (watr) return Buffer.from(watr.compile(text));
    // One character for each UTF-8 byte: wabt.js keeps only the low byte of each.
    const module = wabt.parseWat("x.wat", Buffer.from(text).toString("latin1"), features);
    try { return Buffer.from(module.toBinary({}).buffer); } finally { module.destroy(); }
}

const cache = new Map();
function bits(type, literal) {
    if (/^nan:(canonical|arithmetic)$/.test(literal)) return literal;
    if (type[0] === "i") {
        const text = literal.replaceAll("_", "");
        const value = text[0] === "-" ? -BigInt(text.slice(1)) : BigInt(text.replace("+", ""));
        return BigInt.asUintN(Number(type.slice(1)), value).toString(16);
    }
    const key = type + literal;
    if (!cache.has(key)) {
        const out = assemble(`(module (global ${type} (${type}.const ${literal})))`);
        const size = type === "f32" ? 4 : 8;
        cache.set(key, Buffer.from(out.subarray(out.length - 1 - size, out.length - 1)).reverse().toString("hex"));
    }
    return cache.get(key);
}

function value({ l: [op, x] }) {
    if (op === "ref.null") return [x === "func" ? "funcref" : "externref", null];
    if (op === "ref.extern") return ["externref", x === undefined ? "any" : Number(x)];
    if (op === "ref.func") return ["funcref", "any"];
    return [op.slice(0, 3), bits(op.slice(0, 3), x)];
}

let skippedText = 0;
// The bytes of a module node, or null for a test of the text format.
function moduleBytes(src, node, wantText) {
    const at = node.l.findIndex((x) => x === "binary" || x === "quote");
    if (at < 0 || at > 2) return assemble(src.slice(node.a, node.b));
    const joined = Buffer.concat(node.l.slice(at + 1).map((x) => x.s));
    if (node.l[at] === "binary") return joined;
    if (!wantText) { skippedText++; return null; }
    return assemble(`(module ${joined.toString("utf8")})`);
}

const isName = (x) => typeof x === "string" && x[0] === "$";
function action({ l }) {
    const at = isName(l[1]) ? 2 : 1;
    const head = [l[0], at === 2 ? l[1] : null, l[at].s.toString("utf8")];
    return l[0] === "get" ? head : [...head, l.slice(at + 1).map(value)];
}

let total = 0;
const files = [];
for (const file of readdirSync(coreDir).filter((f) => f.endsWith(".wast")).sort()) {
    const src = readFileSync(join(coreDir, file), "utf8");
    const commands = [];
    const top = read(src);
    if (top.length && top.every((n) => ["func", "memory", "table", "type"].includes(n.l[0]))) {
        // A module without its parentheses (inline-module.wast).
        commands.push(["module", 1, null, assemble(`(module ${src})`).toString("base64")]);
    } else for (const node of top) {
        const [op, first] = node.l;
        const put = (kind, ...rest) => commands.push([kind, node.line, ...rest]);
        if (op === "module") put("module", isName(first) ? first : null, moduleBytes(src, node, true).toString("base64"));
        else if (op === "register") put("register", first.s.toString("utf8"), node.l[2] ?? null);
        else if (op === "invoke" || op === "get") put("do", action(node));
        else if (op === "assert_return") put("return", action(first), node.l.slice(2).map(value));
        else if (op === "assert_exhaustion") put("exhaustion", action(first));
        else if (op === "assert_trap" && first.l[0] !== "module") put("trap", action(first));
        else if (/^assert_(trap|invalid|malformed|unlinkable)$/.test(op)) {
            const bytes = moduleBytes(src, first, false);
            const kind = op === "assert_trap" ? "start-trap" : op.slice(7);
            if (bytes) put(kind, bytes.toString("base64"), node.l[2].s.toString("utf8"));
        } else throw new Error(`${file}:${node.line}: ${op}`);
    }
    total += commands.length;
    if (!commands.length) continue;
    files.push(`${JSON.stringify(keyPrefix + file)}: [\n${commands.map((c) => JSON.stringify(c)).join(",\n")}\n]`);
}
writeFileSync(outFile, gzipSync(`{\n${files.join(",\n")}\n}\n`, { level: 9 }));
console.log(`${total} commands; ${skippedText} tests of the text format left out`);
