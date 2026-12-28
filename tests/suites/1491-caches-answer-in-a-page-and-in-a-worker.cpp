// Phase 1491, finding 1491: `caches`, `CacheStorage` and `Cache` exist, in
// a page and in a worker, in memory (step 1 of
// docs/tasks/1368-service-workers-do-not-exist.md). A cache is put to and
// matched by the spec's own rules -- method, URL with the query ignored or
// as a prefix as asked, then Vary -- `put` refuses what a browser refuses,
// and `addAll` stores nothing when any of it fails.
TEST(caches_answer_in_a_page_and_in_a_worker) {
    using namespace litebird;

    // Run one async script to its end: it leaves its verdict in __out, and
    // the loop is pumped until it appears, as suite 694 pumps fetch.
    auto run = [](const std::string& script) {
        TestPage page;
        page.load("<!doctype html><body></body>");
        page.js.eval("var __out = '';\n(async () => {\n  const log = [];\n  try {\n" +
                     script +
                     "\n  } catch (e) { log.push('FATAL:' + (e && e.name) + ':' + (e && e.message)); }\n"
                     "  __out = log.join('|');\n})();\n");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
            JsValue v = page.js.eval("__out");
            if (v.type == JsType::String && !v.to_string().empty()) return v.to_string();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return std::string{};
    };

    // What is there, and the storage's own bookkeeping: creation order,
    // has, delete.
    {
        const std::string out = run(R"JS(
            log.push(typeof caches);
            log.push(caches instanceof CacheStorage);
            log.push(caches instanceof Cache);
            try { new Cache(); log.push('ctorCache:ok'); } catch (e) { log.push('ctorCache:' + e.name); }
            try { new CacheStorage(); log.push('ctorStorage:ok'); } catch (e) { log.push('ctorStorage:' + e.name); }
            const b = await caches.open('b1-b');
            await caches.open('b1-a');
            log.push('isCache:' + (b instanceof Cache));
            log.push('has:' + await caches.has('b1-a') + ',' + await caches.has('b1-z'));
            log.push('keys:' + JSON.stringify(await caches.keys()));
            log.push('del:' + await caches.delete('b1-b') + ',' + await caches.delete('b1-b'));
            log.push('keys2:' + JSON.stringify(await caches.keys()));
        )JS");
        assert(out == "object|true|false|ctorCache:TypeError|ctorStorage:TypeError|isCache:true|"
                      "has:true,false|keys:[\"b1-b\",\"b1-a\"]|del:true,false|keys2:[\"b1-a\"]");
    }

    // put, match and the query options; keys answers the stored requests.
    {
        const std::string out = run(R"JS(
            const c = await caches.open('b2');
            await c.put('https://e.test/a.txt?x=1',
                        new Response('hello', {headers: {'X-Test': '1'}}));
            const r = await c.match('https://e.test/a.txt?x=1');
            log.push('match:' + (r && await r.text()) + '/' + (r && r.status) + '/' +
                     (r && r.headers.get('x-test')));
            log.push('miss:' + String(await c.match('https://e.test/nope')));
            log.push('searchMiss:' + String(await c.match('https://e.test/a.txt?x=2')));
            log.push('ignoreSearch:' +
                     !!(await c.match('https://e.test/a.txt?x=2', {ignoreSearch: true})));
            await c.put('https://e.test/dir/b', new Response('B'));
            await c.put('https://e.test/dir/a', new Response('A'));
            const pref = await c.match('https://e.test/dir/', {prefixMatch: true});
            log.push('prefix:' + (pref && await pref.text()));
            const all = await c.matchAll('https://e.test/dir/', {prefixMatch: true});
            const texts = [];
            for (const m of all) texts.push(await m.text());
            log.push('matchAll:' + texts.join(','));
            const ks = await c.keys();
            log.push('keys:' + ks.map(k => k.method + ' ' + k.url).join(';'));
            log.push('del:' + await c.delete('https://e.test/a.txt?x=1') + ',' +
                     await c.delete('https://e.test/a.txt?x=1'));
            log.push('afterDel:' + String(await c.match('https://e.test/a.txt?x=1')));
            // Putting the same URL again replaces it, at the end.
            await c.put('https://e.test/dir/b', new Response('B2'));
            log.push('replaced:' + (await c.keys()).map(k => k.url).join(';'));
        )JS");
        assert(out == "match:hello/200/1|miss:undefined|searchMiss:undefined|ignoreSearch:true|"
                      "prefix:B|matchAll:B,A|"
                      "keys:GET https://e.test/a.txt?x=1;GET https://e.test/dir/b;GET https://e.test/dir/a|"
                      "del:true,false|afterDel:undefined|"
                      "replaced:https://e.test/dir/a;https://e.test/dir/b");
    }

    // What put refuses, each as a TypeError rejection.
    {
        const std::string out = run(R"JS(
            const c = await caches.open('b3');
            async function rejects(label, p) {
                try { await p; log.push(label + ':ok'); }
                catch (e) { log.push(label + ':' + e.name); }
            }
            await rejects('post', c.put(new Request('https://e.test/p', {method: 'POST'}),
                                        new Response('x')));
            await rejects('partial', c.put('https://e.test/p2', new Response('x', {status: 206})));
            const used = new Response('gone');
            await used.text();
            await rejects('used', c.put('https://e.test/u', used));
            await rejects('varyStar', c.put('https://e.test/s',
                                            new Response('x', {headers: {'Vary': '*'}})));
            await rejects('addPost', c.add(new Request('https://e.test/p', {method: 'POST'})));
            log.push('stored:' + (await c.keys()).length);
        )JS");
        assert(out == "post:TypeError|partial:TypeError|used:TypeError|varyStar:TypeError|"
                      "addPost:TypeError|stored:0");
    }

    // add and addAll fetch; addAll stores nothing when any part fails.
    {
        const std::string out = run(R"JS(
            const c = await caches.open('b4');
            await c.add('data:text/plain,added');
            const r = await c.match('data:text/plain,added');
            log.push('added:' + (r && await r.text()));
            await c.addAll(['data:text/plain,one', 'data:text/plain,two']);
            log.push('keys:' + (await c.keys()).length);
            try {
                await c.addAll(['data:text/plain,three', 'http://[invalid']);
                log.push('addAllBad:ok');
            } catch (e) { log.push('addAllBad:' + e.name); }
            log.push('atomic:' + String(await c.match('data:text/plain,three')));
        )JS");
        assert(out == "added:added|keys:3|addAllBad:TypeError|atomic:undefined");
    }

    // Vary: the stored request's headers decide, unless ignored.
    {
        const std::string out = run(R"JS(
            const c = await caches.open('b5');
            await c.put(new Request('https://e.test/v', {headers: {'X-Lang': 'en'}}),
                        new Response('english', {headers: {'Vary': 'X-Lang'}}));
            const en = await c.match(new Request('https://e.test/v', {headers: {'X-Lang': 'en'}}));
            const fr = await c.match(new Request('https://e.test/v', {headers: {'X-Lang': 'fr'}}));
            const ign = await c.match(new Request('https://e.test/v', {headers: {'X-Lang': 'fr'}}),
                                      {ignoreVary: true});
            log.push('en:' + (en && await en.text()));
            log.push('fr:' + String(fr));
            log.push('ign:' + (ign && await ign.text()));
        )JS");
        assert(out == "en:english|fr:undefined|ign:english");
    }

    // A streamed body can be put; putting reads it, so it is used after.
    {
        const std::string out = run(R"JS(
            const c = await caches.open('b6');
            const sr = new Response(new ReadableStream({
                start(ctrl) {
                    ctrl.enqueue(new TextEncoder().encode('streamed'));
                    ctrl.close();
                }
            }));
            await c.put('https://e.test/stream', sr);
            log.push('usedAfterPut:' + sr.bodyUsed);
            const r = await c.match('https://e.test/stream');
            log.push('matched:' + (r && await r.text()));
        )JS");
        assert(out == "usedAfterPut:true|matched:streamed");
    }

    // CacheStorage.match asks the caches in the order they were created.
    {
        const std::string out = run(R"JS(
            const first = await caches.open('b7-first');
            const second = await caches.open('b7-second');
            await first.put('https://e.test/shared', new Response('first'));
            await second.put('https://e.test/shared', new Response('second'));
            const r1 = await caches.match('https://e.test/shared');
            log.push('firstWins:' + (r1 && await r1.text()));
            await caches.delete('b7-first');
            const r2 = await caches.match('https://e.test/shared');
            log.push('thenSecond:' + (r2 && await r2.text()));
        )JS");
        assert(out == "firstWins:first|thenSecond:second");
    }

    // A worker has caches of its own and answers the same way.
    {
        TestPage page;
        page.load("<!doctype html><body></body>");
        page.js.eval(R"JS(
            var __out = '';
            const code =
                "caches.open('b8-wk').then(async (c) => {" +
                " await c.put('https://e.test/w', new Response('from-worker'));" +
                " const r = await c.match('https://e.test/w');" +
                " postMessage('worker:' + (r && await r.text()));" +
                "}).catch(e => postMessage('worker-err:' + (e && e.name)));";
            const w = new Worker('data:text/javascript,' + encodeURIComponent(code));
            w.onmessage = (e) => { __out = e.data; };
            w.onerror = () => { __out = 'worker-error'; };
        )JS");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        std::string out;
        while (std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            JsValue v = page.js.eval("__out");
            if (v.type == JsType::String && !v.to_string().empty()) { out = v.to_string(); break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        assert(out == "worker:from-worker");
    }
}
