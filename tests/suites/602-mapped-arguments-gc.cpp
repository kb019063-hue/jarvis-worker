// Phase 602: mapped arguments and their scope are one traced graph, not roots.
TEST(mapped_arguments_scopes_are_traced_and_collected) {
    auto& heap = Heap::default_heap();
    auto collect = [&]() { heap.collect_garbage(); return heap.collect_garbage().alive_cells; };
    collect();
    {
        JsInterpreter js;
        auto S = [&](const char* code) { return js.eval_ast(code).to_string(); };
        S("function make(a) { return {args:arguments, set:function(v){a=v}, get:function(){return a}}; }"
          "var live=make({v:17});");
        collect();
        // The mapped parameter value is held only by the environment after
        // the closure changes it: the dense argument element keeps the old one.
        S("live.set({v:42});");
        collect();
        assert(S("live.args[0].v") == "42");
        assert(S("live.get()===live.args[0]") == "true");
        S("live.args[0]={v:53};");
        collect();
        assert(S("live.get().v") == "53");
        // The arguments object can be the only escaped owner of its scope.
        S("function only(a){a={v:71};return arguments} var escaped=only({v:70});");
        collect();
        assert(S("escaped[0].v") == "71");
        S("escaped[0]={v:72};");
        collect();
        assert(S("escaped[0].v") == "72");
        // A defined writable descriptor still follows the shared binding.
        S("Object.defineProperty(live.args,'0',{value:{v:88},writable:true});");
        collect();
        assert(S("live.get().v+','+live.args[0].v") == "88,88");
        S("live.set({v:89});");
        collect();
        assert(S("live.args[0].v") == "89");
        // Unmapping is per-index and remains observable across a collection.
        S("delete live.args[0];live.set({v:99});");
        collect();
        assert(S("(0 in live.args)+','+live.get().v") == "false,99");

        // Native code holding just the exotic is an external owner: its scope
        // must not be counted as exclusively heap-owned and then cleared.
        JsValue native_args = js.eval_ast("(function(a){a={v:123};return arguments})({v:10})");
        auto native_exotic = native_args.object_val->exotic;
        native_args = JsValue::make_undefined();
        collect();
        JsValue from_native;
        assert(native_exotic->get(nullptr, "0", from_native));
        assert(from_native.get_property("v").to_number() == 123);
        from_native = JsValue::make_undefined();
        native_exotic.reset();
        collect();

        S("function churn(n){for(var i=0;i<n;i++){(function f(a){eval('a');})(i);}}"
          "function churnArgs(n){for(var i=0;i<n;i++){(function f(a){return arguments[0]})(i);}}");
        collect();
        S("churn(20);churnArgs(20);");
        size_t small = collect();
        S("churn(200);churnArgs(200);");
        size_t large = collect();
        if (large > small + 8) std::cerr << "mapped arguments residue: " << small << " -> " << large << "\n";
        assert(large <= small + 8);
        assert(S("live.get().v+','+escaped[0].v") == "99,72");
    }
    collect();
}
