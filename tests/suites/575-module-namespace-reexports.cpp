// Phase 575, finding 575: `export * as ns from` exports the dependency's
// namespace as one binding, distinct from `export *`, which republishes each
// named export.
TEST(module_namespace_reexports_are_live) {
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
        ("litebird_module_namespace_reexports_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root);
    {
        std::ofstream source(root / "source.js");
        source << "export let value = 1;\n"
                  "export function bump() { value = value + 1; }\n"
                  "export default 'source-default';\n";
    }
    {
        std::ofstream namespace_reexport(root / "namespace.js");
        namespace_reexport << "export * as everything from './source.js';\n";
    }
    {
        std::ofstream forwarded(root / "forwarded.js");
        forwarded << "export { everything as forwarded } from './namespace.js';\n";
    }
    {
        std::ofstream entry(root / "entry.js");
        entry << "import { everything as named } from './namespace.js';\n"
                 "import { forwarded } from './forwarded.js';\n"
                 "import * as direct from './source.js';\n"
                 "import * as reexportModule from './namespace.js';\n"
                 "const before = named.value;\n"
                 "named.bump();\n"
                 "let assignment = '';\n"
                 "try { named = {}; } catch (error) { assignment = error.name; }\n"
                 "postMessage({ before: before, after: forwarded.value, "
                 "same: named === direct, forwardedSame: forwarded === direct, "
                 "defaultValue: named.default, "
                 "namespaceKeys: Object.keys(named).sort().join(','), "
                 "reexportKeys: Object.keys(reexportModule).sort().join(','), "
                 "assignment: assignment });\n";
    }

    ResourceLoader::set_origin_root_for_testing("https://example.test", root.string());
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"js(
        var namespaceReply = null, namespaceError = '';
        var namespaceWorker = new Worker('/entry.js', { type: 'module' });
        namespaceWorker.onmessage = function(event) { namespaceReply = event.data; };
        namespaceWorker.onerror = function(event) { namespaceError = event.message; };
    )js");

    assert(wait_for(js, "namespaceReply !== null || namespaceError !== ''"));
    assert(js.eval("namespaceError").to_string().empty());
    assert(js.eval("namespaceReply.before").to_number() == 1.0);
    assert(js.eval("namespaceReply.after").to_number() == 2.0);
    assert(js.eval("namespaceReply.same").is_truthy());
    assert(js.eval("namespaceReply.forwardedSame").is_truthy());
    assert(js.eval("namespaceReply.defaultValue").to_string() == "source-default");
    assert(js.eval("namespaceReply.namespaceKeys").to_string() == "bump,default,value");
    assert(js.eval("namespaceReply.reexportKeys").to_string() == "everything");
    assert(js.eval("namespaceReply.assignment").to_string() == "TypeError");

    js.eval("namespaceWorker.terminate();");
    WorkerObject::shutdown_all_workers();
    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);
}
