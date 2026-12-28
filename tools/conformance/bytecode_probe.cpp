// Runs a script through both engines and prints what each answered.
//
// The bytecode VM (src/js/VM.cpp, src/js/BytecodeCompiler.cpp) exists but is
// not what a page runs on: `JsInterpreter::eval` is the tree-walker, and the
// VM is reachable only through `eval_bytecode`. ROADMAP row 7 says the VM is
// to become the engine with the tree-walker kept as a differential oracle,
// which only works if the two can be compared case by case. Nothing could
// before this, which is why the compiler was free to refuse `var` for as long
// as it did -- nothing called it.
//
// Usage:  bytecode_probe -            read the script from stdin
//         bytecode_probe <file>       read the script from a file
//         bytecode_probe -e <text>    the script is the argument
//
// Output is one line per path, so a checker can compare them: the side, then
// what happened, then the text. The status is always the second word, so no
// message can be mistaken for a prefix -- an earlier form put the side second
// and a compiler message that itself contained "vm " was read twice. Payloads
// escape backslash, CR and LF, and encode other non-printable or non-ASCII
// bytes as \\xHH, so the original bytes can be recovered without line breaks.
//
//     ast value <type> <text>   the tree-walker's answer
//     vm value <type> <text>    the bytecode VM's answer
//     ast threw <type> <text>   the tree-walker threw
//     vm threw <type> <text>    the VM threw while running
// `type` is a JavaScript value kind, `number-negative-zero` for numeric -0,
// or `native` for a C++ exception. Negative zero still stringifies as `0`.
//     vm compile-error <message>   bytecode compilation failed
//     ast/vm value-unprintable <message>   result conversion threw
//     ast/vm threw-unprintable <message>   thrown-value conversion threw
//
// Each path uses a fresh interpreter over the same document; script globals
// from the first path must not leak into the second.

#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsOps.hpp"   // JsScriptScope, as in eval_ast
#include "litebird/js/Heap.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

using namespace litebird;

namespace {

// A completion held outside the interpreter must survive a checkpoint's gc.
struct CompletionRoot {
    JsValue value = JsValue::make_undefined();
    CompletionRoot() {
        Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            roots.push_back(&value);
        });
    }
    ~CompletionRoot() { Heap::default_heap().remove_root_provider(this); }
};

/// Reads the script: stdin, a file, or an argument. Returns false if there is
/// nothing to read.
bool read_source(int argc, char** argv, std::string& source) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-e" && i + 1 < argc) {
            source = argv[++i];
            return true;
        }
    }
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-" || arg == "-e") {
            std::ostringstream buffer;
            buffer << std::cin.rdbuf();
            source = buffer.str();
            return true;
        }
        if (!arg.empty() && arg[0] != '-') {
            std::ifstream file(arg, std::ios::binary);
            if (!file) {
                std::cerr << "bytecode_probe: cannot read " << arg << "\n";
                return false;
            }
            std::ostringstream buffer;
            buffer << file.rdbuf();
            source = buffer.str();
            return true;
        }
    }
    std::ostringstream buffer;
    buffer << std::cin.rdbuf();
    source = buffer.str();
    return true;
}

/// A reversible ASCII encoding of the actual bytes. Literal backslashes are
/// escaped first so a newline cannot be confused with a literal backslash-n.
/// Encoding all non-ASCII bytes also keeps Python's splitlines from splitting
/// on Unicode line/paragraph separators and keeps diagnostics terminal-safe.
std::string one_line(const std::string& text) {
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c >= 0x20 && c <= 0x7e) out += static_cast<char>(c);
        else {
            out += "\\x";
            out += hex[c >> 4];
            out += hex[c & 0x0f];
        }
    }
    return out;
}

