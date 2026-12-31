#pragma once

#include "litebird/js/Bytecode.hpp"
#include "litebird/js/JsParser.hpp"
#include <string>
#include <vector>
#include <memory>

namespace litebird {

struct Local {
    std::string name;
    int depth{-1};
    bool is_predeclared{false};
    bool is_const{false};
    bool is_captured{false};
    int with_depth{0};
};

struct UpvalueDesc {
    std::string name;
    uint8_t index{0};
    bool is_local{false};
    bool is_predeclared{false};
    bool is_const{false};
    bool is_self{false};
    int with_depth{0};
};

struct WithScope {
    int depth{0};
    bool is_local{false};
    uint8_t index{0};
    int scope_depth{0};
};

class BytecodeCompiler {
public:
    explicit BytecodeCompiler(std::shared_ptr<BytecodeFunction> function = nullptr);

    std::shared_ptr<BytecodeFunction> compile(const BlockStmt* program);
    /// Writes the script's empty completion (`undefined`) into the completion
    /// slot: what a loop, a switch, an `if` arm or a `try` leaves where it
    /// wrote nothing (ECMA-262 14.6.3, 14.7.4, 14.12.11, 14.15.3).
    void emit_empty_completion();
    /// Marks the current completion slot as settled (`completion_empty = false`)
    /// when a statement construct that owns its completion finishes normally
    /// or via break.
    void emit_settle_completion();

private:
    void compile_stmt(const Stmt* stmt);
    // Only a bare identifier operand of typeof may quietly miss a global.
    void compile_expr(const Expr* expr, const std::string* name_hint = nullptr,
                      bool quiet_unresolvable = false);
    void compile_in_chain(const Expr* expr, std::vector<size_t>* short_circuit_jumps);
    void emit_nullish_short_circuit(size_t pop_count, std::vector<size_t>& short_circuit_jumps);
    void compile_call_args(const std::vector<std::unique_ptr<Expr>>& args, bool& has_spread);
    void compile_call(const CallExpr* call, std::vector<size_t>* short_circuit_jumps);
    void compile_optional_delete(const Expr* expr, std::vector<size_t>& short_circuit_jumps);
    /// `switch (d) { … }` (ECMA-262 14.13): the discriminant is evaluated
    /// once, each clause's test is evaluated in source order until the first
    /// strict equality holds, and the body then runs from that clause to the
    /// end (fall-through), with a plain `break` leaving the switch. One block
    /// scope surrounds the whole switch, as in the tree-walker.
    void compile_switch(const SwitchStmt* stmt);
    void emit_resolve_load(const std::string& name);
    void emit_resolve_ref(const std::string& name, uint8_t& out_is_local, uint8_t& out_idx);
    void emit_super_ref(const SuperMemberExpr* sm);
    void compile_class(const ClassNode& cls, const std::string* name_hint,
                       bool has_stack_hint, bool name_from_definition);
    std::shared_ptr<BytecodeFunction> compile_field_initializer(
        const Expr* init_expr, const std::string* static_name_hint, bool has_stack_hint);
    static void require_simple_function(const FunctionNode& node);

    void begin_scope();
    void end_scope();

