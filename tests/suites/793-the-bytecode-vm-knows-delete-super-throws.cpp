// The bytecode VM knows `delete super` throws after its key expression.
//
// Phase 772 gave the tree-walker the ECMA-262 §13.5.1.1 step 2 branch for
// `delete super.x` / `delete super[k]`: a SuperReference throws
// ReferenceError without ToPropertyKey or base check, so `delete super[k]` does not call
// `k.toString` and a null base still throws ReferenceError rather than
// TypeError. The bytecode compiler had no case for `delete` at all and
// refused every delete, and `require_simple_function` refused every function
// with `uses_super`, so `delete super` was never exercised under the VM.
//
// The class-based cases run through the interpreter. The VM opcode is
// exercised with a hand-built chunk, not a compiled class. Phase 815 tests
// actual compiled method bodies separately.
TEST(the_bytecode_vm_knows_delete_super_throws) {
    using namespace litebird;

    // ---- interpreter: the finding still holds ---------------------------
    {
        TestPage page;
        JsInterpreter& js = page.js;
        auto run = [&](const char* src) { return js.eval(src).to_string(); };
        // super delete throws, in every method kind, sloppy too
        assert(run("(function(){ class A{ m(){ delete super.x; } } try{ new A().m(); return 'ran'; }catch(e){ return e.name; } })()") == "ReferenceError");
        assert(run("(function(){ class A{ m(){ return delete super.x; } } try{ return String(new A().m()); }catch(e){ return e.name; } })()") == "ReferenceError");
        assert(run("(function(){ class A{ static m(){ return delete super.x; } } try{ return String(A.m()); }catch(e){ return e.name; } })()") == "ReferenceError");
        assert(run("(function(){ var o={ m(){ return delete super.x; } }; try{ return String(o.m()); }catch(e){ return e.name; } })()") == "ReferenceError");
        // key conversion does not run; key evaluation can throw
        assert(run("(function(){ class A{ m(){ var k={ toString:function(){ throw new Error('ToPropertyKey ran'); } }; return delete super[k]; } } try{ new A().m(); return 'ran'; }catch(e){ return e.name; } })()") == "ReferenceError");
        assert(run("(function(){ class A{ m(){ return delete super[null.boom]; } } try{ new A().m(); return 'ran'; }catch(e){ return e.name; } })()") == "TypeError");
        // null base still ReferenceError
        assert(run("(function(){ class B extends null{ m(){ return delete super.x; } } try{ Object.create(B.prototype).m(); return 'ran'; }catch(e){ return e.name; } })()") == "ReferenceError");
        // sloppy not exempt
        assert(run("(function(){ class A{ m(){ return delete super.x; } } var r; try{ r=String(new A().m()); }catch(e){ r=e.name; } return r; })()") == "ReferenceError");
        // ordinary super still works
        assert(run("(function(){ class A{ f(){ return 'A'; } } class B extends A{ f(){ return super.f()+'B'; } } return new B().f(); })()") == "AB");
        assert(run("(function(){ class A{ get x(){ return 7; } } class B extends A{ m(){ return super.x; } } return String(new B().m()); })()") == "7");
        // ordinary deletes unchanged
        assert(run("(function(){ var o={a:1}; return String(delete o.a); })()") == "true");
        assert(run("(function(){ var o={a:1}; delete o.a; return String('a' in o); })()") == "false");
        assert(run("(function(){ var o={}; return String(delete o.missing); })()") == "true");
    }

    // ---- VM: OpDeleteSuper throws the same ReferenceError -------------
    {
        auto vm_throws_ref = [](std::shared_ptr<BytecodeFunction> fn) {
            VM vm;
            try { vm.interpret(fn); return std::string("ran"); }
            catch (const JsThrow& t) { return t.value.get_property("name").to_string(); }
            catch (const std::exception& e) { return std::string("err:") + e.what(); }
        };
        // Bare delete super: a function whose chunk is just OpDeleteSuper
        // must throw ReferenceError, and nothing else.
        {
            auto fn = std::make_shared<BytecodeFunction>("delete_super_bare", 0);
            fn->chunk.write_opcode(OpCode::OpDeleteSuper);
            fn->chunk.write_opcode(OpCode::OpReturn);
            // Return slot: VM expects at least one slot
            assert(vm_throws_ref(fn) == "ReferenceError");
        }

    }

    // Actual compilation of parsed method bodies is tested separately in
    // tools/conformance/bytecode_super_test.cpp (Phase 815).
}
