#include "litebird/js/JsInterpreter.hpp"
#include "litebird/common/TerminalText.hpp"
#include "litebird/js/BuiltinsIntl.hpp"
#include "litebird/js/CacheStorage.hpp"
#include "litebird/js/DomWebrtcBindings.hpp"
#include "litebird/js/ServiceWorker.hpp"
#include "litebird/js/TypedArray.hpp"
#include "litebird/wasm/Wasm.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/Event.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/html/HtmlParser.hpp"
#include "litebird/xml/XmlDom.hpp"
#include "litebird/xml/XmlParser.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/IndexedDb.hpp"
#include "litebird/js/Json.hpp"
#include "litebird/js/Promise.hpp"
#include "litebird/js/Streams.hpp"
#include "litebird/js/Storage.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/net/UrlParser.hpp"
#include "litebird/net/Fetch.hpp"
#include "litebird/net/WebSocket.hpp"
#include "litebird/js/Worker.hpp"
#include "litebird/js/Generator.hpp"
#include "litebird/dom/IntersectionObserver.hpp"
#include "litebird/dom/ResizeObserver.hpp"
#include "litebird/dom/History.hpp"
#include "litebird/net/AbortController.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include <cmath>
#include <limits>
#include <iostream>

namespace litebird {

namespace {

// The collector calls these to walk closures' scopes; see Heap::EnvironmentTracer.
bool environment_enter(void* env, uint64_t epoch) {
    auto* scope = static_cast<JsEnvironment*>(env);
    if (scope->gc_epoch == epoch) return false;
    scope->gc_epoch = epoch;
    return true;
}

void* environment_trace(Heap& heap, void* env) {
    auto* scope = static_cast<JsEnvironment*>(env);
    if (scope->is_with_scope()) heap.mark_value(scope->with_object());
    heap.mark_value(scope->global_object_value());
    for (auto& binding : scope->bindings()) heap.mark_value(binding.value);
    return scope->parent_raw();
}

bool environment_reached(void* env, uint64_t epoch) {
    return static_cast<JsEnvironment*>(env)->gc_epoch == epoch;
}

void environment_clear(void* env) {
    static_cast<JsEnvironment*>(env)->clear_bindings();
}

} // namespace

namespace {
std::unique_ptr<JsIntrinsics> create_realm() {
    auto realm = std::make_unique<JsIntrinsics>();
    realm->install();
    // Objects created from here on, including the ones the members below
    // create while they are constructed, belong to this interpreter's realm.
    JsIntrinsics::set_current(realm.get());
    return realm;
}
}

JsInterpreter::JsInterpreter(std::shared_ptr<Document> doc)
    : m_realm(create_realm()), m_alive(std::make_shared<std::atomic<bool>>(true)),
      m_global_env(std::make_shared<JsEnvironment>()), m_document(std::move(doc)),
      m_history(std::make_shared<History>()), m_vm(m_document) {
    m_vm.set_interpreter(this);
    if (m_realm && m_realm->dom_realm) {
        dom::register_interpreter_for_realm(static_cast<dom::Realm*>(m_realm->dom_realm)->id, this);
    }
    Heap::EnvironmentTracer tracer;
    tracer.enter = &environment_enter;
    tracer.trace = &environment_trace;
    tracer.snapshot = &JsEnvironment::snapshot;
    tracer.reached = &environment_reached;
    tracer.clear = &environment_clear;
    Heap::set_environment_tracer(tracer);

    init_builtins();

    // Everything a script can still name lives in an environment, so this
    // interpreter's environments must be roots. Without this registration a
    // collection with an empty root list (the DevTools path) frees objects the
    // interpreter is still holding, and the next property read is a UAF.
    Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
        // Scopes with code running in them are reported separately (see
        // "Active scopes" in JsEval.cpp); the global scope is always live.
        if (m_global_env) m_global_env->collect_roots(roots);
        roots.push_back(&m_global_object);
        roots.push_back(&m_generator_proto);
        roots.push_back(&m_async_generator_proto);
        for (auto& [k, v] : m_vm.globals()) roots.push_back(&v);

        // A coroutine (async function) parked mid-body, or any frame currently
        // executing on its thread, keeps its local variables on a thread stack
        // the collector cannot scan; its scope is reachable from here instead.
        // A suspended generator (`!is_coroutine && !is_running()`) is traced
        // from its generator object's `trace_extra` so an unreachable generator
        // can be collected and its thread joined.
        for (auto& weak : m_generators) {
            auto frame = weak.lock();
            if (!frame || frame->is_done || !frame->frame_env) continue;
            if (!frame->is_coroutine && !frame->is_running()) continue;
            Heap::default_heap().mark_environment(frame->frame_env.get());
        }
    });
}

JsInterpreter::~JsInterpreter() {
    // Callbacks that outlive this interpreter (timers and promise reactions in
    // the process-wide event loop, DOM listeners) must not run script any more.
    m_alive->store(false);

    // Suspended generators and async functions hold frames that point back
    // into this interpreter. Unwind them now, while it still exists. Their
    // `finally` blocks do not run: no script may run from a destructor.
    for (auto& weak : m_generators) {
        if (auto frame = weak.lock()) {
            frame->cancelled = true;
            frame->terminate(false);
        }
    }
    m_generators.clear();
    release_generator_scripts();
    // The DOM side of the realm lets go of its objects; functions made for
    // it stay callable and do nothing.
    if (m_realm && m_realm->dom_realm) {
        dom::register_interpreter_for_realm(static_cast<dom::Realm*>(m_realm->dom_realm)->id, nullptr);
    }
    dom::shutdown_realm(*m_realm);
    Heap::default_heap().remove_root_provider(this);
}

// Calls the window's listeners for `type`, then its `on<type>` handler.
void JsInterpreter::fire_window_event(const std::string& type) {
    JsValue event = JsValue::make_object();
    event.set_property("type", JsValue::make_string(type));
    event.set_property("target", m_global_object);
    event.set_property("currentTarget", m_global_object);
    event.set_property("bubbles", JsValue::make_boolean(false));
    event.set_property("cancelable", JsValue::make_boolean(false));

    if (m_window_listeners) {
        auto found = m_window_listeners->find(type);
        if (found != m_window_listeners->end()) {
            const auto listeners = found->second;       // a listener may change the table
            for (const auto& listener : listeners) js_call_guarded(listener, m_global_object, {event});
        }
    }
    JsValue handler = m_global_object.get_property("on" + type);
    if (handler.is_function()) js_call_guarded(handler, m_global_object, {event});
}

void JsInterpreter::notify_document_loaded() {
    if (m_load_notified) return;
    m_load_notified = true;
    JsIntrinsics* prev = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};

    if (m_document) {
        // DOMContentLoaded at the document, readystatechange, then load at
        // the window: see fire_load_events.
        JsScriptScope scope;
        dom::fire_load_events(dom::realm_of(*m_realm));
        return;
    }
    // No page: the bare window still hears that loading is over.
    fire_window_event("DOMContentLoaded");
    fire_window_event("load");
}

void JsInterpreter::notify_document_interactive() {
    if (!m_document || m_document->ready_state() != "loading") return;
    JsIntrinsics* prev = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};
    JsScriptScope scope;
    dom::Realm& realm = dom::realm_of(*m_realm);
    m_document->set_ready_state("interactive");
    dom::fire(realm, *m_document, "readystatechange");
}

void JsInterpreter::notify_window_resized() {
    JsIntrinsics* prev = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev};
    if (m_document) {
        JsScriptScope scope;
        dom::Realm& realm = dom::realm_of(*m_realm);
        dom::fire(realm, dom::window_of(realm), "resize");
        return;
    }
    fire_window_event("resize");
}

namespace {
// What Chromium 158 refuses to run as a classic script, measured case by
// case in tools/nosniff/matrix.py: a JavaScript MIME type runs whatever the
// headers say; a blockable type (image/, audio/, video/, text/csv) never
// runs, with or without X-Content-Type-Options: nosniff; any other type --
// including no Content-Type at all -- runs unless the response is nosniff,
// whose value is compared without regard to case. A refusal is a failed
// fetch: no source, and the element's error event, as a 404's.
bool classic_script_refused(const ResourceResponse& resp) {
    if (WorkerObject::is_javascript_mime_type(resp.content_type)) return false;
    MimeType mime;
    if (MimeType::parse(resp.content_type, mime)) {
        if (mime.type == "image" || mime.type == "audio" || mime.type == "video" ||
            (mime.type == "text" && mime.subtype == "csv")) {
            return true;
        }
    }
    return ResourceLoader::has_nosniff(resp);
}
}  // namespace

