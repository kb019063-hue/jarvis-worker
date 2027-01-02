#include "litebird/js/JsParser.hpp"
#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/JsOps.hpp"
#include <algorithm>
#include <unordered_set>


namespace litebird {

// ---------------------------------------------------------------------------
// AST helpers
// ---------------------------------------------------------------------------

namespace {

/// `throw new ReferenceError("Invalid assignment target")` as a statement,
/// built by hand: the synthetic node of the call-target desugar below.
std::unique_ptr<ThrowStmt> make_invalid_call_target_throw_stmt() {
    std::vector<std::unique_ptr<Expr>> args;
    args.push_back(std::make_unique<LiteralExpr>(JsValue::make_string("Invalid assignment target")));
    auto thrown = std::make_unique<NewExpr>(std::make_unique<IdentifierExpr>("ReferenceError"),
                                            std::move(args));
    return std::make_unique<ThrowStmt>(std::move(thrown));
}

/// The same throw as an expression: `(() => { throw ...; })()`. An arrow's
/// parameters and `this` are never touched; the name `ReferenceError`
/// resolves in the scope the sugar sits in, so a script that shadows it
/// locally changes what is thrown -- the runtime form (§13.15.5, the
/// EvaluateCall tailPosition step) throws the intrinsic instead. No
/// pinned case shadows it.
std::unique_ptr<Expr> make_invalid_call_target_throw_expr() {
    auto fn = std::make_shared<FunctionNode>();
    fn->is_arrow = true;
    std::vector<std::unique_ptr<Stmt>> stmts;
    stmts.push_back(make_invalid_call_target_throw_stmt());
    fn->body = std::make_shared<BlockStmt>(std::move(stmts));
    auto fn_expr = std::make_unique<FunctionExpr>(std::move(fn));
    return std::make_unique<CallExpr>(std::move(fn_expr), std::vector<std::unique_ptr<Expr>>{});
}

/// A call used as an assignment target in sloppy code, desugared to
/// `call, (() => { throw ...; })()`. The pinned semantics (hosts that
/// support runtime errors for function call assignment targets) evaluate
/// the call expression exactly as written -- callee, this, arguments --
/// and then throw a ReferenceError before the right-hand side is evaluated
/// or the call's result is converted; the comma's second operand is that
/// throw, so the sequence never yields a value. Strict code keeps the
/// SyntaxError at the call sites below (IsStrict of the call expression
/// makes the target invalid outright). The runtime home of this rule is
/// the evaluator's assignment handling; the parser form is used because
/// it needs no evaluator change and keeps the observable order.
std::unique_ptr<Expr> wrap_call_assignment_target(std::unique_ptr<Expr> call) {
    std::vector<std::unique_ptr<Expr>> exprs;
    exprs.push_back(std::move(call));
    exprs.push_back(make_invalid_call_target_throw_expr());
    return std::make_unique<SequenceExpr>(std::move(exprs));
}

/// CoverCallExpressionAndAsyncArrowHead: a call (tagged templates are
/// call expressions too), as opposed to `new`, whose target stays invalid
/// in every mode.
bool is_call_expression(const Expr* expr) {
    return expr && (expr->kind == NodeKind::Call || expr->kind == NodeKind::TaggedTemplate);
}


/// Tokens that can appear as a `LabelIdentifier` (ECMA-262 §13.1), validated
/// later by `validate_identifier` against strict/generator/async/module rules.
bool is_label_token(JsTokenType t) {
    return t == JsTokenType::Identifier || t == JsTokenType::Yield ||
           t == JsTokenType::Await || t == JsTokenType::Let;
}

/// Tokens that can begin a `LexicalBinding` after `let` (ECMA-262 §14.3.1):
/// in sloppy mode `let` starts a `LexicalDeclaration` when followed by one of
/// these (even across a line terminator), and acts as an identifier otherwise.
bool is_let_binding_start(JsTokenType t) {
    return is_label_token(t) || t == JsTokenType::OpenBracket || t == JsTokenType::OpenBrace;
}

struct PendingNode {
    enum class Kind : uint8_t { Expr, Stmt, Pattern };
    Kind kind;
    void* node;
};

/// Nodes whose deletion was requested while another node on this thread was
/// being deleted. Points into the stack of the outermost ast_delete().
thread_local std::vector<PendingNode>* t_pending_nodes = nullptr;

void delete_now(const PendingNode& pending) {
    switch (pending.kind) {
        case PendingNode::Kind::Expr: delete static_cast<Expr*>(pending.node); break;
        case PendingNode::Kind::Stmt: delete static_cast<Stmt*>(pending.node); break;
        case PendingNode::Kind::Pattern: delete static_cast<Pattern*>(pending.node); break;
    }
}

void delete_iteratively(PendingNode first) noexcept {
    if (!first.node) return;
    if (t_pending_nodes) {
        // Inside another node's destructor: do not go deeper, queue it.
        t_pending_nodes->push_back(first);
        return;
    }
    std::vector<PendingNode> pending;
    t_pending_nodes = &pending;
    delete_now(first);                      // its children land in `pending`
    while (!pending.empty()) {
        PendingNode next = pending.back();
        pending.pop_back();
        delete_now(next);
    }
    t_pending_nodes = nullptr;
}

} // namespace

void ast_delete(Expr* node) noexcept { delete_iteratively({PendingNode::Kind::Expr, node}); }
void ast_delete(Stmt* node) noexcept { delete_iteratively({PendingNode::Kind::Stmt, node}); }
void ast_delete(Pattern* node) noexcept { delete_iteratively({PendingNode::Kind::Pattern, node}); }

void Pattern::collect_names(std::vector<std::string>& out) const {
    js_check_stack();
    switch (kind) {
        case Kind::Identifier:
            out.push_back(name);
            break;
        case Kind::Array:
        case Kind::Object:
            for (const auto& element : elements) {
                if (element.target) element.target->collect_names(out);
            }
            break;
        case Kind::Target:
            break;
    }
}

std::string js_function_source_text(const AstNode* node) {
    if (!node) return std::string();
    const std::string* source = nullptr;
    uint32_t start = 0;
    uint32_t end = 0;
    if (node->kind == NodeKind::FunctionNode) {
        auto* fn = static_cast<const FunctionNode*>(node);
        source = fn->source.get();
        start = fn->source_start;
        end = fn->source_end;
    } else if (node->kind == NodeKind::ClassNode) {
        auto* cls = static_cast<const ClassNode*>(node);
        source = cls->source.get();
        start = cls->source_start;
        end = cls->source_end;
    }
    if (!source || start >= end || end > source->size()) return std::string();
    return source->substr(start, end - start);
}

std::vector<std::string> FunctionNode::simple_param_names() const {
    std::vector<std::string> names;
    names.reserve(params.size());
    for (const auto& p : params) {
        names.push_back(p.target && p.target->kind == Pattern::Kind::Identifier ? p.target->name : std::string());
    }
    return names;
}

// ---------------------------------------------------------------------------
// Token plumbing
// ---------------------------------------------------------------------------

JsParser::JsParser(std::vector<JsToken> tokens, std::shared_ptr<const std::string> source,
                   JsParserContext context)
    : m_tokens(std::move(tokens)), m_source(std::move(source)), m_context(context) {
    if (m_tokens.empty() || m_tokens.back().type != JsTokenType::Eof) {
        JsToken eof;
        eof.type = JsTokenType::Eof;
        eof.line = m_tokens.empty() ? 1 : m_tokens.back().line;
        m_tokens.push_back(eof);
    }

    // Bracket matching, computed once, lets the parser tell `(a, b) => x` from
    // a parenthesised expression with a single look at the token after `)`.
    m_match.assign(m_tokens.size(), -1);
    std::vector<size_t> stack;
    for (size_t i = 0; i < m_tokens.size(); ++i) {
        switch (m_tokens[i].type) {
            case JsTokenType::OpenParen:
            case JsTokenType::OpenBracket:
            case JsTokenType::OpenBrace:
                stack.push_back(i);
                break;
            case JsTokenType::CloseParen:
            case JsTokenType::CloseBracket:
            case JsTokenType::CloseBrace:
                if (!stack.empty()) {
                    m_match[stack.back()] = static_cast<int>(i);
                    stack.pop_back();
                }
                break;
            default:
                break;
        }
    }
}

const JsToken& JsParser::peek(size_t offset) const {
    size_t index = m_current + offset;
    if (index >= m_tokens.size()) index = m_tokens.size() - 1;
    return m_tokens[index];
}

const JsToken& JsParser::previous() const {
    return m_tokens[m_current - 1];
}

bool JsParser::is_at_end() const {
    return peek().type == JsTokenType::Eof;
}

const JsToken& JsParser::advance() {
    if (!is_at_end()) m_current++;
    return previous();
}

bool JsParser::check(JsTokenType type) const {
    return peek().type == type;
}

bool JsParser::check_identifier(const char* text) const {
    return peek().type == JsTokenType::Identifier && !peek().has_escape && peek().text == text;
}

bool JsParser::match(JsTokenType type) {
    if (check(type) && type != JsTokenType::Eof) {
        advance();
        return true;
    }
    return false;
}

bool JsParser::match_identifier(const char* text) {
    if (check_identifier(text)) {
        advance();
        return true;
    }
    return false;
}

void JsParser::fail(const std::string& message) const {
    throw JsSyntaxError(message, peek().line);
}

void JsParser::fail_unexpected() const {
    if (is_at_end()) fail("Unexpected end of input");
    const JsToken& t = peek();
    switch (t.type) {
        case JsTokenType::Number: fail("Unexpected number");
        case JsTokenType::String: fail("Unexpected string");
        case JsTokenType::Identifier: fail("Unexpected identifier '" + t.text + "'");
        case JsTokenType::EscapedKeyword: fail("Keyword must not contain escaped characters");
        case JsTokenType::NoSubstitutionTemplate:
        case JsTokenType::TemplateHead:
        case JsTokenType::TemplateMiddle:
        case JsTokenType::TemplateTail: fail("Unexpected template string");
        default: fail("Unexpected token '" + t.text + "'");
    }
}

const JsToken& JsParser::consume(JsTokenType type, const std::string& err_msg) {
    if (check(type)) return advance();
    if (is_at_end()) fail("Unexpected end of input: " + err_msg);
    fail(err_msg);
}

// Automatic semicolon insertion (ECMA-262 12.10): a statement may end without
// a semicolon before `}`, at the end of input, or at a line break.
void JsParser::consume_semicolon() {
    if (match(JsTokenType::Semicolon)) return;
    if (check(JsTokenType::CloseBrace) || is_at_end() || peek().newline_before) return;
    fail_unexpected();
}

static bool is_strict_reserved_word(const std::string& name) {
    return name == "implements" || name == "interface" || name == "let" ||
           name == "package" || name == "private" || name == "protected" ||
           name == "public" || name == "static" || name == "yield";
}

bool JsParser::is_strict() const {
    return !m_functions.empty() && m_functions.back().strict;
}

void JsParser::validate_identifier(const std::string& name, bool strict_ctx) const {
    if (strict_ctx && is_strict_reserved_word(name)) {
        fail("Unexpected strict mode reserved word");
    }
    // ECMA-262 §12.7.2: `await` is a reserved word throughout a Module goal
    // (including nested non-async functions, arrows, methods, and class blocks).
    if (m_context.is_module && name == "await") {
        fail("Unexpected reserved word");
    }
    if (!m_functions.empty()) {
        const auto& ctx = m_functions.back();
        if ((ctx.is_generator || ctx.forbid_yield) && name == "yield") {
            fail("Unexpected reserved word");
        }
        if ((ctx.is_async || ctx.forbid_await) && name == "await") {
            fail("Unexpected reserved word");
        }
    }
}

void JsParser::validate_binding_identifier(const std::string& name, bool strict_ctx) const {
    validate_identifier(name, strict_ctx);
    if (strict_ctx && (name == "eval" || name == "arguments")) {
        fail("Unexpected eval or arguments in strict mode");
    }
}

std::string JsParser::consume_binding_identifier(const char* what) {
    if (check(JsTokenType::Identifier) || check(JsTokenType::Yield) ||
        check(JsTokenType::Await) || check(JsTokenType::Let)) {
        std::string name = advance().text;
        validate_binding_identifier(name, is_strict());
        return name;
    }
    if (is_at_end()) fail(std::string("Unexpected end of input: expected ") + what);
    fail(std::string("Unexpected token '") + peek().text + "': expected " + what);
}

bool JsParser::is_property_name_token() const {
    const JsToken& t = peek();
    return t.type == JsTokenType::Identifier || t.type == JsTokenType::String ||
           t.type == JsTokenType::Number || t.type == JsTokenType::OpenBracket ||
           t.type == JsTokenType::PrivateName || t.is_keyword;
}

void JsParser::clear_cover_error(const ObjectLiteralExpr* expr) {
    if (!expr || m_pending_cover_errors.empty()) return;
    m_pending_cover_errors.erase(
        std::remove_if(m_pending_cover_errors.begin(), m_pending_cover_errors.end(),
                       [expr](const PendingCoverError& entry) { return entry.expr == expr; }),
        m_pending_cover_errors.end());
}

namespace {

/// Parentheses, brackets and argument lists re-enable the `in` operator that a
/// `for (init; ...)` header switches off.
struct FlagScope {
    bool& flag;
    bool saved;
    FlagScope(bool& f, bool value) : flag(f), saved(f) { flag = value; }
    ~FlagScope() { flag = saved; }
};

bool is_directive_prologue_terminator(const JsToken& next) {
    if (next.type == JsTokenType::Semicolon || next.type == JsTokenType::CloseBrace ||
        next.type == JsTokenType::Eof) {
        return true;
    }
    if (!next.newline_before) return false;
    switch (next.type) {
        case JsTokenType::Dot:
        case JsTokenType::QuestionDot:
        case JsTokenType::OpenBracket:
        case JsTokenType::OpenParen:
        case JsTokenType::Comma:
        case JsTokenType::Question:
        case JsTokenType::NoSubstitutionTemplate:
        case JsTokenType::TemplateHead:
        case JsTokenType::In:
        case JsTokenType::InstanceOf:
            return false;
        case JsTokenType::Plus:
        case JsTokenType::Minus:
        case JsTokenType::Star:
        case JsTokenType::Slash:
        case JsTokenType::Percent:
        case JsTokenType::Power:
        case JsTokenType::EqualEqual:
        case JsTokenType::NotEqual:
        case JsTokenType::StrictEqual:
        case JsTokenType::StrictNotEqual:
        case JsTokenType::Less:
        case JsTokenType::LessEqual:
        case JsTokenType::Greater:
        case JsTokenType::GreaterEqual:
        case JsTokenType::ShiftLeft:
        case JsTokenType::ShiftRight:
        case JsTokenType::ShiftRightUnsigned:
        case JsTokenType::Amp:
        case JsTokenType::Pipe:
        case JsTokenType::Caret:
        case JsTokenType::AmpAmp:
        case JsTokenType::PipePipe:
        case JsTokenType::Nullish:
            return false;
        default:
            return true;
    }
}

} // namespace

// ---------------------------------------------------------------------------
// Program and statements
// ---------------------------------------------------------------------------

static bool pattern_contains_expression(const Pattern& pat) {
    for (const auto& el : pat.elements) {
        if (el.default_value || el.computed_key) return true;
        if (el.target && pattern_contains_expression(*el.target)) return true;
    }
    return false;
}

namespace {

void collect_annex_b_stmt(Stmt* stmt, std::vector<std::string>& blocking,
                          std::vector<std::string>& out_names, bool top_level) {
    if (!stmt) return;
    js_check_stack();
    auto is_blocked = [&](const std::string& name) {
        return std::find(blocking.begin(), blocking.end(), name) != blocking.end();
    };
    auto add_unique = [&](const std::string& name) {
        if (std::find(out_names.begin(), out_names.end(), name) == out_names.end()) {
            out_names.push_back(name);
        }
    };
    auto visit_scoped = [&](const std::vector<const FunctionDeclStmt*>& fns,
                            const std::vector<LexicalDecl>& lexicals,
                            auto&& visit_children) {
        const size_t saved = blocking.size();
        if (!top_level) {
            for (const FunctionDeclStmt* cfn : fns) {
                auto* fn_decl = const_cast<FunctionDeclStmt*>(cfn);
                if (!fn_decl || !fn_decl->fn || fn_decl->fn->name.empty() ||
                    fn_decl->fn->is_async || fn_decl->fn->is_generator) {
                    continue;
                }
                const std::string& name = fn_decl->fn->name;
                if (is_blocked(name)) continue;
                bool own_clash = false;
                for (const auto& lex : lexicals) {
                    if (lex.name == name) {
                        own_clash = true;
                        break;
                    }
                }
                if (!own_clash) {
                    for (const FunctionDeclStmt* other : fns) {
                        if (other && other->fn && other->fn->name == name &&
                            (other->fn->is_async || other->fn->is_generator)) {
                            own_clash = true;
                            break;
                        }
                    }
                }
                if (own_clash) continue;
                fn_decl->annex_b_hoist = true;
                add_unique(name);
            }
            // An enclosing block's function declaration does not block a
            // nested one: replacing either with `var F` conflicts with no
            // lexical, so both are eligible and the inner block's install,
            // which runs later, is the value the function scope keeps (row
            // 93: two nested blocks of one name answer 2, not 1).
        }
        for (const auto& lex : lexicals) blocking.push_back(lex.name);
        visit_children();
        blocking.resize(saved);
    };

    switch (stmt->kind) {
        case NodeKind::Block: {
            auto* block = static_cast<BlockStmt*>(stmt);
            visit_scoped(block->functions, block->lexical_decls, [&] {
                for (const auto& child : block->statements) {
                    collect_annex_b_stmt(child.get(), blocking, out_names, false);
                }
            });
            break;
        }
        case NodeKind::Switch: {
            auto* sw = static_cast<SwitchStmt*>(stmt);
            visit_scoped(sw->functions, sw->lexical_decls, [&] {
                for (const auto& clause : sw->cases) {
                    for (const auto& child : clause.statements) {
                        collect_annex_b_stmt(child.get(), blocking, out_names, false);
                    }
                }
            });
            break;
        }
        case NodeKind::If: {
            auto* branch = static_cast<IfStmt*>(stmt);
            collect_annex_b_stmt(branch->then_branch.get(), blocking, out_names, false);
            collect_annex_b_stmt(branch->else_branch.get(), blocking, out_names, false);
            break;
        }
        case NodeKind::While:
            collect_annex_b_stmt(static_cast<WhileStmt*>(stmt)->body.get(), blocking, out_names, false);
            break;
        case NodeKind::DoWhile:
            collect_annex_b_stmt(static_cast<DoWhileStmt*>(stmt)->body.get(), blocking, out_names, false);
            break;
        case NodeKind::With:
            collect_annex_b_stmt(static_cast<WithStmt*>(stmt)->body.get(), blocking, out_names, false);
            break;
        case NodeKind::Labeled:
            collect_annex_b_stmt(static_cast<LabeledStmt*>(stmt)->body.get(), blocking, out_names, false);
            break;
        case NodeKind::For: {
            auto* loop = static_cast<ForStmt*>(stmt);
            const size_t saved = blocking.size();
            if (loop->init && loop->init->kind == NodeKind::VarDecl) {
                auto* decl = static_cast<VarDeclStmt*>(loop->init.get());
                if (decl->kind != JsDeclKind::Var) {
                    for (const auto& d : decl->decls) {
                        if (d.target) d.target->collect_names(blocking);
                    }
                }
            }
            collect_annex_b_stmt(loop->body.get(), blocking, out_names, false);
            blocking.resize(saved);
            break;
        }
        case NodeKind::ForEach: {
            auto* loop = static_cast<ForEachStmt*>(stmt);
            const size_t saved = blocking.size();
            if (loop->declares && loop->decl_kind != JsDeclKind::Var && loop->target) {
                loop->target->collect_names(blocking);
            }
            collect_annex_b_stmt(loop->body.get(), blocking, out_names, false);
            blocking.resize(saved);
            break;
        }
        case NodeKind::Try: {
            auto* attempt = static_cast<TryStmt*>(stmt);
            collect_annex_b_stmt(attempt->block.get(), blocking, out_names, false);
            if (attempt->handler) {
                const size_t saved = blocking.size();
                // Simple identifier catch parameters do not block Annex B.3.3
                // hoisting (Annex B.3.5 allows `catch (e) { { var e; } }`),
                // while destructuring catch parameters are ordinary lexicals.
                if (attempt->param && attempt->param->kind != Pattern::Kind::Identifier) {
                    attempt->param->collect_names(blocking);
                }
                collect_annex_b_stmt(attempt->handler.get(), blocking, out_names, false);
                blocking.resize(saved);
            }
            collect_annex_b_stmt(attempt->finalizer.get(), blocking, out_names, false);
            break;
        }
        default:
            break;
    }
}

void collect_annex_b_for_program(Program& program) {
    std::vector<std::string> blocking;
    collect_annex_b_stmt(&program, blocking, program.annex_b_var_names, /*top_level=*/true);
}

void collect_annex_b_for_function(FunctionNode& fn) {
    if (!fn.body) return;
    std::vector<std::string> blocking;
    // A parameter named `arguments` blocks a block-level `function
    // arguments` (the parameter binding is the one the replacement `var`
    // would write); nothing else does — with no such parameter the block's
    // function installs and replaces the arguments object, which is what
    // Chromium and Node answer (row 93: `typeof arguments` is
    // "function", not "object").
    for (const auto& p : fn.params) {
        if (p.target) p.target->collect_names(blocking);
    }
    collect_annex_b_stmt(fn.body.get(), blocking, fn.var_names, /*top_level=*/true);
}

} // namespace

std::unique_ptr<Program> JsParser::parse_program() {
    auto program = std::make_unique<Program>();
    m_has_top_level_await = false;
    FunctionContext ctx;
    ctx.var_names = &program->var_names;
    ctx.strict = m_context.strict || m_context.is_module;
    ctx.is_async = m_context.is_module;
    ctx.forbid_await = m_context.is_module;
    ctx.allow_super_property = m_context.allow_super_property;
    ctx.allow_super_call = m_context.allow_super_call;
    ctx.allow_new_target = m_context.allow_new_target;
    ctx.forbid_arguments = m_context.forbid_arguments;
    m_functions.push_back(ctx);
    m_blocks.push_back(program.get());
    m_scope_names.emplace_back();
    m_scope_names.back().is_function_body = true;
    parse_statement_list(*program, false);
    check_scope_bindings(*program, /*function_body=*/true, nullptr);
    m_scope_names.pop_back();
    program->is_strict = m_functions.back().strict;
    program->has_top_level_await = m_has_top_level_await;
    m_blocks.pop_back();
    m_functions.pop_back();
    if (!m_pending_cover_errors.empty()) {
        throw JsSyntaxError(m_pending_cover_errors.front().message, m_pending_cover_errors.front().line);
    }
    if (!program->is_strict && !m_context.is_module) {
        collect_annex_b_for_program(*program);
    }
    return program;
}

bool JsParser::parse_statement_list(BlockStmt& block, bool until_close_brace) {
    // Directive prologue: "use strict" must be known before the body is parsed,
    // because nested functions inherit it.
    bool saw_use_strict = false;
    for (size_t k = 0; peek(k).type == JsTokenType::String; ) {
        const JsToken& tok = peek(k);
        const JsToken& next = peek(k + 1);
        if (!is_directive_prologue_terminator(next)) break;
        if (tok.text == "use strict" && (tok.end == tok.start || tok.end - tok.start == 12)) {
            saw_use_strict = true;
        }
        if (next.type == JsTokenType::Semicolon) k += 2;
        else if (next.type == JsTokenType::CloseBrace || next.type == JsTokenType::Eof) break;
        else k += 1;
    }
    if (saw_use_strict) m_functions.back().strict = true;

    while (!is_at_end() && !(until_close_brace && check(JsTokenType::CloseBrace))) {
        auto stmt = parse_declaration_or_statement();
        if (stmt) block.statements.push_back(std::move(stmt));
    }
    return saw_use_strict;
}

// The parser descends once per level of nesting in the source. Each function
// that can reach itself again checks how much native stack is left first, so
// that `((((...` or ten thousand nested blocks end in a RangeError the way
// they do in other engines, not in a dead process.
std::unique_ptr<Stmt> JsParser::parse_declaration_or_statement() {
    js_check_stack();
    const int line = peek().line;
    std::unique_ptr<Stmt> result;
    switch (peek().type) {
        case JsTokenType::Var: {
            advance();
            auto decl = parse_var_declaration(JsDeclKind::Var, false);
            consume_semicolon();
            result = std::move(decl);
            break;
        }
        case JsTokenType::Let:
            if (!is_strict() && !is_let_binding_start(peek(1).type)) {
                // Sloppy-mode `let` as identifier or label (`let = 1;`, `let;`, `let: ...`).
                if (peek(1).type == JsTokenType::Colon) {
                    goto parse_labeled;
                }
                result = parse_statement();
                break;
            }
            [[fallthrough]];
        case JsTokenType::Const: {
            JsDeclKind kind = advance().type == JsTokenType::Const ? JsDeclKind::Const : JsDeclKind::Let;
            auto decl = parse_var_declaration(kind, false);
            consume_semicolon();
            m_blocks.back()->has_lexical = true;
            std::vector<std::string> names;
            for (const auto& d : decl->decls) {
                if (d.target) d.target->collect_names(names);
            }
            for (auto& name : names) {
                m_blocks.back()->lexical_decls.push_back(LexicalDecl{std::move(name), kind == JsDeclKind::Const});
            }
            result = std::move(decl);
            break;
        }
        case JsTokenType::Function: {
            advance();
            auto decl = std::make_unique<FunctionDeclStmt>(parse_function(false, true));
            m_blocks.back()->functions.push_back(decl.get());
            m_blocks.back()->has_lexical = true;
            result = std::move(decl);
            break;
        }
        case JsTokenType::Class:
        case JsTokenType::At: {
            // A decorated class declaration: the decorators come first, then
            // `class` is owed; anything else after the list is an error.
            const size_t first_token = m_current;
            std::vector<std::shared_ptr<Expr>> decorators;
            if (check(JsTokenType::At)) decorators = parse_decorator_list();
            consume(JsTokenType::Class, "Expected 'class' after the decorator list.");
            auto decl = std::make_unique<ClassDeclStmt>(
                parse_class(true, std::move(decorators), first_token));
            m_blocks.back()->has_lexical = true;
            if (!decl->cls->name.empty()) {
                m_blocks.back()->lexical_decls.push_back(LexicalDecl{decl->cls->name, false});
            }
            result = std::move(decl);
            break;
        }
        case JsTokenType::Yield:
        case JsTokenType::Await:
        case JsTokenType::Identifier: {
            if (peek().type == JsTokenType::Identifier &&
                check_identifier("async") && peek(1).type == JsTokenType::Function && !peek(1).newline_before) {
                advance();
                advance();
                auto decl = std::make_unique<FunctionDeclStmt>(parse_function(true, true));
                m_blocks.back()->functions.push_back(decl.get());
                m_blocks.back()->has_lexical = true;
                result = std::move(decl);
                break;
            }
            if (peek(1).type == JsTokenType::Colon) {
            parse_labeled:;
                std::string label = advance().text;
                validate_identifier(label, is_strict());
                advance();
                const auto& active_labels = m_functions.back().labels;
                for (const auto& entry : active_labels) {
                    if (entry.name == label) fail("Label '" + label + "' has already been declared");
                }
                size_t look = 0;
                while (is_label_token(peek(look).type) && peek(look + 1).type == JsTokenType::Colon) {
                    look += 2;
                }
                const JsTokenType target_tok = peek(look).type;
                const bool is_iteration = target_tok == JsTokenType::While ||
                                          target_tok == JsTokenType::Do ||
                                          target_tok == JsTokenType::For;
                LabelScope label_guard(m_functions, label, is_iteration);
                // A label takes a LabelledItem: an async or generator
                // function, a class, `const`, and `let [` are refused in both
                // modes, and a plain `function` in strict mode (sloppy takes
                // it per Annex B.3.5). Any other `let` is an identifier here
                // — `lbl: let` plus ASI — and parses as a statement.
                std::unique_ptr<Stmt> body;
                auto [label_target, label_labels] = classify_body_target();
                switch (label_target) {
                    case BodyTarget::AsyncFunction:
                        fail("Async function declaration cannot be labelled");
                    case BodyTarget::GeneratorFunction:
                        fail("Generator function declaration cannot be labelled");
                    case BodyTarget::Class:
                        fail("Class declaration cannot be labelled");
                    case BodyTarget::Lexical:
                        fail("Lexical declaration cannot be labelled");
                    case BodyTarget::Function:
                        if (is_strict()) fail("Function declaration cannot be labelled in strict mode");
                        body = parse_declaration_or_statement();
                        break;
                    case BodyTarget::LetIdentifier:
                        body = label_labels == 0 ? parse_statement() : parse_declaration_or_statement();
                        break;
                    case BodyTarget::Other:
                        body = parse_declaration_or_statement();
                        break;
                }
                result = std::make_unique<LabeledStmt>(std::move(label), std::move(body));
                break;
            }
            result = parse_statement();
            break;
        }
        default:
            result = parse_statement();
            break;
    }
    if (result) result->line = line;
    return result;
}

std::unique_ptr<Stmt> JsParser::parse_statement() {
    js_check_stack();
    switch (peek().type) {
        case JsTokenType::OpenBrace:
            advance();
            return parse_block();
        case JsTokenType::Semicolon:
            advance();
            return std::make_unique<EmptyStmt>();
        case JsTokenType::If:
            advance();
            return parse_if_statement();
        case JsTokenType::While:
            advance();
            return parse_while_statement();
        case JsTokenType::Do:
            advance();
            return parse_do_while_statement();
        case JsTokenType::For:
            advance();
            return parse_for_statement();
        case JsTokenType::Switch:
            advance();
            return parse_switch_statement();
        case JsTokenType::Try:
            advance();
            return parse_try_statement();
        case JsTokenType::Return:
            advance();
            return parse_return_statement();
        case JsTokenType::Break:
        case JsTokenType::Continue: {
            bool is_break = advance().type == JsTokenType::Break;
            std::string label;
            if ((check(JsTokenType::Identifier) || check(JsTokenType::Yield) ||
                 check(JsTokenType::Await) || check(JsTokenType::Let)) && !peek().newline_before) {
                label = advance().text;
                validate_identifier(label, is_strict());
            }
            const auto& ctx = m_functions.back();
            if (label.empty()) {
                if (is_break) {
                    if (ctx.loop_depth == 0 && ctx.switch_depth == 0) fail("Illegal break statement");
                } else {
                    if (ctx.loop_depth == 0) fail("Illegal continue statement: no surrounding iteration statement");
                }
            } else {
                const LabelInfo* target = nullptr;
                for (auto it = ctx.labels.rbegin(); it != ctx.labels.rend(); ++it) {
                    if (it->name == label) {
                        target = &*it;
                        break;
                    }
                }
                if (!target) fail("Undefined label '" + label + "'");
                if (!is_break && !target->is_iteration) {
                    fail("Illegal continue statement: '" + label + "' does not denote an iteration statement");
                }
            }
            consume_semicolon();
            if (is_break) return std::make_unique<BreakStmt>(std::move(label));
            return std::make_unique<ContinueStmt>(std::move(label));
        }
        case JsTokenType::Throw: {
            advance();
            if (peek().newline_before) fail("Illegal newline after throw");
            auto argument = parse_expression();
            consume_semicolon();
            return std::make_unique<ThrowStmt>(std::move(argument));
        }
        case JsTokenType::Debugger:
            advance();
            consume_semicolon();
            return std::make_unique<EmptyStmt>();
        case JsTokenType::Import:
            // `import(...)` is an Import Call (§13.3.12) and is an expression,
            // not a declaration: the check for an opening parenthesis is what
            // the grammar looks for, and the parenthesis may come after a line
            // break. `import.meta` and a module's `import x from` are not.
            if (peek(1).type == JsTokenType::OpenParen) break;
            fail("import and export are only valid in modules, which are not supported");
        case JsTokenType::Export:
            fail("import and export are only valid in modules, which are not supported");
        case JsTokenType::With:
            advance();
            return parse_with_statement();
        default:
            break;
    }

    auto expr = parse_expression();
    consume_semicolon();
    return std::make_unique<ExprStmt>(std::move(expr));
}

/// §14.2.1 and §14.1.2, checked when a scope is complete.
///
/// A scope's `LexicallyDeclaredNames` may not repeat (§14.2.1: "It is a Syntax
/// Error if the LexicallyDeclaredNames of StatementList contains any duplicate
/// entries"), and a `var` written anywhere inside the scope may not name one of
/// them (§14.2.1, and §14.1.2 for a function body):
///
///     { let a; let a; }                     duplicate
///     { let a; var a; }                     var against the block's own lexical
///     { let a; { var a; } }                 ... or against an enclosing block's
///     function f() { let a; var a; }        ... or the function body's
///     function f() { var a; let a; }        the same, written the other way
///     { var a; { let a; } }                 legal: different scopes
///
/// `function_body` is what tells a function body from a block: a function
/// declaration there is a `var` (Annex B), so it is not a lexical name and does
/// not clash with one, while in a block it is lexical and does.
void JsParser::check_scope_bindings(const BlockStmt& block, bool function_body,
                                    const Pattern* catch_param) {
    ScopeNames& scope = m_scope_names.back();

    // The scope's own lexical names: let/const/class, a block's functions, and
    // a catch clause's parameter, which share one scope with its body.
    std::vector<std::string> lexical;
    for (const auto& decl : block.lexical_decls) lexical.push_back(decl.name);
    if (!function_body) {
        for (const FunctionDeclStmt* fn : block.functions) {
            if (fn && fn->fn && !fn->fn->name.empty()) lexical.push_back(fn->fn->name);
        }
    } else {
        // In a function body (or a script) a function declaration is a `var`
        // name, not a lexical one (Annex B), so it clashes with a `let` of the
        // same name in either order — `function f(){ let e; function e(){} }`
        // and `function f(){ function e(){} let e; }` are both SyntaxErrors —
        // but two function declarations of one name are not.
        for (const FunctionDeclStmt* fn : block.functions) {
            if (!fn || !fn->fn || fn->fn->name.empty()) continue;
            const std::string& name = fn->fn->name;
            for (const auto& decl : block.lexical_decls) {
                if (decl.name == name) fail("Identifier '" + name + "' has already been declared");
            }
        }
    }
    // A catch clause's parameter shares the body's scope for *duplicate* names
    // (`catch(e){ let e; }` is an error) but not for `var` ones
    // (`catch(e){ var e; }` is legal, Annex B). It is kept in its own list so
    // the two comparisons can treat it differently.
    //
    // Annex B's exemption is only for a simple identifier: a destructuring
    // parameter is a real lexical binding, so `catch([a]){ var a; }` is a
    // SyntaxError where `catch(e){ var e; }` is not.
    std::vector<std::string> catch_names;
    if (catch_param) {
        catch_param->collect_names(catch_names);
        for (const auto& name : catch_names) lexical.push_back(name);
    }
    const bool simple_catch_param =
        catch_param && catch_param->kind == Pattern::Kind::Identifier;

    for (size_t i = 0; i < lexical.size(); ++i) {
        for (size_t j = 0; j < i; ++j) {
            if (lexical[i] != lexical[j]) continue;
            // Two function declarations of one name are one binding in sloppy
            // code, where the later wins (§14.2.1's Annex B note); in strict
            // code they are two lexical names and a SyntaxError.
            if (!function_body && !is_strict() && is_block_function(block, lexical[i])) continue;
            fail("Identifier '" + lexical[i] + "' has already been declared");
        }
    }
    // A scope that was pre-filled (a `for (let x of …)` head, which has no Block
    // of its own) keeps the names it already holds.
    for (const auto& name : scope.lexical) {
        if (std::find(lexical.begin(), lexical.end(), name) == lexical.end()) lexical.push_back(name);
    }
    scope.lexical = lexical;

    // `var` against the scope's own lexical names, whichever order they came in.
    // The catch parameter is not one of them for this question.
    for (const std::string& name : scope.vars) {
        for (const std::string& owned : lexical) {
            if (name != owned) continue;
            if (simple_catch_param &&
                std::find(catch_names.begin(), catch_names.end(), owned) != catch_names.end()) {
                continue;
            }
            fail("Identifier '" + name + "' has already been declared");
        }
    }
    // ... and every `var` written anywhere inside this scope, however deep,
    // against its own lexical names. This is the whole of §14.2.1's question —
    // "VarDeclaredNames of StatementList" is every `var` in the subtree — and it
    // has to be asked *here*, when the scope closes, because until then its own
    // `lexical` list is not complete: `{ let a; { var a; } }` sees the inner
    // block close before the outer `let` has been parsed.
    for (const std::string& name : scope.nested_vars) {
        for (const std::string& owned : scope.lexical) {
            if (name != owned) continue;
            // A simple identifier catch parameter is left out of this comparison:
            // `catch(e){ var e; }` is legal (Annex B), while `catch(e){ let e; }`
            // was caught above and `catch([e]){ var e; }` is not exempt.
            if (simple_catch_param &&
                std::find(catch_names.begin(), catch_names.end(), owned) != catch_names.end()) {
                continue;
            }
            fail("Identifier '" + name + "' has already been declared");
        }
    }
}

/// Whether `name` is declared as a *plain* function twice or more in this
/// block: the one case Annex B.3.2 makes legal in sloppy code, where the
/// later wins. An async function, a generator, and an async generator are
/// lexical names there whatever the mode (§14.2.1), so any pair with one of
/// them in it is a duplicate.
bool JsParser::is_block_function(const BlockStmt& block, const std::string& name) const {
    size_t count = 0;
    for (const FunctionDeclStmt* fn : block.functions) {
        if (!fn || !fn->fn || fn->fn->name != name) continue;
        if (fn->fn->is_async || fn->fn->is_generator) return false;
        ++count;
    }
    if (count < 2) return false;
    for (const auto& decl : block.lexical_decls) {
        if (decl.name == name) return false;   // a let/const/class of that name is there too
    }
    return true;
}

/// A `var` written anywhere inside the scope being parsed belongs to the
/// enclosing function, and every scope between the two has to know about it, or
/// `{ let a; { var a; } }` would pass. The name is recorded on the way down
/// because by the time the block closes its own statement list is being
/// discarded.
void JsParser::note_nested_var(const std::string& name) {
    // The `var` belongs to the innermost function body, and to every block
    // between it and here — but not to any scope outside that function:
    // `function f(){ for (var i = 0;;) {} } let i;` is two different bindings.
    for (auto it = m_scope_names.rbegin(); it != m_scope_names.rend(); ++it) {
        if (std::find(it->nested_vars.begin(), it->nested_vars.end(), name) == it->nested_vars.end()) {
            it->nested_vars.push_back(name);
        }
        if (it->is_function_body) break;
    }
    if (!m_scope_names.empty()) {
        auto& own = m_scope_names.back().vars;
        if (std::find(own.begin(), own.end(), name) == own.end()) own.push_back(name);
    }
}

void JsParser::declare_var_names(const Pattern& pattern) {
    std::vector<std::string> names;
    pattern.collect_names(names);
    for (const auto& name : names) note_nested_var(name);
    auto* target = m_functions.back().var_names;
    if (!target) return;
    for (auto& name : names) {
        if (std::find(target->begin(), target->end(), name) == target->end()) target->push_back(std::move(name));
    }
}

std::unique_ptr<VarDeclStmt> JsParser::parse_var_declaration(JsDeclKind kind, bool no_in) {
    auto decl = std::make_unique<VarDeclStmt>(kind);
    // A lexical declaration's names are all in one scope (§14.3.1.1), so they
    // may not repeat within it: `let a, a;` and `for (let a, a;;)` are both
    // SyntaxErrors. A `var` declaration may repeat a name freely.
    std::vector<std::string> lexical_seen;
    do {
        VarDeclarator d;
        d.target = parse_binding_pattern();
        if (match(JsTokenType::Equal)) {
            FlagScope scope(m_no_in, no_in);
            d.init = parse_assignment();
        } else if (d.target->kind != Pattern::Kind::Identifier && !no_in) {
            fail("Missing initializer in destructuring declaration");
        } else if (kind == JsDeclKind::Const && !no_in) {
            fail("Missing initializer in const declaration");
        }
        if (kind == JsDeclKind::Var) {
            declare_var_names(*d.target);
        } else {
            std::vector<std::string> names;
            d.target->collect_names(names);
            for (const auto& name : names) {
                if (name == "let") fail("let is disallowed as a lexically bound name");
                if (std::find(lexical_seen.begin(), lexical_seen.end(), name) != lexical_seen.end()) {
                    fail("Identifier '" + name + "' has already been declared");
                }
                lexical_seen.push_back(name);
            }
        }
        decl->decls.push_back(std::move(d));
    } while (match(JsTokenType::Comma));
    return decl;
}

/// What follows in a body-or-label position, seen through `name :` labels.
/// A body takes a Statement and a label a LabelledItem, and neither goal
/// includes a declaration, so `function`, `class` and `const` are declarations
/// wherever they stand — but `let` is one only before `[`: the
/// ExpressionStatement lookahead excludes `let [` whatever the newline, while
/// any other `let` is the identifier, with ASI doing the rest (`if (x) let`
/// then a newline and `y = 1` is the body `let;` and a second statement).
/// Only `Identifier` labels are looked through; `let`, `yield` and `await`
/// never became labels in this parser, and still do not.
std::pair<JsParser::BodyTarget, size_t> JsParser::classify_body_target() {
    size_t look = 0;
    while (is_label_token(peek(look).type) && peek(look + 1).type == JsTokenType::Colon) {
        look += 2;
    }
    const size_t labels = look / 2;
    const JsTokenType target = peek(look).type;
    if (target == JsTokenType::Function) {
        if (peek(look + 1).type == JsTokenType::Star) return {BodyTarget::GeneratorFunction, labels};
        return {BodyTarget::Function, labels};
    }
    if (target == JsTokenType::Identifier && peek(look).text == "async" && !peek(look).has_escape &&
        peek(look + 1).type == JsTokenType::Function && !peek(look + 1).newline_before) {
        return {BodyTarget::AsyncFunction, labels};
    }
    if (target == JsTokenType::Class) return {BodyTarget::Class, labels};
    if (target == JsTokenType::Const) return {BodyTarget::Lexical, labels};
    if (target == JsTokenType::Let) {
        if (peek(look + 1).type == JsTokenType::OpenBracket) return {BodyTarget::Lexical, labels};
        return {BodyTarget::LetIdentifier, labels};
    }
    return {BodyTarget::Other, labels};
}

/// A body that takes one statement: `if`/`else`, `do`, `while`, `for`.
/// The grammar takes a Statement there, and a declaration is not one, so a
/// `function` of any kind, a class, `const` and `let [` are refused in both
/// modes — except the bare sloppy `if`/`else` plain function (Annex B.3.4),
/// which parses exactly as before. Any other `let` is the identifier and
/// parses as a statement, ASI and all. `with` keeps its own guard from Phase
/// 246; case clauses take a StatementList and are not guarded at all.
std::unique_ptr<Stmt> JsParser::parse_single_statement_body(bool is_if_body) {
    auto [target, labels] = classify_body_target();
    switch (target) {
        case BodyTarget::Function:
            if (is_if_body && labels == 0 && !is_strict()) {
                // ECMA-262 Annex B.3.4: evaluate a bare sloppy if/else
                // FunctionDeclaration as if wrapped in a single-statement Block.
                auto block = std::make_unique<BlockStmt>();
                m_blocks.push_back(block.get());
                m_scope_names.emplace_back();
                auto stmt = parse_declaration_or_statement();
                if (stmt) {
                    block->line = stmt->line;
                    block->statements.push_back(std::move(stmt));
                }
                check_scope_bindings(*block, /*function_body=*/false, nullptr);
                m_scope_names.pop_back();
                m_blocks.pop_back();
                return block;
            }
            fail("Function declaration cannot appear in a single-statement context");
        case BodyTarget::AsyncFunction:
            fail("Async function declaration cannot appear in a single-statement context");
        case BodyTarget::GeneratorFunction:
            fail("Generator function declaration cannot appear in a single-statement context");
        case BodyTarget::Class:
            fail("Class declaration cannot appear in a single-statement context");
        case BodyTarget::Lexical:
            fail("Lexical declaration cannot appear in a single-statement context");
        case BodyTarget::LetIdentifier:
            if (labels == 0) return parse_statement();
            return parse_declaration_or_statement();
        case BodyTarget::Other:
            return parse_declaration_or_statement();
    }
    return parse_declaration_or_statement();
}

std::unique_ptr<Stmt> JsParser::parse_if_statement() {
    consume(JsTokenType::OpenParen, "Expected '(' after if.");
    auto condition = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after if condition.");

    auto then_branch = parse_single_statement_body(/*is_if_body=*/true);
    std::unique_ptr<Stmt> else_branch = nullptr;
    if (match(JsTokenType::Else)) {
        else_branch = parse_single_statement_body(/*is_if_body=*/true);
    }
    return std::make_unique<IfStmt>(std::move(condition), std::move(then_branch), std::move(else_branch));
}

std::unique_ptr<Stmt> JsParser::parse_switch_statement() {
    consume(JsTokenType::OpenParen, "Expected '(' after switch.");
    auto discriminant = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after switch expression.");
    consume(JsTokenType::OpenBrace, "Expected '{' before switch body.");

    // Declarations inside the cases share one scope; a scratch block collects
    // the function declarations to hoist.
    BlockStmt scratch;
    m_blocks.push_back(&scratch);
    m_scope_names.emplace_back();
    DepthGuard switch_guard(m_functions, &FunctionContext::switch_depth);

    std::vector<SwitchCase> cases;
    bool saw_default = false;
    while (!check(JsTokenType::CloseBrace) && !is_at_end()) {
        SwitchCase clause;
        if (match(JsTokenType::Case)) {
            clause.test = parse_expression();
            consume(JsTokenType::Colon, "Expected ':' after case expression.");
        } else if (match(JsTokenType::Default)) {
            if (saw_default) fail("More than one default clause in switch statement");
            saw_default = true;
            consume(JsTokenType::Colon, "Expected ':' after default.");
        } else {
            fail_unexpected();
        }

        while (!check(JsTokenType::Case) && !check(JsTokenType::Default) &&
               !check(JsTokenType::CloseBrace) && !is_at_end()) {
            clause.statements.push_back(parse_declaration_or_statement());
        }
        cases.push_back(std::move(clause));
    }
    // Every case shares this one scope (§14.12), so a `let` declared in one case
    // and again in another is a duplicate — and a `var` in a case against a
    // `let` in another is a clash.
    check_scope_bindings(scratch, /*function_body=*/false, nullptr);
    m_scope_names.pop_back();
    m_blocks.pop_back();
    consume(JsTokenType::CloseBrace, "Expected '}' after switch body.");
    auto stmt = std::make_unique<SwitchStmt>(std::move(discriminant), std::move(cases));
    stmt->functions = std::move(scratch.functions);
    stmt->lexical_decls = std::move(scratch.lexical_decls);
    return stmt;
}

std::unique_ptr<Stmt> JsParser::parse_while_statement() {
    consume(JsTokenType::OpenParen, "Expected '(' after while.");
    auto condition = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after while condition.");
    DepthGuard loop_guard(m_functions, &FunctionContext::loop_depth);
    auto body = parse_single_statement_body(/*is_if_body=*/false);
    return std::make_unique<WhileStmt>(std::move(condition), std::move(body));
}

std::unique_ptr<Stmt> JsParser::parse_with_statement() {
    if (is_strict()) {
        fail("Strict mode code may not include a with statement");
    }
    consume(JsTokenType::OpenParen, "Expected '(' after with.");
    auto object = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after with expression.");
    // ECMA-262 §14.11: WithStatement : with ( Expression ) Statement.
    // Lexical, class, and function declarations are StatementListItems, not Statements.
    // `let` starts one here only before `[`: the ExpressionStatement lookahead
    // excludes `let [` whatever the newline, while any other `let` is the
    // identifier, with ASI doing the rest (`with (o) let` then a newline and
    // `x = 1` is the body `let;` and a second statement).
    auto is_let_decl_start = [&](size_t offset) {
        return peek(offset + 1).type == JsTokenType::OpenBracket;
    };
    const JsTokenType next = peek().type;
    if (next == JsTokenType::Const || next == JsTokenType::Class || next == JsTokenType::Function) {
        fail("Lexical or function declaration cannot appear in a single-statement context");
    }
    if (check_identifier("async") && peek(1).type == JsTokenType::Function && !peek(1).newline_before) {
        fail("Async function declaration cannot appear in a single-statement context");
    }
    if (next == JsTokenType::Let && peek(1).type != JsTokenType::Colon) {
        if (is_let_decl_start(0)) {
            fail("Lexical declaration cannot appear in a single-statement context");
        }
        // `with ({}) let = 1;` is a valid ExpressionStatement in sloppy mode.
        return std::make_unique<WithStmt>(std::move(object), parse_statement());
    }
    // Reject labelled declarations directly as the body (`with ({}) label: function f() {}`,
    // `with ({}) label: let x = 1;`).
    {
        size_t look = 0;
        while (is_label_token(peek(look).type) && peek(look + 1).type == JsTokenType::Colon) {
            look += 2;
        }
        if (look > 0) {
            const JsTokenType target = peek(look).type;
            if (target == JsTokenType::Function || target == JsTokenType::Const ||
                target == JsTokenType::Class ||
                (target == JsTokenType::Identifier && peek(look).text == "async" &&
                 peek(look + 1).type == JsTokenType::Function && !peek(look + 1).newline_before) ||
                (target == JsTokenType::Let && is_let_decl_start(look))) {
                fail("Declaration cannot appear in a single-statement context");
            }
        }
    }
    auto body = parse_declaration_or_statement();
    return std::make_unique<WithStmt>(std::move(object), std::move(body));
}

std::unique_ptr<Stmt> JsParser::parse_do_while_statement() {
    std::unique_ptr<Stmt> body;
    {
        DepthGuard loop_guard(m_functions, &FunctionContext::loop_depth);
        body = parse_single_statement_body(/*is_if_body=*/false);
    }
    consume(JsTokenType::While, "Expected 'while' after do body.");
    consume(JsTokenType::OpenParen, "Expected '(' after while.");
    auto condition = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after do-while condition.");
    match(JsTokenType::Semicolon);     // always optional here
    return std::make_unique<DoWhileStmt>(std::move(body), std::move(condition));
}

std::unique_ptr<Stmt> JsParser::parse_for_statement() {
    bool is_await = match(JsTokenType::Await);
    if (is_await) {
        if (m_functions.empty() || !m_functions.back().is_async) {
            fail("await is only valid in async functions and the top level bodies of modules");
        }
        if (m_functions.back().fn) {
            m_functions.back().fn->uses_await = true;
        } else {
            m_has_top_level_await = true;
        }
    }
    consume(JsTokenType::OpenParen, "Expected '(' after 'for'.");

    const int closures_before = m_closure_count;
    std::unique_ptr<Stmt> init;
    std::unique_ptr<VarDeclStmt> decl;
    std::unique_ptr<Expr> init_expr;

    auto finish_for_each = [&](std::unique_ptr<Pattern> target, bool declares, JsDeclKind kind, bool is_of) {
        if (is_await && !is_of) {
            fail("for await loop must use 'of'");
        }
        auto stmt = std::make_unique<ForEachStmt>();
        stmt->is_of = is_of;
        stmt->is_await = is_await;
        stmt->declares = declares;
        stmt->decl_kind = kind;
        // The head's binding names, taken before the target is moved into the node.
        std::vector<std::string> head_names;
        const bool binds_lexically = declares && kind != JsDeclKind::Var;
        if (binds_lexically && target) target->collect_names(head_names);
        stmt->target = std::move(target);
        // `for (x of a, b)` is not allowed; `for (x in a, b)` is.
        stmt->iterable = is_of ? parse_assignment() : parse_expression();
        consume(JsTokenType::CloseParen, "Expected ')' after for-in/of clause.");
        DepthGuard loop_guard(m_functions, &FunctionContext::loop_depth);
        // §14.7.5: a `for (let x of …)` head declares `x` in a scope of its own
        // that wraps the body, so a `var x` written in the body is §14.2.1's
        // clash — `for (let x of []) { var x; }` is a SyntaxError. The head is
        // not a Block, so its scope is made here: pushed before the body, filled
        // with the head's names, and checked when the body is complete.
        const bool head_scope = binds_lexically;
        if (head_scope) {
            m_scope_names.emplace_back();
            for (const auto& name : head_names) m_scope_names.back().lexical.push_back(name);
        }
        stmt->body = parse_single_statement_body(/*is_if_body=*/false);
        if (head_scope) {
            // The body's own `var`s were noted on this scope as they were parsed.
            BlockStmt head;
            check_scope_bindings(head, /*function_body=*/false, nullptr);
            m_scope_names.pop_back();
        }
        return stmt;
    };

    const bool is_lexical_let =
        check(JsTokenType::Let) && (is_strict() || is_let_binding_start(peek(1).type));
    if (check(JsTokenType::Var) || is_lexical_let || check(JsTokenType::Const)) {
        JsTokenType token = advance().type;
        JsDeclKind kind = token == JsTokenType::Var ? JsDeclKind::Var
                        : token == JsTokenType::Const ? JsDeclKind::Const : JsDeclKind::Let;
        decl = parse_var_declaration(kind, /*no_in=*/true);
        if (decl->decls.size() == 1 && !decl->decls[0].init &&
            (check(JsTokenType::In) || check_identifier("of"))) {
            bool is_of = advance().type != JsTokenType::In;
            return finish_for_each(std::move(decl->decls[0].target), true, kind, is_of);
        }
        for (const auto& d : decl->decls) {
            if (!d.init && (kind == JsDeclKind::Const || d.target->kind != Pattern::Kind::Identifier)) {
                fail("Missing initializer in for-loop declaration");
            }
        }
        init = std::move(decl);
    } else if (!check(JsTokenType::Semicolon)) {
        // ECMA-262 §14.7.5 lookahead restrictions on unparenthesized for-of LHS:
        //   for ( [lookahead ∉ { let, async of }] LeftHandSideExpression of ... )
        //   for await ( [lookahead ≠ let] LeftHandSideExpression of ... )
        const bool starts_with_let = check(JsTokenType::Let);
        const bool starts_async_of =
            !is_await && check_identifier("async") &&
            peek(1).type == JsTokenType::Identifier && !peek(1).has_escape &&
            peek(1).text == "of";
        {
            FlagScope scope(m_no_in, true);
            init_expr = parse_expression();
        }
        if (check(JsTokenType::In) || check_identifier("of")) {
            bool is_of = advance().type != JsTokenType::In;
            if (is_of && starts_with_let) {
                fail("The left-hand side of a for-of loop may not start with 'let'");
            }
            if (is_of && starts_async_of) {
                fail("The left-hand side of a for-of loop may not be 'async'");
            }
            if (init_expr->kind == NodeKind::TaggedTemplate) {
                // Never a target, sloppy or strict (Phase 1782).
                fail("Invalid left-hand side in for-in/of statement");
            }
            if (is_call_expression(init_expr.get()) && !is_strict()) {
                // `for (f() of xs)` in sloppy code: the iterable and the
                // call are evaluated, then the ReferenceError is thrown
                // before any binding is initialised. The block below
                // keeps that order; it does not run the iterator
                // protocol (no Symbol.iterator call, no first step),
                // which the pinned cases cannot observe -- the
                // iterable they use is a literal. Iterable and body are
                // parsed and discarded, as the right-hand side is at the
                // assignment site.
                std::unique_ptr<Expr> iterable = is_of ? parse_assignment() : parse_expression();
                consume(JsTokenType::CloseParen, "Expected ')' after for-in/of clause.");
                DepthGuard loop_guard(m_functions, &FunctionContext::loop_depth);
                auto discarded_body = parse_single_statement_body(/*is_if_body=*/false);
                (void)discarded_body;
                auto block = std::make_unique<BlockStmt>();
                block->statements.push_back(std::make_unique<ExprStmt>(std::move(iterable)));
                block->statements.push_back(std::make_unique<ExprStmt>(std::move(init_expr)));
                block->statements.push_back(make_invalid_call_target_throw_stmt());
                return block;
            }
            return finish_for_each(expr_to_pattern(std::move(init_expr)), false, JsDeclKind::Let, is_of);
        }
        init = std::make_unique<ExprStmt>(std::move(init_expr));
    }

    if (is_await) {
        fail("for await loop must use 'of'");
    }
    auto stmt = std::make_unique<ForStmt>();
    consume(JsTokenType::Semicolon, "Expected ';' after for-loop initializer.");
    if (!check(JsTokenType::Semicolon)) stmt->test = parse_expression();
    consume(JsTokenType::Semicolon, "Expected ';' after for-loop condition.");
    if (!check(JsTokenType::CloseParen)) stmt->update = parse_expression();
    consume(JsTokenType::CloseParen, "Expected ')' after for-loop clauses.");

    // ECMA-262 §14.7.4.1: a C-style `for (let/const x ...)` head creates its own
    // lexical scope wrapping the body, so a `var x` inside the body is a SyntaxError.
    std::vector<std::string> head_names;
    const bool has_lexical_init =
        init && init->kind == NodeKind::VarDecl &&
        static_cast<VarDeclStmt*>(init.get())->kind != JsDeclKind::Var;
    if (has_lexical_init) {
        auto* var_decl = static_cast<VarDeclStmt*>(init.get());
        for (const auto& d : var_decl->decls) {
            if (d.target) d.target->collect_names(head_names);
        }
        m_scope_names.emplace_back();
        for (const auto& name : head_names) m_scope_names.back().lexical.push_back(name);
    }
    {
        DepthGuard loop_guard(m_functions, &FunctionContext::loop_depth);
        stmt->body = parse_single_statement_body(/*is_if_body=*/false);
    }
    if (has_lexical_init) {
        BlockStmt head;
        check_scope_bindings(head, /*function_body=*/false, nullptr);
        m_scope_names.pop_back();
        stmt->has_lexical_init = true;
        // A fresh binding per iteration only matters if a closure created
        // inside the loop can capture it.
        if (m_closure_count != closures_before) {
            stmt->per_iteration_names = std::move(head_names);
        }
    }
    stmt->init = std::move(init);
    return stmt;
}

std::unique_ptr<Stmt> JsParser::parse_try_statement() {
    auto stmt = std::make_unique<TryStmt>();
    consume(JsTokenType::OpenBrace, "Expected '{' after try.");
    stmt->block = parse_block();
    if (match(JsTokenType::Catch)) {
        stmt->has_handler = true;
        if (match(JsTokenType::OpenParen)) {
            stmt->param = parse_binding_pattern();
            consume(JsTokenType::CloseParen, "Expected ')' after catch parameter.");
        }
        consume(JsTokenType::OpenBrace, "Expected '{' after catch.");
        stmt->handler = parse_block(stmt->param.get());
    }
    if (match(JsTokenType::Finally)) {
        consume(JsTokenType::OpenBrace, "Expected '{' after finally.");
        stmt->finalizer = parse_block();
    }
    if (!stmt->has_handler && !stmt->finalizer) fail("Missing catch or finally after try");
    return stmt;
}

std::unique_ptr<Stmt> JsParser::parse_return_statement() {
    if (m_functions.empty() || !m_functions.back().allow_return) {
        fail("Illegal return statement");
    }
    std::unique_ptr<Expr> value;
    // A line break after `return` ends the statement (restricted production).
    if (!check(JsTokenType::Semicolon) && !check(JsTokenType::CloseBrace) && !is_at_end() &&
        !peek().newline_before) {
        value = parse_expression();
    }
    consume_semicolon();
    return std::make_unique<ReturnStmt>(std::move(value));
}

// Called with the opening brace already consumed.
std::unique_ptr<BlockStmt> JsParser::parse_block(const Pattern* catch_param) {
    auto block = std::make_unique<BlockStmt>();
    m_blocks.push_back(block.get());
    m_scope_names.emplace_back();
    while (!check(JsTokenType::CloseBrace) && !is_at_end()) {
        auto stmt = parse_declaration_or_statement();
        if (stmt) block->statements.push_back(std::move(stmt));
    }
    check_scope_bindings(*block, /*function_body=*/false, catch_param);
    m_scope_names.pop_back();
    m_blocks.pop_back();
    consume(JsTokenType::CloseBrace, "Expected '}' after block.");
    return block;
}

// ---------------------------------------------------------------------------
// Functions and classes
// ---------------------------------------------------------------------------

void JsParser::validate_function_early_errors(const FunctionNode& fn, bool body_has_use_strict) const {
    if (body_has_use_strict && !fn.simple_params) {
        fail("Illegal 'use strict' directive in function with non-simple parameter list");
    }
    if (fn.is_strict && !fn.is_method && !fn.is_arrow && !fn.name.empty()) {
        validate_binding_identifier(fn.name, true);
    }

    std::vector<std::string> param_names;
    for (const auto& p : fn.params) {
        if (p.target) p.target->collect_names(param_names);
    }
    if (fn.is_strict) {
        for (const auto& name : param_names) {
            validate_binding_identifier(name, true);
        }
    }
    if ((fn.is_strict || !fn.simple_params || fn.is_arrow || fn.is_method) && param_names.size() > 1) {
        std::unordered_set<std::string_view> seen;
        seen.reserve(param_names.size());
        for (const auto& name : param_names) {
            if (!seen.insert(name).second) {
                fail("Duplicate parameter name not allowed in this context");
            }
        }
    }
    if (fn.body && !fn.body->lexical_decls.empty() && !param_names.empty()) {
        std::unordered_set<std::string_view> param_set;
        param_set.reserve(param_names.size());
        for (const auto& name : param_names) param_set.insert(name);
        for (const auto& decl : fn.body->lexical_decls) {
            if (param_set.count(decl.name)) {
                fail("Identifier '" + decl.name + "' has already been declared");
            }
        }
    }
}

void JsParser::finish_params(FunctionNode& fn) {
    fn.simple_params = true;
    fn.has_parameter_expressions = false;
    fn.length = 0;
    bool counting = true;
    for (const auto& p : fn.params) {
        if (p.rest || p.default_value || !p.target || p.target->kind != Pattern::Kind::Identifier) {
            fn.simple_params = false;
        }
        if (p.default_value || (p.target && pattern_contains_expression(*p.target))) {
            fn.has_parameter_expressions = true;
        }
        if (p.rest || p.default_value) counting = false;
        if (counting) fn.length++;
    }
}

void JsParser::parse_params(FunctionNode& fn) {
    consume(JsTokenType::OpenParen, "Expected '(' before parameters.");
    FlagScope scope(m_no_in, false);
    InParamsScope in_params_scope(m_functions);
    while (!check(JsTokenType::CloseParen)) {
        FunctionParam param;
        if (match(JsTokenType::Ellipsis)) {
            param.rest = true;
            param.target = parse_binding_pattern();
        } else {
            param.target = parse_binding_pattern();
            if (match(JsTokenType::Equal)) param.default_value = parse_assignment();
        }
        bool was_rest = param.rest;
        fn.params.push_back(std::move(param));
        if (was_rest) break;
        if (!match(JsTokenType::Comma)) break;
    }
    consume(JsTokenType::CloseParen, "Expected ')' after parameters.");
    finish_params(fn);
}

void JsParser::parse_function_body(FunctionNode& fn) {
    consume(JsTokenType::OpenBrace, "Expected '{' before function body.");
    auto body = std::make_shared<BlockStmt>();
    FlagScope scope(m_no_in, false);
    m_blocks.push_back(body.get());
    m_scope_names.emplace_back();
    // Marked before the body is parsed so a `var` in a nested function is not
    // recorded against this one.
    m_scope_names.back().is_function_body = true;
    const bool body_use_strict = parse_statement_list(*body, true);
    check_scope_bindings(*body, /*function_body=*/true, nullptr);
    m_scope_names.pop_back();
    m_blocks.pop_back();
    consume(JsTokenType::CloseBrace, "Expected '}' after function body.");
    fn.body = std::move(body);
    fn.is_strict = m_functions.back().strict;
    validate_function_early_errors(fn, body_use_strict);
    if (!fn.is_strict) collect_annex_b_for_function(fn);
}

void JsParser::parse_params_and_body(FunctionNode& fn, bool allow_super_property, bool allow_super_call) {
    FunctionContext ctx;
    ctx.fn = &fn;
    ctx.var_names = &fn.var_names;
    ctx.is_arrow = fn.is_arrow;
    ctx.is_async = fn.is_async;
    ctx.is_generator = fn.is_generator;
    ctx.strict = m_functions.empty() ? false : m_functions.back().strict;
    ctx.allow_super_property = allow_super_property;
    ctx.allow_super_call = allow_super_call;
    ctx.allow_new_target = true;
    ctx.allow_return = true;
    m_functions.push_back(ctx);
    parse_params(fn);
    parse_function_body(fn);
    m_functions.pop_back();
    m_closure_count++;
}

// Called with `function` already consumed.
std::shared_ptr<FunctionNode> JsParser::parse_function(bool is_async, bool is_declaration) {
    auto fn = std::make_shared<FunctionNode>();
    fn->line = previous().line;
    // Called with `function` consumed, and `async` before it if there was one.
    const size_t first_token = m_current - (is_async && m_current >= 2 ? 2 : 1);
    fn->is_async = is_async;
    fn->is_generator = match(JsTokenType::Star);
    if (check(JsTokenType::Identifier) || check(JsTokenType::Yield) || check(JsTokenType::Await) ||
        check(JsTokenType::Let)) {
        fn->name = advance().text;
        if (is_declaration) {
            validate_binding_identifier(fn->name, is_strict());
        } else {
            if (is_strict() &&
                (is_strict_reserved_word(fn->name) || fn->name == "eval" || fn->name == "arguments")) {
                fail("Unexpected strict mode reserved word");
            }
            if (fn->is_generator && fn->name == "yield") fail("Unexpected reserved word");
            if ((fn->is_async || m_context.is_module) && fn->name == "await") fail("Unexpected reserved word");
        }
    } else if (is_declaration) {
        fail("Function statements require a function name");
    }
    parse_params_and_body(*fn);
    set_source(*fn, first_token);
    return fn;
}

std::shared_ptr<FunctionNode> JsParser::parse_method(bool is_async, bool is_generator,
                                                     bool allow_super_property, bool allow_super_call) {
    auto fn = std::make_shared<FunctionNode>();
    fn->line = peek().line;
    fn->is_async = is_async;
    fn->is_generator = is_generator;
    fn->is_method = true;
    parse_params_and_body(*fn, allow_super_property, allow_super_call);
    return fn;
}

std::shared_ptr<FunctionNode> JsParser::parse_arrow_function(bool is_async) {
    auto fn = std::make_shared<FunctionNode>();
    fn->line = peek().line;
    const size_t first_token = m_current - (is_async && m_current >= 1 ? 1 : 0);
    fn->is_arrow = true;
    fn->is_async = is_async;

    FunctionContext ctx;
    ctx.fn = fn.get();
    ctx.var_names = &fn->var_names;
    ctx.is_arrow = true;
    ctx.is_async = is_async;
    ctx.strict = m_functions.empty() ? false : m_functions.back().strict;
    ctx.forbid_arguments = m_functions.empty() ? false : m_functions.back().forbid_arguments;
    // ArrowParameters inherit [?Yield, ?Await] from the enclosing scope (ECMA-262 §15.3).
    ctx.forbid_await = is_async || (!m_functions.empty() && (m_functions.back().is_async || m_functions.back().forbid_await));
    ctx.forbid_yield = !m_functions.empty() && (m_functions.back().is_generator || m_functions.back().forbid_yield);
    ctx.allow_super_property = !m_functions.empty() && m_functions.back().allow_super_property;
    ctx.allow_super_call = !m_functions.empty() && m_functions.back().allow_super_call;
    ctx.allow_new_target = !m_functions.empty() && m_functions.back().allow_new_target;
    ctx.allow_return = true;
    m_functions.push_back(ctx);

    if (check(JsTokenType::OpenParen)) {
        parse_params(*fn);
    } else {
        InParamsScope in_params_scope(m_functions);
        FunctionParam param;
        param.target = std::make_unique<Pattern>();
        param.target->name = consume_binding_identifier("an arrow function parameter");
        fn->params.push_back(std::move(param));
        finish_params(*fn);
    }
    consume(JsTokenType::Arrow, "Expected '=>' after arrow function parameters.");
    // ConciseBody resets [~Yield] and uses only the arrow's own [Await].
    m_functions.back().forbid_await = is_async;
    m_functions.back().forbid_yield = false;

    if (check(JsTokenType::OpenBrace)) {
        parse_function_body(*fn);
    } else {
        // Expression body: `x => x * 2` returns the expression.
        FlagScope scope(m_no_in, m_no_in);
        auto expr = parse_assignment();
        auto body = std::make_shared<BlockStmt>();
        body->statements.push_back(std::make_unique<ReturnStmt>(std::move(expr)));
        fn->body = std::move(body);
        fn->is_strict = m_functions.back().strict;
        validate_function_early_errors(*fn, false);
    }
    m_functions.pop_back();
    m_closure_count++;
    set_source(*fn, first_token);
    return fn;
}

// A private name is only a property name inside a class body: `#p: 1` in an
// object literal and `#p` anywhere else are syntax errors, so `allow_private`
// is what a class element passes and nothing else does.
std::string JsParser::parse_property_name(std::unique_ptr<Expr>& computed, bool allow_private) {
    const JsToken& t = peek();
    if (t.type == JsTokenType::OpenBracket) {
        advance();
        FlagScope scope(m_no_in, false);
        computed = parse_assignment();
        consume(JsTokenType::CloseBracket, "Expected ']' after computed property name.");
        return std::string();
    }
    if (t.type == JsTokenType::Number) {
        const JsToken& tok = advance();
        if (tok.is_bigint) {
            // §13.2.5.4 / §12.9.3: LiteralPropertyName of a NumericLiteral that is
            // a BigIntLiteral uses MV(NumericLiteral) formatted in radix 10, never
            // the lossy IEEE-754 number_value approximation.
            std::string text = tok.text;
            text.pop_back();
            JsValue digits;
            try {
                digits = bigint_from_string(text, /*allow_separators=*/true);
            } catch (const JsThrow&) {
                fail("Invalid or unexpected token");
            }
            return bigint_to_string(*digits.big_int_value(), 10);
        }
        if (is_strict() && tok.is_legacy_octal) {
            fail("Octal literals are not allowed in strict mode");
        }
        return js_number_to_string(tok.number_value);
    }
    if (t.type == JsTokenType::PrivateName && !allow_private) {
        fail("Private names may only be used in a class body");
    }
    if (t.type == JsTokenType::String) {
        const JsToken& tok = advance();
        if (is_strict() && tok.is_legacy_octal) {
            fail("Octal escape sequences are not allowed in strict mode");
        }
        return tok.text;
    }
    if (t.type == JsTokenType::Identifier ||
        t.type == JsTokenType::PrivateName || t.is_keyword) {
        return advance().text;
    }
    fail_unexpected();
}

namespace {
// The kinds a private name can be declared as inside one class body: a single
// field, method or static holds the name; a getter and a setter may share it.
constexpr uint8_t kPrivateGet = 1;
constexpr uint8_t kPrivateSet = 2;
constexpr uint8_t kPrivateStatic = 4;   // bit 2: declared with `static`
}   // namespace

bool JsParser::private_declared(const std::string& name) const {
    for (const auto& scope : m_private_scopes) {
        for (const auto& declared : scope) {
            if (declared == name) return true;
        }
    }
    return false;
}

bool JsParser::check_private_name(const std::string& name) {
    if (name.empty() || name[0] != '#') return false;
    // Declared further down the same body is fine: a method may read a field
    // written after it, so an unresolved name waits for the closing brace.
    if (!private_declared(name)) {
        if (m_private_pending.empty()) {
            fail("Private field '" + name + "' must be declared in an enclosing class");
        }
        m_private_pending.back().emplace_back(name, peek().line);
    }
    return true;
}

void JsParser::seed_private_names(std::vector<std::string> names) {
    if (names.empty()) return;
    m_private_scopes.push_back(std::move(names));
    m_private_kinds.emplace_back(m_private_scopes.back().size(), 3);
    m_private_pending.emplace_back();
}

void JsParser::finish_private_scope() {
    std::vector<std::pair<std::string, int>> unresolved;
    for (const auto& reference : m_private_pending.back()) {
        if (!private_declared(reference.first)) unresolved.push_back(reference);
    }
    m_private_scopes.pop_back();
    m_private_kinds.pop_back();
    m_private_pending.pop_back();
    if (unresolved.empty()) return;
    if (!m_private_pending.empty()) {
        // An enclosing body may still declare it: hand the question up.
        for (const auto& reference : unresolved) m_private_pending.back().push_back(reference);
        return;
    }
    fail("Private field '" + unresolved.front().first + "' must be declared in an enclosing class");
}

int JsParser::private_declaration_kind(const std::string& name) const {
    if (m_private_scopes.empty()) return 0;
    const auto& scope = m_private_scopes.back();
    const auto& kinds = m_private_kinds.back();
    for (size_t i = 0; i < scope.size(); ++i) {
        if (scope[i] == name) return kinds[i];
    }
    return 0;
}

std::vector<std::shared_ptr<Expr>> JsParser::parse_decorator_list() {
    std::vector<std::shared_ptr<Expr>> decorators;
    while (check(JsTokenType::At)) {
        advance();
        decorators.push_back(parse_decorator());
    }
    return decorators;
}

std::shared_ptr<Expr> JsParser::parse_decorator() {
    // DecoratorParenthesizedExpression: `@` `(` Expression `)`.
    if (check(JsTokenType::OpenParen)) {
        advance();
        FlagScope scope(m_no_in, false);
        std::unique_ptr<Expr> expr = parse_expression();
        consume(JsTokenType::CloseParen, "Expected ')' after the decorator expression.");
        return expr;
    }
    // DecoratorMemberExpression: an IdentifierReference head and `.` chains
    // of IdentifierName or PrivateIdentifier. The head is read the way
    // parse_primary reads an identifier in this context: `yield` is a name
    // only outside a generator, `await` only outside an async function,
    // and validate_identifier keeps strict-mode reserved words out.
    const JsToken& head = peek();
    const FunctionContext& ctx = m_functions.back();
    const bool yield_is_name =
        head.type == JsTokenType::Yield && !ctx.is_generator && !ctx.forbid_yield;
    const bool await_is_name = head.type == JsTokenType::Await && !ctx.is_async;
    if (head.type != JsTokenType::Identifier && head.type != JsTokenType::Let &&
        !yield_is_name && !await_is_name) {
        fail_unexpected();
    }
    std::string name = advance().text;
    validate_identifier(name, is_strict());
    std::unique_ptr<Expr> expr = std::make_unique<IdentifierExpr>(std::move(name));
    while (match(JsTokenType::Dot)) {
        if (check(JsTokenType::PrivateName)) {
            auto member = std::make_unique<MemberExpr>(std::move(expr), advance().text);
            member->private_name = true;   // property is the "#name" spelling
            expr = std::move(member);
            continue;
        }
        const JsToken& prop_token = peek();
        if (prop_token.type != JsTokenType::Identifier && !prop_token.is_keyword) {
            fail_unexpected();
        }
        expr = std::make_unique<MemberExpr>(std::move(expr), advance().text);
    }
    // DecoratorCallExpression: the member expression followed by Arguments.
    if (check(JsTokenType::OpenParen)) {
        expr = std::make_unique<CallExpr>(std::move(expr), parse_arguments());
    }
    return expr;
}

// Called with `class` (and any decorators before it) already consumed.
std::shared_ptr<ClassNode> JsParser::parse_class(bool is_declaration,
                                                 std::vector<std::shared_ptr<Expr>> decorators,
                                                 size_t source_token) {
    auto cls = std::make_shared<ClassNode>();
    cls->line = previous().line;
    cls->decorators = std::move(decorators);   // `class` (and decorators) consumed

    // All parts of a ClassDeclaration or ClassExpression are strict mode code.
    // The context is addressed by index because parsing the members pushes onto m_functions.
    const size_t enclosing = m_functions.size() - 1;
    const bool enclosing_strict = m_functions[enclosing].strict;
    m_functions[enclosing].strict = true;

    if (check(JsTokenType::Identifier) || check(JsTokenType::Yield) ||
        check(JsTokenType::Await) || check(JsTokenType::Let)) {
        cls->name = advance().text;
        validate_binding_identifier(cls->name, true);
    } else if (is_declaration) {
        fail("Class declarations require a class name");
    }
    if (match(JsTokenType::Extends)) {
        cls->super_class = parse_call_or_member();
    }
    consume(JsTokenType::OpenBrace, "Expected '{' before class body.");

    FlagScope in_scope(m_no_in, false);
    // The names this body may use; a nested class body starts its own and can
    // still see these (its methods may read an outer class's fields).
    m_private_scopes.emplace_back();
    m_private_kinds.emplace_back();
    m_private_pending.emplace_back();

    auto can_follow_modifier = [&]() {
        const JsToken& next = peek(1);
        return next.type != JsTokenType::OpenParen && next.type != JsTokenType::Equal &&
               next.type != JsTokenType::Semicolon && next.type != JsTokenType::CloseBrace;
    };

    int accessor_count = 0;   // minted backing names, see the desugar below

    while (!check(JsTokenType::CloseBrace) && !is_at_end()) {
        if (match(JsTokenType::Semicolon)) continue;

        ClassMember member;
        member.decorators = parse_decorator_list();
        if (check_identifier("static") && can_follow_modifier()) {
            advance();
            member.is_static = true;
            if (check(JsTokenType::OpenBrace)) {
                // `static { }` is a ClassStaticBlock, which the grammar gives
                // no DecoratorList; the decorators parsed above belong to no
                // element here.
                if (!member.decorators.empty()) {
                    fail("A class static block may not be decorated");
                }
                // static { ... } initialisation block
                auto fn = std::make_shared<FunctionNode>();
                fn->is_method = true;
                FunctionContext ctx;
                ctx.fn = fn.get();
                ctx.var_names = &fn->var_names;
                ctx.strict = true;
                ctx.forbid_arguments = true;
                ctx.forbid_await = true;
                ctx.allow_super_property = true;
                ctx.allow_new_target = true;
                ctx.in_class_field = true;
                m_functions.push_back(ctx);
                parse_function_body(*fn);
                m_functions.pop_back();
                m_closure_count++;
                member.kind = ClassMember::Kind::StaticBlock;
                member.fn = std::move(fn);
                cls->members.push_back(std::move(member));
                continue;
            }
        }

        bool is_async = false;
        bool is_generator = false;
        const size_t member_token = m_current;       // after `static`, as engines print it
        // `accessor` is an auto-accessor modifier only when a ClassElementName
        // can follow it on the same line (the grammar forbids a line
        // terminator there, as for `async` below): `accessor;`,
        // `accessor = 5;` and `accessor() {}` keep `accessor` as the name.
        bool is_accessor_field = false;
        if (check_identifier("accessor") && can_follow_modifier() && !peek(1).newline_before) {
            advance();
            is_accessor_field = true;
        }
        if (check_identifier("async") && can_follow_modifier() && !peek(1).newline_before) {
            advance();
            is_async = true;
        }
        if (match(JsTokenType::Star)) is_generator = true;
        // `get`/`set` are accessor modifiers only when a ClassElementName can
        // follow them. `*` cannot start one, so in
        //   class A { get
        //             *a() {} }
        // `get` is a field name and the generator method is the next element,
        // the semicolon between them inserted by ASI where the line breaks.
        // (On one line, `get *a() {}` is still an error: the field branch's
        // consume_semicolon finds no line terminator to end the field at.)
        if ((check_identifier("get") || check_identifier("set")) && can_follow_modifier() &&
            peek(1).type != JsTokenType::Star) {
            member.kind = advance().text == "get" ? ClassMember::Kind::Getter : ClassMember::Kind::Setter;
        }

        std::unique_ptr<Expr> computed;
        member.is_private = check(JsTokenType::PrivateName);
        member.key = parse_property_name(computed, /*allow_private=*/true);
        member.computed_key = std::move(computed);
        if (is_accessor_field && member.is_private) {
            fail("An accessor field may not have a private name");
        }
        if (member.is_private) {
            if (member.key == "#constructor") fail("Class constructor may not be a private method");
            // One name, one slot. A getter and a setter may share it, but only
            // on the same side of `static`: `static get #x` and `set #x` are
            // two declarations of one name, and that is an error.
            const int existing = private_declaration_kind(member.key);
            const uint8_t wanted = static_cast<uint8_t>((member.kind == ClassMember::Kind::Getter ? kPrivateGet
                                             : member.kind == ClassMember::Kind::Setter ? kPrivateSet
                                                                                       : 3) |
                                             (member.is_static ? kPrivateStatic : 0));
            if (existing != 0) {
                const bool both_accessors = (existing & 3) != 3 && (wanted & 3) != 3;
                const bool same_static = ((existing & kPrivateStatic) != 0) == ((wanted & kPrivateStatic) != 0);
                const bool complementary = (existing & 3) != (wanted & 3);
                if (!both_accessors || !same_static || !complementary) {
                    fail("Identifier '" + member.key + "' has already been declared");
                }
                auto& scope = m_private_scopes.back();
                for (size_t i = 0; i < scope.size(); ++i) {
                    if (scope[i] == member.key) m_private_kinds.back()[i] = static_cast<uint8_t>(3 | (wanted & kPrivateStatic));
                }
            } else {
                m_private_scopes.back().push_back(member.key);
                m_private_kinds.back().push_back(wanted);
            }
        }

        // Two names a class body may not use, both checked on the static
        // semantics of the element rather than on how it is written:
        //   ClassElementName : "prototype"  is refused as a *static* MethodDefinition
        //   FieldDefinition : ClassElementName Initializer?  may not be named "constructor"
        const bool named = !member.computed_key && !member.is_private;
        if (named && member.is_static && member.key == "prototype") {
            fail("Classes may not have a static property named 'prototype'");
        }
        if (named && member.key == "constructor" && !check(JsTokenType::OpenParen)) {
            fail("Classes may not have a field named 'constructor'");
        }

        if (check(JsTokenType::OpenParen)) {
            if (is_accessor_field) fail_unexpected();
            const bool is_constructor = member.kind == ClassMember::Kind::Method && !member.is_static &&
                                        !member.computed_key && member.key == "constructor" &&
                                        !is_async && !is_generator;
            if (is_constructor && !member.decorators.empty()) {
                fail("The class constructor may not be decorated");
            }
            // A MethodDefinition named "constructor" is the class's constructor
            // or it is an error: a getter, a setter, an async method and a
            // generator may not take that name on the instance side. Static
            // ones and computed ones are ordinary methods, and are allowed.
            if (named && !member.is_static && member.key == "constructor" && !is_constructor) {
                fail("Class constructor may not be an accessor, async or a generator");
            }
            if ((member.kind == ClassMember::Kind::Getter || member.kind == ClassMember::Kind::Setter) &&
                (is_async || is_generator)) {
                fail_unexpected();
            }
            auto fn = parse_method(is_async, is_generator, /*allow_super_property=*/true,
                                   /*allow_super_call=*/is_constructor && static_cast<bool>(cls->super_class));
            if (member.kind == ClassMember::Kind::Getter && !fn->params.empty()) {
                fail("Getter must not have any formal parameters.");
            }
            if (member.kind == ClassMember::Kind::Setter &&
                (fn->params.size() != 1 || fn->params[0].rest)) {
                fail("Setter must have exactly one formal parameter.");
            }
            set_source(*fn, member_token);
            fn->name = member.key;
            if (is_constructor) {
                fn->is_method = false;
                fn->is_class_constructor = true;
                fn->is_derived_constructor = static_cast<bool>(cls->super_class);
                fn->name = cls->name;
                if (cls->constructor) fail("A class may only have one constructor");
                cls->constructor = std::move(fn);
                continue;
            }
            member.fn = std::move(fn);
        } else {
            if (member.kind != ClassMember::Kind::Method || is_async || is_generator) fail_unexpected();
            member.kind = ClassMember::Kind::Field;
            if (match(JsTokenType::Equal)) {
                // The initialiser runs later with `this` bound to the instance;
                // treat it as its own function scope so `arguments` and `var`
                // bookkeeping do not leak into the enclosing function.
                FunctionNode scratch;
                FunctionContext ctx;
                ctx.fn = &scratch;
                ctx.var_names = &scratch.var_names;
                ctx.strict = true;
                ctx.forbid_arguments = true;
                ctx.allow_super_property = true;
                ctx.allow_new_target = true;
                ctx.in_class_field = true;
                m_functions.push_back(ctx);
                member.value = parse_assignment();
                m_functions.pop_back();
                m_closure_count++;
            }
            consume_semicolon();
            if (is_accessor_field) {
                // Desugar here, in the parser, so both evaluators see
                // ordinary members: a private backing field (minted name;
                // the \x01 cannot be spelled by a source identifier, so it
                // can never collide with a written `#name`) carrying the
                // initializer in this element's position, plus a get/set
                // pair over it. A computed key is evaluated once per half
                // where the proposal evaluates it once — a side-effecting
                // key expression is the only difference.
                const std::string backing_name =
                    "#\x01" "accessor" + std::to_string(accessor_count++);
                m_private_scopes.back().push_back(backing_name);
                m_private_kinds.back().push_back(
                    static_cast<uint8_t>(3 | (member.is_static ? kPrivateStatic : 0)));
                auto backing_read = [&]() {
                    auto read = std::make_unique<MemberExpr>(
                        std::make_unique<IdentifierExpr>("this"), backing_name);
                    read->private_name = true;
                    return read;
                };
                auto make_half = [&](bool getter) {
                    auto fn = std::make_shared<FunctionNode>();
                    fn->line = previous().line;
                    fn->is_method = true;
                    fn->is_strict = true;
                    fn->name = member.key;
                    if (!getter) {
                        FunctionParam param;
                        param.target = std::make_unique<Pattern>();
                        param.target->kind = Pattern::Kind::Identifier;
                        param.target->name = "value";
                        fn->params.push_back(std::move(param));
                    }
                    auto body = std::make_shared<BlockStmt>();
                    if (getter) {
                        body->statements.push_back(
                            std::make_unique<ReturnStmt>(backing_read()));
                    } else {
                        auto assign = std::make_unique<AssignExpr>(
                            backing_read(), std::make_unique<IdentifierExpr>("value"));
                        body->statements.push_back(
                            std::make_unique<ExprStmt>(std::move(assign)));
                    }
                    fn->body = std::move(body);
                    finish_params(*fn);
                    return fn;
                };
                ClassMember getter;
                getter.kind = ClassMember::Kind::Getter;
                getter.is_static = member.is_static;
                getter.key = member.key;
                getter.computed_key = member.computed_key;
                getter.fn = make_half(true);
                ClassMember setter;
                setter.kind = ClassMember::Kind::Setter;
                setter.is_static = member.is_static;
                setter.key = member.key;
                setter.computed_key = member.computed_key;
                setter.fn = make_half(false);
                member.is_private = true;
                member.key = backing_name;
                member.computed_key = nullptr;
                cls->members.push_back(std::move(member));
                cls->members.push_back(std::move(getter));
                cls->members.push_back(std::move(setter));
                continue;
            }
        }
        cls->members.push_back(std::move(member));
    }
    consume(JsTokenType::CloseBrace, "Expected '}' after class body.");
    finish_private_scope();
    set_source(*cls, source_token);
    m_functions[enclosing].strict = enclosing_strict;

    if (!cls->constructor) {
        // Default constructor: `constructor(...args) { super(...args); }` for a
        // derived class, an empty one otherwise.
        auto fn = std::make_shared<FunctionNode>();
        fn->name = cls->name;
        fn->is_class_constructor = true;
        fn->is_strict = true;
        fn->body = std::make_shared<BlockStmt>();
        if (cls->super_class) {
            fn->is_derived_constructor = true;
            FunctionParam rest;
            rest.rest = true;
            rest.target = std::make_unique<Pattern>();
            rest.target->name = "args";
            fn->params.push_back(std::move(rest));
            std::vector<std::unique_ptr<Expr>> args;
            auto rest_spread = std::make_unique<SpreadExpr>(std::make_unique<IdentifierExpr>("args"));
            rest_spread->synthesised = true;
            args.push_back(std::move(rest_spread));
            fn->body->statements.push_back(
                std::make_unique<ExprStmt>(std::make_unique<SuperCallExpr>(std::move(args))));
        }
        finish_params(*fn);
        cls->constructor = std::move(fn);
    }
    m_closure_count++;
    return cls;
}

// ---------------------------------------------------------------------------
// Patterns
// ---------------------------------------------------------------------------

std::unique_ptr<Pattern> JsParser::parse_binding_pattern() {
    js_check_stack();
    auto pattern = std::make_unique<Pattern>();
    FlagScope scope(m_no_in, false);
    if (match(JsTokenType::OpenBracket)) {
        pattern->kind = Pattern::Kind::Array;
        while (!check(JsTokenType::CloseBracket)) {
            PatternElement element;
            if (check(JsTokenType::Comma)) {
                advance();
                pattern->elements.push_back(std::move(element));   // hole
                continue;
            }
            if (match(JsTokenType::Ellipsis)) {
                element.rest = true;
                element.target = parse_binding_pattern();
                pattern->elements.push_back(std::move(element));
                if (!check(JsTokenType::CloseBracket)) fail("Rest element must be last element");
                break;
            }
            element.target = parse_binding_pattern();
            if (match(JsTokenType::Equal)) element.default_value = parse_assignment();
            pattern->elements.push_back(std::move(element));
            if (!check(JsTokenType::CloseBracket)) consume(JsTokenType::Comma, "Expected ',' in array pattern.");
        }
        consume(JsTokenType::CloseBracket, "Expected ']' after array pattern.");
        return pattern;
    }
    if (match(JsTokenType::OpenBrace)) {
        pattern->kind = Pattern::Kind::Object;
        while (!check(JsTokenType::CloseBrace)) {
            PatternElement element;
            if (match(JsTokenType::Ellipsis)) {
                element.rest = true;
                element.target = std::make_unique<Pattern>();
                element.target->name = consume_binding_identifier("a rest property name");
                pattern->elements.push_back(std::move(element));
                if (!check(JsTokenType::CloseBrace)) fail("Rest element must be last element");
                break;
            }
            bool key_is_identifier = check(JsTokenType::Identifier) || check(JsTokenType::Yield) ||
                                     check(JsTokenType::Await) || check(JsTokenType::Let);
            std::unique_ptr<Expr> computed;
            element.key = parse_property_name(computed);
            element.computed_key = std::move(computed);
            if (match(JsTokenType::Colon)) {
                element.target = parse_binding_pattern();
            } else {
                if (!key_is_identifier || element.computed_key) fail_unexpected();
                validate_binding_identifier(element.key, is_strict());
                element.target = std::make_unique<Pattern>();
                element.target->name = element.key;
            }
            if (match(JsTokenType::Equal)) element.default_value = parse_assignment();
            pattern->elements.push_back(std::move(element));
            if (!check(JsTokenType::CloseBrace)) consume(JsTokenType::Comma, "Expected ',' in object pattern.");
        }
        consume(JsTokenType::CloseBrace, "Expected '}' after object pattern.");
        return pattern;
    }
    pattern->name = consume_binding_identifier("a variable name");
    return pattern;
}

// Destructuring assignment is parsed as an array/object literal first and
// reinterpreted as a pattern once the `=` is seen (the "cover grammar").
std::unique_ptr<Pattern> JsParser::expr_to_pattern(std::unique_ptr<Expr> expr) {
    js_check_stack();
    if (expr && expr->explicitly_grouped &&
        (expr->kind == NodeKind::ArrayLiteral || expr->kind == NodeKind::ObjectLiteral ||
         expr->kind == NodeKind::Assign)) {
        fail("Invalid destructuring assignment target");
    }
    auto pattern = std::make_unique<Pattern>();
    switch (expr->kind) {
        case NodeKind::Identifier: {
            const std::string& name = static_cast<IdentifierExpr*>(expr.get())->name;
            if (name == "this") fail("Invalid destructuring assignment target");
            if (is_strict() && (name == "eval" || name == "arguments")) {
                fail("Assignment to eval or arguments is not allowed in strict mode");
            }
            pattern->name = name;
            return pattern;
        }
        case NodeKind::Member:
        case NodeKind::Index:
            pattern->kind = Pattern::Kind::Target;
            pattern->target = std::move(expr);
            return pattern;
        case NodeKind::Assign: {
            // Only reachable for a nested pattern that already carries its own
            // default; handled by the callers below.
            break;
        }
        case NodeKind::ArrayLiteral: {
            pattern->kind = Pattern::Kind::Array;
            auto* array = static_cast<ArrayLiteralExpr*>(expr.get());
            if (array->rest_trailing_comma) fail("Rest element must be last element");
            const size_t n = array->elements.size();
            for (size_t i = 0; i < n; ++i) {
                auto& item = array->elements[i];
                PatternElement element;
                if (!item) {
                    pattern->elements.push_back(std::move(element));
                    continue;
                }
                if (item->kind == NodeKind::Spread) {
                    if (i + 1 != n) fail("Rest element must be last element");
                    element.rest = true;
                    element.target = expr_to_pattern(std::move(static_cast<SpreadExpr*>(item.get())->argument));
                } else if (!item->explicitly_grouped && item->kind == NodeKind::Assign &&
                           static_cast<AssignExpr*>(item.get())->op == JsTokenType::Equal) {
                    auto* assign = static_cast<AssignExpr*>(item.get());
                    element.target = assign->pattern ? std::move(assign->pattern)
                                                     : expr_to_pattern(std::move(assign->target));
                    element.default_value = std::move(assign->value);
                } else {
                    element.target = expr_to_pattern(std::move(item));
                }
                pattern->elements.push_back(std::move(element));
            }
            return pattern;
        }
        case NodeKind::ObjectLiteral: {
            pattern->kind = Pattern::Kind::Object;
            auto* object = static_cast<ObjectLiteralExpr*>(expr.get());
            clear_cover_error(object);
            if (object->rest_trailing_comma) fail("Rest element must be last element");
            const size_t n = object->properties.size();
            for (size_t i = 0; i < n; ++i) {
                auto& prop = object->properties[i];
                PatternElement element;
                if (prop.kind == ObjectProperty::Kind::Spread) {
                    if (i + 1 != n) fail("Rest element must be last element");
                    if (!prop.value ||
                        (prop.value->kind != NodeKind::Identifier &&
                         prop.value->kind != NodeKind::Member &&
                         prop.value->kind != NodeKind::Index)) {
                        fail("Invalid destructuring assignment target");
                    }
                    element.rest = true;
                    element.target = expr_to_pattern(std::move(prop.value));
                    pattern->elements.push_back(std::move(element));
                    continue;
                }
                if (prop.kind != ObjectProperty::Kind::Init || prop.is_method) {
                    fail("Invalid destructuring assignment target");
                }
                element.key = prop.key;
                element.computed_key = std::move(prop.computed_key);
                if (!prop.value->explicitly_grouped && prop.value->kind == NodeKind::Assign &&
                    static_cast<AssignExpr*>(prop.value.get())->op == JsTokenType::Equal) {
                    auto* assign = static_cast<AssignExpr*>(prop.value.get());
                    element.target = assign->pattern ? std::move(assign->pattern)
                                                     : expr_to_pattern(std::move(assign->target));
                    element.default_value = std::move(assign->value);
                } else {
                    element.target = expr_to_pattern(std::move(prop.value));
                }
                pattern->elements.push_back(std::move(element));
            }
            return pattern;
        }
        default:
            break;
    }
    fail("Invalid destructuring assignment target");
}

// ---------------------------------------------------------------------------
// Expressions
// ---------------------------------------------------------------------------

std::unique_ptr<Expr> JsParser::parse_expression() {
    auto first = parse_assignment();
    if (!check(JsTokenType::Comma)) return first;
    std::vector<std::unique_ptr<Expr>> list;
    list.push_back(std::move(first));
    while (match(JsTokenType::Comma)) list.push_back(parse_assignment());
    return std::make_unique<SequenceExpr>(std::move(list));
}

// `arguments`, `super` and `new.target` belong to the nearest function that is
// not an arrow function.
FunctionNode* JsParser::nearest_non_arrow_function() {
    for (auto it = m_functions.rbegin(); it != m_functions.rend(); ++it) {
        if (!it->is_arrow) return it->fn;
    }
    return nullptr;
}

bool JsParser::is_arrow_ahead() const {
    if (!check(JsTokenType::OpenParen)) return false;
    int close = m_match[m_current];
    return close >= 0 && static_cast<size_t>(close) + 1 < m_tokens.size() &&
           m_tokens[static_cast<size_t>(close) + 1].type == JsTokenType::Arrow &&
           !m_tokens[static_cast<size_t>(close) + 1].newline_before;
}


// Valid simple assignment targets are identifiers (excluding `this`), `a.b`, `a[b]`, and `super.b`.
bool JsParser::is_assignable(const Expr* expr) {
    if (!expr) return false;
    if (expr->kind == NodeKind::Identifier) {
        return static_cast<const IdentifierExpr*>(expr)->name != "this";
    }
    return expr->kind == NodeKind::Member || expr->kind == NodeKind::Index ||
           expr->kind == NodeKind::SuperMember;
}

std::unique_ptr<Expr> JsParser::parse_assignment() {
    js_check_stack();
    const int line = peek().line;

    // Arrow functions.
    if (is_label_token(peek().type) &&
        peek(1).type == JsTokenType::Arrow && !peek(1).newline_before) {
        auto fn = parse_arrow_function(false);
        return std::make_unique<FunctionExpr>(std::move(fn));
    }
    if (check(JsTokenType::Identifier)) {
        if (check_identifier("async") && !peek(1).newline_before) {
            if ((peek(1).type == JsTokenType::Identifier || peek(1).type == JsTokenType::Yield ||
                 peek(1).type == JsTokenType::Await || peek(1).type == JsTokenType::Let) &&
                peek(2).type == JsTokenType::Arrow && !peek(2).newline_before) {
                advance();
                return std::make_unique<FunctionExpr>(parse_arrow_function(true));
            }
            if (peek(1).type == JsTokenType::OpenParen) {
                int close = m_match[m_current + 1];
                if (close >= 0 && m_tokens[static_cast<size_t>(close) + 1].type == JsTokenType::Arrow &&
                    !m_tokens[static_cast<size_t>(close) + 1].newline_before) {
                    advance();
                    return std::make_unique<FunctionExpr>(parse_arrow_function(true));
                }
            }
        }
    }
    if (is_arrow_ahead()) {
        return std::make_unique<FunctionExpr>(parse_arrow_function(false));
    }

    if (check(JsTokenType::Yield) && !m_functions.empty() &&
        (m_functions.back().is_generator || m_functions.back().forbid_yield)) {
        if (m_functions.back().in_params) {
            fail("Yield expression not allowed in formal parameter");
        }
        if (m_functions.back().is_generator) {
            advance();
            bool delegate = !peek().newline_before && match(JsTokenType::Star);
            std::unique_ptr<Expr> argument;
            switch (peek().type) {
                case JsTokenType::Semicolon:
                case JsTokenType::CloseParen:
                case JsTokenType::CloseBrace:
                case JsTokenType::CloseBracket:
                case JsTokenType::Comma:
                case JsTokenType::Colon:
                case JsTokenType::Eof:
                case JsTokenType::TemplateMiddle:
                case JsTokenType::TemplateTail:
                    break;
                default:
                    if (!peek().newline_before || delegate) argument = parse_assignment();
                    break;
            }
            return std::make_unique<YieldExpr>(std::move(argument), delegate);
        }
    }

    auto left = parse_conditional();

    switch (peek().type) {
        case JsTokenType::Equal:
        case JsTokenType::PlusEqual:
        case JsTokenType::MinusEqual:
        case JsTokenType::StarEqual:
        case JsTokenType::SlashEqual:
        case JsTokenType::PercentEqual:
        case JsTokenType::PowerEqual:
        case JsTokenType::ShiftLeftEqual:
        case JsTokenType::ShiftRightEqual:
        case JsTokenType::ShiftRightUnsignedEqual:
        case JsTokenType::AmpEqual:
        case JsTokenType::PipeEqual:
        case JsTokenType::CaretEqual:
        case JsTokenType::AmpAmpEqual:
        case JsTokenType::PipePipeEqual:
        case JsTokenType::NullishEqual:
            break;
        default:
            return left;
    }

    JsTokenType op = advance().type;
    // Right-associative, so `a = b = c` nests as `a = (b = c)`.
    if (op == JsTokenType::Equal && !left->explicitly_grouped &&
        (left->kind == NodeKind::ArrayLiteral || left->kind == NodeKind::ObjectLiteral)) {
        auto pattern = expr_to_pattern(std::move(left));
        auto value = parse_assignment();
        auto assign = std::make_unique<AssignExpr>(nullptr, std::move(value), op);
        assign->pattern = std::move(pattern);
        assign->line = line;
        return assign;
    }
    if (!is_assignable(left.get()) && is_call_expression(left.get()) && !is_strict()) {
        // Two shapes keep the parse-time SyntaxError (§13.15.5; Phase
        // 1782): a logical assignment requires a *simple* target, and a
        // call is not simple; and a tagged template's
        // AssignmentTargetType is invalid outright, where a plain
        // call's has the runtime form below. Both fall through to the
        // fail() after this block.
        const bool logical_op = op == JsTokenType::AmpAmpEqual || op == JsTokenType::PipePipeEqual ||
                                op == JsTokenType::NullishEqual;
        if (!logical_op && left->kind != NodeKind::TaggedTemplate) {
            // Sloppy web-compat: evaluate the call, then throw before the
            // right-hand side. The right-hand side is still parsed -- its
            // tokens must be consumed -- and discarded unevaluated.
            (void)parse_assignment();
            return wrap_call_assignment_target(std::move(left));
        }
    }
    if (!is_assignable(left.get())) fail("Invalid left-hand side in assignment");
    if (left->kind == NodeKind::Identifier && is_strict()) {
        const std::string& name = static_cast<const IdentifierExpr*>(left.get())->name;
        if (name == "eval" || name == "arguments") {
            fail("Assignment to eval or arguments is not allowed in strict mode");
        }
    }
    auto value = parse_assignment();
    auto assign = std::make_unique<AssignExpr>(std::move(left), std::move(value), op);
    assign->line = line;
    return assign;
}

std::unique_ptr<Expr> JsParser::parse_conditional() {
    auto test = parse_binary(1);
    if (!match(JsTokenType::Question)) return test;
    std::unique_ptr<Expr> consequent;
    {
        FlagScope scope(m_no_in, false);
        consequent = parse_assignment();
    }
    consume(JsTokenType::Colon, "Expected ':' in conditional expression.");
    auto alternate = parse_assignment();
    return std::make_unique<ConditionalExpr>(std::move(test), std::move(consequent), std::move(alternate));
}

int JsParser::binary_precedence(JsTokenType type) {
    switch (type) {
        case JsTokenType::Nullish: return 1;
        case JsTokenType::PipePipe: return 2;
        case JsTokenType::AmpAmp: return 3;
        case JsTokenType::Pipe: return 4;
        case JsTokenType::Caret: return 5;
        case JsTokenType::Amp: return 6;
        case JsTokenType::EqualEqual:
        case JsTokenType::NotEqual:
        case JsTokenType::StrictEqual:
        case JsTokenType::StrictNotEqual: return 7;
        case JsTokenType::Less:
        case JsTokenType::LessEqual:
        case JsTokenType::Greater:
        case JsTokenType::GreaterEqual:
        case JsTokenType::InstanceOf:
        case JsTokenType::In: return 8;
        case JsTokenType::ShiftLeft:
        case JsTokenType::ShiftRight:
        case JsTokenType::ShiftRightUnsigned: return 9;
        case JsTokenType::Plus:
        case JsTokenType::Minus: return 10;
        case JsTokenType::Star:
        case JsTokenType::Slash:
        case JsTokenType::Percent: return 11;
        case JsTokenType::Power: return 12;
        default: return 0;
    }
}

namespace {
bool is_unparenthesized(const Expr* expr, JsTokenType op) {
    return expr && !expr->explicitly_grouped && expr->kind == NodeKind::Binary &&
           static_cast<const BinaryExpr*>(expr)->op == op;
}
}

std::unique_ptr<Expr> JsParser::parse_binary(int min_precedence) {
    // `#p in obj` is the only place a private name stands on its own, and it is
    // a relational expression: it asks whether the object carries the brand.
    std::unique_ptr<Expr> left;
    if (check(JsTokenType::PrivateName)) {
        const std::string name = check_private_name(peek().text) ? advance().text : std::string();
        if (m_no_in) fail("Unexpected 'in'");
        consume(JsTokenType::In, "Expected 'in' after a private name");
        if (check(JsTokenType::PrivateName)) fail("Unexpected private name");
        auto object = parse_binary(binary_precedence(JsTokenType::In) + 1);
        left = std::make_unique<PrivateInExpr>(std::move(object), name);
    } else {
        left = parse_unary();
    }
    while (true) {
        JsTokenType type = peek().type;
        int precedence = binary_precedence(type);
        if (precedence == 0 || precedence < min_precedence) break;
        if (type == JsTokenType::In && m_no_in) break;
        // `-2 ** 2` could mean (-2) ** 2 or -(2 ** 2), so the grammar allows
        // neither: a unary operator may not sit directly left of `**`.
        if (type == JsTokenType::Power && !left->explicitly_grouped &&
            (left->kind == NodeKind::Unary || left->kind == NodeKind::Await)) {
            fail("Unary operator used immediately before exponentiation expression. "
                 "Parenthesis must be used to disambiguate operator precedence");
        }
        advance();
        // `**` is right-associative; everything else is left-associative.
        auto right = parse_binary(type == JsTokenType::Power ? precedence : precedence + 1);

        if (type == JsTokenType::Nullish || type == JsTokenType::PipePipe || type == JsTokenType::AmpAmp) {
            bool mixes;
            if (type == JsTokenType::Nullish) {
                mixes = is_unparenthesized(left.get(), JsTokenType::PipePipe) ||
                        is_unparenthesized(left.get(), JsTokenType::AmpAmp) ||
                        is_unparenthesized(right.get(), JsTokenType::PipePipe) ||
                        is_unparenthesized(right.get(), JsTokenType::AmpAmp);
            } else {
                mixes = is_unparenthesized(left.get(), JsTokenType::Nullish) ||
                        is_unparenthesized(right.get(), JsTokenType::Nullish);
            }
            if (mixes) fail("Cannot mix '?\?' with '||' or '&&' without parentheses.");
        }
        left = std::make_unique<BinaryExpr>(std::move(left), type, std::move(right));
    }
    return left;
}

std::unique_ptr<Expr> JsParser::parse_unary() {
    js_check_stack();
    switch (peek().type) {
        case JsTokenType::Bang:
        case JsTokenType::Minus:
        case JsTokenType::Plus:
        case JsTokenType::Tilde:
        case JsTokenType::Typeof:
        case JsTokenType::Void:
        case JsTokenType::Delete: {
            JsTokenType op = advance().type;
            auto operand = parse_unary();
            // A private field is not a property, so there is nothing to delete;
            // the language makes it a syntax error rather than a silent `true`.
            if (op == JsTokenType::Delete && operand->kind == NodeKind::Member &&
                static_cast<const MemberExpr*>(operand.get())->private_name) {
                fail("Private fields can not be deleted");
            }
            // `delete name` is an early error in strict code: a binding is not
            // a property, and the language refuses to look as if it were.
            // `this` is not an identifier here (the parser keeps it as one
            // node kind), and is not a reference to delete either.
            if (op == JsTokenType::Delete && operand->kind == NodeKind::Identifier) {
                const std::string& name = static_cast<const IdentifierExpr*>(operand.get())->name;
                if (name != "this" && is_strict()) fail("Delete of an unqualified identifier in strict mode.");
            }
            return std::make_unique<UnaryExpr>(op, std::move(operand));
        }
        // Prefix increment/decrement: `++i` yields the value *after* the change.
        case JsTokenType::PlusPlus:
        case JsTokenType::MinusMinus: {
            JsTokenType op = advance().type;
            auto target = parse_unary();
            // A tagged template is never a target, in any mode (Phase
            // 1782); a plain call keeps the runtime form in sloppy code.
            if (target->kind == NodeKind::TaggedTemplate) {
                fail("Invalid left-hand side expression in prefix operation");
            }
            if (!is_assignable(target.get()) && is_call_expression(target.get()) && !is_strict()) {
                return wrap_call_assignment_target(std::move(target));
            }
            if (!is_assignable(target.get())) fail("Invalid left-hand side expression in prefix operation");
            if (target->kind == NodeKind::Identifier && is_strict()) {
                const std::string& name = static_cast<const IdentifierExpr*>(target.get())->name;
                if (name == "eval" || name == "arguments") {
                    fail("Assignment to eval or arguments is not allowed in strict mode");
                }
            }
            return std::make_unique<UpdateExpr>(std::move(target), op, /*prefix=*/true);
        }
        case JsTokenType::Await: {
            if (!m_functions.empty() && (m_functions.back().is_async || m_functions.back().forbid_await)) {
                if (m_functions.back().in_params) {
                    fail("Illegal await-expression in formal parameters of async function");
                }
                if (m_functions.back().is_async) {
                    advance();
                    // Unlike `arguments`, await belongs to the innermost function,
                    // arrow or not. When `fn` is null we are at module top level.
                    if (m_functions.back().fn) {
                        m_functions.back().fn->uses_await = true;
                    } else {
                        m_has_top_level_await = true;
                    }
                    auto operand = parse_unary();
                    return std::make_unique<AwaitExpr>(std::move(operand));
                }
            }
            return parse_postfix();
        }
        default:
            return parse_postfix();
    }
}

std::unique_ptr<Expr> JsParser::parse_postfix() {
    auto expr = parse_call_or_member();
    // Postfix: `i++` yields the value *before* the change. A line break before
    // the operator ends the expression instead (restricted production).
    if ((check(JsTokenType::PlusPlus) || check(JsTokenType::MinusMinus)) && !peek().newline_before) {
        JsTokenType op = advance().type;
        if (expr->kind == NodeKind::TaggedTemplate) {
            fail("Invalid left-hand side expression in postfix operation");
        }
        if (!is_assignable(expr.get()) && is_call_expression(expr.get()) && !is_strict()) {
            return wrap_call_assignment_target(std::move(expr));
        }
        if (!is_assignable(expr.get())) fail("Invalid left-hand side expression in postfix operation");
        if (expr->kind == NodeKind::Identifier && is_strict()) {
            const std::string& name = static_cast<const IdentifierExpr*>(expr.get())->name;
            if (name == "eval" || name == "arguments") {
                fail("Assignment to eval or arguments is not allowed in strict mode");
            }
        }
        return std::make_unique<UpdateExpr>(std::move(expr), op, /*prefix=*/false);
    }
    return expr;
}

std::vector<std::unique_ptr<Expr>> JsParser::parse_arguments() {
    consume(JsTokenType::OpenParen, "Expected '(' before arguments.");
    FlagScope scope(m_no_in, false);
    std::vector<std::unique_ptr<Expr>> args;
    while (!check(JsTokenType::CloseParen)) {
        if (match(JsTokenType::Ellipsis)) {
            args.push_back(std::make_unique<SpreadExpr>(parse_assignment()));
        } else {
            args.push_back(parse_assignment());
        }
        if (!match(JsTokenType::Comma)) break;
    }
    consume(JsTokenType::CloseParen, "Expected ')' after arguments.");
    return args;
}

// Called at a `new` token.
std::unique_ptr<Expr> JsParser::parse_new() {
    js_check_stack();
    advance();
    if (match(JsTokenType::Dot)) {
        if (!match_identifier("target")) fail_unexpected();
        if (m_functions.empty() || !m_functions.back().allow_new_target) {
            fail("'new.target' expression is not allowed here");
        }
        if (auto* fn = nearest_non_arrow_function()) fn->uses_new_target = true;
        return std::make_unique<NewTargetExpr>();
    }
    std::unique_ptr<Expr> callee = check(JsTokenType::New) ? parse_new() : parse_primary();
    // `new import(x)` is a SyntaxError: §13.3 rules an Import Call out of
    // `NewExpression`, and the restriction does not follow the parentheses --
    // `new (import(x))` is a TypeError at run time, and that one parses.
    if (callee && callee->kind == NodeKind::ImportCall && !callee->explicitly_grouped) {
        fail("Cannot use new with import");
    }
    // Member accesses bind tighter than the argument list: `new a.b.C(x)`.
    while (true) {
        if (match(JsTokenType::Dot)) {
            if (!(check(JsTokenType::Identifier) || check(JsTokenType::PrivateName) || peek().is_keyword)) fail_unexpected();
            auto member = std::make_unique<MemberExpr>(std::move(callee), advance().text);
            member->private_name = check_private_name(member->property);
            callee = std::move(member);
        } else if (check(JsTokenType::OpenBracket)) {
            advance();
            FlagScope scope(m_no_in, false);
            auto index = parse_expression();
            consume(JsTokenType::CloseBracket, "Expected ']' after index expression.");
            callee = std::make_unique<IndexExpr>(std::move(callee), std::move(index));
        } else if (check(JsTokenType::NoSubstitutionTemplate) || check(JsTokenType::TemplateHead)) {
            // MemberExpression : MemberExpression TemplateLiteral -- a tagged
            // template is a member expression, so `new tag`...`` constructs
            // the tag with the template object first in the arguments
            // (§13.3.2.1). The template after `new tag` used to be a separate
            // expression, which made `new tag`...`` a construct of the tag
            // with no arguments at all.
            callee = parse_template(std::move(callee));
        } else {
            break;
        }
    }
    std::vector<std::unique_ptr<Expr>> args;
    if (check(JsTokenType::OpenParen)) args = parse_arguments();
    return std::make_unique<NewExpr>(std::move(callee), std::move(args));
}

std::unique_ptr<Expr> JsParser::parse_call_or_member() {
    const int line = peek().line;
    std::unique_ptr<Expr> expr = check(JsTokenType::New) ? parse_new() : parse_primary();
    bool has_optional_link = false;

    while (true) {
        if (match(JsTokenType::Dot)) {
            if (!(check(JsTokenType::Identifier) || check(JsTokenType::PrivateName) || peek().is_keyword)) fail_unexpected();
            auto member = std::make_unique<MemberExpr>(std::move(expr), advance().text);
            member->private_name = check_private_name(member->property);
            expr = std::move(member);
        } else if (match(JsTokenType::QuestionDot)) {
            has_optional_link = true;
            if (check(JsTokenType::OpenParen)) {
                auto call = std::make_unique<CallExpr>(std::move(expr), parse_arguments());
                call->optional = true;
                expr = std::move(call);
            } else if (match(JsTokenType::OpenBracket)) {
                FlagScope scope(m_no_in, false);
                auto index = parse_expression();
                consume(JsTokenType::CloseBracket, "Expected ']' after index expression.");
                auto node = std::make_unique<IndexExpr>(std::move(expr), std::move(index));
                node->optional = true;
                expr = std::move(node);
            } else {
                if (!(check(JsTokenType::Identifier) || check(JsTokenType::PrivateName) || peek().is_keyword)) fail_unexpected();
                auto node = std::make_unique<MemberExpr>(std::move(expr), advance().text);
                node->private_name = check_private_name(node->property);
                node->optional = true;
                expr = std::move(node);
            }
        } else if (check(JsTokenType::OpenBracket)) {
            advance();
            FlagScope scope(m_no_in, false);
            auto index = parse_expression();
            consume(JsTokenType::CloseBracket, "Expected ']' after index expression.");
            expr = std::make_unique<IndexExpr>(std::move(expr), std::move(index));
        } else if (check(JsTokenType::OpenParen)) {
            // A call of the identifier `eval` may run code that names
            // `arguments`, `new.target` or `super`, and the string it is
            // given is only known when it runs. The function it is written in
            // therefore has to hoist those bindings even though its own body
            // does not mention them.
            const bool calls_eval = expr->kind == NodeKind::Identifier &&
                                    static_cast<IdentifierExpr*>(expr.get())->name == "eval";
            auto call = std::make_unique<CallExpr>(std::move(expr), parse_arguments());
            if (calls_eval) {
                // Only this non-optional spelling can be a direct eval. Save
                // the syntactic `super` capability with the call so the text
                // is parsed in the same context if the runtime value is eval.
                if (!m_functions.empty()) {
                    call->direct_eval_allows_super_property = m_functions.back().allow_super_property;
                    call->direct_eval_allows_super_call = m_functions.back().allow_super_call;
                    call->direct_eval_allows_new_target = m_functions.back().allow_new_target;
                    call->direct_eval_forbid_arguments = m_functions.back().forbid_arguments;
                }
                if (auto* fn = nearest_non_arrow_function()) {
                    fn->uses_arguments = true;
                    fn->uses_new_target = true;
                    fn->uses_super = true;
                }
            }
            expr = std::move(call);
        } else if (check(JsTokenType::NoSubstitutionTemplate) || check(JsTokenType::TemplateHead)) {
            // ECMA-262 §13.3.9.1: tagged template literals are forbidden in an OptionalChain.
            if (has_optional_link) {
                fail("Invalid tagged template on optional chain");
            }
            expr = parse_template(std::move(expr));
        } else {
            break;
        }
        expr->line = line;
    }

    if (has_optional_link) return std::make_unique<OptionalChainExpr>(std::move(expr));
    return expr;
}

// Called at a NoSubstitutionTemplate or TemplateHead token.
std::unique_ptr<Expr> JsParser::parse_template(std::unique_ptr<Expr> tag) {
    std::vector<std::string> cooked;
    std::vector<uint8_t> cooked_invalid;
    std::vector<std::string> raw;
    std::vector<std::unique_ptr<Expr>> expressions;

    auto push_segment = [&](const JsToken& t) {
        if (!tag && t.has_invalid_template_escape) {
            fail("Invalid escape sequence in template string");
        }
        cooked.push_back(t.text);
        cooked_invalid.push_back(t.has_invalid_template_escape ? 1 : 0);
        raw.push_back(t.raw);
    };

    const JsToken& first = advance();
    push_segment(first);
    if (first.type == JsTokenType::TemplateHead) {
        while (true) {
            {
                FlagScope scope(m_no_in, false);
                expressions.push_back(parse_expression());
            }
            if (check(JsTokenType::TemplateMiddle)) {
                push_segment(advance());
            } else if (check(JsTokenType::TemplateTail)) {
                push_segment(advance());
                break;
            } else {
                fail("Expected '}' or the closing backtick in template literal.");
            }
        }
    }

    if (tag) {
        auto node = std::make_unique<TaggedTemplateExpr>();
        node->tag = std::move(tag);
        node->cooked = std::move(cooked);
        node->cooked_invalid = std::move(cooked_invalid);
        node->raw = std::move(raw);
        node->expressions = std::move(expressions);
        if (m_source) {
            node->source = m_source;
            node->site_start = first.start;
        }
        return node;
    }

    std::vector<std::unique_ptr<Expr>> parts;
    for (size_t i = 0; i < cooked.size(); ++i) {
        parts.push_back(std::make_unique<LiteralExpr>(JsValue::make_string(cooked[i])));
        if (i < expressions.size()) parts.push_back(std::move(expressions[i]));
    }
    return std::make_unique<TemplateLiteralExpr>(std::move(parts));
}

// Called with the opening bracket already consumed.
std::unique_ptr<Expr> JsParser::parse_array_literal() {
    FlagScope scope(m_no_in, false);
    std::vector<std::unique_ptr<Expr>> elements;
    bool rest_trailing_comma = false;
    while (!check(JsTokenType::CloseBracket)) {
        if (check(JsTokenType::Comma)) {
            advance();
            elements.push_back(nullptr);      // hole: `[1, , 3]`
            continue;
        }
        bool is_spread = false;
        if (match(JsTokenType::Ellipsis)) {
            is_spread = true;
            elements.push_back(std::make_unique<SpreadExpr>(parse_assignment()));
        } else {
            elements.push_back(parse_assignment());
        }
        if (!check(JsTokenType::CloseBracket)) {
            consume(JsTokenType::Comma, "Expected ',' or ']' in array literal.");
            if (is_spread && check(JsTokenType::CloseBracket)) rest_trailing_comma = true;
        }
    }
    consume(JsTokenType::CloseBracket, "Expected ']' after array elements.");
    auto node = std::make_unique<ArrayLiteralExpr>(std::move(elements));
    node->rest_trailing_comma = rest_trailing_comma;
    return node;
}

// Called with the opening brace already consumed.
std::unique_ptr<Expr> JsParser::parse_object_literal() {
    FlagScope scope(m_no_in, false);
    std::vector<ObjectProperty> properties;
    bool rest_trailing_comma = false;
    bool saw_cover_init = false;
    int cover_init_line = 0;
    int proto_count = 0;
    int proto_dup_line = 0;

    auto can_follow_modifier = [&]() {
        const JsToken& next = peek(1);
        return next.type != JsTokenType::OpenParen && next.type != JsTokenType::Colon &&
               next.type != JsTokenType::Comma && next.type != JsTokenType::CloseBrace &&
               next.type != JsTokenType::Equal;
    };

    while (!check(JsTokenType::CloseBrace)) {
        ObjectProperty prop;
        const int prop_line = peek().line;
        if (match(JsTokenType::Ellipsis)) {
            prop.kind = ObjectProperty::Kind::Spread;
            prop.value = parse_assignment();
            properties.push_back(std::move(prop));
            if (!check(JsTokenType::CloseBrace)) {
                consume(JsTokenType::Comma, "Expected ',' or '}' in object literal.");
                if (check(JsTokenType::CloseBrace)) rest_trailing_comma = true;
            }
            continue;
        }

        bool is_async = false;
        bool is_generator = false;
        const size_t property_token = m_current;
        if (check_identifier("async") && can_follow_modifier() && !peek(1).newline_before) {
            advance();
            is_async = true;
        }
        if (match(JsTokenType::Star)) is_generator = true;
        if ((check_identifier("get") || check_identifier("set")) && can_follow_modifier()) {
            prop.kind = advance().text == "get" ? ObjectProperty::Kind::Getter : ObjectProperty::Kind::Setter;
        }

        const bool key_is_identifier = check(JsTokenType::Identifier) ||
                                       check(JsTokenType::Yield) || check(JsTokenType::Await) || check(JsTokenType::Let);
        if (!is_property_name_token()) fail_unexpected();
        prop.key = parse_property_name(prop.computed_key, /*allow_private=*/false);

        if (prop.kind != ObjectProperty::Kind::Init) {
            if (is_async || is_generator) fail_unexpected();
            auto fn = parse_method(false, false, /*allow_super_property=*/true);
            if (prop.kind == ObjectProperty::Kind::Getter && !fn->params.empty()) {
                fail("Getter must not have any formal parameters.");
            }
            if (prop.kind == ObjectProperty::Kind::Setter &&
                (fn->params.size() != 1 || fn->params[0].rest)) {
                fail("Setter must have exactly one formal parameter.");
            }
            set_source(*fn, property_token);
            fn->name = prop.key;
            prop.value = std::make_unique<FunctionExpr>(std::move(fn));
        } else if (check(JsTokenType::OpenParen) || is_async || is_generator) {
            auto fn = parse_method(is_async, is_generator, /*allow_super_property=*/true);
            set_source(*fn, property_token);
            fn->name = prop.key;
            prop.is_method = true;
            prop.value = std::make_unique<FunctionExpr>(std::move(fn));
        } else if (match(JsTokenType::Colon)) {
            if (!prop.computed_key && prop.key == "__proto__") {
                if (++proto_count > 1 && proto_dup_line == 0) proto_dup_line = prop_line;
            }
            prop.value = parse_assignment();
        } else {
            // Shorthand `{a}`; `{a = 1}` is only meaningful as a pattern.
            if (!key_is_identifier || prop.computed_key) fail_unexpected();
            validate_identifier(prop.key, is_strict());
            prop.shorthand = true;
            if (prop.key == "arguments") {
                if (!m_functions.empty() && m_functions.back().forbid_arguments) {
                    fail("'arguments' is not allowed in class field initializer or static initialization block");
                }
                if (auto* fn = nearest_non_arrow_function()) fn->uses_arguments = true;
            }
            auto ident = std::make_unique<IdentifierExpr>(prop.key);
            if (match(JsTokenType::Equal)) {
                if (!saw_cover_init) {
                    saw_cover_init = true;
                    cover_init_line = prop_line;
                }
                prop.value = std::make_unique<AssignExpr>(std::move(ident), parse_assignment());
            } else {
                prop.value = std::move(ident);
            }
        }
        properties.push_back(std::move(prop));
        if (!check(JsTokenType::CloseBrace)) consume(JsTokenType::Comma, "Expected ',' or '}' in object literal.");
    }
    consume(JsTokenType::CloseBrace, "Expected '}' after object literal.");
    auto node = std::make_unique<ObjectLiteralExpr>(std::move(properties));
    node->rest_trailing_comma = rest_trailing_comma;
    if (saw_cover_init) {
        m_pending_cover_errors.push_back({node.get(), cover_init_line, "Invalid shorthand property initializer"});
    }
    if (proto_count > 1) {
        m_pending_cover_errors.push_back(
            {node.get(), proto_dup_line, "Duplicate __proto__ fields are not allowed in object literals"});
    }
    return node;
}

std::unique_ptr<Expr> JsParser::parse_primary() {
    js_check_stack();
    const JsToken& token = peek();
    const int line = token.line;
    std::unique_ptr<Expr> result;

    switch (token.type) {
        case JsTokenType::Number: {
            const JsToken& t = advance();
            if (t.is_bigint) {
                // The lexer has taken the `n` suffix; the digits are a
                // StrIntegerLiteral with the suffix off. Nothing the lexer
                // accepted fails this parse, and a throw here would be a
                // runtime error during compilation — so it is a syntax error.
                std::string text = t.text;
                text.pop_back();
                JsValue digits;
                try {
                    // Separators are legal here — the lexer has already
                    // checked where they may stand — and nowhere else.
                    digits = bigint_from_string(text, /*allow_separators=*/true);
                } catch (const JsThrow&) {
                    fail("Invalid or unexpected token");
                }
                result = std::make_unique<LiteralExpr>(digits);
                break;
            }
            if (is_strict() && t.is_legacy_octal) {
                fail("Octal literals are not allowed in strict mode");
            }
            result = std::make_unique<LiteralExpr>(JsValue::make_number(t.number_value));
            break;
        }
        case JsTokenType::String: {
            const JsToken& t = advance();
            if (is_strict() && t.is_legacy_octal) {
                fail("Octal escape sequences are not allowed in strict mode");
            }
            result = std::make_unique<LiteralExpr>(JsValue::make_string(t.text));
            break;
        }
        case JsTokenType::True:
            advance();
            result = std::make_unique<LiteralExpr>(JsValue::make_boolean(true));
            break;
        case JsTokenType::False:
            advance();
            result = std::make_unique<LiteralExpr>(JsValue::make_boolean(false));
            break;
        case JsTokenType::Null:
            advance();
            result = std::make_unique<LiteralExpr>(JsValue::make_null());
            break;
        case JsTokenType::Undefined:
            advance();
            result = std::make_unique<LiteralExpr>(JsValue::make_undefined());
            break;
        case JsTokenType::This:
            advance();
            result = std::make_unique<IdentifierExpr>("this");
            break;
        case JsTokenType::Identifier: {
            if (check_identifier("async") && peek(1).type == JsTokenType::Function && !peek(1).newline_before) {
                advance();
                advance();
                result = std::make_unique<FunctionExpr>(parse_function(true, false));
                break;
            }
            std::string name = advance().text;
            validate_identifier(name, is_strict());
            if (name == "arguments") {
                if (!m_functions.empty() && m_functions.back().forbid_arguments) {
                    fail("'arguments' is not allowed in class field initializer or static initialization block");
                }
                if (auto* fn = nearest_non_arrow_function()) fn->uses_arguments = true;
            }
            result = std::make_unique<IdentifierExpr>(std::move(name));
            break;
        }
        case JsTokenType::Import: {
            // On the expression path only an Import Call can reach here -- the
            // statement path refused everything else before it got this far.
            // §13.3.12: `import` belongs to the call, so what follows it is an
            // argument list and nothing else; `import.meta` falls in as an
            // expected-')' error.
            advance();
            if (!check(JsTokenType::OpenParen)) fail_unexpected();
            advance();
            FlagScope scope(m_no_in, false);
            auto specifier = parse_assignment();
            std::unique_ptr<Expr> options;
            if (match(JsTokenType::Comma)) {
                // ES2025 §13.3.12: the second argument is the ImportCallOptions
                // bag; it is an expression evaluated at run time, and whether
                // it holds an object (and a string-valued `with`) is a runtime
                // TypeError, not a parse error. Both argument lists take a
                // trailing comma (`import(x,)`, `import(x, {})`,).
                if (!check(JsTokenType::CloseParen)) {
                    options = parse_assignment();
                    match(JsTokenType::Comma);
                }
            }
            if (check(JsTokenType::Ellipsis)) fail("import() does not take a spread argument");
            consume(JsTokenType::CloseParen, "Expected ')' after the import() specifier.");
            auto call = std::make_unique<ImportCallExpr>(std::move(specifier));
            call->options = std::move(options);
            result = std::move(call);
            break;
        }
        case JsTokenType::Yield:
        case JsTokenType::Await:
        case JsTokenType::Let: {
            // Outside the contexts that reserve them these are plain names.
            std::string name = advance().text;
            validate_identifier(name, is_strict());
            result = std::make_unique<IdentifierExpr>(std::move(name));
            break;
        }
        case JsTokenType::OpenParen: {
            advance();
            FlagScope scope(m_no_in, false);
            result = parse_expression();
            consume(JsTokenType::CloseParen, "Expected ')' after expression.");
            result->explicitly_grouped = true;
            return result;
        }
        case JsTokenType::OpenBracket:
            advance();
            result = parse_array_literal();
            break;
        case JsTokenType::OpenBrace:
            advance();
            result = parse_object_literal();
            break;
        case JsTokenType::Function:
            advance();
            result = std::make_unique<FunctionExpr>(parse_function(false, false));
            break;
        case JsTokenType::Class:
        case JsTokenType::At: {
            // A decorated class expression: decorators first, then `class`.
            const size_t first_token = m_current;
            std::vector<std::shared_ptr<Expr>> decorators;
            if (check(JsTokenType::At)) decorators = parse_decorator_list();
            consume(JsTokenType::Class, "Expected 'class' after the decorator list.");
            result = std::make_unique<ClassExpr>(
                parse_class(false, std::move(decorators), first_token));
            break;
        }
        case JsTokenType::NoSubstitutionTemplate:
        case JsTokenType::TemplateHead:
            result = parse_template(nullptr);
            break;
        case JsTokenType::Regex: {
            const JsToken& t = advance();
            std::string regex_err;
            if (!js_regexp_validate(t.text, t.flags, regex_err)) {
                fail(regex_err);
            }
            result = std::make_unique<RegexLiteralExpr>(t.text, t.flags);
            break;
        }
        case JsTokenType::Super: {
            advance();
            const bool allows_property = !m_functions.empty() && m_functions.back().allow_super_property;
            const bool allows_call = !m_functions.empty() && m_functions.back().allow_super_call;
            const bool is_call = check(JsTokenType::OpenParen);
            // `super()` is legal in one place only: a derived constructor, so
            // that is exactly what allow_super_call is set for (§15.7.1). A
            // method of a derived class or an object literal has a home object
            // so `super.x` is allowed there, while any other function body or
            // top-level script refuses both at parse time (unless direct eval
            // inherited the caller's permission).
            if (is_call && !allows_call) fail("'super' keyword unexpected here");
            if (!is_call && !allows_property) fail("'super' keyword unexpected here");
            if (auto* fn = nearest_non_arrow_function()) fn->uses_super = true;
            if (is_call) {
                result = std::make_unique<SuperCallExpr>(parse_arguments());
            } else if (match(JsTokenType::Dot)) {
                if (!(check(JsTokenType::Identifier) || peek().is_keyword)) fail_unexpected();
                result = std::make_unique<SuperMemberExpr>(advance().text, nullptr);
            } else if (match(JsTokenType::OpenBracket)) {
                FlagScope scope(m_no_in, false);
                auto computed = parse_expression();
                consume(JsTokenType::CloseBracket, "Expected ']' after super index.");
                result = std::make_unique<SuperMemberExpr>(std::string(), std::move(computed));
            } else {
                fail("'super' keyword unexpected here");
            }
            break;
        }
        default:
            fail_unexpected();
    }
    result->line = line;
    return result;
}

} // namespace litebird
