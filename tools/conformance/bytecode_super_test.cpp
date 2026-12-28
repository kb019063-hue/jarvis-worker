// Check the compiler on actual parsed method bodies, not fabricated chunks.
// The whole class is still refused by the script compiler, so this isolates
// the body and does not claim end-to-end bytecode class/method support.
#include "litebird/js/BytecodeCompiler.hpp"
#include "litebird/js/JsLexer.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/VM.hpp"

#include <exception>
#include <iostream>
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
        // Ordinary delete and ordinary super reads must not accidentally
        // compile to OpDeleteSuper or silently produce another value.
        for (const std::string source : {
                 "class A{m(){delete x.y}}", "class A{m(){super.x}}"}) {
            bool refused = false;
            try { compile_method(source); }
            catch (const std::runtime_error& error) {
                const std::string message = error.what();
                refused = message.find("not supported") != std::string::npos ||
                          message.find("Unsupported expression") != std::string::npos;
            }
            if (!refused) throw std::runtime_error("unexpectedly compiled " + source);
        }
        std::cout << "bytecode_super_test: 5 parsed method bodies compiled and executed; 2 negative controls refused\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "bytecode_super_test: " << error.what() << '\n';
        return 1;
    }
}
