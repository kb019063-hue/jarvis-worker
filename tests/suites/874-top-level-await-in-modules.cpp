// Phase 874, finding 874: ES2022 top-level `await` in ES modules (`[[HasTLA]]`
// and ECMA-262 §16.2.1.5.3 asynchronous module graph evaluation) across
// `<script type="module">`, dynamic `import()`, and module `Worker`s,
// cross-checked against Node v22.22.3.

namespace phase874 {

void write_file(const std::filesystem::path& p, const std::string& content) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream out(p, std::ios::binary);
    assert(out.good());
    out << content;
}

bool pump_until(litebird::JsInterpreter& js, const std::string& expr, int timeout_ms = 5000) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        litebird::EventLoop::default_loop().tick();
        litebird::EventLoop::default_loop().run_microtasks();
        if (js.eval(expr).is_truthy()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return js.eval(expr).is_truthy();
}

} // namespace phase874

TEST(top_level_await_in_modules) {
    using namespace litebird;
    namespace fs = std::filesystem;

    const fs::path root =
        fs::temp_directory_path() / ("litebird_tla_874_" + std::to_string(::getpid()));
    fs::remove_all(root);
    fs::create_directories(root);

    // -----------------------------------------------------------------------
    // 1. Parser & module-goal early errors + classic-script preservation
    // -----------------------------------------------------------------------
    {
        auto parse_throws_syntax = [](const std::string& src, bool is_module) {
            try {
                JsLexer lexer(src);
                JsParserContext ctx;
                ctx.strict = is_module;
                ctx.is_module = is_module;
                JsParser parser(lexer.tokenize_all(), nullptr, ctx);
                (void)parser.parse_program();
                return false;
            } catch (const JsSyntaxError&) {
                return true;
            }
        };
        auto parse_has_tla = [](const std::string& src) {
            JsLexer lexer(src);
            JsParserContext ctx;
            ctx.strict = true;
            ctx.is_module = true;
            JsParser parser(lexer.tokenize_all(), nullptr, ctx);
            return parser.parse_program()->has_top_level_await;
        };

        assert(parse_has_tla("const v = await Promise.resolve(5);"));
        assert(parse_has_tla("const m = await import('./lib.mjs');"));
        assert(parse_has_tla("console.log((await import('./lib.mjs')).x);"));
        assert(parse_has_tla("const m = await (import('./lib.mjs'));"));
        assert(parse_has_tla("for await (const v of [1, 2]) {}"));
        assert(parse_has_tla("if (false) { await 0; }"));
        assert(parse_has_tla("class C { [await 'k']() {} }"));

        assert(!parse_has_tla("async function f() { return await 1; }"));
        assert(!parse_has_tla("const f = async () => await 1;"));
        assert(!parse_has_tla("class C { async m() { return await 1; } }"));
        assert(!parse_has_tla("async function f() { for await (const x of []) {} }"));
        assert(!parse_has_tla("const o = { await: 9 };"));

        // `await` is reserved throughout Module code (ECMA-262 §12.7.2).
        const char* bad_module_cases[] = {
            "const await = 1;",
            "function f() { const await = 1; return await; }",
            "function f() { return await 1; }",
            "function f(await) { return await; }",
            "function f(x = await 1) { return x; }",
            "const f = function await() {};",
            "const g = (x = await 1) => x;",
            "const g = () => { const await = 1; return await; };",
            "class C { x = await 1; }",
            "class C { static { await 1; } }",
            "try {} catch (await) {}",
            "class await {}",
            "await: while (false) break await;",
            "function f() { for await (const x of []) {} }",
            "await 0; return 1;",
            "await 0; yield 1;",
            "const aw\\u0061it = 1;",
            "aw\\u0061it 0;",
        };
        for (const char* src : bad_module_cases) {
            assert(parse_throws_syntax(src, /*is_module=*/true));
        }

        // Classic scripts keep `await` as a plain identifier and still reject
        // top-level `await` / `for await`.
        assert(!parse_throws_syntax("var await = 5; await + 1;", /*is_module=*/false));
        assert(parse_throws_syntax("const x = await 5;", /*is_module=*/false));
        assert(parse_throws_syntax("for await (const x of []) {}", /*is_module=*/false));
    }

    // -----------------------------------------------------------------------
    // 2. Document module graphs: syntax forms, ordering, cycles, rejections,
    //    live re-exports, concurrent import(), and GC across suspension
    // -----------------------------------------------------------------------
    phase874::write_file(root / "lib.mjs", "export const x = 10;\n");
    phase874::write_file(root / "syntax.mjs", R"js(
        const v1 = await Promise.resolve(5);
        const m1 = await import('./lib.mjs');
        const v2 = (await import('./lib.mjs')).x;
        const m2 = await (import('./lib.mjs'));
        let sum = 0;
        for await (const n of [Promise.resolve(3), 4]) sum += n;
        async function* agen() { yield 10; yield 20; }
        let asum = 0;
        for await (const n of agen()) asum += n;
        class C { [await Promise.resolve('hi')]() { return 77; } }
        const prop = { await: 9 }.await;
        const thisBefore = this;
        const metaBefore = import.meta.url;
        await 0;
        const thisAfter = this;
        const metaAfter = import.meta.url;
        export function sampleFn() { return 1234; }
        export const { da, db } = await Promise.resolve({ da: 3, db: 4 });
        export default await Promise.resolve(88);
        export const summary = [
            v1, m1.x, v2, m2.x, sum, asum, new C().hi(), prop,
            thisBefore === undefined && thisAfter === undefined,
            typeof arguments === 'undefined',
            metaBefore === metaAfter && metaAfter === 'https://tla.test/syntax.mjs',
            sampleFn.toString().includes('1234'),
        ].join(',');
    )js");
    phase874::write_file(root / "exp-await.mjs",
                         "const v = await Promise.resolve(33); export { v as await };\n");
    phase874::write_file(root / "use-await.mjs",
                         "import { await as w } from './exp-await.mjs'; export const out = w;\n");
    phase874::write_file(root / "live.mjs",
                         "export let count = 1; export function bump() { count += 10; } await 0; count = 2;\n");
    phase874::write_file(root / "reexp.mjs",
                         "export { count, bump } from './live.mjs';\n");
    phase874::write_file(root / "live-use.mjs",
                         "import { count, bump } from './reexp.mjs'; const before = count; bump(); export const res = before + ',' + count;\n");

    // Sibling order: TLA prefix runs synchronously before sync sibling.
    phase874::write_file(root / "sib-a.mjs",
                         "globalThis.log.push('a1'); await 0; globalThis.log.push('a2'); export const x = 1;\n");
    phase874::write_file(root / "sib-b.mjs",
                         "globalThis.log.push('b'); export const y = 2;\n");
    phase874::write_file(root / "sib-entry.mjs",
                         "import { x } from './sib-a.mjs'; import { y } from './sib-b.mjs'; globalThis.log.push('entry:' + x + ':' + y);\n");

    // Static [[HasTLA]] with unexecuted `await` branch.
    phase874::write_file(root / "fa.mjs", "globalThis.log.push('fa'); if (false) { await 0; }\n");
    phase874::write_file(root / "fb.mjs", "import './fa.mjs'; globalThis.log.push('fb');\n");
    phase874::write_file(root / "fs.mjs", "globalThis.log.push('fs');\n");
    phase874::write_file(root / "fc.mjs", "import './fb.mjs'; import './fs.mjs'; globalThis.log.push('fc');\n");

    // `async function` without top-level `await` stays synchronous.
    phase874::write_file(root / "nf.mjs", "globalThis.log.push('nf'); export async function f() { return await 1; }\n");
    phase874::write_file(root / "np.mjs", "import './nf.mjs'; globalThis.log.push('np');\n");
    phase874::write_file(root / "ns.mjs", "globalThis.log.push('ns');\n");
    phase874::write_file(root / "nt.mjs", "import './np.mjs'; import './ns.mjs'; globalThis.log.push('nt');\n");

    // Diamond with async branch ordering (matches Node v22.22.3).
    phase874::write_file(root / "leaf.mjs",
                         "globalThis.log.push('leaf1'); await 0; globalThis.log.push('leaf2'); export const v = 7;\n");
    phase874::write_file(root / "d1.mjs",
                         "import { v } from './leaf.mjs'; globalThis.log.push('d1:' + v); "
                         "await Promise.resolve().then(() => Promise.resolve()); globalThis.log.push('d1-end'); export const a = v + 1;\n");
    phase874::write_file(root / "d2.mjs",
                         "import { v } from './leaf.mjs'; globalThis.log.push('d2:' + v); export const b = v + 2;\n");
    phase874::write_file(root / "dtop.mjs",
                         "import { a } from './d1.mjs'; import { b } from './d2.mjs'; globalThis.log.push('top:' + a + ':' + b);\n");

    // Sync diamond over a TLA leaf (recursive GatherAvailableAncestors).
    phase874::write_file(root / "sleaf.mjs", "await 0; globalThis.log.push('sleaf'); export const v = 3;\n");
    phase874::write_file(root / "sd1.mjs", "import { v } from './sleaf.mjs'; globalThis.log.push('sd1'); export const a = v + 1;\n");
    phase874::write_file(root / "sd2.mjs", "import { v } from './sleaf.mjs'; globalThis.log.push('sd2'); export const b = v + 2;\n");
    phase874::write_file(root / "stop.mjs", "import { a } from './sd1.mjs'; import { b } from './sd2.mjs'; globalThis.log.push('stop:' + a + ':' + b);\n");

    // Cycle 1: hoisted function exported by TLA module called by sync dep.
    phase874::write_file(root / "cb.mjs", "import { foo } from './ca.mjs'; globalThis.log.push('cb:' + foo());\n");
    phase874::write_file(root / "ca.mjs",
                         "import './cb.mjs'; export function foo() { return 42; } "
                         "globalThis.log.push('ca1'); await 0; globalThis.log.push('ca2');\n");

    // Cycle 2: top -> sync A -> TLA B -> A (TDZ on A's `y`, A waits for B).
    phase874::write_file(root / "cyca.mjs",
                         "import { x } from './cycb.mjs'; globalThis.log.push('a:' + x); export const y = 10;\n");
    phase874::write_file(root / "cycb.mjs",
                         "import { y } from './cyca.mjs'; globalThis.log.push('b1'); "
                         "export const x = await Promise.resolve(20); "
                         "let yr; try { yr = y; } catch (e) { yr = e.name; } globalThis.log.push('b2:' + yr);\n");
    phase874::write_file(root / "cyctop.mjs",
                         "import { y } from './cyca.mjs'; import { x } from './cycb.mjs'; "
                         "globalThis.log.push('top:' + x + ':' + y);\n");

    // Cycle 3: two TLA modules referencing each other.
    phase874::write_file(root / "ta.mjs",
                         "import './tb.mjs'; globalThis.log.push('ta1'); await 0; globalThis.log.push('ta2');\n");
    phase874::write_file(root / "tb.mjs",
                         "import './ta.mjs'; globalThis.log.push('tb1'); await 0; globalThis.log.push('tb2');\n");

    // Self-import cycle with aliased binding.
    phase874::write_file(root / "self.mjs",
                         "import { x as sx } from './self.mjs'; let pre; try { pre = sx; } catch (e) { pre = e.name; } "
                         "export const x = await Promise.resolve(55); export const info = pre + ':' + sx;\n");

    // Rejections & recovery.
    phase874::write_file(root / "rleaf.mjs", "const err = { tag: 'boom' }; await 0; throw err;\n");
    phase874::write_file(root / "rtop.mjs", "import './rleaf.mjs'; globalThis.shouldNotRun = true;\n");
    phase874::write_file(root / "prethrow.mjs", "throw new Error('pre-await'); await 0;\n");
    phase874::write_file(root / "pleaf.mjs", "export const base = await Promise.resolve(5);\n");
    phase874::write_file(root / "ppar.mjs", "import { base } from './pleaf.mjs'; throw new Error('parent-' + base);\n");
    phase874::write_file(root / "pgp.mjs", "import './ppar.mjs'; globalThis.gpRan = true;\n");
    phase874::write_file(root / "recover.mjs",
                         "let r = ''; try { await Promise.reject('recovered'); } catch (e) { r = e; } export const val = r;\n");

    // Sync sibling throw after earlier TLA sibling already launched.
    phase874::write_file(root / "sta.mjs",
                         "globalThis.log.push('ta1'); await 0; globalThis.log.push('ta2'); throw new Error('errA');\n");
    phase874::write_file(root / "stb.mjs",
                         "globalThis.log.push('tb'); throw new Error('errB');\n");
    phase874::write_file(root / "ste.mjs",
                         "import './sta.mjs'; import './stb.mjs'; globalThis.log.push('never');\n");

    // Concurrent import() of an in-flight transitive TLA dependency.
    phase874::write_file(root / "slow.mjs",
                         "globalThis.slowRuns = (globalThis.slowRuns || 0) + 1; "
                         "export const v = await new Promise(r => setTimeout(() => r(99), 15));\n");
    phase874::write_file(root / "mid.mjs",
                         "import { v } from './slow.mjs'; export const doubled = v * 2;\n");

    // Externally gated module for forced GC while suspended.
    phase874::write_file(root / "gc-mod.mjs",
                         "const local = { token: 'alive-' + 874 }; "
                         "const resolved = await globalThis.gcGate; "
                         "export const out = local.token + ':' + resolved;\n");

    // Parser-inserted `<script type="module" src>` load delay test.
    phase874::write_file(root / "load-mod.mjs",
                         "globalThis.loadLog.push('m1'); "
                         "await new Promise(r => setTimeout(r, 15)); "
                         "globalThis.loadLog.push('m2');\n");

    // Uncaught TLA rejection reported once via error event, not unhandledrejection.
    phase874::write_file(root / "uncaught.mjs",
                         "await 0; throw new Error('uncaught-874');\n");

    ResourceLoader::set_origin_root_for_testing("https://tla.test", root.string());
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://tla.test/index.html");
        JsInterpreter js(doc);
        js.load_page(R"html(<!doctype html>
<html><body>
  <script>
    window.loadLog = [];
    window.errorCount = 0;
    window.lastError = '';
    window.unhandledCount = 0;
    window.addEventListener('load', () => window.loadLog.push('window-load'));
    window.addEventListener('error', (e) => {
      window.errorCount++;
      window.lastError = e.message || '';
    });
    window.addEventListener('unhandledrejection', () => {
      window.unhandledCount++;
    });
  </script>
  <script type="module" src="/load-mod.mjs" onload="window.loadLog.push('script-load')"></script>
  <script type="module" src="/uncaught.mjs"></script>
</body></html>)html");
        js.notify_document_loaded();

        assert(phase874::pump_until(js, "window.loadLog.includes('window-load') && window.errorCount >= 1"));
        assert(js.eval("window.loadLog.join(',')").to_string() == "m1,m2,script-load,window-load");
        assert(js.eval("window.errorCount").to_number() == 1.0);
        assert(js.eval("window.lastError").to_string().find("uncaught-874") != std::string::npos);
        assert(js.eval("window.unhandledCount").to_number() == 0.0);

        js.eval(R"js(
            window.results = {};
            window.done = false;
            window.fatal = '';
            (async () => {
                try {
                    const syn = await import('/syntax.mjs');
                    window.results.syntax = syn.summary + '|' + syn.default + '|' + syn.da + ',' + syn.db;

                    const ua = await import('/use-await.mjs');
                    window.results.exportAwait = ua.out;

                    const lu = await import('/live-use.mjs');
                    window.results.live = lu.res;

                    globalThis.log = [];
                    await import('/sib-entry.mjs');
                    window.results.sib = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/fc.mjs');
                    window.results.staticTla = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/nt.mjs');
                    window.results.noTla = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/dtop.mjs');
                    window.results.diamond = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/stop.mjs');
                    window.results.syncDiamond = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/ca.mjs');
                    window.results.cycHoist = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/cyctop.mjs');
                    window.results.cycSyncTla = globalThis.log.join(',');

                    globalThis.log = [];
                    await import('/ta.mjs');
                    window.results.cycTwoTla = globalThis.log.join(',');

                    const selfMod = await import('/self.mjs');
                    window.results.selfCyc = selfMod.info;

                    let e1 = null, e2 = null;
                    try { await import('/rtop.mjs'); } catch (e) { e1 = e; }
                    try { await import('/rtop.mjs'); } catch (e) { e2 = e; }
                    window.results.rejCached = (e1 === e2 && e1 && e1.tag === 'boom' && !globalThis.shouldNotRun);

                    let p1 = null, p2 = null;
                    try { await import('/prethrow.mjs'); } catch (e) { p1 = e; }
                    try { await import('/prethrow.mjs'); } catch (e) { p2 = e; }
                    window.results.preThrow = (p1 === p2 && p1 && p1.message === 'pre-await');

                    let gpErr = '';
                    try { await import('/pgp.mjs'); } catch (e) { gpErr = e.message; }
                    window.results.syncParentThrow = gpErr + '|' + !globalThis.gpRan;

                    const rec = await import('/recover.mjs');
                    window.results.recover = rec.val;

                    globalThis.log = [];
                    let se1 = '', se2 = '';
                    try { await import('/ste.mjs'); } catch (e) { se1 = e.message; }
                    await new Promise(r => setTimeout(r, 10));
                    try { await import('/ste.mjs'); } catch (e) { se2 = e.message; }
                    window.results.sibThrow = globalThis.log.join(',') + '|' + se1 + '|' + se2;

                    const [mMid, mSlow] = await Promise.all([import('/mid.mjs'), import('/slow.mjs')]);
                    window.results.concurrent = mMid.doubled + ',' + mSlow.v + ',' + globalThis.slowRuns;
                } catch (e) {
                    window.fatal = String(e && e.message ? e.message : e);
                } finally {
                    window.done = true;
                }
            })();
        )js");
        assert(phase874::pump_until(js, "window.done === true"));
        assert(js.eval("window.fatal").to_string().empty());
        assert(js.eval("window.results.syntax").to_string() ==
               "5,10,10,10,7,30,77,9,true,true,true,true|88|3,4");
        assert(js.eval("window.results.exportAwait").to_number() == 33.0);
        assert(js.eval("window.results.live").to_string() == "2,12");
        assert(js.eval("window.results.sib").to_string() == "a1,b,a2,entry:1:2");
        assert(js.eval("window.results.staticTla").to_string() == "fa,fs,fb,fc");
        assert(js.eval("window.results.noTla").to_string() == "nf,np,ns,nt");
        assert(js.eval("window.results.diamond").to_string() == "leaf1,leaf2,d1:7,d2:7,d1-end,top:8:9");
        assert(js.eval("window.results.syncDiamond").to_string() == "sleaf,sd1,sd2,stop:4:5");
        assert(js.eval("window.results.cycHoist").to_string() == "cb:42,ca1,ca2");
        assert(js.eval("window.results.cycSyncTla").to_string() == "b1,b2:ReferenceError,a:20,top:20:10");
        assert(js.eval("window.results.cycTwoTla").to_string() == "tb1,tb2,ta1,ta2");
        assert(js.eval("window.results.selfCyc").to_string() == "ReferenceError:55");
        assert(js.eval("window.results.rejCached").is_truthy());
        assert(js.eval("window.results.preThrow").is_truthy());
        assert(js.eval("window.results.syncParentThrow").to_string() == "parent-5|true");
        assert(js.eval("window.results.recover").to_string() == "recovered");
        assert(js.eval("window.results.sibThrow").to_string() == "ta1,tb,ta2|errB|errB");
        assert(js.eval("window.results.concurrent").to_string() == "198,99,1");

        // Forced GC while a TLA module is suspended on an external Promise.
        js.eval(R"js(
            window.gcResolve = null;
            window.gcGate = new Promise(r => { window.gcResolve = r; });
            window.gcOut = '';
            import('/gc-mod.mjs').then(m => { window.gcOut = m.out; });
        )js");
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
        js.eval("gc(); gc();");
        js.eval("window.gcResolve('ok');");
        assert(phase874::pump_until(js, "window.gcOut.length > 0"));
        assert(js.eval("window.gcOut").to_string() == "alive-874:ok");
    }

    // -----------------------------------------------------------------------
    // 3. Module Worker with top-level `await` (success + rejection)
    // -----------------------------------------------------------------------
    phase874::write_file(root / "wdep.mjs",
                         "export const base = await Promise.resolve(30);\n");
    phase874::write_file(root / "wdyn.mjs",
                         "export const extra = await Promise.resolve(12);\n");
    phase874::write_file(root / "wok.mjs",
                         "import { base } from './wdep.mjs'; "
                         "const d = await import('./wdyn.mjs'); "
                         "self.postMessage(base + d.extra);\n");
    phase874::write_file(root / "wfail.mjs",
                         "await Promise.resolve(); throw new Error('worker-tla-fail');\n");
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://tla.test/worker.html");
        JsInterpreter js(doc);
        js.load_page(R"html(<!doctype html>
<html><body>
  <script>
    window.wVal = null;
    window.wOkErr = '';
    window.wFailErr = '';
    window.w1 = new Worker('/wok.mjs', { type: 'module' });
    window.w1.onmessage = e => { window.wVal = e.data; };
    window.w1.onerror = e => { window.wOkErr = e.message || 'err'; };
    window.w2 = new Worker('/wfail.mjs', { type: 'module' });
    window.w2.onerror = e => { window.wFailErr = e.message || 'err'; };
  </script>
</body></html>)html");
        js.notify_document_loaded();

        assert(phase874::pump_until(js, "window.wVal !== null && window.wFailErr.length > 0"));
        assert(js.eval("window.wOkErr").to_string().empty());
        assert(js.eval("window.wVal").to_number() == 42.0);
        assert(js.eval("window.wFailErr").to_string().find("worker-tla-fail") != std::string::npos);

        js.eval("window.w1.terminate(); window.w2.terminate();");
        WorkerObject::shutdown_all_workers();
    }

    // -----------------------------------------------------------------------
    // 4. Realm/graph teardown while a TLA module is still suspended
    // -----------------------------------------------------------------------
    phase874::write_file(root / "pending.mjs",
                         "await new Promise(r => setTimeout(r, 30)); export const x = 1;\n");
    {
        auto doc = std::make_shared<Document>();
        doc->set_url("https://tla.test/teardown.html");
        JsInterpreter js(doc);
        js.load_page(R"html(<!doctype html><script type="module" src="/pending.mjs"></script>)html");
        js.notify_document_loaded();
        EventLoop::default_loop().tick();
        EventLoop::default_loop().run_microtasks();
    }
    // Let the timer fire after the JsInterpreter & ScriptModuleGraph are gone
    // without calling run_until_idle (which advances EventLoop's clock skew).
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    EventLoop::default_loop().tick();
    EventLoop::default_loop().run_microtasks();
    EventLoop::default_loop().clear();

    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);
}
