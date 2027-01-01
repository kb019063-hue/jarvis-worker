#include "litebird/js/Worker.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/CacheStorage.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsLexer.hpp"
#include "litebird/js/JsOps.hpp"
#include "litebird/js/JsParser.hpp"
#include "litebird/js/Json.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/net/UrlParser.hpp"
#include "litebird/net/WebSocket.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace litebird {

struct WorkerOwnerLoopState {
    std::mutex mutex;
    EventLoop* loop{nullptr};
    std::function<void()> wake;
    bool alive{true};
};

namespace {

struct EventListenerEntry {
    JsValue callback;
    bool once{false};
};

struct ListenerMap {
    std::unordered_map<std::string, std::vector<EventListenerEntry>> by_type;

    void add(const std::string& type, const JsValue& listener, bool once) {
        if (!listener.is_function() && !listener.is_object_like()) return;
        auto& list = by_type[type];
        for (const auto& existing : list) {
            if (strict_equals(existing.callback, listener)) return;
        }
        list.push_back(EventListenerEntry{listener, once});
    }

    void remove(const std::string& type, const JsValue& listener) {
        auto it = by_type.find(type);
        if (it == by_type.end()) return;
        auto& list = it->second;
        for (auto entry = list.begin(); entry != list.end(); ++entry) {
            if (strict_equals(entry->callback, listener)) {
                list.erase(entry);
                return;
            }
        }
    }

    bool has(const std::string& type) const {
        auto it = by_type.find(type);
        return it != by_type.end() && !it->second.empty();
    }

    std::vector<EventListenerEntry> snapshot(const std::string& type) const {
        auto it = by_type.find(type);
        if (it == by_type.end()) return {};
        return it->second;
    }

    void clear() { by_type.clear(); }
};

struct EventControl {
    bool default_prevented{false};
    bool stopped{false};
    bool immediate_stopped{false};
};

bool read_once_option(const JsValue& arg) {
    if (!arg.is_object_like()) return false;
    return arg.get_property("once").is_truthy();
}

void invoke_event_listener(const JsValue& callback,
                           const JsValue& target,
                           const JsValue& event,
                           JsValue* thrown_out) {
    auto call_body = [&]() {
        if (callback.is_function()) {
            callback.call_with_this(target, {event});
        } else if (callback.is_object_like()) {
            JsValue handle_event = callback.get_property("handleEvent");
            if (handle_event.is_function()) {
                handle_event.call_with_this(callback, {event});
            }
        }
    };
    if (thrown_out) {
        JsValue thrown;
        if (!js_capture_throw(call_body, thrown)) {
            *thrown_out = std::move(thrown);
        }
    } else {
        JsValue ignored;
        (void)js_capture_throw(call_body, ignored);
    }
}

void attach_event_methods(JsValue& event,
                          const std::shared_ptr<EventControl>& control,
                          bool cancelable) {
    event.set_property("bubbles", JsValue::make_boolean(false));
    event.set_property("cancelable", JsValue::make_boolean(cancelable));
    event.set_property("defaultPrevented", JsValue::make_boolean(false));

    // The event travels through the payload, never through the lambda: a
    // JsValue inside the std::function is a handle the collector cannot
    // count, so the event — and through its target the worker instance, its
    // onmessage closure, and the whole page realm — would be rooted for ever.
    JsValue prevent_default = JsValue::make_native_function(
        [control, cancelable](const std::vector<JsValue>&) {
            if (cancelable) {
                control->default_prevented = true;
                JsValue ev_ref = JsValue::current_captured()[0];
                ev_ref.set_property("defaultPrevented", JsValue::make_boolean(true));
            }
            return JsValue::make_undefined();
        });
    prevent_default.set_payload_captured({event});
    event.set_property("preventDefault", prevent_default);
    event.set_property("stopPropagation", JsValue::make_native_function(
        [control](const std::vector<JsValue>&) {
            control->stopped = true;
            return JsValue::make_undefined();
        }));
    event.set_property("stopImmediatePropagation", JsValue::make_native_function(
        [control](const std::vector<JsValue>&) {
            control->stopped = true;
            control->immediate_stopped = true;
            return JsValue::make_undefined();
        }));
}

bool is_http_whitespace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string extract_mime_essence(std::string_view content_type) {
    const size_t semi = content_type.find(';');
    std::string_view essence = (semi == std::string_view::npos) ? content_type : content_type.substr(0, semi);
    while (!essence.empty() && is_http_whitespace(essence.front())) essence.remove_prefix(1);
    while (!essence.empty() && is_http_whitespace(essence.back())) essence.remove_suffix(1);
    std::string lower;
    lower.reserve(essence.size());
    for (char c : essence) {
        lower.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return lower;
}

std::string trim_header_value(std::string_view value) {
    while (!value.empty() && is_http_whitespace(value.front())) value.remove_prefix(1);
    while (!value.empty() && is_http_whitespace(value.back())) value.remove_suffix(1);
    return std::string(value);
}

std::string response_content_type(const ResourceResponse& resp) {
    if (!resp.content_type.empty()) return trim_header_value(resp.content_type);
    auto it = resp.headers.find("content-type");
    if (it != resp.headers.end()) return trim_header_value(it->second);
    return {};
}

/// What the requester expects the response to be. The worker entry and
/// `importScripts` want JavaScript and refuse everything else; a module
/// dependency carries its import attributes and is validated against the
/// response's Content-Type after the fetch — Node's missing / unsupported /
/// incompatible readings are TypeErrors that name the module, and the loader
/// must let the response through for them to be able to.
enum class ModuleScriptKind {
    JavaScript,    // importScripts, a module worker's entry: JavaScript MIME only
    ClassicWorker, // a classic worker's top-level entry: HTML "fetch a classic
                   //   worker script" checks the MIME type only for HTTP(S)
                   //   responses. This engine exempts a `blob:` entry now (an
                   //   untyped `new Blob([script])` has the empty type, and
                   //   that is what `URL.createObjectURL` hands a Worker);
                   //   `data:` and `file:` are still checked by Phase 45's
                   //   pinned rule and are a row of their own.
    ModuleDefault, // a dependency without `type`: JavaScript, or JSON so the
                   //   missing-attribute TypeError can name it
    ModuleJson,    // a dependency with `type: "json"`: application/json, or
                   //   anything else so the incompatible TypeError can name it
};

std::optional<std::string> load_worker_script(
    std::string_view url_or_path,
    const ResourceRequestContext& context,
    RequestMode mode,
    std::string& error,
    std::string& loaded_url,
    ModuleScriptKind kind = ModuleScriptKind::JavaScript,
    std::string* content_type_out = nullptr,
    const char* csp_directive = "worker-src"
) {
    // A worker script is a page-initiated load (Phase 33 local-file boundary
    // plus Phase 36 request modes: same-origin for a top-level classic worker,
    // CORS for module graph fetches, and no-cors for classic importScripts).
    ResourceRequestContext req_ctx = context;
    req_ctx.mode = mode;
    if (req_ctx.csp && !req_ctx.csp->empty()) {
        req_ctx.csp_directive = csp_directive;
        const std::string base = !req_ctx.base_url.empty() ? req_ctx.base_url : req_ctx.document_url;
        const std::string resolved = ResourceLoader::resolve_url(base, std::string(url_or_path));
        const std::string target_url = resolved.empty() ? std::string(url_or_path) : resolved;
        if (!req_ctx.csp->allows_url(csp_directive, target_url, req_ctx.document_url)) {
            error = std::string("Refused to load worker script '") + target_url +
                    "' because it violates the Content-Security-Policy directive '" + csp_directive + "'.";
            return std::nullopt;
        }
    }
    auto resp = ResourceLoader::load_for_page(std::string(url_or_path), req_ctx);
    if (!resp.url.empty()) loaded_url = resp.url;
    if (resp.status_code > 0 && (resp.status_code < 200 || resp.status_code >= 300)) {
        error = "Worker script request failed with HTTP status " + std::to_string(resp.status_code);
        return std::nullopt;
    }
    if (!resp.success) {
        error = resp.error_message.empty() ? "Failed to load worker script" : resp.error_message;
        return std::nullopt;
    }

    // HTML's worker-script fetches require a JavaScript MIME type (no MIME
    // sniffing), for a module worker's entry and for this engine's module
    // graph. A module dependency's attributes are checked after this, against
    // the Content-Type, so ModuleDefault lets a JSON response through for the
    // missing-attribute TypeError to name it, and ModuleJson lets anything
    // through for the incompatible one.
    //
    // A *classic* worker started from a `blob:` URL is the exception this
    // engine takes, and it is HTML's own exception: "fetch a classic worker
    // script" checks the MIME type only when the response's URL is an HTTP(S)
    // URL, because other schemes are exempted "for historical web-compatibility
    // reasons". A `blob:` script has no server to fix its Content-Type, and an
    // untyped `new Blob([script])` — the ordinary way a page starts a worker
    // through `URL.createObjectURL`, and what `hr-time`'s `timeOrigin.html`
    // does — has the empty type. Measured in Chromium 158: an untyped Blob
    // starts a classic worker, while `{ type: 'module' }` refuses it (a module
    // is checked on every scheme). `data:` and `file:` are still checked here
    // and stay so until their own change: Phase 45's suite pins those two
    // refusals, and the standard would let them run too — a row of the table
    // of its own (Phase 1797's finding, §2).
    const std::string ct = response_content_type(resp);
    if (content_type_out) *content_type_out = ct;
    bool check_mime = true;
    if (kind == ModuleScriptKind::ClassicWorker) {
        Url response_url;
        if (Url::parse(resp.url, nullptr, response_url) && response_url.scheme == "blob") {
            check_mime = false;
        }
    }
    if (check_mime) {
        if (ct.empty()) {
            error = kind == ModuleScriptKind::ModuleJson
                        ? "Refused to load JSON module: missing Content-Type header (expected application/json)"
                        : "Refused to execute worker script: missing Content-Type header (expected a JavaScript MIME type)";
            return std::nullopt;
        }
        const bool js_mime = WorkerObject::is_javascript_mime_type(ct);
        if (kind == ModuleScriptKind::JavaScript || kind == ModuleScriptKind::ClassicWorker ||
            (kind == ModuleScriptKind::ModuleDefault && !js_mime &&
             extract_mime_essence(ct) != "application/json")) {
            if (!js_mime) {
                const std::string essence = extract_mime_essence(ct);
                error = "Refused to execute worker script: non-JavaScript MIME type '" +
                        (essence.empty() ? ct : essence) + "'";
                return std::nullopt;
            }
        }
    }

    return mode == RequestMode::Cors ? utf8_decode(resp.body) : resp.body;
}

// ---------------------------------------------------------------------------
// Small static ES-module graph loader for module workers
// ---------------------------------------------------------------------------
//
// The tree-walking parser deliberately parses classic programs only.  Module
// workers still need a module map and module-local top level, so this loader
// recognizes a conservative static-import/export subset before passing the
// ordinary statements through that parser inside a strict wrapper.  It is not
// an attempt to quietly treat a module as a classic script: unsupported forms
// fail before that module body executes, dependencies run before their
// importers, and each module has a private lexical wrapper.
//
// Supported forms are side-effect imports, default/named/namespace imports,
// `export` declarations, `export default`, local named export lists, named
// re-exports, namespace re-exports, `import.meta`, and dynamic `import()`;
// top-level await remains unsupported.

struct ModuleImportBinding {
    /// The exported name for an ordinary import. Empty for a namespace import.
    std::string imported_name;
    /// A valid local binding name (or a generated private one for a re-export).
    std::string local_name;
    bool namespace_import{false};
};

struct ModuleDependency {
    std::string specifier;
    std::vector<ModuleImportBinding> bindings;
    /// The `with { ... }` clause as written (static), or the `with` object of
    /// a dynamic `import()` — keys and string values in source order.
    JsInterpreter::ImportAttributes attributes;
};

struct ModuleExportBinding {
    std::string exported_name;
    std::string local_name;
};

/// What a module publishes and how a reader of it reaches the value.
///
/// A binding is one of three things, which is all the live-binding form this
/// graph supports needs:
///
///   - a name the module itself binds (`local_name`): the reader asks the
///     export namespace for the name the module recorded;
///   - a name another module publishes (`star_specifier`): the reader asks
///     that module's own namespace, in its own terms, so `export * from
///     './inner.js'` chains through any depth and through a second
///     `export *` in `inner.js`;
///   - neither, for `export *`, which names nothing itself.
///
/// The export object handed to a script is therefore not a copy of what the
/// module declared: every one of its properties is an accessor whose getter
/// resolves the binding when it is read, so a module that reassigns a `let`
/// after another module has imported it is read at its new value (ECMA-262
/// §16.2.1.6.2, ResolveExport/GetBindingValue).
struct ModuleExportEntry {
    std::string exported_name;
    std::string local_name;
    /// Non-empty for a name re-exported from another module.
    std::string star_specifier;
    /// For `export * from`, the module whose every export is republished.
    /// Empty for an ordinary binding.
    std::string star_source;
};

struct ModuleSourceEdit {
    std::size_t begin{0};
    std::size_t end{0};
    std::string replacement;
};

struct ModuleTransform {
    std::string body;
    std::vector<ModuleDependency> dependencies;
    std::vector<ModuleExportBinding> exports;
    /// Fresh module-local name used wherever this source contains import.meta.
    std::string import_meta_local_name;
    /// Every `export * from './mod.js'` in this module, in source order.
    /// They publish no name of their own; what they export is read from the
    /// module they name when the namespace is built.
    std::vector<std::string> star_exports;
};

bool module_contextual(const JsToken& token, std::string_view word) {
    return token.type == JsTokenType::Identifier && !token.has_escape && token.text == word;
}

bool module_binding_token(const JsToken& token) {
    // The wrapper is always strict. The parser will apply the remaining strict
    // binding checks (for example `eval`) to a normal Identifier token.
    return token.type == JsTokenType::Identifier;
}

bool module_export_name_token(const JsToken& token) {
    // IdentifierName (including keywords such as `default`) or a string
    // module name (ECMA-262 ModuleExportName). A string is legal only where
    // the grammar puts a ModuleExportName: right of `as` in an export clause,
    // left of `as` in an import clause or a re-export. The positions where it
    // is not — the local side of an export clause without `from`, an import
    // shorthand — fall through to the binding-identifier checks below and are
    // still refused there.
    return token.type == JsTokenType::Identifier || token.is_keyword ||
           token.type == JsTokenType::String;
}

[[noreturn]] void module_syntax_error(const JsToken& token, std::string_view detail) {
    throw JsSyntaxError("Unsupported ES module worker syntax: " + std::string(detail), token.line);
}

std::string module_token_name(const JsToken& token) {
    return token.text;
}

std::string module_fresh_identifier(const std::string& source,
                                    std::size_t& serial,
                                    std::string_view purpose) {
    // Avoid a collision even with a module that intentionally uses the usual
    // internal-looking prefix. A source-text check is conservative (comments
    // and strings also reserve a candidate) but keeps the wrapper unobservable.
    while (true) {
        std::string candidate = "__litebird_module_" + std::string(purpose) + "_" +
                                std::to_string(serial++);
        if (source.find(candidate) == std::string::npos) return candidate;
    }
}

std::string module_quote(std::string_view value) {
    std::string quoted;
    quoted.reserve(value.size() + 2);
    quoted.push_back('\'');
    static constexpr char hex[] = "0123456789abcdef";
    for (unsigned char ch : value) {
        switch (ch) {
            case '\\': quoted += "\\\\"; break;
            case '\'': quoted += "\\'"; break;
            case '\n': quoted += "\\n"; break;
            case '\r': quoted += "\\r"; break;
            case '\t': quoted += "\\t"; break;
            default:
                if (ch < 0x20) {
                    quoted += "\\x";
                    quoted.push_back(hex[(ch >> 4) & 0xf]);
                    quoted.push_back(hex[ch & 0xf]);
                } else {
                    quoted.push_back(static_cast<char>(ch));
                }
                break;
        }
    }
    quoted.push_back('\'');
    return quoted;
}

std::size_t module_statement_end(const std::vector<JsToken>& tokens, std::size_t next) {
    if (next >= tokens.size()) return next;
    if (tokens[next].type == JsTokenType::Semicolon) return next + 1;
    if (tokens[next].type == JsTokenType::Eof || tokens[next].newline_before) return next;
    module_syntax_error(tokens[next], "expected a semicolon or line break after module declaration");
}

/// The WithClause of an import or a re-export: `with { "type": "json" }`
/// (ES2025 §16.2.1.4). Keys are IdentifierName or a string, values are
/// strings, a trailing comma is allowed, and a duplicate key is a
/// SyntaxError — Node v22.22.3 answers all three this way. `with` here is
/// the keyword token: a module is strict, so no `with` statement can follow
/// a declaration and the clause is the only reading left. Absent → nothing.
void parse_module_attribute_clause(const std::vector<JsToken>& tokens,
                                   std::size_t& pos,
                                   ModuleDependency& dependency) {
    if (pos >= tokens.size() || tokens[pos].type != JsTokenType::With) return;
    ++pos;
    if (pos >= tokens.size() || tokens[pos].type != JsTokenType::OpenBrace) {
        module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected '{' after 'with'");
    }
    ++pos;
    if (pos < tokens.size() && tokens[pos].type == JsTokenType::CloseBrace) {
        ++pos;
        return;
    }
    while (true) {
        if (pos >= tokens.size()) {
            module_syntax_error(tokens.back(), "unterminated import attributes");
        }
        const JsToken& key = tokens[pos];
        if (!module_export_name_token(key)) {
            module_syntax_error(key, "expected an attribute name in import attributes");
        }
        const std::string name = module_token_name(key);
        ++pos;
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::Colon) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                                "expected ':' in import attributes");
        }
        ++pos;
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::String) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                                "expected a string import attribute value");
        }
        const std::string value = tokens[pos++].text;
        for (const auto& prior : dependency.attributes) {
            if (prior.first == name) {
                module_syntax_error(key, "duplicate import attribute '" + name + "'");
            }
        }
        dependency.attributes.emplace_back(name, value);
        if (pos < tokens.size() && tokens[pos].type == JsTokenType::Comma) {
            ++pos;
            if (pos < tokens.size() && tokens[pos].type == JsTokenType::CloseBrace) {
                ++pos;  // trailing comma
                return;
            }
            continue;
        }
        if (pos < tokens.size() && tokens[pos].type == JsTokenType::CloseBrace) {
            ++pos;
            return;
        }
        module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                            "expected ',' or '}' in import attributes");
    }
}

