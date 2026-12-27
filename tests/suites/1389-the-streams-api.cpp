// Phase 1389, finding 1389: ReadableStream, WritableStream and TransformStream
// did not exist, so neither did `Response.body`, `Blob.stream()` or
// `TextDecoderStream`. The interfaces themselves are held by 73 files of
// tests/wpt/streams and encoding/streams (`make wpt`); this suite has what
// those do not ask: bodies, blobs, a worker, garbage, and the `for await` that
// did not close its iterator when its body threw. The answers of the first
// three groups are Node v22.22.3's.

namespace {
std::string settle1389(JsInterpreter& js, const std::string& body) {
    js.eval("var answer = 'pending'; (async function () { " + body +
            " })().then(function (v) { answer = String(v); }, function (e) { answer = 'threw ' + (e && e.name || e); });");
    const auto start = std::chrono::steady_clock::now();
    while (js.eval("answer").to_string() == "pending" &&
           std::chrono::steady_clock::now() - start < std::chrono::seconds(30)) {
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    return js.eval("answer").to_string();
}

void expect1389(JsInterpreter& js, const char* what, const std::string& body, const std::string& want) {
    const std::string got = settle1389(js, body);
    if (got != want) {
        std::fprintf(stderr, "      [1389] %s\n        got:  %s\n        want: %s\n", what, got.c_str(), want.c_str());
    }
    assert(got == want);
}
} // namespace

TEST(streams_bodies_blobs_and_garbage) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
async function said(f) { try { return String(await f()); } catch (e) { return e && e.name || String(e); } }
function up() {
    return new ReadableStream({ start(c) { c.enqueue(new TextEncoder().encode('up')); c.close(); } });
}
function source(ret) {
    var log = [];
    return { log: log, [Symbol.asyncIterator]() {
        return { next() { return Promise.resolve({ value: 1, done: false }); },
                 return() { log.push('return'); return ret(); } };
    } };
}
)JS");

    // ---- a Response's body -------------------------------------------------
    expect1389(js, "body is one stream, and bodyUsed follows it", R"JS(
        const r = new Response('h\u00e9'), o = [r.body === r.body, r.body instanceof ReadableStream, r.bodyUsed];
        o.push(await r.text(), r.bodyUsed, r.body.locked, await said(() => r.text()), await said(() => r.clone()));
        return o.join('|');)JS", "true|true|false|h\u00e9|true|true|TypeError|TypeError");
    expect1389(js, "no body is null and can be read again", R"JS(
        const r = new Response();
        return JSON.stringify([r.body, await r.text(), r.bodyUsed, await r.text(), new Response(null, { status: 204 }).body]);)JS",
        "[null,\"\",false,\"\",null]");
    expect1389(js, "a clone reads the same bytes on its own", R"JS(
        const r = new Response(ReadableStream.from([new Uint8Array([123]), new Uint8Array([125])])), c = r.clone();
        return [JSON.stringify(await r.json()), c.bodyUsed, await c.text()].join('|');)JS", "{}|false|{}");
    expect1389(js, "a reader locks the body before it reads it", R"JS(
        const r = new Response('abc'), reader = r.body.getReader(), o = [r.bodyUsed, await said(() => r.text())];
        o.push((await reader.read()).value, r.bodyUsed); return o.join('|');)JS", "false|TypeError|97,98,99|true");
    expect1389(js, "a cancelled body is used", R"JS(
        const r = new Response('q'); await r.body.cancel(); return [r.bodyUsed, await said(() => r.text())].join('|');)JS",
        "true|TypeError");
    expect1389(js, "what cannot be a body, and a chunk that is not bytes", R"JS(
        const locked = new ReadableStream(); locked.getReader();
        return [await said(() => new Response(locked)), await said(() => new Response('x', { status: 204 })),
                await said(() => new Response(new ReadableStream({ start(c) { c.enqueue('s'); c.close(); } })).text()),
                await said(() => new Response(new ReadableStream({ start(c) { c.error('why'); } })).text())].join('|');)JS",
        "TypeError|TypeError|TypeError|why");

    // ---- a Request's body --------------------------------------------------
    expect1389(js, "a stream wants duplex, and moves into the next Request", R"JS(
        const url = 'http://a.test/', o = [await said(() => new Request(url, { method: 'POST', body: up() }))];
        const q = new Request(url, { method: 'POST', body: up(), duplex: 'half' }), next = new Request(q);
        o.push(q.bodyUsed, await next.text(), next.bodyUsed, await said(() => new Request(q)));
        const s = new Request(url, { method: 'POST', body: 'str' }), c = s.clone();
        o.push(s.body instanceof ReadableStream, await s.text(), await c.text(), new Request(url).body);
        return o.join('|');)JS", "TypeError|true|up|true|TypeError|true|str|str|");

    // ---- blobs and the codecs ----------------------------------------------
    expect1389(js, "a blob streams its bytes, whole or into a buffer", R"JS(
        const b = new Blob(['x'.repeat(70000)]); let n = 0;
        for await (const chunk of b.stream()) n += chunk.length;
        const view = (await b.stream().getReader({ mode: 'byob' }).read(new Uint8Array(10), { min: 5 })).value;
        return [n, view.length, (await b.bytes()).length].join();)JS", "70000,10,70000");
    expect1389(js, "a character cut between chunks, both ways", R"JS(
        const e = new TextEncoderStream(), w = e.writable.getWriter(), bytes = [], text = [];
        for (const unit of ['\ud83d', '\ude00', '\ud800']) w.write(unit);
        w.close();
        for await (const chunk of e.readable) bytes.push(...chunk);
        const cut = ReadableStream.from([[0xe2], [0x82], [0xac, 0x41]].map(a => new Uint8Array(a)));
        for await (const chunk of cut.pipeThrough(new TextDecoderStream())) text.push(chunk);
        const bad = ReadableStream.from([new Uint8Array([255])]).pipeThrough(new TextDecoderStream('utf-8', { fatal: true }));
        return [bytes, text.join('|'), await said(() => bad.getReader().read())].join(' ');)JS",
        "240,159,152,128,239,191,189 \u20acA TypeError");

    // ---- for await closes its iterator -------------------------------------
    expect1389(js, "a throw in the body closes the iterator, and wins over it", R"JS(
        const a = source(() => Promise.resolve({})), b = source(() => { throw 'close'; }), o = [];
        try { for await (const x of a) throw 'body'; } catch (e) { o.push(e, a.log.join()); }
        try { for await (const x of b) throw 'body'; } catch (e) { o.push(e, b.log.join()); }
        return o.join('|');)JS", "body|return|body|return");
    expect1389(js, "a break does not win over it", R"JS(
        return [await said(async () => { for await (const x of source(() => { throw 'close'; })) break; }),
                await said(async () => { for await (const x of source(() => 7)) break; }),
                await said(async () => { for await (const x of source(() => ({}))) return 'left'; })].join('|');)JS",
        "close|TypeError|left");
    expect1389(js, "nor does the return() of the generator around the loop", R"JS(
        const s = source(() => Promise.resolve({}));
        const g = (async function* () { for await (const x of s) yield x; })();
        await g.next(); const end = await g.return(9);
        return [end.value, end.done, s.log.join()].join('|');)JS", "9|true|return");

    // ---- garbage -----------------------------------------------------------
    // Nothing of a stream that was read, piped, cloned or left half way stays.
    expect1389(js, "streams that are over leave no cell", R"JS(
        async function use() {
            const r = new Response(new Blob(['abc']).stream().pipeThrough(new TransformStream())), c = r.clone();
            await r.text();
            for await (const chunk of c.body) break;
            const it = new ReadableStream({ pull(c) { c.enqueue(1); } })[Symbol.asyncIterator]();
            await it.next();
            new ReadableStream({ pull() { return new Promise(() => {}); } }).getReader().read();
        }
        const counts = [];
        for (let round = 0; round < 3; round++) {
            for (let i = 0; i < 40; i++) await use();
            await new Promise(done => setTimeout(done, 1));
            counts.push(gc().alive_cells);
        }
        return counts[2] - counts[1];)JS", "0");
    // And what is under way survives a collection at every step.
    expect1389(js, "a stream in use is kept", R"JS(
        let i = 0; const out = [];
        const s = new ReadableStream({ pull(c) { gc(); if (i < 5) c.enqueue({ n: i++ }); else c.close(); } })
            .pipeThrough(new TransformStream({ transform(v, c) { gc(); c.enqueue([v.n * 2]); } }));
        const [a, b] = s.tee();
        for await (const v of a) { gc(); out.push(v[0]); }
        for await (const v of b) { gc(); out.push(v[0]); }
        return out.join();)JS", "0,2,4,6,8,0,2,4,6,8");

    // ---- a worker has them too ---------------------------------------------
    expect1389(js, "in a worker", R"JS(
        const src = `(async () => {
            const o = [];
            for await (const t of new Response('w\u00f6').body.pipeThrough(new TextDecoderStream())) o.push(t);
            postMessage(o.join() + '|' + typeof WritableStreamDefaultWriter);
        })()`;
        const w = new Worker('data:text/javascript,' + encodeURIComponent(src));
        return new Promise((ok, no) => { w.onmessage = e => ok(e.data); w.onerror = e => no(e.message); });)JS",
        "w\u00f6|function");
}