void JsInterpreter::load_page(std::string_view html, bool scripting,
                              const std::function<void(const std::string& source)>& before,
                              const std::string* source_bytes,
                              std::string_view transport_charset) {
    if (!m_document) return;
    JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct Restore { JsIntrinsics* p; ~Restore() { JsIntrinsics::set_current(p); } } guard{prev_intrinsics};
    std::shared_ptr<Document> document = m_document;
    document->clear_subresource_caches();
    document->install_default_layout_updater();

    struct DeferredScript {
        std::shared_ptr<Element> element;
        bool is_module{false};
        bool is_external{false};
        bool ok{false};
        std::string source;
        ResourceRequestContext module_context;
        ScriptOrModuleRecord classic_record;
    };
    std::vector<DeferredScript> deferred_scripts;
    std::size_t external_script_fetches = 0;
    static constexpr std::size_t kMaxExternalScriptFetches = 256;

    auto make_inline_script_record = [&](const Element& script) {
        ScriptOrModuleRecord rec;
        rec.has_script = true;
        rec.base_url = document->url();
        if ((rec.base_url == "about:srcdoc" || rec.base_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            rec.base_url = document->inherited_origin_url();
        }
        Url base;
        if (dom::document_base_url(dom::realm_of(*m_realm), *document, base)) {
            rec.base_url = base.href();
        }
        if (script.has_attribute("crossorigin") &&
            dom::ascii_lower(dom::strip_ascii_space(script.get_attribute("crossorigin"))) == "use-credentials") {
            rec.include_credentials = true;
        }
        return rec;
    };

    auto fetch_external_script = [&](const std::shared_ptr<Element>& script,
                                     std::string& source_out,
                                     ScriptOrModuleRecord& record_out) -> bool {
        source_out.clear();
        record_out = {};
        const std::string raw_src = dom::strip_ascii_space(script->get_attribute("src"));
        if (raw_src.empty() || external_script_fetches >= kMaxExternalScriptFetches) {
            return false;
        }
        ++external_script_fetches;

        ResourceRequestContext ctx;
        ctx.document_url = document->url();
        if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            ctx.document_url = document->inherited_origin_url();
        }
        ctx.base_url = ctx.document_url;
        Url base;
        if (dom::document_base_url(dom::realm_of(*m_realm), *document, base)) {
            ctx.base_url = base.href();
        }
        // A script is a page's subresource: it sends a `Referer` from the
        // document, under the script's own `referrerpolicy` attribute when
        // it names one, else the document's policy (Phase 919).
        ctx.send_referrer = true;
        ctx.referrer_url = ctx.document_url;
        ctx.referrer_policy = Document::element_referrer_policy(*script, *document);
        if (script->has_attribute("crossorigin")) {
            ctx.mode = RequestMode::Cors;
            if (dom::ascii_lower(dom::strip_ascii_space(script->get_attribute("crossorigin"))) == "use-credentials") {
                ctx.include_credentials = true;
            }
        } else {
            ctx.mode = RequestMode::NoCors;
        }

        const std::string resolved_src = ResourceLoader::resolve_url(ctx.base_url, raw_src);
        if (!resolved_src.empty() &&
            !document->csp().allows_url("script-src-elem", resolved_src, document->url(),
                                        script->get_attribute("nonce"))) {
            return false;
        }
        ResourceResponse resp = ResourceLoader::load_for_page(raw_src, ctx);
        if (!resp.success) return false;
        if (classic_script_refused(resp)) return false;

        record_out.has_script = true;
        record_out.base_url = !resp.url.empty() ? resp.url : ctx.base_url;
        record_out.include_credentials = ctx.include_credentials;

        std::string chosen_charset;
        MimeType mime;
        if (MimeType::parse(resp.content_type, mime)) {
            if (const std::string* cs = mime.parameter("charset")) {
                chosen_charset = encoding_name_for_label(*cs);
            }
        }
        if (chosen_charset.empty()) {
            chosen_charset = encoding_name_for_label(script->get_attribute("charset"));
        }
        if (chosen_charset.empty()) {
            chosen_charset = document->character_set();
        }
        source_out = decode_text(resp.body, chosen_charset);
        return true;
    };

    auto fire_script_event_if_observed = [&](const std::shared_ptr<Element>& script, const char* event_name) {
        const std::string handler_attr = std::string("on") + event_name;
        if (!script->has_listeners(event_name) && !script->has_attribute(handler_attr) && !script->script_object()) {
            return;
        }
        JsIntrinsics::set_current(m_realm.get());
        JsScriptScope scope;
        dom::fire(dom::realm_of(*m_realm), *script, event_name);
    };

    if (!scripting) {
        dom::set_script_runner(dom::realm_of(*m_realm), nullptr);
        dom::reset_module_graph(dom::realm_of(*m_realm), nullptr);
    } else {
        dom::reset_module_graph(dom::realm_of(*m_realm), this);
    }

    const auto on_script_parsed = [&](const std::shared_ptr<Element>& script) {
        if (!scripting) return;
        // Not in the page (inside a <template>, or an earlier script took
        // its parent out) or an unsupported script block type.
        if (!script->is_connected() || script->owner_document() != document) return;
        const dom::ScriptElementKind kind = dom::classify_script_element(*script);
        if (kind == dom::ScriptElementKind::Unsupported) return;
        if (kind == dom::ScriptElementKind::ImportMap) {
            // `<script type=importmap>` parses into the document's import
            // map — it never runs (tools/importmap).
            dom::Realm& realm = dom::realm_of(*m_realm);
            dom::register_import_map(realm, *document, script->text_content());
            return;
        }

        if (kind == dom::ScriptElementKind::Module) {
            dom::Realm& realm = dom::realm_of(*m_realm);
            ResourceRequestContext mod_ctx = dom::make_module_request_context(realm, *document, *script);
            if (script->has_attribute("src")) {
                const std::string raw_src = dom::strip_ascii_space(script->get_attribute("src"));
                const std::string resolved_mod = ResourceLoader::resolve_url(mod_ctx.base_url, raw_src);
                if (!resolved_mod.empty() &&
                    !document->csp().allows_url("script-src-elem", resolved_mod, document->url(),
                                                script->get_attribute("nonce"))) {
                    fire_script_event_if_observed(script, "error");
                    return;
                }
                if (script->has_attribute("async")) {
                    dom::schedule_async_module_script(realm, script, /*is_external=*/true, raw_src, std::move(mod_ctx));
                    return;
                }
                deferred_scripts.push_back(DeferredScript{script, /*is_module=*/true, /*is_external=*/true,
                                                          true, raw_src, std::move(mod_ctx), {}});
                return;
            }
            const std::string source = script->text_content();
            if (source.empty()) return;
            if (!document->csp().allows_inline_content("script-src-elem", source, script->get_attribute("nonce"))) {
                return;
            }
            if (script->has_attribute("async")) {
                dom::schedule_async_module_script(realm, script, /*is_external=*/false, source, std::move(mod_ctx));
                return;
            }
            deferred_scripts.push_back(DeferredScript{script, /*is_module=*/true, /*is_external=*/false,
                                                      true, source, std::move(mod_ctx), {}});
            return;
        }

        // HTML §4.12.1.1: `nomodule` and legacy `for`+`event` suppress classic scripts only.
        if (script->has_attribute("nomodule")) return;
        if (script->has_attribute("for") && script->has_attribute("event")) return;

        if (script->has_attribute("src")) {
            // HTML Standard §4.12.1.1: inline fallback text inside <script src="...">
            // never executes even if fetching `src` fails.
            std::string ext_source;
            ScriptOrModuleRecord ext_record;
            const bool fetched = fetch_external_script(script, ext_source, ext_record);
            if (script->has_attribute("defer") && !script->has_attribute("async")) {
                deferred_scripts.push_back(DeferredScript{script, /*is_module=*/false, /*is_external=*/true,
                                                          fetched, std::move(ext_source), {}, std::move(ext_record)});
                return;
            }
            if (!fetched) {
                fire_script_event_if_observed(script, "error");
                return;
            }
            if (before) before(ext_source);
            {
                JsIntrinsics::set_current(m_realm.get());
                JsScriptScope checkpoint;
            }
            auto previous = document->current_script();
            document->set_current_script(script);
            {
                ScriptOrModuleScope script_scope(*this, std::move(ext_record));
                eval_ast(ext_source);
            }
            document->set_current_script(previous);
            fire_script_event_if_observed(script, "load");
            return;
        }

        const std::string source = script->text_content();
        if (source.empty()) return;
        if (!document->csp().allows_inline_content("script-src-elem", source, script->get_attribute("nonce"))) {
            return;
        }
        ScriptOrModuleRecord inline_record = make_inline_script_record(*script);
        if (before) before(source);
        {
            // The JavaScript stack is empty, so what earlier scripts left
            // for later runs first: promise jobs, and the records a mutation
            // observer has of what the parser added since.
            JsIntrinsics::set_current(m_realm.get());
            JsScriptScope checkpoint;
        }
        auto previous = document->current_script();
        document->set_current_script(script);
        {
            ScriptOrModuleScope script_scope(*this, std::move(inline_record));
            eval_ast(source);
        }
        document->set_current_script(previous);
    };

    std::string text(html);
    // §13.2.6.5's change-the-encoding restart: when a meta the prescan window
    // never reached names another encoding and the document's confidence is
    // tentative, the parse continues on the raw bytes re-decoded — from the
    // meta on when a script has executed (in place: the script runs once and
    // what it wrote stands), from the first byte when nothing has (the
    // browser reads the page again in the asked encoding: the title before a
    // late meta re-decodes with the rest). The transport label still comes
    // first in the re-decode's own determination, so a header keeps authority.
    HtmlTreeBuilder::EncodingRestart encoding_restart;
    if (source_bytes) {
        const std::string document_encoding = document->character_set();
        const std::string transport(transport_charset);
        encoding_restart = [source_bytes, &text, document_encoding, transport,
                            &deferred_scripts](std::size_t offset, const std::string& pending) {
            HtmlTreeBuilder::EncodingRestartAnswer answer;
            if (offset == 0) {
                // The rewind restart: the tree built so far is dropped whole,
                // and the deferred scripts collected from it with it — the
                // re-parse collects its own from the re-decoded text.
                deferred_scripts.clear();
            }
            std::string remainder;
            HtmlParser::redecode_remainder(*source_bytes, text, offset, document_encoding, transport, pending,
                                           remainder, &answer.bytes_so_far_read_the_same);
            answer.text = std::move(remainder);
            return answer;
        };
    }
    HtmlParser::parse_into(document, text, scripting, on_script_parsed, encoding_restart);
    notify_document_interactive();

    // Execute parser-inserted deferred classic scripts and non-`async` module
    // scripts in document FIFO order after readyState becomes "interactive"
    // and before DOMContentLoaded.
    for (const auto& def : deferred_scripts) {
        if (!def.element || !def.element->is_connected() || def.element->owner_document() != document) continue;
        if (def.is_module) {
            dom::execute_module_script(dom::realm_of(*m_realm), def.element, def.is_external,
                                       def.source, def.module_context, before);
            continue;
        }
        if (!def.ok) {
            fire_script_event_if_observed(def.element, "error");
            continue;
        }
        if (before) before(def.source);
        auto previous = document->current_script();
        document->set_current_script(def.element);
        {
            ScriptOrModuleScope script_scope(*this, def.classic_record);
            eval_ast(def.source);
        }
        document->set_current_script(previous);
        fire_script_event_if_observed(def.element, "load");
    }
}

dom::Realm& JsInterpreter::dom_realm() {
    return dom::realm_of(*m_realm);
}

void JsInterpreter::set_document(std::shared_ptr<Document> doc) {
    m_document = std::move(doc);
    m_vm.set_document(m_document);
    if (!m_document) set_dynamic_import_handler(nullptr);
    init_builtins();
}

void JsInterpreter::navigate_document(std::shared_ptr<Document> doc) {
    JsIntrinsics* prev = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    if (m_document && m_document->browsing_realm_id() == dom::realm_of(*m_realm).id) {
        dom::discard_canvas_document(*m_document);
        m_document->set_browsing_realm_id(0);
    }
    m_load_notified = false;
    m_global_env = std::make_shared<JsEnvironment>();
    if (m_global_object.is_object() && m_global_object.object_val) {
        m_global_object.object_val->properties.clear();
        m_global_object.object_val->has_accessors = false;
        m_global_object.object_val->has_legacy_getters = false;
    }
    m_document = std::move(doc);
    m_vm.set_document(m_document);
    init_builtins();
    JsIntrinsics::set_current(prev);
}

