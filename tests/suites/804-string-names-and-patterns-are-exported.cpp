// Phase 804, finding 804: a string module name and every name a binding
// pattern binds are exported names.
//
// The module transformer's static subset refused three forms the grammar
// allows, each behind a comment that dated it: `module_export_name_token`
// "deliberately leaves string-named imports/exports to a future complete
// module grammar", and the declaration collector refused binding patterns
// "instead of silently omitting one of their exported bindings". Node
// v22.22.3 accepts all of them; this engine now does too, and still refuses
// what it refused: an import shorthand with a string, an export clause with
// a string and no `as` (without `from`), and a duplicate export name.
//
// Every positive case runs as a module worker over files under an origin
// root, so the import side and the export side are the real graph: the
// worker's entry imports what the dependency exported and posts the values.
TEST(string_names_and_binding_patterns_are_exported) {
    using namespace litebird;
    namespace fs = std::filesystem;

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

    const fs::path root = fs::temp_directory_path() /
        ("litebird_module_names_804_" + std::to_string(static_cast<long>(::getpid())));
    fs::remove_all(root);
    fs::create_directories(root);
    {
        std::ofstream dep(root / "dep.js");
        dep << "export const d = 9;\n"
               "export { d as \"raw name\" };\n"
               "const v = 3;\n"
               "export { v as \"str name\" };\n"
               "export let ma = 1, mb = 5;\n"
               "ma = 2;\n"
               "export const { po, qo: { nq }, rr = 7, ...prest } = "
               "{ po: 1, qo: { nq: 2 }, zz: 9 };\n"
               "export const [ax, , ay = 5, ...atail] = [7, 8, 9];\n";
        std::ofstream chain(root / "chain.js");       // bare string re-export
        chain << "export { \"raw name\" } from './dep.js';\n";
        std::ofstream chain2(root / "chain2.js");     // string re-export renamed
        chain2 << "export { \"raw name\" as aliased } from './dep.js';\n";
        std::ofstream chain3(root / "chain3.js");     // star carries string names
        chain3 << "export * from './dep.js';\n";
        std::ofstream chain4(root / "chain4.js");     // namespace export, string name
        chain4 << "export * as \"ns name\" from './dep.js';\n";
    }

    struct Case {
        const char* name;
        const char* entry;
        const char* expect;   // required substring of the reply, or of the error
        bool expect_error;
    };
    const Case cases[] = {
        {"multi-declarator",
         "import { ma, mb } from './dep.js';\n"
         "postMessage({ ma: ma, mb: mb });\n",
         "\"ma\":2,\"mb\":5", false},
        {"object-pattern",
         "import { po, nq, rr, prest } from './dep.js';\n"
         "postMessage({ po: po, nq: nq, rr: rr, prest: JSON.stringify(prest) });\n",
         "\"po\":1,\"nq\":2,\"rr\":7,\"prest\":\"{\\\"zz\\\":9}\"", false},
        {"array-pattern",
         "import { ax, ay, atail } from './dep.js';\n"
         "postMessage({ ax: ax, ay: ay, atail: JSON.stringify(atail) });\n",
         "\"ax\":7,\"ay\":9,\"atail\":\"[]\"", false},
        {"string-export-and-import",
         "import { \"str name\" as s } from './dep.js';\n"
         "postMessage({ s: s });\n",
         "\"s\":3", false},
        {"namespace-string-keys",
         "import * as ns from './dep.js';\n"
         "postMessage({ s: ns['str name'], raw: ns['raw name'],\n"
         "              enumerable: Object.keys(ns).indexOf('str name') >= 0 });\n",
         "\"s\":3,\"raw\":9,\"enumerable\":true", false},
        {"string-reexport-bare",
         "import { \"raw name\" as rr } from './chain.js';\n"
         "postMessage({ rr: rr });\n",
         "\"rr\":9", false},
        {"string-reexport-as",
         "import { aliased } from './chain2.js';\n"
         "postMessage({ a: aliased });\n",
         "\"a\":9", false},
        {"star-carries-string-names",
         "import { \"raw name\" as rr } from './chain3.js';\n"
         "postMessage({ rr: rr });\n",
         "\"rr\":9", false},
        {"namespace-export-string-name",
         "import { \"ns name\" as n } from './chain4.js';\n"
         "postMessage({ raw: n['raw name'], s: n['str name'] });\n",
         "\"raw\":9,\"s\":3", false},
        {"invalid-import-shorthand",
         "import { \"s\" } from './dep.js';\n"
         "postMessage({ never: 1 });\n",
         "must be an identifier", true},
        {"invalid-export-no-as",
         "export { \"s\" };\n"
         "postMessage({ never: 1 });\n",
         "local export bindings must be identifiers", true},
        {"duplicate-string-export",
         "const a = 1, b = 2;\n"
         "export { a as \"dup\", b as \"dup\" };\n"
         "postMessage({ never: 1 });\n",
         "duplicate export 'dup'", true},
    };

    for (const Case& c : cases) {
        std::ofstream entry(root / "entry.js");
        entry << c.entry;
        entry.close();

        ResourceLoader::set_origin_root_for_testing("https://names804.example.test",
                                                    root.string());
        auto doc = std::make_shared<Document>();
        doc->set_url("https://names804.example.test/app/page.html");
        JsInterpreter js(doc);
        js.load_page("<!doctype html><body></body>", true);
        js.eval(R"js(
            var reply804 = null, error804 = '';
            var worker804 = new Worker('/entry.js', { type: 'module' });
            worker804.onmessage = function(event) { reply804 = event.data; };
            worker804.onerror = function(event) { error804 = event.message; };
        )js");
        assert(wait_for(js, "reply804 !== null || error804 !== ''"));
        const std::string error = js.eval("error804").to_string();
        if (c.expect_error) {
            std::cerr << "CASE " << c.name << ": error=" << error << "\n";
            assert(error.rfind("SyntaxError:", 0) == 0);
            assert(error.find(c.expect) != std::string::npos);
        } else {
            const std::string reply =
                js.eval("JSON.stringify(reply804)").to_string();
            std::cerr << "CASE " << c.name << ": reply=" << reply << "\n";
            assert(error.empty());
            assert(reply.find(c.expect) != std::string::npos);
        }
        js.eval("worker804.terminate();");
        WorkerObject::shutdown_all_workers();
        ResourceLoader::clear_origin_roots_for_testing();
    }
    fs::remove_all(root);
}
