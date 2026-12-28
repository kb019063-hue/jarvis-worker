#include "litebird/shell/BrowserShell.hpp"
#include "litebird/render/PaintCommand.hpp"
#include "litebird/common/StackLimit.hpp"
#include "litebird/css/CssParser.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/dom/FormState.hpp"
#include "litebird/dom/Event.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/html/HtmlParser.hpp"
#include "litebird/js/DomBindings.hpp"
#include "litebird/js/DomEditing.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/render/BitmapRenderer.hpp"
#include "litebird/render/AnimatedImage.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include "litebird/xml/XmlDom.hpp"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <thread>

#include <termios.h>
#include <unistd.h>
#include <sys/select.h>

namespace litebird {

namespace {

// Untrusted shell labels are bytes, not terminal instructions. Match the
// terminal renderer's conservative one-byte-per-cell ASCII policy, without
// changing the underlying URL, DOM or status message.
std::string terminal_label(const std::string& text) {
    std::string safe;
    safe.reserve(text.size());
    for (unsigned char c : text)
        safe.push_back(c >= 0x20 && c <= 0x7e ? static_cast<char>(c) : '?');
    return safe;
}

struct RawTerminalMode {
    struct termios orig_termios;
    bool enabled{false};

    RawTerminalMode() {
        if (!isatty(STDIN_FILENO)) return;
        if (tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
            struct termios raw = orig_termios;
            raw.c_lflag &= ~(ECHO | ICANON);
            raw.c_cc[VMIN] = 0;
            raw.c_cc[VTIME] = 1; // 100ms
            if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
                enabled = true;
            }
        }
    }

    ~RawTerminalMode() {
        if (enabled) {
            tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
            std::cout << "\033[?25h" << std::flush; // Ensure cursor is visible
        }
    }
};

} // namespace

BrowserShell::BrowserShell(float viewport_w, float viewport_h, int term_cols, int term_rows)
    : m_viewport_w(viewport_w), m_viewport_h(viewport_h),
      m_term_cols(term_cols), m_term_rows(term_rows) {}

bool BrowserShell::can_go_back() const {
    return m_history_index > 0 && !m_history.empty();
}

bool BrowserShell::can_go_forward() const {
    return !m_history.empty() && m_history_index + 1 < m_history.size();
}

// Shows the page whose markup is `html`, loaded from m_current_url: the
// tree, its scripts run as the parser reaches them (see
// JsInterpreter::load_page), and the style sheets of the page as the scripts
// left it. The page's address is set first: it is what its scripts see as
// location.href and what its relative links are relative to.
void BrowserShell::show_page(const std::string& html, const std::string& content_type) {
    // The old page goes first, so that there is never a moment with two.
    m_js_engine.reset();
    m_document = std::make_shared<Document>();
    m_document->set_url(ResourceLoader::address_of(m_current_url));
    m_document->set_viewport_size(m_viewport_w, m_viewport_h);
    // The referrer the navigation to this page carried, if any (Phase 919).
    m_document->set_referrer_url(m_pending_referrer);
    m_pending_referrer.clear();

    MimeType mime;
    const bool parsed_mime = MimeType::parse(content_type, mime);
    const bool is_svg = parsed_mime && mime.type == "image" && mime.subtype == "svg+xml";
    const bool is_xml = is_svg ||
                        (parsed_mime && ((mime.type == "application" && (mime.subtype == "xml" || mime.subtype == "xhtml+xml")) ||
                                         (mime.type == "text" && mime.subtype == "xml")));

    std::string transport_charset;
    if (parsed_mime) {
        if (const std::string* cs = mime.parameter("charset")) {
            transport_charset = *cs;
        }
    }

    if (is_xml) {
        m_document->set_content_type(mime.essence());
        std::string xml_text;
        std::string xml_enc;
        xml::XmlError xml_err;
        if (xml::decode_xml(html, xml_text, xml_enc, xml_err, transport_charset)) {
            m_document->set_character_set(xml_enc);
            if (!xml::parse_xml_document(m_document, xml_text, xml_err)) {
                m_document = std::make_shared<Document>();
                m_document->set_url(ResourceLoader::address_of(m_current_url));
                m_document->set_viewport_size(m_viewport_w, m_viewport_h);
            }
        }
        m_js_engine = std::make_unique<JsInterpreter>(m_document);
    } else if (parsed_mime && mime.type == "image") {
        // Standalone raster image URL: wrap in a clean viewer document.
        const std::string safe_url = m_document->url();
        const std::string img_html =
            "<!DOCTYPE html><html><head><title>Image</title>"
            "<style>body{margin:0;background:#0f172a;padding:24px;}img{display:block;}</style>"
            "</head><body><img src=\"" + safe_url + "\"></body></html>";
        m_js_engine = std::make_unique<JsInterpreter>(m_document);
        m_js_engine->load_page(img_html, false);
    } else {
        std::string resolved_cs;
        bool encoding_certain = false;
        const std::string decoded_html =
            HtmlParser::decode_bytes(html, transport_charset, "UTF-8", &resolved_cs, &encoding_certain);
        m_document->set_character_set(resolved_cs);
        m_document->set_encoding_confidence_certain(encoding_certain);
        m_js_engine = std::make_unique<JsInterpreter>(m_document);
        m_js_engine->load_page(decoded_html, true, nullptr, &html, transport_charset);
    }

    m_document->set_layout_updater([this](Document&) {
        m_resolver = DocumentStyles::build_resolver(
            *m_document, &m_document->stylesheet_cache(), m_viewport_w, m_viewport_h
        );
        m_layout_root = LayoutTree::build(m_document, m_resolver, m_viewport_w, m_viewport_h);
    });

    m_js_engine->notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(150));

    m_resolver = DocumentStyles::build_resolver(
        *m_document, &m_document->stylesheet_cache(), m_viewport_w, m_viewport_h
    );
}

bool BrowserShell::back() {
    if (!can_go_back()) return false;
    m_history_index--;
    std::string prev_url = m_history[m_history_index];

    // A traversal re-sends the entry's referrer, the way the session
    // history entry keeps it (Phase 919).
    const std::string& entry_referrer = m_history_referrers[m_history_index];
    const std::string& entry_policy = m_history_policies[m_history_index];
    m_pending_referrer = entry_referrer.empty()
        ? std::string()
        : ResourceLoader::referrer_for_request(entry_referrer, prev_url, entry_policy);

    // Load without altering history vector
    auto resp = ResourceLoader::load_navigation(prev_url, entry_referrer, entry_policy);
    if (!resp.success) {
        m_pending_referrer.clear();
        m_status_message = "Failed to load: " + resp.error_message;
        return false;
    }

    m_current_url = (!resp.url.empty() && (prev_url.rfind("http://", 0) == 0 || prev_url.rfind("https://", 0) == 0))
                        ? resp.url
                        : prev_url;
    show_page(resp.body, resp.content_type);
    apply_response_referrer_policy(resp);

    m_scroll_y = 0.0f;
    m_scroll_x = 0.0f;
    if (m_document) m_document->set_scroll_offset(m_scroll_x, m_scroll_y);
    rebuild_layout();
    m_status_message = "Navigated Back to " + m_current_url;
    m_dirty = true;
    return true;
}

bool BrowserShell::forward() {
    if (!can_go_forward()) return false;
    m_history_index++;
    std::string next_url = m_history[m_history_index];

    // A traversal re-sends the entry's referrer (Phase 919).
    const std::string& entry_referrer = m_history_referrers[m_history_index];
    const std::string& entry_policy = m_history_policies[m_history_index];
    m_pending_referrer = entry_referrer.empty()
        ? std::string()
        : ResourceLoader::referrer_for_request(entry_referrer, next_url, entry_policy);

    auto resp = ResourceLoader::load_navigation(next_url, entry_referrer, entry_policy);
    if (!resp.success) {
        m_pending_referrer.clear();
        m_status_message = "Failed to load: " + resp.error_message;
        return false;
    }

    m_current_url = (!resp.url.empty() && (next_url.rfind("http://", 0) == 0 || next_url.rfind("https://", 0) == 0))
                        ? resp.url
                        : next_url;
    show_page(resp.body, resp.content_type);
    apply_response_referrer_policy(resp);

    m_scroll_y = 0.0f;
    m_scroll_x = 0.0f;
    if (m_document) m_document->set_scroll_offset(m_scroll_x, m_scroll_y);
    rebuild_layout();
    m_status_message = "Navigated Forward to " + m_current_url;
    m_dirty = true;
    return true;
}