void module_add_export(ModuleTransform& transform,
                       const JsToken& where,
                       std::string exported_name,
                       std::string local_name) {
    for (const auto& existing : transform.exports) {
        if (existing.exported_name == exported_name) {
            module_syntax_error(where, "duplicate export '" + exported_name + "'");
        }
    }
    transform.exports.push_back(ModuleExportBinding{std::move(exported_name), std::move(local_name)});
}

void module_add_import(ModuleTransform& transform,
                       const JsToken& where,
                       ModuleDependency& dependency,
                       std::string imported_name,
                       std::string local_name,
                       bool namespace_import) {
    for (const auto& prior_dependency : transform.dependencies) {
        for (const auto& prior : prior_dependency.bindings) {
            if (prior.local_name == local_name) {
                module_syntax_error(where, "duplicate imported binding '" + local_name + "'");
            }
        }
    }
    for (const auto& prior : dependency.bindings) {
        if (prior.local_name == local_name) {
            module_syntax_error(where, "duplicate imported binding '" + local_name + "'");
        }
    }
    ModuleImportBinding binding;
    binding.imported_name = std::move(imported_name);
    binding.local_name = std::move(local_name);
    binding.namespace_import = namespace_import;
    dependency.bindings.push_back(std::move(binding));
}

std::size_t parse_module_import(const std::vector<JsToken>& tokens,
                                std::size_t begin,
                                ModuleTransform& transform) {
    const JsToken& import_token = tokens[begin];
    std::size_t pos = begin + 1;
    if (pos >= tokens.size()) module_syntax_error(import_token, "incomplete import declaration");

    ModuleDependency dependency;
    if (tokens[pos].type == JsTokenType::String) {
        dependency.specifier = tokens[pos++].text;
    } else {
        auto add_default = [&] {
            const JsToken& local = tokens[pos];
            if (!module_binding_token(local)) {
                module_syntax_error(local, "expected an identifier after import");
            }
            module_add_import(transform, local, dependency, "default", module_token_name(local), false);
            ++pos;
        };
        auto add_namespace = [&] {
            const JsToken& star = tokens[pos++];
            (void)star;
            if (pos >= tokens.size() || !module_contextual(tokens[pos], "as")) {
                module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected 'as' after import *");
            }
            ++pos;
            if (pos >= tokens.size() || !module_binding_token(tokens[pos])) {
                module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected namespace binding after import * as");
            }
            const JsToken& local = tokens[pos++];
            module_add_import(transform, local, dependency, {}, module_token_name(local), true);
        };
        auto add_named = [&] {
            ++pos; // {
            while (pos < tokens.size() && tokens[pos].type != JsTokenType::CloseBrace) {
                const JsToken& imported = tokens[pos];
                if (!module_export_name_token(imported)) {
                    module_syntax_error(imported, "expected imported name inside import list");
                }
                const std::string imported_name = module_token_name(imported);
                ++pos;
                std::string local_name = imported_name;
                const JsToken* local_where = &imported;
                if (pos < tokens.size() && module_contextual(tokens[pos], "as")) {
                    ++pos;
                    if (pos >= tokens.size() || !module_binding_token(tokens[pos])) {
                        module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected local binding after as");
                    }
                    local_where = &tokens[pos];
                    local_name = module_token_name(tokens[pos++]);
                }
                if (!module_binding_token(*local_where)) {
                    module_syntax_error(*local_where, "an imported binding must be an identifier");
                }
                module_add_import(transform, *local_where, dependency, imported_name, local_name, false);
                if (pos < tokens.size() && tokens[pos].type == JsTokenType::Comma) {
                    ++pos;
                    continue;
                }
                if (pos >= tokens.size() || tokens[pos].type != JsTokenType::CloseBrace) {
                    module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected ',' or '}' in import list");
                }
            }
            if (pos >= tokens.size() || tokens[pos].type != JsTokenType::CloseBrace) {
                module_syntax_error(tokens.back(), "unterminated import list");
            }
            ++pos;
        };

        if (module_binding_token(tokens[pos])) {
            add_default();
            if (pos < tokens.size() && tokens[pos].type == JsTokenType::Comma) ++pos;
        }
        if (pos < tokens.size() && tokens[pos].type == JsTokenType::Star) {
            add_namespace();
        } else if (pos < tokens.size() && tokens[pos].type == JsTokenType::OpenBrace) {
            add_named();
        }
        if (pos >= tokens.size() || !module_contextual(tokens[pos], "from")) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected 'from' and a module specifier");
        }
        ++pos;
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::String) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected a string module specifier");
        }
        dependency.specifier = tokens[pos++].text;
    }

    parse_module_attribute_clause(tokens, pos, dependency);
    const std::size_t end = module_statement_end(tokens, pos);
    transform.dependencies.push_back(std::move(dependency));
    return end;
}

// Walks one binding pattern (pos at its `{` or `[`), exports every name it
// binds, and leaves pos just past the pattern's close token. The normal
// parser validates the pattern and records the same names in lexical_decls;
// this walk only has to agree with it about which tokens are bindings.
void collect_binding_pattern_exports(const std::vector<JsToken>& tokens,
                                     std::size_t& pos,
                                     ModuleTransform& transform) {
    const JsTokenType close = tokens[pos].type == JsTokenType::OpenBrace
                                  ? JsTokenType::CloseBrace
                                  : JsTokenType::CloseBracket;
    ++pos;
    auto export_binding = [&](const JsToken& where) {
        module_add_export(transform, where, module_token_name(where), module_token_name(where));
    };
    // An element's `= AssignmentExpression`: no top-level comma, so depth
    // alone decides where the element ends. Leaves pos on the comma or the
    // pattern's close token for the caller's loop.
    auto skip_default = [&] {
        int depth = 0;
        while (pos < tokens.size()) {
            const JsTokenType type = tokens[pos].type;
            if (depth == 0 && (type == JsTokenType::Comma || type == close)) return;
            switch (type) {
                case JsTokenType::OpenParen:
                case JsTokenType::OpenBracket:
                case JsTokenType::OpenBrace: ++depth; break;
                case JsTokenType::CloseParen: if (depth > 0) --depth; break;
                case JsTokenType::CloseBracket:
                case JsTokenType::CloseBrace: if (depth > 0) --depth; break;
                default: break;
            }
            ++pos;
        }
    };
    // One BindingElement: a nested pattern, or the identifier it binds,
    // then an optional default.
    auto collect_element = [&]() {
        if (pos >= tokens.size()) return;
        const JsTokenType type = tokens[pos].type;
        if (type == JsTokenType::OpenBrace || type == JsTokenType::OpenBracket) {
            collect_binding_pattern_exports(tokens, pos, transform);
        } else if (module_binding_token(tokens[pos])) {
            export_binding(tokens[pos]);
            ++pos;
        } else {
            pos = tokens.size();  // malformed; the real parser fails the source
            return;
        }
        if (pos < tokens.size() && tokens[pos].type == JsTokenType::Equal) {
            ++pos;
            skip_default();
        }
    };

    if (close == JsTokenType::CloseBracket) {
        while (pos < tokens.size() && tokens[pos].type != close) {
            if (tokens[pos].type == JsTokenType::Comma) {  // elision
                ++pos;
                continue;
            }
            if (tokens[pos].type == JsTokenType::Ellipsis) {
                ++pos;
                collect_element();
                continue;
            }
            collect_element();
        }
        if (pos < tokens.size()) ++pos;  // past `]`
        return;
    }

    while (pos < tokens.size() && tokens[pos].type != close) {
        if (tokens[pos].type == JsTokenType::Comma) {
            ++pos;
            continue;
        }
        if (tokens[pos].type == JsTokenType::Ellipsis) {  // ...rest binds a name
            ++pos;
            if (pos < tokens.size() && module_binding_token(tokens[pos])) {
                export_binding(tokens[pos]);
                ++pos;
            }
            continue;
        }
        // PropertyName: `"key":` / `1:` / `[computed]:` / `identifier:` — or
        // the shorthand form where the identifier itself is the binding.
        if (tokens[pos].type == JsTokenType::Identifier || tokens[pos].is_keyword) {
            if (pos + 1 < tokens.size() && tokens[pos + 1].type != JsTokenType::Colon) {
                export_binding(tokens[pos]);  // shorthand `{ name }`
                ++pos;
                if (pos < tokens.size() && tokens[pos].type == JsTokenType::Equal) {
                    ++pos;
                    skip_default();
                }
                continue;
            }
            ++pos;  // `identifier:` — the colon is consumed below
        } else if (tokens[pos].type == JsTokenType::String ||
                   tokens[pos].type == JsTokenType::Number) {
            ++pos;  // the key is not a binding
        } else if (tokens[pos].type == JsTokenType::OpenBracket) {
            int depth = 0;  // computed key: skip `[expr]`
            while (pos < tokens.size()) {
                const JsTokenType type = tokens[pos].type;
                if (depth == 0 && type == JsTokenType::CloseBracket) break;
                if (type == JsTokenType::OpenBracket) ++depth;
                else if (type == JsTokenType::CloseBracket && depth > 0) --depth;
                ++pos;
            }
            if (pos < tokens.size()) ++pos;
        } else {
            pos = tokens.size();  // malformed; the real parser fails the source
            return;
        }
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::Colon) {
            pos = tokens.size();  // malformed; the real parser fails the source
            return;
        }
        ++pos;  // past `:` — the value is the binding element
        collect_element();
    }
    if (pos < tokens.size()) ++pos;  // past `}`
}

void collect_simple_exported_declarations(const std::vector<JsToken>& tokens,
                                          std::size_t first,
                                          ModuleTransform& transform) {
    // The normal parser handles the declarations themselves. We only need the
    // names to copy into the export namespace after the wrapper has evaluated.
    // A binding pattern contributes every name it binds — the parser records
    // the same set in lexical_decls, so the two walks agree.
    std::size_t pos = first;
    bool need_binding = true;
    int paren = 0;
    int bracket = 0;
    int brace = 0;
    while (pos < tokens.size()) {
        const JsToken& token = tokens[pos];
        if (paren == 0 && bracket == 0 && brace == 0) {
            if (token.type == JsTokenType::Semicolon || token.type == JsTokenType::Eof ||
                token.type == JsTokenType::Export || token.type == JsTokenType::Import) {
                return;
            }
            if (need_binding) {
                if (token.type == JsTokenType::OpenBrace ||
                    token.type == JsTokenType::OpenBracket) {
                    collect_binding_pattern_exports(tokens, pos, transform);
                    need_binding = false;
                    continue;
                }
                if (!module_binding_token(token)) {
                    module_syntax_error(token, "exported var/let/const declarations require a binding identifier or pattern");
                }
                module_add_export(transform, token, module_token_name(token), module_token_name(token));
                need_binding = false;
            }
            if (token.type == JsTokenType::Comma) {
                need_binding = true;
                ++pos;
                continue;
            }
        }
        switch (token.type) {
            case JsTokenType::OpenParen: ++paren; break;
            case JsTokenType::CloseParen: if (paren > 0) --paren; break;
            case JsTokenType::OpenBracket: ++bracket; break;
            case JsTokenType::CloseBracket: if (bracket > 0) --bracket; break;
            case JsTokenType::OpenBrace: ++brace; break;
            case JsTokenType::CloseBrace: if (brace > 0) --brace; break;
            default: break;
        }
        ++pos;
    }
}

