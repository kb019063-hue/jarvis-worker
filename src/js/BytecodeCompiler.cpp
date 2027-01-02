#include "litebird/js/BytecodeCompiler.hpp"
#include "litebird/js/JsOps.hpp"
#include <stdexcept>
#include <algorithm>
#include <unordered_set>

namespace litebird {

// Catch bindings are lexical: simple names, arrays, and objects (including
// defaults and computed keys, with all catch parameters predeclared in TDZ).
// Assignment targets remain outside this compiler's slice.
static bool supported_catch_pattern(const Pattern& pattern) {
    js_check_stack();
    if (pattern.kind == Pattern::Kind::Identifier) return true;
    if (pattern.kind != Pattern::Kind::Array && pattern.kind != Pattern::Kind::Object) return false;
    for (const auto& element : pattern.elements) {
        if (element.target && !supported_catch_pattern(*element.target)) return false;
    }
    return true;
}

BytecodeCompiler::BytecodeCompiler(std::shared_ptr<BytecodeFunction> function)
    : m_function(function ? function : std::make_shared<BytecodeFunction>("__main__", 0)) {
    // Slot 0 is reserved for function/closure receiver or stack alignment
    add_local("");
}

void BytecodeCompiler::compile_binding(const std::string& name, JsDeclKind kind) {
    // ECMA-262 14.3.2: a `let`/`const` belongs to the block it is declared
    // in, and `end_scope` pops it when that block ends. A `var` belongs to
    // the enclosing *function*, however deeply it is nested, so it is not a
    // local of the inner block and must not be popped with it.
    //
    // Where a `var` can live depends on what this compiler has a place
    // for. A function's own body has var slots -- its parameters are the
    // first of them. The script body has none: its bindings are properties
    // of the global object, which is what `OpSetGlobal` writes. Inside `with`,
    // `var x = v` still writes through any intervening `with` object that has
    // an `x` binding before falling back to the function/global var slot.
    //
    // A redeclaration must write the existing slot, not append another
    // local: in particular, `function f(a) { var [a] = [3]; return a; }`
    // has to update the parameter rather than shadow it.
    if (kind == JsDeclKind::Var) {
        emit_assign_identifier(name);
        emit_opcode(OpCode::OpPop);
        return;
    }
    const int slot = resolve_local(name);
    if ((m_scope_depth > 0 || m_is_function)) {
        if (slot != -1 && m_locals[slot].depth == m_scope_depth && m_locals[slot].is_predeclared) {
            // Switch case lexicals are pre-allocated at switch entry in TDZ.
            // Store the initializer value into that slot and clear its TDZ bit.
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(slot));
            emit_opcode(OpCode::OpPop);
            emit_opcode(kind == JsDeclKind::Const ? OpCode::OpInitConstLocal : OpCode::OpInitLocal);
            emit_byte(static_cast<uint8_t>(slot));
        } else {
            add_local(name);
            if (kind == JsDeclKind::Const) {
                m_locals.back().is_const = true;
                emit_opcode(OpCode::OpInitConstLocal);
                emit_byte(static_cast<uint8_t>(m_locals.size() - 1));
            }
        }
    } else {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpSetGlobal);
        emit_byte(static_cast<uint8_t>(name_idx));
        emit_opcode(OpCode::OpPop);
        if (kind == JsDeclKind::Const) {
            emit_opcode(OpCode::OpInitConstGlobal);
            emit_byte(static_cast<uint8_t>(name_idx));
        }
    }
}

void BytecodeCompiler::compile_pattern(const Pattern& pattern, JsDeclKind kind) {
    switch (pattern.kind) {
        case Pattern::Kind::Identifier:
            compile_binding(pattern.name, kind);
            return;
        case Pattern::Kind::Array:
            compile_array_binding(pattern, kind);
            return;
        case Pattern::Kind::Object:
            compile_object_binding(pattern, kind);
            return;
        // `Target` (`a.b` in an assignment pattern) is out of this phase's
        // scope: refuse rather than compile it wrongly.
        default:
            throw std::runtime_error(
                "Destructuring declarations are not supported by the bytecode compiler");
    }
}

void BytecodeCompiler::compile_array_binding(const Pattern& pattern, JsDeclKind kind) {
    js_check_stack();   // patterns nest: [[[x]]] = v
    // The value is on top of the stack; the cursor takes it. The VM holds
    // the cursor, not the stack, so a default expression that itself
    // destructures (or throws, or returns a function that does) opens and
    // closes its own cursor on the nested frame without disturbing this one.
    emit_opcode(OpCode::OpIteratorInit);
    for (const auto& element : pattern.elements) {
        if (element.rest) {
            // AssignmentRestEvaluation drains the remainder before the
            // target is touched; so does OpIteratorDrain.
            emit_opcode(OpCode::OpIteratorDrain);
            if (!element.target) {
                emit_opcode(OpCode::OpPop);   // `[...]` with nothing to bind
                continue;
            }
            compile_pattern(*element.target, kind);
            continue;
        }
        if (!element.target) {                // a hole steps without IteratorValue
            emit_opcode(OpCode::OpIteratorSkip);
            continue;
        }
        if (element.default_value) {
            // ECMA-262 destructuring: the default is used only when the
            // pulled value is undefined — never when it is absent-but-0, or
            // `null`, or a hole in the source's storage. OpIsUndefined peeks
            // the pulled value and pushes the boolean on top of it.
            emit_opcode(OpCode::OpIteratorNext);             // [pulled]
            emit_opcode(OpCode::OpIsUndefined);              // [pulled, is_undef]
            size_t keep = emit_jump(OpCode::OpJumpIfFalse);  // not undefined: keep it
            emit_opcode(OpCode::OpPop);                      // drop the condition
            emit_opcode(OpCode::OpPop);                      // drop the undefined
            const std::string* hint = element.target->kind == Pattern::Kind::Identifier
                ? &element.target->name : nullptr;
            compile_expr(element.default_value.get(), hint); // [default]
            size_t joined = emit_jump(OpCode::OpJump);
            patch_jump(keep);                                // [pulled, condition]
            emit_opcode(OpCode::OpPop);                      // drop the condition [pulled]
            patch_jump(joined);                              // rejoin: one value either way
        } else {
            emit_opcode(OpCode::OpIteratorNext);
        }
        compile_pattern(*element.target, kind);
    }
    // The normal way out reports a broken `return` method, as the tree-walker
    // does after the last element. An abrupt completion never reaches here:
    // `VM::interpret` closes every open cursor quietly on the way out.
    emit_opcode(OpCode::OpIteratorClose);
}

void BytecodeCompiler::compile_object_binding(const Pattern& pattern, JsDeclKind kind) {
    js_check_stack();   // patterns nest: {a:{b:c}} = v
    // Keep the coerced source and picked keys on VM::m_object_patterns rather
    // than the operand stack so block `let`/`const` bindings line up 1:1 with
    // `m_locals`, even across defaults, computed keys, getters, and nesting.
    const bool has_rest = !pattern.elements.empty() && pattern.elements.back().rest;
    emit_opcode(has_rest ? OpCode::OpObjectPatternInitRest : OpCode::OpObjectPatternInit);
    for (const auto& element : pattern.elements) {
        if (element.rest) {
            emit_opcode(OpCode::OpObjectRest);
            if (!element.target) {
                emit_opcode(OpCode::OpPop);
                continue;
            }
            compile_pattern(*element.target, kind);
            continue;
        }
        if (element.computed_key) {
            compile_expr(element.computed_key.get());
        } else {
            emit_constant(JsValue::make_string(element.key));
        }
        emit_opcode(OpCode::OpObjectPropGet);                // [pulled]
        if (element.default_value) {
            emit_opcode(OpCode::OpIsUndefined);              // [pulled, is_undef]
            size_t keep = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);                      // drop the condition
            emit_opcode(OpCode::OpPop);                      // drop the undefined
            const std::string* hint =
                element.target && element.target->kind == Pattern::Kind::Identifier
                    ? &element.target->name : nullptr;
            compile_expr(element.default_value.get(), hint); // [default]
            size_t joined = emit_jump(OpCode::OpJump);
            patch_jump(keep);                                // [pulled, condition]
            emit_opcode(OpCode::OpPop);                      // drop the condition [pulled]
            patch_jump(joined);
        }
        if (!element.target) {
            emit_opcode(OpCode::OpPop);
            continue;
        }
        compile_pattern(*element.target, kind);
    }
    emit_opcode(OpCode::OpObjectPatternClose);
}

bool BytecodeCompiler::needs_pre_resolve_target(const Pattern& pattern) {
    if (pattern.kind == Pattern::Kind::Target) return true;
    return pattern.kind == Pattern::Kind::Identifier && !intervening_withs(pattern.name).empty();
}

int BytecodeCompiler::push_assign_target(const Pattern& pattern) {
    if (pattern.kind == Pattern::Kind::Identifier) {
        auto withs = intervening_withs(pattern.name);
        emit_with_chain_op(OpCode::OpResolveWithRef, pattern.name, withs);
        return 1;
    }
    if (pattern.kind != Pattern::Kind::Target || !pattern.target) {
        throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
    }
    if (const auto* mem = dynamic_cast<const MemberExpr*>(pattern.target.get())) {
        if (mem->optional) {
            throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
        }
        if (mem->private_name) {
            size_t disp_idx = m_function->chunk.add_constant(JsValue::make_string(mem->property));
            if (disp_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            compile_expr(mem->object.get());
            emit_opcode(OpCode::OpCheckPrivateBase);
            emit_byte(static_cast<uint8_t>(disp_idx));
            emit_resolve_load(mem->property);
            emit_opcode(OpCode::OpPackPrivateRef);
            return 1;
        }
        compile_expr(mem->object.get());
        return 1;
    }
    if (const auto* idx = dynamic_cast<const IndexExpr*>(pattern.target.get())) {
        if (idx->optional) {
            throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
        }
        compile_expr(idx->object.get());
        compile_expr(idx->index.get());
        return 2;
    }
    if (const auto* sm = dynamic_cast<const SuperMemberExpr*>(pattern.target.get())) {
        emit_super_ref(sm);
        emit_opcode(OpCode::OpPackSuperRef);
        return 1;
    }
    throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
}

void BytecodeCompiler::store_assign_target(const Pattern& pattern) {
    if (pattern.kind == Pattern::Kind::Identifier) {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(pattern.name));
        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpSwap);
        emit_store_with_or_fallback(pattern.name, name_idx);
        emit_opcode(OpCode::OpPop);
        return;
    }
    if (const auto* mem = dynamic_cast<const MemberExpr*>(pattern.target.get())) {
        size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(mem->property));
        if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        if (mem->private_name) {
            emit_opcode(OpCode::OpStorePackedPrivate);
            emit_byte(static_cast<uint8_t>(prop_idx));
            return;
        }
        emit_opcode(OpCode::OpSwap);
        emit_opcode(OpCode::OpSetProperty);
        emit_byte(static_cast<uint8_t>(prop_idx));
        emit_opcode(OpCode::OpPop);
        return;
    }
    if (dynamic_cast<const IndexExpr*>(pattern.target.get())) {
        emit_opcode(OpCode::OpRotate3);
        emit_opcode(OpCode::OpRotate3);
        emit_opcode(OpCode::OpSetIndex);
        emit_opcode(OpCode::OpPop);
        return;
    }
    if (dynamic_cast<const SuperMemberExpr*>(pattern.target.get())) {
        emit_opcode(OpCode::OpStorePackedSuper);
        emit_byte(m_is_strict ? 1 : 0);
        return;
    }
    throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
}

void BytecodeCompiler::compile_assign_pattern(const Pattern& pattern) {
    js_check_stack();
    switch (pattern.kind) {
        case Pattern::Kind::Identifier:
            emit_assign_identifier(pattern.name);
            emit_opcode(OpCode::OpPop);
            return;
        case Pattern::Kind::Target: {
            if (!pattern.target) {
                throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
            }
            if (const auto* mem = dynamic_cast<const MemberExpr*>(pattern.target.get())) {
                if (mem->optional) {
                    throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
                }
                size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(mem->property));
                if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
                if (mem->private_name) {
                    compile_expr(mem->object.get());
                    emit_opcode(OpCode::OpCheckPrivateBase);
                    emit_byte(static_cast<uint8_t>(prop_idx));
                    emit_resolve_load(mem->property);
                    emit_opcode(OpCode::OpRotate3);
                    emit_opcode(OpCode::OpSetPrivate);
                    emit_byte(0);
                    emit_byte(static_cast<uint8_t>(prop_idx));
                    emit_opcode(OpCode::OpPop);
                    return;
                }
                compile_expr(mem->object.get());
                emit_opcode(OpCode::OpSetProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));
                emit_opcode(OpCode::OpPop);
                return;
            }
            if (const auto* idx = dynamic_cast<const IndexExpr*>(pattern.target.get())) {
                if (idx->optional) {
                    throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
                }
                compile_expr(idx->object.get());
                compile_expr(idx->index.get());
                emit_opcode(OpCode::OpSetIndex);
                emit_opcode(OpCode::OpPop);
                return;
            }
            if (const auto* sm = dynamic_cast<const SuperMemberExpr*>(pattern.target.get())) {
                emit_super_ref(sm);
                emit_opcode(OpCode::OpPackSuperRef);
                emit_opcode(OpCode::OpSwap);
                emit_opcode(OpCode::OpStorePackedSuper);
                emit_byte(m_is_strict ? 1 : 0);
                return;
            }
            throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
        }
        case Pattern::Kind::Array:
            compile_array_assign(pattern);
            return;
        case Pattern::Kind::Object:
            compile_object_assign(pattern);
            return;
    }
    throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
}

void BytecodeCompiler::compile_array_assign(const Pattern& pattern) {
    js_check_stack();
    emit_opcode(OpCode::OpIteratorInit);
    for (const auto& element : pattern.elements) {
        if (element.rest) {
            const bool is_target = element.target && needs_pre_resolve_target(*element.target);
            if (is_target) push_assign_target(*element.target);
            emit_opcode(OpCode::OpIteratorDrain);
            if (!element.target) {
                emit_opcode(OpCode::OpPop);
                continue;
            }
            if (is_target) store_assign_target(*element.target);
            else compile_assign_pattern(*element.target);
            continue;
        }
        if (!element.target) {
            emit_opcode(OpCode::OpIteratorSkip);
            continue;
        }
        const bool is_target = needs_pre_resolve_target(*element.target);
        if (is_target) push_assign_target(*element.target);
        emit_opcode(OpCode::OpIteratorNext);
        if (element.default_value) {
            emit_opcode(OpCode::OpIsUndefined);
            size_t keep = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpPop);
            const std::string* hint = element.target->kind == Pattern::Kind::Identifier
                ? &element.target->name : nullptr;
            compile_expr(element.default_value.get(), hint);
            size_t joined = emit_jump(OpCode::OpJump);
            patch_jump(keep);
            emit_opcode(OpCode::OpPop);
            patch_jump(joined);
        }
        if (is_target) store_assign_target(*element.target);
        else compile_assign_pattern(*element.target);
    }
    emit_opcode(OpCode::OpIteratorClose);
}

void BytecodeCompiler::compile_object_assign(const Pattern& pattern) {
    js_check_stack();
    const bool has_rest = !pattern.elements.empty() && pattern.elements.back().rest;
    emit_opcode(has_rest ? OpCode::OpObjectPatternInitRest : OpCode::OpObjectPatternInit);
    for (const auto& element : pattern.elements) {
        if (element.rest) {
            const bool is_target = element.target && needs_pre_resolve_target(*element.target);
            if (is_target) push_assign_target(*element.target);
            emit_opcode(OpCode::OpObjectRest);
            if (!element.target) {
                emit_opcode(OpCode::OpPop);
                continue;
            }
            if (is_target) store_assign_target(*element.target);
            else compile_assign_pattern(*element.target);
            continue;
        }
        if (element.computed_key) {
            compile_expr(element.computed_key.get());
            emit_opcode(OpCode::OpToPropertyKey);
        } else {
            emit_constant(JsValue::make_string(element.key));
        }
        const bool is_target = element.target && needs_pre_resolve_target(*element.target);
        if (is_target) {
            const int ref_slots = push_assign_target(*element.target);
            emit_opcode(ref_slots == 2 ? OpCode::OpRotate3 : OpCode::OpSwap);
        }
        emit_opcode(OpCode::OpObjectPropGet);
        if (element.default_value) {
            emit_opcode(OpCode::OpIsUndefined);
            size_t keep = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpPop);
            const std::string* hint =
                element.target && element.target->kind == Pattern::Kind::Identifier
                    ? &element.target->name : nullptr;
            compile_expr(element.default_value.get(), hint);
            size_t joined = emit_jump(OpCode::OpJump);
            patch_jump(keep);
            emit_opcode(OpCode::OpPop);
            patch_jump(joined);
        }
        if (!element.target) {
            emit_opcode(OpCode::OpPop);
            continue;
        }
        if (is_target) store_assign_target(*element.target);
        else compile_assign_pattern(*element.target);
    }
    emit_opcode(OpCode::OpObjectPatternClose);
}

OpCode BytecodeCompiler::compound_opcode(JsTokenType op) {
    switch (op) {
        case JsTokenType::PlusEqual:               return OpCode::OpAdd;
        case JsTokenType::MinusEqual:              return OpCode::OpSubtract;
        case JsTokenType::StarEqual:               return OpCode::OpMultiply;
        case JsTokenType::SlashEqual:              return OpCode::OpDivide;
        case JsTokenType::PercentEqual:            return OpCode::OpModulo;
        case JsTokenType::PowerEqual:              return OpCode::OpPower;
        case JsTokenType::AmpEqual:                return OpCode::OpBitAnd;
        case JsTokenType::PipeEqual:               return OpCode::OpBitOr;
        case JsTokenType::CaretEqual:              return OpCode::OpBitXor;
        case JsTokenType::ShiftLeftEqual:          return OpCode::OpShiftLeft;
        case JsTokenType::ShiftRightEqual:         return OpCode::OpShiftRight;
        case JsTokenType::ShiftRightUnsignedEqual: return OpCode::OpShiftRightUnsigned;
        default:                                   return OpCode::OpAdd;
    }
}

size_t BytecodeCompiler::emit_byte(uint8_t byte) {
    return m_function->chunk.write(byte);
}

size_t BytecodeCompiler::emit_opcode(OpCode op) {
    return m_function->chunk.write_opcode(op);
}

size_t BytecodeCompiler::emit_constant(JsValue value) {
    size_t idx = m_function->chunk.add_constant(std::move(value));
    if (idx > 255) {
        throw std::runtime_error("Too many constants in one chunk (>255)");
    }
    emit_opcode(OpCode::OpConstant);
    emit_byte(static_cast<uint8_t>(idx));
    return idx;
}

size_t BytecodeCompiler::emit_jump(OpCode op) {
    emit_opcode(op);
    emit_byte(0xFF);
    emit_byte(0xFF);
    return m_function->chunk.code.size() - 2;
}

void BytecodeCompiler::patch_jump(size_t offset) {
    // Jump distance is from end of jump instruction to current code size
    size_t jump = m_function->chunk.code.size() - (offset + 2);
    if (jump > 65535) {
        throw std::runtime_error("Too much code to jump over (>65535 bytes)");
    }
    m_function->chunk.code[offset] = static_cast<uint8_t>((jump >> 8) & 0xFF);
    m_function->chunk.code[offset + 1] = static_cast<uint8_t>(jump & 0xFF);
}

/// Fills in a jump that has already been emitted and goes *backwards* to
/// `target`. `patch_jump` is the forward case and cannot do this: its operand
/// is measured from the end of the jump to the code after it, and a backward
/// jump's operand is measured from the end of the jump back to the target (see
/// `VM::run`'s OpLoop, which subtracts it).
void BytecodeCompiler::patch_back_jump(size_t at, size_t target) {
    // `at` is the offset of the OpLoop opcode; its two operand bytes follow.
    const size_t end = at + 3;
    if (target > end) {
        throw std::runtime_error("A backward jump cannot point forwards");
    }
    const size_t distance = end - target;
    if (distance > 65535) {
        throw std::runtime_error("Too much code to jump back over (>65535 bytes)");
    }
    m_function->chunk.code[at + 1] = static_cast<uint8_t>((distance >> 8) & 0xFF);
    m_function->chunk.code[at + 2] = static_cast<uint8_t>(distance & 0xFF);
}

/// Fills in an already-emitted *forward* jump so that it lands exactly on
/// `target`, which may be earlier than the code written since.
///
/// `patch_jump` cannot do this: it targets wherever the code cursor is when it
/// is called, which is right for jumping *over* a branch and wrong for jumping
/// *into* code already written. A `continue` in a `for` needs the second: it
/// jumps forward to the update, which is emitted before the patch but is not
/// the current position. Using `patch_jump` there made `continue` skip the
/// update and land on the loop's back edge -- `for (var i = 0; i < 3; i++)
/// { continue; }` never terminated, and nothing reported it.
void BytecodeCompiler::patch_forward_jump(size_t at, size_t target) {
    // `at` comes from `emit_jump`, which answers the offset of the jump's two
    // *operand* bytes -- not of its opcode. The distance is measured from the
    // end of the operand, so `at + 2` rather than `at + 3`; `patch_jump` uses
    // the same convention and `patch_back_jump` does not, because its `at` is
    // taken before the opcode is written.
    const size_t end = at + 2;
    if (target < end) {
        throw std::runtime_error("A forward jump cannot point backwards");
    }
    const size_t distance = target - end;
    if (distance > 65535) {
        throw std::runtime_error("Too much code to jump over (>65535 bytes)");
    }
    // The operand bytes *are* `at` and `at + 1`, because `at` is where they
    // start. Writing at `at + 1`/`at + 2` (as `patch_back_jump` does, whose
    // `at` is the opcode) put the high byte in the following instruction and
    // wrapped the distance to 65297 -- a jump into nowhere.
    m_function->chunk.code[at]     = static_cast<uint8_t>((distance >> 8) & 0xFF);
    m_function->chunk.code[at + 1] = static_cast<uint8_t>(distance & 0xFF);
}

