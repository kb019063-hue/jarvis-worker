// Phase 1347, finding 1347: BigInt64Array and BigUint64Array constructors,
// exact 64-bit element access, ToBigInt coercions, %TypedArray% methods,
// cross-content-type errors, structuredClone, MessageChannel, and Web Crypto.
TEST(bigint64array_and_biguint64array) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };

    // 1. Constructors, prototype chain, descriptors, requires 'new', Reflect.construct, subclassing.
    assert(ask(R"JS(
        var out = [];
        for (var pair of [['BigInt64Array', BigInt64Array], ['BigUint64Array', BigUint64Array]]) {
            var name = pair[0], C = pair[1];
            try { C(2); out.push('did-not-throw'); }
            catch (e) { out.push(e.name + ':' + e.message); }
            out.push(C.name, C.length, C.BYTES_PER_ELEMENT, C.prototype.BYTES_PER_ELEMENT,
                     Object.getPrototypeOf(C) === Object.getPrototypeOf(Uint8Array),
                     Object.getPrototypeOf(C.prototype) === Object.getPrototypeOf(Uint8Array.prototype),
                     ArrayBuffer.isView(new C(1)),
                     Object.prototype.toString.call(new C(1)),
                     new C(1)[Symbol.toStringTag],
                     String(C.prototype[Symbol.toStringTag]));
        }
        return out.join('|');
    )JS") == "TypeError:Constructor BigInt64Array requires 'new'|BigInt64Array|3|8|8|true|true|true|[object BigInt64Array]|BigInt64Array|undefined|"
             "TypeError:Constructor BigUint64Array requires 'new'|BigUint64Array|3|8|8|true|true|true|[object BigUint64Array]|BigUint64Array|undefined");

    assert(ask(R"JS(
        class Sub64 extends BigInt64Array {}
        const s = new Sub64([10n, -20n]);
        const r = Reflect.construct(BigUint64Array, [[5n, 9n]]);
        return [
            s instanceof Sub64, s instanceof BigInt64Array,
            Object.getPrototypeOf(s) === Sub64.prototype, s[Symbol.toStringTag], s.join(','),
            r instanceof BigUint64Array, r[0], r[1]
        ].join('|');
    )JS") == "true|true|true|BigInt64Array|10,-20|true|5|9");

    // 2. Exact 64-bit precision above 2^53, modulo 2^64 wrapping, DataView interop, ToBigInt conversions.
    assert(ask(R"JS(
        const vals = [0n, 1n, -1n, 9007199254740993n, -9007199254740993n,
                      9223372036854775807n, 9223372036854775808n,
                      -9223372036854775808n, -9223372036854775809n,
                      (1n << 64n) + 5n, -(1n << 64n) - 5n];
        const i64 = new BigInt64Array(vals);
        const u64 = new BigUint64Array(vals);
        return i64.join(',') + '|' + u64.join(',');
    )JS") == "0,1,-1,9007199254740993,-9007199254740993,9223372036854775807,-9223372036854775808,"
             "-9223372036854775808,9223372036854775807,5,-5|"
             "0,1,18446744073709551615,9007199254740993,18437736874454810623,"
             "9223372036854775807,9223372036854775808,9223372036854775808,"
             "9223372036854775807,5,18446744073709551611");

    assert(ask(R"JS(
        const ab = new ArrayBuffer(16);
        const dv = new DataView(ab);
        dv.setBigInt64(0, -9007199254740993n, true);
        dv.setBigUint64(8, 18446744073709551365n, true);
        const i64 = new BigInt64Array(ab);
        const u64 = new BigUint64Array(ab);
        return [i64[0], i64[1], u64[0], u64[1]].join('|');
    )JS") == "-9007199254740993|-251|18437736874454810623|18446744073709551365");

    assert(ask(R"JS(
        const inputs = [true, false, '42', ' -42 ', '', '0x10', 1, 0, null, undefined, Symbol(), '1n', '1.5', '1e5', 'abc', { valueOf() { return 7n; } }, { toString() { return '8'; } }, Object(9n)];
        const out = [];
        const a = new BigInt64Array(1);
        for (const v of inputs) {
            try { a[0] = v; out.push(String(a[0])); }
            catch (e) { out.push(e.name); }
        }
        return out.join('|');
    )JS") == "1|0|42|-42|0|16|TypeError|TypeError|TypeError|TypeError|TypeError|SyntaxError|SyntaxError|SyntaxError|SyntaxError|7|8|9");

    // 3. Buffer alignment, resizable length-tracking views, detached buffers, and cross-content-type refusals.
    assert(ask(R"JS(
        const errs = [];
        for (const fn of [
            () => new BigInt64Array(new ArrayBuffer(12)),
            () => new BigInt64Array(new ArrayBuffer(16), 4),
            () => new BigInt64Array(new ArrayBuffer(16), 8, 2),
            () => new BigInt64Array(4n),
            () => new BigInt64Array(new Uint8Array([1])),
            () => new Uint8Array(new BigInt64Array([1n])),
            () => new BigInt64Array(1).set(new Uint8Array([1])),
            () => new Uint8Array(1).set(new BigInt64Array([1n])),
            () => new BigInt64Array(1).set(new Uint8Array(4))
        ]) {
            try { fn(); errs.push('ok'); } catch (e) { errs.push(e.name); }
        }
        const rab = new ArrayBuffer(8, { maxByteLength: 32 });
        const rv = new BigInt64Array(rab);
        rab.resize(20);
        const len20 = rv.length;
        rab.resize(24);
        rv[2] = -7n;
        rab.resize(4);
        const len4 = rv.length;
        return errs.join('|') + '|' + len20 + '|' + len4 + '|' + String(rv[2]);
    )JS") == "RangeError|RangeError|RangeError|TypeError|TypeError|TypeError|TypeError|TypeError|RangeError|2|0|undefined");

    // 4. Canonical numeric indices, defineProperty, Object.freeze, and immutable buffers.
    assert(ask(R"JS(
        const a = new BigInt64Array([10n, 20n]);
        let hits = 0;
        const side = { valueOf() { hits++; return 99n; } };
        a['-0'] = side;
        a['NaN'] = side;
        a['99'] = side;
        let numThrow = '';
        try { a['NaN'] = 1; } catch (e) { numThrow = e.name; }
        let defThrow = '';
        try { Object.defineProperty(a, 0, { value: 1 }); } catch (e) { defThrow = e.name; }
        Object.defineProperty(a, 0, { value: 9007199254740993n });
        const desc = Object.getOwnPropertyDescriptor(a, 0);
        let freezeThrow = '';
        try { Object.freeze(a); } catch (e) { freezeThrow = e.name; }
        const emptyFrozen = Object.isFrozen(Object.freeze(new BigInt64Array(0)));
        const immBuf = new BigInt64Array([5n, -6n]).buffer.sliceToImmutable();
        const imm = new BigInt64Array(immBuf);
        const immFrozen = Object.isFrozen(Object.freeze(imm));
        let immStrict = '';
        try { (() => { 'use strict'; imm[0] = 1n; })(); } catch (e) { immStrict = e.name; }
        const immSameDef = Reflect.defineProperty(imm, 0, { value: 5n, writable: false, enumerable: true, configurable: false });
        const immDiffDef = Reflect.defineProperty(imm, 0, { value: 6n, writable: false, enumerable: true, configurable: false });
        return [hits, a[0], numThrow, defThrow, desc.value, desc.writable, desc.enumerable, desc.configurable,
                freezeThrow, emptyFrozen, imm[1], immFrozen, immStrict, immSameDef, immDiffDef].join('|');
    )JS") == "3|9007199254740993|TypeError|TypeError|9007199254740993|true|true|true|TypeError|true|-6|true|TypeError|true|false");

    // 5. All %TypedArray% static & prototype methods on BigInt64Array and BigUint64Array.
    assert(ask(R"JS(
        const from1 = BigInt64Array.from({ length: 3 }, (_, i) => BigInt(i) - 1n);
        const from2 = BigUint64Array.of(9007199254740993n, 2n, 18446744073709551615n);
        const overlapping = new BigInt64Array([1n, 2n, 3n, 4n, 5n]);
        overlapping.set(overlapping.subarray(0, 3), 2);
        const sameContent = new BigInt64Array(2);
        sameContent.set(new BigUint64Array([18446744073709551615n, 42n]));
        const cw = new BigInt64Array([1n, 2n, 3n, 4n]).copyWithin(1, 2);
        const fl = new BigInt64Array(4).fill(-9n, 1, 3);
        const rv = new BigInt64Array([1n, 2n, 3n]).reverse();
        const tr = new BigInt64Array([1n, 2n, 3n]).toReversed();
        const s64 = new BigInt64Array([10n, -9223372036854775808n, 0n, 9007199254740993n, 9007199254740992n]).sort();
        const u64 = new BigUint64Array([18446744073709551615n, 10n, 0n, 2n]).toSorted();
        const desc = new BigInt64Array([1n, 3n, 2n]).sort((a, b) => Number(b - a));
        let cmpBigIntThrow = '';
        try { new BigInt64Array([1n, 2n]).sort((a, b) => b - a); } catch (e) { cmpBigIntThrow = e.name; }
        const w = new BigInt64Array([1n, 2n]).with(-1, 9007199254740993n);
        const mp = new BigInt64Array([1n, 2n]).map(x => x * 10n);
        const ft = new BigInt64Array([-5n, 3n, -1n, 4n]).filter(x => x > 0n);
        const red = new BigInt64Array([10n, 20n, 30n]).reduce((a, b) => a + b);
        const redR = new BigInt64Array([10n, 20n, 30n]).reduceRight((a, b) => a - b);
        const search = [
            s64.indexOf(0), s64.indexOf(0n), s64.indexOf(9007199254740993n),
            s64.includes(0), s64.includes(-0n), s64.lastIndexOf(10n),
            s64.at(-1), ft.find(x => x > 3n), ft.findLast(x => x > 0n),
            ft.findIndex(x => x === 4n), ft.findLastIndex(x => x === 3n),
            ft.every(x => x > 0n), ft.some(x => x === 3n)
        ].map(String).join(',');
        const iter = [...new BigInt64Array([7n, 8n]).entries()].map(([i, v]) => i + ':' + v + ':' + typeof v).join(',');
        return [from1.join(','), from2.join(','), overlapping.join(','), sameContent.join(','),
                cw.join(','), fl.join(','), rv.join(','), tr.join(','), s64.join(','), u64.join(','),
                desc.join(','), cmpBigIntThrow, w.join(','), mp.join(','), ft.join(','), red, redR,
                search, iter, from1.toLocaleString()].join('|');
    )JS") == "-1,0,1|9007199254740993,2,18446744073709551615|1,2,1,2,3|-1,42|1,3,4,4|0,-9,-9,0|"
             "3,2,1|3,2,1|-9223372036854775808,0,10,9007199254740992,9007199254740993|"
             "0,2,10,18446744073709551615|3,2,1|TypeError|1,9007199254740993|10,20|3,4|60|0|"
             "-1,1,4,false,true,2,9007199254740993,4,4,1,0,true,true|0:7:bigint,1:8:bigint|-1,0,1");

    // 6. Species cross-content-type and with() value coercion shrink behavior.
    assert(ask(R"JS(
        class CrossSpecies extends BigInt64Array {
            static get [Symbol.species]() { return Uint8Array; }
        }
        let sliceZeroOk = new CrossSpecies([1n, 2n]).slice(0, 0) instanceof Uint8Array;
        let subOk = new CrossSpecies([1n, 2n]).subarray(0, 1) instanceof Uint8Array;
        let sliceNonZero = '';
        try { new CrossSpecies([1n, 2n]).slice(); } catch (e) { sliceNonZero = e.name; }
        class SameSpecies extends BigInt64Array {
            static get [Symbol.species]() { return BigUint64Array; }
        }
        const sl = new SameSpecies([-1n, 2n]).slice();

        const rab = new ArrayBuffer(24, { maxByteLength: 24 });
        const sample = new BigInt64Array(rab);
        sample[0] = 1n; sample[1] = 2n; sample[2] = 3n;
        let shrinkThrow = '';
        try { sample.with(0, { valueOf() { rab.resize(8); return 9n; } }); }
        catch (e) { shrinkThrow = e.name; }
        return [sliceZeroOk, subOk, sliceNonZero, sl instanceof BigUint64Array, sl.join(','), shrinkThrow, sample.join(',')].join('|');
    )JS") == "true|true|TypeError|true|18446744073709551615,2|TypeError|1");

    // 7. structuredClone, TextDecoder, MessageChannel postMessage, and crypto.getRandomValues.
    assert(ask(R"JS(
        const ab = new ArrayBuffer(16);
        const i64 = new BigInt64Array(ab, 0, 1);
        const u64 = new BigUint64Array(ab, 8, 1);
        i64[0] = -9007199254740993n;
        u64[0] = 18446744073709551615n;
        const c = structuredClone({ i64, u64 });
        c.i64[0] = 123n;

        const txt = new TextDecoder().decode(new BigInt64Array([1094861636n]));

        const randI = new BigInt64Array(8);
        const randU = new BigUint64Array(8);
        const retI = crypto.getRandomValues(randI);
        const retU = crypto.getRandomValues(randU);
        let immThrow = '';
        try {
            crypto.getRandomValues(new BigInt64Array(new BigInt64Array(1).buffer.sliceToImmutable()));
        } catch (e) { immThrow = e.name; }
        return [
            c.i64 instanceof BigInt64Array, c.u64 instanceof BigUint64Array,
            c.i64.buffer === c.u64.buffer, new BigInt64Array(c.u64.buffer)[0], c.u64[0], i64[0],
            txt.slice(0, 4),
            retI === randI, retU === randU,
            randI.some(x => x !== 0n), randU.some(x => x !== 0n),
            immThrow
        ].join('|');
    )JS") == "true|true|true|123|18446744073709551615|-9007199254740993|DCBA|true|true|true|true|TypeError");

    page.js.eval(R"JS(
        var mcOut = null;
        const ch = new MessageChannel();
        ch.port2.onmessage = function(ev) {
            mcOut = [
                ev.data.i instanceof BigInt64Array,
                ev.data.u instanceof BigUint64Array,
                ev.data.i[0], ev.data.u[0]
            ].join('|');
        };
        const msgI = new BigInt64Array([9007199254740993n]);
        const msgU = new BigUint64Array([18446744073709551615n]);
        ch.port1.postMessage({ i: msgI, u: msgU }, [msgI.buffer, msgU.buffer]);
    )JS");
    for (int i = 0; i < 10 && page.js.eval("mcOut === null").is_truthy(); ++i) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    assert(page.js.eval("mcOut").to_string() == "true|true|9007199254740993|18446744073709551615");
    assert(page.js.eval("msgI.length").to_string() == "0");

    // 8. Blob and Worker postMessage round-trip with BigInt64Array / BigUint64Array.
    page.js.eval(R"JS(
        var blobOut = null;
        new Blob([new BigInt64Array([1094861636n]), new BigUint64Array([1162298949n])])
            .arrayBuffer()
            .then(function(buf) {
                const view = new BigInt64Array(buf);
                blobOut = buf.byteLength + '|' + view[0] + '|' + view[1];
            });
        var workerOut = null;
        const worker = new Worker("data:text/javascript,onmessage=function(e){postMessage({i:new BigInt64Array([e.data.i[0]+1n]),u:new BigUint64Array([e.data.u[0]+1n]),ok:e.data.i instanceof BigInt64Array && e.data.u instanceof BigUint64Array});};");
        worker.onmessage = function(e) {
            workerOut = [e.data.ok, e.data.i instanceof BigInt64Array, e.data.u instanceof BigUint64Array, e.data.i[0], e.data.u[0]].join('|');
        };
        const wi = new BigInt64Array([9007199254740993n]);
        const wu = new BigUint64Array([18446744073709551615n]);
        worker.postMessage({ i: wi, u: wu }, [wi.buffer, wu.buffer]);
    )JS");
    const auto worker_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while ((!page.js.eval("blobOut !== null && workerOut !== null").is_truthy()) &&
           std::chrono::steady_clock::now() < worker_deadline) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    page.js.eval("worker.terminate()");
    WorkerObject::shutdown_all_workers();
    assert(page.js.eval("blobOut").to_string() == "16|1094861636|1162298949");
    assert(page.js.eval("workerOut").to_string() == "true|true|true|9007199254740994|0");
    assert(page.js.eval("wi.length").to_string() == "0");
}