std::size_t parse_module_export(const std::vector<JsToken>& tokens,
                                const std::string& source,
                                std::size_t begin,
                                ModuleTransform& transform,
                                std::vector<ModuleSourceEdit>& edits,
                                std::size_t& name_serial) {
    const JsToken& export_token = tokens[begin];
    std::size_t pos = begin + 1;
    if (pos >= tokens.size()) module_syntax_error(export_token, "incomplete export declaration");

    if (tokens[pos].type == JsTokenType::Default) {
        const JsToken& default_token = tokens[pos++];
        // ECMA-262 §16.2.3.7 Table 44: `export default HoistableDeclaration`
        // and `export default ClassDeclaration` bind their local declaration
        // name in module scope (or hoist/declare a synthetic default binding
        // when anonymous) without requiring a trailing semicolon after `}`.
        if (pos < tokens.size()) {
            std::size_t after_fn = pos;
            if (module_contextual(tokens[pos], "async") && pos + 1 < tokens.size() &&
                !tokens[pos + 1].newline_before && tokens[pos + 1].type == JsTokenType::Function) {
                after_fn = pos + 2;
            } else if (tokens[pos].type == JsTokenType::Function) {
                after_fn = pos + 1;
            }
            if (after_fn != pos) {
                if (after_fn < tokens.size() && tokens[after_fn].type == JsTokenType::Star) ++after_fn;
                if (after_fn < tokens.size() && module_binding_token(tokens[after_fn])) {
                    const std::string fn_name = module_token_name(tokens[after_fn]);
                    module_add_export(transform, default_token, "default", fn_name);
                    edits.push_back({export_token.start, default_token.end, {}});
                    return after_fn;
                }
                const std::string local_name = module_fresh_identifier(source, name_serial, "default");
                module_add_export(transform, default_token, "default", local_name);
                const std::string fn_head(
                    source.substr(tokens[pos].start, tokens[after_fn - 1].end - tokens[pos].start));
                edits.push_back({export_token.start, tokens[after_fn - 1].end, fn_head + " " + local_name});
                return after_fn;
            }
            if (tokens[pos].type == JsTokenType::Class) {
                const std::size_t after_cls = pos + 1;
                if (after_cls < tokens.size() && tokens[after_cls].type != JsTokenType::Extends &&
                    module_binding_token(tokens[after_cls])) {
                    const std::string cls_name = module_token_name(tokens[after_cls]);
                    module_add_export(transform, default_token, "default", cls_name);
                    edits.push_back({export_token.start, default_token.end, {}});
                    return after_cls;
                }
                const std::string local_name = module_fresh_identifier(source, name_serial, "default");
                module_add_export(transform, default_token, "default", local_name);
                edits.push_back({export_token.start, tokens[pos].end, "class " + local_name});
                return after_cls;
            }
        }
        const std::string local_name = module_fresh_identifier(source, name_serial, "default");
        module_add_export(transform, default_token, "default", local_name);
        edits.push_back({export_token.start, default_token.end, "const " + local_name + " ="});
        // Resume at the token after `export`, not after `default`: a default
        // object/class/function can begin with a delimiter that the outer
        // depth tracker must still see.
        return begin + 1;
    }

    if (tokens[pos].type == JsTokenType::Var || tokens[pos].type == JsTokenType::Let ||
        tokens[pos].type == JsTokenType::Const) {
        collect_simple_exported_declarations(tokens, pos + 1, transform);
        edits.push_back({export_token.start, export_token.end, {}});
        return begin + 1;
    }

    std::size_t name_pos = pos;
    if (module_contextual(tokens[pos], "async") && pos + 1 < tokens.size() &&
        tokens[pos + 1].type == JsTokenType::Function) {
        name_pos = pos + 2;
    } else if (tokens[pos].type == JsTokenType::Function) {
        name_pos = pos + 1;
    } else if (tokens[pos].type == JsTokenType::Class) {
        name_pos = pos + 1;
    }
    if (name_pos != pos) {
        if (name_pos < tokens.size() && tokens[name_pos].type == JsTokenType::Star) ++name_pos;
        if (name_pos >= tokens.size() || !module_binding_token(tokens[name_pos])) {
            module_syntax_error(tokens[std::min(name_pos, tokens.size() - 1)],
                                "exported function and class declarations require a name");
        }
        module_add_export(transform, tokens[name_pos], module_token_name(tokens[name_pos]), module_token_name(tokens[name_pos]));
        edits.push_back({export_token.start, export_token.end, {}});
        return begin + 1;
    }

    if (tokens[pos].type == JsTokenType::OpenBrace) {
        struct NamedExport {
            std::string local;
            std::string exported;
            const JsToken* local_where;
            const JsToken* export_where;
        };
        std::vector<NamedExport> names;
        ++pos;
        while (pos < tokens.size() && tokens[pos].type != JsTokenType::CloseBrace) {
            const JsToken& local = tokens[pos];
            if (!module_export_name_token(local)) {
                module_syntax_error(local, "expected local name inside export list");
            }
            const std::string local_name = module_token_name(local);
            ++pos;
            std::string exported_name = local_name;
            const JsToken* export_where = &local;
            if (pos < tokens.size() && module_contextual(tokens[pos], "as")) {
                ++pos;
                if (pos >= tokens.size() || !module_export_name_token(tokens[pos])) {
                    module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected exported name after as");
                }
                export_where = &tokens[pos];
                exported_name = module_token_name(tokens[pos++]);
            }
            names.push_back({local_name, exported_name, &local, export_where});
            if (pos < tokens.size() && tokens[pos].type == JsTokenType::Comma) {
                ++pos;
                continue;
            }
            if (pos >= tokens.size() || tokens[pos].type != JsTokenType::CloseBrace) {
                module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected ',' or '}' in export list");
            }
        }
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::CloseBrace) {
            module_syntax_error(tokens.back(), "unterminated export list");
        }
        ++pos;

        if (pos < tokens.size() && module_contextual(tokens[pos], "from")) {
            ++pos;
            if (pos >= tokens.size() || tokens[pos].type != JsTokenType::String) {
                module_syntax_error(tokens[std::min(pos, tokens.size() - 1)], "expected a string module specifier after from");
            }
            ModuleDependency dependency;
            dependency.specifier = tokens[pos++].text;
            parse_module_attribute_clause(tokens, pos, dependency);
            for (const auto& name : names) {
                const std::string generated = module_fresh_identifier(source, name_serial, "reexport");
                module_add_import(transform, *name.export_where, dependency, name.local, generated, false);
                module_add_export(transform, *name.export_where, name.exported, generated);
            }
            transform.dependencies.push_back(std::move(dependency));
        } else {
            for (const auto& name : names) {
                if (!module_binding_token(*name.local_where)) {
                    module_syntax_error(*name.local_where, "local export bindings must be identifiers");
                }
                module_add_export(transform, *name.export_where, name.exported, name.local);
            }
        }

        const std::size_t end = module_statement_end(tokens, pos);
        const std::size_t end_byte = end > begin ? tokens[end - 1].end : export_token.end;
        edits.push_back({export_token.start, end_byte, {}});
        return end;
    }

    if (tokens[pos].type == JsTokenType::Star) {
        const JsToken& star_token = tokens[pos++];
        const bool namespace_reexport =
            pos < tokens.size() && module_contextual(tokens[pos], "as");
        const JsToken* exported = nullptr;
        if (namespace_reexport) {
            ++pos;
            if (pos >= tokens.size() || !module_export_name_token(tokens[pos])) {
                module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                                    "expected an exported name after export * as");
            }
            exported = &tokens[pos++];
        }
        if (pos >= tokens.size() || !module_contextual(tokens[pos], "from")) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                                namespace_reexport ? "expected 'from' after export * as"
                                                   : "expected 'from' after export *");
        }
        ++pos;
        if (pos >= tokens.size() || tokens[pos].type != JsTokenType::String) {
            module_syntax_error(tokens[std::min(pos, tokens.size() - 1)],
                                "expected a string module specifier after from");
        }
        const std::string specifier = tokens[pos++].text;
        if (specifier.empty()) {
            module_syntax_error(star_token, namespace_reexport
                ? "empty module specifier in export * as"
                : "empty module specifier in export *");
        }

        ModuleDependency dependency;
        dependency.specifier = specifier;
        parse_module_attribute_clause(tokens, pos, dependency);
        if (namespace_reexport) {
            // A namespace re-export is the same binding shape as `import *
            // as local` followed by `export { local as name }`. Use a fresh
            // identifier so the generated binding cannot collide with source.
            const std::string local = module_fresh_identifier(source, name_serial, "namespace");
            module_add_import(transform, *exported, dependency, {}, local, true);
            module_add_export(transform, *exported, module_token_name(*exported), local);
        } else {
            // The named exports of the source are not known until it is loaded,
            // so `evaluate_source` reads its namespace key by key.
            transform.star_exports.push_back(specifier);
        }
        transform.dependencies.push_back(std::move(dependency));

        const std::size_t end = module_statement_end(tokens, pos);
        const std::size_t end_byte = end > begin ? tokens[end - 1].end : export_token.end;
        edits.push_back({export_token.start, end_byte, {}});
        return end;
    }

    module_syntax_error(tokens[pos], "unsupported export form");
}

ModuleTransform transform_module_source(const std::string& source, std::size_t& name_serial) {
    JsLexer lexer(source);
    const std::vector<JsToken> tokens = lexer.tokenize_all();
    ModuleTransform transform;
    std::vector<ModuleSourceEdit> edits;
    int paren = 0;
    int bracket = 0;
    int brace = 0;

    for (std::size_t i = 0; i < tokens.size() && tokens[i].type != JsTokenType::Eof; ++i) {
        const JsToken& token = tokens[i];
        // `obj.import` / `obj.export` are ordinary keyword-named properties,
        // not module declarations. The classic parser accepts them after .
        const bool keyword_property = i > 0 &&
            (tokens[i - 1].type == JsTokenType::Dot || tokens[i - 1].type == JsTokenType::QuestionDot);
        if (paren == 0 && bracket == 0 && brace == 0 && !keyword_property &&
            module_contextual(token, "yield")) {
            module_syntax_error(token, "yield is not valid at module top level");
        }
        if (!keyword_property && token.type == JsTokenType::Import && i + 2 < tokens.size() &&
            tokens[i + 1].type == JsTokenType::Dot && module_contextual(tokens[i + 2], "meta")) {
            if (transform.import_meta_local_name.empty()) {
                transform.import_meta_local_name =
                    module_fresh_identifier(source, name_serial, "import_meta");
            }
            edits.push_back({token.start, tokens[i + 2].end, transform.import_meta_local_name});
            i += 2;
            continue;
        }
        if (paren == 0 && bracket == 0 && brace == 0 && !keyword_property && token.type == JsTokenType::Import &&
            i + 1 < tokens.size() && tokens[i + 1].type == JsTokenType::OpenParen) {
            continue;
        }
        if (paren == 0 && bracket == 0 && brace == 0 && !keyword_property && token.type == JsTokenType::Import &&
            (i + 1 >= tokens.size() || tokens[i + 1].type == JsTokenType::Dot)) {
            module_syntax_error(token, "unexpected import");
        }
        if (paren == 0 && bracket == 0 && brace == 0 && !keyword_property && token.type == JsTokenType::Import) {
            const std::size_t end = parse_module_import(tokens, i, transform);
            const std::size_t end_byte = end > i ? tokens[end - 1].end : token.end;
            edits.push_back({token.start, end_byte, {}});
            i = end == 0 ? i : end - 1;
            continue;
        }
        if (paren == 0 && bracket == 0 && brace == 0 && !keyword_property && token.type == JsTokenType::Export) {
            const std::size_t next = parse_module_export(tokens, source, i, transform, edits, name_serial);
            i = next == 0 ? i : next - 1;
            continue;
        }
        switch (token.type) {
            case JsTokenType::OpenParen: ++paren; break;
            case JsTokenType::CloseParen: if (paren > 0) --paren; break;
            case JsTokenType::OpenBracket: ++bracket; break;
            case JsTokenType::CloseBracket: if (bracket > 0) --bracket; break;
            case JsTokenType::OpenBrace: ++brace; break;
            case JsTokenType::CloseBrace: if (brace > 0) --brace; break;
            default: break;
        }
    }

    std::sort(edits.begin(), edits.end(), [](const ModuleSourceEdit& a, const ModuleSourceEdit& b) {
        return a.begin < b.begin;
    });
    std::size_t cursor = 0;
    for (const auto& edit : edits) {
        if (edit.begin < cursor || edit.begin > source.size() || edit.end < edit.begin || edit.end > source.size()) {
            throw std::runtime_error("Invalid internal module-source rewrite range");
        }
        transform.body.append(source, cursor, edit.begin - cursor);
        transform.body += edit.replacement;
        cursor = edit.end;
    }
    transform.body.append(source, cursor, std::string::npos);
    return transform;
}

// HTML §8.1.3.8.1 "resolve a module specifier": a valid absolute URL, or a
// relative URL string starting with `/`, `./`, or `../` resolved against
// `base_url`. Bare specifiers (`"pkg"`) fail without an import map.
// With an import map (HTML §6.5.3) the map is asked first — exact key,
// longest prefix key, longest matching scope — and only a miss falls
// through to the URL rules; Chromium answers each shape in
// tools/importmap/probe.py.
bool resolve_module_specifier(std::string_view specifier,
                              std::string_view base_url,
                              std::string& resolved_out,
                              const dom::ImportMap* import_map) {
    if (import_map &&
        dom::import_map_resolve(*import_map, specifier, base_url, resolved_out)) {
        return true;
    }
    Url parsed;
    if (Url::parse(specifier, nullptr, parsed)) {
        resolved_out = parsed.href();
        return true;
    }
    const bool valid_relative =
        (!specifier.empty() && specifier[0] == '/') ||
        (specifier.size() >= 2 && specifier[0] == '.' && specifier[1] == '/') ||
        (specifier.size() >= 3 && specifier[0] == '.' && specifier[1] == '.' && specifier[2] == '/');
    if (!valid_relative) return false;

    Url base;
    if (base_url.empty() || !Url::parse(base_url, nullptr, base)) return false;
    Url resolved;
    if (!Url::parse(specifier, &base, resolved)) return false;
    resolved_out = resolved.href();
    return true;
}

class ModuleGraphEngine {
public:
    explicit ModuleGraphEngine(JsInterpreter& interpreter)
        : m_interpreter(interpreter), m_heap(&Heap::default_heap()) {
        m_heap->add_root_provider(this, [this](std::vector<JsValue*>& roots) {
            for (auto& [key, record] : m_records) {
                (void)key;
                if (!record) continue;
                roots.push_back(&record->imports);
                roots.push_back(&record->own_exports);
                roots.push_back(&record->exports);
                roots.push_back(&record->execution);
                roots.push_back(&record->error_value);
                roots.push_back(&record->top_level_promise);
            }
        });
    }

    ~ModuleGraphEngine() {
        *m_alive = false;
        if (m_heap) {
            m_heap->remove_root_provider(this);
        }
    }

    ModuleEvalResult evaluate_external(const std::string& raw_url,
                                       const ResourceRequestContext& context) {
        if (raw_url.empty()) {
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    "Empty module script URL"};
        }
        Url resolved;
        Url base;
        const bool has_base = !context.base_url.empty() && Url::parse(context.base_url, nullptr, base);
        if (!Url::parse(raw_url, has_base ? &base : nullptr, resolved)) {
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    "Invalid module script URL '" + raw_url + "'"};
        }

        ResourceRequestContext root_ctx = context;
        root_ctx.mode = RequestMode::Cors;

        std::vector<std::shared_ptr<ModuleRecord>> batch;
        std::string fetch_error;
        auto entry = discover_external(resolved.href(), root_ctx, batch, fetch_error);
        if (!entry) {
            discard_batch(batch);
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    std::move(fetch_error)};
        }
        return finish_entry(entry, batch);
    }

    ModuleEvalResult evaluate_inline(const std::string& source,
                                     const std::string& base_url,
                                     const ResourceRequestContext& context) {
        ResourceRequestContext root_ctx = context;
        root_ctx.mode = RequestMode::Cors;

        const std::string synthetic_key = "<inline-module:" + std::to_string(++m_inline_serial) + ">";
        std::vector<std::shared_ptr<ModuleRecord>> batch;
        std::string fetch_error;
        auto entry = discover_source(synthetic_key, base_url, source, root_ctx, batch, fetch_error);
        if (!entry) {
            discard_batch(batch);
            m_records.erase(synthetic_key);
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    std::move(fetch_error)};
        }
        return finish_entry(entry, batch);
    }

    ModuleEvalResult evaluate_prefetched_entry(const std::string& source,
                                               const std::string& resolved_url,
                                               const ResourceRequestContext& context) {
        ResourceRequestContext root_ctx = context;
        root_ctx.mode = RequestMode::Cors;

        const std::string key = resolved_url.empty() ? std::string("<module-worker-entry>") : resolved_url;
        std::vector<std::shared_ptr<ModuleRecord>> batch;
        std::string fetch_error;
        auto entry = discover_source(key, resolved_url, source, root_ctx, batch, fetch_error);
        if (!entry) {
            discard_batch(batch);
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    std::move(fetch_error)};
        }
        return finish_entry(entry, batch);
    }

    bool is_cached_record(const std::string& resolved_url) const {
        if (m_records.find(resolved_url) != m_records.end()) return true;
        auto alias = m_aliases.find(resolved_url);
        return alias != m_aliases.end() && m_records.find(alias->second) != m_records.end();
    }

    ModuleEvalResult import_resolved(const std::string& resolved_url,
                                     const ResourceRequestContext& context,
                                     const JsInterpreter::ImportAttributes& attributes = {}) {
        if (resolved_url.empty()) {
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    "Empty module script URL"};
        }
        ResourceRequestContext root_ctx = context;
        root_ctx.mode = RequestMode::Cors;

        if (!is_cached_record(resolved_url)) {
            // Dynamic `import()` retries prior network/HTTP/MIME failures while
            // keeping cached `[[ParseError]]` and `[[EvaluationError]]` records
            // in `m_records` permanently settled.
            m_failed_fetches.clear();
        }

        std::vector<std::shared_ptr<ModuleRecord>> batch;
        std::string fetch_error;
        auto entry = discover_external(resolved_url, root_ctx, batch, fetch_error, attributes);
        if (!entry) {
            discard_batch(batch);
            return ModuleEvalResult{ModuleEvalStatus::FetchFailed, JsValue::make_undefined(),
                                    std::move(fetch_error)};
        }
        return finish_entry(entry, batch);
    }