bool JsInterpreter::load_xml_page(std::string_view xml_bytes, const std::string& content_type,
                                  bool scripting,
                                  const std::function<void(const std::string& source)>& before,
                                  std::string_view transport_charset) {
    if (!m_document) return false;
    JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct RestoreIntrinsics {
        JsIntrinsics* prev;
        ~RestoreIntrinsics() { JsIntrinsics::set_current(prev); }
    } restore_guard{prev_intrinsics};

    std::shared_ptr<Document> document = m_document;
    document->clear_subresource_caches();
    document->set_content_type(content_type);
    document->set_ready_state("loading");
    document->install_default_layout_updater();

    std::string xml_text, xml_enc;
    xml::XmlError xml_err;
    if (xml::xml_encoding(xml_bytes, xml_enc, xml_err, transport_charset) && !xml_enc.empty()) {
        document->set_character_set(xml_enc);
    } else {
        std::string tc = encoding_name_for_label(transport_charset);
        document->set_character_set(tc.empty() ? std::string("UTF-8") : tc);
    }
    if (!xml::decode_xml(xml_bytes, xml_text, xml_enc, xml_err, transport_charset) ||
        !xml::parse_xml_document(document, xml_text, xml_err)) {
        document->take_children();
        document->set_doctype(Doctype{});
        auto root = xml::make_element(document, "http://www.mozilla.org/newlayout/xml/parsererror.xml",
                                      std::string(), "parsererror");
        auto message = std::make_shared<Text>(xml_err.describe());
        message->set_owner_document(document);
        root->append_child(message);
        document->append_child(root);
        notify_document_interactive();
        return false;
    }
    document->set_character_set(xml_enc);

    if (!scripting) {
        dom::set_script_runner(dom::realm_of(*m_realm), nullptr);
        dom::reset_module_graph(dom::realm_of(*m_realm), nullptr);
        notify_document_interactive();
        return true;
    }
    dom::reset_module_graph(dom::realm_of(*m_realm), this);

    struct DeferredScript {
        std::shared_ptr<Element> element;
        bool is_module{false};
        bool is_external{false};
        bool ok{false};
        std::string source;
        ResourceRequestContext module_context;
        ScriptOrModuleRecord classic_record;
    };
    std::vector<DeferredScript> deferred_scripts;
    std::size_t external_script_fetches = 0;
    static constexpr std::size_t kMaxExternalScriptFetches = 256;

    auto make_inline_script_record = [&](const Element& script) {
        ScriptOrModuleRecord rec;
        rec.has_script = true;
        rec.base_url = document->url();
        if ((rec.base_url == "about:srcdoc" || rec.base_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            rec.base_url = document->inherited_origin_url();
        }
        Url base;
        if (dom::document_base_url(dom::realm_of(*m_realm), *document, base)) {
            rec.base_url = base.href();
        }
        if (script.has_attribute("crossorigin") &&
            dom::ascii_lower(dom::strip_ascii_space(script.get_attribute("crossorigin"))) == "use-credentials") {
            rec.include_credentials = true;
        }
        return rec;
    };

    auto fetch_external_script = [&](const std::shared_ptr<Element>& script,
                                     std::string& source_out,
                                     ScriptOrModuleRecord& record_out) -> bool {
        source_out.clear();
        record_out = {};
        const std::string raw_src = dom::strip_ascii_space(script->get_attribute("src"));
        if (raw_src.empty() || external_script_fetches >= kMaxExternalScriptFetches) return false;
        ++external_script_fetches;

        ResourceRequestContext ctx;
        ctx.document_url = document->url();
        if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            ctx.document_url = document->inherited_origin_url();
        }
        ctx.base_url = ctx.document_url;
        Url base;
        if (dom::document_base_url(dom::realm_of(*m_realm), *document, base)) {
            ctx.base_url = base.href();
        }
        // A script is a page's subresource: it sends a `Referer` from the
        // document, under the script's own `referrerpolicy` attribute when
        // it names one, else the document's policy (Phase 919).
        ctx.send_referrer = true;
        ctx.referrer_url = ctx.document_url;
        ctx.referrer_policy = Document::element_referrer_policy(*script, *document);
        if (script->has_attribute("crossorigin")) {
            ctx.mode = RequestMode::Cors;
            if (dom::ascii_lower(dom::strip_ascii_space(script->get_attribute("crossorigin"))) == "use-credentials") {
                ctx.include_credentials = true;
            }
        } else {
            ctx.mode = RequestMode::NoCors;
        }

        const std::string resolved_src = ResourceLoader::resolve_url(ctx.base_url, raw_src);
        if (!resolved_src.empty() &&
            !document->csp().allows_url("script-src-elem", resolved_src, document->url(),
                                        script->get_attribute("nonce"))) {
            return false;
        }
        ResourceResponse resp = ResourceLoader::load_for_page(raw_src, ctx);
        if (!resp.success) return false;
        if (classic_script_refused(resp)) return false;

        record_out.has_script = true;
        record_out.base_url = !resp.url.empty() ? resp.url : ctx.base_url;
        record_out.include_credentials = ctx.include_credentials;

        std::string chosen_charset;
        MimeType mime;
        if (MimeType::parse(resp.content_type, mime)) {
            if (const std::string* cs = mime.parameter("charset")) chosen_charset = encoding_name_for_label(*cs);
        }
        if (chosen_charset.empty()) {
            chosen_charset = encoding_name_for_label(script->get_attribute("charset"));
        }
        if (chosen_charset.empty()) {
            chosen_charset = document->character_set();
        }
        source_out = decode_text(resp.body, chosen_charset);
        return true;
    };

    auto fire_script_event_if_observed = [&](const std::shared_ptr<Element>& script, const char* event_name) {
        const std::string handler_attr = std::string("on") + event_name;
        if (!script->has_listeners(event_name) && !script->has_attribute(handler_attr) && !script->script_object()) {
            return;
        }
        JsIntrinsics::set_current(m_realm.get());
        JsScriptScope scope;
        dom::fire(dom::realm_of(*m_realm), *script, event_name);
    };

    std::vector<std::shared_ptr<Element>> scripts;
    for_each_descendant(*document, [&](Node& n) {
        if (!n.is_element()) return true;
        auto& el = static_cast<Element&>(n);
        if (el.element_namespace() == ElementNamespace::HTML && el.tag_name() == "script") {
            scripts.push_back(std::static_pointer_cast<Element>(el.shared_from_this()));
        }
        return true;
    });

    for (const auto& script : scripts) {
        if (!script->is_connected() || script->owner_document() != document) continue;
        const dom::ScriptElementKind kind = dom::classify_script_element(*script);
        if (kind == dom::ScriptElementKind::Unsupported) continue;
        if (kind == dom::ScriptElementKind::ImportMap) {
            // `<script type=importmap>` parses into the document's import
            // map — it never runs; XHTML registers it the same way
            // (tools/importmap).
            dom::Realm& realm = dom::realm_of(*m_realm);
            dom::register_import_map(realm, *document, script->text_content());
            continue;
        }

        if (kind == dom::ScriptElementKind::Module) {
            dom::Realm& realm = dom::realm_of(*m_realm);
            ResourceRequestContext mod_ctx = dom::make_module_request_context(realm, *document, *script);
            if (script->has_attribute("src")) {
                const std::string raw_src = dom::strip_ascii_space(script->get_attribute("src"));
                const std::string resolved_mod = ResourceLoader::resolve_url(mod_ctx.base_url, raw_src);
                if (!resolved_mod.empty() &&
                    !document->csp().allows_url("script-src-elem", resolved_mod, document->url(),
                                                script->get_attribute("nonce"))) {
                    fire_script_event_if_observed(script, "error");
                    continue;
                }
                if (script->has_attribute("async")) {
                    dom::schedule_async_module_script(realm, script, /*is_external=*/true, raw_src, std::move(mod_ctx));
                    continue;
                }
                deferred_scripts.push_back(DeferredScript{script, /*is_module=*/true, /*is_external=*/true,
                                                          true, raw_src, std::move(mod_ctx), {}});
                continue;
            }
            const std::string source = script->text_content();
            if (source.empty()) continue;
            if (!document->csp().allows_inline_content("script-src-elem", source, script->get_attribute("nonce"))) {
                continue;
            }
            if (script->has_attribute("async")) {
                dom::schedule_async_module_script(realm, script, /*is_external=*/false, source, std::move(mod_ctx));
                continue;
            }
            deferred_scripts.push_back(DeferredScript{script, /*is_module=*/true, /*is_external=*/false,
                                                      true, source, std::move(mod_ctx), {}});
            continue;
        }

        if (script->has_attribute("nomodule")) continue;
        if (script->has_attribute("for") && script->has_attribute("event")) continue;

        if (script->has_attribute("src")) {
            std::string ext_source;
            ScriptOrModuleRecord ext_record;
            const bool fetched = fetch_external_script(script, ext_source, ext_record);
            if (script->has_attribute("defer") && !script->has_attribute("async")) {
                deferred_scripts.push_back(DeferredScript{script, /*is_module=*/false, /*is_external=*/true,
                                                          fetched, std::move(ext_source), {}, std::move(ext_record)});
                continue;
            }
            if (!fetched) {
                fire_script_event_if_observed(script, "error");
                continue;
            }
            if (before) before(ext_source);
            {
                JsIntrinsics::set_current(m_realm.get());
                JsScriptScope checkpoint;
            }
            auto previous = document->current_script();
            document->set_current_script(script);
            {
                ScriptOrModuleScope script_scope(*this, std::move(ext_record));
                eval_ast(ext_source);
            }
            document->set_current_script(previous);
            fire_script_event_if_observed(script, "load");
            continue;
        }

        const std::string source = script->text_content();
        if (source.empty()) continue;
        if (!document->csp().allows_inline_content("script-src-elem", source, script->get_attribute("nonce"))) {
            continue;
        }
        ScriptOrModuleRecord inline_record = make_inline_script_record(*script);
        if (before) before(source);
        {
            JsIntrinsics::set_current(m_realm.get());
            JsScriptScope checkpoint;
        }
        auto previous = document->current_script();
        document->set_current_script(script);
        {
            ScriptOrModuleScope script_scope(*this, std::move(inline_record));
            eval_ast(source);
        }
        document->set_current_script(previous);
    }

    notify_document_interactive();

    for (const auto& def : deferred_scripts) {
        if (!def.element || !def.element->is_connected() || def.element->owner_document() != document) continue;
        if (def.is_module) {
            dom::execute_module_script(dom::realm_of(*m_realm), def.element, def.is_external,
                                       def.source, def.module_context, before);
            continue;
        }
        if (!def.ok) {
            fire_script_event_if_observed(def.element, "error");
            continue;
        }
        if (before) before(def.source);
        auto previous = document->current_script();
        document->set_current_script(def.element);
        {
            ScriptOrModuleScope script_scope(*this, def.classic_record);
            eval_ast(def.source);
        }
        document->set_current_script(previous);
        fire_script_event_if_observed(def.element, "load");
    }
    return true;
}

std::shared_ptr<BytecodeFunction> JsInterpreter::compile_to_bytecode(std::string_view source) {
    auto text = std::make_shared<const std::string>(source);
    JsLexer lexer(*text);
    auto tokens = lexer.tokenize_all();
    JsParser parser(std::move(tokens), text);
    auto program = parser.parse_program();
    BytecodeCompiler compiler;
    return compiler.compile(program.get());
}

// Scripts run on the tree-walking interpreter, once.
//
// This used to try the bytecode VM first and, on any exception, re-run the
// whole script from the top in the tree-walker. Everything the script had
// already done (logging, DOM changes, network requests) then happened twice.
// The VM is still available through eval_bytecode() for code that wants it.
JsValue JsInterpreter::eval(std::string_view source) {
    return eval_ast(source);
}

