#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/dom/Element.hpp"
#include "litebird/dom/Text.hpp"
#include "litebird/html/HtmlParser.hpp"

namespace litebird {

ShadowRoot::ShadowRoot(std::shared_ptr<Element> host, ShadowRootMode mode)
    : Node(NodeType::DocumentFragment), m_host(std::move(host)), m_mode(mode) {
    if (auto h = m_host.lock()) {
        set_connected_state_subtree(h->is_connected());
    }
}

std::string ShadowRoot::inner_html() const {
    return inner_markup();
}

void ShadowRoot::set_inner_html(const std::string& html) {
    take_children();
    m_stylesheets.clear();
    m_parsed_stylesheets.clear();

    auto parsed = HtmlParser::parse_fragment(html, &m_stylesheets);
    for (const auto& ch : parsed) {
        append_child(ch);
    }

    for (const auto& css : m_stylesheets) {
        m_parsed_stylesheets.push_back(CssParser::parse(css));
    }

    if (auto h = host()) {
        h->mark_needs_layout();
    }
}

void ShadowRoot::add_stylesheet(std::string css) {
    m_parsed_stylesheets.push_back(CssParser::parse(css));
    m_stylesheets.push_back(std::move(css));
}

std::shared_ptr<Element> ShadowRoot::get_element_by_id(const std::string& id) const {
    return descendant_with_id(id);
}

std::vector<std::shared_ptr<Element>> ShadowRoot::query_selector_all(const std::string& selector) const {
    return descendants_matching(selector);
}

std::shared_ptr<Element> ShadowRoot::query_selector(const std::string& selector) const {
    return first_descendant_matching(selector);
}

void ShadowRoot::dump_open(std::ostream& os, const std::string& indent, bool) const {
    os << indent << "#shadow-root (" << mode_str() << ")\n";
}

std::vector<std::shared_ptr<Node>> ShadowRoot::assigned_nodes(const std::shared_ptr<Element>& slot_el) {
    std::vector<std::shared_ptr<Node>> result;
    if (!slot_el || slot_el->tag_name() != "slot") return result;

    // Find host element by traversing up to ShadowRoot
    std::shared_ptr<Element> host_element = nullptr;
    auto curr = slot_el->parent();
    while (curr) {
        if (curr->is_document_fragment()) {
            if (auto sr = dynamic_cast<ShadowRoot*>(curr.get())) {
                host_element = sr->host();
                break;
            }
        }
        curr = curr->parent();
    }

    if (!host_element) return result;

    std::string slot_name = slot_el->get_attribute("name");

    for (const auto& light_ch : host_element->children()) {
        if (light_ch->is_element()) {
            auto light_el = std::static_pointer_cast<Element>(light_ch);
            std::string target_slot = light_el->get_attribute("slot");
            if (target_slot == slot_name) {
                result.push_back(light_ch);
            }
        } else if (slot_name.empty()) {
            // Default slot matches unassigned non-elements
            result.push_back(light_ch);
        }
    }

    return result;
}

std::shared_ptr<Node> ShadowRoot::tree_of(const Node& node) {
    std::shared_ptr<const Node> at = node.shared_from_this();
    while (true) {
        std::shared_ptr<Node> parent = at->parent();
        if (!parent) return std::const_pointer_cast<Node>(at);
        at = parent;
    }
}

std::shared_ptr<Node> ShadowRoot::assigned_slot_of(const Node& node) {
    std::shared_ptr<Node> parent = node.parent();
    if (!parent || !parent->is_element()) return nullptr;
    auto shadow = static_cast<Element&>(*parent).shadow_root();
    if (!shadow) return nullptr;
    // A node names its slot with the `slot` attribute; a node that names none
    // is offered to the default slot, the one with no `name`.
    const std::string wanted =
        node.is_element() ? static_cast<const Element&>(node).get_attribute("slot") : std::string();
    // The first slot of that name in tree order is the one that takes it.
    std::vector<std::shared_ptr<Node>> pending{shadow};
    while (!pending.empty()) {
        std::shared_ptr<Node> at = pending.back();
        pending.pop_back();
        for (auto it = at->children().rbegin(); it != at->children().rend(); ++it) pending.push_back(*it);
        if (at->is_element() && static_cast<Element&>(*at).tag_name() == "slot" &&
            static_cast<Element&>(*at).get_attribute("name") == wanted) {
            return at;
        }
    }
    return nullptr;
}

std::shared_ptr<Node> ShadowRoot::retargeted_into(std::shared_ptr<Node> node, const Node* root) {
    std::shared_ptr<Node> at = std::move(node);
    while (at) {
        std::shared_ptr<Node> tree = ShadowRoot::tree_of(*at);
        if (tree.get() == root) return at;
        auto* shadow = dynamic_cast<ShadowRoot*>(tree.get());
        if (!shadow) return nullptr;
        at = shadow->host();
    }
    return nullptr;
}

std::vector<std::shared_ptr<Element>> ShadowRoot::assigned_elements(const std::shared_ptr<Element>& slot_el) {
    auto nodes = assigned_nodes(slot_el);
    std::vector<std::shared_ptr<Element>> elements;
    for (const auto& n : nodes) {
        if (n->is_element()) {
            elements.push_back(std::static_pointer_cast<Element>(n));
        }
    }
    return elements;
}

} // namespace litebird