void BytecodeCompiler::emit_loop(size_t loop_start) {
    emit_opcode(OpCode::OpLoop);
    size_t jump = m_function->chunk.code.size() - loop_start + 2;
    if (jump > 65535) {
        throw std::runtime_error("Loop body too large (>65535 bytes)");
    }
    emit_byte(static_cast<uint8_t>((jump >> 8) & 0xFF));
    emit_byte(static_cast<uint8_t>(jump & 0xFF));
}

void BytecodeCompiler::begin_scope() {
    m_scope_depth++;
}

void BytecodeCompiler::end_scope() {
    m_scope_depth--;
    size_t pop_to = m_locals.size();
    bool any_captured = false;
    while (pop_to > 0 && m_locals[pop_to - 1].depth > m_scope_depth) {
        if (m_locals[pop_to - 1].is_captured) any_captured = true;
        --pop_to;
    }
    if (any_captured) {
        emit_opcode(OpCode::OpCloseUpvalues);
        emit_byte(static_cast<uint8_t>(pop_to));
    }
    while (!m_locals.empty() && m_locals.back().depth > m_scope_depth) {
        emit_opcode(OpCode::OpPop);
        m_locals.pop_back();
    }
}

bool BytecodeCompiler::has_captured_local_from(size_t from_slot) const {
    for (size_t i = from_slot; i < m_locals.size(); ++i) {
        if (m_locals[i].is_captured) return true;
    }
    return false;
}

void BytecodeCompiler::emit_close_upvalues_from(size_t from_slot) {
    if (has_captured_local_from(from_slot)) {
        emit_opcode(OpCode::OpCloseUpvalues);
        emit_byte(static_cast<uint8_t>(from_slot));
    }
}

void BytecodeCompiler::add_local(const std::string& name) {
    add_local_at(name, m_scope_depth);
}

/// Records a local as belonging to `depth` rather than to the scope being
/// compiled. A `var` nested in a block is a local of the enclosing function,
/// so it is recorded at that function's depth and survives the block.
void BytecodeCompiler::add_local_at(const std::string& name, int depth) {
    if (m_locals.size() >= 256) {
        throw std::runtime_error("Too many local variables in scope (>256)");
    }
    m_locals.push_back({name, depth, false, false, false, m_with_depth});
}

void BytecodeCompiler::add_predeclared_local(const std::string& name, bool is_const) {
    if (m_locals.size() >= 256) {
        throw std::runtime_error("Too many local variables in scope (>256)");
    }
    m_locals.push_back({name, m_scope_depth, true, is_const, false, m_with_depth});
}

void BytecodeCompiler::instantiate_scope_lexicals(
    const std::vector<LexicalDecl>& lexicals,
    const std::vector<const FunctionDeclStmt*>& functions,
    size_t search_start) {
    for (const auto& decl : lexicals) {
        bool already = false;
        for (size_t i = search_start; i < m_locals.size(); ++i) {
            if (m_locals[i].depth == m_scope_depth && m_locals[i].name == decl.name) {
                already = true;
                break;
            }
        }
        if (already) continue;
        const size_t slot = m_locals.size();
        emit_opcode(OpCode::OpUndefined);
        add_predeclared_local(decl.name, decl.is_const);
        emit_opcode(OpCode::OpMarkTDZ);
        emit_byte(static_cast<uint8_t>(slot));
    }
    // Pre-allocate slots for all hoisted functions before compiling any body
    // so self-referencing and mutually recursive sibling functions capture
    // their real local slots directly.
    std::vector<int> fn_slots;
    fn_slots.reserve(functions.size());
    for (const FunctionDeclStmt* fn_decl : functions) {
        if (!fn_decl || !fn_decl->fn) {
            fn_slots.push_back(-1);
            continue;
        }
        int existing = -1;
        for (size_t i = m_locals.size(); i-- > search_start;) {
            if (m_locals[i].depth == m_scope_depth && m_locals[i].name == fn_decl->fn->name) {
                existing = static_cast<int>(i);
                break;
            }
        }
        if (existing == -1) {
            existing = static_cast<int>(m_locals.size());
            emit_opcode(OpCode::OpUndefined);
            add_local(fn_decl->fn->name);
        }
        fn_slots.push_back(existing);
    }
    for (size_t fi = 0; fi < functions.size(); ++fi) {
        const FunctionDeclStmt* fn_decl = functions[fi];
        if (!fn_decl || !fn_decl->fn) continue;
        emit_function_value(*fn_decl->fn);
        const int existing = fn_slots[fi];
        m_locals[existing].is_const = false;
        emit_opcode(OpCode::OpSetLocal);
        emit_byte(static_cast<uint8_t>(existing));
        emit_opcode(OpCode::OpPop);
        if (m_locals[existing].is_predeclared) {
            emit_opcode(OpCode::OpInitLocal);
            emit_byte(static_cast<uint8_t>(existing));
        }
        m_hoisted_functions.push_back(fn_decl);
    }
}

void BytecodeCompiler::emit_local_get(int slot, const std::string& name) {
    if (m_locals[slot].is_predeclared) {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpGetLocalChecked);
        emit_byte(static_cast<uint8_t>(slot));
        emit_byte(static_cast<uint8_t>(name_idx));
    } else {
        emit_opcode(OpCode::OpGetLocal);
        emit_byte(static_cast<uint8_t>(slot));
    }
}

void BytecodeCompiler::emit_local_set(int slot, const std::string& name) {
    if (m_locals[slot].is_predeclared || m_locals[slot].is_const) {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpSetLocalChecked);
        emit_byte(static_cast<uint8_t>(slot));
        emit_byte(static_cast<uint8_t>(name_idx));
    } else {
        emit_opcode(OpCode::OpSetLocal);
        emit_byte(static_cast<uint8_t>(slot));
    }
}

int BytecodeCompiler::add_upvalue(const std::string& name, uint8_t index, bool is_local,
                                  bool is_predeclared, bool is_const, bool is_self,
                                  int with_depth) {
    for (size_t i = 0; i < m_upvalues.size(); ++i) {
        if (m_upvalues[i].index == index && m_upvalues[i].is_local == is_local &&
            m_upvalues[i].is_self == is_self) {
            return static_cast<int>(i);
        }
    }
    if (m_upvalues.size() >= 256) {
        throw std::runtime_error("Too many captured variables in closure (>256)");
    }
    m_upvalues.push_back({name, index, is_local, is_predeclared, is_const, is_self, with_depth});
    return static_cast<int>(m_upvalues.size() - 1);
}

int BytecodeCompiler::resolve_upvalue(const std::string& name) {
    if (!m_parent || name.empty()) return -1;
    const int local = m_parent->resolve_local(name);
    if (local != -1) {
        m_parent->m_locals[local].is_captured = true;
        return add_upvalue(name, static_cast<uint8_t>(local), true,
                           m_parent->m_locals[local].is_predeclared,
                           m_parent->m_locals[local].is_const, false,
                           m_parent->m_locals[local].with_depth);
    }
    if (m_parent->is_self_name(name)) {
        return add_upvalue(name, 0, true, false, false, true, m_parent->m_outer_with_depth);
    }
    const int upval = m_parent->resolve_upvalue(name);
    if (upval != -1) {
        const auto& parent_uv = m_parent->m_upvalues[upval];
        return add_upvalue(name, static_cast<uint8_t>(upval), false,
                           parent_uv.is_predeclared, parent_uv.is_const, parent_uv.is_self,
                           parent_uv.with_depth);
    }
    return -1;
}

void BytecodeCompiler::emit_upvalue_get(int upval, const std::string& name) {
    if (m_upvalues[upval].is_predeclared) {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpGetUpvalueChecked);
        emit_byte(static_cast<uint8_t>(upval));
        emit_byte(static_cast<uint8_t>(name_idx));
    } else {
        emit_opcode(OpCode::OpGetUpvalue);
        emit_byte(static_cast<uint8_t>(upval));
    }
}

void BytecodeCompiler::emit_upvalue_set(int upval, const std::string& name) {
    if (m_upvalues[upval].is_self) {
        emit_self_write_noop_or_throw(name);
        return;
    }
    if (m_upvalues[upval].is_predeclared || m_upvalues[upval].is_const) {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpSetUpvalueChecked);
        emit_byte(static_cast<uint8_t>(upval));
        emit_byte(static_cast<uint8_t>(name_idx));
    } else {
        emit_opcode(OpCode::OpSetUpvalue);
        emit_byte(static_cast<uint8_t>(upval));
    }
}

bool BytecodeCompiler::is_self_name(const std::string& name) const {
    return !m_self_expr_name.empty() && m_self_expr_name == name;
}

void BytecodeCompiler::emit_self_write_noop_or_throw(const std::string& name) {
    if (m_is_strict) {
        size_t msg_idx = m_function->chunk.add_constant(
            JsValue::make_string("Cannot assign to read only property '" + name + "' of object '#<Object>'"));
        if (msg_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpThrowTypeError);
        emit_byte(static_cast<uint8_t>(msg_idx));
    }
    // Sloppy-mode writes to a named function expression's immutable name are ignored
    // while leaving the RHS value on the stack.
}

void BytecodeCompiler::inherit_withs(BytecodeCompiler* parent) {
    m_outer_with_depth = parent ? parent->m_with_depth : 0;
    m_with_depth = m_outer_with_depth;
    if (!parent || parent->m_with_scopes.empty()) return;
    for (const auto& pw : parent->m_with_scopes) {
        if (pw.is_local) parent->m_locals[pw.index].is_captured = true;
        const int uv = add_upvalue("", pw.index, pw.is_local, false, false, false, pw.depth);
        m_with_scopes.push_back({pw.depth, false, static_cast<uint8_t>(uv), 0});
    }
}

int BytecodeCompiler::binding_with_depth(const std::string& name) {
    const int slot = resolve_local(name);
    if (slot != -1) return m_locals[slot].with_depth;
    if (is_self_name(name)) return m_outer_with_depth;
    const int upval = resolve_upvalue(name);
    if (upval != -1) return m_upvalues[upval].with_depth;
    return 0;
}

std::vector<WithScope> BytecodeCompiler::intervening_withs(const std::string& name) {
    std::vector<WithScope> result;
    if (m_with_scopes.empty() || name == "this" ||
        (!name.empty() && (name[0] == '%' || name[0] == '#'))) {
        return result;
    }
    const int min_depth = binding_with_depth(name);
    for (auto it = m_with_scopes.rbegin(); it != m_with_scopes.rend(); ++it) {
        if (it->depth > min_depth) {
            result.push_back(*it);
        }
    }
    if (result.size() > 255) {
        throw std::runtime_error("Too many nested 'with' scopes (>255)");
    }
    return result;
}

size_t BytecodeCompiler::emit_with_chain_op(OpCode op, const std::string& name,
                                             const std::vector<WithScope>& withs) {
    size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
    if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
    emit_opcode(op);
    emit_byte(static_cast<uint8_t>(name_idx));
    emit_byte(static_cast<uint8_t>(withs.size()));
    for (const auto& w : withs) {
        emit_byte(w.is_local ? 1 : 0);
        emit_byte(w.index);
    }
    return name_idx;
}

void BytecodeCompiler::emit_static_id_read(const std::string& name, bool quiet_unresolvable) {
    int local_slot = resolve_local(name);
    if (local_slot != -1) {
        emit_local_get(local_slot, name);
    } else if (is_self_name(name)) {
        emit_opcode(OpCode::OpGetLocal);
        emit_byte(0);
    } else if (int upval = resolve_upvalue(name); upval != -1) {
        emit_upvalue_get(upval, name);
    } else {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(quiet_unresolvable ? OpCode::OpGetGlobal : OpCode::OpGetGlobalChecked);
        emit_byte(static_cast<uint8_t>(name_idx));
    }
}

void BytecodeCompiler::emit_static_id_set(const std::string& name) {
    const int slot = resolve_local(name);
    if (slot != -1) {
        emit_local_set(slot, name);
    } else if (is_self_name(name)) {
        emit_self_write_noop_or_throw(name);
    } else if (int upval = resolve_upvalue(name); upval != -1) {
        emit_upvalue_set(upval, name);
    } else {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpSetGlobal);
        emit_byte(static_cast<uint8_t>(name_idx));
    }
}

void BytecodeCompiler::emit_identifier_read(const std::string& name, bool quiet_unresolvable) {
    auto withs = intervening_withs(name);
    if (withs.empty()) {
        emit_static_id_read(name, quiet_unresolvable);
        return;
    }
    emit_with_chain_op(OpCode::OpResolveWithRead, name, withs); // [val, true] or [false]
    const size_t fallback = emit_jump(OpCode::OpJumpIfFalse);
    emit_opcode(OpCode::OpPop); // pop true -> [val]
    const size_t done = emit_jump(OpCode::OpJump);
    patch_jump(fallback);
    emit_opcode(OpCode::OpPop); // pop false
    emit_static_id_read(name, quiet_unresolvable);
    patch_jump(done);
}

void BytecodeCompiler::emit_store_with_or_fallback(const std::string& name, size_t name_idx) {
    emit_opcode(OpCode::OpIsUndefined);         // [val, with_ref, is_undef]
    const size_t store_with = emit_jump(OpCode::OpJumpIfFalse);
    emit_opcode(OpCode::OpPop);                 // [val, with_ref(undef)]
    emit_opcode(OpCode::OpPop);                 // [val]
    emit_static_id_set(name);                   // [val]
    const size_t done = emit_jump(OpCode::OpJump);
    patch_jump(store_with);
    emit_opcode(OpCode::OpPop);                 // [val, with_ref]
    emit_opcode(OpCode::OpSetPropertyWith);
    emit_byte(static_cast<uint8_t>(name_idx));  // [val]
    patch_jump(done);
}

void BytecodeCompiler::emit_read_with_or_fallback(const std::string& name, size_t name_idx) {
    emit_opcode(OpCode::OpDup);                 // [with_ref, with_ref]
    emit_opcode(OpCode::OpIsUndefined);         // [with_ref, with_ref, is_undef]
    const size_t read_with = emit_jump(OpCode::OpJumpIfFalse);
    emit_opcode(OpCode::OpPop);                 // [with_ref, with_ref(undef)]
    emit_opcode(OpCode::OpPop);                 // [with_ref]
    emit_static_id_read(name, false);           // [with_ref, current]
    const size_t done = emit_jump(OpCode::OpJump);
    patch_jump(read_with);
    emit_opcode(OpCode::OpPop);                 // [with_ref, with_ref]
    emit_opcode(OpCode::OpGetProperty);
    emit_byte(static_cast<uint8_t>(name_idx));  // [with_ref, current]
    patch_jump(done);
}

void BytecodeCompiler::emit_assign_identifier(const std::string& name) {
    auto withs = intervening_withs(name);
    if (withs.empty()) {
        emit_static_id_set(name);
        return;
    }
    const size_t name_idx = emit_with_chain_op(OpCode::OpResolveWithRef, name, withs);
    emit_store_with_or_fallback(name, name_idx);
}

void BytecodeCompiler::emit_resolve_load(const std::string& name) {
    int local_slot = resolve_local(name);
    if (local_slot != -1) {
        emit_local_get(local_slot, name);
        return;
    }
    if (int upval = resolve_upvalue(name); upval != -1) {
        emit_upvalue_get(upval, name);
        return;
    }
    if (name == "this") {
        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string("this"));
        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpGetGlobalChecked);
        emit_byte(static_cast<uint8_t>(name_idx));
        return;
    }
    throw std::runtime_error("Unresolved internal binding '" + name + "' in bytecode compiler");
}

void BytecodeCompiler::emit_resolve_ref(const std::string& name, uint8_t& out_is_local,
                                        uint8_t& out_idx) {
    int local_slot = resolve_local(name);
    if (local_slot != -1) {
        out_is_local = 1;
        out_idx = static_cast<uint8_t>(local_slot);
        return;
    }
    int upval = resolve_upvalue(name);
    if (upval != -1) {
        out_is_local = 0;
        out_idx = static_cast<uint8_t>(upval);
        return;
    }
    throw std::runtime_error("Unresolved super binding '" + name + "' in bytecode compiler");
}

void BytecodeCompiler::emit_super_ref(const SuperMemberExpr* sm) {
    emit_resolve_load("this");
    if (sm->computed) {
        compile_expr(sm->computed.get());
    } else {
        emit_constant(JsValue::make_string(sm->property));
    }
    emit_resolve_load("%home");
    emit_opcode(OpCode::OpSuperBase);
    emit_opcode(OpCode::OpSwap); // [receiver, base, raw_key]
}