JsValue JsInterpreter::eval_bytecode(std::string_view source) {
    JsIntrinsics* prev_intrinsics = &JsIntrinsics::get();
    JsIntrinsics::set_current(m_realm.get());
    struct RestoreIntrinsics {
        JsIntrinsics* prev;
        ~RestoreIntrinsics() { JsIntrinsics::set_current(prev); }
    } restore_guard{prev_intrinsics};

    m_vm.globals().clear();
    m_vm.clear_lexical_globals();
    m_vm.set_global_object(m_global_object);
    m_vm.set_global("this", m_global_object);
    for (const auto& binding : m_global_env->bindings()) {
        if (binding.is_lexical) {
            m_vm.add_prior_lexical_global(binding.name, binding.is_const);
            m_vm.set_global(binding.name, binding.value);
        }
    }
    auto fn = compile_to_bytecode(source);
    JsValue result = JsValue::make_undefined();
    // The result may be an otherwise unreachable object; queued callbacks
    // can collect it before control returns to the host.
    struct ResultRoot {
        JsValue& value;
        explicit ResultRoot(JsValue& v) : value(v) {
            Heap::default_heap().add_root_provider(this, [this](std::vector<JsValue*>& roots) {
                roots.push_back(&value);
            });
        }
        ~ResultRoot() { Heap::default_heap().remove_root_provider(this); }
    } result_root(result);
    std::exception_ptr pending;
    {
        JsScriptScope script_scope;
        try {
            result = m_vm.interpret(fn);
        } catch (const JsThrow& thrown) {
            // Keep the actual thrown object alive across a job that calls gc.
            result = thrown.value;
            pending = std::current_exception();
        } catch (const std::exception& error) {
            // Engine-internal unwinds are not completed host scripts.
            if (js_is_internal_unwind(error)) throw;
            pending = std::current_exception();
        }
        // Microtasks can execute tree-walker functions, so publish VM lexicals
        // before the outermost script checkpoint, including after a throw.
        for (const auto& [name, is_const] : fn->global_lexicals) {
            auto it = m_vm.globals().find(name);
            if (it != m_vm.globals().end()) {
                m_global_env->initialize_lexical(name, it->second, is_const);
            }
        }
        for (const auto& [k, v] : m_vm.globals()) {
            if (k == "this") continue;
            if (auto* existing = m_global_env->find_own(k); existing && existing->is_lexical) {
                if (!existing->is_readonly) existing->value = v;
            }
        }
    }
    if (pending) std::rethrow_exception(pending);
    return result;
}

JsValue JsInterpreter::eval_ast(std::string_view source) {
    m_last_eval_failed = false;
    // When this scope ends the script has finished and the JavaScript stack is
    // empty, so promise callbacks it queued run before control returns to the
    // host. That is what a browser does after every <script>.
    JsScriptScope script_scope;
    try {
        return run(source);
    } catch (const JsSyntaxError& error) {
        // A script with a syntax error does not run at all, not even the part
        // before the error.
        js_report_uncaught(error);
    } catch (const JsThrow& thrown) {
        js_report_uncaught(thrown);
    } catch (const GeneratorAbortException&) {
        throw;
    } catch (const std::exception& ex) {
        js_report_uncaught(ex);
    }
    m_last_eval_failed = true;
    return JsValue::make_undefined();
}

namespace {

/// setTimeout's delay argument: anything that is not a positive finite number
/// means "as soon as possible".
int timer_delay_from(const JsValue& value) {
    const double ms = value.is_undefined() ? 0.0 : js_to_number(value);
    if (!(ms > 0)) return 0;                        // also catches NaN
    if (ms > 2147483647.0) return 2147483647;
    return static_cast<int>(ms);
}

uint32_t timer_id_from(const JsValue& value) {
    const double id = js_to_number(value);
    if (!(id >= 1) || id > 4294967295.0) return 0;  // 0 is never a live timer
    return static_cast<uint32_t>(id);
}

/// The %Function.prototype% a function of this kind hangs under (§20.2.3.2,
/// §27.3.3.2), of `realm`: the kind's own prototype for an async function, a
/// generator or an async generator, the ordinary one for everything else.
JsObject* kind_prototype_of(const JsValue& fn, JsIntrinsics& realm) {
    const JsValue::FunctionData* fd = fn.function_data();
    if (!fd) return realm.function_proto;
    if (fd->is_generator && fd->is_async) return realm.async_generator_function_proto;
    if (fd->is_generator) return realm.generator_function_proto;
    if (fd->is_async) return realm.async_function_proto;
    return realm.function_proto;
}

} // namespace