private:
    struct ModuleRecord {
        enum class State {
            Discovered,
            Instantiated,
            Evaluating,
            EvaluatingAsync,
            Evaluated,
            ParseFailed,
            EvaluationFailed
        };
        State state{State::Discovered};
        std::string key;
        std::string base_url;
        std::string source;
        bool include_credentials{false};
        bool omit_credentials{false};
        bool has_tla{false};
        bool async_evaluation{false};
        std::uint64_t async_eval_order{0};
        std::size_t pending_async_dependencies{0};
        std::vector<std::string> async_parent_modules;
        std::string cycle_root;
        std::size_t dfs_index{0};
        std::size_t dfs_ancestor_index{0};
        ModuleTransform transform;
        // Resolved keys rather than owning record pointers keep cyclic graphs
        // out of a C++ shared_ptr cycle. The module map owns every record.
        std::unordered_map<std::string, std::string> dependency_keys;
        std::vector<std::string> export_names;
        JsValue imports{JsValue::make_undefined()};
        JsValue own_exports{JsValue::make_undefined()};
        JsValue exports{JsValue::make_undefined()};
        JsValue execution{JsValue::make_undefined()};
        JsValue error_value{JsValue::make_undefined()};
        std::shared_ptr<PromiseData> top_level_capability;
        JsValue top_level_promise{JsValue::make_undefined()};
    };

    static bool validate_transformed_module(const ModuleTransform& transform) {
        JsLexer lexer(transform.body);
        JsParser parser(lexer.tokenize_all(), nullptr,
                        JsParserContext{.strict = true, .is_module = true});
        auto parsed = parser.parse_program();

        std::unordered_set<std::string> local_decls;
        for (const auto& name : parsed->var_names) local_decls.insert(name);
        for (const auto& decl : parsed->lexical_decls) local_decls.insert(decl.name);
        for (const auto* fn_decl : parsed->functions) {
            if (fn_decl && fn_decl->fn && !fn_decl->fn->name.empty()) {
                local_decls.insert(fn_decl->fn->name);
            }
        }

        std::unordered_set<std::string> imported_locals;
        for (const ModuleDependency& dep : transform.dependencies) {
            for (const ModuleImportBinding& binding : dep.bindings) {
                if (local_decls.count(binding.local_name) != 0) {
                    js_throw_error(JsErrorKind::SyntaxError,
                                   "Identifier '" + binding.local_name + "' has already been declared");
                }
                imported_locals.insert(binding.local_name);
            }
        }

        for (const ModuleExportBinding& exp : transform.exports) {
            if (local_decls.count(exp.local_name) == 0 && imported_locals.count(exp.local_name) == 0) {
                js_throw_error(JsErrorKind::SyntaxError,
                               "Export '" + exp.local_name + "' is not defined in module");
            }
        }
        return parsed->has_top_level_await;
    }

    std::shared_ptr<ModuleRecord> discover_external(
            const std::string& requested_url,
            const ResourceRequestContext& root_ctx,
            std::vector<std::shared_ptr<ModuleRecord>>& batch,
            std::string& fetch_error_out,
            const JsInterpreter::ImportAttributes& attributes = {}) {
        if (m_failed_fetches.count(requested_url) != 0) {
            fetch_error_out = "NetworkError: Failed to load module '" + requested_url + "'";
            return nullptr;
        }
        if (auto existing = m_records.find(requested_url); existing != m_records.end()) {
            m_aliases[requested_url] = requested_url;
            return existing->second;
        }
        if (auto alias = m_aliases.find(requested_url); alias != m_aliases.end()) {
            if (auto existing = m_records.find(alias->second); existing != m_records.end()) {
                return existing->second;
            }
        }
        if (m_fetch_count >= kMaxModuleRecords) {
            m_failed_fetches.insert(requested_url);
            fetch_error_out = "NetworkError: Module graph exceeds the 256-module fetch limit";
            return nullptr;
        }
        ++m_fetch_count;

        ResourceRequestContext req_ctx = root_ctx;
        req_ctx.base_url = requested_url;
        req_ctx.mode = RequestMode::Cors;

        std::string error;
        std::string loaded_url;
        std::string content_type;
        const bool wants_json =
            std::any_of(attributes.begin(), attributes.end(),
                        [](const auto& attr) { return attr.first == "type"; });
        auto source = load_worker_script(requested_url, req_ctx, RequestMode::Cors, error,
                                         loaded_url,
                                         wants_json ? ModuleScriptKind::ModuleJson
                                                    : ModuleScriptKind::ModuleDefault,
                                         &content_type,
                                         "script-src-elem");
        if (!source) {
            m_failed_fetches.insert(requested_url);
            fetch_error_out = "NetworkError: Failed to load module '" + requested_url + "': " + error;
            return nullptr;
        }
        if (loaded_url.empty()) {
            loaded_url = requested_url;
        } else if (loaded_url.find('#') == std::string::npos) {
            // WHATWG Fetch §4.4 step 12: preserve the requested URL's fragment
            // when the response URL has none so `#a` vs `#b` keep distinct
            // module-map entries and `import.meta.url` values.
            if (const auto hash = requested_url.find('#'); hash != std::string::npos) {
                loaded_url += requested_url.substr(hash);
            }
        }
        m_aliases[requested_url] = loaded_url;
        if (auto existing = m_records.find(loaded_url); existing != m_records.end()) {
            return existing->second;
        }
        // The attributes are checked against the response after the fetch, in
        // Node's order: an unsupported key, then an unsupported `type` value,
        // then the MIME pair — a JSON module that never said `type: "json"`,
        // and a `type: "json"` on something that is not JSON. Each is a
        // TypeError naming the module, recorded as this record's parse
        // failure rather than a fetch failure: the bytes arrived. The record
        // is keyed by URL, so an edge with invalid attributes fails the URL
        // for every edge — where Node keys the map by URL and attributes.
        const bool json_mime = extract_mime_essence(content_type) == "application/json";
        std::string attribute_error;
        for (const auto& [key, value] : attributes) {
            if (key != "type") {
                attribute_error = "Import attribute \"" + key + "\" with value \"" + value +
                                  "\" is not supported in " + loaded_url;
                break;
            }
            if (value != "json") {
                attribute_error = "Import attribute \"type\" with value \"" + value +
                                  "\" is not supported in " + loaded_url;
                break;
            }
        }
        if (attribute_error.empty()) {
            if (!attributes.empty() && !json_mime) {
                attribute_error = "Module \"" + loaded_url + "\" is not of type \"json\"";
            } else if (attributes.empty() && json_mime) {
                attribute_error =
                    "Module \"" + loaded_url + "\" needs an import attribute of \"type: json\"";
            }
        }
        if (!attribute_error.empty()) {
            auto record = std::make_shared<ModuleRecord>();
            record->key = loaded_url;
            record->base_url = loaded_url;
            record->state = ModuleRecord::State::ParseFailed;
            JsValue thrown;
            (void)js_capture_throw([&] {
                js_throw_error(JsErrorKind::TypeError, attribute_error);
            }, thrown);
            record->error_value = thrown;
            m_records.emplace(loaded_url, record);
            batch.push_back(record);
            return record;
        }
        return discover_source(loaded_url, loaded_url, *source, root_ctx, batch, fetch_error_out,
                               wants_json);
    }

    std::shared_ptr<ModuleRecord> discover_source(const std::string& key,
                                                  const std::string& base_url,
                                                  const std::string& source,
                                                  const ResourceRequestContext& root_ctx,
                                                  std::vector<std::shared_ptr<ModuleRecord>>& batch,
                                                  std::string& fetch_error_out,
                                                  bool json_module = false) {
        if (auto existing = m_records.find(key); existing != m_records.end()) return existing->second;
        if (m_records.size() >= kMaxModuleRecords) {
            auto record = std::make_shared<ModuleRecord>();
            record->key = key;
            record->base_url = base_url;
            record->include_credentials = root_ctx.include_credentials;
            record->omit_credentials = root_ctx.omit_credentials;
            record->state = ModuleRecord::State::ParseFailed;
            JsValue thrown;
            (void)js_capture_throw([] {
                js_throw_error(JsErrorKind::RangeError,
                               "Module dependency graph exceeds the 256-module limit.");
            }, thrown);
            record->error_value = thrown;
            m_records.emplace(key, record);
            return record;
        }

        auto record = std::make_shared<ModuleRecord>();
        record->key = key;
        record->base_url = base_url;
        record->source = source;
        record->include_credentials = root_ctx.include_credentials;
        record->omit_credentials = root_ctx.omit_credentials;
        // Install the record before visiting dependencies: encountering it
        // again is a back-edge in the graph, not a reason to evaluate it yet.
        m_records.emplace(key, record);

        if (json_module) {
            // A JSON module parses as JSON first — Node fails the whole graph
            // before any body runs when the file is not JSON — and then
            // evaluates as `export default JSON.parse(...)`, so the value is
            // built by JSON.parse: CreateDataProperty, not the object
            // literal's `__proto__` rule. The parse failure names the module
            // the way Node's does.
            try {
                Json::parse(source);
            } catch (const std::exception& ex) {
                record->state = ModuleRecord::State::ParseFailed;
                (void)js_capture_throw([&] {
                    js_throw_error(JsErrorKind::SyntaxError, key + ": " + ex.what());
                }, record->error_value);
                return record;
            }
            record->source = "export default JSON.parse(" + module_quote(source) + ");";
        }

        JsValue parse_thrown;
        const bool parsed_ok = js_capture_throw([&] {
            record->transform = transform_module_source(record->source, m_name_serial);
            record->has_tla = validate_transformed_module(record->transform);
        }, parse_thrown);
        if (!parsed_ok) {
            record->state = ModuleRecord::State::ParseFailed;
            record->error_value = parse_thrown;
            return record;
        }

        JsValue specifier_error{JsValue::make_undefined()};
        bool has_specifier_error = false;
        // The importing module's own import map resolves its dependencies
        // first (tools/importmap); a worker's document is none, so it
        // passes nothing.
        const dom::ImportMap* dep_map =
            m_interpreter.document() ? &m_interpreter.document()->import_map() : nullptr;
        for (const ModuleDependency& dependency : record->transform.dependencies) {
            std::string resolved_dep;
            if (!resolve_module_specifier(dependency.specifier, base_url, resolved_dep,
                                          dep_map)) {
                if (!has_specifier_error) {
                    has_specifier_error = true;
                    (void)js_capture_throw([&] {
                        js_throw_type_error(
                            "Failed to resolve module specifier '" + dependency.specifier +
                            "'. Relative references must start with either '/', './', or '../'.");
                    }, specifier_error);
                }
                continue;
            }
            auto target = discover_external(resolved_dep, root_ctx, batch, fetch_error_out,
                                                      dependency.attributes);
            if (!target) {
                return nullptr;
            }
            record->dependency_keys[dependency.specifier] = target->key;
        }

        if (has_specifier_error) {
            record->state = ModuleRecord::State::ParseFailed;
            record->error_value = specifier_error;
            return record;
        }

        batch.push_back(record);
        return record;
    }

    void discard_batch(const std::vector<std::shared_ptr<ModuleRecord>>& batch) {
        // If a descendant failed to fetch, newly discovered records in this
        // aborted graph load have not been linked and must not remain half-built
        // in m_records (while m_failed_fetches preserves the failed URL itself).
        for (const auto& record : batch) {
            if (!record || record->state != ModuleRecord::State::Discovered) continue;
            for (auto it = m_aliases.begin(); it != m_aliases.end();) {
                if (it->second == record->key) it = m_aliases.erase(it);
                else ++it;
            }
            m_records.erase(record->key);
        }
    }

    JsValue find_parse_error_dfs(const std::shared_ptr<ModuleRecord>& root) {
        std::unordered_set<std::string> visited;
        JsValue found{JsValue::make_undefined()};
        auto walk = [&](auto& self, const std::shared_ptr<ModuleRecord>& cur) -> bool {
            if (!cur || !visited.insert(cur->key).second) return false;
            if (cur->state == ModuleRecord::State::ParseFailed) {
                found = cur->error_value;
                return true;
            }
            for (const ModuleDependency& dep : cur->transform.dependencies) {
                auto key_it = cur->dependency_keys.find(dep.specifier);
                if (key_it == cur->dependency_keys.end()) continue;
                auto rec_it = m_records.find(key_it->second);
                if (rec_it == m_records.end()) continue;
                // Depth-first pre/post check: check children in import order
                // so the deepest offending dependency's ParseError surfaces first.
                if (self(self, rec_it->second)) return true;
            }
            return false;
        };
        if (walk(walk, root)) return found;
        return JsValue::make_undefined();
    }

    ModuleEvalResult finish_entry(const std::shared_ptr<ModuleRecord>& entry,
                                  const std::vector<std::shared_ptr<ModuleRecord>>& batch) {
        JsValue parse_err = find_parse_error_dfs(entry);
        if (!parse_err.is_undefined()) {
            for (const auto& record : batch) {
                if (record && record->state == ModuleRecord::State::Discovered) {
                    record->state = ModuleRecord::State::ParseFailed;
                    record->error_value = parse_err;
                }
            }
            return ModuleEvalResult{ModuleEvalStatus::AbruptCompletion, parse_err, {}};
        }

        if (!batch.empty()) {
            JsValue link_thrown;
            const bool linked = js_capture_throw([&] {
                link_batch(batch);
                instantiate_batch(batch);
            }, link_thrown);
            if (!linked) {
                for (const auto& record : batch) {
                    if (!record) continue;
                    record->state = ModuleRecord::State::ParseFailed;
                    record->error_value = link_thrown;
                    record->execution = JsValue::make_undefined();
                }
                return ModuleEvalResult{ModuleEvalStatus::AbruptCompletion, link_thrown, {}};
            }
        }

        return evaluate_entry(entry);
    }

    std::shared_ptr<ModuleRecord> dependency_record(const ModuleRecord& record,
                                                    const std::string& specifier) const {
        auto key = record.dependency_keys.find(specifier);
        if (key == record.dependency_keys.end()) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: dependency was not loaded.");
        }
        auto target = m_records.find(key->second);
        if (target == m_records.end()) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: dependency record disappeared.");
        }
        return target->second;
    }

    static bool append_unique(std::vector<std::string>& names, const std::string& name) {
        if (std::find(names.begin(), names.end(), name) != names.end()) return false;
        names.push_back(name);
        return true;
    }

    void link_batch(const std::vector<std::shared_ptr<ModuleRecord>>& batch) {
        // First calculate the fixed point of exported names across newly
        // discovered records (reading already-linked dependencies' export_names
        // as well). This makes star re-exports visible across any number of
        // edges, including cycles.
        for (const auto& record : batch) {
            for (const ModuleExportBinding& binding : record->transform.exports) {
                append_unique(record->export_names, binding.exported_name);
            }
        }
        for (std::size_t round = 0; round <= batch.size(); ++round) {
            bool changed = false;
            for (const auto& record : batch) {
                for (const std::string& specifier : record->transform.star_exports) {
                    const auto source = dependency_record(*record, specifier);
                    for (const std::string& name : source->export_names) {
                        if (name != "default") changed |= append_unique(record->export_names, name);
                    }
                }
            }
            if (!changed) break;
        }

        for (const auto& record : batch) {
            std::sort(record->export_names.begin(), record->export_names.end());
            record->own_exports = JsValue::make_object(Heap::default_heap().allocate_object());
            record->exports = JsValue::make_object(Heap::default_heap().allocate_object());
            record->exports.object_val->prototype = nullptr;
        }

        constexpr uint8_t kNamespaceFlags = PropertyMap::Enumerable;
        for (const auto& record : batch) {
            for (const std::string& name : record->export_names) {
                const bool own = std::any_of(record->transform.exports.begin(), record->transform.exports.end(),
                    [&](const ModuleExportBinding& binding) { return binding.exported_name == name; });
                if (own) {
                    const std::string getter_name = "get " + name;
                    auto getter = js_make_method(getter_name.c_str(), 0, [name](const std::vector<JsValue>&) {
                        return JsValue::current_captured()[0].get_property(name);
                    });
                    getter.set_payload_captured({record->own_exports});
                    record->exports.define_accessor(name, std::move(getter), JsValue::make_undefined(), kNamespaceFlags);
                    continue;
                }

                // `export *` omits default. If multiple stars provide a name,
                // this static subset retains its established first-source rule.
                for (const std::string& specifier : record->transform.star_exports) {
                    const auto source_record = dependency_record(*record, specifier);
                    if (std::find(source_record->export_names.begin(), source_record->export_names.end(), name) ==
                        source_record->export_names.end()) continue;
                    const std::string getter_name = "get " + name;
                    auto getter = js_make_method(getter_name.c_str(), 0, [name](const std::vector<JsValue>&) {
                        return JsValue::current_captured()[0].get_property(name);
                    });
                    getter.set_payload_captured({source_record->exports});
                    record->exports.define_accessor(name, std::move(getter), JsValue::make_undefined(), kNamespaceFlags);
                    break;
                }
            }
            record->exports.define_property("@@\x01toStringTag", JsValue::make_string("Module"), 0);
            record->exports.object_val->extensible = false;
        }
    }

    JsValue make_import_environment(const std::shared_ptr<ModuleRecord>& record) {
        JsValue imports = JsValue::make_object(Heap::default_heap().allocate_object());
        // Null prototype prevents Object.prototype properties (`toString`,
        // `valueOf`, `constructor`, ...) from shadowing globals via `with`.
        imports.object_val->prototype = nullptr;
        imports.object_val->klass = ObjectClass::ModuleImportEnvironment;
        for (const ModuleDependency& dependency : record->transform.dependencies) {
            const JsValue dependency_exports = dependency_record(*record, dependency.specifier)->exports;
            for (const ModuleImportBinding& binding : dependency.bindings) {
                if (binding.namespace_import) {
                    const std::string getter_name = "get " + binding.local_name;
                    auto getter = js_make_method(getter_name.c_str(), 0,
                        [](const std::vector<JsValue>&) {
                            return JsValue::current_captured()[0];
                        });
                    getter.set_payload_captured({dependency_exports});
                    imports.define_accessor(binding.local_name, std::move(getter), JsValue::make_undefined(), 0);
                } else {
                    if (!dependency_exports.has_own_property(binding.imported_name)) {
                        js_throw_error(JsErrorKind::SyntaxError,
                                       "Module '" + dependency.specifier + "' does not export '" +
                                           binding.imported_name + "'.");
                    }
                    const std::string imported_name = binding.imported_name;
                    const std::string getter_name = "get " + binding.local_name;
                    auto getter = js_make_method(getter_name.c_str(), 0,
                        [imported_name](const std::vector<JsValue>&) {
                            return JsValue::current_captured()[0].get_property(imported_name);
                        });
                    getter.set_payload_captured({dependency_exports});
                    imports.define_accessor(binding.local_name, std::move(getter), JsValue::make_undefined(), 0);
                }
            }
        }
        if (!record->transform.import_meta_local_name.empty()) {
            JsValue import_meta = JsValue::make_object(Heap::default_heap().allocate_object());
            import_meta.object_val->prototype = nullptr;
            import_meta.set_property("url", JsValue::make_string(record->base_url));
            auto getter = js_make_native("get", 0,
                [import_meta](const std::vector<JsValue>&) {
                    return import_meta;
                });
            imports.define_accessor(record->transform.import_meta_local_name, getter,
                                    JsValue::make_undefined(), 0);
        }
        return imports;
    }

    void instantiate_record(const std::shared_ptr<ModuleRecord>& record) {
        record->imports = make_import_environment(record);
        JsInterpreter::ScriptOrModuleScope module_scope(
            m_interpreter,
            JsInterpreter::ScriptOrModuleRecord{true, record->base_url,
                                                record->include_credentials,
                                                record->omit_credentials});
        if (record->has_tla) {
            std::vector<std::pair<std::string, std::string>> export_bindings;
            export_bindings.reserve(record->transform.exports.size());
            for (const ModuleExportBinding& binding : record->transform.exports) {
                export_bindings.emplace_back(binding.exported_name, binding.local_name);
            }
            record->execution = m_interpreter.instantiate_async_module(
                record->transform.body, record->imports, record->own_exports, export_bindings);
            record->state = ModuleRecord::State::Instantiated;
            return;
        }

        const std::string imports_name = module_fresh_identifier(record->source, m_name_serial, "imports");
        const std::string exports_name = module_fresh_identifier(record->source, m_name_serial, "exports");
        std::string wrapper;
        wrapper.reserve(record->transform.body.size() + record->transform.exports.size() * 72 + 384);
        // A generator gives the linker a real suspension point. Advancing it
        // once performs function declaration instantiation and creates export
        // getters in the module's lexical environment, without polluting the
        // host global environment or executing the module body yet.
        wrapper += "(function(" + imports_name + "," + exports_name + "){\nwith(" + imports_name + "){\n";
        wrapper += "return (function*(){\n\"use strict\";\n";
        for (const ModuleExportBinding& binding : record->transform.exports) {
            wrapper += "Object.defineProperty(" + exports_name + ", " +
                       module_quote(binding.exported_name) + ", {" +
                       " get: function(){ return " + binding.local_name + "; }," +
                       " enumerable: true, configurable: true });\n";
        }
        wrapper += "yield;\n";
        wrapper += record->transform.body;
        wrapper += "\nreturn " + exports_name + ";\n})();\n}\n});";

        JsValue factory = m_interpreter.run(wrapper);
        if (!factory.is_function()) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: module wrapper did not evaluate to a function.");
        }
        record->execution = js_call(factory, JsValue::make_undefined(),
                                    {record->imports, record->own_exports});
        if (!record->execution.is_object_like()) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: module factory did not return an iterator.");
        }
        const JsValue next = record->execution.get_property("next");
        if (!next.is_function()) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: module factory iterator has no next method.");
        }
        const JsValue first_step = js_call(next, record->execution, {});
        if (!first_step.is_object_like() || first_step.get_property("done").is_truthy()) {
            js_throw_error(JsErrorKind::SyntaxError,
                           "Unsupported ES module syntax: top-level yield is not supported");
        }
        record->state = ModuleRecord::State::Instantiated;
    }

    void instantiate_batch(const std::vector<std::shared_ptr<ModuleRecord>>& batch) {
        for (const auto& record : batch) {
            instantiate_record(record);
        }
    }

    std::shared_ptr<ModuleRecord> find_record(const std::string& key) const {
        if (key.empty()) return nullptr;
        auto it = m_records.find(key);
        return it == m_records.end() ? nullptr : it->second;
    }

    static void ensure_top_level_capability(const std::shared_ptr<ModuleRecord>& root) {
        if (root->top_level_capability) return;
        root->top_level_capability = std::make_shared<PromiseData>();
        root->top_level_promise = Promise::create_promise_instance(root->top_level_capability);
    }

    static void add_async_dependency(const std::shared_ptr<ModuleRecord>& parent,
                                     const std::shared_ptr<ModuleRecord>& required) {
        if (std::find(required->async_parent_modules.begin(),
                      required->async_parent_modules.end(),
                      parent->key) != required->async_parent_modules.end()) {
            return;
        }
        ++parent->pending_async_dependencies;
        required->async_parent_modules.push_back(parent->key);
    }

    void execute_sync_module(const std::shared_ptr<ModuleRecord>& record) {
        JsValue execution = record->execution;
        record->execution = JsValue::make_undefined();
        const JsValue next = execution.get_property("next");
        const JsValue result = js_call(next, execution, {});
        if (!result.is_object_like() || !result.get_property("done").is_truthy()) {
            js_throw_error(JsErrorKind::SyntaxError,
                           "Unsupported ES module syntax: top-level yield is not supported");
        }
    }

    void subscribe_async_module(const std::shared_ptr<ModuleRecord>& record,
                                const std::shared_ptr<PromiseData>& data) {
        std::shared_ptr<bool> alive = m_alive;
        std::string key = record->key;
        Promise::subscribe(
            data,
            [this, alive, key = std::move(key)](bool rejected, const JsValue& value) {
                if (!*alive) return;
                auto rec = find_record(key);
                if (!rec) return;
                JsIntrinsics* prev = &JsIntrinsics::get();
                JsIntrinsics::set_current(&m_interpreter.intrinsics());
                struct Restore {
                    JsIntrinsics* prev;
                    ~Restore() { JsIntrinsics::set_current(prev); }
                } guard{prev};
                if (rejected) {
                    async_module_execution_rejected(rec, value);
                } else {
                    async_module_execution_fulfilled(rec);
                }
            });
    }

    // ECMA-262 §16.2.1.5.3.1 ExecuteAsyncModule
    void execute_async_module(const std::shared_ptr<ModuleRecord>& record) {
        JsValue trigger = record->execution;
        record->execution = JsValue::make_undefined();
        JsValue thrown;
        JsValue promise_val;
        const bool ok = js_capture_throw([&] {
            promise_val = js_call(trigger, JsValue::make_undefined(), {});
        }, thrown);
        if (!ok) {
            auto rejected = std::make_shared<PromiseData>();
            Promise::reject(rejected, thrown);
            rejected->handled = true;
            subscribe_async_module(record, rejected);
            return;
        }
        auto data = Promise::state_of(promise_val);
        if (!data) data = Promise::to_promise(promise_val);
        data->handled = true;
        subscribe_async_module(record, data);
    }

    // ECMA-262 §16.2.1.5.3.2 GatherAvailableAncestors
    void gather_available_ancestors(const std::shared_ptr<ModuleRecord>& module,
                                    std::vector<std::shared_ptr<ModuleRecord>>& exec_list,
                                    std::unordered_set<std::string>& seen) {
        for (const std::string& parent_key : module->async_parent_modules) {
            if (seen.count(parent_key) != 0) continue;
            auto m = find_record(parent_key);
            if (!m || m->state != ModuleRecord::State::EvaluatingAsync) continue;
            auto root = m->cycle_root.empty() ? m : find_record(m->cycle_root);
            if (root && root->state == ModuleRecord::State::EvaluationFailed) continue;
            if (m->pending_async_dependencies == 0) continue;
            --m->pending_async_dependencies;
            if (m->pending_async_dependencies == 0) {
                seen.insert(m->key);
                exec_list.push_back(m);
                if (!m->has_tla) {
                    gather_available_ancestors(m, exec_list, seen);
                }
            }
        }
    }

    // ECMA-262 §16.2.1.5.3.3 AsyncModuleExecutionFulfilled
    void async_module_execution_fulfilled(const std::shared_ptr<ModuleRecord>& module) {
        if (module->state == ModuleRecord::State::Evaluated ||
            module->state == ModuleRecord::State::EvaluationFailed) {
            return;
        }
        module->async_evaluation = false;
        module->state = ModuleRecord::State::Evaluated;
        if (module->top_level_capability) {
            Promise::resolve(module->top_level_capability, JsValue::make_undefined());
        }
        std::vector<std::shared_ptr<ModuleRecord>> ancestors;
        std::unordered_set<std::string> seen;
        gather_available_ancestors(module, ancestors, seen);
        std::sort(ancestors.begin(), ancestors.end(),
                  [](const auto& lhs, const auto& rhs) {
                      return lhs->async_eval_order < rhs->async_eval_order;
                  });
        for (const auto& m : ancestors) {
            if (m->state == ModuleRecord::State::Evaluated ||
                m->state == ModuleRecord::State::EvaluationFailed) {
                continue;
            }
            auto root = m->cycle_root.empty() ? m : find_record(m->cycle_root);
            if (root && root->state == ModuleRecord::State::EvaluationFailed) {
                continue;
            }
            if (m->has_tla) {
                execute_async_module(m);
            } else {
                JsValue thrown;
                const bool ok = js_capture_throw([&] { execute_sync_module(m); }, thrown);
                if (!ok) {
                    async_module_execution_rejected(m, thrown);
                } else {
                    m->async_evaluation = false;
                    m->state = ModuleRecord::State::Evaluated;
                    if (m->top_level_capability) {
                        Promise::resolve(m->top_level_capability, JsValue::make_undefined());
                    }
                }
            }
        }
    }

    // ECMA-262 §16.2.1.5.3.4 AsyncModuleExecutionRejected
    void async_module_execution_rejected(const std::shared_ptr<ModuleRecord>& module,
                                         const JsValue& error) {
        if (module->state == ModuleRecord::State::Evaluated ||
            module->state == ModuleRecord::State::EvaluationFailed) {
            return;
        }
        module->async_evaluation = false;
        module->state = ModuleRecord::State::EvaluationFailed;
        module->error_value = error;
        module->execution = JsValue::make_undefined();
        if (module->top_level_capability) {
            Promise::reject(module->top_level_capability, error);
        }
        std::vector<std::string> parents = module->async_parent_modules;
        for (const std::string& parent_key : parents) {
            if (auto parent = find_record(parent_key)) {
                async_module_execution_rejected(parent, error);
            }
        }
    }

    // ECMA-262 §16.2.1.5.2.1 InnerModuleEvaluation
    std::size_t inner_module_evaluation(const std::shared_ptr<ModuleRecord>& record,
                                        std::vector<std::shared_ptr<ModuleRecord>>& stack,
                                        std::size_t index) {
        if (record->state == ModuleRecord::State::EvaluatingAsync ||
            record->state == ModuleRecord::State::Evaluated) {
            return index;
        }
        if (record->state == ModuleRecord::State::ParseFailed ||
            record->state == ModuleRecord::State::EvaluationFailed) {
            throw JsThrow{record->error_value};
        }
        if (record->state == ModuleRecord::State::Evaluating) {
            return index;
        }
        if (record->state != ModuleRecord::State::Instantiated) {
            js_throw_error(JsErrorKind::Error,
                           "Internal module graph error: a module was evaluated before linking.");
        }

        record->state = ModuleRecord::State::Evaluating;
        record->dfs_index = index;
        record->dfs_ancestor_index = index;
        record->pending_async_dependencies = 0;
        ++index;
        stack.push_back(record);

        for (const ModuleDependency& dependency : record->transform.dependencies) {
            auto required = dependency_record(*record, dependency.specifier);
            index = inner_module_evaluation(required, stack, index);
            if (required->state == ModuleRecord::State::Evaluating) {
                record->dfs_ancestor_index =
                    std::min(record->dfs_ancestor_index, required->dfs_ancestor_index);
            } else {
                if (!required->cycle_root.empty()) {
                    if (auto root = find_record(required->cycle_root)) required = root;
                }
                if (required->state == ModuleRecord::State::ParseFailed ||
                    required->state == ModuleRecord::State::EvaluationFailed) {
                    throw JsThrow{required->error_value};
                }
            }
            // Deliberately outside the `else` branch (ECMA-262 §16.2.1.5.2.1
            // step 12.d): an in-progress cycle member that already began async
            // evaluation still gates its dependent cycle member.
            if (required->async_evaluation) {
                add_async_dependency(record, required);
            }
        }

        if (record->pending_async_dependencies > 0 || record->has_tla) {
            record->async_evaluation = true;
            record->async_eval_order = ++m_async_eval_serial;
            if (record->pending_async_dependencies == 0) {
                execute_async_module(record);
            }
        } else {
            execute_sync_module(record);
        }

        if (record->dfs_ancestor_index == record->dfs_index) {
            while (!stack.empty()) {
                auto member = stack.back();
                stack.pop_back();
                if (!member->async_evaluation) {
                    member->state = ModuleRecord::State::Evaluated;
                } else {
                    member->state = ModuleRecord::State::EvaluatingAsync;
                }
                member->cycle_root = record->key;
                if (member == record) break;
            }
        }
        return index;
    }

    // ECMA-262 §16.2.1.5.2 Evaluate
    ModuleEvalResult evaluate_entry(const std::shared_ptr<ModuleRecord>& entry) {
        if (entry->state == ModuleRecord::State::ParseFailed ||
            entry->state == ModuleRecord::State::EvaluationFailed) {
            return ModuleEvalResult{ModuleEvalStatus::AbruptCompletion, entry->error_value, {}};
        }
        if (entry->state == ModuleRecord::State::Evaluated ||
            entry->state == ModuleRecord::State::EvaluatingAsync) {
            auto root = entry->cycle_root.empty() ? entry : find_record(entry->cycle_root);
            if (!root) root = entry;
            if (root->state == ModuleRecord::State::ParseFailed ||
                root->state == ModuleRecord::State::EvaluationFailed) {
                return ModuleEvalResult{ModuleEvalStatus::AbruptCompletion, root->error_value, {}};
            }
            if (root->state == ModuleRecord::State::EvaluatingAsync) {
                ensure_top_level_capability(root);
                return ModuleEvalResult{ModuleEvalStatus::Pending, JsValue::make_undefined(), {},
                                        entry->exports, root->top_level_promise};
            }
            return ModuleEvalResult{ModuleEvalStatus::Completed, JsValue::make_undefined(), {},
                                    entry->exports};
        }
        if (entry->state == ModuleRecord::State::Evaluating) {
            return ModuleEvalResult{ModuleEvalStatus::Completed, JsValue::make_undefined(), {},
                                    entry->exports};
        }

        std::vector<std::shared_ptr<ModuleRecord>> stack;
        std::size_t index = 0;
        JsValue thrown;
        const bool ok = js_capture_throw([&] {
            (void)inner_module_evaluation(entry, stack, index);
        }, thrown);
        if (!ok) {
            for (const auto& member : stack) {
                member->async_evaluation = false;
                member->state = ModuleRecord::State::EvaluationFailed;
                member->error_value = thrown;
                member->execution = JsValue::make_undefined();
                if (member->cycle_root.empty()) member->cycle_root = entry->key;
            }
            if (entry->state != ModuleRecord::State::EvaluationFailed) {
                entry->async_evaluation = false;
                entry->state = ModuleRecord::State::EvaluationFailed;
                entry->error_value = thrown;
                entry->execution = JsValue::make_undefined();
            }
            return ModuleEvalResult{ModuleEvalStatus::AbruptCompletion, thrown, {}};
        }

        if (!entry->async_evaluation) {
            return ModuleEvalResult{ModuleEvalStatus::Completed, JsValue::make_undefined(), {},
                                    entry->exports};
        }
        ensure_top_level_capability(entry);
        return ModuleEvalResult{ModuleEvalStatus::Pending, JsValue::make_undefined(), {},
                                entry->exports, entry->top_level_promise};
    }

    static constexpr std::size_t kMaxModuleRecords = 256;
    JsInterpreter& m_interpreter;
    Heap* m_heap{nullptr};
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
    std::unordered_map<std::string, std::shared_ptr<ModuleRecord>> m_records;
    std::unordered_map<std::string, std::string> m_aliases;
    std::unordered_set<std::string> m_failed_fetches;
    std::size_t m_fetch_count{0};
    std::size_t m_inline_serial{0};
    std::size_t m_name_serial{0};
    std::uint64_t m_async_eval_serial{0};
};