std::shared_ptr<BytecodeFunction> BytecodeCompiler::compile_field_initializer(
    const Expr* init_expr, const std::string* static_name_hint, bool has_stack_hint) {
    auto fn = std::make_shared<BytecodeFunction>("__field_init__", has_stack_hint ? 1 : 0);
    fn->is_strict = true;
    fn->is_method = true;
    fn->is_constructor = false;
    fn->uses_super = true;

    BytecodeCompiler sub(fn);
    sub.m_is_function = true;
    sub.m_is_strict = true;
    sub.m_parent = this;
    sub.inherit_withs(this);
    if (has_stack_hint) sub.add_local("%field_hint");
    sub.add_local("this");
    sub.add_local("%new.target");
    sub.emit_opcode(OpCode::OpGetHomeObject);
    sub.add_local("%home");

    if (has_stack_hint) {
        if (auto cls_expr = dynamic_cast<const ClassExpr*>(init_expr)) {
            sub.emit_opcode(OpCode::OpGetLocal);
            sub.emit_byte(1);
            sub.compile_class(*cls_expr->cls, nullptr, true, false);
        } else {
            sub.compile_expr(init_expr, nullptr);
            if (auto fn_expr = dynamic_cast<const FunctionExpr*>(init_expr);
                fn_expr && fn_expr->fn && fn_expr->fn->name.empty()) {
                sub.emit_opcode(OpCode::OpGetLocal);
                sub.emit_byte(1);
                sub.emit_opcode(OpCode::OpSetFunctionName);
            }
        }
    } else {
        sub.compile_expr(init_expr, static_name_hint);
    }
    sub.emit_opcode(OpCode::OpReturn);

    if (sub.m_upvalues.size() > 255) {
        throw std::runtime_error("Too many captured variables (>255) in class field initializer");
    }
    m_function->sub_functions.push_back(fn);

    JsValue fn_obj;
    fn_obj.type = JsType::Function;
    auto& fd = fn_obj.ensure_function_data();
    fd.realm = nullptr;
    if (has_stack_hint) fd.params = {"%field_hint"};
    fd.bytecode_fn = fn;
    fd.name = "__field_init__";
    fd.length = has_stack_hint ? 1 : 0;
    fd.is_constructor = false;
    fd.is_strict = true;

    size_t const_idx = m_function->chunk.add_constant(fn_obj);
    if (const_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
    emit_opcode(OpCode::OpClosure);
    emit_byte(static_cast<uint8_t>(const_idx));
    emit_byte(static_cast<uint8_t>(sub.m_upvalues.size()));
    for (const auto& uv : sub.m_upvalues) {
        emit_byte(uv.is_local ? 1 : 0);
        emit_byte(uv.index);
    }
    return fn;
}

void BytecodeCompiler::compile_class(const ClassNode& cls, const std::string* name_hint,
                                     bool has_stack_hint, bool name_from_definition) {
    auto helper_fn = std::make_shared<BytecodeFunction>("__class__", has_stack_hint ? 1 : 0);
    helper_fn->is_arrow = true;
    helper_fn->is_strict = true;
    helper_fn->is_constructor = false;

    BytecodeCompiler helper(helper_fn);
    helper.m_is_function = true;
    helper.m_is_strict = true;
    helper.m_parent = this;
    helper.inherit_withs(this);
    if (has_stack_hint) helper.add_local("%class_hint");

    size_t cname_slot = static_cast<size_t>(-1);
    if (!cls.name.empty()) {
        cname_slot = helper.m_locals.size();
        helper.emit_opcode(OpCode::OpUndefined);
        helper.add_predeclared_local(cls.name, true);
        helper.emit_opcode(OpCode::OpMarkTDZ);
        helper.emit_byte(static_cast<uint8_t>(cname_slot));
    }

    std::unordered_set<std::string> seen_priv;
    for (const auto& member : cls.members) {
        if (!member.is_private || !seen_priv.insert(member.key).second) continue;
        size_t p_idx = helper_fn->chunk.add_constant(JsValue::make_string(member.key));
        if (p_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        helper.emit_opcode(OpCode::OpNewPrivateName);
        helper.emit_byte(static_cast<uint8_t>(p_idx));
        helper.add_local(member.key);
        helper.m_locals.back().is_const = true;
    }

    if (cls.super_class) {
        helper.compile_expr(cls.super_class.get());
    } else {
        helper.emit_opcode(OpCode::OpUndefined);
    }
    if (!cls.constructor) {
        throw std::runtime_error("Class constructor missing in AST");
    }
    const std::string* ctor_hint = cls.name.empty() ? nullptr : &cls.name;
    helper.emit_function_value(*cls.constructor, ctor_hint, false, &cls);
    helper.emit_opcode(OpCode::OpClassBuild);
    helper.emit_byte(cls.super_class ? 1 : 0);

    const size_t ctor_slot = helper.m_locals.size();
    helper.add_local("");
    const size_t proto_slot = helper.m_locals.size();
    helper.add_local("");

    std::vector<size_t> key_slots(cls.members.size(), static_cast<size_t>(-1));
    for (size_t i = 0; i < cls.members.size(); ++i) {
        const auto& member = cls.members[i];
        if (!member.computed_key || member.is_private) continue;
        helper.compile_expr(member.computed_key.get());
        helper.emit_opcode(OpCode::OpToPropertyKey);
        key_slots[i] = helper.m_locals.size();
        helper.add_local("");
    }

    if (cname_slot != static_cast<size_t>(-1)) {
        helper.emit_opcode(OpCode::OpGetLocal);
        helper.emit_byte(static_cast<uint8_t>(ctor_slot));
        helper.emit_opcode(OpCode::OpSetLocal);
        helper.emit_byte(static_cast<uint8_t>(cname_slot));
        helper.emit_opcode(OpCode::OpPop);
        helper.emit_opcode(OpCode::OpInitConstLocal);
        helper.emit_byte(static_cast<uint8_t>(cname_slot));
    }

    bool static_defines_name = false;
    bool has_computed_static_field = false;
    for (size_t i = 0; i < cls.members.size(); ++i) {
        const auto& member = cls.members[i];
        if (member.is_private || !member.is_static) continue;
        if (member.kind != ClassMember::Kind::Field &&
            member.kind != ClassMember::Kind::StaticBlock) {
            continue;
        }
        if (member.kind == ClassMember::Kind::Field) {
            if (member.computed_key) {
                has_computed_static_field = true;
                helper.emit_opcode(OpCode::OpGetLocal);
                helper.emit_byte(static_cast<uint8_t>(key_slots[i]));
                helper.emit_opcode(OpCode::OpClassCheckStaticProto);
            } else if (member.key == "name") {
                static_defines_name = true;
            }
        }
    }

    for (size_t i = 0; i < cls.members.size(); ++i) {
        const auto& member = cls.members[i];
        if (member.kind == ClassMember::Kind::Method ||
            member.kind == ClassMember::Kind::Getter ||
            member.kind == ClassMember::Kind::Setter) {
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(ctor_slot));
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(proto_slot));
            const bool has_key_slot = !member.is_private && member.computed_key != nullptr;
            if (has_key_slot) {
                helper.emit_opcode(OpCode::OpGetLocal);
                helper.emit_byte(static_cast<uint8_t>(key_slots[i]));
            } else if (member.is_private) {
                helper.emit_resolve_load(member.key);
            }
            if (!member.fn) throw std::runtime_error("Missing class method body");
            helper.emit_function_value(*member.fn, nullptr, false);
            uint8_t kind_bits = member.kind == ClassMember::Kind::Method ? 0
                              : member.kind == ClassMember::Kind::Getter ? 1
                                                                         : 2;
            uint8_t flags = static_cast<uint8_t>(
                kind_bits |
                (member.is_static ? 4 : 0) |
                (member.is_private ? 8 : 0) |
                (has_key_slot ? 16 : 0) |
                (member.fn->uses_super ? 32 : 0));
            size_t key_const = helper_fn->chunk.add_constant(JsValue::make_string(member.key));
            if (key_const > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            helper.emit_opcode(OpCode::OpClassDefineMethod);
            helper.emit_byte(flags);
            helper.emit_byte(static_cast<uint8_t>(key_const));
            continue;
        }
        if (member.kind == ClassMember::Kind::Field && !member.is_static) {
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(ctor_slot));
            const bool has_key_slot = !member.is_private && member.computed_key != nullptr;
            if (has_key_slot) {
                helper.emit_opcode(OpCode::OpGetLocal);
                helper.emit_byte(static_cast<uint8_t>(key_slots[i]));
            } else if (member.is_private) {
                helper.emit_resolve_load(member.key);
            }
            bool init_takes_hint = false;
            if (member.value) {
                if (has_key_slot) {
                    if (auto fn_expr = dynamic_cast<const FunctionExpr*>(member.value.get());
                        fn_expr && fn_expr->fn && fn_expr->fn->name.empty()) {
                        init_takes_hint = true;
                    } else if (auto ce = dynamic_cast<const ClassExpr*>(member.value.get());
                               ce && ce->cls && ce->cls->name.empty()) {
                        init_takes_hint = true;
                    }
                    helper.compile_field_initializer(member.value.get(), nullptr, init_takes_hint);
                } else {
                    helper.compile_field_initializer(member.value.get(), &member.key, false);
                }
            }
            uint8_t flags = static_cast<uint8_t>(
                (member.is_private ? 1 : 0) |
                (has_key_slot ? 2 : 0) |
                (member.value ? 4 : 0) |
                (init_takes_hint ? 8 : 0));
            size_t key_const = helper_fn->chunk.add_constant(JsValue::make_string(member.key));
            if (key_const > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            helper.emit_opcode(OpCode::OpClassAddInstanceField);
            helper.emit_byte(flags);
            helper.emit_byte(static_cast<uint8_t>(key_const));
        }
    }

    if (has_computed_static_field && !static_defines_name) {
        // Record whether any computed static field evaluated to "name" before SetFunctionName.
        for (size_t i = 0; i < cls.members.size(); ++i) {
            const auto& member = cls.members[i];
            if (member.is_private || !member.is_static ||
                member.kind != ClassMember::Kind::Field || !member.computed_key) {
                continue;
            }
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(ctor_slot));
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(key_slots[i]));
            helper.emit_opcode(OpCode::OpClassSetName);
            helper.emit_byte(16); // bit 4: check computed static field == "name"
            helper.emit_byte(0);
        }
    }

    {
        helper.emit_opcode(OpCode::OpGetLocal);
        helper.emit_byte(static_cast<uint8_t>(ctor_slot));
        if (has_stack_hint) {
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(1);
        }
        const std::string& static_name_str =
            !cls.name.empty() ? cls.name : (name_hint ? *name_hint : std::string());
        size_t name_const = helper_fn->chunk.add_constant(JsValue::make_string(static_name_str));
        if (name_const > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        uint8_t flags = static_cast<uint8_t>(
            (has_stack_hint ? 1 : 0) |
            (name_from_definition ? 2 : 0) |
            (static_defines_name ? 4 : 0) |
            (!cls.name.empty() ? 8 : 0));
        helper.emit_opcode(OpCode::OpClassSetName);
        helper.emit_byte(flags);
        helper.emit_byte(static_cast<uint8_t>(name_const));
    }

    for (size_t i = 0; i < cls.members.size(); ++i) {
        const auto& member = cls.members[i];
        if (!member.is_static) continue;
        if (member.kind == ClassMember::Kind::StaticBlock) {
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(ctor_slot));
            if (!member.fn) throw std::runtime_error("Missing class static block");
            helper.emit_function_value(*member.fn, nullptr, false);
            helper.emit_opcode(OpCode::OpClassRunStaticBlock);
            continue;
        }
        if (member.kind == ClassMember::Kind::Field) {
            helper.emit_opcode(OpCode::OpGetLocal);
            helper.emit_byte(static_cast<uint8_t>(ctor_slot));
            const bool has_key_slot = !member.is_private && member.computed_key != nullptr;
            if (has_key_slot) {
                helper.emit_opcode(OpCode::OpGetLocal);
                helper.emit_byte(static_cast<uint8_t>(key_slots[i]));
            } else if (member.is_private) {
                helper.emit_resolve_load(member.key);
            }
            bool init_takes_hint = false;
            if (member.value) {
                if (has_key_slot) {
                    if (auto fn_expr = dynamic_cast<const FunctionExpr*>(member.value.get());
                        fn_expr && fn_expr->fn && fn_expr->fn->name.empty()) {
                        init_takes_hint = true;
                    } else if (auto ce = dynamic_cast<const ClassExpr*>(member.value.get());
                               ce && ce->cls && ce->cls->name.empty()) {
                        init_takes_hint = true;
                    }
                    helper.compile_field_initializer(member.value.get(), nullptr, init_takes_hint);
                } else {
                    helper.compile_field_initializer(member.value.get(), &member.key, false);
                }
            }
            uint8_t flags = static_cast<uint8_t>(
                (member.is_private ? 1 : 0) |
                (has_key_slot ? 2 : 0) |
                (member.value ? 4 : 0) |
                (init_takes_hint ? 8 : 0));
            size_t key_const = helper_fn->chunk.add_constant(JsValue::make_string(member.key));
            if (key_const > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            helper.emit_opcode(OpCode::OpClassDefineStaticField);
            helper.emit_byte(flags);
            helper.emit_byte(static_cast<uint8_t>(key_const));
        }
    }

    helper.emit_opcode(OpCode::OpGetLocal);
    helper.emit_byte(static_cast<uint8_t>(ctor_slot));
    helper.emit_opcode(OpCode::OpReturn);

    if (helper.m_locals.size() > 255) {
        throw std::runtime_error("Too many locals (>255) in class definition");
    }
    if (helper.m_upvalues.size() > 255) {
        throw std::runtime_error("Too many captured variables (>255) in class closure");
    }
    m_function->sub_functions.push_back(helper_fn);

    JsValue fn_obj;
    fn_obj.type = JsType::Function;
    auto& fd = fn_obj.ensure_function_data();
    fd.realm = nullptr;
    if (has_stack_hint) fd.params = {"%class_hint"};
    fd.bytecode_fn = helper_fn;
    fd.name = "__class__";
    fd.length = has_stack_hint ? 1 : 0;
    fd.is_arrow = true;
    fd.is_constructor = false;
    fd.is_strict = true;

    size_t const_idx = m_function->chunk.add_constant(fn_obj);
    if (const_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
    emit_opcode(OpCode::OpClosure);
    emit_byte(static_cast<uint8_t>(const_idx));
    emit_byte(static_cast<uint8_t>(helper.m_upvalues.size()));
    for (const auto& uv : helper.m_upvalues) {
        emit_byte(uv.is_local ? 1 : 0);
        emit_byte(uv.index);
    }
    if (has_stack_hint) {
        emit_opcode(OpCode::OpSwap); // [hint, helper] -> [helper, hint]
        emit_opcode(OpCode::OpCall);
        emit_byte(1);
    } else {
        emit_opcode(OpCode::OpCall);
        emit_byte(0);
    }
}

void BytecodeCompiler::emit_function_value(const FunctionNode& node, const std::string* name_hint,
                                           bool is_function_expr, const ClassNode* class_owner) {
    require_simple_function(node);
    if (node.params.size() > 255) {
        throw std::runtime_error("Too many function parameters (>255) are not supported by the bytecode compiler");
    }
    const std::vector<std::string> params = node.simple_params
        ? node.simple_param_names() : std::vector<std::string>{};
    std::vector<std::string> param_names;
    for (const auto& param : node.params) {
        if (param.target) param.target->collect_names(param_names);
    }
    const bool needs_args = !node.simple_params || node.uses_arguments;
    auto sub_fn = std::make_shared<BytecodeFunction>(
        node.name.empty() ? "__anon__" : node.name,
        node.simple_params ? static_cast<int>(params.size()) : 0);
    sub_fn->length = node.length;
    sub_fn->is_arrow = node.is_arrow;
    sub_fn->is_strict = node.is_strict;
    sub_fn->is_constructor = !node.is_arrow && !node.is_method && !node.is_async && !node.is_generator;
    sub_fn->is_method = node.is_method;
    sub_fn->is_class_constructor = node.is_class_constructor;
    sub_fn->is_derived_constructor = node.is_derived_constructor;
    sub_fn->has_own_name = !node.name.empty();
    sub_fn->uses_super = node.uses_super;
    sub_fn->is_async = node.is_async;
    sub_fn->is_generator = node.is_generator;
    sub_fn->needs_args_array = needs_args;
    if (class_owner) {
        sub_fn->source = class_owner->source;
        sub_fn->source_start = class_owner->source_start;
        sub_fn->source_end = class_owner->source_end;
    } else {
        sub_fn->source = node.source;
        sub_fn->source_start = node.source_start;
        sub_fn->source_end = node.source_end;
    }

    BytecodeCompiler sub_compiler(sub_fn);
    sub_compiler.m_is_function = true;
    sub_compiler.m_is_strict = node.is_strict;
    sub_compiler.m_parent = this;
    sub_compiler.inherit_withs(this);
    if (is_function_expr && !node.name.empty()) {
        sub_compiler.m_self_expr_name = node.name;
    }

    for (const auto& p : params) {
        sub_compiler.add_local(p);
    }
    size_t this_slot = 0;
    size_t nt_slot = 0;
    if (!node.is_arrow) {
        this_slot = sub_compiler.m_locals.size();
        sub_compiler.add_local("this");
        nt_slot = sub_compiler.m_locals.size();
        sub_compiler.add_local("%new.target");
    }
    size_t args_slot = 0;
    if (needs_args) {
        args_slot = sub_compiler.m_locals.size();
        sub_compiler.add_local("");
    }
    if (!node.is_arrow && node.is_derived_constructor) {
        const size_t state_slot = sub_compiler.m_locals.size();
        sub_fn->derived_this_slot = static_cast<uint8_t>(this_slot);
        sub_fn->derived_state_slot = static_cast<uint8_t>(state_slot);
        sub_compiler.emit_opcode(OpCode::OpGetLocal);
        sub_compiler.emit_byte(static_cast<uint8_t>(this_slot));
        sub_compiler.emit_opcode(OpCode::OpGetLocal);
        sub_compiler.emit_byte(0);
        sub_compiler.emit_opcode(OpCode::OpGetLocal);
        sub_compiler.emit_byte(static_cast<uint8_t>(nt_slot));
        sub_compiler.emit_opcode(OpCode::OpInitSuperState);
        sub_compiler.add_local("%super_state");
        sub_compiler.emit_opcode(OpCode::OpMarkTDZ);
        sub_compiler.emit_byte(static_cast<uint8_t>(this_slot));
        sub_compiler.m_locals[this_slot].is_predeclared = true;
    }
    if (!node.is_arrow && (node.uses_super || node.is_class_constructor)) {
        sub_compiler.emit_opcode(OpCode::OpGetHomeObject);
        sub_compiler.add_local("%home");
    }
    const bool has_arguments_param =
        std::find(param_names.begin(), param_names.end(), "arguments") != param_names.end();
    if (node.uses_arguments && !node.is_arrow && !has_arguments_param) {
        const bool is_mapped = !node.is_strict && node.simple_params &&
                               !node.is_arrow && !node.is_method &&
                               !node.is_generator && !node.is_async;
        uint8_t flags = (!node.is_strict && node.simple_params) ? 1 : 0;
        std::vector<uint8_t> map_slots;
        if (is_mapped && !params.empty()) {
            flags |= 2;
            map_slots.assign(params.size(), 0);
            std::unordered_set<std::string> seen;
            for (size_t i = params.size(); i-- > 0;) {
                if (!seen.insert(params[i]).second) continue;
                const size_t param_slot = 1 + i;
                map_slots[i] = static_cast<uint8_t>(param_slot);
                sub_compiler.m_locals[param_slot].is_captured = true;
            }
        }
        sub_compiler.emit_opcode(OpCode::OpCreateArguments);
        sub_compiler.emit_byte(static_cast<uint8_t>(args_slot));
        sub_compiler.emit_byte(flags);
        sub_compiler.emit_byte(static_cast<uint8_t>(map_slots.size()));
        for (uint8_t ms : map_slots) sub_compiler.emit_byte(ms);
        sub_compiler.add_local("arguments");
    }

    if (!node.simple_params) {
        std::unordered_set<std::string> predeclared;
        for (const auto& name : param_names) {
            if (!predeclared.insert(name).second) continue;
            const size_t slot = sub_compiler.m_locals.size();
            sub_compiler.emit_opcode(OpCode::OpUndefined);
            sub_compiler.add_predeclared_local(name, false);
            sub_compiler.emit_opcode(OpCode::OpMarkTDZ);
            sub_compiler.emit_byte(static_cast<uint8_t>(slot));
        }
        for (size_t i = 0; i < node.params.size(); ++i) {
            const auto& param = node.params[i];
            if (param.rest) {
                sub_compiler.emit_opcode(OpCode::OpBuildRest);
                sub_compiler.emit_byte(static_cast<uint8_t>(args_slot));
                sub_compiler.emit_byte(static_cast<uint8_t>(i));
                if (param.target) sub_compiler.compile_pattern(*param.target, JsDeclKind::Let);
                else sub_compiler.emit_opcode(OpCode::OpPop);
                break;
            }
            sub_compiler.emit_opcode(OpCode::OpGetArg);
            sub_compiler.emit_byte(static_cast<uint8_t>(args_slot));
            sub_compiler.emit_byte(static_cast<uint8_t>(i));
            if (param.default_value) {
                sub_compiler.emit_opcode(OpCode::OpIsUndefined);
                size_t keep = sub_compiler.emit_jump(OpCode::OpJumpIfFalse);
                sub_compiler.emit_opcode(OpCode::OpPop);
                sub_compiler.emit_opcode(OpCode::OpPop);
                const std::string* param_hint =
                    (param.target && param.target->kind == Pattern::Kind::Identifier)
                        ? &param.target->name : nullptr;
                sub_compiler.compile_expr(param.default_value.get(), param_hint);
                size_t joined = sub_compiler.emit_jump(OpCode::OpJump);
                sub_compiler.patch_jump(keep);
                sub_compiler.emit_opcode(OpCode::OpPop);
                sub_compiler.patch_jump(joined);
            }
            if (param.target) sub_compiler.compile_pattern(*param.target, JsDeclKind::Let);
            else sub_compiler.emit_opcode(OpCode::OpPop);
        }
    }

    if (!node.is_arrow && node.is_class_constructor && !node.is_derived_constructor) {
        sub_compiler.emit_opcode(OpCode::OpInitClassFields);
        sub_compiler.emit_byte(static_cast<uint8_t>(this_slot));
    }

    sub_compiler.m_body_var_start = node.has_parameter_expressions
        ? sub_compiler.m_locals.size() : 1;

    // The parser collects function-scoped vars, including pattern names.
    // Reserve them on entry, not conditionally as declarations execute.
    // When `has_parameter_expressions` holds, body vars live in a distinct
    // scope from parameter bindings (§10.2.11) and must not reuse param slots.
    for (const auto& name : node.var_names) {
        bool exists = false;
        for (size_t i = sub_compiler.m_body_var_start; i < sub_compiler.m_locals.size(); ++i) {
            if (sub_compiler.m_locals[i].name == name) {
                exists = true;
                break;
            }
        }
        if (exists) continue;
        sub_compiler.emit_opcode(OpCode::OpUndefined);
        sub_compiler.add_local(name);
    }

    sub_compiler.compile(node.body.get());

    if (sub_compiler.m_upvalues.size() > 255) {
        throw std::runtime_error("Too many captured variables (>255) in bytecode closure");
    }

    // Keep the chunk constant pure (FunctionData only, no heap cell or own
    // properties) so OpClosure produces a fresh function object with its own
    // cell, `length`, `name`, and `prototype` on every evaluation.
    JsValue fn_obj;
    fn_obj.type = JsType::Function;
    auto& fd = fn_obj.ensure_function_data();
    fd.realm = nullptr;
    fd.params = params;
    fd.body = node.body;
    fd.bytecode_fn = sub_fn;
    fd.name = node.name.empty() ? (name_hint ? *name_hint : std::string()) : node.name;
    fd.length = node.length;
    fd.is_arrow = node.is_arrow;
    fd.is_class_constructor = node.is_class_constructor;
    fd.is_constructor = sub_fn->is_constructor;
    fd.is_strict = node.is_strict;
    m_function->sub_functions.push_back(sub_fn);

    size_t const_idx = m_function->chunk.add_constant(fn_obj);
    if (const_idx > 255) {
        throw std::runtime_error("Too many constants in one chunk (>255)");
    }
    emit_opcode(OpCode::OpClosure);
    emit_byte(static_cast<uint8_t>(const_idx));
    emit_byte(static_cast<uint8_t>(sub_compiler.m_upvalues.size()));
    for (const auto& uv : sub_compiler.m_upvalues) {
        emit_byte(uv.is_local ? 1 : 0);
        emit_byte(uv.index);
    }
}

int BytecodeCompiler::resolve_local(const std::string& name) {
    for (int i = static_cast<int>(m_locals.size()) - 1; i >= 0; --i) {
        if (m_locals[i].name == name) {
            return i;
        }
    }
    return -1;
}

int BytecodeCompiler::resolve_var_local(const std::string& name) const {
    for (int i = static_cast<int>(m_locals.size()) - 1; i >= static_cast<int>(m_body_var_start); --i) {
        if (m_locals[i].depth == 0 && m_locals[i].name == name) {
            return i;
        }
    }
    return -1;
}

std::shared_ptr<BytecodeFunction> BytecodeCompiler::compile(const BlockStmt* program) {
    // The parser collects script-scoped var names even inside skipped blocks
    // and empty loops. They must exist before checked global reads run.
    if (!m_is_function) {
        if (const auto* script = dynamic_cast<const Program*>(program)) {
            m_is_strict = script->is_strict;
            m_function->is_strict = script->is_strict;
            m_function->global_vars = script->var_names;
            for (const auto& name : script->annex_b_var_names) {
                if (std::find(m_function->global_vars.begin(), m_function->global_vars.end(), name) ==
                    m_function->global_vars.end()) {
                    m_function->global_vars.push_back(name);
                }
            }
            for (const FunctionDeclStmt* fn_decl : script->functions) {
                if (!fn_decl || !fn_decl->fn || fn_decl->fn->name.empty()) continue;
                const std::string& name = fn_decl->fn->name;
                if (std::find(m_function->global_vars.begin(), m_function->global_vars.end(), name) ==
                    m_function->global_vars.end()) {
                    m_function->global_vars.push_back(name);
                }
            }
            for (const auto& decl : script->lexical_decls) {
                m_function->global_lexicals.emplace_back(decl.name, decl.is_const);
            }
        }
    }
    // A script whose last statement is not an expression must still return
    // its accumulated completion, including in either arm of a try. Functions
    // return only explicit values and use their ordinary compilation path.
    if (!m_is_function && program && !program->statements.empty() &&
        !dynamic_cast<const ExprStmt*>(program->statements.back().get())) {
        emit_opcode(OpCode::OpUndefined);
        m_completion_slot = static_cast<int>(m_locals.size());
        add_local("");
        emit_opcode(OpCode::OpTrue);
        m_completion_empty_slot = static_cast<int>(m_locals.size());
        add_local("");
    }
    const size_t saved_hoisted = m_hoisted_functions.size();
    if (m_is_function && program) {
        // Function-body lexicals (let/const/class) enter TDZ at body depth 0,
        // and top-level function declarations hoist over parameters and vars.
        // When `has_parameter_expressions` holds, body declarations start at
        // m_body_var_start so they shadow rather than overwrite parameter slots.
        instantiate_scope_lexicals(program->lexical_decls, program->functions, m_body_var_start);
    } else if (!m_is_function && program) {
        for (const FunctionDeclStmt* fn_decl : program->functions) {
            if (!fn_decl || !fn_decl->fn) continue;
            emit_function_value(*fn_decl->fn);
            size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(fn_decl->fn->name));
            if (name_idx > 255) {
                throw std::runtime_error("Too many constants in one chunk (>255)");
            }
            emit_opcode(OpCode::OpSetGlobal);
            emit_byte(static_cast<uint8_t>(name_idx));
            emit_opcode(OpCode::OpPop);
            m_hoisted_functions.push_back(fn_decl);
        }
    }
    if (program && !program->statements.empty()) {
        for (size_t i = 0; i < program->statements.size(); ++i) {
            const auto& stmt = program->statements[i];
            bool is_last = (i + 1 == program->statements.size());
            if (is_last && !m_is_function) {
                if (auto expr_stmt = dynamic_cast<const ExprStmt*>(stmt.get())) {
                    compile_expr(expr_stmt->expression.get());
                    m_hoisted_functions.resize(saved_hoisted);
                    emit_opcode(OpCode::OpReturn);
                    return m_function;
                }
            }
            compile_stmt(stmt.get());
        }
    }
    m_hoisted_functions.resize(saved_hoisted);

    if (m_completion_slot >= 0) {
        emit_opcode(OpCode::OpGetLocal);
        emit_byte(static_cast<uint8_t>(m_completion_slot));
    } else {
        emit_opcode(OpCode::OpUndefined);
    }
    emit_opcode(OpCode::OpReturn);
    return m_function;
}