void JsInterpreter::init_builtins() {
    // The runner's script runner: test262's $262.evalScript contract says
    // "run source as a script", which indirect eval is not -- a script's vars
    // are non-configurable global properties and its lexical declarations
    // collide with the ones a previous script made (ECMA-262 §16.1.7), where
    // an eval's var is configurable and confined to the call (§19.2.1.2).
    // It sits beside `gc` as shell surface: non-enumerable (the bindings
    // init_builtins defines are marked builtin below), resolved by name, and
    // described like any library global. The test262 runner is the caller.
    m_global_env->define("__litebird_run_script__", JsValue::make_native_function([this](const std::vector<JsValue>& args) {
        if (args.empty()) return JsValue::make_undefined();
        const std::string source = js_to_string(args[0]);
        JsScriptScope script_scope;
        return run(source);
    }));

    // gc function
    m_global_env->define("gc", JsValue::make_native_function([this](const std::vector<JsValue>&) {
        // Everything this interpreter can reach is reported by its root
        // provider, including the scopes of every function on the call stack.
        auto stats = Heap::default_heap().collect_garbage();
        JsValue res = JsValue::make_object();
        res.set_property("total_cells", JsValue::make_number(stats.total_cells));
        res.set_property("alive_cells", JsValue::make_number(stats.alive_cells));
        res.set_property("collected_cells", JsValue::make_number(stats.collected_cells));
        res.set_property("bytes_allocated", JsValue::make_number(stats.bytes_allocated));
        res.set_property("collections_count", JsValue::make_number(stats.collections_count));
        return res;
    }));

    // Console arguments are page-controlled. Filter their displayed text at
    // the stream boundary, even on redirected streams; keep values and count
    // keys unchanged. Program-owned warning/error ANSI prefixes stay intact.
    JsValue console_obj = JsValue::make_object();
    console_obj.set_property("log", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        for (size_t i = 0; i < args.size(); ++i) {
            std::cout << terminal_safe(js_output_text(args[i].inspect())) << (i + 1 < args.size() ? " " : "");
        }
        std::cout << std::endl;
        return JsValue::make_undefined();
    }));
    console_obj.set_property("warn", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        std::cout << "\033[33m[WARN] ";
        for (const auto& a : args) std::cout << terminal_safe(js_output_text(a.inspect())) << " ";
        std::cout << "\033[0m" << std::endl;
        return JsValue::make_undefined();
    }));
    console_obj.set_property("error", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        std::cerr << "\033[31m[ERROR] ";
        for (const auto& a : args) std::cerr << terminal_safe(js_output_text(a.inspect())) << " ";
        std::cerr << "\033[0m" << std::endl;
        return JsValue::make_undefined();
    }));
    // info/debug/table/assert/trace exist on every real console; scripts call
    // them without checking.
    console_obj.set_property("info", console_obj.get_property("log"));
    console_obj.set_property("debug", console_obj.get_property("log"));
    console_obj.set_property("table", console_obj.get_property("log"));
    console_obj.set_property("trace", console_obj.get_property("log"));
    console_obj.set_property("assert", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        if (args.empty() || !args[0].is_truthy()) {
            std::cerr << "Assertion failed";
            for (size_t i = 1; i < args.size(); ++i) std::cerr << (i == 1 ? ": " : " ") << terminal_safe(js_output_text(args[i].inspect()));
            std::cerr << std::endl;
        }
        return JsValue::make_undefined();
    }));
    // The rest of the console a page may call without checking. Groups are
    // not indented and timers print nothing: neither can be the same on
    // every run, and output that differs between runs cannot be tested.
    console_obj.set_property("dir", console_obj.get_property("log"));
    console_obj.set_property("group", console_obj.get_property("log"));
    console_obj.set_property("groupCollapsed", console_obj.get_property("log"));
    for (const char* name : {"groupEnd", "time", "timeEnd", "timeLog", "timeStamp", "clear", "profile", "profileEnd"}) {
        console_obj.set_property(name, JsValue::make_native_function([](const std::vector<JsValue>&) {
            return JsValue::make_undefined();
        }));
    }
    auto counters = std::make_shared<std::unordered_map<std::string, int>>();
    console_obj.set_property("count", JsValue::make_native_function([counters](const std::vector<JsValue>& args) {
        const std::string label = args.empty() || args[0].is_undefined() ? std::string("default") : args[0].to_string();
        std::cout << terminal_safe(js_output_text(label)) << ": " << ++(*counters)[label] << std::endl;
        return JsValue::make_undefined();
    }));
    console_obj.set_property("countReset", JsValue::make_native_function([counters](const std::vector<JsValue>& args) {
        const std::string label = args.empty() || args[0].is_undefined() ? std::string("default") : args[0].to_string();
        (*counters)[label] = 0;
        return JsValue::make_undefined();
    }));
    m_global_env->define("console", console_obj);

    JsValue win_obj = (m_global_object.is_object() && m_global_object.object_val)
                          ? m_global_object
                          : JsValue::make_object();

    // With a page, the global object is a Window: everything a window has
    // (events, location, history, storage, the document) comes from the DOM
    // bindings, attached at the end of this function. Without one, as in a
    // script run on its own, it is a bare object with the few members that
    // need no page.
    if (!m_document) {
        JsValue local_store = Storage::local_storage().to_js_value();
        JsValue session_store = Storage::session_storage().to_js_value();
        m_global_env->define("localStorage", local_store);
        m_global_env->define("sessionStorage", session_store);
        win_obj.set_property("localStorage", local_store);
        win_obj.set_property("sessionStorage", session_store);

        // The clock, for a realm with no window of its own: a worker, or a script the
        // host runs on its own. A page reads the same interface off its window, and the
        // plain object the interpreter used to build here — `now` from a clock of its
        // own, no interface, not an EventTarget — is gone with Phase 1549.
        JsValue perf = dom::performance_object(dom_realm());
        m_global_env->define("performance", perf);
        win_obj.set_property("performance", perf);

        m_window_listeners = std::make_shared<WindowListeners>();
        auto window_listeners = m_window_listeners;
        JsValue win_add_el = JsValue::make_native_function([window_listeners](const std::vector<JsValue>& args) {
            if (args.size() < 2 || !args[1].is_function()) return JsValue::make_undefined();
            auto& listeners = (*window_listeners)[args[0].to_string()];
            // The same callback registered twice is one listener.
            for (const auto& existing : listeners) {
                if (existing.identity() == args[1].identity()) return JsValue::make_undefined();
            }
            listeners.push_back(args[1]);
            return JsValue::make_undefined();
        });
        JsValue win_remove_el = JsValue::make_native_function([window_listeners](const std::vector<JsValue>& args) {
            if (args.size() < 2) return JsValue::make_undefined();
            auto found = window_listeners->find(args[0].to_string());
            if (found == window_listeners->end()) return JsValue::make_undefined();
            auto& listeners = found->second;
            for (auto it = listeners.begin(); it != listeners.end(); ++it) {
                if (it->identity() == args[1].identity()) {
                    listeners.erase(it);
                    break;
                }
            }
            return JsValue::make_undefined();
        });
        JsValue win_dispatch = JsValue::make_native_function([window_listeners](const std::vector<JsValue>& args) {
            if (args.empty()) return JsValue::make_boolean(false);
            std::string type = args[0].is_object() ? args[0].get_property("type").to_string() : args[0].to_string();
            auto it = window_listeners->find(type);
            if (it != window_listeners->end()) {
                // A listener may add or remove listeners; iterate over a copy.
                const auto listeners = it->second;
                for (const auto& cb : listeners) {
                    js_call_guarded(cb, JsValue(), args);
                }
            }
            return JsValue::make_boolean(true);
        });
        win_obj.set_property("addEventListener", win_add_el);
        win_obj.set_property("removeEventListener", win_remove_el);
        win_obj.set_property("dispatchEvent", win_dispatch);

        if (!m_history) m_history = std::make_shared<History>();
        JsValue history_obj = JsValue::make_object();
        auto hist = m_history;
        history_obj.set_property("pushState", JsValue::make_native_function([hist](const std::vector<JsValue>& args) {
            JsValue state = args.size() > 0 ? args[0] : JsValue::make_undefined();
            std::string title = args.size() > 1 ? args[1].to_string() : "";
            std::string url = args.size() > 2 ? args[2].to_string() : "";
            hist->push_state(state, title, url);
            return JsValue::make_undefined();
        }));
        history_obj.set_property("replaceState", JsValue::make_native_function([hist](const std::vector<JsValue>& args) {
            JsValue state = args.size() > 0 ? args[0] : JsValue::make_undefined();
            std::string title = args.size() > 1 ? args[1].to_string() : "";
            std::string url = args.size() > 2 ? args[2].to_string() : "";
            hist->replace_state(state, title, url);
            return JsValue::make_undefined();
        }));
        history_obj.set_property("back", JsValue::make_native_function([hist](const std::vector<JsValue>&) {
            hist->back();
            return JsValue::make_undefined();
        }));
        history_obj.set_property("forward", JsValue::make_native_function([hist](const std::vector<JsValue>&) {
            hist->forward();
            return JsValue::make_undefined();
        }));
        history_obj.set_property("go", JsValue::make_native_function([hist](const std::vector<JsValue>& args) {
            int delta = args.empty() ? 0 : static_cast<int>(args[0].to_number());
            hist->go(delta);
            return JsValue::make_undefined();
        }));
        history_obj.set_property("__get_length__", JsValue::make_native_function([hist](const std::vector<JsValue>&) {
            return JsValue::make_number(hist->length());
        }));
        history_obj.set_property("__get_state__", JsValue::make_native_function([hist](const std::vector<JsValue>&) {
            return hist->state();
        }));
        history_obj.set_property("length", JsValue::make_number(hist->length()));
        history_obj.set_property("state", hist->state());

        m_history->set_popstate_dispatcher([window_listeners](const JsValue& state) {
            JsValue event = JsValue::make_object();
            event.set_property("type", JsValue::make_string("popstate"));
            event.set_property("state", state);
            auto it = window_listeners->find("popstate");
            if (it != window_listeners->end()) {
                for (const auto& cb : it->second) {
                    js_call_guarded(cb, JsValue(), {event});
                }
            }
        });

        m_global_env->define("history", history_obj);
        win_obj.set_property("history", history_obj);
    }

    // requestAnimationFrame(callback): there is no compositor to synchronise
    // with, so a frame is a 16 ms timer. The callback receives the time since
    // this page's clock began, like `performance.now()`.
    constexpr int kFrameIntervalMs = 16;
    const auto time_origin = EventLoop::default_loop().now();
    auto elapsed_ms = [time_origin]() {
        const auto elapsed = EventLoop::default_loop().now() - time_origin;
        return std::chrono::duration<double, std::milli>(elapsed).count();
    };
    // The realm's clock starts at the same moment this one does, and not at the
    // first event the page makes, which is where it started until Phase 1549:
    // the reading is what creates the part that holds the origin, so a page that
    // waited before it dispatched anything had a `timeStamp` origin later than its
    // `performance.now()` origin by however long it waited, and the two clocks were
    // two clocks (finding 1549, and the four subtests of
    // `Event-timestamp-high-resolution.html`, which put samples of one on either
    // side of the construction of the other). `time_origin` a few microseconds
    // above is the frame clock, still its own arithmetic for the moment: what it
    // owes the page is one timestamp per frame, which is findings 1030 and 1049.
    dom::time_now(dom_realm());
    auto timer_alive = m_alive;
    auto* timer_realm = m_realm.get();
    auto timer_doc = m_document;
    auto window_document_active = [timer_alive, timer_realm, timer_doc]() -> bool {
        if (!timer_alive->load(std::memory_order_relaxed)) return false;
        if (!timer_doc) return true;
        return dom::browsing_realm_of(*timer_doc) == timer_realm->dom_realm;
    };
    JsValue raf = js_make_native("requestAnimationFrame", 1, [elapsed_ms, window_document_active, time_origin, timer_doc](const std::vector<JsValue>& args) {
        const JsValue callback = js_arg(args, 0);
        if (!callback.is_function()) js_throw_type_error("requestAnimationFrame: the callback is not a function");
        if (!window_document_active()) return JsValue::make_number(0);
        // A frame is a timer of its own kind: a host that paints a page may
        // give the page a number of frames and stop, which it cannot do by
        // counting timeouts (findings 1030 and 1049). Every callback in one
        // frame is handed that frame's one time, as in a browser -- not the
        // moment it happens to run at, which a slow earlier callback in the
        // same frame would push later for the ones behind it. The document
        // is handed over with it: a frame runs across the documents of the
        // page, and the frame's callbacks interleave by document, as a
        // browser interleaves them (finding 1711).
        uint32_t id = EventLoop::default_loop().set_animation_frame([callback, elapsed_ms, window_document_active, time_origin]() {
            if (!window_document_active()) return;
            const auto frame_time = EventLoop::default_loop().animation_frame_time();
            const double elapsed = frame_time
                ? std::chrono::duration<double, std::milli>(*frame_time - time_origin).count()
                : elapsed_ms();
            // The stamp is the frame's time on the frame grid, not the frame's
            // start: rounded up to the next grid point of the frame interval,
            // as a browser's compositor hands every frame's callbacks a
            // vsync-aligned time, which can be later than a performance.now()
            // the page read on its way into the frame. Rounding up, never
            // down, keeps the one frame's single stamp (Phase 1476) and keeps
            // the stamp no earlier than the frame's own start. A callback
            // that never saw a frame keeps the raw elapsed time.
            const double stamp = (frame_time && elapsed > 0.0)
                ? std::ceil(elapsed / kFrameIntervalMs) * kFrameIntervalMs
                : elapsed;
            callback.call({JsValue::make_number(stamp)});
        }, kFrameIntervalMs, {js_roots({callback})}, timer_doc.get());
        return JsValue::make_number(id);
    });
    m_global_env->define("requestAnimationFrame", raf);
    win_obj.set_property("requestAnimationFrame", raf);
    JsValue caf = js_make_native("cancelAnimationFrame", 1, [](const std::vector<JsValue>& args) {
        if (!args.empty()) EventLoop::default_loop().clear_timer(timer_id_from(args[0]));
        return JsValue::make_undefined();
    });
    m_global_env->define("cancelAnimationFrame", caf);
    win_obj.set_property("cancelAnimationFrame", caf);

    // Nothing is defined for a page's `performance` here. It is the window's own
    // property — the `Performance` interface of hr-time, bound in
    // `DomWindowBindings.cpp` as an `EventTarget` with the realm's clock behind it —
    // and a bare name reaches it the way a bare name reaches `screen` and `navigator`.
    // A binding is defined above, for the realms that have no window (a worker's, a
    // host script's), because the clock belongs to the realm either way. What stood
    // here until Phase 1549 was a plain object with a `now` of its own for every realm,
    // and the var binding it took with it, which is why `performance.addEventListener` threw, why
    // `Object.prototype.toString.call(performance)` said `[object Object]`, and why a
    // constructed event's `timeStamp` could fall outside two samples of `now()`.

    m_global_env->define("window", win_obj);

    // queueMicrotask(callback)
    JsValue qm = js_make_native("queueMicrotask", 1, [](const std::vector<JsValue>& args) {
        const JsValue callback = js_arg(args, 0);
        if (!callback.is_function()) js_throw_type_error("queueMicrotask: the callback is not a function");
        EventLoop::default_loop().post_microtask([callback]() { callback.call({}); }, {js_roots({callback})});
        return JsValue::make_undefined();
    });
    m_global_env->define("queueMicrotask", qm);
    win_obj.set_property("queueMicrotask", qm);

    // setTimeout(callback, delay, ...args) and setInterval(callback, delay, ...args).
    // The callback and its arguments sit in a std::function while they wait,
    // where the collector cannot see them, so they are handed over as roots.
    auto make_timer = [window_document_active](const char* name, bool repeating) {
        return js_make_native(name, 2, [repeating, window_document_active](const std::vector<JsValue>& args) {
            const JsValue callback = js_arg(args, 0);
            // Browsers also accept a string of code here. That form is an
            // eval() in disguise and is not supported.
            if (!callback.is_function() || !window_document_active()) return JsValue::make_number(0);
            std::vector<JsValue> extra;
            if (args.size() > 2) extra.assign(args.begin() + 2, args.end());
            auto roots = std::make_shared<std::vector<JsValue>>(extra);
            roots->push_back(callback);
            auto id_slot = std::make_shared<uint32_t>(0);
            auto fire = [callback, extra, repeating, id_slot, window_document_active]() {
                if (!window_document_active()) {
                    if (repeating && *id_slot) EventLoop::default_loop().clear_timer(*id_slot);
                    return;
                }
                callback.call(extra);
            };
            const int delay = timer_delay_from(js_arg(args, 1));
            auto& loop = EventLoop::default_loop();
            const uint32_t id = repeating ? loop.set_interval(fire, delay, {roots})
                                          : loop.set_timeout(fire, delay, {roots});
            *id_slot = id;
            return JsValue::make_number(id);
        });
    };
    JsValue clear_timer = js_make_native("clearTimeout", 1, [](const std::vector<JsValue>& args) {
        if (!args.empty()) EventLoop::default_loop().clear_timer(timer_id_from(args[0]));
        return JsValue::make_undefined();
    });
    m_global_env->define("setTimeout", make_timer("setTimeout", false));
    m_global_env->define("setInterval", make_timer("setInterval", true));
    // One id space, as in browsers: either function clears either kind.
    m_global_env->define("clearTimeout", clear_timer);
    m_global_env->define("clearInterval", clear_timer);

    // Function values produced by the bytecode compiler have no native entry
    // point; this runs their body on the tree-walker.
    JsValue::set_function_caller([this, timer_alive](const JsValue& fn, const std::vector<JsValue>& args,
                                                     const JsValue* this_val, const JsValue* new_target) {
        if (!timer_alive->load(std::memory_order_relaxed)) return JsValue::make_undefined();
        if (m_vm.running() && fn.function_bytecode()) return m_vm.call_compiled(fn, args, this_val, new_target);
        return call_legacy_function(fn, args, this_val, new_target);
    });

    // Promise built-in
    m_global_env->define("Promise", Promise::create_constructor());

    // fetch, Headers, Response built-ins. The request context is read when
    // the script calls fetch/new Worker, not when the global is installed:
    // the document address and <base href> may have changed since parsing
    // began. The alive guard keeps a retained native closure from touching
    // a destroyed interpreter's realm.
    auto alive = m_alive;
    auto* realm = m_realm.get();
    auto document = m_document;
    auto request_context = [alive, realm, document]() -> ResourceRequestContext {
        ResourceRequestContext context;
        if (!alive->load()) return context;
        context.document_url = document ? document->url() : "about:blank";
        context.base_url = context.document_url;
        if (document) {
            Url base;
            if (dom::document_base_url(dom::realm_of(*realm), *document, base))
                context.base_url = base.href();
            // The document's own referrer policy: the response header, else
            // the meta of the parse. A request with no referrerPolicy of its
            // own uses it (Phase 896).
            context.document_referrer_policy = document->effective_referrer_policy();
            if (!document->csp().empty()) {
                context.csp = std::make_shared<ContentSecurityPolicy>(document->csp());
            }
            // Whether this document is still one the window's tree holds is
            // asked again by `fetch()` before its answer is handed over: a
            // frame can leave the tree while a request is in flight, and the
            // browser refuses that request's answer (Phase 1759).
            context.document_still_active = [alive, realm, document]() -> bool {
                if (!alive->load(std::memory_order_relaxed)) return false;
                if (!realm) return false;
                if (!dom::realm_of(*realm).alive) return false;
                return !dom::document_is_detached_frame(*document);
            };
        }
        return context;
    };
    // ArrayBuffer and the typed arrays (Wave 2 #8): the bytes a fetch() body,
    // a binary WebSocket frame and an ImageData are made of.
    install_typed_array_builtins(*m_global_env);
    install_webassembly_builtins(*m_global_env, m_alive);
    // TextDecoder and TextEncoder need the typed arrays: `encode()` answers a
    // Uint8Array and `decode()` takes an ArrayBufferView.
    install_text_codec_builtins(*m_global_env);
    // `Intl` needs nothing above it: it reads a Number and answers a string
    // (Phase 1311, a bounded NumberFormat).
    install_intl_builtins(*m_global_env);

    m_global_env->define("Headers", HeadersObject::create_constructor());
    m_global_env->define("Response", ResponseObject::create_constructor(request_context));
    m_global_env->define("Request", RequestObject::create_constructor(request_context));
    m_global_env->define("fetch", JsValue::make_native_function(
        [request_context](const std::vector<JsValue>& args) {
            return FetchAPI::fetch(args, request_context());
        }));
    // The Cache Storage API (Phase 1491): caches, CacheStorage and Cache
    // for this document's origin; a worker's are installed over these with
    // the worker's own origin (Worker.cpp).
    {
        auto cache_globals = make_cache_storage_globals(
            cache_origin_key(request_context().document_url), request_context);
        m_global_env->define("CacheStorage", cache_globals.storage_ctor);
        m_global_env->define("Cache", cache_globals.cache_ctor);
        m_global_env->define("caches", cache_globals.caches);
        win_obj.set_property("CacheStorage", cache_globals.storage_ctor);
        win_obj.set_property("Cache", cache_globals.cache_ctor);
        win_obj.set_property("caches", cache_globals.caches);
    }
    // IndexedDB, step 1 (docs/tasks/1368-indexeddb-does-not-exist.md): the
    // factory and the interfaces its objects are made with, in memory, for
    // this document's origin.
    {
        auto idb_globals = make_indexed_db_globals(cache_origin_key(request_context().document_url));
        for (const auto& [name, value] : std::initializer_list<std::pair<const char*, JsValue>>{
                 {"indexedDB", idb_globals.factory},
                 {"IDBFactory", idb_globals.factory_ctor},
                 {"IDBDatabase", idb_globals.database_ctor},
                 {"IDBTransaction", idb_globals.transaction_ctor},
                 {"IDBObjectStore", idb_globals.store_ctor},
                 {"IDBRequest", idb_globals.request_ctor},
                 {"IDBOpenDBRequest", idb_globals.open_request_ctor},
                 {"IDBVersionChangeEvent", idb_globals.version_change_event_ctor},
                 {"IDBKeyRange", idb_globals.key_range_ctor}}) {
            m_global_env->define(name, value);
            win_obj.set_property(name, value);
        }
    }
    // ServiceWorkerRegistration and ServiceWorker (Phase 1516): illegal
    // constructors whose prototypes the container's objects are made with.
    {
        auto sw_globals = install_service_worker_builtins();
        m_global_env->define("ServiceWorkerRegistration", sw_globals.registration_ctor);
        m_global_env->define("ServiceWorker", sw_globals.worker_ctor);
        win_obj.set_property("ServiceWorkerRegistration", sw_globals.registration_ctor);
        win_obj.set_property("ServiceWorker", sw_globals.worker_ctor);
    }
    // WebRTC (docs/tasks/1368-webrtc-does-not-exist.md): Window exposes all
    // six interfaces; worker realms expose only RTCDataChannel, matching
    // WebRTC 1.0's [Exposed] attributes and Chromium 158.
    {
        auto webrtc_globals = make_webrtc_globals();
        if (m_document) {
            for (const auto& [name, value] : std::initializer_list<std::pair<const char*, JsValue>>{
                     {"RTCPeerConnection", webrtc_globals.peer_connection_ctor},
                     {"RTCSessionDescription", webrtc_globals.session_description_ctor},
                     {"RTCIceCandidate", webrtc_globals.ice_candidate_ctor},
                     {"RTCDataChannel", webrtc_globals.data_channel_ctor},
                     {"RTCError", webrtc_globals.rtc_error_ctor},
                     {"RTCErrorEvent", webrtc_globals.rtc_error_event_ctor}}) {
                m_global_env->define(name, value);
                win_obj.set_property(name, value);
            }
        } else {
            m_global_env->define("RTCDataChannel", webrtc_globals.data_channel_ctor);
            win_obj.set_property("RTCDataChannel", webrtc_globals.data_channel_ctor);
        }
    }

    // URL, URLSearchParams, Blob, and File. A window finds every interface by
    // its name (see dom::attach_window); a worker, or a script run on its own,
    // also needs Blob and File because WebSocket's default binaryType is "blob".
    if (!m_document) {
        dom::Realm& dom_realm = dom::realm_of(*m_realm);
        // Worker DOM interfaces have no Window, but they still need their realm's
        // global constructors (ImageData asks for Uint8ClampedArray through this
        // scope when an OffscreenCanvas returns pixels).
        dom_realm.global_scope = m_global_env;
        m_global_env->define("URLSearchParams", dom_realm.ctor("URLSearchParams"));
        m_global_env->define("URL", dom_realm.ctor("URL"));
        m_global_env->define("Blob", dom_realm.ctor("Blob"));
        m_global_env->define("File", dom_realm.ctor("File"));
        // HTML exposes both in Window and worker realms. The 2D context returned
        // by OffscreenCanvas already has the context's complete Path2D dispatch;
        // without these constructors a worker simply had no objects to pass it.
        m_global_env->define("OffscreenCanvas", dom_realm.ctor("OffscreenCanvas"));
        m_global_env->define("OffscreenCanvasRenderingContext2D", dom_realm.ctor("OffscreenCanvasRenderingContext2D"));
        m_global_env->define("Path2D", dom_realm.ctor("Path2D"));
        m_global_env->define("ImageData", dom_realm.ctor("ImageData"));
        m_global_env->define("CanvasGradient", dom_realm.ctor("CanvasGradient"));
        m_global_env->define("CanvasPattern", dom_realm.ctor("CanvasPattern"));
        m_global_env->define("TextMetrics", dom_realm.ctor("TextMetrics"));
        // The event family of a DedicatedWorkerGlobalScope: the base pair every
        // event-target interface inherits (`WebSocket.prototype` reaches
        // EventTarget.prototype here since Phase 756, but the realm had no
        // binding for a script to name), and the event classes a worker's
        // scope exposes. UIEvent and its subclasses carry a `view` window and
        // stay page-only. Row 87's remainder.
        m_global_env->define("Event", dom_realm.ctor("Event"));
        m_global_env->define("EventTarget", dom_realm.ctor("EventTarget"));
        m_global_env->define("CustomEvent", dom_realm.ctor("CustomEvent"));
        m_global_env->define("MessageEvent", dom_realm.ctor("MessageEvent"));
        m_global_env->define("ErrorEvent", dom_realm.ctor("ErrorEvent"));
        m_global_env->define("CloseEvent", dom_realm.ctor("CloseEvent"));
        m_global_env->define("PromiseRejectionEvent", dom_realm.ctor("PromiseRejectionEvent"));
        dom::install_stream_globals(*m_global_env, dom_realm);
    }

    // Worker built-in
    m_global_env->define("Worker", WorkerObject::create_constructor(request_context));

    // WebSocket built-in (inherits document URL, <base>, opaque-origin state,
    // and interpreter lifetime guard so torn-down realms never fire handlers).
    auto ws_context = [alive, realm, document]() -> WebSocketContext {
        WebSocketContext ctx;
        if (!alive->load()) return ctx;
        if (!document) {
            ctx.document_url = "about:blank";
            ctx.base_url = "about:blank";
            ctx.opaque_origin = true;
            return ctx;
        }
        ctx.opaque_origin = document->has_opaque_origin();
        ctx.document_url = document->url();
        if ((ctx.document_url == "about:srcdoc" || ctx.document_url == "about:blank") &&
            !document->inherited_origin_url().empty() && !document->has_opaque_origin()) {
            ctx.document_url = document->inherited_origin_url();
        }
        ctx.base_url = ctx.document_url;
        Url base;
        if (dom::document_base_url(dom::realm_of(*realm), *document, base)) {
            ctx.base_url = base.href();
        }
        return ctx;
    };
    auto ws_sink = std::make_shared<WebSocketEventSink>();
    ws_sink->loop = &EventLoop::default_loop();
    ws_sink->alive = true;
    ws_sink->owner_alive = alive;
    m_global_env->define("WebSocket", WebSocketObject::create_constructor(ws_context, ws_sink));

    // AbortController and AbortSignal
    JsValue abort_ctrl_ctor = JsValue::make_native_function([](const std::vector<JsValue>&) {
        auto ctrl = std::make_shared<AbortController>();
        return ctrl->to_js_value();
    });
    if (!m_document) m_global_env->define("AbortController", abort_ctrl_ctor);

    JsValue abort_sig_ctor = JsValue::make_native_function([](const std::vector<JsValue>&) {
        return JsValue::make_undefined();
    });
    abort_sig_ctor.set_property("abort", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        JsValue reason = args.empty() ? JsValue::make_string("AbortError") : args[0];
        auto sig = AbortSignal::abort(reason);
        return sig->to_js_value();
    }));
    abort_sig_ctor.set_property("timeout", JsValue::make_native_function([](const std::vector<JsValue>& args) {
        uint32_t ms = args.empty() ? 0 : static_cast<uint32_t>(args[0].to_number());
        auto sig = AbortSignal::timeout(ms);
        return sig->to_js_value();
    }));
    // With a page these are DOM interfaces, whose signals are real event
    // targets (see DomEventBindings.cpp).
    if (!m_document) m_global_env->define("AbortSignal", abort_sig_ctor);

    // IntersectionObserver and ResizeObserver: the constructors with their
    // per-realm interface prototype objects (Phase 1379) live beside the
    // classes they make.
    m_global_env->define("IntersectionObserver", make_intersection_observer_constructor());
    m_global_env->define("ResizeObserver", make_resize_observer_constructor());

    init_language_builtins();

    if (m_document) {
        // The global object becomes the page's Window, and `document` its
        // document's script object — an own accessor of the window, which
        // `attach_window` moves off the Window prototype with the rest of
        // the interface's members (Web IDL §3.6.3). Nothing is defined into
        // the record for it: a binding here and an own property there is
        // exactly the pair a delete takes apart.
        dom::Realm& realm = dom::realm_of(*m_realm);
        m_document->set_ready_state("loading");
        dom::attach_window(realm, m_global_object, m_document, m_global_env);
        // The document's script object used to be rooted by its `document`
        // binding here, and a binding is exactly what the move above takes
        // away. Hold the wrapper instead: with no handle left anywhere, the
        // collector sees a balanced, unreferenced cell — its DOM walk is what
        // keeps every element wrapper (and with one, each listener table)
        // answerable after a collection — and frees it, leaving `document`
        // to answer through a stateless fresh wrapper.
        m_document_object = dom::wrap(realm, m_document);
        std::shared_ptr<std::atomic<bool>> alive = m_alive;
        dom::set_script_runner(realm, [this, alive](const std::string& source) {
            if (alive->load()) eval_ast(source);
        });
        dom::reset_module_graph(realm, this);
    }

    // Everything declared up to here came from the engine: the library, the
    // host globals, and `undefined`/`NaN`/`Infinity`. §9.1.1.4 makes those
    // non-enumerable, non-configurable properties of the global object, and
    // a `var` or function declaration a script makes afterwards is neither.
    // Marking them once, here, is what lets the global object answer both
    // key lists. A page's `document` is not among them: it is an own
    // accessor of the window, which the attached interface moved there.
    m_global_env->mark_all_builtin();
    install_global_object_hooks();
}