bool BrowserShell::reload() {
    if (m_current_url.empty()) return false;
    // A reload sends the same referrer the page's own navigation sent
    // (Phase 919): it is the page's, under the page's policy.
    std::string reload_referrer;
    std::string reload_policy;
    if (m_document && !m_document->referrer_url().empty()) {
        reload_referrer = m_document->referrer_url();
        reload_policy = m_document->effective_referrer_policy();
    }
    auto resp = ResourceLoader::load_navigation(m_current_url, reload_referrer, reload_policy);
    if (!resp.success) {
        m_status_message = "Reload failed: " + resp.error_message;
        return false;
    }

    if (!resp.url.empty() && (m_current_url.rfind("http://", 0) == 0 || m_current_url.rfind("https://", 0) == 0)) {
        m_current_url = resp.url;
    }
    show_page(resp.body, resp.content_type);
    apply_response_referrer_policy(resp);

    rebuild_layout();
    m_status_message = "Reloaded " + m_current_url;
    m_dirty = true;
    return true;
}

bool BrowserShell::navigate_to(const std::string& url) {
    // A navigation with no referrer behind it: a typed address, a reload
    // the shell started on its own. `document.referrer` answers "".
    return navigate_to(url, "", "");
}

bool BrowserShell::navigate_to(const std::string& url, const std::string& referrer_url,
                               const std::string& referrer_policy) {
    // What the navigation carries: the policy works the `Referer` out of the
    // referrer, and the page built from the response answers
    // `document.referrer` with the same string (Phase 919).
    m_pending_referrer = referrer_url.empty()
        ? std::string()
        : ResourceLoader::referrer_for_request(referrer_url, url, referrer_policy);
    auto resp = ResourceLoader::load_navigation(url, referrer_url, referrer_policy);
    if (!resp.success) {
        m_pending_referrer.clear();
        m_status_message = "Error loading " + url + ": " + resp.error_message;
        std::string error_html = "<html><head><title>Error</title><style>body{font-size:16px;color:#ef4444;background-color:#0f172a;margin:20px;}h1{color:#f87171;}</style></head><body><h1>Navigation Error</h1><p>" + resp.error_message + "</p></body></html>";
        m_document = HtmlParser::parse(error_html);
        m_document->set_viewport_size(m_viewport_w, m_viewport_h);
        m_resolver = DocumentStyles::build_resolver(*m_document, nullptr, m_viewport_w, m_viewport_h);
        m_js_engine.reset();
        m_js_engine = std::make_unique<JsInterpreter>(m_document);
        rebuild_layout();
        m_dirty = true;
        return false;
    }

    const bool is_http_nav = (url.rfind("http://", 0) == 0 || url.rfind("https://", 0) == 0);
    const std::string final_url = (is_http_nav && !resp.url.empty()) ? resp.url : url;

    // Update history
    if (!m_history.empty() && m_history_index + 1 < m_history.size()) {
        m_history.erase(m_history.begin() + m_history_index + 1, m_history.end());
        m_history_referrers.erase(m_history_referrers.begin() + m_history_index + 1, m_history_referrers.end());
        m_history_policies.erase(m_history_policies.begin() + m_history_index + 1, m_history_policies.end());
    }
    m_history.push_back(final_url);
    m_history_referrers.push_back(referrer_url);
    m_history_policies.push_back(referrer_policy);
    m_history_index = m_history.size() - 1;
    m_current_url = final_url;

    show_page(resp.body, resp.content_type);
    apply_response_referrer_policy(resp);

    m_scroll_y = 0.0f;
    m_scroll_x = 0.0f;
    if (m_document) m_document->set_scroll_offset(m_scroll_x, m_scroll_y);
    rebuild_layout();
    m_status_message = "Loaded " + m_current_url;
    m_dirty = true;
    return true;
}

void BrowserShell::set_viewport_size(float width, float height) {
    width = std::clamp(width, 200.0f, 4096.0f);
    height = std::clamp(height, 150.0f, 4096.0f);
    if (m_viewport_w == width && m_viewport_h == height) return;
    m_viewport_w = width;
    m_viewport_h = height;
    if (m_document) {
        m_document->set_viewport_size(m_viewport_w, m_viewport_h);
    }
    if (m_js_engine) {
        m_js_engine->notify_window_resized();
    }
    rebuild_layout();
    m_dirty = true;
}

void BrowserShell::apply_response_referrer_policy(const ResourceResponse& response) {
    if (!m_document) return;
    m_document->add_csp_headers(response.header_list, response.headers);
    const auto it = response.headers.find("referrer-policy");
    if (it == response.headers.end()) return;
    m_document->set_header_referrer_policy(Document::parse_referrer_policy(it->second));
    // A `<meta name="referrer">` of the parse outranks the header, which is
    // the meta tree builder stored first and `effective_referrer_policy()`
    // answers.
}

void BrowserShell::rebuild_layout() {
    if (!m_document) return;

    m_resolver = DocumentStyles::build_resolver(
        *m_document, &m_document->stylesheet_cache(), m_viewport_w, m_viewport_h
    );
    m_layout_root = LayoutTree::build(m_document, m_resolver, m_viewport_w, m_viewport_h);
    if (m_layout_root) {
        const std::shared_ptr<Element> top_layer = m_document->modal_dialog();
        m_backdrop_style = top_layer ? m_resolver.resolve_backdrop(top_layer) : ComputedStyle();
        m_display_list = DisplayList::build(m_layout_root, top_layer.get(), top_layer ? &m_backdrop_style : nullptr);
        m_content_height = m_layout_root->dimensions.border_box().height;
    } else {
        m_content_height = 0.0f;
    }

    scan_interactive_elements();
    // An animated image repaints when its next frame begins, not only when
    // script or input moves something: one timer for the whole page, at the
    // nearest frame boundary among the animations the tree carries.
    arm_animation_timer();
}

void BrowserShell::cancel_animation_timer() {
    if (m_animation_timer_armed) {
        EventLoop::default_loop().clear_timer(m_animation_timer_id);
        m_animation_timer_armed = false;
    }
}

void BrowserShell::arm_animation_timer() {
    cancel_animation_timer();
    // A frozen clock (the oracles') has no next moment: the render answers
    // the frozen instant, deterministically.
    if (animation_elapsed_override_ms() >= 0) return;
    if (!m_layout_root) return;
    // Walk the boxes for the animation with the soonest next boundary.
    int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now().time_since_epoch()).count();
    int64_t earliest_deadline = -1;
    std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
        [&](const std::shared_ptr<LayoutBox>& box) {
            if (!box) return;
            // The animation lives on the element (in Rare); the box reads it
            // through its node, so the timer walks elements that animate.
            Node* box_node = box->node.get();
            const std::shared_ptr<AnimatedImage> box_animation =
                box_node && box_node->is_element() ? box_node->as_element()->image_animation() : nullptr;
            if (box_animation && box_animation->is_animated()) {
                const AnimatedImage& animation = *box_animation;
                const int64_t total = animation.total_duration_ms();
                if (total > 0) {
                    const bool loops_for_ever = animation.has_loop_extension && animation.loop_count == 0;
                    const int64_t plays = loops_for_ever ? std::numeric_limits<int64_t>::max()
                                                         : (animation.has_loop_extension ? animation.loop_count + 1 : 1);
                    const int64_t elapsed = now_ms - animation.start_ms;
                    const int64_t whole_runs = elapsed / total;
                    if (whole_runs < plays) {
                        // Walk the frame boundaries inside this run: a frame
                        // change inside a run matters as much as the wrap.
                        int64_t walked = 0;
                        for (const int delay : animation.delays_ms) {
                            walked += delay;
                            const int64_t boundary = animation.start_ms + whole_runs * total + walked;
                            if (boundary > now_ms && (earliest_deadline < 0 || boundary < earliest_deadline)) {
                                earliest_deadline = boundary;
                            }
                        }
                    }
                }
            }
            for (const auto& child : box->children) walk(child);
        };
    walk(m_layout_root);
    if (earliest_deadline < 0) return;
    const int64_t delay = std::max<int64_t>(1, earliest_deadline - now_ms);
    m_animation_timer_id = EventLoop::default_loop().set_timeout([this]() {
        // The tick that runs this rebuilds and repaints as it already does
        // for every timer; re-arming happens in the rebuild.
        m_dirty = true;
    }, static_cast<int>(delay));
    m_animation_timer_armed = true;
}