void BytecodeCompiler::emit_empty_completion() {
    if (m_completion_slot < 0) return;
    emit_opcode(OpCode::OpSetLiteralSlot);
    emit_byte(static_cast<uint8_t>(m_completion_slot));
    emit_byte(0);   // undefined
    emit_opcode(OpCode::OpSetLiteralSlot);
    emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
    emit_byte(2);   // true (empty)
}

void BytecodeCompiler::emit_settle_completion() {
    if (m_completion_empty_slot < 0) return;
    emit_opcode(OpCode::OpSetLiteralSlot);
    emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
    emit_byte(3);   // false (settled)
}

void BytecodeCompiler::compile_stmt(const Stmt* stmt) {
    if (!stmt) return;
    js_check_stack();

    if (auto expr_stmt = dynamic_cast<const ExprStmt*>(stmt)) {
        compile_expr(expr_stmt->expression.get());
        if (m_completion_slot >= 0) {
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            emit_settle_completion();
        }
        emit_opcode(OpCode::OpPop);
    } else if (dynamic_cast<const EmptyStmt*>(stmt)) {
        // nothing to emit
    } else if (auto var_decl = dynamic_cast<const VarDeclStmt*>(stmt)) {
        // `var a = 1, b = 2` is one statement declaring two bindings, each
        // initialized in the order written (ECMA-262 14.3.2). Each declarator
        // is compiled exactly as a single one is, which is also what the
        // tree-walker does for them, so a pair of declarators cannot disagree
        // with the single form.
        for (const auto& declarator : var_decl->decls) {
            // `var x;` (no initializer) declares nothing at run time: the
            // tree-walker skips the declarator, and so does the compiler.
            // Everything else evaluates the initializer once, left to right,
            // and binds what it answers — by name, or by pattern.
            if (!declarator.target) {
                throw std::runtime_error(
                    "Destructuring declarations are not supported by the bytecode compiler");
            }
            // Both array and object binding patterns are compiled now (with
            // missing properties or elements bound as `undefined` or default).
            if (var_decl->kind == JsDeclKind::Var && !declarator.init) {
                continue;
            }
            if (declarator.init) {
                const std::string* decl_hint =
                    declarator.target->kind == Pattern::Kind::Identifier
                        ? &declarator.target->name
                        : nullptr;
                compile_expr(declarator.init.get(), decl_hint);
            } else {
                emit_opcode(OpCode::OpUndefined);
            }
            compile_pattern(*declarator.target, var_decl->kind);
        }
    } else if (auto thrown = dynamic_cast<const ThrowStmt*>(stmt)) {
        compile_expr(thrown->argument.get());
        emit_opcode(OpCode::OpThrow);
    } else if (auto statement = dynamic_cast<const TryStmt*>(stmt)) {
        if ((!statement->has_handler && !statement->finalizer) ||
            (statement->param && !supported_catch_pattern(*statement->param))) {
            throw std::runtime_error("This try form is not supported by the bytecode compiler");
        }
        if (statement->param &&
            (statement->param->kind == Pattern::Kind::Array ||
             statement->param->kind == Pattern::Kind::Object)) {
            std::vector<std::string> names;
            statement->param->collect_names(names);
            std::sort(names.begin(), names.end());
            if (std::adjacent_find(names.begin(), names.end()) != names.end())
                throw std::runtime_error("Duplicate array catch bindings are not supported by the bytecode compiler");
        }
        // 14.15.3's UpdateEmpty(C, undefined) needs the arm's completion kept
        // aside while the finalizer runs: the finalizer's own value is thrown
        // away, and the arm's — `try { 2 } finally { 3 }` is 2, `try { }
        // finally { }` is `undefined` — is what the statement answers. The
        // save slot lives for the whole try, so it is declared in an outer
        // scope that `end_scope` below closes.
        begin_scope();
        size_t saved_slot = static_cast<size_t>(-1);
        size_t saved_empty_slot = static_cast<size_t>(-1);
        if (statement->finalizer && m_completion_slot >= 0) {
            emit_opcode(OpCode::OpUndefined);
            saved_slot = m_locals.size();
            add_local("");
            emit_opcode(OpCode::OpTrue);
            saved_empty_slot = m_locals.size();
            add_local("");
        }
        // A finalizer wraps the entire try/catch, including exceptions thrown
        // by the catch. The outer handler is removed before running either
        // copy of the finalizer so a finalizer throw replaces the pending one.
        size_t finally_jump = 0;
        if (statement->finalizer) {
            m_return_handlers.push_back({statement->finalizer.get(), m_locals.size(), m_scope_depth, m_loops.size(),
                                         m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                                         m_array_catch_depth, m_completion_unwinders.size(),
                                         m_with_scopes.size(), m_with_depth});
            finally_jump = emit_jump(OpCode::OpTry);
            ++m_protected_depth;
        }
        if (statement->has_handler) {
            const size_t catch_jump = emit_jump(OpCode::OpTry);
            m_return_handlers.push_back({nullptr, m_locals.size(), m_scope_depth, m_loops.size(),
                                         m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                                         m_array_catch_depth, m_completion_unwinders.size(),
                                         m_with_scopes.size(), m_with_depth});
            ++m_protected_depth;
            // 14.15.3: a block whose statements can throw contributes nothing
            // to the try's completion, so the arm's answer is what it wrote
            // and `undefined` otherwise: `5; try { } catch (e) { 2 }` is
            // `undefined`, not 5 and not 2. (Node agrees on both.)
            emit_empty_completion();
            if (m_completion_slot >= 0) {
                m_completion_unwinders.push_back({CompletionUnwinder::Kind::SettleTry, -1, -1});
            }
            compile_stmt(statement->block.get());
            if (m_completion_slot >= 0) m_completion_unwinders.pop_back();
            --m_protected_depth;
            m_return_handlers.pop_back();
            emit_opcode(OpCode::OpEndTry);
            const size_t end_catch = emit_jump(OpCode::OpJump);
            patch_jump(catch_jump);
            begin_scope();
            ++m_catch_depth;
            const bool destructuring_catch = statement->param &&
                (statement->param->kind == Pattern::Kind::Array ||
                 statement->param->kind == Pattern::Kind::Object);
            if (destructuring_catch) ++m_array_catch_depth;
            // The catch arm answers for the try: `try { throw 1 } catch (e) {
            // }` is `undefined`, not the 1 the script held (§14.15.3). Its
            // slot is settled before the binding runs, which leaves the stack
            // as the binding expects it.
            emit_empty_completion();
            // The thrown value is on the stack. Simple identifiers keep that
            // slot directly; destructuring parameters predeclare all target
            // bindings in TDZ first so defaults/computed keys see TDZ while
            // staying outside the catch body's own block scope.
            if (statement->param) {
                if (statement->param->kind == Pattern::Kind::Identifier) {
                    compile_pattern(*statement->param, JsDeclKind::Let);
                } else {
                    const size_t thrown_slot = m_locals.size();
                    add_local("");
                    std::vector<std::string> param_names;
                    statement->param->collect_names(param_names);
                    const size_t param_start = m_locals.size();
                    for (const auto& name : param_names) {
                        bool already = false;
                        for (size_t i = param_start; i < m_locals.size(); ++i) {
                            if (m_locals[i].name == name) {
                                already = true;
                                break;
                            }
                        }
                        if (already) continue;
                        const size_t slot = m_locals.size();
                        emit_opcode(OpCode::OpUndefined);
                        add_predeclared_local(name, false);
                        emit_opcode(OpCode::OpMarkTDZ);
                        emit_byte(static_cast<uint8_t>(slot));
                    }
                    emit_opcode(OpCode::OpGetLocal);
                    emit_byte(static_cast<uint8_t>(thrown_slot));
                    compile_pattern(*statement->param, JsDeclKind::Let);
                }
            } else {
                emit_opcode(OpCode::OpPop);
            }
            if (m_completion_slot >= 0) {
                m_completion_unwinders.push_back({CompletionUnwinder::Kind::SettleTry, -1, -1});
            }
            compile_stmt(statement->handler.get());
            if (m_completion_slot >= 0) m_completion_unwinders.pop_back();
            if (destructuring_catch) --m_array_catch_depth;
            --m_catch_depth;
            end_scope();
            patch_jump(end_catch);
        } else {
            // A try/finally without a catch is its own completion boundary,
            // just like the try arm above. An empty block must not inherit a
            // preceding statement's value before we save it for the finalizer.
            emit_empty_completion();
            if (m_completion_slot >= 0) {
                m_completion_unwinders.push_back({CompletionUnwinder::Kind::SettleTry, -1, -1});
            }
            compile_stmt(statement->block.get());
            if (m_completion_slot >= 0) m_completion_unwinders.pop_back();
        }
        if (statement->finalizer) {
            m_return_handlers.pop_back();
            --m_protected_depth;
            emit_opcode(OpCode::OpEndTry);
            // Keep the arm's completion, then hide the slot from the finalizer:
            // its own value is thrown away when it completes normally
            // (`try { 1 } finally { 2 }` is 1), and `undefined` is what an arm
            // that wrote nothing answers.
            if (saved_slot != static_cast<size_t>(-1)) {
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(saved_slot));
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(saved_empty_slot));
                emit_opcode(OpCode::OpPop);
            }
            ++m_finalizer_depth;
            emit_empty_completion();
            compile_stmt(statement->finalizer.get());
            emit_empty_completion();
            --m_finalizer_depth;
            const size_t end_finally = emit_jump(OpCode::OpJump);
            patch_jump(finally_jump);
            // The thrown value is a hidden local while the finalizer runs. It
            // remains rooted, and ordinary finalizer locals get correct slots.
            begin_scope();
            const size_t pending_slot = m_locals.size();
            add_local("");
            ++m_finalizer_depth;
            // A jump (`break`/`continue`) out of the exception-handler copy of
            // the finalizer must start from an empty completion rather than
            // inheriting the try/catch arm's expression value (§14.15.3).
            emit_empty_completion();
            compile_stmt(statement->finalizer.get());
            --m_finalizer_depth;
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(pending_slot));
            emit_opcode(OpCode::OpThrow);
            end_scope();  // unreachable at runtime, restores compiler locals
            patch_jump(end_finally);
            // The arm's completion is the try's answer (14.15.3).
            if (saved_slot != static_cast<size_t>(-1)) {
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(saved_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_slot));
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(saved_empty_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                emit_opcode(OpCode::OpPop);
            }
        }
        emit_settle_completion();
        end_scope();
    } else if (auto each = dynamic_cast<const ForEachStmt*>(stmt)) {
        emit_empty_completion();
        if (each->is_await || !each->target) {
            throw std::runtime_error("This for-in/of form is not supported by the bytecode compiler");
        }
        std::vector<std::string> loop_labels = std::move(m_pending_labels);
        m_pending_labels.clear();
        const bool is_lexical = each->declares && each->decl_kind != JsDeclKind::Var;
        if (is_lexical) {
            begin_scope();
            emit_opcode(OpCode::OpUndefined);
            const size_t subj_slot = m_locals.size();
            add_local("");

            // ECMA-262 §14.7.5.5: evaluate the RHS in a head scope where all
            // bound names are predeclared in TDZ.
            begin_scope();
            std::vector<std::string> head_names;
            each->target->collect_names(head_names);
            const size_t head_start = m_locals.size();
            for (const auto& name : head_names) {
                bool already = false;
                for (size_t i = head_start; i < m_locals.size(); ++i) {
                    if (m_locals[i].depth == m_scope_depth && m_locals[i].name == name) {
                        already = true;
                        break;
                    }
                }
                if (already) continue;
                const size_t slot = m_locals.size();
                emit_opcode(OpCode::OpUndefined);
                add_predeclared_local(name, each->decl_kind == JsDeclKind::Const);
                emit_opcode(OpCode::OpMarkTDZ);
                emit_byte(static_cast<uint8_t>(slot));
            }
            compile_expr(each->iterable.get());
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(subj_slot));
            emit_opcode(OpCode::OpPop);
            end_scope();

            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(subj_slot));
            emit_opcode(each->is_of ? OpCode::OpIteratorInit : OpCode::OpForInInit);
            emit_opcode(OpCode::OpUndefined);
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(subj_slot));
            emit_opcode(OpCode::OpPop);
        } else {
            compile_expr(each->iterable.get());
            emit_opcode(each->is_of ? OpCode::OpIteratorInit : OpCode::OpForInInit);
        }

        const size_t loop_start = m_function->chunk.code.size();
        emit_opcode(each->is_of ? OpCode::OpIteratorStep : OpCode::OpForInStep); // [value, yielded]
        const size_t exhausted = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);                                              // [value]

        const size_t iter_loop_locals = m_locals.size();
        if (is_lexical) {
            begin_scope();
            const size_t val_slot = m_locals.size();
            add_local("");
            std::vector<std::string> iter_names;
            each->target->collect_names(iter_names);
            const size_t iter_start = m_locals.size();
            for (const auto& name : iter_names) {
                bool already = false;
                for (size_t i = iter_start; i < m_locals.size(); ++i) {
                    if (m_locals[i].depth == m_scope_depth && m_locals[i].name == name) {
                        already = true;
                        break;
                    }
                }
                if (already) continue;
                const size_t slot = m_locals.size();
                emit_opcode(OpCode::OpUndefined);
                add_predeclared_local(name, each->decl_kind == JsDeclKind::Const);
                emit_opcode(OpCode::OpMarkTDZ);
                emit_byte(static_cast<uint8_t>(slot));
            }
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(val_slot));
            compile_pattern(*each->target, each->decl_kind);
        } else if (!each->declares) {
            compile_assign_pattern(*each->target);
        } else {
            compile_pattern(*each->target, JsDeclKind::Var);
        }

        m_loops.push_back({loop_start, false, {}, {}, false, each->is_of, iter_loop_locals, false,
                           m_protected_depth,
                           true,
                           m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                           !each->is_of, false, std::move(loop_labels), m_completion_unwinders.size()});
        compile_stmt(each->body.get());
        for (size_t at : m_loops.back().continues) patch_back_jump(at, loop_start);
        auto breaks = std::move(m_loops.back().breaks);
        m_loops.pop_back();
        if (is_lexical) end_scope();
        emit_loop(loop_start);
        patch_jump(exhausted);
        emit_opcode(OpCode::OpPop);                    // yielded = false
        emit_opcode(OpCode::OpPop);                    // exhausted value
        // A break skips those two pops, but must still close the cursor.
        for (size_t at : breaks) patch_jump(at);
        emit_opcode(each->is_of ? OpCode::OpIteratorClose : OpCode::OpForInClose);
        if (is_lexical) end_scope();
        emit_settle_completion();
    } else if (auto for_stmt = dynamic_cast<const ForStmt*>(stmt)) {
        std::vector<std::string> loop_labels = std::move(m_pending_labels);
        m_pending_labels.clear();
        const bool per_iteration = !for_stmt->per_iteration_names.empty();
        // for (init; test; update) body  ==>  { init; while (test) { body; update; } }
        begin_scope();
        const size_t init_start = m_locals.size();
        if (for_stmt->init) {
            if (const auto* init_decl = dynamic_cast<const VarDeclStmt*>(for_stmt->init.get())) {
                if (init_decl->kind != JsDeclKind::Var) {
                    std::vector<std::string> names;
                    for (const auto& d : init_decl->decls) {
                        if (d.target) d.target->collect_names(names);
                    }
                    for (const auto& name : names) {
                        bool already = false;
                        for (size_t i = init_start; i < m_locals.size(); ++i) {
                            if (m_locals[i].depth == m_scope_depth && m_locals[i].name == name) {
                                already = true;
                                break;
                            }
                        }
                        if (already) continue;
                        const size_t slot = m_locals.size();
                        emit_opcode(OpCode::OpUndefined);
                        add_predeclared_local(name, init_decl->kind == JsDeclKind::Const);
                        emit_opcode(OpCode::OpMarkTDZ);
                        emit_byte(static_cast<uint8_t>(slot));
                    }
                }
            }
            compile_stmt(for_stmt->init.get());
        }
        // Freeze any closures created during `init` on the initial values, then
        // begin iteration 0 with fresh open slots matching ECMA-262 §14.7.4.3.
        if (per_iteration && m_locals.size() > init_start) {
            emit_opcode(OpCode::OpCloseUpvalues);
            emit_byte(static_cast<uint8_t>(init_start));
        }
        emit_empty_completion();
        size_t loop_start = m_function->chunk.code.size();
        m_loops.push_back({loop_start, true, {}, {}, false, false, m_locals.size(), false,
                           m_protected_depth,
                           true,
                           m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                           false, false, std::move(loop_labels), m_completion_unwinders.size()});
        if (for_stmt->test) compile_expr(for_stmt->test.get());
        else emit_opcode(OpCode::OpTrue);
        size_t exit_jump = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);
        begin_scope();
        compile_stmt(for_stmt->body.get());
        // `continue` in a `for` runs the update before the test, so its jumps
        // point at the update's first instruction -- which is where the code
        // cursor is now, before the update is emitted. The patch can only be
        // written once the update *is* emitted, because `patch_back_jump`
        // measures backwards from the jump's own end: a jump whose target is
        // still in the future is the error it refuses.
        const std::vector<size_t> continues = m_loops.back().continues;
        const size_t update_start = m_function->chunk.code.size();
        // Close open upvalues for the finishing iteration before `update` mutates
        // the loop variable slots for the next iteration.
        if (per_iteration && m_locals.size() > init_start) {
            emit_opcode(OpCode::OpCloseUpvalues);
            emit_byte(static_cast<uint8_t>(init_start));
        }
        if (for_stmt->update) {
            compile_expr(for_stmt->update.get());
            emit_opcode(OpCode::OpPop);
        }
        // To the update's first instruction, not to wherever the cursor is
        // now: `continue` runs the update before the next test.
        for (size_t at : continues) patch_forward_jump(at, update_start);
        end_scope();
        // The same order as in `while`: `break` must jump past the exit's
        // false-condition pop, not into it.
        const std::vector<size_t> breaks = std::move(m_loops.back().breaks);
        m_loops.pop_back();
        emit_loop(loop_start);
        patch_jump(exit_jump);
        emit_opcode(OpCode::OpPop);
        for (size_t at : breaks) patch_jump(at);
        end_scope();
        emit_settle_completion();
    } else if (auto labeled = dynamic_cast<const LabeledStmt*>(stmt)) {
        std::vector<std::string> labels;
        const Stmt* inner = labeled;
        while (const auto* lbl = dynamic_cast<const LabeledStmt*>(inner)) {
            labels.push_back(lbl->label);
            inner = lbl->body.get();
        }
        const bool is_iter = inner && (inner->kind == NodeKind::While ||
                                       inner->kind == NodeKind::DoWhile ||
                                       inner->kind == NodeKind::For ||
                                       inner->kind == NodeKind::ForEach);
        if (is_iter) {
            if (m_completion_slot >= 0) {
                begin_scope();
                const int saved_comp_slot = static_cast<int>(m_locals.size());
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_slot));
                add_local("");
                const int saved_empty_slot = static_cast<int>(m_locals.size());
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                add_local("");
                m_completion_unwinders.push_back(
                    {CompletionUnwinder::Kind::RestoreFrame, saved_comp_slot, saved_empty_slot});
                m_pending_labels.insert(m_pending_labels.end(), labels.begin(), labels.end());
                compile_stmt(inner);
                m_completion_unwinders.pop_back();
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                const size_t keep_empty = emit_jump(OpCode::OpJumpIfFalse);
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(saved_comp_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_slot));
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpGetLocal);
                emit_byte(static_cast<uint8_t>(saved_empty_slot));
                emit_opcode(OpCode::OpSetLocal);
                emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                emit_opcode(OpCode::OpPop);
                const size_t done = emit_jump(OpCode::OpJump);
                patch_jump(keep_empty);
                emit_opcode(OpCode::OpPop);
                patch_jump(done);
                end_scope();
                return;
            }
            m_pending_labels.insert(m_pending_labels.end(), labels.begin(), labels.end());
            compile_stmt(inner);
            return;
        }
        begin_scope();
        int saved_comp_slot = -1;
        int saved_empty_slot = -1;
        if (m_completion_slot >= 0) {
            saved_comp_slot = static_cast<int>(m_locals.size());
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            add_local("");
            saved_empty_slot = static_cast<int>(m_locals.size());
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            add_local("");
            m_completion_unwinders.push_back(
                {CompletionUnwinder::Kind::RestoreFrame, saved_comp_slot, saved_empty_slot});
            emit_empty_completion();
        }
        m_loops.push_back({0, false, {}, {}, false, false, m_locals.size(), false,
                           m_protected_depth, true,
                           m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                           false, true, std::move(labels), m_completion_unwinders.size()});
        compile_stmt(inner);
        const std::vector<size_t> breaks = std::move(m_loops.back().breaks);
        m_loops.pop_back();
        if (m_completion_slot >= 0) {
            m_completion_unwinders.pop_back();
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            const size_t keep_empty = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(saved_comp_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(saved_empty_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            emit_opcode(OpCode::OpPop);
            const size_t normal_done = emit_jump(OpCode::OpJump);
            patch_jump(keep_empty);
            emit_opcode(OpCode::OpPop);
            const size_t settled_done = emit_jump(OpCode::OpJump);
            for (size_t at : breaks) patch_jump(at);
            emit_settle_completion();
            patch_jump(normal_done);
            patch_jump(settled_done);
        } else {
            for (size_t at : breaks) patch_jump(at);
        }
        end_scope();
    } else if (auto switch_stmt = dynamic_cast<const SwitchStmt*>(stmt)) {
        compile_switch(switch_stmt);
    } else if (auto with_stmt = dynamic_cast<const WithStmt*>(stmt)) {
        // ECMA-262 §14.11.2: ToObject(object) throws before entering the body,
        // and the statement has its own UpdateEmpty(C, undefined).
        emit_empty_completion();
        compile_expr(with_stmt->object.get());
        emit_opcode(OpCode::OpToObject);
        begin_scope();
        const uint8_t with_slot = static_cast<uint8_t>(m_locals.size());
        add_local("");
        ++m_with_depth;
        m_with_scopes.push_back({m_with_depth, true, with_slot, m_scope_depth});
        if (m_completion_slot >= 0) {
            m_completion_unwinders.push_back({CompletionUnwinder::Kind::SettleTry, -1, -1});
        }
        compile_stmt(with_stmt->body.get());
        if (m_completion_slot >= 0) {
            m_completion_unwinders.pop_back();
        }
        m_with_scopes.pop_back();
        --m_with_depth;
        end_scope();
        emit_settle_completion();
    } else if (auto block_stmt = dynamic_cast<const BlockStmt*>(stmt)) {
        begin_scope();
        int saved_comp_slot = -1;
        int saved_empty_slot = -1;
        if (m_completion_slot >= 0) {
            saved_comp_slot = static_cast<int>(m_locals.size());
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            add_local("");
            saved_empty_slot = static_cast<int>(m_locals.size());
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            add_local("");
            m_completion_unwinders.push_back(
                {CompletionUnwinder::Kind::RestoreFrame, saved_comp_slot, saved_empty_slot});
            emit_empty_completion();
        }
        const size_t saved_hoisted = m_hoisted_functions.size();
        instantiate_scope_lexicals(block_stmt->lexical_decls, block_stmt->functions, m_locals.size());
        for (const auto& child : block_stmt->statements) {
            compile_stmt(child.get());
        }
        m_hoisted_functions.resize(saved_hoisted);
        if (m_completion_slot >= 0) {
            m_completion_unwinders.pop_back();
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            const size_t keep_empty = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(saved_comp_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(saved_empty_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            emit_opcode(OpCode::OpPop);
            const size_t done = emit_jump(OpCode::OpJump);
            patch_jump(keep_empty);
            emit_opcode(OpCode::OpPop);
            patch_jump(done);
        }
        end_scope();
    } else if (auto if_stmt = dynamic_cast<const IfStmt*>(stmt)) {
        // 14.6.2: an arm that wrote nothing answers `undefined`, and the
        // statement does not keep the value before the `if`.
        emit_empty_completion();
        compile_expr(if_stmt->condition.get());
        size_t then_jump = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);

        compile_stmt(if_stmt->then_branch.get());

        size_t else_jump = emit_jump(OpCode::OpJump);
        patch_jump(then_jump);
        emit_opcode(OpCode::OpPop);

        if (if_stmt->else_branch) {
            compile_stmt(if_stmt->else_branch.get());
        }
        patch_jump(else_jump);
        emit_settle_completion();
    } else if (auto while_stmt = dynamic_cast<const WhileStmt*>(stmt)) {
        std::vector<std::string> loop_labels = std::move(m_pending_labels);
        m_pending_labels.clear();
        emit_empty_completion();
        size_t loop_start = m_function->chunk.code.size();
        m_loops.push_back({loop_start, false, {}, {}, false, false,
                           m_locals.size(), true, m_protected_depth,
                           true,
                           m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                           false, false, std::move(loop_labels), m_completion_unwinders.size()});
        compile_expr(while_stmt->condition.get());

        size_t exit_jump = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);

        compile_stmt(while_stmt->body.get());
        // A `continue` goes back to the test, which is `loop_start`, so those
        // jumps are resolved against it first. The `break`s are patched only
        // *after* `emit_loop`: patching them before it pointed them at the
        // back edge itself, so `while (true) { ... break; }` jumped into
        // `OpLoop` and went round for ever.
        for (size_t at : m_loops.back().continues) patch_back_jump(at, loop_start);
        const std::vector<size_t> breaks = std::move(m_loops.back().breaks);
        m_loops.pop_back();
        emit_loop(loop_start);
        patch_jump(exit_jump);
        emit_opcode(OpCode::OpPop); // only the false-test path has a condition
        // 14.7.4: what the loop wrote stands; one that wrote nothing answers
        // `undefined`, from the clear emitted before entering the loop.
        for (size_t at : breaks) patch_jump(at);
        emit_settle_completion();
    } else if (auto do_stmt = dynamic_cast<const DoWhileStmt*>(stmt)) {
        std::vector<std::string> loop_labels = std::move(m_pending_labels);
        m_pending_labels.clear();
        // `do body while (test)` (ECMA-262 14.6.2): the body runs first, then
        // the test decides whether to go round again. Two jumps are patched
        // backwards here, which `emit_loop` does not do -- it emits OpLoop for
        // a known start, and both the test and the exit sit after the body.
        //
        //   start: body; test; JumpIfFalse exit; Pop; Jump start; exit: Pop
        //
        // The test's value is popped on both paths: by the OpPop before the
        // loop jump when it is true, and by the OpPop after `exit` when it is
        // false. `OpJumpIfFalse` leaves it on the stack, so the exit path has
        // to discard it.
        emit_empty_completion();
        size_t loop_start = m_function->chunk.code.size();
        m_loops.push_back({loop_start, true, {}, {}, false, false, m_locals.size(), false,
                           m_protected_depth,
                           true,
                           m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                           false, false, std::move(loop_labels), m_completion_unwinders.size()});
        compile_stmt(do_stmt->body.get());
        // `continue` in a `do`/`while` goes to the test, which follows.
        const std::vector<size_t> do_continues = m_loops.back().continues;
        const size_t test_start = m_function->chunk.code.size();
        for (size_t at : do_continues) patch_forward_jump(at, test_start);
        compile_expr(do_stmt->condition.get());
        size_t exit_jump = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);
        // Back to the top: distance from here to `loop_start`, which is what
        // the OpLoop operand means (see `run`, where the offset is *added*).
        emit_opcode(OpCode::OpLoop);
        size_t back = m_function->chunk.code.size() - loop_start + 2;
        if (back > 65535) throw std::runtime_error("Loop body too large (>65535 bytes)");
        emit_byte(static_cast<uint8_t>((back >> 8) & 0xFF));
        emit_byte(static_cast<uint8_t>(back & 0xFF));
        const std::vector<size_t> do_breaks = std::move(m_loops.back().breaks);
        m_loops.pop_back();
        patch_jump(exit_jump);
        emit_opcode(OpCode::OpPop);
        for (size_t at : do_breaks) patch_jump(at);
        emit_settle_completion();
    } else if (auto break_stmt = dynamic_cast<const BreakStmt*>(stmt)) {
        size_t target = static_cast<size_t>(-1);
        if (break_stmt->label.empty()) {
            for (size_t i = m_loops.size(); i-- > 0;) {
                if (!m_loops[i].is_label) { target = i; break; }
            }
        } else {
            for (size_t i = m_loops.size(); i-- > 0;) {
                const auto& lbls = m_loops[i].labels;
                if (std::find(lbls.begin(), lbls.end(), break_stmt->label) != lbls.end()) {
                    target = i;
                    break;
                }
            }
        }
        if (target == static_cast<size_t>(-1)) {
            throw std::runtime_error("`break` outside a matching target is not supported by the bytecode compiler");
        }
        if (!can_jump_to_loop(target, true)) {
            throw std::runtime_error("A jump from try, catch or finally is not supported by the bytecode compiler");
        }
        emit_loop_jump(target, true);
    } else if (auto continue_stmt = dynamic_cast<const ContinueStmt*>(stmt)) {
        size_t target = static_cast<size_t>(-1);
        if (continue_stmt->label.empty()) {
            for (size_t i = m_loops.size(); i-- > 0;) {
                if (!m_loops[i].is_switch && !m_loops[i].is_label) { target = i; break; }
            }
        } else {
            for (size_t i = m_loops.size(); i-- > 0;) {
                if (m_loops[i].is_switch || m_loops[i].is_label) continue;
                const auto& lbls = m_loops[i].labels;
                if (std::find(lbls.begin(), lbls.end(), continue_stmt->label) != lbls.end()) {
                    target = i;
                    break;
                }
            }
        }
        if (target == static_cast<size_t>(-1)) {
            throw std::runtime_error("`continue` outside a matching loop is not supported by the bytecode compiler");
        }
        if (!can_jump_to_loop(target, false)) {
            throw std::runtime_error("A jump from try, catch or finally is not supported by the bytecode compiler");
        }
        emit_loop_jump(target, false);
    } else if (auto ret_stmt = dynamic_cast<const ReturnStmt*>(stmt)) {
        // A catch body has already left its own handler. Active handlers and
        // loops both enclose the return: unwind them in lexical order, so a
        // close error can still reach an enclosing catch or finalizer.
        // A finalizer's own handler has already been removed. Returning here
        // replaces any pending completion and unwinds only the still-active
        // enclosing handlers and loops, just like any other return.
        const bool through_handlers = !m_return_handlers.empty() &&
            static_cast<size_t>(m_protected_depth) == m_return_handlers.size();
        if (m_protected_depth && !through_handlers)
            throw std::runtime_error("This return from try or finally is not supported by the bytecode compiler");
        if (ret_stmt->value) {
            compile_expr(ret_stmt->value.get());
        } else {
            emit_opcode(OpCode::OpUndefined);
        }
        if (through_handlers) {
            // Evaluate first, under all handlers. Remove one handler at a
            // time; catch handlers are discarded, finalizers run inside out.
            // Inner throws still reach the remaining enclosing handlers.
            const auto targets = m_return_handlers;
            auto saved_locals = m_locals;
            auto saved_loops = m_loops;
            const int saved_scope = m_scope_depth;
            const int saved_protected = m_protected_depth;
            const int saved_finalizer = m_finalizer_depth;
            const int saved_inlined_finalizer = m_inlined_finalizer_depth;
            const int saved_catch = m_catch_depth;
            const int saved_array_catch = m_array_catch_depth;
            const auto saved_hoisted = m_hoisted_functions;
            const auto saved_with_scopes = m_with_scopes;
            const int saved_with_depth = m_with_depth;
            for (size_t i = targets.size(); i-- > 0;) {
                const ReturnHandler& target = targets[i];
                // Loops entered after this handler are exited before it. A
                // throwing close is still protected by this handler and any
                // others outside it. Other loop/switch contexts have no close.
                while (m_loops.size() > target.loop_depth) {
                    const size_t idx = m_loops.size() - 1;
                    saved_loops[idx].breaks = std::move(m_loops.back().breaks);
                    saved_loops[idx].continues = std::move(m_loops.back().continues);
                    if (m_loops.back().is_for_of) emit_opcode(OpCode::OpIteratorClose);
                    else if (m_loops.back().is_for_in) emit_opcode(OpCode::OpForInClose);
                    m_loops.pop_back();
                }
                if (m_locals.size() > target.locals) {
                    emit_opcode(OpCode::OpCloseUpvalues);
                    emit_byte(static_cast<uint8_t>(target.locals));
                    emit_opcode(OpCode::OpSetLocal);
                    emit_byte(static_cast<uint8_t>(target.locals));
                    emit_opcode(OpCode::OpPop);
                    for (size_t j = target.locals + 1; j < m_locals.size(); ++j)
                        emit_opcode(OpCode::OpPop);
                }
                emit_opcode(OpCode::OpEndTry);
                m_locals.resize(target.locals);
                m_scope_depth = target.scope_depth;
                m_return_handlers.resize(i);
                m_protected_depth = static_cast<int>(i);
                m_catch_depth = target.catch_depth;
                m_array_catch_depth = target.array_catch_depth;
                m_with_scopes.resize(target.with_scope_count);
                m_with_depth = target.with_depth;
                if (target.body) {
                    // The pending value is a hidden rooted slot while this
                    // finalizer executes; the next unwind sees it as an operand.
                    add_local("");
                    m_finalizer_depth = target.finalizer_depth + 1;
                    m_inlined_finalizer_depth = target.inlined_finalizer_depth + 1;
                    compile_stmt(target.body);
                    m_inlined_finalizer_depth = target.inlined_finalizer_depth;
                    m_finalizer_depth = target.finalizer_depth;
                    // A break/continue emitted in this duplicated finalizer
                    // targets a surviving outer loop. Preserve its fixups when
                    // restoring the compiler's pre-return loop contexts.
                    for (size_t loop = 0; loop < m_loops.size(); ++loop) {
                        saved_loops[loop].breaks = m_loops[loop].breaks;
                        saved_loops[loop].continues = m_loops[loop].continues;
                    }
                    // Preserve `is_captured` set while compiling inlined finalizers
                    // so enclosing scopes still emit OpCloseUpvalues.
                    for (size_t k = 0; k < m_locals.size() && k < saved_locals.size(); ++k) {
                        if (m_locals[k].is_captured) saved_locals[k].is_captured = true;
                    }
                    m_locals.resize(target.locals);
                }
            }
            // The remaining loops enclose every handler just unwound.
            for (auto it = m_loops.rbegin(); it != m_loops.rend(); ++it) {
                if (it->is_for_of) emit_opcode(OpCode::OpIteratorClose);
                else if (it->is_for_in) emit_opcode(OpCode::OpForInClose);
            }
            emit_opcode(OpCode::OpReturn);
            m_return_handlers = targets;
            m_loops = saved_loops;
            m_protected_depth = saved_protected;
            m_locals = saved_locals;
            m_scope_depth = saved_scope;
            m_finalizer_depth = saved_finalizer;
            m_inlined_finalizer_depth = saved_inlined_finalizer;
            m_catch_depth = saved_catch;
            m_array_catch_depth = saved_array_catch;
            m_hoisted_functions = saved_hoisted;
            m_with_scopes = saved_with_scopes;
            m_with_depth = saved_with_depth;
            return;
        }
        // Return leaves every for-of and for-in in this function, inside out.
        for (auto it = m_loops.rbegin(); it != m_loops.rend(); ++it) {
            if (it->is_for_of) emit_opcode(OpCode::OpIteratorClose);
            else if (it->is_for_in) emit_opcode(OpCode::OpForInClose);
        }
        emit_opcode(OpCode::OpReturn);
    } else if (auto fn_decl = dynamic_cast<const FunctionDeclStmt*>(stmt)) {
        if (std::find(m_hoisted_functions.begin(), m_hoisted_functions.end(), fn_decl) !=
            m_hoisted_functions.end()) {
            if (fn_decl->annex_b_hoist && fn_decl->fn && !fn_decl->fn->name.empty()) {
                const std::string& name = fn_decl->fn->name;
                const int block_slot = resolve_local(name);
                if (block_slot != -1) {
                    emit_local_get(block_slot, name);
                    if (m_is_function) {
                        const int var_slot = resolve_var_local(name);
                        if (var_slot != -1) {
                            emit_opcode(OpCode::OpSetLocal);
                            emit_byte(static_cast<uint8_t>(var_slot));
                            emit_opcode(OpCode::OpPop);
                        } else {
                            emit_opcode(OpCode::OpPop);
                        }
                    } else {
                        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(name));
                        if (name_idx > 255) {
                            throw std::runtime_error("Too many constants in one chunk (>255)");
                        }
                        emit_opcode(OpCode::OpSetGlobal);
                        emit_byte(static_cast<uint8_t>(name_idx));
                        emit_opcode(OpCode::OpPop);
                    }
                }
            }
            return;
        }
        const FunctionNode& node = *fn_decl->fn;
        emit_function_value(node);

        if (m_scope_depth > 0) {
            add_local(node.name);
        } else {
            size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(node.name));
            if (name_idx > 255) {
                throw std::runtime_error("Too many constants in one chunk (>255)");
            }
            emit_opcode(OpCode::OpSetGlobal);
            emit_byte(static_cast<uint8_t>(name_idx));
            emit_opcode(OpCode::OpPop);
        }
    } else if (auto cls_decl = dynamic_cast<const ClassDeclStmt*>(stmt)) {
        if (!cls_decl->cls) {
            throw std::runtime_error("Statement is not supported by the bytecode compiler");
        }
        compile_class(*cls_decl->cls, nullptr, false, false);
        compile_binding(cls_decl->cls->name, JsDeclKind::Let);
    } else {
        // A statement this compiler does not understand must never be dropped
        // silently: the program would run with a hole in it.
        throw std::runtime_error("Statement is not supported by the bytecode compiler");
    }
}

