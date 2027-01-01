#include "litebird/js/Bytecode.hpp"
#include "litebird/common/TerminalText.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsOps.hpp"
#include <cmath>
#include <iomanip>

namespace litebird {

size_t Chunk::write(uint8_t byte, int line) {
    code.push_back(byte);
    lines.push_back(line);
    return code.size() - 1;
}

size_t Chunk::write_opcode(OpCode op, int line) {
    return write(static_cast<uint8_t>(op), line);
}

size_t Chunk::add_constant(JsValue value) {
    // Deduplicate simple constants without collapsing signed zeroes.
    for (size_t i = 0; i < constants.size(); ++i) {
        if (constants[i].type == value.type) {
            if (value.type == JsType::Number &&
                constants[i].number_val == value.number_val &&
                std::signbit(constants[i].number_val) == std::signbit(value.number_val)) {
                return i;
            }
            if (value.type == JsType::String && constants[i].string_val == value.string_val) return i;
            if (value.type == JsType::BigInt &&
                constants[i].big_int_value() && value.big_int_value() &&
                bigint_equal(*constants[i].big_int_value(), *value.big_int_value())) {
                return i;
            }
        }
    }
    constants.push_back(std::move(value));
    return constants.size() - 1;
}

void Chunk::disassemble(std::ostream& os, const std::string& name) const {
    // This is a human-readable dump: callers and bytecode may supply text
    // containing terminal instructions. Leave the underlying values intact.
    os << "== Disassembly for " << terminal_safe(name) << " ==\n";
    size_t offset = 0;
    while (offset < code.size()) {
        offset = disassemble_instruction(os, offset);
    }
    os << "================================\n";
}

size_t Chunk::disassemble_instruction(std::ostream& os, size_t offset) const {
    os << std::setfill('0') << std::setw(4) << offset << " ";

    if (offset > 0 && lines[offset] == lines[offset - 1]) {
        os << "   | ";
    } else {
        os << std::setfill(' ') << std::setw(4) << lines[offset] << " ";
    }

    uint8_t instruction = code[offset];
    auto op = static_cast<OpCode>(instruction);
    os << std::setfill(' ') << std::left << std::setw(18) << opcode_name(op) << std::right;

    switch (op) {
        case OpCode::OpConstant:
        case OpCode::OpGetGlobal:
        case OpCode::OpGetGlobalChecked:
        case OpCode::OpSetGlobal:
        case OpCode::OpInitConstGlobal:
        case OpCode::OpDeleteGlobal:
        case OpCode::OpGetProperty:
        case OpCode::OpSetProperty:
        case OpCode::OpDeleteProperty:
        case OpCode::OpThrowTypeError: {
            uint8_t const_idx = code[offset + 1];
            os << " '" << terminal_safe(js_output_text(constants[const_idx].to_string()))
               << "' (idx=" << (int)const_idx << ")\n";
            return offset + 2;
        }
        case OpCode::OpSetLiteralSlot: {
            uint8_t slot = code[offset + 1];
            uint8_t tag = code[offset + 2];
            os << " slot=" << (int)slot << " tag=" << (int)tag << "\n";
            return offset + 3;
        }
        case OpCode::OpObjectDefineAccessor: {
            uint8_t is_setter = code[offset + 1];
            os << (is_setter ? " set\n" : " get\n");
            return offset + 2;
        }
        case OpCode::OpGetLocal:
        case OpCode::OpSetLocal:
        case OpCode::OpMarkTDZ:
        case OpCode::OpInitLocal:
        case OpCode::OpInitConstLocal: {
            uint8_t slot = code[offset + 1];
            os << " slot=" << (int)slot << "\n";
            return offset + 2;
        }
        case OpCode::OpGetLocalChecked:
        case OpCode::OpSetLocalChecked: {
            uint8_t slot = code[offset + 1];
            uint8_t const_idx = code[offset + 2];
            os << " slot=" << (int)slot << " '"
               << terminal_safe(js_output_text(constants[const_idx].to_string()))
               << "' (idx=" << (int)const_idx << ")\n";
            return offset + 3;
        }
        case OpCode::OpJump:
        case OpCode::OpTry:
        case OpCode::OpJumpIfFalse: {
            uint16_t jump = (static_cast<uint16_t>(code[offset + 1]) << 8) | code[offset + 2];
            os << " -> " << (offset + 3 + jump) << "\n";
            return offset + 3;
        }
        case OpCode::OpLoop: {
            uint16_t jump = (static_cast<uint16_t>(code[offset + 1]) << 8) | code[offset + 2];
            os << " -> " << (offset + 3 - jump) << "\n";
            return offset + 3;
        }
        case OpCode::OpCall:
        case OpCode::OpCallMethod:
        case OpCode::OpConstruct: {
            uint8_t arg_count = code[offset + 1];
            os << " args=" << (int)arg_count << "\n";
            return offset + 2;
        }
        case OpCode::OpNewArray: {
            uint8_t count = code[offset + 1];
            os << " count=" << (int)count << "\n";
            return offset + 2;
        }
        case OpCode::OpNewObject: {
            uint8_t count = code[offset + 1];
            os << " entries=" << (int)count << "\n";
            return offset + 2;
        }
        case OpCode::OpClosure: {
            uint8_t const_idx = code[offset + 1];
            uint8_t upval_count = code[offset + 2];
            os << " fn_idx=" << (int)const_idx << " upvalues=" << (int)upval_count << "\n";
            size_t cursor = offset + 3;
            for (uint8_t i = 0; i < upval_count; ++i) {
                uint8_t is_local = code[cursor];
                uint8_t index = code[cursor + 1];
                os << "          |                     "
                   << (is_local ? "local" : "upvalue") << " " << (int)index << "\n";
                cursor += 2;
            }
            return cursor;
        }
        case OpCode::OpGetUpvalue:
        case OpCode::OpSetUpvalue: {
            uint8_t slot = code[offset + 1];
            os << " upval=" << (int)slot << "\n";
            return offset + 2;
        }
        case OpCode::OpGetUpvalueChecked:
        case OpCode::OpSetUpvalueChecked: {
            uint8_t slot = code[offset + 1];
            uint8_t const_idx = code[offset + 2];
            os << " upval=" << (int)slot << " '"
               << terminal_safe(js_output_text(constants[const_idx].to_string()))
               << "' (idx=" << (int)const_idx << ")\n";
            return offset + 3;
        }
        case OpCode::OpCloseUpvalues: {
            uint8_t slot = code[offset + 1];
            os << " from_slot=" << (int)slot << "\n";
            return offset + 2;
        }
        case OpCode::OpGetArg: {
            uint8_t args_slot = code[offset + 1];
            uint8_t arg_index = code[offset + 2];
            os << " args_slot=" << (int)args_slot << " index=" << (int)arg_index << "\n";
            return offset + 3;
        }
        case OpCode::OpBuildRest: {
            uint8_t args_slot = code[offset + 1];
            uint8_t start_index = code[offset + 2];
            os << " args_slot=" << (int)args_slot << " start=" << (int)start_index << "\n";
            return offset + 3;
        }
        case OpCode::OpCreateArguments: {
            uint8_t args_slot = code[offset + 1];
            uint8_t flags = code[offset + 2];
            uint8_t map_count = code[offset + 3];
            os << " args_slot=" << (int)args_slot << " flags=" << (int)flags
               << " map_count=" << (int)map_count << "\n";
            return offset + 4 + map_count;
        }
        case OpCode::OpGetSuper: {
            uint8_t flags = code[offset + 1];
            os << " flags=" << (int)flags;
            if (flags & 2) {
                uint8_t idx = code[offset + 2];
                os << " prop=" << (int)idx;
                os << "\n";
                return offset + 3;
            }
            os << "\n";
            return offset + 2;
        }
        case OpCode::OpInitClassFields: {
            uint8_t slot = code[offset + 1];
            os << " this_slot=" << (int)slot << "\n";
            return offset + 2;
        }
        case OpCode::OpSuperSetRef:
        case OpCode::OpStorePackedSuper:
        case OpCode::OpClassBuild: {
            uint8_t flags = code[offset + 1];
            os << " flags=" << (int)flags << "\n";
            return offset + 2;
        }
        case OpCode::OpSuperCall: {
            uint8_t b0 = code[offset + 1], b1 = code[offset + 2], b2 = code[offset + 3];
            uint8_t b3 = code[offset + 4], argc = code[offset + 5];
            os << " state=(" << (int)b0 << "," << (int)b1 << ") this=(" << (int)b2 << "," << (int)b3
               << ") argc=" << (int)argc << "\n";
            return offset + 6;
        }
        case OpCode::OpNewPrivateName:
        case OpCode::OpCheckPrivateBase:
        case OpCode::OpGetPrivate:
        case OpCode::OpGetPrivateRef:
        case OpCode::OpStorePackedPrivate:
        case OpCode::OpHasPrivate: {
            uint8_t idx = code[offset + 1];
            os << " name_idx=" << (int)idx << "\n";
            return offset + 2;
        }
        case OpCode::OpSetPrivate:
        case OpCode::OpClassDefineMethod:
        case OpCode::OpClassAddInstanceField:
        case OpCode::OpClassSetName:
        case OpCode::OpClassDefineStaticField: {
            uint8_t flags = code[offset + 1];
            uint8_t idx = code[offset + 2];
            os << " flags=" << (int)flags << " const=" << (int)idx << "\n";
            return offset + 3;
        }
        case OpCode::OpRegExp: {
            uint8_t pat_idx = code[offset + 1];
            uint8_t flags_idx = code[offset + 2];
            os << " /" << terminal_safe(js_output_text(constants[pat_idx].to_string()))
               << "/" << terminal_safe(js_output_text(constants[flags_idx].to_string()))
               << " (pat=" << (int)pat_idx << ", flags=" << (int)flags_idx << ")\n";
            return offset + 3;
        }
        case OpCode::OpImportCall: {
            uint8_t has_options = code[offset + 1];
            os << " has_options=" << (int)has_options << "\n";
            return offset + 2;
        }
        case OpCode::OpSetPropertyWith: {
            uint8_t name_idx = code[offset + 1];
            os << " '" << terminal_safe(js_output_text(constants[name_idx].to_string()))
               << "' (idx=" << (int)name_idx << ")\n";
            return offset + 2;
        }
        case OpCode::OpResolveWithRead:
        case OpCode::OpResolveWithCall:
        case OpCode::OpResolveWithRef:
        case OpCode::OpDeleteWith: {
            uint8_t name_idx = code[offset + 1];
            uint8_t count = code[offset + 2];
            os << " '" << terminal_safe(js_output_text(constants[name_idx].to_string()))
               << "' count=" << (int)count << "\n";
            return offset + 3 + 2 * count;
        }
        default:
            os << "\n";
            return offset + 1;
    }
}

} // namespace litebird
