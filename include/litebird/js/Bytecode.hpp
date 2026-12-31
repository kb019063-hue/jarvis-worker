#pragma once

#include "litebird/js/OpCode.hpp"
#include "litebird/js/JsValue.hpp"
#include <vector>
#include <string>
#include <memory>
#include <iostream>
#include <utility>

namespace litebird {

class Chunk {
public:
    std::vector<uint8_t> code;
    std::vector<JsValue> constants;
    std::vector<int> lines;

    size_t write(uint8_t byte, int line = 0);
    size_t write_opcode(OpCode op, int line = 0);
    size_t add_constant(JsValue value);

    void disassemble(std::ostream& os, const std::string& name) const;
    size_t disassemble_instruction(std::ostream& os, size_t offset) const;
};

struct BytecodeFunction {
    std::string name;
    int arity{0};
    int length{0};
    bool is_arrow{false};
    bool is_strict{false};
    bool is_constructor{true};
    bool is_method{false};
    bool is_class_constructor{false};
    bool is_derived_constructor{false};
    bool has_own_name{false};
    bool uses_super{false};
    uint8_t derived_this_slot{0};
    uint8_t derived_state_slot{0};
    bool is_async{false};
    bool is_generator{false};
    bool needs_args_array{false};
    std::shared_ptr<const std::string> source;
    uint32_t source_start{0};
    uint32_t source_end{0};
    Chunk chunk;
    // Script var declarations exist before any statement runs.
    std::vector<std::string> global_vars;
    std::vector<std::pair<std::string, bool>> global_lexicals;
    std::vector<std::shared_ptr<BytecodeFunction>> sub_functions;

    BytecodeFunction(std::string n = "", int a = 0)
        : name(std::move(n)), arity(a), length(a) {}
};

} // namespace litebird