void BytecodeCompiler::compile_switch(const SwitchStmt* stmt) {
    // 14.12.11: the case block answers for itself, from the switch's start.
    emit_empty_completion();
    // ECMA-262 14.13.4: the discriminant is evaluated once in the enclosing
    // scope, before entering the switch's single lexical environment. All
    // case-level lexical bindings and functions are instantiated at switch
    // entry so skipped clauses cannot shift stack slots or bypass TDZ/const.
    compile_expr(stmt->discriminant.get());
    begin_scope();

    const bool has_lexicals = !stmt->lexical_decls.empty() || !stmt->functions.empty();
    const size_t saved_hoisted = m_hoisted_functions.size();
    size_t disc_slot = 0;
    if (has_lexicals) {
        disc_slot = m_locals.size();
        add_local("");
        instantiate_scope_lexicals(stmt->lexical_decls, stmt->functions, disc_slot + 1);
    }

    const std::size_t clause_count = stmt->cases.size();
    int default_index = -1;
    for (std::size_t i = 0; i < clause_count; ++i) {
        if (!stmt->cases[i].test) default_index = static_cast<int>(i);
    }

    // Forward jumps that land on each clause's body, filled in when the body
    // is emitted. SIZE_MAX marks a clause nobody jumps to (or an absent one).
    std::vector<size_t> entry_jumps(clause_count, static_cast<size_t>(-1));
    for (std::size_t i = 0; i < clause_count; ++i) {
        const auto& clause = stmt->cases[i];
        if (!clause.test) continue;
        if (has_lexicals) {
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(disc_slot));
        } else {
            emit_opcode(OpCode::OpDup);        // [d, d]
        }
        compile_expr(clause.test.get());       // [..., d, t]
        emit_opcode(OpCode::OpStrictEqual);    // [..., eq]
        size_t no_match = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);            // the condition, matched path
        if (!has_lexicals) emit_opcode(OpCode::OpPop); // the discriminant
        entry_jumps[i] = emit_jump(OpCode::OpJump);
        patch_jump(no_match);                  // lands on the next test
        emit_opcode(OpCode::OpPop);            // the condition, no-match path
    }

    // No clause matched. 14.12.11's UpdateEmpty settles the case block to
    // `undefined` here, on this path only: the value the script held before
    // the switch is not the switch's answer, and the clauses that did match
    // keep what they wrote.
    if (!has_lexicals) emit_opcode(OpCode::OpPop); // the discriminant
    size_t no_clause_exit = static_cast<size_t>(-1);
    if (default_index >= 0) {
        entry_jumps[static_cast<std::size_t>(default_index)] = emit_jump(OpCode::OpJump);
    } else {
        emit_empty_completion();
        if (!stmt->cases.empty()) {
            no_clause_exit = emit_jump(OpCode::OpJump);   // the Exit after the clauses
        } else {
            emit_settle_completion();
            no_clause_exit = emit_jump(OpCode::OpJump);
        }
    }

    // A switch is not a loop: a plain `break` ends it, and an unlabelled
    // `continue` inside it targets the enclosing loop (ECMA-262 14.13.4.1),
    // so `continue` skips this context.
    m_loops.push_back({0, false, {}, {}, true, false, m_locals.size(), false,
                       m_protected_depth, true,
                       m_finalizer_depth, m_inlined_finalizer_depth, m_catch_depth,
                       false, false, {}, m_completion_unwinders.size()});
    for (std::size_t i = 0; i < clause_count; ++i) {
        if (entry_jumps[i] != static_cast<size_t>(-1)) patch_jump(entry_jumps[i]);
        for (const auto& s : stmt->cases[i].statements) compile_stmt(s.get());
    }
    m_hoisted_functions.resize(saved_hoisted);
    const std::vector<size_t> breaks = std::move(m_loops.back().breaks);
    m_loops.pop_back();
    for (size_t at : breaks) patch_jump(at);
    emit_settle_completion();
    if (no_clause_exit != static_cast<size_t>(-1)) patch_jump(no_clause_exit);
    end_scope();
}

