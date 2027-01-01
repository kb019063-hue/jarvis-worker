// Phase 1376, finding 1376: `SharedArrayBuffer` — the constructor and its
// growable form, `byteLength`/`maxByteLength`/`growable`/`grow`/`slice`, the
// brand that parts it from `ArrayBuffer` in both directions, and the `DataView`
// and typed array that look through one.
TEST(shared_array_buffer_and_its_views) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };

    // 1. The constructor: a global function of one argument, `new` only, a
    // prototype of its own, and a block of zeroed bytes.
    assert(ask(R"JS(
        var out = [];
        out.push(typeof SharedArrayBuffer, SharedArrayBuffer.name, SharedArrayBuffer.length,
                 typeof SharedArrayBuffer.prototype, SharedArrayBuffer.prototype.constructor === SharedArrayBuffer,
                 Object.getPrototypeOf(SharedArrayBuffer) === Function.prototype,
                 Object.getPrototypeOf(SharedArrayBuffer.prototype) === Object.prototype,
                 Object.getPrototypeOf(SharedArrayBuffer.prototype) === ArrayBuffer.prototype);
        var sab = new SharedArrayBuffer(4);
        out.push(sab.byteLength, sab.maxByteLength, sab.growable,
                 Object.prototype.toString.call(sab), String(sab[Symbol.toStringTag]),
                 new SharedArrayBuffer().byteLength, new SharedArrayBuffer(-0).byteLength);
        var zero = new DataView(sab);
        out.push(zero.getUint8(0), zero.getUint32(0));
        try { SharedArrayBuffer(4); out.push('did-not-throw'); }
        catch (e) { out.push(e.name); }
        try { SharedArrayBuffer.prototype.byteLength; out.push('did-not-throw'); }
        catch (e) { out.push(e.name); }
        try { new SharedArrayBuffer(-1); out.push('did-not-throw'); }
        catch (e) { out.push(e.name); }
        // ToIndex truncates: a fractional length is the integer below it, and
        // only a negative one or one past 2^53 is a RangeError.
        out.push(new SharedArrayBuffer(1.5).byteLength);
        try { new SharedArrayBuffer(4, {maxByteLength: 2}); out.push('did-not-throw'); }
        catch (e) { out.push(e.name); }
        return out.join('|');
    )JS") == "function|SharedArrayBuffer|1|object|true|true|true|false|"
             "4|4|false|[object SharedArrayBuffer]|SharedArrayBuffer|0|0|0|0|TypeError|TypeError|"
             "RangeError|1|RangeError");

    // 2. The growable form: `growable`, `grow` upwards within `maxByteLength`,
    // the bytes already there kept, the new ones zero, and no way to shrink.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(2, {maxByteLength: 8});
        new Uint8Array(sab)[0] = 7;
        new Uint8Array(sab)[1] = 9;
        out.push(sab.byteLength, sab.maxByteLength, sab.growable);
        out.push(sab.grow(5), sab.byteLength, sab.maxByteLength, sab.growable);
        var view = new Uint8Array(sab);
        out.push(view.length, view[0], view[1], view[2], view[4]);
        var tracked = new Uint8Array(sab);
        sab.grow(8);
        out.push(sab.byteLength, tracked.length, view.length);
        try { sab.grow(9); out.push('did-not-throw'); } catch (e) { out.push(e.name); }
        try { sab.grow(4); out.push('did-not-throw'); } catch (e) { out.push(e.name); }
        try { sab.grow(-1); out.push('did-not-throw'); } catch (e) { out.push(e.name); }
        var fixed = new SharedArrayBuffer(4);
        try { fixed.grow(4); out.push('did-not-throw'); } catch (e) { out.push(e.name); }
        out.push(typeof new ArrayBuffer(4).grow);
        return out.join('|');
    )JS") == "2|8|true||5|8|true|5|7|9|0|0|8|8|8|RangeError|RangeError|RangeError|TypeError|undefined");

    // 3. The brand, both ways: each prototype's accessors and methods answer for
    // its own kind of buffer and throw a TypeError for the other, and an
    // accessor carried onto the other kind throws where it is read.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(4);
        var ab = new ArrayBuffer(4);
        var abProto = ArrayBuffer.prototype, sabProto = SharedArrayBuffer.prototype;
        for (var name of ['byteLength', 'maxByteLength', 'detached', 'resizable', 'immutable']) {
            try { Object.getOwnPropertyDescriptor(abProto, name).get.call(sab); out.push('ab.' + name + ':no-throw'); }
            catch (e) { out.push('ab.' + name + ':' + e.name); }
        }
        for (var name of ['slice', 'resize', 'transfer', 'transferToFixedLength', 'transferToImmutable', 'sliceToImmutable']) {
            try { abProto[name].call(sab); out.push('ab.' + name + ':no-throw'); }
            catch (e) { out.push('ab.' + name + ':' + e.name); }
        }
        for (var name of ['byteLength', 'maxByteLength', 'growable']) {
            try { Object.getOwnPropertyDescriptor(sabProto, name).get.call(ab); out.push('sab.' + name + ':no-throw'); }
            catch (e) { out.push('sab.' + name + ':' + e.name); }
        }
        for (var name of ['grow', 'slice']) {
            try { sabProto[name].call(ab); out.push('sab.' + name + ':no-throw'); }
            catch (e) { out.push('sab.' + name + ':' + e.name); }
        }
        for (var name of ['byteLength', 'growable']) {
            var d = Object.getOwnPropertyDescriptor(sabProto, name);
            Object.defineProperty(ab, name, d);
            try { ab[name]; out.push('carried.' + name + ':no-throw'); }
            catch (e) { out.push('carried.' + name + ':' + e.name); }
        }
        try { abProto.slice.call({}); out.push('no-throw'); } catch (e) { out.push('plain:' + e.name); }
        try { sabProto.slice.call({}); out.push('no-throw'); } catch (e) { out.push('plain:' + e.name); }
        try { sabProto.slice.call([]); out.push('no-throw'); } catch (e) { out.push('array:' + e.name); }
        return out.join('|');
    )JS") == "ab.byteLength:TypeError|ab.maxByteLength:TypeError|ab.detached:TypeError|"
             "ab.resizable:TypeError|ab.immutable:TypeError|ab.slice:TypeError|ab.resize:TypeError|"
             "ab.transfer:TypeError|ab.transferToFixedLength:TypeError|ab.transferToImmutable:TypeError|"
             "ab.sliceToImmutable:TypeError|sab.byteLength:TypeError|sab.maxByteLength:TypeError|"
             "sab.growable:TypeError|sab.grow:TypeError|sab.slice:TypeError|"
             "carried.byteLength:TypeError|carried.growable:TypeError|plain:TypeError|plain:TypeError|"
             "array:TypeError");

    // 4. The views: a DataView and every typed array look through a shared
    // buffer exactly as through an ordinary one, and write to the same bytes.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(24);
        var dv = new DataView(sab, 4, 12);
        var u8 = new Uint8Array(sab);
        var i32 = new Int32Array(sab, 0, 1);
        dv.setUint16(0, 0x1234);
        dv.setFloat64(2, 1.5);
        i32[0] = -7;
        out.push(u8[4], u8[5], u8[6], u8[7], i32[0], dv.getFloat64(2),
                 dv.buffer === sab, u8.buffer === sab, i32.byteOffset, i32.length,
                 ArrayBuffer.isView(dv), ArrayBuffer.isView(u8), u8 instanceof Uint8Array,
                 Object.getPrototypeOf(u8) === Uint8Array.prototype);
        var copy = new Uint8Array(sab, 16, 2);
        copy[0] = 1;
        out.push(u8[16], copy.length);
        out.push(new Uint16Array(sab).length, new Float64Array(sab).length,
                 new BigInt64Array(sab).length, new Uint8ClampedArray(sab).length);
        return out.join('|');
    )JS") == "18|52|63|248|-7|1.5|true|true|0|1|true|true|true|true|1|2|12|3|3|24");

    // 5. `slice`: a copy, the species consulted, and an answer that must be a
    // shared buffer — an ordinary ArrayBuffer, this buffer, or a shorter one is
    // a TypeError rather than a result; another shared buffer of the same
    // length is not, because only the receiver itself is refused.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(8);
        new Uint8Array(sab).set([1, 2, 3, 4, 5, 6, 7, 8]);
        var whole = sab.slice();
        var part = sab.slice(2, 5);
        var tail = sab.slice(-3);
        var none = sab.slice(5, 2);
        out.push(whole.byteLength, new Uint8Array(whole).join(','), whole instanceof SharedArrayBuffer,
                 part.byteLength, new Uint8Array(part).join(','), tail.byteLength,
                 new Uint8Array(tail).join(','), none.byteLength);
        out.push(whole === sab, new Uint8Array(whole).buffer === whole,
                 Object.getOwnPropertyNames(whole).length);
        // A copy, not a window: writing to it leaves the buffer it came from.
        new Uint8Array(whole)[0] = 99;
        out.push(new Uint8Array(whole)[0], new Uint8Array(sab)[0]);
        var seen = [];
        sab.constructor = { [Symbol.species]: function (length) { seen.push(length); return new SharedArrayBuffer(length); } };
        var bySpecies = sab.slice(1, 3);
        out.push(seen.join(','), bySpecies.byteLength, new Uint8Array(bySpecies).join(','),
                 bySpecies instanceof SharedArrayBuffer);
        var cases = {
            ordinary: function (self) { return { [Symbol.species]: function (n) { return new ArrayBuffer(n); } }; },
            same: function (self) { return { [Symbol.species]: function (n) { return self; } }; },
            other: function (self) { return { [Symbol.species]: function (n) { return sab; } }; },
            smaller: function (self) { return { [Symbol.species]: function (n) { return new SharedArrayBuffer(1); } }; },
            notBuffer: function (self) { return { [Symbol.species]: function (n) { return {}; } }; },
            notCtor: function (self) { return { [Symbol.species]: 1 }; }
        };
        for (var key in cases) {
            var holder = new SharedArrayBuffer(8);
            holder.constructor = cases[key](holder);
            try { var made = holder.slice(); out.push(key + ':made:' + made.byteLength); }
            catch (e) { out.push(key + ':' + e.name); }
        }
        var nullSpecies = new SharedArrayBuffer(3);
        nullSpecies.constructor = { [Symbol.species]: null };
        out.push(nullSpecies.slice().byteLength, nullSpecies.slice() instanceof SharedArrayBuffer);
        out.push(SharedArrayBuffer[Symbol.species] !== undefined,
                 Object.getOwnPropertyDescriptor(SharedArrayBuffer, Symbol.species).get.name);
        return out.join('|');
    )JS") == "8|1,2,3,4,5,6,7,8|true|3|3,4,5|3|6,7,8|0|false|true|0|99|1|2|2|2,3|true|"
             "ordinary:TypeError|same:TypeError|other:made:8|smaller:TypeError|notBuffer:TypeError|"
             "notCtor:TypeError|3|true|true|get [Symbol.species]");

    // 6. Subclassing and `Reflect.construct` reach the buffer through
    // new.target's prototype, and a shared buffer is never detached, resized or
    // made immutable by anything an ArrayBuffer can do.
    assert(ask(R"JS(
        var out = [];
        class Mine extends SharedArrayBuffer {}
        var mine = new Mine(2, {maxByteLength: 4});
        out.push(mine instanceof Mine, mine instanceof SharedArrayBuffer, mine instanceof ArrayBuffer,
                 Object.getPrototypeOf(mine) === Mine.prototype, mine.byteLength, mine.growable);
        mine.grow(3);
        out.push(mine.byteLength, mine.growable);
        var reflected = Reflect.construct(SharedArrayBuffer, [3, {maxByteLength: 3}]);
        out.push(reflected.byteLength, reflected.growable);
        var sab = new SharedArrayBuffer(4);
        out.push(sab.detached === undefined,
                 Object.getOwnPropertyDescriptor(ArrayBuffer.prototype, 'detached').get.call(new ArrayBuffer(1)));
        var transferred = 0;
        try { ArrayBuffer.prototype.transfer.call(sab); } catch (e) { transferred = e.name; }
        out.push(transferred, sab.byteLength);
        return out.join('|');
    )JS") == "true|true|false|true|2|true|3|true|3|true|true|false|TypeError|4");
}