    void add_local(const std::string& name);
    /// Pre-allocates a lexical binding in TDZ at `m_scope_depth`.
    void add_predeclared_local(const std::string& name, bool is_const);
    /// Pre-allocates deduplicated lexical declarations in TDZ and hoists
    /// function declarations at the current scope depth.
    void instantiate_scope_lexicals(const std::vector<LexicalDecl>& lexicals,
                                    const std::vector<const FunctionDeclStmt*>& functions,
                                    size_t search_start);
    void emit_local_get(int slot, const std::string& name);
    void emit_local_set(int slot, const std::string& name);
    int add_upvalue(const std::string& name, uint8_t index, bool is_local,
                    bool is_predeclared, bool is_const, bool is_self, int with_depth = 0);
    int resolve_upvalue(const std::string& name);
    void emit_upvalue_get(int upval, const std::string& name);
    void emit_upvalue_set(int upval, const std::string& name);
    bool is_self_name(const std::string& name) const;
    void emit_self_write_noop_or_throw(const std::string& name);
    void emit_assign_identifier(const std::string& name);
    void inherit_withs(BytecodeCompiler* parent);
    int binding_with_depth(const std::string& name);
    std::vector<WithScope> intervening_withs(const std::string& name);
    size_t emit_with_chain_op(OpCode op, const std::string& name,
                              const std::vector<WithScope>& withs);
    void emit_static_id_read(const std::string& name, bool quiet_unresolvable);
    void emit_static_id_set(const std::string& name);
    void emit_identifier_read(const std::string& name, bool quiet_unresolvable);
    void emit_store_with_or_fallback(const std::string& name, size_t name_idx);
    void emit_read_with_or_fallback(const std::string& name, size_t name_idx);
    bool needs_pre_resolve_target(const Pattern& pattern);
    bool has_captured_local_from(size_t from_slot) const;
    void emit_close_upvalues_from(size_t from_slot);
    void emit_function_value(const FunctionNode& node, const std::string* name_hint = nullptr,
                             bool is_function_expr = false,
                             const ClassNode* class_owner = nullptr);
    /// Finds a function-scoped `var` slot at depth 0 for Annex B.3.3 updates.
    int resolve_var_local(const std::string& name) const;
    /// The BindingIdentifier case of a declarator: `var a = v`, including
    /// where the binding lives (a function's local slot, or the global
    /// object's property at the script level). Consumes the value on top of
    /// the stack exactly once.
    void compile_binding(const std::string& name, JsDeclKind kind);
    /// Dispatch on the shape of a binding target: a name, an array pattern,
    /// or an object pattern. Assignment targets (`a.b`) are refused here,
    /// loudly, rather than compiled wrongly.
    void compile_pattern(const Pattern& pattern, JsDeclKind kind);
    /// The BindingPattern case of a declarator: `var [a, b = 1, ...rest] = v`,
    /// recursively. The value is on top of the stack; it consumes it.
    void compile_array_binding(const Pattern& pattern, JsDeclKind kind);
    /// The ObjectBindingPattern case: `var { a, b: [c] = [1], ...rest } = v`,
    /// recursively. The value is on top of the stack; it consumes it.
    void compile_object_binding(const Pattern& pattern, JsDeclKind kind);
    /// Assignment destructuring (`[a, b.c] = v`, `({a: x[k]} = v)`, `for ([x] of it)`):
    /// consumes the value on top of the stack.
    void compile_assign_pattern(const Pattern& pattern);
    void compile_array_assign(const Pattern& pattern);
    void compile_object_assign(const Pattern& pattern);
    int push_assign_target(const Pattern& pattern);
    void store_assign_target(const Pattern& pattern);
    /// Records a local at `depth` rather than at the scope being compiled, for
    /// a `var` nested in a block: it belongs to the enclosing function.
    void add_local_at(const std::string& name, int depth);
    int resolve_local(const std::string& name);

    size_t emit_byte(uint8_t byte);
    size_t emit_opcode(OpCode op);
    /// Maps `+=`, `-=`, `*=`, `/=`, `%=` onto the matching arithmetic opcode.
    static OpCode compound_opcode(JsTokenType op);
    size_t emit_constant(JsValue value);
    size_t emit_jump(OpCode op);
    void patch_jump(size_t offset);
    void emit_loop(size_t loop_start);
    /// Fills in an already-emitted jump that goes backwards to `target`.
    void patch_back_jump(size_t at, size_t target);
    /// Fills in an already-emitted forward jump so that it lands on `target`,
    /// which may be earlier than the code written since.
    void patch_forward_jump(size_t at, size_t target);

    /// True when jumping to `m_loops[target]` from the current handler,
    /// catch, finalizer, or switch context preserves locals and handlers.
    bool can_jump_to_loop(size_t target, bool is_break) const;
    /// Unwinds active handlers above `m_loops[target]`, cleans up intervening
    /// locals, and emits the loop/switch `break` or `continue` jump.
    void emit_loop_jump(size_t target, bool is_break);