bool BytecodeCompiler::can_jump_to_loop(size_t /*target*/, bool /*is_break*/) const {
    return true;
}

void BytecodeCompiler::emit_unwind_completions(size_t from_depth, size_t to_depth) {
    if (m_completion_slot < 0) return;
    for (size_t u = from_depth; u-- > to_depth;) {
        const CompletionUnwinder& uw = m_completion_unwinders[u];
        if (uw.kind == CompletionUnwinder::Kind::SettleTry) {
            emit_settle_completion();
        } else {
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            const size_t keep_empty = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(uw.saved_comp_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_slot));
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(uw.saved_empty_slot));
            emit_opcode(OpCode::OpSetLocal);
            emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
            emit_opcode(OpCode::OpPop);
            const size_t done = emit_jump(OpCode::OpJump);
            patch_jump(keep_empty);
            emit_opcode(OpCode::OpPop);
            patch_jump(done);
        }
    }
}

void BytecodeCompiler::emit_loop_jump(size_t target, bool is_break) {
    const size_t target_handler_depth = static_cast<size_t>(m_loops[target].handler_depth);
    const size_t target_locals = m_loops[target].iteration_locals;
    const size_t target_unwinder_depth = m_loops[target].unwinder_depth;
    const bool target_continue_forward = m_loops[target].continue_is_forward;
    if (m_return_handlers.size() > target_handler_depth) {
        const auto targets = m_return_handlers;
        auto saved_locals = m_locals;
        auto saved_loops = m_loops;
        const int saved_scope = m_scope_depth;
        const int saved_protected = m_protected_depth;
        const int saved_finalizer = m_finalizer_depth;
        const int saved_inlined_finalizer = m_inlined_finalizer_depth;
        const int saved_catch = m_catch_depth;
        const int saved_array_catch = m_array_catch_depth;
        const auto saved_hoisted = m_hoisted_functions;
        const auto saved_unwinders = m_completion_unwinders;
        const auto saved_with_scopes = m_with_scopes;
        const int saved_with_depth = m_with_depth;
        size_t uw_cursor = m_completion_unwinders.size();

        for (size_t i = targets.size(); i-- > target_handler_depth;) {
            const ReturnHandler& handler = targets[i];
            if (uw_cursor > handler.unwinder_depth) {
                emit_unwind_completions(uw_cursor, handler.unwinder_depth);
                uw_cursor = handler.unwinder_depth;
            }
            while (m_loops.size() > handler.loop_depth) {
                const size_t idx = m_loops.size() - 1;
                saved_loops[idx].breaks = std::move(m_loops.back().breaks);
                saved_loops[idx].continues = std::move(m_loops.back().continues);
                if (m_loops.back().is_for_of) emit_opcode(OpCode::OpIteratorClose);
                else if (m_loops.back().is_for_in) emit_opcode(OpCode::OpForInClose);
                m_loops.pop_back();
            }
            if (m_locals.size() > handler.locals) {
                emit_opcode(OpCode::OpCloseUpvalues);
                emit_byte(static_cast<uint8_t>(handler.locals));
                for (size_t j = handler.locals; j < m_locals.size(); ++j) {
                    emit_opcode(OpCode::OpPop);
                }
            }
            emit_opcode(OpCode::OpEndTry);
            m_locals.resize(handler.locals);
            m_scope_depth = handler.scope_depth;
            m_return_handlers.resize(i);
            m_protected_depth = static_cast<int>(i);
            m_catch_depth = handler.catch_depth;
            m_array_catch_depth = handler.array_catch_depth;
            m_with_scopes.resize(handler.with_scope_count);
            m_with_depth = handler.with_depth;
            if (handler.body) {
                m_finalizer_depth = handler.finalizer_depth + 1;
                m_inlined_finalizer_depth = handler.inlined_finalizer_depth;
                m_completion_unwinders.resize(handler.unwinder_depth);
                if (m_completion_slot >= 0) {
                    // ECMA-262 §14.15.3: a finalizer that completes normally
                    // discards its own value and keeps the arm's completion;
                    // one that exits abruptly (`break`/`continue`/`throw`)
                    // replaces it with its own completion (starting empty).
                    const size_t saved_completion_slot = m_locals.size();
                    emit_opcode(OpCode::OpGetLocal);
                    emit_byte(static_cast<uint8_t>(m_completion_slot));
                    add_local("");
                    const size_t saved_empty_slot = m_locals.size();
                    emit_opcode(OpCode::OpGetLocal);
                    emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                    add_local("");
                    emit_empty_completion();
                    compile_stmt(handler.body);
                    emit_opcode(OpCode::OpGetLocal);
                    emit_byte(static_cast<uint8_t>(saved_completion_slot));
                    emit_opcode(OpCode::OpSetLocal);
                    emit_byte(static_cast<uint8_t>(m_completion_slot));
                    emit_opcode(OpCode::OpPop);
                    emit_opcode(OpCode::OpGetLocal);
                    emit_byte(static_cast<uint8_t>(saved_empty_slot));
                    emit_opcode(OpCode::OpSetLocal);
                    emit_byte(static_cast<uint8_t>(m_completion_empty_slot));
                    emit_opcode(OpCode::OpPop);
                    emit_opcode(OpCode::OpPop);
                    emit_opcode(OpCode::OpPop);
                } else {
                    compile_stmt(handler.body);
                }
                // Preserve `is_captured` set while compiling inlined finalizers
                // so enclosing scopes still emit OpCloseUpvalues.
                for (size_t k = 0; k < m_locals.size() && k < saved_locals.size(); ++k) {
                    if (m_locals[k].is_captured) saved_locals[k].is_captured = true;
                }
                m_locals.resize(handler.locals);
            }
        }
        if (uw_cursor > target_unwinder_depth) {
            emit_unwind_completions(uw_cursor, target_unwinder_depth);
        }
        while (m_loops.size() > target + 1) {
            const size_t idx = m_loops.size() - 1;
            saved_loops[idx].breaks = std::move(m_loops.back().breaks);
            saved_loops[idx].continues = std::move(m_loops.back().continues);
            if (m_loops.back().is_for_of) emit_opcode(OpCode::OpIteratorClose);
            else if (m_loops.back().is_for_in) emit_opcode(OpCode::OpForInClose);
            m_loops.pop_back();
        }
        if (m_locals.size() > target_locals) {
            emit_opcode(OpCode::OpCloseUpvalues);
            emit_byte(static_cast<uint8_t>(target_locals));
            for (size_t i = target_locals; i < m_locals.size(); ++i) {
                emit_opcode(OpCode::OpPop);
            }
        }
        if (is_break) {
            m_loops[target].breaks.push_back(emit_jump(OpCode::OpJump));
        } else if (target_continue_forward) {
            m_loops[target].continues.push_back(emit_jump(OpCode::OpJump));
        } else {
            m_loops[target].continues.push_back(m_function->chunk.code.size());
            emit_opcode(OpCode::OpLoop);
            emit_byte(0xFF);
            emit_byte(0xFF);
        }
        for (size_t k = 0; k < m_loops.size(); ++k) {
            saved_loops[k].breaks = m_loops[k].breaks;
            saved_loops[k].continues = m_loops[k].continues;
        }
        m_return_handlers = targets;
        m_loops = saved_loops;
        m_protected_depth = saved_protected;
        m_locals = saved_locals;
        m_scope_depth = saved_scope;
        m_finalizer_depth = saved_finalizer;
        m_inlined_finalizer_depth = saved_inlined_finalizer;
        m_catch_depth = saved_catch;
        m_array_catch_depth = saved_array_catch;
        m_hoisted_functions = saved_hoisted;
        m_completion_unwinders = saved_unwinders;
        m_with_scopes = saved_with_scopes;
        m_with_depth = saved_with_depth;
        return;
    }

    // No active handlers between this jump and `target`.
    // Unwind completion frames before popping their saved slots, close
    // intervening loop cursors, and remove locals skipped by the jump.
    if (m_completion_unwinders.size() > target_unwinder_depth) {
        emit_unwind_completions(m_completion_unwinders.size(), target_unwinder_depth);
    }
    for (size_t idx = m_loops.size(); idx-- > target + 1;) {
        if (m_loops[idx].is_for_of) emit_opcode(OpCode::OpIteratorClose);
        else if (m_loops[idx].is_for_in) emit_opcode(OpCode::OpForInClose);
    }
    if (m_locals.size() > target_locals) {
        emit_opcode(OpCode::OpCloseUpvalues);
        emit_byte(static_cast<uint8_t>(target_locals));
        for (size_t i = target_locals; i < m_locals.size(); ++i) {
            emit_opcode(OpCode::OpPop);
        }
    }
    if (is_break) {
        m_loops[target].breaks.push_back(emit_jump(OpCode::OpJump));
    } else if (target_continue_forward) {
        m_loops[target].continues.push_back(emit_jump(OpCode::OpJump));
    } else {
        m_loops[target].continues.push_back(m_function->chunk.code.size());
        emit_opcode(OpCode::OpLoop);
        emit_byte(0xFF);
        emit_byte(0xFF);
    }
}

// Refuse function forms the VM does not yet support (generators and async).
void BytecodeCompiler::require_simple_function(const FunctionNode& node) {
    if (node.is_generator || node.is_async) {
        throw std::runtime_error("Generators and async functions are not supported by the bytecode compiler");
    }
    // `uses_super` is no longer a blanket refusal: `delete super.x` is now
    // compiled to OpDeleteSuper, while ordinary super reads/writes still fall
    // through to "Unsupported expression" and thus to the interpreter.
}

