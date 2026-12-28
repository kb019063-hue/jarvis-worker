// Phase 624, finding 624: static module-worker graphs link before evaluating
// bodies, so a cycle sees stable live bindings and runs each module once.
TEST(module_worker_cycles_link_before_evaluation_and_run_once) {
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
        ("litebird_module_worker_cycles_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root);
    {
        std::ofstream entry(root / "entry.js");
        entry << "import { readAFromCycle, setAFromCycle, value as mirroredValue, earlyFunctionResult, entryNamespace } from './cycle.js';\n"
                 "export let value = 1;\n"
                 "export function identity() { return 'linked'; }\n"
                 "export function setValue(next) { value = next; }\n"
                 "export function getValue() { return value; }\n"
                 "export * from './cycle.js';\n"
                 "globalThis.moduleCycleEntryRuns = (globalThis.moduleCycleEntryRuns || 0) + 1;\n"
                 "postMessage({ first: value, mirrored: mirroredValue, earlyFunctionResult: earlyFunctionResult, "
                 "throughFunction: readAFromCycle(), throughNamespace: entryNamespace.getValue(), "
                 "entryRuns: globalThis.moduleCycleEntryRuns, "
                 "cycleRuns: globalThis.moduleCycleRuns });\n"
                 "setAFromCycle(9);\n"
                 "postMessage({ later: value, mirrored: mirroredValue, throughFunction: readAFromCycle(), "
                 "throughNamespace: entryNamespace.getValue(), entryRuns: globalThis.moduleCycleEntryRuns, "
                 "cycleRuns: globalThis.moduleCycleRuns });\n";
    }
    {
        std::ofstream cycle(root / "cycle.js");
        cycle << "import { identity, value, setValue } from './entry.js';\n"
                 "globalThis.moduleCycleRuns = (globalThis.moduleCycleRuns || 0) + 1;\n"
                 "export const earlyFunctionResult = identity();\n"
                 "export function readAFromCycle() { return value; }\n"
                 "export function setAFromCycle(next) { setValue(next); }\n"
                 "export * from './entry.js';\n"
                 "export * as entryNamespace from './entry.js';\n";
    }
    {
        std::ofstream entry(root / "tdz-entry.js");
        entry << "import './tdz-cycle.js';\n"
                 "export let early = 1;\n"
                 "postMessage('unexpected evaluation');\n";
    }
    {
        std::ofstream cycle(root / "tdz-cycle.js");
        cycle << "import { early } from './tdz-entry.js';\n"
                 "export const readTooSoon = early;\n";
    }

    ResourceLoader::set_origin_root_for_testing("https://example.test", root.string());
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"js(
        var moduleCycleMessages = [], moduleCycleError = '';
        var moduleCycleWorker = new Worker('/entry.js', { type: 'module' });
        moduleCycleWorker.onmessage = function(event) { moduleCycleMessages.push(event.data); };
        moduleCycleWorker.onerror = function(event) { moduleCycleError = event.message; };
    )js");

    assert(wait_for(js, "moduleCycleMessages.length === 2 || moduleCycleError !== ''"));
    if (!js.eval("moduleCycleError").to_string().empty()) {
        std::cerr << "[module cycles] worker error: " << js.eval("moduleCycleError").to_string() << '\n';
    }
    assert(js.eval("moduleCycleError").to_string().empty());
    assert(js.eval("moduleCycleMessages.length").to_number() == 2.0);
    assert(js.eval("moduleCycleMessages[0].first").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[0].mirrored").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[0].earlyFunctionResult").to_string() == "linked");
    assert(js.eval("moduleCycleMessages[0].throughFunction").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[0].throughNamespace").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[0].entryRuns").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[0].cycleRuns").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[1].later").to_number() == 9.0);
    assert(js.eval("moduleCycleMessages[1].mirrored").to_number() == 9.0);
    assert(js.eval("moduleCycleMessages[1].throughFunction").to_number() == 9.0);
    assert(js.eval("moduleCycleMessages[1].throughNamespace").to_number() == 9.0);
    assert(js.eval("moduleCycleMessages[1].entryRuns").to_number() == 1.0);
    assert(js.eval("moduleCycleMessages[1].cycleRuns").to_number() == 1.0);

    js.eval("moduleCycleWorker.terminate();");
    js.eval(R"js(
        var moduleCycleTdzResult = '';
        var moduleCycleTdzWorker = new Worker('/tdz-entry.js', { type: 'module' });
        moduleCycleTdzWorker.onmessage = function() { moduleCycleTdzResult = 'unexpected message'; };
        moduleCycleTdzWorker.onerror = function(event) { moduleCycleTdzResult = event.message; };
    )js");
    assert(wait_for(js, "moduleCycleTdzResult !== ''"));
    assert(js.eval("moduleCycleTdzResult").to_string() != "unexpected message");
    assert(js.eval("moduleCycleTdzResult.indexOf('ReferenceError') >= 0").is_truthy());
    js.eval("moduleCycleTdzWorker.terminate();");
    WorkerObject::shutdown_all_workers();
    ResourceLoader::clear_origin_roots_for_testing();
    fs::remove_all(root);
}
