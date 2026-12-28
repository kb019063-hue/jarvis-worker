// Phase 583, finding 583: each module worker module has a stable import.meta
// object whose url names that module's resolved URL.
TEST(module_worker_import_meta_is_per_module_and_stable) {
    using namespace litebird;
    namespace fs = std::filesystem;

    auto wait_for = [](JsInterpreter& js, const std::string& expression) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expression).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return js.eval(expression).is_truthy();
    };

    const fs::path root = fs::temp_directory_path() /
        ("litebird_module_import_meta_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root);
    {
        std::ofstream dependency(root / "dependency.js");
        dependency << "export function getMeta() { return import.meta; }\n"
                      "export const stable = import.meta === getMeta();\n"
                      "export const url = import.meta.url;\n";
    }
    {
        std::ofstream entry(root / "entry.js");
        entry << "import { getMeta, stable, url as dependencyUrl } from './dependency.js';\n"
                 "const meta = import.meta;\n"
                 "const descriptor = Object.getOwnPropertyDescriptor(meta, 'url');\n"
                 "const originalUrl = meta.url;\n"
                 "meta.url = 'changed';\n"
                 "meta.extra = 7;\n"
                 "function getEntryMeta() { return import.meta; }\n"
                 "postMessage({ entryUrl: originalUrl, dependencyUrl: dependencyUrl, "
                 "stable: meta === import.meta && meta === getEntryMeta(), "
                 "dependencyStable: stable && getMeta() === getMeta(), "
                 "separate: meta !== getMeta(), "
                 "nullPrototype: Object.getPrototypeOf(meta) === null, "
                 "keysHaveUrl: Object.keys(meta).includes('url'), "
                 "keysHaveExtra: Object.keys(meta).includes('extra'), "
                 "namesHaveUrl: Object.getOwnPropertyNames(meta).includes('url'), "
                 "namesHaveExtra: Object.getOwnPropertyNames(meta).includes('extra'), "
                 "urlWritable: descriptor.writable, urlEnumerable: descriptor.enumerable, "
                 "urlConfigurable: descriptor.configurable, urlChanged: meta.url === 'changed', "
                 "extensible: Object.isExtensible(meta), extra: meta.extra });\n";
    }

    ResourceLoader::set_origin_root_for_testing("https://example.test", root.string());
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"js(
        var importMetaReply = null, importMetaError = '';
        var importMetaWorker = new Worker('/entry.js', { type: 'module' });
        importMetaWorker.onmessage = function(event) { importMetaReply = event.data; };
        importMetaWorker.onerror = function(event) { importMetaError = event.message; };
    )js");

    assert(wait_for(js, "importMetaReply !== null || importMetaError !== ''"));
    assert(js.eval("importMetaError").to_string().empty());
    assert(js.eval("importMetaReply.entryUrl").to_string() == "https://example.test/entry.js");
    assert(js.eval("importMetaReply.dependencyUrl").to_string() == "https://example.test/dependency.js");
    assert(js.eval("importMetaReply.stable").is_truthy());
    assert(js.eval("importMetaReply.dependencyStable").is_truthy());
    assert(js.eval("importMetaReply.separate").is_truthy());
    assert(js.eval("importMetaReply.nullPrototype").is_truthy());
    assert(js.eval("importMetaReply.keysHaveUrl").is_truthy());
    assert(js.eval("importMetaReply.keysHaveExtra").is_truthy());
    assert(js.eval("importMetaReply.namesHaveUrl").is_truthy());
    assert(js.eval("importMetaReply.namesHaveExtra").is_truthy());
    assert(js.eval("importMetaReply.urlWritable").is_truthy());
    assert(js.eval("importMetaReply.urlEnumerable").is_truthy());
    assert(js.eval("importMetaReply.urlConfigurable").is_truthy());
    assert(js.eval("importMetaReply.urlChanged").is_truthy());
    assert(js.eval("importMetaReply.extensible").is_truthy());
    assert(js.eval("importMetaReply.extra").to_number() == 7.0);

    js.eval("importMetaWorker.terminate();");
    WorkerObject::shutdown_all_workers();
    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);
}