void BytecodeCompiler::compile_expr(const Expr* expr, const std::string* name_hint,
                                    bool quiet_unresolvable) {
    if (!expr) {
        emit_opcode(OpCode::OpUndefined);
        return;
    }
    js_check_stack();

    if (auto lit = dynamic_cast<const LiteralExpr*>(expr)) {
        switch (lit->value.type) {
            case JsType::Null:      emit_opcode(OpCode::OpNull); break;
            case JsType::Undefined: emit_opcode(OpCode::OpUndefined); break;
            case JsType::Boolean:   emit_opcode(lit->value.bool_val ? OpCode::OpTrue : OpCode::OpFalse); break;
            default:                emit_constant(lit->value); break;
        }
    } else if (auto id = dynamic_cast<const IdentifierExpr*>(expr)) {
        emit_identifier_read(id->name, quiet_unresolvable);
    } else if (auto assign = dynamic_cast<const AssignExpr*>(expr)) {
        if (assign->pattern) {
            compile_expr(assign->value.get());
            emit_opcode(OpCode::OpDup);
            compile_assign_pattern(*assign->pattern);
            return;
        }
        bool is_logical = false;
        switch (assign->op) {
            case JsTokenType::Equal:
            case JsTokenType::PlusEqual:
            case JsTokenType::MinusEqual:
            case JsTokenType::StarEqual:
            case JsTokenType::SlashEqual:
            case JsTokenType::PercentEqual:
            case JsTokenType::PowerEqual:
            case JsTokenType::AmpEqual:
            case JsTokenType::PipeEqual:
            case JsTokenType::CaretEqual:
            case JsTokenType::ShiftLeftEqual:
            case JsTokenType::ShiftRightEqual:
            case JsTokenType::ShiftRightUnsignedEqual:
                break;
            case JsTokenType::AmpAmpEqual:
            case JsTokenType::PipePipeEqual:
            case JsTokenType::NullishEqual:
                is_logical = true;
                break;
            default:
                throw std::runtime_error("This assignment operator is not supported by the bytecode compiler");
        }
        static constexpr size_t kNoJump = static_cast<size_t>(-1);
        auto emit_logical_condition = [&](JsTokenType op, size_t& skip_no_pop, size_t& skip_with_cond) {
            skip_no_pop = kNoJump;
            skip_with_cond = kNoJump;
            if (op == JsTokenType::AmpAmpEqual) {
                skip_no_pop = emit_jump(OpCode::OpJumpIfFalse);
                emit_opcode(OpCode::OpPop);
            } else if (op == JsTokenType::PipePipeEqual) {
                size_t do_assign = emit_jump(OpCode::OpJumpIfFalse);
                skip_no_pop = emit_jump(OpCode::OpJump);
                patch_jump(do_assign);
                emit_opcode(OpCode::OpPop);
            } else {
                emit_opcode(OpCode::OpIsNullish);
                skip_with_cond = emit_jump(OpCode::OpJumpIfFalse);
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpPop);
            }
        };
        auto patch_logical_skip = [&](size_t done_jump, size_t skip_no_pop, size_t skip_with_cond,
                                      auto&& drop_base_under_old) {
            if (skip_with_cond != kNoJump) {
                patch_jump(skip_with_cond);
                emit_opcode(OpCode::OpPop);
            }
            if (skip_no_pop != kNoJump) {
                patch_jump(skip_no_pop);
            }
            drop_base_under_old();
            patch_jump(done_jump);
        };
        // A dotted reference must keep the original base through its read,
        // RHS and store, even when those call user code or trigger GC.
        // A simple assignment checks for nullish only at the eventual store;
        // a compound or logical assignment reads (and checks) before evaluating the RHS.
        if (auto mem = dynamic_cast<const MemberExpr*>(assign->target.get())) {
            size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(mem->property));
            if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            if (mem->private_name) {
                compile_expr(mem->object.get());
                emit_opcode(OpCode::OpCheckPrivateBase);
                emit_byte(static_cast<uint8_t>(prop_idx));
                emit_resolve_load(mem->property); // [base, priv_key]
                if (is_logical) {
                    emit_opcode(OpCode::OpGetPrivateRef);
                    emit_byte(static_cast<uint8_t>(prop_idx)); // [base, priv_key, old]
                    size_t skip_no_pop = kNoJump;
                    size_t skip_with_cond = kNoJump;
                    emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
                    compile_expr(assign->value.get());         // [base, priv_key, val]
                    emit_opcode(OpCode::OpSetPrivate);
                    emit_byte(0);
                    emit_byte(static_cast<uint8_t>(prop_idx)); // [val]
                    size_t done = emit_jump(OpCode::OpJump);
                    patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {
                        emit_opcode(OpCode::OpRotate3);        // [priv_key, old, base]
                        emit_opcode(OpCode::OpPop);            // [priv_key, old]
                        emit_opcode(OpCode::OpSwap);           // [old, priv_key]
                        emit_opcode(OpCode::OpPop);            // [old]
                    });
                    return;
                }
                if (assign->op != JsTokenType::Equal) {
                    emit_opcode(OpCode::OpGetPrivateRef);
                    emit_byte(static_cast<uint8_t>(prop_idx)); // [base, priv_key, old]
                }
                compile_expr(assign->value.get());
                if (assign->op != JsTokenType::Equal)
                    emit_opcode(compound_opcode(assign->op));  // [base, priv_key, val]
                emit_opcode(OpCode::OpSetPrivate);
                emit_byte(0);
                emit_byte(static_cast<uint8_t>(prop_idx));     // [val]
                return;
            }
            compile_expr(mem->object.get());                     // [base]
            if (is_logical) {
                emit_opcode(OpCode::OpDup);                      // [base, base]
                emit_opcode(OpCode::OpGetProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));       // [base, old]
                size_t skip_no_pop = kNoJump;
                size_t skip_with_cond = kNoJump;
                emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
                compile_expr(assign->value.get());               // [base, value]
                emit_opcode(OpCode::OpSwap);                     // [value, base]
                emit_opcode(OpCode::OpSetProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));       // [value]
                size_t done = emit_jump(OpCode::OpJump);
                patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {
                    emit_opcode(OpCode::OpSwap);                 // [old, base]
                    emit_opcode(OpCode::OpPop);                  // [old]
                });
                return;
            }
            if (assign->op != JsTokenType::Equal) {
                emit_opcode(OpCode::OpDup);                      // [base, base]
                emit_opcode(OpCode::OpGetProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));       // [base, old]
            }
            compile_expr(assign->value.get());
            if (assign->op != JsTokenType::Equal)
                emit_opcode(compound_opcode(assign->op));        // [base, value]
            emit_opcode(OpCode::OpSwap);                         // [value, base]
            emit_opcode(OpCode::OpSetProperty);
            emit_byte(static_cast<uint8_t>(prop_idx));           // [value]
            return;
        }
        if (auto sm = dynamic_cast<const SuperMemberExpr*>(assign->target.get())) {
            emit_super_ref(sm);                                  // [receiver, base, raw_key]
            const uint8_t strict_flag = m_is_strict ? 1 : 0;
            if (is_logical) {
                emit_opcode(OpCode::OpSuperGetRef);              // [receiver, base, raw_key, old]
                size_t skip_no_pop = kNoJump;
                size_t skip_with_cond = kNoJump;
                emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
                compile_expr(assign->value.get());               // [receiver, base, raw_key, value]
                emit_opcode(OpCode::OpSuperSetRef);
                emit_byte(strict_flag);                          // [value]
                size_t done = emit_jump(OpCode::OpJump);
                patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {
                    emit_opcode(OpCode::OpRotate4);              // [raw_key, old, receiver, base]
                    emit_opcode(OpCode::OpPop);
                    emit_opcode(OpCode::OpPop);                  // [raw_key, old]
                    emit_opcode(OpCode::OpSwap);                 // [old, raw_key]
                    emit_opcode(OpCode::OpPop);                  // [old]
                });
                return;
            }
            if (assign->op != JsTokenType::Equal) {
                emit_opcode(OpCode::OpSuperGetRef);              // [receiver, base, raw_key, old]
            }
            compile_expr(assign->value.get());
            if (assign->op != JsTokenType::Equal)
                emit_opcode(compound_opcode(assign->op));        // [receiver, base, raw_key, val]
            emit_opcode(OpCode::OpSuperSetRef);
            emit_byte(strict_flag);                              // [val]
            return;
        }
        // Preserve the raw computed reference: key conversion belongs to the
        // read and/or store, not to evaluation of the key expression itself.
        if (auto idx = dynamic_cast<const IndexExpr*>(assign->target.get())) {
            compile_expr(idx->object.get());                      // [base]
            compile_expr(idx->index.get());                       // [base, key]
            if (is_logical) {
                emit_opcode(OpCode::OpDup2);                      // [base, key, base, key]
                emit_opcode(OpCode::OpGetIndex);                  // [base, key, old]
                size_t skip_no_pop = kNoJump;
                size_t skip_with_cond = kNoJump;
                emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
                compile_expr(assign->value.get());                // [base, key, value]
                emit_opcode(OpCode::OpRotate3);
                emit_opcode(OpCode::OpRotate3);                   // [value, base, key]
                emit_opcode(OpCode::OpSetIndex);                  // [value]
                size_t done = emit_jump(OpCode::OpJump);
                patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {
                    emit_opcode(OpCode::OpRotate3);
                    emit_opcode(OpCode::OpRotate3);               // [old, base, key]
                    emit_opcode(OpCode::OpPop);
                    emit_opcode(OpCode::OpPop);                   // [old]
                });
                return;
            }
            if (assign->op != JsTokenType::Equal) {
                emit_opcode(OpCode::OpDup2);                      // [base, key, base, key]
                emit_opcode(OpCode::OpGetIndex);                  // [base, key, old]
            }
            compile_expr(assign->value.get());
            if (assign->op != JsTokenType::Equal)
                emit_opcode(compound_opcode(assign->op));         // [base, key, value]
            emit_opcode(OpCode::OpRotate3);
            emit_opcode(OpCode::OpRotate3);                       // [value, base, key]
            emit_opcode(OpCode::OpSetIndex);                      // [value]
            return;
        }
        auto id_target = dynamic_cast<const IdentifierExpr*>(assign->target.get());
        if (!id_target) {
            throw std::runtime_error("This assignment target is not supported by the bytecode compiler");
        }
        const std::string* rhs_hint = !id_target->explicitly_grouped ? &id_target->name : nullptr;
        auto withs = intervening_withs(id_target->name);
        if (!withs.empty()) {
            const size_t name_idx = emit_with_chain_op(OpCode::OpResolveWithRef, id_target->name, withs);
            if (is_logical) {
                emit_read_with_or_fallback(id_target->name, name_idx); // [with_ref, old]
                size_t skip_no_pop = kNoJump;
                size_t skip_with_cond = kNoJump;
                emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
                compile_expr(assign->value.get(), rhs_hint);          // [with_ref, value]
                emit_opcode(OpCode::OpSwap);                          // [value, with_ref]
                emit_store_with_or_fallback(id_target->name, name_idx); // [value]
                size_t done = emit_jump(OpCode::OpJump);
                patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {
                    emit_opcode(OpCode::OpSwap);                      // [old, with_ref]
                    emit_opcode(OpCode::OpPop);                       // [old]
                });
                return;
            }
            if (assign->op != JsTokenType::Equal) {
                emit_read_with_or_fallback(id_target->name, name_idx); // [with_ref, old]
                compile_expr(assign->value.get());
                emit_opcode(compound_opcode(assign->op));             // [with_ref, value]
            } else {
                compile_expr(assign->value.get(), rhs_hint);          // [with_ref, value]
            }
            emit_opcode(OpCode::OpSwap);                              // [value, with_ref]
            emit_store_with_or_fallback(id_target->name, name_idx);   // [value]
            return;
        }
        auto emit_id_get = [&](const std::string& name) {
            emit_static_id_read(name, false);
        };
        auto emit_id_set = [&](const std::string& name) {
            emit_static_id_set(name);
        };
        if (is_logical) {
            emit_id_get(id_target->name);                         // [old]
            size_t skip_no_pop = kNoJump;
            size_t skip_with_cond = kNoJump;
            emit_logical_condition(assign->op, skip_no_pop, skip_with_cond);
            compile_expr(assign->value.get(), rhs_hint);          // [value]
            emit_id_set(id_target->name);                         // [value]
            size_t done = emit_jump(OpCode::OpJump);
            patch_logical_skip(done, skip_no_pop, skip_with_cond, [&]() {});
            return;
        }
        // For `x op= v`: load x, evaluate v, apply the operator, then store.
        // The Set* opcodes leave the stored value on the stack, so this yields
        // the value of the expression as required.
        if (assign->op != JsTokenType::Equal) {
            emit_id_get(id_target->name);
            compile_expr(assign->value.get());
            emit_opcode(compound_opcode(assign->op));
        } else {
            compile_expr(assign->value.get(), rhs_hint);
        }
        emit_id_set(id_target->name);
    } else if (auto conditional = dynamic_cast<const ConditionalExpr*>(expr)) {
        // `test ? consequent : alternate` (ECMA-262 13.14). The value of the
        // chosen branch is the value of the expression, so neither branch is
        // popped: `OpJumpIfFalse` leaves the test on the stack, and the
        // OpPop under it discards that test on both paths before a branch
        // pushes its own value.
        compile_expr(conditional->test.get());
        size_t alternate_jump = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop);
        compile_expr(conditional->consequent.get());
        size_t end_jump = emit_jump(OpCode::OpJump);
        patch_jump(alternate_jump);
        emit_opcode(OpCode::OpPop);
        compile_expr(conditional->alternate.get());
        patch_jump(end_jump);
    } else if (auto update = dynamic_cast<const UpdateExpr*>(expr)) {
        const OpCode step_op =
            update->op == JsTokenType::PlusPlus ? OpCode::OpIncrement : OpCode::OpDecrement;
        // Dotted updates retain the reference below the old value. Postfix
        // must return old, while prefix returns the stored new value.
        if (auto mem = dynamic_cast<const MemberExpr*>(update->target.get())) {
            size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(mem->property));
            if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            if (mem->private_name) {
                compile_expr(mem->object.get());
                emit_opcode(OpCode::OpCheckPrivateBase);
                emit_byte(static_cast<uint8_t>(prop_idx));
                emit_resolve_load(mem->property);                 // [base, priv_key]
                emit_opcode(OpCode::OpGetPrivateRef);
                emit_byte(static_cast<uint8_t>(prop_idx));        // [base, priv_key, old]
                emit_opcode(OpCode::OpToNumeric);
                if (!update->prefix) emit_opcode(OpCode::OpDup);  // [base, priv_key, old, old]
                emit_opcode(step_op);
                emit_opcode(OpCode::OpSetPrivate);
                emit_byte(update->prefix ? 0 : 1);
                emit_byte(static_cast<uint8_t>(prop_idx));        // [new] or [old]
                return;
            }
            compile_expr(mem->object.get());                       // [base]
            emit_opcode(OpCode::OpDup);                           // [base, base]
            emit_opcode(OpCode::OpGetProperty);
            emit_byte(static_cast<uint8_t>(prop_idx));            // [base, old]
            emit_opcode(OpCode::OpToNumeric);                     // [base, numeric old]
            if (!update->prefix) emit_opcode(OpCode::OpDup);      // [base, old, old]
            emit_opcode(step_op);
            emit_opcode(update->prefix ? OpCode::OpSwap : OpCode::OpRotate3);
            emit_opcode(OpCode::OpSetProperty);
            emit_byte(static_cast<uint8_t>(prop_idx));            // [new] or [old, new]
            if (!update->prefix) emit_opcode(OpCode::OpPop);      // [old]
            return;
        }
        if (auto sm = dynamic_cast<const SuperMemberExpr*>(update->target.get())) {
            emit_super_ref(sm);                                   // [receiver, base, raw_key]
            emit_opcode(OpCode::OpSuperGetRef);                   // [receiver, base, raw_key, old]
            emit_opcode(OpCode::OpToNumeric);
            if (!update->prefix) emit_opcode(OpCode::OpDup);
            emit_opcode(step_op);
            emit_opcode(OpCode::OpSuperSetRef);
            emit_byte(static_cast<uint8_t>((m_is_strict ? 1 : 0) | (update->prefix ? 0 : 2)));
            return;
        }
        // Read and write through the same computed reference. Conversion of
        // an object key happens for each access, while the expression itself
        // runs once; postfix retains its numeric old value below the store.
        if (auto idx = dynamic_cast<const IndexExpr*>(update->target.get())) {
            compile_expr(idx->object.get());                      // [base]
            compile_expr(idx->index.get());                       // [base, key]
            emit_opcode(OpCode::OpDup2);
            emit_opcode(OpCode::OpGetIndex);                      // [base, key, old]
            emit_opcode(OpCode::OpToNumeric);
            if (!update->prefix) emit_opcode(OpCode::OpDup);       // [base, key, old, old]
            emit_opcode(step_op);
            if (update->prefix) {
                emit_opcode(OpCode::OpRotate3);
                emit_opcode(OpCode::OpRotate3);                   // [new, base, key]
            } else {
                emit_opcode(OpCode::OpRotate4);                   // [old, new, base, key]
            }
            emit_opcode(OpCode::OpSetIndex);                      // [new] or [old, new]
            if (!update->prefix) emit_opcode(OpCode::OpPop);
            return;
        }
        auto id = dynamic_cast<const IdentifierExpr*>(update->target.get());
        if (!id) {
            throw std::runtime_error("This update target is not supported by the bytecode compiler");
        }
        auto withs = intervening_withs(id->name);
        if (!withs.empty()) {
            const size_t name_idx = emit_with_chain_op(OpCode::OpResolveWithRef, id->name, withs);
            emit_read_with_or_fallback(id->name, name_idx);     // [with_ref, old]
            emit_opcode(OpCode::OpToNumeric);                    // [with_ref, num_old]
            if (!update->prefix) emit_opcode(OpCode::OpDup);     // [with_ref, old, old]
            emit_opcode(step_op);                                // prefix: [with_ref, new]; postfix: [with_ref, old, new]
            emit_opcode(update->prefix ? OpCode::OpSwap : OpCode::OpRotate3); // [new, with_ref] or [old, new, with_ref]
            emit_store_with_or_fallback(id->name, name_idx);     // [new] or [old, new]
            if (!update->prefix) emit_opcode(OpCode::OpPop);     // [old]
            return;
        }
        // For identifier updates, a single load and store is sufficient.
        emit_static_id_read(id->name, false);
        emit_opcode(OpCode::OpToNumeric);                // [numeric old]
        if (!update->prefix) emit_opcode(OpCode::OpDup); // [old, old]
        emit_opcode(step_op);
        emit_static_id_set(id->name);
        // Postfix must yield the pre-change value; discard the new one.
        if (!update->prefix) emit_opcode(OpCode::OpPop);
    } else if (auto unary = dynamic_cast<const UnaryExpr*>(expr)) {
        // ECMA-262 §13.5.3 suppresses only an unresolvable reference;
        // evaluating a compound operand can still throw.
        if (unary->op == JsTokenType::Void) {
            compile_expr(unary->operand.get());
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpUndefined);
        } else if (unary->op == JsTokenType::Typeof) {
            // Only the bare identifier case may suppress an unresolvable
            // reference; reads inside larger operands still throw.
            const bool bare = dynamic_cast<const IdentifierExpr*>(unary->operand.get()) != nullptr;
            compile_expr(unary->operand.get(), nullptr, bare);
            emit_opcode(OpCode::OpTypeOf);
        } else if (unary->op == JsTokenType::Minus || unary->op == JsTokenType::Plus ||
                   unary->op == JsTokenType::Tilde || unary->op == JsTokenType::Bang) {
            compile_expr(unary->operand.get());
            switch (unary->op) {
                case JsTokenType::Minus: emit_opcode(OpCode::OpNegate); break;
                case JsTokenType::Plus:  emit_opcode(OpCode::OpToNumber); break;
                case JsTokenType::Tilde: emit_opcode(OpCode::OpBitNot); break;
                case JsTokenType::Bang:  emit_opcode(OpCode::OpNot); break;
                default: break;
            }
        } else if (unary->op == JsTokenType::Delete) {
            // Evaluate this check (for derived constructors) then the computed
            // expression (and propagate abrupt completion), without converting
            // its value to a property key.
            if (unary->operand && unary->operand->kind == NodeKind::SuperMember) {
                const auto* member = static_cast<const SuperMemberExpr*>(unary->operand.get());
                if (resolve_local("this") != -1 || resolve_upvalue("this") != -1) {
                    emit_resolve_load("this");
                    emit_opcode(OpCode::OpPop);
                }
                if (member->computed) {
                    compile_expr(member->computed.get());
                    emit_opcode(OpCode::OpPop);
                }
                emit_opcode(OpCode::OpDeleteSuper);
                return;
            }
            const Expr* target = unary->operand.get();
            const bool optional_chain = target && target->kind == NodeKind::OptionalChain;
            if (optional_chain) {
                target = static_cast<const OptionalChainExpr*>(target)->expression.get();
                if (target && (target->kind == NodeKind::Member || target->kind == NodeKind::Index)) {
                    std::vector<size_t> short_circuit_jumps;
                    compile_optional_delete(target, short_circuit_jumps);
                    if (!short_circuit_jumps.empty()) {
                        size_t end_jump = emit_jump(OpCode::OpJump);
                        for (size_t j : short_circuit_jumps) patch_jump(j);
                        emit_opcode(OpCode::OpTrue);
                        patch_jump(end_jump);
                    }
                    return;
                }
                compile_expr(unary->operand.get());
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpTrue);
                return;
            }
            if (auto* member = dynamic_cast<const MemberExpr*>(target)) {
                if (member->private_name) {
                    throw std::runtime_error("Private member delete is not supported by the bytecode compiler");
                }
                compile_expr(member->object.get());
                size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(member->property));
                if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
                emit_opcode(OpCode::OpDeleteProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));
            } else if (auto* idx = dynamic_cast<const IndexExpr*>(target)) {
                compile_expr(idx->object.get());
                compile_expr(idx->index.get());
                emit_opcode(OpCode::OpDeleteIndex);
            } else if (auto* id = dynamic_cast<const IdentifierExpr*>(target)) {
                auto emit_static_delete = [&]() {
                    if (resolve_local(id->name) != -1 || resolve_upvalue(id->name) != -1 ||
                        is_self_name(id->name)) {
                        emit_opcode(OpCode::OpFalse);
                    } else {
                        size_t name_idx = m_function->chunk.add_constant(JsValue::make_string(id->name));
                        if (name_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
                        emit_opcode(OpCode::OpDeleteGlobal);
                        emit_byte(static_cast<uint8_t>(name_idx));
                    }
                };
                if (id->name == "this") {
                    emit_opcode(OpCode::OpTrue);
                } else if (auto withs = intervening_withs(id->name); !withs.empty()) {
                    emit_with_chain_op(OpCode::OpDeleteWith, id->name, withs); // [ok, true] or [false]
                    const size_t fallback = emit_jump(OpCode::OpJumpIfFalse);
                    emit_opcode(OpCode::OpPop); // [ok]
                    const size_t done = emit_jump(OpCode::OpJump);
                    patch_jump(fallback);
                    emit_opcode(OpCode::OpPop);
                    emit_static_delete();
                    patch_jump(done);
                } else {
                    emit_static_delete();
                }
            } else {
                compile_expr(target);
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpTrue);
            }
        } else {
            throw std::runtime_error("This unary operator is not supported by the bytecode compiler");
        }
    } else if (auto binary = dynamic_cast<const BinaryExpr*>(expr)) {
        // Short-circuit logic
        if (binary->op == JsTokenType::PipePipe) {
            compile_expr(binary->left.get());
            size_t else_jump = emit_jump(OpCode::OpJumpIfFalse);
            size_t end_jump = emit_jump(OpCode::OpJump);
            patch_jump(else_jump);
            emit_opcode(OpCode::OpPop);
            compile_expr(binary->right.get());
            patch_jump(end_jump);
            return;
        }
        if (binary->op == JsTokenType::AmpAmp) {
            compile_expr(binary->left.get());
            size_t end_jump = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            compile_expr(binary->right.get());
            patch_jump(end_jump);
            return;
        }
        if (binary->op == JsTokenType::Nullish) {
            compile_expr(binary->left.get());
            emit_opcode(OpCode::OpIsNullish);
            size_t keep_left = emit_jump(OpCode::OpJumpIfFalse);
            emit_opcode(OpCode::OpPop);
            emit_opcode(OpCode::OpPop);
            compile_expr(binary->right.get());
            size_t end_jump = emit_jump(OpCode::OpJump);
            patch_jump(keep_left);
            emit_opcode(OpCode::OpPop);
            patch_jump(end_jump);
            return;
        }

        compile_expr(binary->left.get());
        compile_expr(binary->right.get());

        switch (binary->op) {
            case JsTokenType::Plus:               emit_opcode(OpCode::OpAdd); break;
            case JsTokenType::Minus:              emit_opcode(OpCode::OpSubtract); break;
            case JsTokenType::Star:               emit_opcode(OpCode::OpMultiply); break;
            case JsTokenType::Slash:              emit_opcode(OpCode::OpDivide); break;
            case JsTokenType::Percent:            emit_opcode(OpCode::OpModulo); break;
            case JsTokenType::Power:              emit_opcode(OpCode::OpPower); break;
            case JsTokenType::Amp:                emit_opcode(OpCode::OpBitAnd); break;
            case JsTokenType::Pipe:               emit_opcode(OpCode::OpBitOr); break;
            case JsTokenType::Caret:              emit_opcode(OpCode::OpBitXor); break;
            case JsTokenType::ShiftLeft:          emit_opcode(OpCode::OpShiftLeft); break;
            case JsTokenType::ShiftRight:         emit_opcode(OpCode::OpShiftRight); break;
            case JsTokenType::ShiftRightUnsigned: emit_opcode(OpCode::OpShiftRightUnsigned); break;
            case JsTokenType::EqualEqual:         emit_opcode(OpCode::OpEqual); break;
            case JsTokenType::NotEqual:           emit_opcode(OpCode::OpNotEqual); break;
            case JsTokenType::StrictEqual:        emit_opcode(OpCode::OpStrictEqual); break;
            case JsTokenType::StrictNotEqual:     emit_opcode(OpCode::OpStrictNotEqual); break;
            case JsTokenType::Greater:            emit_opcode(OpCode::OpGreater); break;
            case JsTokenType::GreaterEqual:       emit_opcode(OpCode::OpGreaterEqual); break;
            case JsTokenType::Less:               emit_opcode(OpCode::OpLess); break;
            case JsTokenType::LessEqual:          emit_opcode(OpCode::OpLessEqual); break;
            case JsTokenType::In:                 emit_opcode(OpCode::OpIn); break;
            case JsTokenType::InstanceOf:         emit_opcode(OpCode::OpInstanceOf); break;
            default:
                throw std::runtime_error("This binary operator is not supported by the bytecode compiler");
        }
    } else if (auto opt_chain = dynamic_cast<const OptionalChainExpr*>(expr)) {
        std::vector<size_t> short_circuit_jumps;
        compile_in_chain(opt_chain->expression.get(), &short_circuit_jumps);
        if (!short_circuit_jumps.empty()) {
            size_t end_jump = emit_jump(OpCode::OpJump);
            for (size_t j : short_circuit_jumps) patch_jump(j);
            emit_opcode(OpCode::OpUndefined);
            patch_jump(end_jump);
        }
    } else if (dynamic_cast<const MemberExpr*>(expr) || dynamic_cast<const IndexExpr*>(expr) ||
               dynamic_cast<const CallExpr*>(expr) || dynamic_cast<const SuperMemberExpr*>(expr)) {
        compile_in_chain(expr, nullptr);
    } else if (auto arr = dynamic_cast<const ArrayLiteralExpr*>(expr)) {
        const bool has_hole_or_spread = std::any_of(
            arr->elements.begin(), arr->elements.end(),
            [](const auto& elem) { return !elem || elem->kind == NodeKind::Spread; });
        if (has_hole_or_spread) {
            // ECMA-262 §13.2.4: build the array left to right on the stack so
            // spreads and element expressions evaluate in source order and
            // elisions mark holes at the exact index reached after earlier spreads.
            emit_opcode(OpCode::OpNewArray);
            emit_byte(0);
            for (const auto& elem : arr->elements) {
                if (!elem) {
                    emit_opcode(OpCode::OpArrayHole);
                } else if (elem->kind == NodeKind::Spread) {
                    compile_expr(static_cast<const SpreadExpr*>(elem.get())->argument.get());
                    emit_opcode(OpCode::OpArraySpread);
                } else {
                    compile_expr(elem.get());
                    emit_opcode(OpCode::OpArrayPush);
                }
            }
        } else {
            if (arr->elements.size() > 255) {
                throw std::runtime_error("Large array literals (>255 elements) are not supported by the bytecode compiler");
            }
            for (const auto& elem : arr->elements) {
                compile_expr(elem.get());
            }
            emit_opcode(OpCode::OpNewArray);
            emit_byte(static_cast<uint8_t>(arr->elements.size()));
        }
    } else if (auto obj_lit = dynamic_cast<const ObjectLiteralExpr*>(expr)) {
        if (obj_lit->properties.size() > 255) {
            throw std::runtime_error("Large object literals (>255 properties) are not supported by the bytecode compiler");
        }
        const bool has_proto = std::any_of(obj_lit->properties.begin(), obj_lit->properties.end(),
            [](const ObjectProperty& p) {
                return p.kind == ObjectProperty::Kind::Init && !p.computed_key && !p.shorthand &&
                       p.key == "__proto__";
            });
        const bool has_spread = std::any_of(obj_lit->properties.begin(), obj_lit->properties.end(),
            [](const ObjectProperty& p) { return p.kind == ObjectProperty::Kind::Spread; });
        if (!obj_lit->is_simple() || has_spread || has_proto) {
            // ECMA-262 §13.2.5: build the object in source order on the stack,
            // converting computed keys before evaluating their property values.
            emit_opcode(OpCode::OpNewObject);
            emit_byte(0);
            for (const auto& prop : obj_lit->properties) {
                if (prop.kind == ObjectProperty::Kind::Spread) {
                    compile_expr(prop.value.get());
                    emit_opcode(OpCode::OpObjectSpread);
                    continue;
                }
                if (prop.kind == ObjectProperty::Kind::Getter ||
                    prop.kind == ObjectProperty::Kind::Setter) {
                    const auto* fn_expr = dynamic_cast<const FunctionExpr*>(prop.value.get());
                    if (!fn_expr || !fn_expr->fn) {
                        throw std::runtime_error("This object literal form is not supported by the bytecode compiler");
                    }
                    if (prop.computed_key) {
                        compile_expr(prop.computed_key.get());
                        emit_opcode(OpCode::OpToPropertyKey);
                    } else {
                        emit_constant(JsValue::make_string(prop.key));
                    }
                    emit_function_value(*fn_expr->fn, nullptr, /*is_function_expr=*/true);
                    emit_opcode(OpCode::OpObjectDefineAccessor);
                    emit_byte(prop.kind == ObjectProperty::Kind::Setter ? 1 : 0);
                    continue;
                }
                if (prop.kind != ObjectProperty::Kind::Init) {
                    throw std::runtime_error("This object literal form is not supported by the bytecode compiler");
                }
                if (prop.is_method) {
                    const auto* fn_expr = dynamic_cast<const FunctionExpr*>(prop.value.get());
                    if (!fn_expr || !fn_expr->fn) {
                        throw std::runtime_error("This object literal form is not supported by the bytecode compiler");
                    }
                    if (prop.computed_key) {
                        compile_expr(prop.computed_key.get());
                        emit_opcode(OpCode::OpToPropertyKey);
                    } else {
                        emit_constant(JsValue::make_string(prop.key));
                    }
                    emit_function_value(*fn_expr->fn, nullptr, /*is_function_expr=*/true);
                    emit_opcode(OpCode::OpObjectDefineNamed);
                    continue;
                }
                if (!prop.computed_key && !prop.shorthand && prop.key == "__proto__") {
                    compile_expr(prop.value.get(), nullptr);
                    emit_opcode(OpCode::OpObjectSetProto);
                    continue;
                }
                if (prop.computed_key) {
                    compile_expr(prop.computed_key.get());
                    emit_opcode(OpCode::OpToPropertyKey);
                    if (const auto* cls_expr = dynamic_cast<const ClassExpr*>(prop.value.get());
                        cls_expr && cls_expr->cls && cls_expr->cls->name.empty()) {
                        emit_opcode(OpCode::OpDup);
                        compile_class(*cls_expr->cls, nullptr, /*has_stack_hint=*/true, true);
                        emit_opcode(OpCode::OpObjectDefine);
                    } else {
                        compile_expr(prop.value.get(), nullptr);
                        const auto* fn_expr = dynamic_cast<const FunctionExpr*>(prop.value.get());
                        if (fn_expr && fn_expr->fn && fn_expr->fn->name.empty()) {
                            emit_opcode(OpCode::OpObjectDefineNamed);
                        } else {
                            emit_opcode(OpCode::OpObjectDefine);
                        }
                    }
                } else {
                    emit_constant(JsValue::make_string(prop.key));
                    compile_expr(prop.value.get(), &prop.key);
                    emit_opcode(OpCode::OpObjectDefine);
                }
            }
        } else {
            for (const auto& prop : obj_lit->properties) {
                size_t key_idx = m_function->chunk.add_constant(JsValue::make_string(prop.key));
                if (key_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
                emit_opcode(OpCode::OpConstant);
                emit_byte(static_cast<uint8_t>(key_idx));
                compile_expr(prop.value.get(), &prop.key);
            }
            emit_opcode(OpCode::OpNewObject);
            emit_byte(static_cast<uint8_t>(obj_lit->properties.size()));
        }
    } else if (auto new_expr = dynamic_cast<const NewExpr*>(expr)) {
        compile_expr(new_expr->callee.get());
        bool has_spread = false;
        compile_call_args(new_expr->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpConstructSpread);
        } else {
            if (new_expr->args.size() > 255) {
                throw std::runtime_error("Too many constructor arguments (>255) are not supported by the bytecode compiler");
            }
            emit_opcode(OpCode::OpConstruct);
            emit_byte(static_cast<uint8_t>(new_expr->args.size()));
        }
    } else if (dynamic_cast<const YieldExpr*>(expr)) {
        throw std::runtime_error("Yield compiled via AST interpreter");
    } else if (auto cls_expr = dynamic_cast<const ClassExpr*>(expr)) {
        if (!cls_expr->cls) {
            throw std::runtime_error("Unsupported expression in bytecode compiler");
        }
        compile_class(*cls_expr->cls, name_hint, false, false);
    } else if (auto priv_in = dynamic_cast<const PrivateInExpr*>(expr)) {
        size_t disp_idx = m_function->chunk.add_constant(JsValue::make_string(priv_in->name));
        if (disp_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        compile_expr(priv_in->object.get());
        emit_resolve_load(priv_in->name);
        emit_opcode(OpCode::OpHasPrivate);
        emit_byte(static_cast<uint8_t>(disp_idx));
    } else if (auto super_call = dynamic_cast<const SuperCallExpr*>(expr)) {
        uint8_t state_is_local = 0, state_idx = 0, this_is_local = 0, this_idx = 0;
        emit_resolve_ref("%super_state", state_is_local, state_idx);
        emit_resolve_ref("this", this_is_local, this_idx);
        bool has_spread = false;
        compile_call_args(super_call->args, has_spread);
        if (!has_spread && super_call->args.size() >= 255) {
            throw std::runtime_error("Too many super() arguments (>254) are not supported by the bytecode compiler");
        }
        emit_opcode(OpCode::OpSuperCall);
        emit_byte(state_is_local);
        emit_byte(state_idx);
        emit_byte(this_is_local);
        emit_byte(this_idx);
        emit_byte(has_spread ? 255 : static_cast<uint8_t>(super_call->args.size()));
    } else if (auto fn_expr = dynamic_cast<const FunctionExpr*>(expr)) {
        emit_function_value(*fn_expr->fn, name_hint, /*is_function_expr=*/true);
    } else if (auto tle = dynamic_cast<const TemplateLiteralExpr*>(expr)) {
        size_t empty_idx = m_function->chunk.add_constant(JsValue::make_string(""));
        emit_opcode(OpCode::OpConstant);
        emit_byte(static_cast<uint8_t>(empty_idx));
        for (const auto& part : tle->parts) {
            compile_expr(part.get());
            emit_opcode(OpCode::OpAdd);
        }
    } else if (auto tte = dynamic_cast<const TaggedTemplateExpr*>(expr)) {
        if (tte->cooked.size() > 255 || tte->raw.size() > 255 || tte->expressions.size() + 1 > 255) {
            throw std::runtime_error("Tagged template with >255 parts or arguments is not supported by the bytecode compiler");
        }
        // ECMA-262 13.2.8: the tag runs first, then the substitutions are
        // evaluated left to right, and the tag is called with the template
        // object as its first argument. The object itself comes from the
        // realm's per-site cache through js_template_object_for — the same
        // helper the tree-walker's eval_tagged_template asks, keyed by this
        // expression's address, so both paths hand the tag one object per
        // site, frozen, with `raw` its own hidden frozen array.
        //
        // Stack: [receiver,] tag, the site key, then the strings array, then
        // the raw array, which OpTemplateObject folds into the cached
        // object.
        bool is_method_call = false;
        if (auto member = dynamic_cast<const MemberExpr*>(tte->tag.get())) {
            if (member->optional) throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
            is_method_call = true;
            compile_expr(member->object.get());
            emit_opcode(OpCode::OpDup);
            size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(member->property));
            if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            if (member->private_name) {
                emit_resolve_load(member->property);
                emit_opcode(OpCode::OpGetPrivate);
                emit_byte(static_cast<uint8_t>(prop_idx));
            } else {
                emit_opcode(OpCode::OpGetProperty);
                emit_byte(static_cast<uint8_t>(prop_idx));
            }
        } else if (auto idx_expr = dynamic_cast<const IndexExpr*>(tte->tag.get())) {
            if (idx_expr->optional) throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
            is_method_call = true;
            compile_expr(idx_expr->object.get());
            emit_opcode(OpCode::OpDup);
            compile_expr(idx_expr->index.get());
            emit_opcode(OpCode::OpGetIndex);
        } else if (auto sm = dynamic_cast<const SuperMemberExpr*>(tte->tag.get())) {
            is_method_call = true;
            emit_resolve_load("this");
            emit_resolve_load("%home");
            if (sm->computed) {
                compile_expr(sm->computed.get());
                emit_opcode(OpCode::OpGetSuper);
                emit_byte(1);
            } else {
                size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(sm->property));
                if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
                emit_opcode(OpCode::OpGetSuper);
                emit_byte(3);
                emit_byte(static_cast<uint8_t>(prop_idx));
            }
        } else if (auto id_tag = dynamic_cast<const IdentifierExpr*>(tte->tag.get())) {
            auto withs = intervening_withs(id_tag->name);
            if (!withs.empty()) {
                is_method_call = true;
                emit_with_chain_op(OpCode::OpResolveWithCall, id_tag->name, withs); // [base, callee, true] or [false]
                const size_t fallback = emit_jump(OpCode::OpJumpIfFalse);
                emit_opcode(OpCode::OpPop); // [base, callee]
                const size_t done = emit_jump(OpCode::OpJump);
                patch_jump(fallback);
                emit_opcode(OpCode::OpPop);
                emit_opcode(OpCode::OpUndefined);
                emit_static_id_read(id_tag->name, false); // [undefined, callee]
                patch_jump(done);
            } else {
                compile_expr(tte->tag.get());
            }
        } else {
            compile_expr(tte->tag.get());
        }
        const double text_key = static_cast<double>(reinterpret_cast<uintptr_t>(tte->source.get()));
        size_t text_idx = m_function->chunk.add_constant(JsValue::make_number(text_key));
        size_t offset_idx = m_function->chunk.add_constant(JsValue::make_number(tte->site_start));
        if (text_idx > 255 || offset_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpConstant);
        emit_byte(static_cast<uint8_t>(text_idx));
        emit_opcode(OpCode::OpConstant);
        emit_byte(static_cast<uint8_t>(offset_idx));
        for (size_t i = 0; i < tte->cooked.size(); ++i) {
            if (i < tte->cooked_invalid.size() && tte->cooked_invalid[i]) {
                emit_opcode(OpCode::OpUndefined);
            } else {
                emit_constant(JsValue::make_string(tte->cooked[i]));
            }
        }
        emit_opcode(OpCode::OpNewArray);
        emit_byte(static_cast<uint8_t>(tte->cooked.size()));
        for (const auto& s : tte->raw) {
            emit_constant(JsValue::make_string(s));
        }
        emit_opcode(OpCode::OpNewArray);
        emit_byte(static_cast<uint8_t>(tte->raw.size()));
        emit_opcode(OpCode::OpTemplateObject);
        for (const auto& e : tte->expressions) {
            compile_expr(e.get());
        }
        emit_opcode(is_method_call ? OpCode::OpCallMethod : OpCode::OpCall);
        emit_byte(static_cast<uint8_t>(tte->expressions.size() + 1));
    } else if (dynamic_cast<const NewTargetExpr*>(expr)) {
        int slot = resolve_local("%new.target");
        if (slot != -1) {
            emit_opcode(OpCode::OpGetLocal);
            emit_byte(static_cast<uint8_t>(slot));
        } else if (int upval = resolve_upvalue("%new.target"); upval != -1) {
            emit_opcode(OpCode::OpGetUpvalue);
            emit_byte(static_cast<uint8_t>(upval));
        } else {
            emit_opcode(OpCode::OpUndefined);
        }
    } else if (auto re = dynamic_cast<const RegexLiteralExpr*>(expr)) {
        size_t pat_idx = m_function->chunk.add_constant(JsValue::make_string(re->pattern));
        size_t flags_idx = m_function->chunk.add_constant(JsValue::make_string(re->flags));
        if (pat_idx > 255 || flags_idx > 255) {
            throw std::runtime_error("Too many constants in one chunk (>255)");
        }
        emit_opcode(OpCode::OpRegExp);
        emit_byte(static_cast<uint8_t>(pat_idx));
        emit_byte(static_cast<uint8_t>(flags_idx));
    } else if (auto imp = dynamic_cast<const ImportCallExpr*>(expr)) {
        // ECMA-262 §13.3.12: specifier is evaluated and coerced via ToString
        // before options are evaluated; keep specifier on the operand stack
        // as a GC root while options evaluate.
        compile_expr(imp->specifier.get());
        emit_opcode(OpCode::OpToString);
        const bool has_options = imp->options != nullptr;
        if (has_options) {
            compile_expr(imp->options.get());
        }
        emit_opcode(OpCode::OpImportCall);
        emit_byte(has_options ? 1 : 0);
    } else if (auto seq = dynamic_cast<const SequenceExpr*>(expr)) {
        if (seq->expressions.empty()) {
            emit_opcode(OpCode::OpUndefined);
        } else {
            for (size_t i = 0; i < seq->expressions.size(); ++i) {
                compile_expr(seq->expressions[i].get());
                if (i + 1 < seq->expressions.size()) {
                    emit_opcode(OpCode::OpPop);
                }
            }
        }
    } else {
        throw std::runtime_error("Unsupported expression in bytecode compiler");
    }
}