void BrowserShell::relayout() {
    rebuild_layout();
    m_dirty = true;
}

Rect BrowserShell::compute_element_bounds(const std::shared_ptr<Element>& el, const std::shared_ptr<LayoutBox>& box) const {
    if (!el) return Rect();
    if (el->has_layout_box()) {
        return el->bounding_box();
    }
    if (!box || stack_is_exhausted()) return Rect();
    return el->bounding_box();
}

void BrowserShell::scan_interactive_elements() {
    m_interactive_elements.clear();
    if (!m_document || !m_layout_root) return;

    struct Candidate {
        std::shared_ptr<Element> element;
        long priority;
    };
    std::vector<Candidate> candidates;

    // Every element of the document, in tree order, without recursion.
    //
    // What stands in the ring includes what the bindings' own `is_focusable`
    // allows `focus()` to reach. Negative tabindex entries stay as positions
    // for programmatically focused elements, but the Tab walk skips them.
    // The scan used to take only `a[href]`,
    // `button` (or a `btn`-ish class or id, or any element with a click
    // listener) and `input`, which left `select`, `textarea`, a `summary` in a
    // `details`, a `[contenteditable]` region and any `[tabindex]` element
    // reachable by `focus()` and unreachable by Tab (Phase 409, finding 409).
    //
    // The three that are not themselves focusable stay, because they are what
    // the ring was built for: a `btn`-classed `div` or a `div` with a click
    // listener is what an old page's button is. They are appended after the
    // focusable ones. The list is a *tab order* now, not a list of click
    // targets: `element_at` does the hit testing.
    for_each_descendant(*m_document, [&](Node& n) {
        if (!n.is_element()) return true;
        auto el = std::static_pointer_cast<Element>(n.shared_from_this());
        if (dom::is_focusable(*el)) {
            long value = 0;
            const std::string* attribute = el->attribute("tabindex");
            if (!attribute || !dom::parse_html_integer(*attribute, value) || value < 0) value = 0;
            candidates.push_back({el, value});
        }
        return true;
    });

    // Positive tabindex values precede the zero/default group, lowest first.
    // Use the same HTML integer parser as the reflected tabIndex property, and
    // keep tree order for ties and for missing, invalid, zero or negative
    // values. Negative entries provide a starting position but are not stops.
    // Parse once per element, not once per comparison during the sort.
    std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        if (a.priority == 0) return false;
        return b.priority == 0 || a.priority < b.priority;
    });

    // The legacy click targets, in tree order, after the focusable ones.
    for_each_descendant(*m_document, [&](Node& n) {
        if (!n.is_element()) return true;
        auto el = std::static_pointer_cast<Element>(n.shared_from_this());
        if (dom::is_focusable(*el)) return true;
        std::string tag = el->tag_name();
        std::string cls = el->get_attribute("class");
        std::string id = el->id();
        bool is_btn = (tag == "button" || cls.find("btn") != std::string::npos ||
                       id.find("btn") != std::string::npos || el->has_listeners("click"));
        if (is_btn) candidates.push_back({el, 0});
        return true;
    });

    for (const auto& candidate : candidates) {
        const auto& el = candidate.element;
        // Tab cannot leave a modal dialog: what is behind it is not a tab stop
        // while it is open.
        if (m_document->is_inert(*el)) continue;
        Rect bounds = compute_element_bounds(el, m_layout_root);
        InteractiveElement item;
        item.element = el;
        item.bounds = bounds;
        item.tag = el->tag_name();
        item.text = el->text_content();
        item.href = el->get_attribute("href");
        item.is_link = (item.tag == "a" && !item.href.empty());
        item.is_button = (item.tag == "button" || el->get_attribute("class").find("btn") != std::string::npos || el->has_listeners("click"));
        item.is_input = (item.tag == "input");

        m_interactive_elements.push_back(std::move(item));
    }

    if (!m_interactive_elements.empty()) {
        if (m_focused_index < 0 || m_focused_index >= static_cast<int>(m_interactive_elements.size())) {
            m_focused_index = 0;
        }
    } else {
        m_focused_index = -1;
    }
}

std::shared_ptr<Element> BrowserShell::focused_element() const {
    if (m_focused_index >= 0 && m_focused_index < static_cast<int>(m_interactive_elements.size())) {
        return m_interactive_elements[m_focused_index].element;
    }
    return nullptr;
}

namespace {

/// The ring index an element holds, or -1.
int ring_index_of(const std::vector<InteractiveElement>& items, const Element* element) {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].element.get() == element) return static_cast<int>(i);
    }
    return -1;
}

bool will_commit_text(const std::shared_ptr<Element>& element) {
    return element && dom::text_change_control(*element) && element->text_edit_changed(forms::value(*element));
}

void settle_text_change() {
    auto& loop = EventLoop::default_loop();
    // `change` handlers can post to another agent. Its owner task need not
    // have reached this queue by the time focus dispatch returns. Yield for
    // a bounded input turn (not virtual timer time), then drain what arrived.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(50);
    loop.run_until_idle(std::chrono::milliseconds(50));
    while (!loop.has_pending_tasks() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    loop.run_until_idle(std::chrono::milliseconds(50));
}

// Keep negative and legacy entries in the list, but only land on candidates
// the DOM focus path accepts. Read the current state at the keypress: a sign
// change, disabled control, removed element or modal need not wait for a
// layout rebuild. Invalid tabindex integers keep existing behavior.
int next_tab_index(const std::vector<InteractiveElement>& items, const Document* document,
                   int current, bool forward) {
    if (items.empty()) return -1;
    const std::size_t count = items.size();
    std::size_t index = current < 0 ? (forward ? 0 : count - 1)
        : (forward ? (static_cast<std::size_t>(current) + 1) % count
                   : (static_cast<std::size_t>(current) + count - 1) % count);
    for (std::size_t checked = 0; checked < count; ++checked) {
        const auto& el = items[index].element;
        const std::string* attribute = el->attribute("tabindex");
        long value = 0;
        if ((!attribute || !dom::parse_html_integer(*attribute, value) || value >= 0) &&
            dom::is_focusable(*el) && (!document || !document->is_inert(*el)))
            return static_cast<int>(index);
        index = forward ? (index + 1) % count : (index + count - 1) % count;
    }
    return -1;
}

} // namespace

void BrowserShell::forget_focus_if_gone() {
    // A script can move the focus with `element.focus()`, and a modal dialog
    // makes the rest of the document inert without relaying it out, so the
    // index can name an element that no longer has the focus. The document's
    // own focus is the authority: adopt it when it is in the ring, even when
    // the previous index was -1, and otherwise start again from nothing.
    if (!m_document) {
        if (m_focused_index < 0 || m_focused_index >= static_cast<int>(m_interactive_elements.size()))
            m_focused_index = -1;
        return;
    }
    auto focused = m_document->focused_element();
    const int actual = focused ? ring_index_of(m_interactive_elements, focused.get()) : -1;
    if (actual == m_focused_index) return;
    m_focused_index = actual;
}

