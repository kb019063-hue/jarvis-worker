// Phase 981, finding 981: TypedArray canonical numeric index exotics and
// [[DefineOwnProperty]] / [[Set]] receiver delegation, ArrayBuffer limits and
// species detachment, DataView construction/access detachment ordering,
// %TypedArray%.prototype buffer-mutation guards, and ES2025 Uint8Array
// base64/hex methods.
TEST(typed_array_exotics_dataview_and_uint8array) {
    using namespace litebird;
    JsInterpreter js(nullptr);
    auto text = [&](const char* source) { return js.eval(source).to_string(); };

    // 1. Canonical numeric indices block prototype lookup and own ordinary fallback.
    assert(text(R"JS(
        (() => {
            Uint8Array.prototype['-0'] = 7;
            Uint8Array.prototype['-1'] = 8;
            Uint8Array.prototype['1.5'] = 9;
            Uint8Array.prototype['Infinity'] = 10;
            Uint8Array.prototype['NaN'] = 11;
            Uint8Array.prototype['5'] = 12;
            const a = new Uint8Array([1, 2]);
            let coerced = 0;
            const v = { valueOf() { coerced++; return 42; } };
            a['-0'] = v;
            a['-1'] = v;
            a['1.5'] = v;
            a['Infinity'] = v;
            a['NaN'] = v;
            a['5'] = v;
            const reads = [a['-0'], a['-1'], a['1.5'], a['Infinity'], a['NaN'], a[5]].map(String).join(',');
            const ins = ['-0', '-1', '1.5', 'Infinity', 'NaN', '5'].map(k => k in a).join(',');
            const dels = ['-0', '-1', '1.5', 'Infinity', 'NaN', '5'].map(k => delete a[k]).join(',');
            const defs = ['-0', '-1', '1.5', 'Infinity', 'NaN', '5'].map(k => Reflect.defineProperty(a, k, { value: 1 })).join(',');
            delete Uint8Array.prototype['-0'];
            delete Uint8Array.prototype['-1'];
            delete Uint8Array.prototype['1.5'];
            delete Uint8Array.prototype['Infinity'];
            delete Uint8Array.prototype['NaN'];
            delete Uint8Array.prototype['5'];
            return [reads, ins, dels, defs, coerced].join('|');
        })()
    )JS") == "undefined,undefined,undefined,undefined,undefined,undefined|false,false,false,false,false,false|true,true,true,true,true,true|false,false,false,false,false,false|6");

    // 2. [[Set]] with distinct Receiver vs TypedArray Receiver, and [[DefineOwnProperty]].
    assert(text(R"JS(
        (() => {
            const proto = new Uint8Array([42]);
            const child = Object.create(proto);
            let ran = 0;
            const bad = { valueOf() { ran++; return 9; } };
            const r1 = Reflect.set(proto, '5', bad, child);
            const r2 = Reflect.set(proto, '-1', bad, child);
            const r3 = Reflect.set(proto, '0', 77, child);
            const r4 = Reflect.set(proto, '5', bad, new Uint8Array(1));
            const r5 = Reflect.set(Uint8Array.prototype, '5', bad, new Uint8Array(1));
            const sub = Object.create(proto);
            sub['5'] = bad;
            sub['-1'] = bad;
            sub['0'] = 88;
            return [r1, r2, r3, r4, r5, ran, proto[0], child[0], Object.hasOwn(child, '5'), sub[0], Object.hasOwn(sub, '5'), Object.hasOwn(sub, '-1')].join('|');
        })()
    )JS") == "true|true|true|true|false|0|42|77|false|88|false|false");

    assert(text(R"JS(
        (() => {
            const ab = new ArrayBuffer(4);
            const ta = new Uint8Array(ab);
            const ok = Reflect.defineProperty(ta, '0', { value: 9, writable: true, enumerable: true, configurable: true });
            const v0 = ta[0];
            const badCfg = Reflect.defineProperty(ta, '0', { configurable: false });
            const badWrt = Reflect.defineProperty(ta, '0', { writable: false });
            const badEnm = Reflect.defineProperty(ta, '0', { enumerable: false });
            const badAcc = Reflect.defineProperty(ta, '0', { get() { return 1; } });
            let oobThrew = false;
            try {
                Object.defineProperty(ta, '9', { value: { valueOf() { throw new Error('must-not-run'); } } });
            } catch (e) {
                oobThrew = e instanceof TypeError;
            }
            const detachOk = Reflect.defineProperty(ta, '1', { value: { valueOf() { ab.transfer(); return 55; } } });
            return [ok, v0, badCfg, badWrt, badEnm, badAcc, oobThrew, detachOk, ab.detached].join('|');
        })()
    )JS") == "true|9|false|false|false|false|true|true|true");

    // 3. ArrayBuffer limits, species detachment, and transfer edge cases.
    assert(text(R"JS(
        (() => {
            let maxFixed = false, maxRes = false;
            try { new ArrayBuffer(4294967296); } catch (e) { maxFixed = e instanceof RangeError; }
            try { new ArrayBuffer(0, { maxByteLength: 4294967296 }); } catch (e) { maxRes = e instanceof RangeError; }
            const ab = new ArrayBuffer(4);
            new Uint8Array(ab).set([10, 20, 30, 40]);
            class SameBuf extends ArrayBuffer {
                static get [Symbol.species]() {
                    return function(len) { return ab; };
                }
            }
            let sameThrew = false;
            try { ArrayBuffer.prototype.slice.call(ab, 0, 2); } catch (e) {}
            const ab2 = new ArrayBuffer(4);
            ab2.constructor = { [Symbol.species]: function() { return ab2; } };
            try { ab2.slice(0, 2); } catch (e) { sameThrew = e instanceof TypeError; }
            const ab3 = new ArrayBuffer(4);
            ab3.constructor = { [Symbol.species]: function(len) { ab3.transfer(); return new ArrayBuffer(len); } };
            let detachedDuringSlice = false;
            try { ab3.slice(0, 2); } catch (e) { detachedDuringSlice = e instanceof TypeError; }
            const ab4 = new ArrayBuffer(4);
            let transferDetach = false;
            try { ab4.transfer({ valueOf() { ab4.transfer(); return 2; } }); } catch (e) { transferDetach = e instanceof TypeError; }
            return [maxFixed, maxRes, sameThrew, detachedDuringSlice, transferDetach].join('|');
        })()
    )JS") == "true|true|true|true|true");

    // 4. DataView construction and access with NewTarget.prototype / valueOf detachment.
    assert(text(R"JS(
        (() => {
            const ab1 = new ArrayBuffer(8);
            const NtDetach = (function(){}).bind(null);
            Object.defineProperty(NtDetach, 'prototype', { get() { ab1.transfer(); return DataView.prototype; } });
            let ctorDetached = false;
            try { Reflect.construct(DataView, [ab1, 0], NtDetach); } catch (e) { ctorDetached = e instanceof TypeError; }

            const ab2 = new ArrayBuffer(8, { maxByteLength: 16 });
            const NtShrink = (function(){}).bind(null);
            Object.defineProperty(NtShrink, 'prototype', { get() { ab2.resize(2); return DataView.prototype; } });
            let ctorShrunk = false;
            try { Reflect.construct(DataView, [ab2, 0, 4], NtShrink); } catch (e) { ctorShrunk = e instanceof RangeError; }

            const ab3 = new ArrayBuffer(8);
            const dv = new DataView(ab3);
            let getDetached = false, setDetached = false;
            try { dv.getUint16({ valueOf() { ab3.transfer(); return 0; } }); } catch (e) { getDetached = e instanceof TypeError; }
            const ab4 = new ArrayBuffer(8);
            const dv4 = new DataView(ab4);
            try { dv4.setUint16(0, { valueOf() { ab4.transfer(); return 7; } }); } catch (e) { setDetached = e instanceof TypeError; }
            return [ctorDetached, ctorShrunk, getDetached, setDetached].join('|');
        })()
    )JS") == "true|true|true|true");

    // 5. %TypedArray%.prototype subarray/slice/fill/copyWithin/sort/with mutation safety.
    assert(text(R"JS(
        (() => {
            const ab = new ArrayBuffer(8, { maxByteLength: 16 });
            const tracking = new Uint16Array(ab, 4);
            ab.resize(2); // tracking is now OOB
            const sub = tracking.subarray({ valueOf() { ab.resize(8); return 0; } });
            const subLen = sub.length;

            const abW = new ArrayBuffer(8, { maxByteLength: 16 });
            const uW = new Uint8Array(abW);
            uW.set([1, 2, 3, 4, 5, 6, 7, 8]);
            let withThrew = false;
            try { uW.with(5, { valueOf() { abW.resize(3); return 99; } }); } catch (e) { withThrew = e instanceof RangeError; }

            const abS = new ArrayBuffer(4, { maxByteLength: 8 });
            const uS = new Uint8Array(abS);
            uS.set([4, 3, 2, 1]);
            let calls = 0;
            uS.sort((a, b) => { if (++calls === 1) abS.resize(1); return a - b; });

            const abF = new ArrayBuffer(4);
            const uF = new Uint8Array(abF);
            let fillThrew = false;
            try { uF.fill({ valueOf() { abF.transfer(); return 5; } }); } catch (e) { fillThrew = e instanceof TypeError; }

            return [subLen, withThrew, uS.length, fillThrew].join('|');
        })()
    )JS") == "2|true|1|true");

    // 6. Uint8Array ES2025 base64 and hex methods + { read, written } descriptors + options-getter detach.
    assert(text(R"JS(
        (() => {
            const b = Uint8Array.fromBase64('SGVsbG8=');
            const h = b.toHex();
            const u = b.toBase64({ alphabet: 'base64url', omitPadding: true });
            const target = new Uint8Array(8);
            const r1 = target.setFromBase64('SGVsbG8h');
            const dRead = Object.getOwnPropertyDescriptor(r1, 'read');
            const dWritten = Object.getOwnPropertyDescriptor(r1, 'written');
            const keys = Object.keys(r1).join(',');
            const abOpt = new ArrayBuffer(4);
            const uOpt = new Uint8Array(abOpt);
            let optToB64Detached = false, optSetB64Detached = false;
            try {
                uOpt.toBase64({ get alphabet() { abOpt.transfer(); return 'base64'; } });
            } catch (e) {
                optToB64Detached = e instanceof TypeError;
            }
            const abOpt2 = new ArrayBuffer(4);
            const uOpt2 = new Uint8Array(abOpt2);
            try {
                uOpt2.setFromBase64('AAAA', { get alphabet() { abOpt2.transfer(); return 'base64'; } });
            } catch (e) {
                optSetB64Detached = e instanceof TypeError;
            }
            return [
                Array.from(b).join(','), h, u,
                r1.read, r1.written, keys,
                dRead.writable, dRead.enumerable, dRead.configurable,
                dWritten.writable, dWritten.enumerable, dWritten.configurable,
                optToB64Detached, optSetB64Detached
            ].join('|');
        })()
    )JS") == "72,101,108,108,111|48656c6c6f|SGVsbG8|8|6|read,written|true|true|true|true|true|true|true|true");

    // 7. Prototype-chain lookup and `in` stop at a TypedArray exotic for
    // canonical numeric indices (both own in-bounds and invalid/OOB).
    assert(text(R"JS(
        (() => {
            const u8 = new Uint8Array([10, 20]);
            Uint8Array.prototype[5] = 99;
            Uint8Array.prototype['-1'] = 88;
            try {
                const o = Object.create(u8);
                const rGet = [o[0], String(o[5]), String(o['-1']), 0 in o, 5 in o, '-1' in o].join('|');
                let ran = 0;
                const probe = { valueOf() { ran++; return 7; } };
                const arrProtoOrig = Object.getPrototypeOf(Array.prototype);
                Object.setPrototypeOf(Array.prototype, u8);
                try {
                    const arr = [];
                    arr[5] = probe;
                    return rGet + '|' + ran + '|' + arr.length + '|' + Object.prototype.hasOwnProperty.call(arr, 5);
                } finally {
                    Object.setPrototypeOf(Array.prototype, arrProtoOrig);
                }
            } finally {
                delete Uint8Array.prototype[5];
                delete Uint8Array.prototype['-1'];
            }
        })()
    )JS") == "10|undefined|undefined|true|false|false|0|0|false");
}
