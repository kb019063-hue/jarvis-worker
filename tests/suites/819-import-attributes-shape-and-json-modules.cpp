// Phase 819, finding 819: import attributes (`with { ... }`) and JSON modules.
//
// The module graph now parses an attributes clause on static import/re-export
// and an options bag on dynamic `import()`, carries the pairs to the fetch
// (so MIME and JSON-module rules apply in Node v22.22.3's order), and
// evaluates `type: "json"` as a JSON module whose `default` export is the
// parsed value. Every differential line below was pinned against Node
// v22.22.3 first; the module-worker harness mirrors suite 559's.
TEST(import_attributes_are_parsed_carried_and_json_modules_parse) {
    using namespace litebird;

    auto wait_for = [](JsInterpreter& js, const std::string& expression) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(5)) {
            EventLoop::default_loop().tick();
            EventLoop::default_loop().run_microtasks();
            if (js.eval(expression).is_truthy()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return js.eval(expression).is_truthy();
    };

    // Every fixture lives at the origin root so the origin-root loader keeps
    // its real MIME detection: .json -> application/json, .js -> text/javascript.
    const std::filesystem::path root = std::filesystem::temp_directory_path() /
        ("litebird_import_attrs_" + std::to_string(static_cast<long>(::getpid())));
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    {
        std::ofstream fixture(root / "a.json");
        fixture << "{\"n\": 42, \"s\": \"hi\"}\n";
        std::ofstream jsfile(root / "b.js");
        jsfile << "export const jsval = 7;\n";
        std::ofstream broken(root / "bad.json");
        broken << "{\"n\": \n";
        std::ofstream chain(root / "chain.js");
        chain << "export { default as v } from './a.json' with { type: 'json' };\n";
        // The `__proto__` key is the whole reason the JSON module is built with
        // JSON.parse instead of an object literal: Node's own probe says the key
        // stays an own property and the chain is untouched.
        std::ofstream proto(root / "pj.json");
        proto << "{\"__proto__\": {\"polluted\": 1}}\n";
    }

    struct Case {
        const char* name;
        const char* entry;
        // Exact reply JSON, or "" when the case must fail instead.
        const char* expect_reply;
        // Non-empty when the case must fail: the error must start with this
        // kind and contain this substring (Node's wording where Node speaks).
        const char* expect_kind;
        const char* expect_contains;
    };
    const Case cases[] = {
        // -- valid shapes -----------------------------------------------------
        {"static-default",
         "import x from './a.json' with { type: 'json' };\n"
         "postMessage({ n: x.n, s: x.s });\n",
         "{\"n\":42,\"s\":\"hi\"}", "", ""},
        {"static-namespace",
         "import * as ns from './a.json' with { type: 'json' };\n"
         "postMessage({ keys: Object.keys(ns).join(','), n: ns.default.n });\n",
         "{\"keys\":\"default\",\"n\":42}", "", ""},
        {"static-trailing-comma",
         "import x from './a.json' with { type: 'json', };\n"
         "postMessage({ n: x.n });\n",
         "{\"n\":42}", "", ""},
        {"static-string-key",
         "import x from './a.json' with { \"type\": \"json\" };\n"
         "postMessage({ n: x.n });\n",
         "{\"n\":42}", "", ""},
        {"static-empty-clause-on-js",
         "import './b.js' with {};\n"
         "postMessage({ ok: 1 });\n",
         "{\"ok\":1}", "", ""},
        {"newline-before-with",
         "import { jsval } from './b.js'\nwith {};\n"
         "postMessage({ j: jsval });\n",
         "{\"j\":7}", "", ""},
        {"reexport-json",
         "import { v } from './chain.js';\n"
         "postMessage({ n: v.n });\n",
         "{\"n\":42}", "", ""},
        {"dynamic-options",
         "import('./a.json', { with: { type: 'json' } }).then(function (m) {\n"
         "  postMessage({ n: m.default.n, keys: Object.keys(m).join(',') });\n"
         "});\n",
         "{\"n\":42,\"keys\":\"default\"}", "", ""},
        {"dynamic-unknown-option-keys-ignored",
         "import('./b.js', { other: 1 }).then(function (m) {\n"
         "  postMessage({ j: m.jsval });\n"
         "});\n",
         "{\"j\":7}", "", ""},
        // Both argument lists take a trailing comma — test262's
        // dynamic-import/import-attributes/syntax/valid/* pins this as valid.
        {"dynamic-trailing-comma",
         "import('./b.js', { other: 1 },).then(function (m) {\n"
         "  postMessage({ j: m.jsval });\n"
         "});\n",
         "{\"j\":7}", "", ""},
        {"dynamic-specifier-only-trailing-comma",
         "import('./b.js',).then(function (m) {\n"
         "  postMessage({ j: m.jsval });\n"
         "});\n",
         "{\"j\":7}", "", ""},
        {"dynamic-same-instance-as-static",
         "import x from './a.json' with { type: 'json' };\n"
         "import('./a.json', { with: { type: 'json' } }).then(function (m) {\n"
         "  postMessage({ same: m.default === x });\n"
         "});\n",
         "{\"same\":true}", "", ""},
        // -- the __proto__ pin: JSON.parse, not an object literal -------------
        {"json-proto-key-is-own",
         "import d from './pj.json' with { type: 'json' };\n"
         "postMessage({\n"
         "  keys: Object.keys(d).join(','),\n"
         "  chain: Object.getPrototypeOf(d) === Object.prototype,\n"
         "  own: d.__proto__.polluted,\n"
         "  leak: ({}).polluted === undefined\n"
         "});\n",
         "{\"keys\":\"__proto__\",\"chain\":true,\"own\":1,\"leak\":true}", "", ""},
        // -- load-time TypeErrors, Node's order: keys, then type value, then MIME
        {"json-needs-attribute",
         "import x from './a.json';\n"
         "postMessage({ never: 1 });\n",
         "", "TypeError", "needs an import attribute of \"type: json\""},
        {"attribute-type-on-js-mime",
         "import x from './b.js' with { type: 'json' };\n"
         "postMessage({ never: 1 });\n",
         "", "TypeError", "is not of type \"json\""},
        {"unsupported-attribute-key",
         "import x from './b.js' with { foo: 'bar' };\n"
         "postMessage({ never: 1 });\n",
         "", "TypeError", "Import attribute \"foo\" with value \"bar\" is not supported in"},
        {"unsupported-type-value",
         "import x from './b.js' with { type: 'javascript' };\n"
         "postMessage({ never: 1 });\n",
         "", "TypeError", "Import attribute \"type\" with value \"javascript\" is not supported in"},
        // -- parse-time SyntaxErrors ------------------------------------------
        {"attribute-value-must-be-string",
         "import x from './b.js' with { type: 5 };\n"
         "postMessage({ never: 1 });\n",
         "", "SyntaxError", "expected a string import attribute value"},
        {"attribute-key-cannot-be-computed",
         "import x from './b.js' with { ['type']: 'json' };\n"
         "postMessage({ never: 1 });\n",
         "", "SyntaxError", "expected an attribute name in import attributes"},
        {"attribute-keys-cannot-repeat",
         "import x from './b.js' with { type: 'json', type: 'json' };\n"
         "postMessage({ never: 1 });\n",
         "", "SyntaxError", "duplicate import attribute 'type'"},
        // -- the JSON document itself must parse -------------------------------
        {"invalid-json-content",
         "import x from './bad.json' with { type: 'json' };\n"
         "postMessage({ never: 1 });\n",
         "", "SyntaxError", "bad.json"},
        // -- dynamic-only failures arrive as rejections, never sync throws -----
        {"dynamic-json-without-attribute",
         "import('./a.json').then(function (m) {\n"
         "  postMessage({ never: 1 });\n"
         "}, function (e) {\n"
         "  postMessage({ err: e.name + ': ' + e.message });\n"
         "});\n",
         "{\"err\":\"TypeError: Module \\\"https://attrs.example.test/a.json\\\" needs an import attribute of \\\"type: json\\\"\"}",
         "", ""},
        {"dynamic-second-argument-must-be-object",
         "import('./b.js', 5).then(function () {\n"
         "  postMessage({ never: 1 });\n"
         "}, function (e) {\n"
         "  postMessage({ err: e.name + ': ' + e.message });\n"
         "});\n",
         "{\"err\":\"TypeError: The second argument to import() must be an object\"}",
         "", ""},
        {"dynamic-with-must-be-object",
         "import('./b.js', { with: 5 }).then(function () {\n"
         "  postMessage({ never: 1 });\n"
         "}, function (e) {\n"
         "  postMessage({ err: e.name + ': ' + e.message });\n"
         "});\n",
         "{\"err\":\"TypeError: The 'assert' option must be an object\"}",
         "", ""},
        {"dynamic-attribute-value-must-be-string",
         "import('./b.js', { with: { type: 5 } }).then(function () {\n"
         "  postMessage({ never: 1 });\n"
         "}, function (e) {\n"
         "  postMessage({ err: e.name + ': ' + e.message });\n"
         "});\n",
         "{\"err\":\"TypeError: Import assertion value must be a string\"}",
         "", ""},
    };

    for (const Case& c : cases) {
        std::ofstream entry(root / "entry.js");
        entry << c.entry;
        entry.close();

        ResourceLoader::set_origin_root_for_testing("https://attrs.example.test", root.string());
        auto doc = std::make_shared<Document>();
        doc->set_url("https://attrs.example.test/app/page.html");
        JsInterpreter js(doc);
        js.load_page("<!doctype html><body></body>", true);
        js.eval(R"js(
            var aReply = null, aError = '';
            var aWorker = new Worker('/entry.js', { type: 'module' });
            aWorker.onmessage = function(event) { aReply = event.data; };
            aWorker.onerror = function(event) { aError = event.message; };
        )js");
        wait_for(js, "aReply !== null || aError !== ''");
        std::string reply =
            js.eval("aReply === null ? 'null' : JSON.stringify(aReply)").to_string();
        std::string error = js.eval("aError").to_string();
        std::cerr << "819-case " << c.name << ": reply=" << reply << " error=" << error << "\n";
        js.eval("aWorker.terminate();");
        WorkerObject::shutdown_all_workers();
        ResourceLoader::clear_origin_roots_for_testing();

        if (c.expect_reply[0] != '\0') {
            assert(reply == c.expect_reply);
            assert(error.empty());
        } else {
            assert(reply == "null");
            assert(error.rfind(c.expect_kind, 0) == 0);
            assert(error.find(c.expect_contains) != std::string::npos);
        }
    }
    std::filesystem::remove_all(root);
}