// Tab moves the focus the way the platform does: the element that has it is
// blurred, the one that gets it is focused, and the focus/blur (and
// focusin/focusout) events are dispatched to the page's listeners. The ring
// index is only where the walk stands between two presses.
void BrowserShell::focus_next() {
    if (m_interactive_elements.empty()) return;
    forget_focus_if_gone();
    const int next = next_tab_index(m_interactive_elements, m_document.get(), m_focused_index, true);
    if (next < 0) return; // No candidate can take sequential focus.
    m_focused_index = next;
    const auto& item = m_interactive_elements[m_focused_index];
    m_status_message = "Focused: <" + item.tag + "> \"" + item.text + "\"";
    const bool change = will_commit_text(m_document->focused_element());
    set_document_focus(item.element);
    if (change) { settle_text_change(); rebuild_layout(); }
    m_dirty = true;
}

void BrowserShell::focus_prev() {
    if (m_interactive_elements.empty()) return;
    forget_focus_if_gone();
    const int next = next_tab_index(m_interactive_elements, m_document.get(), m_focused_index, false);
    if (next < 0) return;
    m_focused_index = next;
    const auto& item = m_interactive_elements[m_focused_index];
    m_status_message = "Focused: <" + item.tag + "> \"" + item.text + "\"";
    const bool change = will_commit_text(m_document->focused_element());
    set_document_focus(item.element);
    if (change) { settle_text_change(); rebuild_layout(); }
    m_dirty = true;
}

void BrowserShell::focus_element(int index) {
    if (index >= 0 && index < static_cast<int>(m_interactive_elements.size())) {
        m_focused_index = index;
        m_dirty = true;
    }
}

// The ring moved; the document follows. `focus_element` is the bindings' own
// path -- it blurs what had the focus, boxes nothing that cannot take it, and
// dispatches blur/focusout then focus/focusin -- so the shell asks for it
// rather than writing the focus itself. An element with no browsing realm
// (a document a test made, with no window) keeps the old behaviour: nothing
// observable happens, and the ring still shows where it stands.
void BrowserShell::set_document_focus(const std::shared_ptr<Element>& element) {
    if (!m_document) return;
    if (auto* realm = dom::browsing_realm_of(*m_document)) {
        if (realm->alive) {
            dom::focus_element(*realm, const_cast<Element*>(element.get()), m_document);
            return;
        }
    }
    for (auto& item : m_interactive_elements) item.element->set_focused(item.element == element);
    m_document->set_focused_element(element);
}

bool BrowserShell::activate_focused() {
    auto el = focused_element();
    if (!el) return false;
    // The ring's list is rebuilt with the layout, so it can still name an
    // element from before a modal dialog opened. Enter on one of those reaches
    // nothing, the way a click there does.
    if (m_document && m_document->is_inert(*el)) return false;

    const auto& item = m_interactive_elements[m_focused_index];
    if (item.is_link && !item.href.empty()) {
        std::string next_url = ResourceLoader::resolve_url(m_current_url, item.href);
        m_status_message = "Following link to " + next_url;
        // Keyboard activation carries the referrer a click carries: the
        // anchor's `noreferrer` keyword, else its `referrerpolicy`
        // attribute or the document's own (Phase 919).
        if (m_document && el) {
            if (Document::element_sends_no_referrer(*el)) {
                return navigate_to(next_url, "", "");
            }
            const std::string policy = Document::element_referrer_policy(*el, *m_document);
            return navigate_to(next_url, m_document->url(), policy);
        }
        return navigate_to(next_url);
    }

    // Trigger click on element
    m_status_message = "Clicked <" + item.tag + "> #" + el->id();
    el->click();
    rebuild_layout();
    m_dirty = true;
    return true;
}

std::shared_ptr<Element> BrowserShell::element_at(float x, float y) const {
    if (!m_layout_root) return nullptr;

    float adjusted_y = y + m_scroll_y;
    float adjusted_x = x + m_scroll_x;

    auto transformed = [](const LayoutBox& box) {
        return box.style->has_transform && !box.style->transform_matrix.is_identity();
    };
    auto stacking = [&](const LayoutBox& box) {
        const auto& style = *box.style;
        // Match the painter's stacking boundary; an inline generated text run
        // has no box of its own to transform (PaintCommand.cpp:paint_role).
        const bool generated_run = !box.node && box.box_type == BoxType::TextNode;
        return style.is_positioned() || style.opacity < 1.0f ||
               (transformed(box) && !generated_run);
    };
    auto element_of = [](const std::shared_ptr<Node>& node) -> std::shared_ptr<Element> {
        if (auto el = std::dynamic_pointer_cast<Element>(node)) return el;
        return node && node->parent() ? std::dynamic_pointer_cast<Element>(node->parent()) : nullptr;
    };
    struct Stacked {
        std::shared_ptr<LayoutBox> box;
        Point point;
        int z;
    };
    std::function<std::shared_ptr<Element>(const std::shared_ptr<LayoutBox>&, Point)> search =
        [&](const std::shared_ptr<LayoutBox>& box, Point point) -> std::shared_ptr<Element> {
        if (!box || stack_is_exhausted()) return nullptr;
        std::shared_ptr<Element> hit;
        std::vector<Stacked> stacked;
        std::vector<std::shared_ptr<Element>> normal;
        auto add = [&](const std::shared_ptr<Element>& el) {
            if (el) normal.push_back(el);
        };
        std::function<void(const std::shared_ptr<LayoutBox>&, Point, bool)> visit =
            [&](const std::shared_ptr<LayoutBox>& current, Point p, bool only_stacking) {
            if (!current || stack_is_exhausted()) return;
            if (transformed(*current)) p = box_transform_matrix(*current).inverse().map_point(p.x, p.y);
            const Rect rect = current->dimensions.border_box();
            const bool inside = rect.contains(p.x, p.y);
            if (inside && !only_stacking) {
                if (current == box) hit = element_of(current->node);
                else add(element_of(current->node));
                // The painter emits line fragments instead of painting their
                // backing boxes. Check the painted fragments, not unfragmented
                // bounds that could steal a neighbouring link's hit.
                for (const auto& line : current->line_boxes) {
                    for (const auto& frag : line.fragments) {
                        if (frag.is_space || !frag.box || !frag.rect.contains(p.x, p.y)) continue;
                        add(element_of(frag.box->node));
                    }
                }
            }
            // A fixed descendant can escape an anonymous wrapper with no area.
            // Only prune at a clip, not simply outside the border box.
            if (!inside && (current->style->overflow != Overflow::Visible || current->style->contains_paint())) return;
            const bool skip_backing = only_stacking || !current->line_boxes.empty();
            for (const auto& child : current->children) {
                if (stacking(*child)) {
                    stacked.push_back({child, p, child->style->has_z_index ? child->style->z_index : 0});
                } else if (!skip_backing || child->box_type == BoxType::InlineNode ||
                           child->box_type == BoxType::TextNode || !child->children.empty()) {
                    // An out-of-flow descendant can be under an inline wrapper
                    // even when its parent's line boxes painted the inline run.
                    visit(child, p, skip_backing);
                }
            }
        };
        visit(box, point, false);
        std::stable_sort(stacked.begin(), stacked.end(), [](const Stacked& a, const Stacked& b) {
            return a.z < b.z;
        });
        // CSS 2.1 Appendix E: negative stacking contexts are below normal flow;
        // positioned auto/zero boxes (and other stacking contexts) are above
        // *all* of it, even when the positioned element is an earlier sibling.
        // A transparent positioned checkbox is still hit-testable.
        auto try_stacked = [&](const Stacked& item) {
            if (auto found = search(item.box, item.point)) hit = std::move(found);
        };
        for (const auto& item : stacked) if (item.z < 0) try_stacked(item);
        for (const auto& el : normal) hit = el;
        for (const auto& item : stacked) if (item.z >= 0) try_stacked(item);
        return hit;
    };

    auto hit_element = search(m_layout_root, Point(adjusted_x, adjusted_y));
    // A modal dialog puts the page behind it out of reach. A point outside its
    // subtree is the backdrop, and the backdrop's event target is the dialog
    // itself: what is behind it is not under the pointer as far as the page can
    // tell. The dialog is still painted where it sits (there is no top layer
    // yet), so this is what keeps a click behind it from reaching a button.
    if (hit_element && m_document && m_document->is_inert(*hit_element)) {
        if (auto dialog = m_document->modal_dialog()) return dialog;
    }
    return hit_element;
}

