// Check the compiler on actual parsed method bodies, not fabricated chunks.
#include "litebird/js/BytecodeCompiler.hpp"
#include "litebird/js/JsLexer.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/VM.hpp"

#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace litebird;

static std::shared_ptr<BytecodeFunction> compile_method(const std::string& source) {
    JsLexer lexer(source);
    JsParser parser(lexer.tokenize_all());
    auto program = parser.parse_program();
    if (program->statements.size() != 1)
        throw std::runtime_error("expected one class declaration");
    auto* cls = dynamic_cast<ClassDeclStmt*>(program->statements[0].get());
    if (!cls || cls->cls->members.size() != 1 || !cls->cls->members[0].fn)
        throw std::runtime_error("expected one class method");
    BytecodeCompiler compiler;
    return compiler.compile(cls->cls->members[0].fn->body.get());
}

int main() {
    try {
        struct Witness { const char* source; const char* error; int counter; };
        for (const Witness witness : {
                 Witness{"class A{m(){delete super.x}}", "ReferenceError", 0},
                 Witness{"class A{m(){delete super[null.boom]}}", "TypeError", 0},
                 Witness{"class A{m(){delete super[missing]}}", "ReferenceError", 0},
                 Witness{"class A{m(){delete super[counter++]}}", "ReferenceError", 1},
                 Witness{"class A{static m(){delete super.x}}", "ReferenceError", 0}}) {
            auto fn = compile_method(witness.source);
            VM vm;
            vm.set_global("counter", JsValue::make_number(0));
            std::string kind = "returned";
            try {
                vm.interpret(fn);
            } catch (const JsThrow& error) {
                kind = error.value.get_property("name").to_string();
            }
            if (kind != witness.error || vm.get_global("counter").to_string() != std::to_string(witness.counter))
                throw std::runtime_error("wrong compiled result for " + std::string(witness.source) +
                                         ": " + kind + ", counter " + vm.get_global("counter").to_string());
        }
        // A key object's conversion hook must not run. The key expression
        // reads the object, but calling its toString would throw the number.
        {
            auto doc = std::make_shared<Document>();
            JsInterpreter interpreter(doc);
            JsValue key = interpreter.eval("({toString:function(){throw 42}})");
            auto fn = compile_method("class A{m(){delete super[key]}}");
            VM vm(doc);
            vm.set_global("key", key);
            bool reference_error = false;
            try { vm.interpret(fn); }
            catch (const JsThrow& error) {
                reference_error = error.value.is_object_like() &&
                    error.value.get_property("name").to_string() == "ReferenceError";
            }
            if (!reference_error) throw std::runtime_error("compiled key was converted");
        }
        // Ordinary delete must not compile to OpDeleteSuper (throws
        // ReferenceError: x is not defined instead of Unsupported reference to 'super',
        // and actually deletes property y on an object x), while super.x now
        // compiles to OP_GET_SUPER and reads via [[HomeObject]]'s prototype.
        {
            auto fn = compile_method("class A{m(){delete x.y}}");
            std::ostringstream asm_out;
            fn->chunk.disassemble(asm_out, "delete");
            if (asm_out.str().find("OP_DELETE_SUPER") != std::string::npos ||
                asm_out.str().find("OP_DELETE_PROPERTY") == std::string::npos) {
                throw std::runtime_error("delete x.y compiled to unexpected opcode: " + asm_out.str());
            }
            VM vm;
            auto obj = JsValue::make_object();
            obj.set_property("y", JsValue::make_number(1));
            vm.set_global("x", obj);
            JsValue deleted = vm.interpret(fn);
            if (deleted.type != JsType::Boolean || !deleted.bool_val || obj.has_own_property("y")) {
                throw std::runtime_error("ordinary delete x.y did not remove own property");
            }
        }
        {
            JsLexer lexer("class B{m(){return 42}} class A extends B{m(){return super.m()}} new A().m()");
            JsParser parser(lexer.tokenize_all());
            auto program = parser.parse_program();
            BytecodeCompiler compiler;
            auto fn = compiler.compile(program.get());
            std::ostringstream asm_out;
            auto dump_all = [&](auto& self, const BytecodeFunction& bf) -> void {
                bf.chunk.disassemble(asm_out, bf.name);
                for (const auto& sub : bf.sub_functions) self(self, *sub);
            };
            dump_all(dump_all, *fn);
            if (asm_out.str().find("OP_GET_SUPER") == std::string::npos ||
                asm_out.str().find("OP_CLASS_BUILD") == std::string::npos) {
                throw std::runtime_error("class/super did not emit expected opcodes: " + asm_out.str());
            }
            VM vm;
            JsValue val = vm.interpret(fn);
            if (val.type != JsType::Number || val.number_val != 42) {
                throw std::runtime_error("compiled class super.m() returned " + val.to_string());
            }
        }
        std::cout << "bytecode_super_test: 5 parsed delete bodies + ordinary delete + super.x OP_GET_SUPER pass\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "bytecode_super_test: " << error.what() << '\n';
        return 1;
    }
}