WorkerOptions parse_worker_options(const std::vector<JsValue>& args) {
    WorkerOptions options;
    if (args.size() < 2 || args[1].is_nullish()) {
        return options;
    }
    if (!args[1].is_object_like()) {
        js_throw_type_error("Failed to construct 'Worker': parameter 2 is not of type 'WorkerOptions'");
    }
    JsValue type_val = args[1].get_property("type");
    if (!type_val.is_undefined()) {
        const std::string type_str = type_val.to_string();
        if (type_str == "classic") {
            options.type = WorkerType::Classic;
        } else if (type_str == "module") {
            options.type = WorkerType::Module;
        } else {
            js_throw_type_error("Failed to construct 'Worker': The provided value '" + type_str +
                                "' is not a valid enum value of type WorkerType");
        }
    }
    JsValue name_val = args[1].get_property("name");
    if (!name_val.is_undefined()) {
        options.name = name_val.to_string();
    }
    return options;
}

// The writer's own refusals are the serializer's and go through bare, as
// Node v22.22.3's do (finding 691). The wrap this used to carry belongs to
// the DOM's refusals alone; no DOM-level refusal goes through here.
[[noreturn]] void throw_data_clone_error(const std::string& reason) {
    dom::throw_dom(dom::current_realm(), "DataCloneError", reason);
    std::abort(); // throw_dom always throws; keeps the noreturn contract explicit.
}

/// The transfer argument as a sequence (HTML §2.7.5): undefined is an empty
/// list, and a non-iterable value fails as TypeError, the way a Web IDL
/// sequence is read. The entries are validated by the writer, and the
/// sources detach only once the packet is whole.
std::vector<JsValue> message_transfer_list(const JsValue& transfer) {
    if (transfer.is_undefined()) return {};
    return js_iterable_to_vector(transfer);
}