/// A click on `target` through the DOM's own path, so the element's activation
/// behavior runs. `Element::click()` is the door to the dispatch that runs it
/// (`before_click`/`after_click` in DomFormBindings.cpp); dispatching an event
/// here instead would skip it and a checkbox would never change state.
bool BrowserShell::dispatch_click(const std::shared_ptr<Element>& target) {
    if (!target) return false;
    if (auto* realm = dom::realm_if_any(*target)) {
        JsIntrinsics::set_current(realm->intrinsics);
        JsScriptScope scope;
    }
    return target->click();
}

bool BrowserShell::click_at(float x, float y) {
    m_keyboard_focus = false;
    auto el = element_at(x, y);
    if (!el) return false;

    auto send_mouse = [&](const std::shared_ptr<Element>& target, const char* type, int buttons, bool click) {
        if (auto* realm = dom::realm_if_any(*target)) {
            JsIntrinsics::set_current(realm->intrinsics);
            JsScriptScope scope;
            std::vector<dom::EventField> fields{
                {"view", dom::window_of(*realm)}, {"clientX", JsValue::make_number(x)},
                {"clientY", JsValue::make_number(y)}, {"button", JsValue::make_number(0)},
                {"buttons", JsValue::make_number(buttons)}, {"detail", JsValue::make_number(1)}
            };
            if (click) {
                fields.push_back({"pointerType", JsValue::make_string("mouse")});
                fields.push_back({"pointerId", JsValue::make_number(1)});
                fields.push_back({"isPrimary", JsValue::make_boolean(true)});
            }
            auto ev = dom::make_event(*realm, click ? "PointerEvent" : "MouseEvent", type, true, true,
                                      std::move(fields), true);
            return dom::dispatch(*realm, dom::wrap(*realm, *target), ev, true);
        }
        return click ? target->click() : target->dispatch_event(std::make_shared<Event>(type, true, true));
    };
    // This entry point models one primary click at a single viewport point,
    // not a drag. A canceled press suppresses focus, not release or click.
    if (send_mouse(el, "mousedown", 1, false) && el->is_connected()) {
        if (dom::plain_editable(*el)) {
            el->focus();
            dom::select_edit_text(*el, false);
        } else {
            const auto& tag = el->tag_name();
            if (tag == "input" || tag == "textarea" || tag == "select" || tag == "button" ||
                el->has_attribute("tabindex")) el->focus();
        }
    }
    // A press listener can hide/move the target before the release. Do not
    // activate a stale link simply because it was under the initial press.
    rebuild_layout();
    auto up = element_at(x, y);
    bool canceled = true;
    if (up) {
        send_mouse(up, "mouseup", 0, false);
        if (up != el) {
            std::unordered_set<const Node*> ancestors;
            for (auto at = el->parent(); at; at = at->parent()) ancestors.insert(at.get());
            auto common = std::static_pointer_cast<Node>(up);
            while (common && !ancestors.count(common.get()) && common != el) common = common->parent();
            el = std::dynamic_pointer_cast<Element>(common);
        }
        if (el && el->is_connected()) canceled = !send_mouse(el, "click", 0, true);
    }

    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));

    if (!canceled && el->is_connected()) {
        std::shared_ptr<Node> curr = el;
        while (curr) {
            if (auto elem = std::dynamic_pointer_cast<Element>(curr)) {
                if (elem->tag_name() == "a" && elem->has_attribute("href")) {
                    const std::string target = elem->get_attribute("href");
                    if (!target.empty() && target[0] == '#') {
                        if (target.size() > 1 && m_document) {
                            rebuild_layout();
                            if (auto anchor = m_document->get_element_by_id(target.substr(1))) {
                                scroll_to(m_scroll_x, anchor->bounding_box().y);
                                m_status_message = "Scrolled to " + target;
                                return true;
                            }
                        }
                        scroll_to(m_scroll_x, 0.0f);
                        return true;
                    }
                    const std::string base_url = m_document
                                                     ? DocumentStyles::request_context(*m_document).base_url
                                                     : m_current_url;
                    const std::string next_url = ResourceLoader::resolve_url(base_url, target);
                    if (!next_url.empty()) {
                        // The anchor's referrer: its `noreferrer` keyword
                        // (HTML §4.2.5.3, a token of the whitespace-
                        // separated `rel` list) sends nothing at all, and
                        // otherwise its `referrerpolicy` attribute names
                        // the policy, else the navigating document's own
                        // (Phase 919).
                        if (m_document) {
                            if (Document::element_sends_no_referrer(*elem)) {
                                return navigate_to(next_url, "", "");
                            }
                            const std::string policy =
                                Document::element_referrer_policy(*elem, *m_document);
                            return navigate_to(next_url, m_document->url(), policy);
                        }
                        return navigate_to(next_url);
                    }
                    break;
                }
            }
            curr = curr->parent();
        }
    }

    m_status_message = el ? "Clicked <" + el->tag_name() + (el->id().empty() ? "" : ("#" + el->id())) + ">" : "Released";
    rebuild_layout();
    m_dirty = true;
    return true;
}

bool BrowserShell::hover_at(float x, float y) {
    if (!m_document) return false;
    auto hit = element_at(x, y);
    bool changed = false;
    for_each_descendant(*m_document, [&](Node& n) {
        if (!n.is_element()) return true;
        auto& elem = static_cast<Element&>(n);
        bool want = false;
        for (std::shared_ptr<Node> cur = hit; cur; cur = cur->parent()) {
            if (cur.get() == &elem) {
                want = true;
                break;
            }
        }
        if (elem.is_hovered() != want) {
            elem.set_hovered(want);
            changed = true;
        }
        return true;
    });
    if (changed) {
        if (m_document) m_document->bump_dom_version();
        Node::bump_tree_version();
        rebuild_layout();
        m_dirty = true;
    }
    return changed;
}

bool BrowserShell::type_text(const std::string& text) {
    if (!m_document || text.empty()) return false;
    auto target = m_document->focused_element();
    if (!target) target = focused_element();
    if (!target) return false;
    const std::string tag = target->tag_name();
    if (dom::plain_editable(*target) && m_document->focused_element() == target) {
        if (!dom::edit_selected_text(*target, text, false)) return false;
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        rebuild_layout();
        m_dirty = true;
        return true;
    }
    if (tag != "input" && tag != "textarea") return false;

    target->set_value(target->value() + text);
    if (dom::text_change_control(*target)) target->note_text_edit();
    if (dom::Realm* realm = dom::realm_if_any(*target)) {
        JsIntrinsics::set_current(realm->intrinsics);
        JsScriptScope scope;
        dom::fire(*realm, *target, "input", true);
    } else {
        target->dispatch_event(std::make_shared<Event>("input", true, false));
    }
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
    rebuild_layout();
    m_dirty = true;
    return true;
}