// Distinguish values that stringify alike without running script. Function
// and NativeFunction are both callable JavaScript functions, not separate
// language types. Null is separate from objects despite JavaScript typeof.
const char* completion_type(const JsValue& value) {
    switch (value.type) {
        case JsType::Undefined: return "undefined";
        case JsType::Null: return "null";
        case JsType::Boolean: return "boolean";
        case JsType::Number:
            return value.number_val == 0.0 && std::signbit(value.number_val)
                ? "number-negative-zero" : "number";
        case JsType::BigInt: return "bigint";
        case JsType::String: return "string";
        case JsType::Object: return "object";
        case JsType::Function:
        case JsType::NativeFunction: return "function";
        case JsType::Symbol: return "symbol";
    }
    return "unknown";
}

// Conversion is observer code, not the script completion: it can itself
// throw, even when the original completion was already a throw. Never try to
// stringify the conversion exception recursively; what() is a safe engine
// diagnostic and neither unprintable status is evidence of agreement.
void print_completion(const char* side, const char* status, const JsValue& value) {
    CompletionRoot root;
    root.value = value;
    std::string text;
    try {
        text = root.value.to_string();
    } catch (const std::exception& error) {
        std::cout << side << ' ' << status << "-unprintable " << one_line(error.what()) << "\n";
        return;
    } catch (...) {
        std::cout << side << ' ' << status << "-unprintable unknown conversion error\n";
        return;
    }
    std::cout << side << ' ' << status << ' ' << completion_type(root.value) << ' ' << one_line(text) << "\n";
}

} // namespace

int main(int argc, char** argv) {
    std::string source;
    if (!read_source(argc, argv, source)) return 2;

    auto doc = std::make_shared<Document>();
    doc->set_title("bytecode probe");

    // The tree-walker first, on its own interpreter, so that whatever it
    // leaves in the global object cannot be what makes the VM agree.
    {
        JsInterpreter interpreter(doc);
        try {
            // Catch inside the scope, as eval_ast does, so its checkpoint
            // runs even on an uncaught script error. Preserve the error and
            // root its thrown value until after that checkpoint.
            CompletionRoot result;
            std::exception_ptr pending;
            {
                JsScriptScope script_scope;
                try {
                    result.value = interpreter.run(source);
                } catch (const JsThrow& thrown) {
                    result.value = thrown.value;
                    pending = std::current_exception();
                } catch (const std::exception& error) {
                    if (js_is_internal_unwind(error)) throw;
                    pending = std::current_exception();
                }
            }
            if (pending) std::rethrow_exception(pending);
            print_completion("ast", "value", result.value);
        } catch (const JsThrow& thrown) {
            print_completion("ast", "threw", thrown.value);
        } catch (const JsStackOverflow&) {
            std::cout << "ast threw native RangeError: Maximum call stack size exceeded\n";
        } catch (const std::exception& error) {
            std::cout << "ast threw native " << one_line(error.what()) << "\n";
        }
    }

    // Then the VM, on a fresh interpreter of its own.
    {
        JsInterpreter interpreter(doc);
        // Compiler errors and runtime throws need distinct tags. Otherwise a
        // user-thrown string containing "not supported by the bytecode
        // compiler" can masquerade as a refusal. eval_bytecode recompiles;
        // the preliminary compilation has no script side effects.
        try {
            interpreter.compile_to_bytecode(source);
        } catch (const JsThrow& thrown) {
            print_completion("vm", "threw", thrown.value);
            return 0;
        } catch (const JsStackOverflow&) {
            std::cout << "vm threw native RangeError: Maximum call stack size exceeded\n";
            return 0;
        } catch (const std::exception& error) {
            std::cout << "vm compile-error " << one_line(error.what()) << "\n";
            return 0;
        }
        try {
            JsValue result = interpreter.eval_bytecode(source);
            print_completion("vm", "value", result);
        } catch (const JsThrow& thrown) {
            print_completion("vm", "threw", thrown.value);
        } catch (const JsStackOverflow&) {
            std::cout << "vm threw native RangeError: Maximum call stack size exceeded\n";
        } catch (const std::exception& error) {
            std::cout << "vm threw native " << one_line(error.what()) << "\n";
        }
    }
    return 0;
}