/// Phase 813: the transfer argument of a Worker's postMessage, or of the
/// worker's own, that is a primitive is refused in Node v22.22.3's words, not
/// as "… is not iterable".
///
/// Phase 822: the rest of Node v22.22.3's rule, measured (the phase's table):
/// undefined and null are no list; an object or a function is iterated when
/// its `Symbol.iterator` is a function, and when it is not, its `transfer` is
/// the list, which must itself be an object with a function there. The same
/// read as a MessagePort's, which shares the measurement.
///
/// Phase 851: a malformed iterator — the method's result not an object, `next`
/// not callable, a step not an object — stops Node's loop with no list, and
/// the value is then read for its `transfer` as one that is not iterable; a
/// malformed iterator inside a `transfer` is the other sentence. The same
/// read as a MessagePort's.
std::vector<JsValue> worker_transfer_list(const JsValue& transfer) {
    if (transfer.is_nullish()) return {};
    if (!transfer.is_object_like()) {
        js_throw_type_error("Optional transferList argument must be an iterable");
    }
    const JsValue method = transfer.get_property(kIteratorKey);
    if (method.is_function()) {
        std::vector<JsValue> entries;
        if (js_transfer_list_of(transfer, method, entries)) return entries;
    }
    const JsValue list = transfer.get_property("transfer");
    if (list.is_undefined()) return {};
    if (!list.is_object_like()) {
        js_throw_type_error("Optional options.transfer argument must be an iterable");
    }
    const JsValue inner = list.get_property(kIteratorKey);
    std::vector<JsValue> entries;
    if (!inner.is_function() || !js_transfer_list_of(list, inner, entries)) {
        js_throw_type_error("Optional options.transfer argument must be an iterable");
    }
    return entries;
}

std::shared_ptr<JsStructuredClone> clone_message_or_throw(const JsValue& value,
                                                           const std::vector<JsValue>& transfer,
                                                           const JsValue* source_port = nullptr) {
    auto packet = std::make_shared<JsStructuredClone>();
    std::string error;
    if (!js_write_structured_clone(value, transfer, *packet, error, source_port)) {
        throw_data_clone_error(error.empty() ? "The value could not be cloned." : error);
    }
    return packet;
}

JsValue make_worker_location(const std::string& resolved_url) {
    JsValue loc = JsValue::make_object(Heap::default_heap().allocate_object());
    Url parsed;
    if (!resolved_url.empty() && Url::parse(resolved_url, nullptr, parsed)) {
        loc.set_property("href", JsValue::make_string(parsed.href()));
        loc.set_property("origin", JsValue::make_string(parsed.origin()));
        loc.set_property("protocol", JsValue::make_string(parsed.protocol()));
        loc.set_property("host", JsValue::make_string(parsed.host_and_port()));
        loc.set_property("hostname", JsValue::make_string(parsed.hostname()));
        loc.set_property("port", JsValue::make_string(parsed.port_text()));
        loc.set_property("pathname", JsValue::make_string(parsed.pathname()));
        loc.set_property("search", JsValue::make_string(parsed.search()));
        loc.set_property("hash", JsValue::make_string(parsed.hash()));
    } else {
        loc.set_property("href", JsValue::make_string(resolved_url));
        loc.set_property("origin", JsValue::make_string("null"));
        loc.set_property("protocol", JsValue::make_string(""));
        loc.set_property("host", JsValue::make_string(""));
        loc.set_property("hostname", JsValue::make_string(""));
        loc.set_property("port", JsValue::make_string(""));
        loc.set_property("pathname", JsValue::make_string(""));
        loc.set_property("search", JsValue::make_string(""));
        loc.set_property("hash", JsValue::make_string(""));
    }
    std::string href_copy = loc.get_property("href").to_string();
    loc.set_property("toString", JsValue::make_native_function([href_copy](const std::vector<JsValue>&) {
        return JsValue::make_string(href_copy);
    }));
    return loc;
}

// ---------------------------------------------------------------------------
// Process-wide worker lifecycle registry & safe exit coordination
// ---------------------------------------------------------------------------

std::atomic<bool> g_process_shutting_down{false};

// Serializes JsInterpreter startup on worker threads so concurrent `new Worker`
// calls never race on shared static/tracer initialization (e.g. Heap's
// environment tracer or symbol registry setup).
std::mutex& worker_init_mutex() {
    static auto* m = new std::mutex();
    return *m;
}

struct WorkerRegistry {
    std::mutex mutex;
    std::vector<std::weak_ptr<WorkerObject>> workers;

    static WorkerRegistry& instance() {
        // Intentionally never destroyed so shutdown/cleanup never races with
        // static destruction order.
        static auto* reg = new WorkerRegistry();
        return *reg;
    }

    void add(const std::shared_ptr<WorkerObject>& worker) {
        std::lock_guard<std::mutex> lock(mutex);
        // Prune expired entries opportunistically.
        workers.erase(
            std::remove_if(workers.begin(), workers.end(),
                           [](const std::weak_ptr<WorkerObject>& w) { return w.expired(); }),
            workers.end());
        workers.push_back(worker);
    }

    std::vector<std::shared_ptr<WorkerObject>> take_live() {
        std::lock_guard<std::mutex> lock(mutex);
        std::vector<std::shared_ptr<WorkerObject>> live;
        live.reserve(workers.size());
        for (const auto& weak : workers) {
            if (auto w = weak.lock()) live.push_back(std::move(w));
        }
        workers.clear();
        return live;
    }
};

// Shared lifetime state for workers owned by the main page thread.
std::shared_ptr<WorkerOwnerLoopState> main_owner_state() {
    static auto* holder = new std::shared_ptr<WorkerOwnerLoopState>([] {
        auto state = std::make_shared<WorkerOwnerLoopState>();
        state->loop = &EventLoop::default_loop();
        state->alive = true;
        return state;
    }());
    return *holder;
}

thread_local WorkerObject* t_current_worker = nullptr;
thread_local std::shared_ptr<WorkerOwnerLoopState>* t_current_worker_loop_state = nullptr;


void atexit_shutdown_workers() {
    g_process_shutting_down.store(true, std::memory_order_release);
    auto main_state = main_owner_state();
    {
        std::lock_guard<std::mutex> lock(main_state->mutex);
        main_state->alive = false;
        main_state->loop = nullptr;
    }
    WorkerObject::shutdown_all_workers();
}

void ensure_atexit_registered() {
    static std::once_flag once;
    std::call_once(once, [] {
        // Warm up static tables used by worker threads (JsLexer's keyword
        // table, JsOps's symbol_registry, and DomBindings's interface table)
        // BEFORE registering std::atexit so LIFO teardown guarantees
        // atexit_shutdown_workers() joins every worker thread before any
        // static table destructor runs.
        JsLexer warmup("var");
        (void)warmup.next_token();
        (void)js_symbol_for_key(kIteratorKey, "Symbol.iterator");
        (void)dom::find_interface("Event");
        std::atexit(&atexit_shutdown_workers);
    });
}

} // namespace

std::function<bool(std::function<void()>)> post_to_current_agent() {
    // The worker thread's own loop state carries the wake the message pump
    // waits on; every other thread is the page, whose loop polls on a
    // bounded budget and needs no wake.
    std::shared_ptr<WorkerOwnerLoopState> state =
        (t_current_worker_loop_state && *t_current_worker_loop_state)
            ? *t_current_worker_loop_state
            : main_owner_state();
    return [state](std::function<void()> task) {
        if (!task) return false;
        std::function<void()> wake;
        {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (!state->alive || !state->loop) return false;
            state->loop->post_task(std::move(task));
            wake = state->wake;
        }
        if (wake) wake();
        return true;
    };
}

bool resolve_module_specifier_url(std::string_view specifier,
                                  std::string_view base_url,
                                  std::string& resolved_out,
                                  const dom::ImportMap* import_map) {
    return resolve_module_specifier(specifier, base_url, resolved_out, import_map);
}

struct ScriptModuleGraph::Impl {
    explicit Impl(JsInterpreter& interpreter) : engine(interpreter) {}
    ModuleGraphEngine engine;
};

ScriptModuleGraph::ScriptModuleGraph(JsInterpreter& interpreter)
    : m_impl(std::make_unique<Impl>(interpreter)) {}

ScriptModuleGraph::~ScriptModuleGraph() = default;

ModuleEvalResult ScriptModuleGraph::evaluate_external(const std::string& raw_url,
                                                      const ResourceRequestContext& context) {
    return m_impl->engine.evaluate_external(raw_url, context);
}

ModuleEvalResult ScriptModuleGraph::evaluate_inline(const std::string& source,
                                                    const std::string& base_url,
                                                    const ResourceRequestContext& context) {
    return m_impl->engine.evaluate_inline(source, base_url, context);
}

ModuleEvalResult ScriptModuleGraph::evaluate_prefetched_entry(const std::string& source,
                                                              const std::string& resolved_url,
                                                              const ResourceRequestContext& context) {
    return m_impl->engine.evaluate_prefetched_entry(source, resolved_url, context);
}

bool ScriptModuleGraph::is_cached_record(const std::string& resolved_url) const {
    return m_impl->engine.is_cached_record(resolved_url);
}

ModuleEvalResult ScriptModuleGraph::import_resolved(const std::string& resolved_url,
                                                    const ResourceRequestContext& context,
                                                    const JsInterpreter::ImportAttributes& attributes) {
    return m_impl->engine.import_resolved(resolved_url, context, attributes);
}

struct WorkerOwnerJsState {
    JsValue js_instance{JsValue::make_undefined()};
    JsValue onmessage{JsValue::make_undefined()};
    JsValue onerror{JsValue::make_undefined()};
    ListenerMap listeners;

    void clear() {
        js_instance = JsValue::make_undefined();
        onmessage = JsValue::make_undefined();
        onerror = JsValue::make_undefined();
        listeners.clear();
    }
};

bool WorkerObject::is_javascript_mime_type(std::string_view content_type) {
    static constexpr std::array<std::string_view, 16> kJsMimeTypes = {
        "application/ecmascript",
        "application/javascript",
        "application/x-ecmascript",
        "application/x-javascript",
        "text/ecmascript",
        "text/javascript",
        "text/javascript1.0",
        "text/javascript1.1",
        "text/javascript1.2",
        "text/javascript1.3",
        "text/javascript1.4",
        "text/javascript1.5",
        "text/jscript",
        "text/livescript",
        "text/x-ecmascript",
        "text/x-javascript",
    };
    const std::string essence = extract_mime_essence(content_type);
    for (std::string_view allowed : kJsMimeTypes) {
        if (essence == allowed) return true;
    }
    return false;
}

void WorkerObject::shutdown_all_workers() {
    // Loop because a worker finishing teardown may have registered a nested
    // worker just before g_process_shutting_down was observed.
    while (true) {
        auto live = WorkerRegistry::instance().take_live();
        if (live.empty()) break;
        // Wake all workers first so they exit in parallel rather than serially.
        for (const auto& worker : live) {
            worker->m_terminated.store(true, std::memory_order_release);
            worker->m_running.store(false, std::memory_order_release);
            worker->m_cv.notify_all();
        }
        for (const auto& worker : live) {
            worker->terminate();
        }
    }
}

WorkerObject::WorkerObject(std::string script_url,
                           ResourceRequestContext context,
                           WorkerOptions options)
    : m_script_url(std::move(script_url)),
      m_resolved_url(m_script_url),
      m_context(std::move(context)),
      m_options(std::move(options)),
      m_owner_thread_id(std::this_thread::get_id()),
      m_owner_js(std::make_shared<WorkerOwnerJsState>()) {
    if (t_current_worker_loop_state && *t_current_worker_loop_state) {
        m_owner_state = *t_current_worker_loop_state;
    } else {
        m_owner_state = main_owner_state();
    }
}

WorkerObject::~WorkerObject() {
    terminate();
    if (m_owner_js) {
        if (std::this_thread::get_id() == m_owner_thread_id) {
            m_owner_js.reset();
        } else {
            // Never decrement non-atomic owner-thread JsObject handle counts
            // from the worker thread; hand off destruction to the owner loop.
            auto orphan = std::move(m_owner_js);
            bool posted = false;
            if (m_owner_state) {
                std::lock_guard<std::mutex> lock(m_owner_state->mutex);
                if (m_owner_state->alive && m_owner_state->loop) {
                    m_owner_state->loop->post_task([orphan]() mutable { orphan.reset(); });
                    posted = true;
                }
            }
            if (!posted) {
                // Owner loop is already tearing down; keep the handle alive
                // alongside Heap::default_heap() instead of racing.
                new std::shared_ptr<WorkerOwnerJsState>(std::move(orphan));
            }
        }
    }
}

void WorkerObject::set_onmessage(JsValue handler) {
    if (m_owner_js) m_owner_js->onmessage = std::move(handler);
}

JsValue WorkerObject::onmessage() const {
    return m_owner_js ? m_owner_js->onmessage : JsValue::make_undefined();
}

void WorkerObject::set_onerror(JsValue handler) {
    if (m_owner_js) m_owner_js->onerror = std::move(handler);
}

JsValue WorkerObject::onerror() const {
    return m_owner_js ? m_owner_js->onerror : JsValue::make_undefined();
}

void WorkerObject::add_event_listener(const std::string& event, JsValue listener, bool once) {
    if (m_owner_js) m_owner_js->listeners.add(event, listener, once);
}

void WorkerObject::remove_event_listener(const std::string& event, const JsValue& listener) {
    if (m_owner_js) m_owner_js->listeners.remove(event, listener);
}

void WorkerObject::release_owner_js() {
    if (std::this_thread::get_id() == m_owner_thread_id && m_owner_js) {
        m_owner_js->clear();
    }
}

void WorkerObject::register_child(const std::shared_ptr<WorkerObject>& child) {
    std::lock_guard<std::mutex> lock(m_children_mutex);
    m_children.push_back(child);
}

void WorkerObject::terminate_children() {
    std::vector<std::shared_ptr<WorkerObject>> live;
    {
        std::lock_guard<std::mutex> lock(m_children_mutex);
        for (const auto& weak : m_children) {
            if (auto c = weak.lock()) live.push_back(std::move(c));
        }
        m_children.clear();
    }
    for (const auto& child : live) {
        child->m_terminated.store(true, std::memory_order_release);
        child->m_running.store(false, std::memory_order_release);
        child->m_cv.notify_all();
    }
    for (const auto& child : live) {
        child->terminate();
    }
}

void WorkerObject::post_to_owner(std::function<void()> task) {
    if (!task || !m_owner_state) return;
    std::function<void()> wake;
    {
        std::lock_guard<std::mutex> lock(m_owner_state->mutex);
        if (!m_owner_state->alive || !m_owner_state->loop) return;
        m_owner_state->loop->post_task(std::move(task));
        wake = m_owner_state->wake;
    }
    if (wake) wake();
}

void WorkerObject::start() {
    if (g_process_shutting_down.load(std::memory_order_acquire) ||
        m_terminated.load(std::memory_order_acquire)) {
        m_running.store(false, std::memory_order_release);
        return;
    }

    // Classic workers keep their historical same-origin top-level fetch. A
    // module worker follows the module-script CORS path; dependency fetches
    // use the same mode in WorkerModuleLoader below.
    const RequestMode top_level_mode = m_options.type == WorkerType::Module
                                           ? RequestMode::Cors
                                           : RequestMode::SameOrigin;
    std::string load_error;
    std::string loaded_url;
    auto script_source = load_worker_script(
        m_script_url, m_context, top_level_mode, load_error, loaded_url,
        m_options.type == WorkerType::Module ? ModuleScriptKind::JavaScript
                                             : ModuleScriptKind::ClassicWorker);
    if (!loaded_url.empty()) m_resolved_url = loaded_url;

    if (!script_source) {
        m_running.store(false, std::memory_order_release);
        m_terminated.store(false, std::memory_order_release);
        post_error(load_error, m_resolved_url, 0, 0, /*release_after=*/true);
        return;
    }

    // A classic worker's relative references resolve against its script URL.
    // The capability still comes from the creator's document, not from a
    // <base> element the script URL happened to contain.
    if (!loaded_url.empty() && loaded_url.rfind("data:", 0) != 0) {
        m_context.base_url = loaded_url;
    }

    ensure_atexit_registered();
    auto self = shared_from_this();
    WorkerRegistry::instance().add(self);
    if (t_current_worker) {
        t_current_worker->register_child(self);
    }

    m_running.store(true, std::memory_order_release);
    m_terminated.store(false, std::memory_order_release);

    std::lock_guard<std::mutex> lock(m_thread_mutex);
    if (g_process_shutting_down.load(std::memory_order_acquire) ||
        m_terminated.load(std::memory_order_acquire)) {
        m_running.store(false, std::memory_order_release);
        return;
    }
    m_thread = std::thread([self = std::move(self), script = std::move(*script_source)]() mutable {
        self->worker_thread_main(std::move(script));
    });
}