bool BrowserShell::handle_key(const std::string& key) {
    if (!m_document) return false;
    m_keyboard_focus = true;
    // A page sees an arrow before the browser performs its scrolling default.
    // Like the GUI, this entry point receives one keydown, not a key release.
    const int arrow = key == "ArrowLeft" ? 37 : key == "ArrowUp" ? 38 :
                      key == "ArrowRight" ? 39 : key == "ArrowDown" ? 40 : 0;
    if (arrow) {
        auto target = m_document->focused_element();
        if (!target) target = m_document->body();
        std::shared_ptr<Node> recipient = target ? std::static_pointer_cast<Node>(target) : m_document;
        bool allow_default = true;
        if (auto* realm = dom::realm_if_any(*recipient)) {
            JsIntrinsics::set_current(realm->intrinsics);
            JsScriptScope scope;
            const auto event = dom::make_event(*realm, "KeyboardEvent", "keydown", true, true, {
                {"view", dom::window_of(*realm)}, {"key", JsValue::make_string(key)},
                {"code", JsValue::make_string(key)}, {"keyCode", JsValue::make_number(arrow)}
            }, true);
            allow_default = dom::dispatch(*realm, dom::wrap(*realm, recipient), event, true);
        }
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
        rebuild_layout();
        if (allow_default && !m_document->focused_element()) {
            if (arrow == 38) scroll_by(0.0f, -48.0f);
            if (arrow == 40) scroll_by(0.0f, 48.0f);
        }
        m_dirty = true;
        return true;
    }
    if (key == "Escape") {
        auto dialog = m_document->modal_dialog();
        if (!dialog) return false;

        // Deliver the keydown to the focused node (normally inside the modal)
        // before applying its default close-request behavior.
        auto focused = m_document->focused_element();
        std::shared_ptr<Element> key_target = focused && !m_document->is_inert(*focused)
                                                   ? focused : dialog;
        bool keydown_allowed = true;
        if (auto* realm = dom::realm_if_any(*key_target)) {
            JsIntrinsics::set_current(realm->intrinsics);
            JsScriptScope scope;
            const auto event = dom::make_event(*realm, "KeyboardEvent", "keydown", true, true, {
                {"view", dom::window_of(*realm)}, {"key", JsValue::make_string("Escape")},
                {"code", JsValue::make_string("Escape")}, {"keyCode", JsValue::make_number(27)},
                {"which", JsValue::make_number(27)}
            }, true);
            keydown_allowed = dom::dispatch(*realm, dom::wrap(*realm, key_target), event, true);
        }
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));

        // A script may close the dialog in keydown. Otherwise a prevented
        // keydown or cancel event suppresses the platform close request.
        if (keydown_allowed && m_document->modal_dialog() == dialog) {
            if (auto* realm = dom::realm_if_any(*dialog)) {
                JsIntrinsics::set_current(realm->intrinsics);
                JsScriptScope scope;
                if (dom::fire(*realm, *dialog, "cancel", false, true))
                    dom::close_dialog(*realm, *dialog, JsValue::make_undefined());
            }
        }
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
        rebuild_layout();
        m_dirty = true;
        return true;
    }
    if (key == "PageDown") { scroll_by(0.0f, m_viewport_h * 0.8f); return true; }
    if (key == "PageUp") { scroll_by(0.0f, -m_viewport_h * 0.8f); return true; }
    if (key == "Home" && !m_document->focused_element()) { scroll_to(0.0f, 0.0f); return true; }
    if (key == "End" && !m_document->focused_element()) { scroll_to(0.0f, m_content_height); return true; }
    if (key == "Tab") { focus_next(); return true; }

    auto target = m_document->focused_element();
    if (target) {
        const std::string tag = target->tag_name();
        // A focused checkbox or radio toggles on Space and on Enter: HTML's
        // activation behavior, reached from the keyboard instead of a point.
        // Before this, `handle_key(" ")` on a focused checkbox answered `true`
        // (it fell through to `type_text`, which has nothing to type into) and
        // changed nothing at all.
        if (tag == "input" &&
            (forms::input_type(*target) == "checkbox" || forms::input_type(*target) == "radio") &&
            (key == " " || key == "Enter" || key == "Spacebar")) {
            dispatch_click(target);
            EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
            rebuild_layout();
            m_dirty = true;
            return true;
        }
        if (dom::plain_editable(*target)) {
            if (key == "SelectAll") return dom::select_edit_text(*target, true);
            if (key == "Backspace") {
                if (!dom::edit_selected_text(*target, "", true)) return false;
                EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
                rebuild_layout();
                m_dirty = true;
                return true;
            }
        }
        if (key == "Backspace" && (tag == "input" || tag == "textarea")) {
            std::string val = target->value();
            if (!val.empty()) {
                while (!val.empty() && (static_cast<uint8_t>(val.back()) & 0xC0u) == 0x80u) {
                    val.pop_back();
                }
                if (!val.empty()) val.pop_back();
                target->set_value(val);
                if (dom::text_change_control(*target)) target->note_text_edit();
                if (dom::Realm* realm = dom::realm_if_any(*target)) {
                    JsIntrinsics::set_current(realm->intrinsics);
                    JsScriptScope scope;
                    dom::fire(*realm, *target, "input", true);
                }
                EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
                rebuild_layout();
                m_dirty = true;
            }
            return true;
        }
        if (key == "Enter") {
            if (tag == "textarea") {
                return type_text("\n");
            }
            const bool change = will_commit_text(target);
            if (dom::Realm* realm = dom::realm_if_any(*target)) {
                JsIntrinsics::set_current(realm->intrinsics);
                JsScriptScope scope;
                if (dom::text_change_control(*target)) {
                    const std::string value = forms::value(*target);
                    const bool changed = target->text_edit_changed(value);
                    target->acknowledge_text_edit(value);
                    if (changed) dom::fire(*realm, *target, "change", true);
                } else {
                    dom::fire(*realm, *target, "change", true);
                }
            }
            target->click();
            if (change) settle_text_change();
            else EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
            rebuild_layout();
            m_dirty = true;
            return true;
        }
    }

    // DOM KeyboardEvent.key is UTF-8 here, not necessarily one byte. Keep
    // named keys out, and reject malformed sequences and control characters.
    const JsString ch(key);
    if (!key.empty() && ch.view()==key && ch.unit_at(0)>=32 && ch.unit_at(0)!=127 &&
        (ch.length()==1 || (ch.length()==2 && ch.unit_at(0)>=0xd800 && ch.unit_at(0)<=0xdbff &&
                             ch.unit_at(1)>=0xdc00 && ch.unit_at(1)<=0xdfff))) {
        return type_text(key);
    }
    return false;
}