    /// One enclosing loop, for `break` and `continue`.
    ///
    /// A loop's exit jump is only known once its body is written, and a
    /// `break` inside the body has to jump to it -- so each `break` emits a
    /// jump whose target is filled in when the loop is finished. The same for
    /// `continue`, which jumps back to the loop's test (the update, in a
    /// `for`, where `continue` runs it first).
    struct Loop {
        size_t start{0};                   ///< the test's first instruction
        /// Where a `continue` goes. In a `while` the test is behind the body,
        /// so it is a backward jump; in a `for` and a `do`/`while` the update
        /// or the test is *after* the body, so it is a forward jump. Using the
        /// backward form for all three sent `continue` in a `for` off the end
        /// of the loop.
        bool continue_is_forward{false};
        std::vector<size_t> breaks;        ///< jumps out, patched when the loop ends
        std::vector<size_t> continues;     ///< jumps to the test/update
        /// A `switch` pushes a context so that a plain `break` jumps to the
        /// end of the switch. It is not a loop: an unlabelled `continue`
        /// inside a switch (ECMA-262 14.13.4.1) targets the enclosing loop,
        /// so a `continue` skips over this context.
        bool is_switch{false};
        bool is_for_of{false};
        size_t iteration_locals{0};  ///< stack locals present before this loop's body
        bool is_while{false};
        int handler_depth{0};        ///< active handlers when the loop was entered
        bool script_completion_safe{false}; ///< no expression completion in script body
        int finalizer_depth{0};      ///< active finalizers when the loop was entered
        int inlined_finalizer_depth{0};
        int catch_depth{0};          ///< active catch handlers when the loop was entered
        bool is_for_in{false};
        bool is_label{false};
        std::vector<std::string> labels;
        size_t unwinder_depth{0};
    };

    std::shared_ptr<BytecodeFunction> m_function;
    BytecodeCompiler* m_parent{nullptr};
    std::string m_self_expr_name;
    bool m_is_strict{false};
    std::vector<UpvalueDesc> m_upvalues;
    std::vector<Local> m_locals;
    int m_scope_depth{0};
    bool m_is_function{false};
    size_t m_body_var_start{1};
    int m_protected_depth{0};
    int m_catch_depth{0};
    // Direct eval cannot see VM destructuring catch lexical slots.
    int m_array_catch_depth{0};
    int m_finalizer_depth{0};
    // Inlined return finalizers run with a pending return value on the stack.
    int m_inlined_finalizer_depth{0};
    // Functions already hoisted on block, switch, function, or script entry.
    std::vector<const FunctionDeclStmt*> m_hoisted_functions;
    // Active runtime handlers, outermost first. A null body denotes catch.
    // Loop depth orders the handlers and iterator closes on a return.
    struct ReturnHandler {
        const BlockStmt* body{nullptr};
        size_t locals{0};
        int scope_depth{0};
        size_t loop_depth{0};
        int finalizer_depth{0};
        int inlined_finalizer_depth{0};
        int catch_depth{0};
        int array_catch_depth{0};
        size_t unwinder_depth{0};
        size_t with_scope_count{0};
        int with_depth{0};
    };
    std::vector<ReturnHandler> m_return_handlers;
    int m_outer_with_depth{0};
    int m_with_depth{0};
    std::vector<WithScope> m_with_scopes;
    struct CompletionUnwinder {
        enum class Kind { RestoreFrame, SettleTry };
        Kind kind{Kind::RestoreFrame};
        int saved_comp_slot{-1};
        int saved_empty_slot{-1};
    };
    std::vector<CompletionUnwinder> m_completion_unwinders;
    void emit_unwind_completions(size_t from_depth, size_t to_depth);
    int m_completion_slot{-1};
    int m_completion_empty_slot{-1};
    std::vector<std::string> m_pending_labels;
    std::vector<Loop> m_loops;
};

} // namespace litebird
