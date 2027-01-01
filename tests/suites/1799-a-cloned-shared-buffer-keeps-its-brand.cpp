// Phase 1799, finding 1799: `structuredClone` of a `SharedArrayBuffer` — the
// clone's type and its prototype, the brand that parts it from an ordinary
// buffer in both directions, a view over it and a growable one, the packet a
// `postMessage` carries, and the transfer list that may not name it.
//
// The answers are Node v22.22.3's, measured on 1 January 2027; the engine's
// own `SharedArrayBuffer` is Phase 1376's.
TEST(a_cloned_shared_buffer_keeps_its_brand) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function(){" + body + "})()").to_string();
    };

    // 1. The clone's type: a `SharedArrayBuffer` with its own prototype, and
    // not the ordinary buffer the clone used to come back as. The bytes and
    // the length are the source's, and the clone is a different object.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(4);
        var c = structuredClone(sab);
        out.push(Object.prototype.toString.call(c));
        out.push(c instanceof SharedArrayBuffer);
        out.push(c instanceof ArrayBuffer);
        out.push(Object.getPrototypeOf(c) === SharedArrayBuffer.prototype);
        out.push(c === sab);
        out.push(c.byteLength, c.maxByteLength, c.growable);
        out.push(new Uint8Array(c).length);
        return out.join('|');
    )JS") == "[object SharedArrayBuffer]|true|false|true|false|4|4|false|4");

    // 2. The brand, both ways: every `ArrayBuffer.prototype` accessor and
    // method refuses the clone, and `SharedArrayBuffer.prototype`'s own accept
    // it — `slice` gives back a shared buffer, and `grow` refuses a buffer
    // that is not growable.
    assert(ask(R"JS(
        var out = [];
        var c = structuredClone(new SharedArrayBuffer(4));
        var abProto = ArrayBuffer.prototype, sabProto = SharedArrayBuffer.prototype;
        for (var name of ['byteLength', 'maxByteLength', 'detached', 'resizable', 'immutable']) {
            try { Object.getOwnPropertyDescriptor(abProto, name).get.call(c); out.push('ab.' + name + ':no-throw'); }
            catch (e) { out.push('ab.' + name + ':' + e.name); }
        }
        for (var name of ['slice', 'resize', 'transfer', 'transferToFixedLength', 'transferToImmutable', 'sliceToImmutable']) {
            try { abProto[name].call(c); out.push('ab.' + name + ':no-throw'); }
            catch (e) { out.push('ab.' + name + ':' + e.name); }
        }
        out.push(Object.prototype.toString.call(sabProto.slice.call(c)));
        try { sabProto.grow.call(c, 4); out.push('no-throw'); } catch (e) { out.push(e.name); }
        return out.join('|');
    )JS") == "ab.byteLength:TypeError|ab.maxByteLength:TypeError|ab.detached:TypeError|"
             "ab.resizable:TypeError|ab.immutable:TypeError|ab.slice:TypeError|"
             "ab.resize:TypeError|ab.transfer:TypeError|ab.transferToFixedLength:TypeError|"
             "ab.transferToImmutable:TypeError|ab.sliceToImmutable:TypeError|"
             "[object SharedArrayBuffer]|TypeError");

    // 3. A view over a shared buffer clones to a view over a shared buffer,
    // and a `DataView` likewise. One buffer reached twice clones to one
    // buffer, as the graph's shape requires.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(4);
        var v = new Uint8Array(sab);
        v[0] = 42;
        var cv = structuredClone(v);
        out.push(Object.prototype.toString.call(cv));
        out.push(Object.prototype.toString.call(cv.buffer));
        out.push(cv.buffer instanceof SharedArrayBuffer);
        out.push(cv[0]);
        var o = structuredClone({ s: sab, t: new Uint8Array(sab) });
        out.push(Object.prototype.toString.call(o.s), Object.prototype.toString.call(o.t.buffer));
        out.push(o.t.buffer === o.s);
        var cdv = structuredClone(new DataView(sab));
        out.push(Object.prototype.toString.call(cdv), Object.prototype.toString.call(cdv.buffer));
        return out.join('|');
    )JS") == "[object Uint8Array]|[object SharedArrayBuffer]|true|42|"
             "[object SharedArrayBuffer]|[object SharedArrayBuffer]|true|"
             "[object DataView]|[object SharedArrayBuffer]");

    // 4. The growable form keeps its growable form: the clone grows, it does
    // not shrink, and it does not grow past the maximum it was made with.
    assert(ask(R"JS(
        var out = [];
        var cg = structuredClone(new SharedArrayBuffer(4, { maxByteLength: 8 }));
        out.push(cg.growable, cg.maxByteLength, cg.byteLength);
        cg.grow(6);
        out.push(cg.byteLength, cg.maxByteLength);
        try { cg.grow(2); out.push('no-throw'); } catch (e) { out.push(e.name); }
        try { cg.grow(9); out.push('no-throw'); } catch (e) { out.push(e.name); }
        return out.join('|');
    )JS") == "true|8|4|6|8|RangeError|RangeError");

    // 5. An ordinary `ArrayBuffer` is unchanged: it clones to an ordinary
    // buffer, with the fixed/resizable metadata it was written with.
    assert(ask(R"JS(
        var out = [];
        var cab = structuredClone(new ArrayBuffer(4));
        out.push(Object.prototype.toString.call(cab));
        out.push(cab instanceof ArrayBuffer, cab instanceof SharedArrayBuffer);
        out.push(Object.getPrototypeOf(cab) === ArrayBuffer.prototype);
        out.push(cab.byteLength, cab.resizable, cab.detached);
        var growable = structuredClone(new ArrayBuffer(4, { maxByteLength: 8 }));
        out.push(growable.resizable, growable.maxByteLength);
        return out.join('|');
    )JS") == "[object ArrayBuffer]|true|false|true|4|false|false|true|8");

    // 6. The transfer list may not name a shared buffer: the list holds
    // `ArrayBuffer`s, and a shared one is refused as an invalid value. The
    // source stays attached, and an ordinary buffer still moves.
    assert(ask(R"JS(
        var out = [];
        var sab = new SharedArrayBuffer(4);
        try { structuredClone(sab, { transfer: [sab] }); out.push('no-throw'); }
        catch (e) { out.push(e.name + ':' + e.message); }
        out.push(sab.byteLength);
        var ab = new ArrayBuffer(4);
        var moved = structuredClone(ab, { transfer: [ab] });
        out.push(Object.prototype.toString.call(moved), ab.byteLength);
        return out.join('|');
    )JS") == "DataCloneError:Found invalid value in transferList.|4|[object ArrayBuffer]|0");

    // 7. The packet a `postMessage` carries: the other end of a channel
    // receives a shared buffer, not an ordinary one. This is the writer and
    // the reader of the message packet, not the in-process clone above.
    page.js.eval(R"JS(
        var mcOut = null;
        var ch = new MessageChannel();
        ch.port2.onmessage = function (ev) {
            mcOut = [
                Object.prototype.toString.call(ev.data.buffer),
                ev.data.buffer instanceof SharedArrayBuffer,
                ev.data.buffer.byteLength,
                Object.prototype.toString.call(ev.data.view.buffer),
                ev.data.view.length
            ].join('|');
        };
        ch.port1.postMessage({
            buffer: new SharedArrayBuffer(4),
            view: new Uint8Array(new SharedArrayBuffer(2))
        });
    )JS");
    for (int i = 0; i < 10 && page.js.eval("mcOut === null").is_truthy(); ++i) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    assert(page.js.eval("mcOut").to_string() ==
           "[object SharedArrayBuffer]|true|4|[object SharedArrayBuffer]|2");
}