std::vector<uint8_t> BrowserShell::render_png_frame() {
    const int w = std::clamp(static_cast<int>(std::lround(m_viewport_w)), 1, 4096);
    const int h = std::clamp(static_cast<int>(std::lround(m_viewport_h)), 1, 4096);

    BitmapRenderer renderer(w, h);
    // A document canvas is a paint command, not the body box's raw color:
    // clearing with the body used to ignore root precedence and blend alpha
    // twice (and could leave the output itself translucent).
    renderer.clear(Color::white());

    DisplayList scrolled;
    if (m_scroll_x != 0.0f || m_scroll_y != 0.0f) {
        TransformMatrix2D scroll_tf = TransformMatrix2D::translation(-m_scroll_x, -m_scroll_y);
        scrolled.add(PushTransformCommand{scroll_tf});
        for (const auto& cmd : m_display_list.commands()) {
            scrolled.add(cmd);
        }
        scrolled.add(PopTransformCommand{});
        renderer.render(scrolled);
    } else {
        renderer.render(m_display_list);
    }

    // Draw subtle focus outline and text input value overlay on form controls so
    // interactive `<input>` / `<button>` elements are visually clear in `--gui`.
    if (m_document) {
        // Native checkbox/radio chrome lives in this overlay, outside the
        // ordinary display list's opacity groups. Read the laid-out style once
        // on demand and carry the product of ancestor opacities to its group.
        struct NativeControlStyle {
            Appearance appearance{Appearance::None};
            float opacity{1.0f};
        };
        std::unordered_map<const Element*, NativeControlStyle> native_styles;
        bool native_styles_ready = false;
        auto native_style = [&](const Element& el) -> const NativeControlStyle* {
            if (!native_styles_ready) {
                native_styles_ready = true;
                std::vector<std::pair<const LayoutBox*, float>> pending;
                if (m_layout_root) pending.emplace_back(m_layout_root.get(), 1.0f);
                while (!pending.empty()) {
                    const auto [box, parent_opacity] = pending.back();
                    pending.pop_back();
                    const float opacity = parent_opacity * box->style->opacity;
                    if (box->node && box->node->is_element()) {
                        const auto& element = *box->node->as_element();
                        if (!element.is_foreign() && element.tag_name() == "input") {
                            const std::string type = forms::input_type(element);
                            if (type == "checkbox" || type == "radio") {
                                native_styles.emplace(&element, NativeControlStyle{box->style->appearance, opacity});
                            }
                        }
                    }
                    for (const auto& child : box->children) {
                        if (child) pending.emplace_back(child.get(), opacity);
                    }
                }
            }
            const auto found = native_styles.find(&el);
            return found == native_styles.end() ? nullptr : &found->second;
        };
        DisplayList overlay;
        for_each_descendant(*m_document, [&](Node& n) {
            if (!n.is_element()) return true;
            auto& el = static_cast<Element&>(n);
            if (!el.has_layout_box()) return true;
            Rect r = el.bounding_box();
            r.x -= m_scroll_x;
            r.y -= m_scroll_y;
            if (r.width <= 0.0f || r.height <= 0.0f || r.y + r.height < 0.0f || r.y > m_viewport_h) {
                return true;
            }
            const std::string& tag = el.tag_name();
            if (tag == "input" || tag == "textarea") {
                const std::string type = (tag == "input") ? forms::input_type(el) : std::string();
                const bool is_checkbox = (type == "checkbox");
                const bool is_radio = (type == "radio");
                if (is_checkbox || is_radio) {
                    const NativeControlStyle* native = native_style(el);
                    if (!native || native->appearance == Appearance::None || native->opacity <= 0.0f) return true;
                    const bool focused = (m_document->focused_element().get() == &el);
                    const bool is_checked = forms::checked(el);
                    if (native->opacity < 1.0f) overlay.add(PushOpacityCommand{native->opacity});
                    // Checkbox/radio intrinsic rendering: a bordered box, not the
                    // text-field overlay that painted the default value "on".
                    DrawRectCommand bg;
                    bg.rect = r;
                    bg.color = Color(255, 255, 255, 255);
                    bg.border_radius = is_radio ? std::min(r.width, r.height) * 0.5f : 3.0f;
                    overlay.add(bg);
                    DrawBorderCommand bdr;
                    bdr.rect = r;
                    bdr.width = focused ? EdgeSizes(2, 2, 2, 2) : EdgeSizes(1, 1, 1, 1);
                    bdr.color = focused ? Color(37, 99, 235, 255) : Color(100, 116, 139, 255);
                    bdr.border_radius = bg.border_radius;
                    overlay.add(bdr);
                    if (is_checked) {
                        if (is_radio) {
                            const float dot = std::min(r.width, r.height) * 0.45f;
                            const float dx = r.x + (r.width - dot) * 0.5f;
                            const float dy = r.y + (r.height - dot) * 0.5f;
                            DrawRectCommand dot_rect;
                            dot_rect.rect = Rect(dx, dy, dot, dot);
                            dot_rect.color = Color(15, 23, 42, 255);
                            dot_rect.border_radius = dot * 0.5f;
                            overlay.add(dot_rect);
                        } else {
                            // Checkmark as two line segments via small filled rects.
                            const float cx = r.x + r.width * 0.5f;
                            const float cy = r.y + r.height * 0.5f;
                            // Approximate tick with text "✓" to avoid custom path.
                            DrawTextCommand tick;
                            tick.position = Point(cx - 5.0f, cy - 7.0f);
                            tick.text = "\xE2\x9C\x93";
                            tick.color = Color(15, 23, 42, 255);
                            tick.font_size = std::min(r.width, r.height) * 0.9f;
                            tick.font_weight = 700;
                            overlay.add(tick);
                        }
                    }
                    if (native->opacity < 1.0f) overlay.add(PopOpacityCommand{});
                } else {
                    const bool focused = (m_document->focused_element().get() == &el);
                    DrawRectCommand bg;
                    bg.rect = r;
                    bg.color = Color(255, 255, 255, 255);
                    bg.border_radius = 4.0f;
                    overlay.add(bg);

                    DrawBorderCommand bdr;
                    bdr.rect = r;
                    bdr.width = focused ? EdgeSizes(2, 2, 2, 2) : EdgeSizes(1, 1, 1, 1);
                    bdr.color = focused ? Color(37, 99, 235, 255) : Color(148, 163, 184, 255);
                    bdr.border_radius = 4.0f;
                    overlay.add(bdr);

                    std::string shown = el.value();
                    Color txt_color(15, 23, 42, 255);
                    if (shown.empty() && el.has_attribute("placeholder")) {
                        shown = el.get_attribute("placeholder");
                        txt_color = Color(148, 163, 184, 255);
                    }
                    if (!shown.empty()) {
                        DrawTextCommand txt;
                        txt.position = Point(r.x + 8.0f, r.y + std::max(2.0f, (r.height - 18.0f) * 0.5f));
                        txt.text = shown;
                        txt.color = txt_color;
                        txt.font_size = 14.0f;
                        txt.font_weight = 400;
                        overlay.add(txt);
                    }
                }
            } else if (m_keyboard_focus && m_document->focused_element().get() == &el) {
                DrawBorderCommand focus_ring;
                focus_ring.rect = Rect(r.x - 2.0f, r.y - 2.0f, r.width + 4.0f, r.height + 4.0f);
                focus_ring.width = EdgeSizes(2, 2, 2, 2);
                focus_ring.color = Color(59, 130, 246, 220);
                focus_ring.border_radius = 4.0f;
                overlay.add(focus_ring);
            }
            return true;
        });
        if (!overlay.commands().empty()) {
            renderer.render(overlay);
        }
    }

    ImageData img;
    img.width = w;
    img.height = h;
    img.pixels.resize(static_cast<std::size_t>(w * h));
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const Color c = renderer.get_pixel(x, y);
            img.pixels[static_cast<std::size_t>(y * w + x)] =
                (static_cast<uint32_t>(c.a) << 24) |
                (static_cast<uint32_t>(c.r) << 16) |
                (static_cast<uint32_t>(c.g) << 8) |
                static_cast<uint32_t>(c.b);
        }
    }
    return ImageDecoder::encode_png(img);
}

void BrowserShell::scroll_to(float x, float y) {
    m_scroll_x = std::max(0.0f, x);
    const float visible_h = std::min(m_viewport_h, static_cast<float>(std::max(1, m_term_rows - 3)) * 20.0f);
    float max_y = std::max(0.0f, m_content_height - visible_h);
    m_scroll_y = std::clamp(y, 0.0f, max_y);
    if (m_document) m_document->set_scroll_offset(m_scroll_x, m_scroll_y);
    m_dirty = true;
}

void BrowserShell::scroll_by(float dx, float dy) {
    scroll_to(m_scroll_x + dx, m_scroll_y + dy);
}

void BrowserShell::scroll_up(float lines) {
    scroll_by(0.0f, -lines * 20.0f);
}

void BrowserShell::scroll_down(float lines) {
    scroll_by(0.0f, lines * 20.0f);
}

void BrowserShell::scroll_page_up() {
    scroll_by(0.0f, -static_cast<float>(m_term_rows - 4) * 20.0f);
}

void BrowserShell::scroll_page_down() {
    scroll_by(0.0f, static_cast<float>(m_term_rows - 4) * 20.0f);
}

size_t BrowserShell::tick(std::chrono::steady_clock::time_point now) {
    size_t executed = EventLoop::default_loop().tick(now);
    if (executed > 0) {
        rebuild_layout();
        m_dirty = true;
    }
    return executed;
}