void BytecodeCompiler::emit_nullish_short_circuit(size_t pop_count,
                                                  std::vector<size_t>& short_circuit_jumps) {
    emit_opcode(OpCode::OpIsNullish);
    size_t not_nullish = emit_jump(OpCode::OpJumpIfFalse);
    emit_opcode(OpCode::OpPop); // pop boolean result
    for (size_t i = 0; i < pop_count; ++i) {
        emit_opcode(OpCode::OpPop);
    }
    short_circuit_jumps.push_back(emit_jump(OpCode::OpJump));
    patch_jump(not_nullish);
    emit_opcode(OpCode::OpPop); // pop boolean result
}

void BytecodeCompiler::compile_call_args(const std::vector<std::unique_ptr<Expr>>& args,
                                         bool& has_spread) {
    has_spread = std::any_of(args.begin(), args.end(),
        [](const auto& arg) { return arg && arg->kind == NodeKind::Spread; });
    if (has_spread) {
        emit_opcode(OpCode::OpNewArray);
        emit_byte(0);
        for (const auto& arg : args) {
            if (arg->kind == NodeKind::Spread) {
                compile_expr(static_cast<const SpreadExpr*>(arg.get())->argument.get());
                emit_opcode(OpCode::OpArraySpread);
            } else {
                compile_expr(arg.get());
                emit_opcode(OpCode::OpArrayPush);
            }
        }
    } else {
        for (const auto& arg : args) {
            compile_expr(arg.get());
        }
    }
}

void BytecodeCompiler::compile_call(const CallExpr* call, std::vector<size_t>* short_circuit_jumps) {
    if (call->optional && !short_circuit_jumps) {
        throw std::runtime_error("Optional calls are not supported by the bytecode compiler");
    }
    const auto* callee_name = dynamic_cast<const IdentifierExpr*>(call->callee.get());
    if ((m_is_function || m_scope_depth > 0 || m_array_catch_depth > 0 ||
         !m_function->global_lexicals.empty() || !m_with_scopes.empty()) &&
        !call->optional && callee_name && callee_name->name == "eval") {
        throw std::runtime_error("Direct eval in local scope is not supported by the bytecode compiler");
    }
    const bool has_spread_arg = std::any_of(call->args.begin(), call->args.end(),
        [](const auto& arg) { return arg && arg->kind == NodeKind::Spread; });
    if (!has_spread_arg && call->args.size() > 255) {
        throw std::runtime_error("Too many call arguments (>255) are not supported by the bytecode compiler");
    }

    if (auto member = dynamic_cast<const MemberExpr*>(call->callee.get())) {
        if (member->optional && !short_circuit_jumps) {
            throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
        }
        compile_in_chain(member->object.get(), short_circuit_jumps);
        if (member->optional) {
            emit_nullish_short_circuit(1, *short_circuit_jumps);
        }
        emit_opcode(OpCode::OpDup);
        size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(member->property));
        if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        if (member->private_name) {
            emit_resolve_load(member->property);
            emit_opcode(OpCode::OpGetPrivate);
            emit_byte(static_cast<uint8_t>(prop_idx));
        } else {
            emit_opcode(OpCode::OpGetProperty);
            emit_byte(static_cast<uint8_t>(prop_idx));
        }
        if (call->optional) {
            emit_nullish_short_circuit(2, *short_circuit_jumps);
        }
        bool has_spread = false;
        compile_call_args(call->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpCallMethodSpread);
        } else {
            emit_opcode(OpCode::OpCallMethod);
            emit_byte(static_cast<uint8_t>(call->args.size()));
        }
    } else if (auto idx_expr = dynamic_cast<const IndexExpr*>(call->callee.get())) {
        if (idx_expr->optional && !short_circuit_jumps) {
            throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
        }
        compile_in_chain(idx_expr->object.get(), short_circuit_jumps);
        if (idx_expr->optional) {
            emit_nullish_short_circuit(1, *short_circuit_jumps);
        }
        emit_opcode(OpCode::OpDup);
        compile_expr(idx_expr->index.get());
        emit_opcode(OpCode::OpGetIndex);
        if (call->optional) {
            emit_nullish_short_circuit(2, *short_circuit_jumps);
        }
        bool has_spread = false;
        compile_call_args(call->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpCallMethodSpread);
        } else {
            emit_opcode(OpCode::OpCallMethod);
            emit_byte(static_cast<uint8_t>(call->args.size()));
        }
    } else if (auto sm = dynamic_cast<const SuperMemberExpr*>(call->callee.get())) {
        emit_resolve_load("this");
        emit_resolve_load("%home");
        if (sm->computed) {
            compile_expr(sm->computed.get());
            emit_opcode(OpCode::OpGetSuper);
            emit_byte(1);
        } else {
            size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(sm->property));
            if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            emit_opcode(OpCode::OpGetSuper);
            emit_byte(3);
            emit_byte(static_cast<uint8_t>(prop_idx));
        }
        if (call->optional) {
            emit_nullish_short_circuit(2, *short_circuit_jumps);
        }
        bool has_spread = false;
        compile_call_args(call->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpCallMethodSpread);
        } else {
            emit_opcode(OpCode::OpCallMethod);
            emit_byte(static_cast<uint8_t>(call->args.size()));
        }
    } else if (callee_name && !intervening_withs(callee_name->name).empty()) {
        auto withs = intervening_withs(callee_name->name);
        emit_with_chain_op(OpCode::OpResolveWithCall, callee_name->name, withs); // [base, callee, true] or [false]
        const size_t fallback = emit_jump(OpCode::OpJumpIfFalse);
        emit_opcode(OpCode::OpPop); // [base, callee]
        const size_t done = emit_jump(OpCode::OpJump);
        patch_jump(fallback);
        emit_opcode(OpCode::OpPop);
        emit_opcode(OpCode::OpUndefined);
        emit_static_id_read(callee_name->name, false); // [undefined, callee]
        patch_jump(done);
        if (call->optional) {
            emit_nullish_short_circuit(2, *short_circuit_jumps);
        }
        bool has_spread = false;
        compile_call_args(call->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpCallMethodSpread);
        } else {
            emit_opcode(OpCode::OpCallMethod);
            emit_byte(static_cast<uint8_t>(call->args.size()));
        }
    } else {
        compile_in_chain(call->callee.get(), short_circuit_jumps);
        if (call->optional) {
            emit_nullish_short_circuit(1, *short_circuit_jumps);
        }
        bool has_spread = false;
        compile_call_args(call->args, has_spread);
        if (has_spread) {
            emit_opcode(OpCode::OpCallSpread);
        } else {
            emit_opcode(OpCode::OpCall);
            emit_byte(static_cast<uint8_t>(call->args.size()));
        }
    }
}

void BytecodeCompiler::compile_in_chain(const Expr* expr, std::vector<size_t>* short_circuit_jumps) {
    if (auto member = dynamic_cast<const MemberExpr*>(expr)) {
        if (member->optional && !short_circuit_jumps) {
            throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
        }
        compile_in_chain(member->object.get(), short_circuit_jumps);
        if (member->optional) {
            emit_nullish_short_circuit(1, *short_circuit_jumps);
        }
        size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(member->property));
        if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        if (member->private_name) {
            emit_resolve_load(member->property);
            emit_opcode(OpCode::OpGetPrivate);
            emit_byte(static_cast<uint8_t>(prop_idx));
        } else {
            emit_opcode(OpCode::OpGetProperty);
            emit_byte(static_cast<uint8_t>(prop_idx));
        }
    } else if (auto idx_expr = dynamic_cast<const IndexExpr*>(expr)) {
        if (idx_expr->optional && !short_circuit_jumps) {
            throw std::runtime_error("Optional chaining is not supported by the bytecode compiler");
        }
        compile_in_chain(idx_expr->object.get(), short_circuit_jumps);
        if (idx_expr->optional) {
            emit_nullish_short_circuit(1, *short_circuit_jumps);
        }
        compile_expr(idx_expr->index.get());
        emit_opcode(OpCode::OpGetIndex);
    } else if (auto sm = dynamic_cast<const SuperMemberExpr*>(expr)) {
        emit_resolve_load("this");
        emit_resolve_load("%home");
        if (sm->computed) {
            compile_expr(sm->computed.get());
            emit_opcode(OpCode::OpGetSuper);
            emit_byte(0);
        } else {
            size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(sm->property));
            if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
            emit_opcode(OpCode::OpGetSuper);
            emit_byte(2);
            emit_byte(static_cast<uint8_t>(prop_idx));
        }
    } else if (auto call = dynamic_cast<const CallExpr*>(expr)) {
        compile_call(call, short_circuit_jumps);
    } else {
        compile_expr(expr);
    }
}

void BytecodeCompiler::compile_optional_delete(const Expr* expr,
                                               std::vector<size_t>& short_circuit_jumps) {
    if (auto member = dynamic_cast<const MemberExpr*>(expr)) {
        if (member->private_name) {
            throw std::runtime_error("Private member delete is not supported by the bytecode compiler");
        }
        compile_in_chain(member->object.get(), &short_circuit_jumps);
        if (member->optional) {
            emit_nullish_short_circuit(1, short_circuit_jumps);
        }
        size_t prop_idx = m_function->chunk.add_constant(JsValue::make_string(member->property));
        if (prop_idx > 255) throw std::runtime_error("Too many constants in one chunk (>255)");
        emit_opcode(OpCode::OpDeleteProperty);
        emit_byte(static_cast<uint8_t>(prop_idx));
    } else if (auto idx_expr = dynamic_cast<const IndexExpr*>(expr)) {
        compile_in_chain(idx_expr->object.get(), &short_circuit_jumps);
        if (idx_expr->optional) {
            emit_nullish_short_circuit(1, short_circuit_jumps);
        }
        compile_expr(idx_expr->index.get());
        emit_opcode(OpCode::OpDeleteIndex);
    }
}

} // namespace litebird