void WorkerObject::dispatch_page_error(const std::string& message,
                                       const std::string& filename,
                                       int lineno,
                                       int colno) {
    if (!m_owner_js || m_terminated.load(std::memory_order_acquire)) return;

    JsValue inst = m_owner_js->js_instance;
    JsValue target = inst.is_object_like() ? inst : JsValue::make_null();
    auto control = std::make_shared<EventControl>();

    JsValue err_event = JsValue::make_object(Heap::default_heap().allocate_object());
    err_event.set_property("type", JsValue::make_string("error"));
    err_event.set_property("message", JsValue::make_string(message));
    err_event.set_property("filename", JsValue::make_string(filename.empty() ? m_resolved_url : filename));
    err_event.set_property("lineno", JsValue::make_number(lineno));
    err_event.set_property("colno", JsValue::make_number(colno));
    err_event.set_property("error", JsValue::make_null());
    err_event.set_property("target", target);
    err_event.set_property("currentTarget", target);
    attach_event_methods(err_event, control, /*cancelable=*/true);

    bool had_handler = false;

    auto invoke_onerror_handler = [&](const JsValue& handler) {
        if (!handler.is_function()) return;
        had_handler = true;
        JsValue ret = JsValue::make_undefined();
        JsValue thrown;
        if (js_capture_throw([&]() { ret = handler.call_with_this(target, {err_event}); }, thrown)) {
            if (ret.type == JsType::Boolean && ret.bool_val) {
                control->default_prevented = true;
                err_event.set_property("defaultPrevented", JsValue::make_boolean(true));
            }
        }
    };

    JsValue prop_handler = inst.is_object_like() ? inst.get_property("onerror") : JsValue::make_undefined();
    if (prop_handler.is_function()) {
        invoke_onerror_handler(prop_handler);
    }
    if (!control->immediate_stopped && m_owner_js && m_owner_js->onerror.is_function() &&
        (!prop_handler.is_function() || !strict_equals(m_owner_js->onerror, prop_handler))) {
        invoke_onerror_handler(m_owner_js->onerror);
    }

    auto listeners = m_owner_js ? m_owner_js->listeners.snapshot("error") : std::vector<EventListenerEntry>{};
    for (const auto& entry : listeners) {
        if (control->immediate_stopped) break;
        if (entry.once && m_owner_js) {
            m_owner_js->listeners.remove("error", entry.callback);
        }
        had_handler = true;
        invoke_event_listener(entry.callback, target, err_event, nullptr);
    }

    if (!had_handler && !control->default_prevented) {
        // The message comes from script or a load error, not from the terminal.
        // Apply the same conservative byte policy as the shell frame at the
        // output boundary only; ErrorEvent.message above remains unchanged.
        std::string terminal_message = message;
        for (char& byte : terminal_message) {
            const auto c = static_cast<unsigned char>(byte);
            if (c < 0x20 || c > 0x7e) byte = '?';
        }
        std::cerr << "Uncaught (in worker) " << terminal_message << std::endl;
    }
}

void WorkerObject::dispatch_page_message(const std::shared_ptr<JsStructuredClone>& message) {
    if (!m_owner_js || m_terminated.load(std::memory_order_acquire)) return;

    // Materialize only on the owner agent. The packet itself contains no
    // JsValues, so a worker never races the page heap by retaining a source
    // object in an asynchronous callback.
    JsValue data;
    const bool read_ok =
        message ? js_read_structured_clone(*message, data) : (data = JsValue::make_undefined(), true);
    // A packet that will not materialize is messageerror at the page's
    // worker object, not a message (HTML §2.7.13's receive path).
    const char* event_type = read_ok ? "message" : "messageerror";
    const char* handler_prop = read_ok ? "onmessage" : "onmessageerror";

    JsValue inst = m_owner_js->js_instance;
    JsValue target = inst.is_object_like() ? inst : JsValue::make_null();
    auto control = std::make_shared<EventControl>();

    std::string origin;
    Url parsed;
    if (!m_resolved_url.empty() && Url::parse(m_resolved_url, nullptr, parsed)) {
        origin = parsed.origin();
    }

    JsValue event = JsValue::make_object(Heap::default_heap().allocate_object());
    event.set_property("type", JsValue::make_string(event_type));
    event.set_property("data", data);
    event.set_property("origin", JsValue::make_string(origin));
    event.set_property("lastEventId", JsValue::make_string(""));
    event.set_property("source", JsValue::make_null());
    // `ports` is a `FrozenArray<MessagePort>` even when the packet carried
    // none: the browser's array is frozen on every dispatch (row 94's item
    // of task 1076, #1178; `frozen_ports` is DomEventBindings's, exported).
    event.set_property("ports", dom::frozen_ports({}));
    event.set_property("target", target);
    event.set_property("currentTarget", target);
    attach_event_methods(event, control, /*cancelable=*/false);

    auto call_msg_handler = [&](const JsValue& handler) {
        if (!handler.is_function()) return;
        JsValue thrown;
        if (!js_capture_throw([&]() { handler.call_with_this(target, {event}); }, thrown)) {
            dispatch_page_error(js_describe_thrown(thrown), m_resolved_url, 0, 0);
        }
    };

    JsValue prop_handler = inst.is_object_like() ? inst.get_property(handler_prop) : JsValue::make_undefined();
    if (prop_handler.is_function()) {
        call_msg_handler(prop_handler);
    }
    if (!read_ok) {
        // The messageerror handler is only `worker.onmessageerror` — the
        // C++-held `onmessage` field is the message handler and must not see
        // a failed read.
    } else if (!control->immediate_stopped && m_owner_js && m_owner_js->onmessage.is_function() &&
               (!prop_handler.is_function() || !strict_equals(m_owner_js->onmessage, prop_handler))) {
        call_msg_handler(m_owner_js->onmessage);
    }

    auto listeners = m_owner_js ? m_owner_js->listeners.snapshot(event_type) : std::vector<EventListenerEntry>{};
    for (const auto& entry : listeners) {
        if (control->immediate_stopped) break;
        if (entry.once && m_owner_js) {
            m_owner_js->listeners.remove(event_type, entry.callback);
        }
        JsValue thrown;
        invoke_event_listener(entry.callback, target, event, &thrown);
        if (!thrown.is_undefined()) {
            dispatch_page_error(js_describe_thrown(thrown), m_resolved_url, 0, 0);
        }
    }
}

void WorkerObject::dispatch_page_custom_event(const std::string& type, const JsValue& event) {
    if (!m_owner_js || m_terminated.load(std::memory_order_acquire)) return;
    JsValue inst = m_owner_js->js_instance;
    JsValue target = inst.is_object_like() ? inst : JsValue::make_null();

    auto listeners = m_owner_js->listeners.snapshot(type);
    for (const auto& entry : listeners) {
        if (entry.once && m_owner_js) {
            m_owner_js->listeners.remove(type, entry.callback);
        }
        invoke_event_listener(entry.callback, target, event, nullptr);
    }
}

void WorkerObject::post_error(const std::string& message,
                              const std::string& filename,
                              int lineno,
                              int colno,
                              bool release_after) {
    post_to_owner([weak_self = weak_from_this(), message, filename, lineno, colno, release_after]() {
        auto worker = weak_self.lock();
        if (!worker || worker->m_terminated.load(std::memory_order_acquire)) return;
        worker->dispatch_page_error(message, filename, lineno, colno);
        if (release_after && !worker->m_running.load(std::memory_order_acquire)) {
            worker->release_owner_js();
        }
    });
}

void WorkerObject::terminate() {
    m_terminated.store(true, std::memory_order_release);
    m_running.store(false, std::memory_order_release);
    m_cv.notify_all();

    std::thread to_join;
    {
        std::lock_guard<std::mutex> lock(m_thread_mutex);
        if (m_thread.joinable()) {
            if (std::this_thread::get_id() == m_thread.get_id()) {
                m_thread.detach();
            } else {
                to_join = std::move(m_thread);
            }
        }
    }
    if (to_join.joinable()) {
        to_join.join();
    }

    // Release owner-thread JS references immediately if on the owner thread,
    // breaking any inst <-> WorkerObject cycle.
    release_owner_js();
}

void WorkerObject::post_message(std::shared_ptr<JsStructuredClone> message) {
    if (m_terminated.load(std::memory_order_acquire) ||
        !m_running.load(std::memory_order_acquire)) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(m_queue_mutex);
        m_incoming_messages.push(std::move(message));
    }
    m_cv.notify_one();
}