void JsInterpreter::install_global_object_hooks() {
    // The global object does not own the global scope: `lookup_fallback` and
    // `assign_hook` find and write one name at a time. These two answer the
    // questions those cannot -- which names it owns, and what deleting one
    // does -- and without them `Object.getOwnPropertyNames(globalThis)`
    // reported the five names that happened to be table entries, and
    // `delete globalThis.Error` erased nothing while answering `true`.
    std::weak_ptr<JsEnvironment> global_scope = m_global_env;
    m_global_object.object_val->own_keys_hook =
        std::make_shared<std::function<bool(bool, std::vector<std::string>&)>>(
            [global_scope](bool enumerable_only, std::vector<std::string>& out) {
                auto scope = global_scope.lock();
                if (!scope) return false;
                out = scope->own_names(/*properties_only=*/true, enumerable_only);
                return true;
            });
    m_global_object.object_val->own_property_hook =
        std::make_shared<std::function<bool(const std::string&, bool, bool&)>>(
            [global_scope](const std::string& name, bool remove, bool& result) {
                auto scope = global_scope.lock();
                if (!scope) return false;
                // Only the names the keys hook reports: a lexical binding is
                // not an own property of the global object at all, so the
                // ordinary path must answer for it.
                auto* binding = scope->find_own(name);
                if (!binding || binding->is_lexical) return false;
                if (!remove) { result = true; return true; }
                // §9.1.1.4: `undefined`, `NaN` and `Infinity`, and a `var` or
                // function a script declared at the top level, are not
                // configurable; the library globals §17-§26 define are, and a
                // name a sloppy direct `eval` made is too.
                //
                // This used to refuse every name the engine had declared,
                // which is not what §9.1.1.4 says and not what it did either:
                // the object reported `{configurable: true}` for all of them,
                // so `delete globalThis.Object` answered `false` for a
                // property the engine itself said could go. Node removes it
                // and the bare name is a ReferenceError afterwards, so the
                // binding goes with the property (Phase 425).
                const bool configurable = scope->is_configurable_binding(*binding);
                if (configurable) scope->remove_own(name);
                result = configurable;
                return true;
            });
}

