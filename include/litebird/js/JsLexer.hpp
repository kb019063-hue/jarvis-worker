#pragma once

#include <stdexcept>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

enum class JsTokenType {
    Eof,
    Number,
    String,
    Identifier,
    EscapedKeyword, // reserved word written with \u escape: valid only as IdentifierName
    Regex,          // text = pattern, flags = flags
    PrivateName,    // #name (text includes the '#')

    // Keywords. Contextual keywords (of, async, static, get, set) are lexed as
    // Identifier and recognised by the parser, so they stay usable as names.
    Let,
    Var,
    Const,
    Function,
    Return,
    If,
    Else,
    While,
    Do,
    For,
    In,
    New,
    True,
    False,
    Null,
    Undefined,
    Typeof,
    InstanceOf,
    Switch,
    Case,
    Default,
    Break,
    Continue,
    Class,
    Extends,
    Super,
    This,
    Await,
    Yield,
    Try,
    Catch,
    Finally,
    Throw,
    Delete,
    Void,
    Debugger,
    With,
    Import,
    Export,
    Enum,

    // Operators
    Plus,
    Minus,
    Star,
    Power,
    Slash,
    Percent,
    Equal,
    PlusEqual,
    MinusEqual,
    StarEqual,
    SlashEqual,
    PercentEqual,
    PowerEqual,
    ShiftLeftEqual,
    ShiftRightEqual,
    ShiftRightUnsignedEqual,
    AmpEqual,
    PipeEqual,
    CaretEqual,
    AmpAmpEqual,
    PipePipeEqual,
    NullishEqual,
    PlusPlus,
    MinusMinus,
    EqualEqual,
    StrictEqual,
    NotEqual,
    StrictNotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    ShiftLeft,
    ShiftRight,
    ShiftRightUnsigned,
    Amp,
    Pipe,
    Caret,
    Tilde,
    AmpAmp,
    PipePipe,
    Nullish,
    Bang,
    Arrow,
    Question,
    QuestionDot,
    Ellipsis,

    // Template Literals
    TemplateHead,
    TemplateMiddle,
    TemplateTail,
    NoSubstitutionTemplate,

    // Punctuation
    OpenParen,
    CloseParen,
    OpenBrace,
    CloseBrace,
    OpenBracket,
    CloseBracket,
    Semicolon,
    Colon,
    Comma,
    Dot,
    At
};

struct JsToken {
    JsTokenType type{JsTokenType::Eof};
    std::string text;            // identifier name, cooked string, operator text, regex pattern
    std::string raw;             // template literals: the uncooked source text
    std::string flags;           // regex flags
    double number_value{0.0};
    int line{1};
    uint32_t start{0};           // byte offsets of the token in the source: [start, end)
    uint32_t end{0};
    bool newline_before{false};  // a line terminator separates this token from the previous one
    bool is_keyword{false};      // reserved word; still valid as a property name after '.'
    bool has_escape{false};      // identifier contained a \uXXXX or \u{...} escape
    bool is_legacy_octal{false}; // number: legacy octal or non-octal decimal; string: legacy octal or \8/\9 escape
    bool is_bigint{false};       // number: the `n` suffix of a BigInt literal (12.8.3)
    bool has_invalid_template_escape{false}; // template: invalid \x, \u, \0<digit>, \1-\7, or \8/\9 escape
};

/// A syntax error found while lexing or parsing. Carries the source line so the
/// message can point at it. Scripts with a syntax error never run, not even
/// partially.
class JsSyntaxError : public std::runtime_error {
public:
    JsSyntaxError(const std::string& message, int line_number)
        : std::runtime_error(message + " (line " + std::to_string(line_number) + ")"),
          line(line_number), bare_message(message) {}
    int line;
    std::string bare_message;
};

class JsLexer {
public:
    explicit JsLexer(std::string_view source);

    JsToken next_token();
    std::vector<JsToken> tokenize_all();

private:
    char peek(size_t offset = 0) const;
    char advance();
    bool match(char expected);
    void skip_whitespace_and_comments();
    bool regex_allowed() const;
    bool starts_identifier_at(size_t pos) const;

    JsToken scan_token();
    JsToken scan_number();
    JsToken scan_string(char quote);
    JsToken scan_identifier();
    uint32_t scan_identifier_unicode_escape();
    JsToken scan_regex();
    JsToken scan_template(bool is_start);
    void scan_escape(std::string& cooked, bool in_template,
                     bool* out_legacy_octal = nullptr,
                     bool* out_invalid_template_escape = nullptr);
    void append_code_point(std::string& out, unsigned long cp);
    bool current_in_generator() const;
    void open_brace_scope();
    void close_brace_scope();
    void update_lexer_context(const JsToken& tok);

    [[noreturn]] void fail(const std::string& message) const;

    enum class BraceRole : uint8_t {
        Block,
        ObjectExpr,
        FunctionExpr,
        ClassExpr,
        ClassDecl,
    };

    struct LexerScope {
        enum class Kind : uint8_t { Root, Paren, Bracket, Brace, TemplateExpr } kind{Kind::Root};
        enum class FnWait : uint8_t {
            None,
            FnDecl,
            FnExpr,
            FnGenDecl,
            FnGenExpr,
            BodyDecl,
            BodyExpr,
            BodyGenDecl,
            BodyGenExpr,
        } fn_wait{FnWait::None};
        enum class ClassWait : uint8_t { None, ClassDecl, ClassExpr } class_wait{ClassWait::None};

        BraceRole brace_role{BraceRole::Block};
        bool paren_is_stmt{false};
        bool paren_is_fn_params{false};
        bool paren_fn_is_expr{false};
        bool paren_fn_is_gen{false};
        bool is_fn_body{false};
        bool in_generator{false};
        bool stmt_paren_wait{false};
        bool class_after_extends{false};
        bool arrow_body_pending{false};
        bool obj_in_value{false};
        bool in_class_initializer{false};
        bool member_after_paren{false};
        bool member_saw_static{false};
        bool member_saw_star{false};
        bool saw_export{false};
        bool saw_export_default{false};
        int ternary_depth{0};
    };

    std::string_view m_source;
    size_t m_cursor{0};
    int m_line{1};
    bool m_newline_before{false};
    bool m_has_prev{false};
    JsTokenType m_prev_type{JsTokenType::Eof};
    bool m_prev_is_keyword{false};
    bool m_stmt_start{true};
    bool m_regex_allowed{true};
    bool m_prev_was_async{false};
    bool m_async_stmt_start{false};
    int m_async_line{0};
    size_t m_token_start{0};
    std::vector<LexerScope> m_scopes;
};

} // namespace litebird