std::string BrowserShell::render_terminal_frame(bool devtools) {
    std::ostringstream out;

    // 1. Navigation Header Bar (Line 0)
    out << "\033[48;2;30;41;59m\033[38;2;255;255;255m"; // Dark slate background, white text
    out << (can_go_back() ? "\033[1;32m[◄ Back]\033[0;48;2;30;41;59m\033[38;2;255;255;255m " : "\033[38;2;100;116;139m[◄ Back]\033[38;2;255;255;255m ");
    out << (can_go_forward() ? "\033[1;32m[► Fwd]\033[0;48;2;30;41;59m\033[38;2;255;255;255m " : "\033[38;2;100;116;139m[► Fwd]\033[38;2;255;255;255m ");
    out << "\033[1;34m[⟳ Reload]\033[0;48;2;30;41;59m\033[38;2;255;255;255m ";
    out << "URL: [\033[1m" << terminal_label(m_current_url.empty() ? "about:blank" : m_current_url) << "\033[22m] ";
    out << "\033[0m\n";

    // 2. Viewport Content
    int content_rows = devtools ? std::max(6, m_term_rows - 8) : std::max(6, m_term_rows - 3);
    TerminalRenderer renderer(m_term_cols, content_rows, 10.0f, 20.0f);
    renderer.set_scroll(m_scroll_x, m_scroll_y);

    // The page's commands paint first; the focus ring goes on top of the
    // ink it rings. Painted before the content, any text or background on
    // the focused element overwrote the ring's marks, and the ring showed
    // only where the element had none (Phase 866).
    renderer.execute(m_display_list);
    if (m_focused_index >= 0 && m_focused_index < static_cast<int>(m_interactive_elements.size())) {
        renderer.draw_focus_ring(m_interactive_elements[m_focused_index].bounds, Color(245, 158, 11)); // Amber
    }
    out << renderer.to_ansi_string();

    // 3. Status Bar
    int scroll_pct = (m_content_height > 0.0f) ?
        static_cast<int>((m_scroll_y / std::max(1.0f, m_content_height - content_rows * 20.0f)) * 100.0f) : 0;
    scroll_pct = std::clamp(scroll_pct, 0, 100);

    out << "\033[48;2;15;23;42m\033[38;2;148;163;184m"; // Dark slate background, light text
    out << "Scroll: " << std::setw(3) << scroll_pct << "% | ";
    out << "Links/Btns: " << m_interactive_elements.size() << " | ";
    if (m_focused_index >= 0 && m_focused_index < static_cast<int>(m_interactive_elements.size())) {
        const auto& item = m_interactive_elements[m_focused_index];
        out << "Focus: <" << terminal_label(item.tag);
        if (!item.element->id().empty()) out << "#" << terminal_label(item.element->id());
        out << "> | ";
    }
    out << terminal_label(m_status_message);
    out << "\033[0m\n";

    // 4. Shortcut Help Bar
    out << "\033[48;2;2;6;23m\033[38;2;226;232;240m";
    out << "[Tab/S-Tab] Focus  [Enter] Click/Go  [↑/↓/PgUp/PgDn] Scroll  [o] Open  [b] Back  [d] DevTools  [q] Quit";
    out << "\033[0m\n";

    // 5. Optional DevTools Pane
    if (devtools) {
        // Rendering the DevTools pane used to collect with an EMPTY root set,
        // which freed every JsObject the page could still reach and left the
        // interpreter holding dangling pointers (reproduced as an ASan
        // heap-use-after-free). The collector now pulls roots from registered
        // providers, so this is safe -- and `stats` is the sane thing to
        // report, since collect_garbage() already returns them.
        auto heap_stats = Heap::default_heap().collect_garbage();
        (void)heap_stats;
        out << "\033[48;2;30;41;59m\033[38;2;251;191;36m";
        out << "--- [Litebird DevTools] ---\n";
        out << "DOM Elements: " << (m_document ? m_document->get_elements_by_tag_name("*").size() : 0)
            << " | Layout Boxes: " << (m_layout_root ? 1 + m_layout_root->children.size() : 0)
            << " | Content Height: " << m_content_height << "px\n";
        out << "Heap GC Cells: " << heap_stats.alive_cells << "/" << heap_stats.total_cells
            << " | Memory: " << heap_stats.bytes_allocated << " B"
            << " | Collections: " << heap_stats.collections_count << "\n";
        out << "\033[0m";
    }

    return out.str();
}

void BrowserShell::print_terminal_frame(std::ostream& os, bool devtools) {
    os << render_terminal_frame(devtools) << std::flush;
}

void BrowserShell::run_interactive() {
    RawTerminalMode raw_mode;
    if (!raw_mode.enabled) {
        std::cerr << "Warning: Terminal does not support raw mode; printing static frame\n";
        print_terminal_frame(std::cout, false);
        return;
    }

    std::cout << "\033[2J\033[H\033[?25l" << std::flush; // Clear screen, hide cursor

    bool running = true;
    bool devtools = false;
    m_dirty = true;

    while (running) {
        // Run timers
        tick();

        if (m_dirty) {
            std::cout << "\033[H" << std::flush; // Move cursor to top-left
            print_terminal_frame(std::cout, devtools);
            m_dirty = false;
        }

        // Wait for keyboard input with 50ms timeout
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 50000; // 50ms

        int ret = select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv);
        if (ret > 0 && FD_ISSET(STDIN_FILENO, &fds)) {
            char ch = 0;
            if (read(STDIN_FILENO, &ch, 1) > 0) {
                if (ch == 'q' || ch == 3) { // 'q' or Ctrl+C
                    running = false;
                } else if (ch == '\t') { // Tab
                    focus_next();
                } else if (ch == '\r' || ch == '\n') { // Enter
                    activate_focused();
                } else if (ch == 'k') {
                    scroll_up(2.0f);
                } else if (ch == 'j') {
                    scroll_down(2.0f);
                } else if (ch == 'b') {
                    back();
                } else if (ch == 'f') {
                    forward();
                } else if (ch == 'r') {
                    reload();
                } else if (ch == 'd') {
                    devtools = !devtools;
                    m_dirty = true;
                } else if (ch == 'o' || ch == 'g') {
                    // Open URL prompt
                    std::cout << "\033[?25h\033[H\033[K" << std::flush; // Show cursor
                    std::cout << "\033[48;2;37;99;235m\033[38;2;255;255;255m Enter URL or File: \033[0m " << std::flush;
                    // Read line in canonical mode
                    struct termios canon = raw_mode.orig_termios;
                    tcsetattr(STDIN_FILENO, TCSANOW, &canon);
                    std::string input_url;
                    std::getline(std::cin, input_url);
                    // Restore raw mode
                    struct termios raw = raw_mode.orig_termios;
                    raw.c_lflag &= ~(ECHO | ICANON);
                    raw.c_cc[VMIN] = 0;
                    raw.c_cc[VTIME] = 1;
                    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
                    std::cout << "\033[?25l" << std::flush;

                    if (!input_url.empty()) {
                        navigate_to(input_url);
                    }
                } else if (ch == '\033') { // Escape sequence
                    char seq[3] = {0};
                    if (read(STDIN_FILENO, &seq[0], 1) > 0 && read(STDIN_FILENO, &seq[1], 1) > 0) {
                        if (seq[0] == '[') {
                            if (seq[1] == 'A') { // Up arrow
                                scroll_up(2.0f);
                            } else if (seq[1] == 'B') { // Down arrow
                                scroll_down(2.0f);
                            } else if (seq[1] == 'C') { // Right arrow
                                forward();
                            } else if (seq[1] == 'D') { // Left arrow
                                back();
                            } else if (seq[1] == 'Z') { // Shift+Tab
                                focus_prev();
                            } else if (seq[1] == '5') { // Page Up (~ followed)
                                char t; (void)read(STDIN_FILENO, &t, 1);
                                scroll_page_up();
                            } else if (seq[1] == '6') { // Page Down (~ followed)
                                char t; (void)read(STDIN_FILENO, &t, 1);
                                scroll_page_down();
                            }
                        }
                    }
                }
            }
        }
    }

    std::cout << "\033[2J\033[H\033[?25h" << std::flush; // Clear and restore cursor
}

} // namespace litebird