void JsInterpreter::init_language_builtins() {
    // The language's own library (Object, Array, String, Math, JSON, ...) is
    // shared by every interpreter in the process.
    for (const auto& [name, value] : m_realm->globals) {
        m_global_env->define(name, value);
    }
    // The three value properties of the global object are neither writable nor
    // configurable (§18.1.1-§18.1.3) — of the engine's globals they are the
    // only ones that are not configurable.
    m_global_env->define_readonly("undefined", JsValue::make_undefined());
    m_global_env->define_readonly("NaN", JsValue::make_number(std::numeric_limits<double>::quiet_NaN()));
    m_global_env->define_readonly("Infinity", JsValue::make_number(std::numeric_limits<double>::infinity()));
    m_global_env->mark_permanent("undefined");
    m_global_env->mark_permanent("NaN");
    m_global_env->mark_permanent("Infinity");

    // eval(source): a direct call runs in the caller's scope, an indirect one
    // in the global scope (ECMA-262 §19.2.1; see eval_source). The function is
    // kept as well as installed: a script that replaces the global `eval` has
    // not replaced which function the direct call syntax belongs to.
    JsValue eval_function = js_make_native("eval", 1, [this](const std::vector<JsValue>& args) {
        if (args.empty() || args[0].type != JsType::String) return js_arg(args, 0);
        try {
            return eval_source(args[0].string_val.str());
        } catch (const JsSyntaxError& error) {
            js_throw_error(JsErrorKind::SyntaxError, error.what());
        }
    });
    // §19.2.1.1: eval is callable and has no [[Construct]] — `new eval()` is a
    // TypeError, as Node v22.22.3 and jsdom both answer (Phase 599's mark).
    eval_function.mark_not_constructor();
    m_eval_function = eval_function;
    m_global_env->define("eval", eval_function);

    // new Function("a", "b", "return a + b")
    JsValue function_ctor = js_make_native("Function", 1, [this](const std::vector<JsValue>& args) {
        std::string params;
        std::string body;
        for (size_t i = 0; i < args.size(); ++i) {
            if (i + 1 == args.size()) {
                body = js_to_string(args[i]);
            } else {
                if (!params.empty()) params += ",";
                params += js_to_string(args[i]);
            }
        }
        JsValue this_val;
        JsValue callee;
        const JsValue* new_target = nullptr;
        bool is_construct = false;
        JsValue::take_call_context(this_val, is_construct, &callee, &new_target);
        // The function this constructor makes belongs to the constructor's
        // own realm (§10.3.3: GetFunctionRealm of Function), whichever realm
        // called it: `new other.Function()` makes an other-realm function,
        // and a default prototype later asked of that function finds it.
        JsIntrinsics* own_realm = callee.function_realm();
        struct RestoreRealm {
            JsIntrinsics* prev;
            ~RestoreRealm() { if (prev) JsIntrinsics::set_current(prev); }
        } restore_realm{own_realm ? &JsIntrinsics::get() : nullptr};
        if (own_realm) JsIntrinsics::set_current(own_realm);
        try {
            JsValue fn = run("(function anonymous(" + params + "\n) {\n" + body + "\n})");
            if (new_target && new_target->is_function() && new_target->identity() != callee.identity()) {
                JsValue target_proto = new_target->get_property("prototype");
                if (JsObject* cell = fn.property_cell(/*create=*/true)) {
                    if (target_proto.is_object_like()) {
                        cell->prototype = target_proto.as_prototype();
                    } else {
                        // §10.1.14 step 4: not an object, so the intrinsic
                        // comes from newTarget's realm — the function's own
                        // kind of prototype, of that realm.
                        cell->prototype = kind_prototype_of(fn, *JsValue::default_proto_realm());
                    }
                }
            }
            return fn;
        } catch (const JsSyntaxError& error) {
            js_throw_error(JsErrorKind::SyntaxError, error.what());
        }
    });
    function_ctor.define_property("prototype", js_object_value(m_realm->function_proto), 0);
    js_define_hidden(m_realm->function_proto, "constructor", function_ctor);

    // §27.1.3: %AsyncIteratorPrototype% inherits %Object.prototype% and defines
    // `[Symbol.asyncIterator]() { return this; }`.
    {
        JsValue self_async_iter = js_make_method("[Symbol.asyncIterator]", 0, [](const std::vector<JsValue>&) {
            return JsValue::current_this();
        });
        js_define_hidden(m_realm->async_iterator_proto, kAsyncIteratorKey, std::move(self_async_iter));
    }

    auto make_dynamic_ctor = [&](const char* ctor_name, const char* fn_header, const char* syntax_msg) {
        return js_make_native(ctor_name, 1, [this, fn_header, syntax_msg](const std::vector<JsValue>& args) {
            std::string params;
            std::string body;
            for (size_t i = 0; i < args.size(); ++i) {
                if (i + 1 == args.size()) {
                    body = js_to_string(args[i]);
                } else {
                    if (!params.empty()) params += ",";
                    params += js_to_string(args[i]);
                }
            }
            JsValue this_val;
            JsValue callee;
            const JsValue* new_target = nullptr;
            bool is_construct = false;
            JsValue::take_call_context(this_val, is_construct, &callee, &new_target);
            // As Function's own constructor above: the function this dynamic
            // constructor makes belongs to its realm (§10.3.3), not the
            // caller's.
            JsIntrinsics* own_realm = callee.function_realm();
            struct RestoreRealm {
                JsIntrinsics* prev;
                ~RestoreRealm() { if (prev) JsIntrinsics::set_current(prev); }
            } restore_realm{own_realm ? &JsIntrinsics::get() : nullptr};
            if (own_realm) JsIntrinsics::set_current(own_realm);

            auto parse_single_fn = [&](const std::string& src) {
                auto text = std::make_shared<const std::string>(src);
                JsLexer lexer(*text);
                auto tokens = lexer.tokenize_all();
                JsParser parser(std::move(tokens), text);
                auto program = parser.parse_program();
                if (program->statements.size() != 1 || program->statements[0]->kind != NodeKind::ExprStmt) {
                    js_throw_error(JsErrorKind::SyntaxError, syntax_msg);
                }
                const auto* es = static_cast<const ExprStmt*>(program->statements[0].get());
                if (!es->expression || es->expression->kind != NodeKind::Function) {
                    js_throw_error(JsErrorKind::SyntaxError, syntax_msg);
                }
            };

            try {
                const std::string hdr = std::string("(") + fn_header;
                if (args.size() > 1) parse_single_fn(hdr + "(" + params + "\n) {})");
                parse_single_fn(hdr + "() {\n" + body + "\n})");
                const std::string full = hdr + "(" + params + "\n) {\n" + body + "\n})";
                parse_single_fn(full);
                JsValue fn = run(full);
                if (new_target && new_target->is_function() && new_target->identity() != callee.identity()) {
                    JsValue target_proto = new_target->get_property("prototype");
                    if (JsObject* cell = fn.property_cell(/*create=*/true)) {
                        if (target_proto.is_object_like()) {
                            cell->prototype = target_proto.as_prototype();
                        } else {
                            // §10.1.14 step 4: the intrinsic of newTarget's
                            // realm, of the kind this constructor makes.
                            cell->prototype = kind_prototype_of(fn, *JsValue::default_proto_realm());
                        }
                    }
                }
                return fn;
            } catch (const JsSyntaxError& error) {
                js_throw_error(JsErrorKind::SyntaxError, error.what());
            }
        });
    };

    // The three non-ordinary function kinds' prototypes carry their
    // `@@toStringTag` and a `constructor` back-link to their own constructor
    // function (§27.3.3, §27.4.3, §27.7.3).
    {
        JsValue proto = JsValue::make_object(m_realm->generator_function_proto);
        // §27.3.3.2: %GeneratorPrototype% inherits from %IteratorPrototype%,
        // carries `constructor`, `next`, `return`, `throw`, and @@toStringTag.
        JsObject* gen = Heap::default_heap().allocate_object();
        gen->prototype = m_realm->iterator_proto;
        m_generator_proto = JsValue::make_object(gen);
        m_generator_proto.define_property("constructor", proto, PropertyMap::Configurable);
        js_define_method(m_generator_proto, "next", 1, &JsInterpreter::generator_next);
        js_define_method(m_generator_proto, "return", 1, &JsInterpreter::generator_return);
        js_define_method(m_generator_proto, "throw", 1, &JsInterpreter::generator_throw);
        m_generator_proto.define_property("@@\x01toStringTag", JsValue::make_string("Generator"),
                                          PropertyMap::Configurable);

        JsValue gen_ctor = make_dynamic_ctor("GeneratorFunction", "function* anonymous",
                                             "Invalid dynamic GeneratorFunction syntax");
        if (JsObject* ctor_cell = gen_ctor.function_cell()) {
            ctor_cell->prototype = function_ctor.as_prototype();
        }
        gen_ctor.define_property("prototype", proto, 0);
        proto.define_property("prototype", m_generator_proto, PropertyMap::Configurable);
        proto.define_property("constructor", gen_ctor, PropertyMap::Configurable);
        proto.define_property("@@\x01toStringTag", JsValue::make_string("GeneratorFunction"), PropertyMap::Configurable);
    }

    {
        JsValue proto = JsValue::make_object(m_realm->async_generator_function_proto);
        // §27.6.1: %AsyncGeneratorPrototype% inherits from %AsyncIteratorPrototype%,
        // carries `constructor`, `next`, `return`, `throw`, and @@toStringTag.
        JsObject* async_gen = Heap::default_heap().allocate_object();
        async_gen->prototype = m_realm->async_iterator_proto;
        m_async_generator_proto = JsValue::make_object(async_gen);
        m_async_generator_proto.define_property("constructor", proto, PropertyMap::Configurable);
        std::shared_ptr<std::atomic<bool>> alive = m_alive;
        js_define_method(m_async_generator_proto, "next", 1,
                         [this, alive](const std::vector<JsValue>& args) {
                             return alive->load() ? async_generator_next(args) : JsValue::make_undefined();
                         });
        js_define_method(m_async_generator_proto, "return", 1,
                         [this, alive](const std::vector<JsValue>& args) {
                             return alive->load() ? async_generator_return(args) : JsValue::make_undefined();
                         });
        js_define_method(m_async_generator_proto, "throw", 1,
                         [this, alive](const std::vector<JsValue>& args) {
                             return alive->load() ? async_generator_throw(args) : JsValue::make_undefined();
                         });
        m_async_generator_proto.define_property("@@\x01toStringTag", JsValue::make_string("AsyncGenerator"),
                                                PropertyMap::Configurable);

        JsValue async_gen_ctor = make_dynamic_ctor("AsyncGeneratorFunction", "async function* anonymous",
                                                   "Invalid dynamic AsyncGeneratorFunction syntax");
        if (JsObject* ctor_cell = async_gen_ctor.function_cell()) {
            ctor_cell->prototype = function_ctor.as_prototype();
        }
        async_gen_ctor.define_property("prototype", proto, 0);
        proto.define_property("prototype", m_async_generator_proto, PropertyMap::Configurable);
        proto.define_property("constructor", async_gen_ctor, PropertyMap::Configurable);
        proto.define_property("@@\x01toStringTag", JsValue::make_string("AsyncGeneratorFunction"),
                              PropertyMap::Configurable);
    }

    {
        JsValue proto = JsValue::make_object(m_realm->async_function_proto);
        proto.define_property("@@\x01toStringTag", JsValue::make_string("AsyncFunction"), PropertyMap::Configurable);
        JsValue ctor = make_dynamic_ctor("AsyncFunction", "async function anonymous",
                                         "Invalid dynamic AsyncFunction syntax");
        if (JsObject* ctor_cell = ctor.function_cell()) {
            ctor_cell->prototype = function_ctor.as_prototype();
        }
        ctor.define_property("prototype", proto, 0);
        proto.define_property("constructor", ctor, PropertyMap::Configurable);
    }

    // The poison pill: `caller` and `arguments` are a pair of throwing
    // accessors on %Function.prototype% (§10.2.4/§10.2.6). Every function
    // inherits them, which is why `'caller' in f` is true for an arrow and
    // `f.caller` throws; a sloppy ordinary function shadows them with its own
    // `null` data properties (§10.2.5), which `make_function` installs.
    //
    // They must be *inherited*, never own: `forbidden-ext` asserts
    // `hasOwnProperty("caller") === false` on a strict function. So the
    // attributes are `Configurable` only — a configurable, non-enumerable
    // accessor that a script may delete or redefine, as the standard has it.
    {
        JsValue thrower = js_make_native("", 0, [](const std::vector<JsValue>&) -> JsValue {
            js_throw_type_error("'caller', 'callee', and 'arguments' properties may not be accessed on strict "
                                "mode functions or the arguments objects for calls to them");
        });
        js_mark_as_method(thrower);
        // %ThrowTypeError% integrity (§9.2.9.1, §17 and the frozen-function
        // shape test262 pins): `name` and `length` are non-configurable
        // (`js_make_native` leaves them Configurable), and the function is
        // non-extensible, so `Object.isFrozen(thrower)` holds. It is read
        // back off this prototype by unmapped arguments objects, which is
        // why the one function has to carry the final attributes here.
        if (JsObject* thrower_cell = thrower.function_cell()) {
            thrower_cell->properties.entry("length").flags = 0;
            thrower_cell->properties.entry("name").flags = 0;
            thrower_cell->extensible = false;
        }
        JsValue function_proto = JsValue::make_object(m_realm->function_proto);
        for (const char* key : {"caller", "arguments"}) {
            function_proto.define_accessor(key, thrower, thrower, PropertyMap::Configurable);
        }
    }
    m_global_env->define("Function", function_ctor);

    // The global object. `window`, `self` and `globalThis` are the same object,
    // and global variables are visible as its properties in both directions.
    auto* existing_window = m_global_env->find_own("window");
    if (existing_window && existing_window->value.object_val) {
        m_global_object = existing_window->value;
    } else if (m_global_object.is_object() && m_global_object.object_val) {
        m_global_env->define("window", m_global_object);
    } else {
        m_global_object = JsValue::make_object();
        m_global_env->define("window", m_global_object);
    }
    // `globalThis` is an own data property of the global object itself —
    // §19.1.5 gives it {writable, non-enumerable, configurable}, and the
    // descriptor suite reads it with Object.getOwnPropertyDescriptor, which
    // a record binding cannot answer for. The attached Window's own accessor
    // (a binding behind an own property is the pair a delete takes apart)
    // is replaced by this define.
    m_global_object.define_property("globalThis", m_global_object,
                                    PropertyMap::Writable | PropertyMap::Configurable);
    m_global_env->remove_own("globalThis");
    m_global_env->define("self", m_global_object);
    // The legacy `env.get` reads a script's top-level `var` off the global
    // object, whose properties are where `hoist_var` puts it — through the
    // object itself and not through a `globalThis` binding, which the
    // attached Window's own accessors replace (a binding behind an own
    // property is what a delete takes apart).
    m_global_env->set_global_object(m_global_object);
    // `globalThis` is *not* one of the permanent ones: §18.1.5 gives it
    // `{writable: true, enumerable: false, configurable: true}`, and Node
    // answers `true` to `delete globalThis.globalThis`. (`window` and `self`
    // are configurable too.) It was marked permanent in the first draft of
    // this phase, on the assumption that an engine-defined global would
    // follow `undefined`; the Node probe said otherwise and the mark came
    // back out.

    // The global object does not own the global scope: it looks it up each
    // time, and finds nothing once the interpreter and its scope are gone.
    // What `let`, `const` and `class` declare is not a property of it.
    std::weak_ptr<JsEnvironment> global_scope = m_global_env;
    m_global_object.object_val->lookup_fallback =
        std::make_shared<std::function<bool(const std::string&, JsValue&)>>(
            [this, alive = m_alive, global_scope](const std::string& name, JsValue& out) {
                auto scope = global_scope.lock();
                if (!scope || !alive->load()) return false;
                auto* binding = scope->find_own(name);
                if (binding && binding->is_lexical) return false;
                if (m_vm.running() && m_vm.is_lexical_global(name)) return false;
                if (!binding) return false;
                out = binding->value;
                return true;
            });
    m_global_object.object_val->assign_hook =
        std::make_shared<std::function<bool(const std::string&, const JsValue&)>>(
            [this, alive = m_alive, global_scope](const std::string& name, const JsValue& value) {
                auto scope = global_scope.lock();
                if (!scope || !alive->load()) return false;
                auto* binding = scope->find_own(name);
                if (binding && binding->is_lexical) return false;
                if (binding && (binding->is_const || binding->is_readonly)) return false;
                if (m_vm.running() && m_vm.is_lexical_global(name)) return false;
                if (!binding) return false;
                binding->value = value;
                return true;
            });

    // At the top level of a script `this` is the global object.
    m_global_env->define("this", m_global_object);

    // Mirror the permanent non-writable, non-configurable value properties
    // (§18.1.1-§18.1.3) onto `m_global_object` now that it is guaranteed
    // initialized, so both DOM and headless modes refuse strict/Reflect writes
    // when `assign_hook` declines `is_readonly`.
    if (m_global_object.is_object_like()) {
        m_global_object.define_property("undefined", JsValue::make_undefined(), 0);
        m_global_object.define_property("NaN", JsValue::make_number(std::numeric_limits<double>::quiet_NaN()), 0);
        m_global_object.define_property("Infinity", JsValue::make_number(std::numeric_limits<double>::infinity()), 0);
    }
}

} // namespace litebird