void WorkerObject::worker_thread_main(std::string script_source) {
    if (m_terminated.load(std::memory_order_acquire) ||
        g_process_shutting_down.load(std::memory_order_acquire)) {
        m_running.store(false, std::memory_order_release);
        return;
    }

    // A worker is an agent of its own: its timers and promise reactions run on
    // this thread, in this loop, never in the page's. Declared before the
    // interpreter so that it outlives it.
    Heap::enter_new_agent();
    EventLoop worker_loop;
    EventLoop::set_current(&worker_loop);

    auto my_loop_state = std::make_shared<WorkerOwnerLoopState>();
    my_loop_state->loop = &worker_loop;
    my_loop_state->wake = [weak_self = weak_from_this()]() {
        auto owner = weak_self.lock();
        if (!owner) return;
        {
            std::lock_guard<std::mutex> lock(owner->m_queue_mutex);
            owner->m_owner_task_pending = true;
        }
        owner->m_cv.notify_one();
    };
    my_loop_state->alive = true;

    auto ws_event_sink = std::make_shared<WebSocketEventSink>();
    ws_event_sink->loop = &worker_loop;
    ws_event_sink->wake = my_loop_state->wake;
    ws_event_sink->alive = true;

    WorkerObject* prev_worker = t_current_worker;
    auto* prev_loop_state = t_current_worker_loop_state;
    t_current_worker = this;
    t_current_worker_loop_state = &my_loop_state;

    struct ThreadScopeGuard {
        WorkerObject* self;
        std::shared_ptr<WorkerOwnerLoopState> loop_state;
        std::shared_ptr<WebSocketEventSink> ws_sink;
        WorkerObject* prev_w;
        std::shared_ptr<WorkerOwnerLoopState>* prev_ls;
        ~ThreadScopeGuard() {
            if (ws_sink) {
                ws_sink->shutdown();
            }
            // Stop nested workers BEFORE worker_loop is destroyed so none can
            // post to a dead parent EventLoop.
            {
                std::lock_guard<std::mutex> lock(loop_state->mutex);
                loop_state->alive = false;
                loop_state->loop = nullptr;
                loop_state->wake = nullptr;
            }
            self->terminate_children();
            t_current_worker = prev_w;
            t_current_worker_loop_state = prev_ls;
            EventLoop::set_current(nullptr);
            self->m_running.store(false, std::memory_order_release);
            // Release owner-thread JS wrapper after all previously posted
            // messages/errors have been delivered in FIFO order.
            self->post_to_owner([weak_self = self->weak_from_this()]() {
                if (auto w = weak_self.lock()) {
                    if (!w->m_running.load(std::memory_order_acquire)) {
                        w->release_owner_js();
                    }
                }
            });
        }
    } scope_guard{this, my_loop_state, ws_event_sink, prev_worker, prev_loop_state};

    std::optional<JsInterpreter> worker_js_opt;
    {
        std::lock_guard<std::mutex> init_lock(worker_init_mutex());
        if (m_terminated.load(std::memory_order_acquire) ||
            g_process_shutting_down.load(std::memory_order_acquire)) {
            return;
        }
        worker_js_opt.emplace(nullptr);
    }
    JsInterpreter& worker_js = *worker_js_opt;
    auto env = worker_js.global_env();

    // The worker inherits the creator's resource capability. Its own fetch,
    // importScripts, and nested Worker constructors must not fall back to
    // the interpreter's default about:blank context.
    ResourceRequestContext worker_context = m_context;
    JsValue fetch_fn = JsValue::make_native_function(
        [worker_context](const std::vector<JsValue>& args) {
            return FetchAPI::fetch(args, worker_context);
        });
    JsValue request_ctor = RequestObject::create_constructor(
        [worker_context]() { return worker_context; });
    JsValue nested_worker_ctor = WorkerObject::create_constructor(
        [worker_context]() { return worker_context; });

    env->define("fetch", fetch_fn);
    env->define("Request", request_ctor);
    env->define("Worker", nested_worker_ctor);

    // The worker's caches are its script origin's store, not the creator's
    // document's (Phase 1491): installed over the interpreter's own here.
    {
        auto cache_globals = make_cache_storage_globals(
            cache_origin_key(m_resolved_url),
            [worker_context]() { return worker_context; });
        env->define("CacheStorage", cache_globals.storage_ctor);
        env->define("Cache", cache_globals.cache_ctor);
        env->define("caches", cache_globals.caches);
    }

    WebSocketContext ws_context;
    const bool is_opaque_worker =
        m_resolved_url.rfind("data:", 0) == 0 || m_resolved_url.rfind("blob:", 0) == 0;
    if (is_opaque_worker) {
        ws_context.opaque_origin = true;
        ws_context.document_url = (m_context.document_url.rfind("https:", 0) == 0)
            ? m_context.document_url
            : m_resolved_url;
        ws_context.base_url = m_resolved_url;
    } else {
        ws_context.opaque_origin = false;
        ws_context.document_url = m_resolved_url;
        ws_context.base_url = m_resolved_url;
    }
    JsValue ws_ctor = WebSocketObject::create_constructor(
        [ws_context]() { return ws_context; }, ws_event_sink);
    env->define("WebSocket", ws_ctor);

    ListenerMap worker_listeners;

    // self reference (DedicatedWorkerGlobalScope)
    JsValue self_obj = JsValue::make_object(Heap::default_heap().allocate_object());
    self_obj.set_property("self", self_obj);
    self_obj.set_property("name", JsValue::make_string(m_options.name));
    JsValue location_obj = make_worker_location(m_resolved_url);
    self_obj.set_property("location", location_obj);
    self_obj.set_property("fetch", fetch_fn);
    self_obj.set_property("Request", request_ctor);
    self_obj.set_property("Worker", nested_worker_ctor);
    self_obj.set_property("WebSocket", ws_ctor);
    // `self` is modelled separately from the environment's global object here,
    // so mirror worker-exposed canvas constructors just as the host functions
    // above are mirrored. Bare names were installed by JsInterpreter.
    self_obj.set_property("OffscreenCanvas", env->get("OffscreenCanvas"));
    self_obj.set_property("OffscreenCanvasRenderingContext2D", env->get("OffscreenCanvasRenderingContext2D"));
    self_obj.set_property("Path2D", env->get("Path2D"));
    self_obj.set_property("ImageData", env->get("ImageData"));
    self_obj.set_property("CanvasGradient", env->get("CanvasGradient"));
    self_obj.set_property("CanvasPattern", env->get("CanvasPattern"));
    self_obj.set_property("TextMetrics", env->get("TextMetrics"));
    // The event family the interpreter installed above, mirrored the same way:
    // a DedicatedWorkerGlobalScope is an EventTarget whose scope exposes the
    // constructors, so `self.Event` and `self.MessageEvent` answer as the bare
    // names do.
    self_obj.set_property("Event", env->get("Event"));
    self_obj.set_property("EventTarget", env->get("EventTarget"));
    self_obj.set_property("CustomEvent", env->get("CustomEvent"));
    self_obj.set_property("MessageEvent", env->get("MessageEvent"));
    self_obj.set_property("ErrorEvent", env->get("ErrorEvent"));
    self_obj.set_property("CloseEvent", env->get("CloseEvent"));
    self_obj.set_property("PromiseRejectionEvent", env->get("PromiseRejectionEvent"));
    self_obj.set_property("RTCDataChannel", env->get("RTCDataChannel"));
    self_obj.set_property("onmessage", JsValue::make_null());
    self_obj.set_property("onerror", JsValue::make_null());

    env->define("self", self_obj);
    env->define("name", JsValue::make_string(m_options.name));
    env->define("location", location_obj);

    // Uncaught errors inside the worker first notify self.onerror /
    // self.addEventListener("error"); if not canceled, forward to the page.
    auto report_error = [&](const std::string& message) {
        auto control = std::make_shared<EventControl>();
        JsValue err_event = JsValue::make_object(Heap::default_heap().allocate_object());
        err_event.set_property("type", JsValue::make_string("error"));
        err_event.set_property("message", JsValue::make_string(message));
        err_event.set_property("filename", JsValue::make_string(m_resolved_url));
        err_event.set_property("lineno", JsValue::make_number(0));
        err_event.set_property("colno", JsValue::make_number(0));
        err_event.set_property("error", JsValue::make_null());
        err_event.set_property("target", self_obj);
        err_event.set_property("currentTarget", self_obj);
        attach_event_methods(err_event, control, /*cancelable=*/true);

        JsValue global_onerr = env->get("onerror");
        JsValue self_onerr = self_obj.get_property("onerror");
        auto call_worker_onerror = [&](const JsValue& handler) {
            if (!handler.is_function()) return;
            JsValue ret = JsValue::make_undefined();
            JsValue ignored;
            if (js_capture_throw([&]() {
                    ret = handler.call_with_this(self_obj, {
                        JsValue::make_string(message),
                        JsValue::make_string(m_resolved_url),
                        JsValue::make_number(0),
                        JsValue::make_number(0),
                        JsValue::make_null()
                    });
                }, ignored)) {
                if (ret.type == JsType::Boolean && ret.bool_val) {
                    control->default_prevented = true;
                    err_event.set_property("defaultPrevented", JsValue::make_boolean(true));
                }
            }
        };
        if (global_onerr.is_function()) {
            call_worker_onerror(global_onerr);
        } else if (self_onerr.is_function()) {
            call_worker_onerror(self_onerr);
        }

        auto err_listeners = worker_listeners.snapshot("error");
        for (const auto& entry : err_listeners) {
            if (control->immediate_stopped) break;
            if (entry.once) worker_listeners.remove("error", entry.callback);
            invoke_event_listener(entry.callback, self_obj, err_event, nullptr);
        }

        if (!control->default_prevented) {
            post_error(message, m_resolved_url, 0, 0, /*release_after=*/false);
        }
    };

    auto run_script = [&report_error](const std::function<void()>& body) {
        JsValue thrown;
        bool ok = false;
        {
            JsScriptScope script_scope; // promise reactions run when the script is done
            ok = js_capture_throw(body, thrown);
        }
        if (!ok) report_error(js_describe_thrown(thrown));
        return ok;
    };

    // postMessage(data, transfer) inside a worker. Encode synchronously while
    // this agent owns `data`; the owner page later decodes an inert packet.
    auto post_msg_fn = JsValue::make_native_function([this](const std::vector<JsValue>& args) {
        if (args.empty() || m_terminated.load(std::memory_order_acquire)) {
            return JsValue::make_undefined();
        }
        auto message = clone_message_or_throw(args[0], args.size() > 1 ? worker_transfer_list(args[1]) : std::vector<JsValue>{});

        post_to_owner([weak_self = weak_from_this(), message = std::move(message)]() {
            auto worker = weak_self.lock();
            if (!worker || worker->m_terminated.load(std::memory_order_acquire)) return;
            worker->dispatch_page_message(message);
        });

        return JsValue::make_undefined();
    });
    env->define("postMessage", post_msg_fn);
    self_obj.set_property("postMessage", post_msg_fn);

    // close() inside worker
    auto close_fn = JsValue::make_native_function([this](const std::vector<JsValue>&) {
        m_running.store(false, std::memory_order_release);
        m_cv.notify_all();
        return JsValue::make_undefined();
    });
    env->define("close", close_fn);
    self_obj.set_property("close", close_fn);

    // addEventListener / removeEventListener inside worker
    auto add_el_fn = JsValue::make_native_function([&worker_listeners](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            const bool once = (args.size() >= 3) && read_once_option(args[2]);
            worker_listeners.add(args[0].to_string(), args[1], once);
        }
        return JsValue::make_undefined();
    });
    auto rem_el_fn = JsValue::make_native_function([&worker_listeners](const std::vector<JsValue>& args) {
        if (args.size() >= 2) {
            worker_listeners.remove(args[0].to_string(), args[1]);
        }
        return JsValue::make_undefined();
    });
    env->define("addEventListener", add_el_fn);
    self_obj.set_property("addEventListener", add_el_fn);
    env->define("removeEventListener", rem_el_fn);
    self_obj.set_property("removeEventListener", rem_el_fn);

    // importScripts() belongs only to a classic worker global. Module workers
    // must use their static import graph, and deliberately do not expose this
    // classic-script escape hatch.
    if (m_options.type == WorkerType::Classic) {
        // HTML §10.2.5.4, subject to the local-file boundary, HTTP 2xx check,
        // and WHATWG JavaScript MIME policy.
        auto import_scripts_fn = JsValue::make_native_function(
            [this, &worker_js, worker_context](const std::vector<JsValue>& args) {
                for (const auto& arg : args) {
                    if (m_terminated.load(std::memory_order_acquire) ||
                        g_process_shutting_down.load(std::memory_order_acquire)) {
                        return JsValue::make_undefined();
                    }
                    const std::string url = arg.to_string();
                    std::string err;
                    std::string loaded_url;
                    auto imported = load_worker_script(url, worker_context, RequestMode::NoCors,
                                                       err, loaded_url,
                                                       ModuleScriptKind::JavaScript, nullptr,
                                                       "script-src-elem");
                    if (!imported) {
                        js_throw_error(JsErrorKind::Error,
                                       "NetworkError: Failed to execute 'importScripts' on 'WorkerGlobalScope': " + err);
                    }
                    JsInterpreter::ScriptOrModuleScope imported_scope(
                        worker_js,
                        JsInterpreter::ScriptOrModuleRecord{
                            true, !loaded_url.empty() ? loaded_url : m_resolved_url, false, false});
                    worker_js.run(*imported);
                }
                return JsValue::make_undefined();
            });
        env->define("importScripts", import_scripts_fn);
        self_obj.set_property("importScripts", import_scripts_fn);
    }

    // Both classic and module workers have a persistent module map so dynamic
    // `import()` works in classic workers and shares module instances with
    // static `import` in module workers (HTML §8.1.6.4 / §10.2.5).
    auto worker_modules = std::make_shared<ScriptModuleGraph>(worker_js);
    auto worker_alive = std::make_shared<bool>(true);
    struct WorkerAliveGuard {
        std::shared_ptr<bool> flag;
        JsInterpreter& js;
        ~WorkerAliveGuard() {
            *flag = false;
            js.set_dynamic_import_handler(nullptr);
        }
    } worker_alive_guard{worker_alive, worker_js};

    worker_js.set_dynamic_import_handler(
        [this, worker_modules, worker_alive, worker_context](
            const std::string& specifier,
            const JsInterpreter::ImportAttributes& attributes,
            const JsInterpreter::ScriptOrModuleRecord& referrer) -> JsValue {
            if (!*worker_alive || m_terminated.load(std::memory_order_acquire) ||
                g_process_shutting_down.load(std::memory_order_acquire)) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError, "Worker is terminating"));
            }

            const std::string referrer_base =
                (referrer.has_script && !referrer.base_url.empty())
                    ? referrer.base_url
                    : (!m_resolved_url.empty() ? m_resolved_url : worker_context.base_url);

            std::string resolved_url;
            if (!resolve_module_specifier_url(specifier, referrer_base, resolved_url)) {
                return Promise::make_rejected(js_make_error(
                    JsErrorKind::TypeError,
                    "Failed to resolve module specifier '" + specifier +
                        "': Relative references must start with either \"/\", \"./\", or \"../\"."));
            }

            ResourceRequestContext req_ctx = worker_context;
            req_ctx.mode = RequestMode::Cors;
            req_ctx.base_url = referrer_base;
            if (referrer.has_script) {
                req_ctx.include_credentials = referrer.include_credentials;
                req_ctx.omit_credentials = referrer.omit_credentials;
            }

            auto promise = std::make_shared<PromiseData>();
            JsValue promise_obj = Promise::create_promise_instance(promise);
            const bool cached = worker_modules->is_cached_record(resolved_url);

            // The attributes ride along by value: the handler's parameter is
            // gone by the time this job runs.
            auto job = [this, worker_modules, worker_alive, resolved_url, req_ctx, attributes,
                       promise]() {
                if (!*worker_alive || m_terminated.load(std::memory_order_acquire) ||
                    g_process_shutting_down.load(std::memory_order_acquire)) {
                    return;
                }
                JsScriptScope script_scope;
                ModuleEvalResult res = worker_modules->import_resolved(resolved_url, req_ctx, attributes);
                if (res.status == ModuleEvalStatus::Completed) {
                    Promise::resolve(promise, res.module_namespace);
                } else if (res.status == ModuleEvalStatus::Pending) {
                    auto eval_data = Promise::state_of(res.evaluation_promise);
                    if (!eval_data) {
                        Promise::resolve(promise, res.module_namespace);
                    } else {
                        eval_data->handled = true;
                        JsValue module_ns = res.module_namespace;
                        Promise::subscribe(
                            eval_data,
                            [promise, module_ns](bool rejected, const JsValue& value) {
                                if (rejected) Promise::reject(promise, value);
                                else Promise::resolve(promise, module_ns);
                            },
                            js_roots({module_ns}));
                    }
                } else if (res.status == ModuleEvalStatus::AbruptCompletion) {
                    Promise::reject(promise, res.error);
                } else {
                    Promise::reject(promise, js_make_error(
                        JsErrorKind::TypeError,
                        "Failed to fetch dynamically imported module: " + resolved_url));
                }
            };

            if (cached) {
                EventLoop::default_loop().post_microtask(std::move(job));
            } else {
                EventLoop::default_loop().post_task(std::move(job));
            }
            return promise_obj;
        });

    // Initial evaluation of the worker script. A worker whose script or
    // module graph fails to load/evaluate never enters the message loop.
    if (!run_script([&] {
            if (m_options.type == WorkerType::Module) {
                ModuleEvalResult res =
                    worker_modules->evaluate_prefetched_entry(script_source, m_resolved_url, worker_context);
                if (res.status == ModuleEvalStatus::FetchFailed) {
                    js_throw_error(JsErrorKind::Error,
                                   res.fetch_error.empty() ? "NetworkError: Failed to load module"
                                                           : res.fetch_error);
                } else if (res.status == ModuleEvalStatus::AbruptCompletion) {
                    throw JsThrow{res.error};
                } else if (res.status == ModuleEvalStatus::Pending) {
                    auto eval_data = Promise::state_of(res.evaluation_promise);
                    if (eval_data) {
                        eval_data->handled = true;
                        Promise::subscribe(
                            eval_data,
                            [this, worker_alive, &report_error](bool rejected, const JsValue& value) {
                                if (!rejected) return;
                                if (!*worker_alive || m_terminated.load(std::memory_order_acquire) ||
                                    g_process_shutting_down.load(std::memory_order_acquire)) {
                                    return;
                                }
                                report_error(js_describe_thrown(value));
                            });
                    }
                }
            } else {
                JsInterpreter::ScriptOrModuleScope classic_worker_scope(
                    worker_js,
                    JsInterpreter::ScriptOrModuleRecord{true, m_resolved_url, false, false});
                worker_js.run(script_source);
            }
        })) {
        return;
    }
    worker_loop.tick();

    // Message pump: wait for a message from the page or for the worker's next
    // timer, whichever comes first.
    while (m_running.load(std::memory_order_acquire) &&
           !m_terminated.load(std::memory_order_acquire) &&
           !g_process_shutting_down.load(std::memory_order_acquire)) {
        std::shared_ptr<JsStructuredClone> incoming_message;
        bool have_message = false;
        {
            std::unique_lock<std::mutex> lock(m_queue_mutex);
            auto woken = [this]() {
                return m_owner_task_pending ||
                       !m_incoming_messages.empty() ||
                       !m_running.load(std::memory_order_acquire) ||
                       m_terminated.load(std::memory_order_acquire) ||
                       g_process_shutting_down.load(std::memory_order_acquire);
            };
            const auto next_timer = worker_loop.time_until_next();
            if (!next_timer) {
                m_cv.wait(lock, woken);
            } else if (next_timer->count() > 0) {
                m_cv.wait_for(lock, *next_timer, woken);
            }
            if (!m_running.load(std::memory_order_acquire) ||
                m_terminated.load(std::memory_order_acquire) ||
                g_process_shutting_down.load(std::memory_order_acquire)) {
                break;
            }
            m_owner_task_pending = false;
            if (!m_incoming_messages.empty()) {
                incoming_message = std::move(m_incoming_messages.front());
                m_incoming_messages.pop();
                have_message = true;
            }
        }

        if (have_message) {
            // Decode after the queue lock is released, in the worker's agent.
            JsValue data;
            const bool read_ok = incoming_message
                ? js_read_structured_clone(*incoming_message, data)
                : (data = JsValue::make_undefined(), true);
            // A packet that will not materialize is messageerror at the
            // worker global, not a message (HTML §2.7.13's receive path).
            const char* event_type = read_ok ? "message" : "messageerror";
            const char* handler_prop = read_ok ? "onmessage" : "onmessageerror";

            auto control = std::make_shared<EventControl>();
            JsValue event = JsValue::make_object(Heap::default_heap().allocate_object());
            event.set_property("data", data);
            event.set_property("type", JsValue::make_string(event_type));
            event.set_property("target", self_obj);
            event.set_property("currentTarget", self_obj);
            attach_event_methods(event, control, /*cancelable=*/false);

            JsValue onmsg = env->get(handler_prop);
            if (!onmsg.is_function()) {
                onmsg = self_obj.get_property(handler_prop);
            }
            if (onmsg.is_function()) {
                run_script([&] { onmsg.call_with_this(self_obj, {event}); });
            }
            const auto listeners = worker_listeners.snapshot(event_type);
            for (const auto& entry : listeners) {
                if (control->immediate_stopped) break;
                if (entry.once) worker_listeners.remove(event_type, entry.callback);
                run_script([&] {
                    JsValue thrown;
                    invoke_event_listener(entry.callback, self_obj, event, &thrown);
                    if (!thrown.is_undefined()) js_throw(thrown);
                });
            }
        }

        worker_loop.tick();
    }
}

JsValue WorkerObject::attach_js_instance(const std::shared_ptr<WorkerObject>& worker) {
    JsValue inst = JsValue::make_object(Heap::default_heap().allocate_object());
    if (worker->m_owner_js) {
        worker->m_owner_js->js_instance = inst;
    }

    inst.set_property("postMessage", JsValue::make_native_function([worker](const std::vector<JsValue>& msg_args) {
        if (msg_args.empty()) return JsValue::make_undefined();
        worker->post_message(clone_message_or_throw(msg_args[0], msg_args.size() > 1 ? worker_transfer_list(msg_args[1]) : std::vector<JsValue>{}));
        return JsValue::make_undefined();
    }));

    inst.set_property("terminate", JsValue::make_native_function([worker](const std::vector<JsValue>&) {
        worker->terminate();
        return JsValue::make_undefined();
    }));

    inst.set_property("addEventListener", JsValue::make_native_function([worker](const std::vector<JsValue>& el_args) {
        if (el_args.size() >= 2) {
            const bool once = (el_args.size() >= 3) && read_once_option(el_args[2]);
            worker->add_event_listener(el_args[0].to_string(), el_args[1], once);
        }
        return JsValue::make_undefined();
    }));

    inst.set_property("removeEventListener", JsValue::make_native_function([worker](const std::vector<JsValue>& el_args) {
        if (el_args.size() >= 2) {
            worker->remove_event_listener(el_args[0].to_string(), el_args[1]);
        }
        return JsValue::make_undefined();
    }));

    inst.set_property("dispatchEvent", JsValue::make_native_function([worker](const std::vector<JsValue>& ev_args) {
        if (ev_args.empty() || !ev_args[0].is_object_like()) {
            js_throw_type_error("Failed to execute 'dispatchEvent' on 'Worker': parameter 1 is not of type 'Event'");
        }
        const std::string type = ev_args[0].get_property("type").to_string();
        worker->dispatch_page_custom_event(type, ev_args[0]);
        return JsValue::make_boolean(!ev_args[0].get_property("defaultPrevented").is_truthy());
    }));

    inst.set_property("onmessage", JsValue::make_null());
    inst.set_property("onerror", JsValue::make_null());

    return inst;
}

JsValue WorkerObject::create_js_instance(std::string_view script_url,
                                         ResourceRequestContext context,
                                         WorkerOptions options) {
    auto worker = std::make_shared<WorkerObject>(std::string(script_url),
                                                 std::move(context),
                                                 std::move(options));
    JsValue inst = attach_js_instance(worker);
    worker->start();
    return inst;
}

JsValue WorkerObject::create_constructor(ContextProvider context_provider) {
    // The realm's interface prototype object (Phase 1379): `Worker` was one
    // of the three host constructors installed without a `prototype`, which
    // left `o instanceof Worker` answering `false` where the operator asks
    // for the property and throws when it is not an object. It is rooted by
    // the constructor's own `prototype` property and by the payload capture;
    // the body reaches it through `current_captured()`, never through the
    // lambda (finding 792).
    JsValue proto = JsValue::make_object();
    if (proto.object_val) {
        auto& tag = proto.object_val->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string("Worker");
        tag.flags = PropertyMap::Configurable;
    }
    JsValue ctor = js_make_native("Worker", 1, [context_provider = std::move(context_provider)](const std::vector<JsValue>& args) {
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Failed to construct 'Worker': Please use the 'new' operator");
        }
        if (args.empty()) {
            js_throw_type_error("Failed to construct 'Worker': 1 argument required, but only 0 present");
        }
        const std::string script_url = args[0].to_string();
        WorkerOptions options = parse_worker_options(args);
        auto worker = std::make_shared<WorkerObject>(script_url, context_provider(), std::move(options));
        JsValue inst = attach_js_instance(worker);
        // The instance hangs under this constructor's own `prototype`, read
        // now — the property can have been deleted since, and the object
        // then keeps the realm's default like any other.
        const std::vector<JsValue>& kept = JsValue::current_captured();
        if (!kept.empty() && kept[0].object_val && inst.object_val) {
            inst.object_val->prototype = kept[0].object_val;
        }
        worker->start();
        return inst;
    });
    ctor.set_property("prototype", proto);
    ctor.set_payload_captured({proto});
    if (proto.object_val) {
        js_define_hidden(proto.object_val, "constructor", ctor);
    }
    return ctor;
}

} // namespace litebird
