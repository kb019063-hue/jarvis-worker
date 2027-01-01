#pragma once

#include "litebird/dom/Node.hpp"
#include "litebird/css/CssParser.hpp"
#include <string>
#include <vector>
#include <memory>

namespace litebird {

class Element;

enum class ShadowRootMode {
    Open,
    Closed
};

class ShadowRoot : public Node {
public:
    ShadowRoot(std::shared_ptr<Element> host, ShadowRootMode mode);

    std::shared_ptr<Element> host() const { return m_host.lock(); }
    ShadowRootMode mode() const { return m_mode; }
    /// DOM's creation-time gate for ElementInternals access. Closed/open
    /// mode does not imply eligibility, nor does a later custom upgrade.
    bool available_to_element_internals() const { return m_available_to_element_internals; }
    void set_available_to_element_internals(bool available) { m_available_to_element_internals = available; }
    std::string mode_str() const { return m_mode == ShadowRootMode::Open ? "open" : "closed"; }

    std::string inner_html() const;
    void set_inner_html(const std::string& html);

    std::shared_ptr<Element> get_element_by_id(const std::string& id) const;
    std::shared_ptr<Element> query_selector(const std::string& selector) const;
    std::vector<std::shared_ptr<Element>> query_selector_all(const std::string& selector) const;

    const std::vector<std::string>& stylesheets() const { return m_stylesheets; }
    const std::vector<StyleSheet>& parsed_stylesheets() const { return m_parsed_stylesheets; }
    void add_stylesheet(std::string css);

    // Slot distribution helpers
    static std::vector<std::shared_ptr<Node>> assigned_nodes(const std::shared_ptr<Element>& slot_el);
    static std::vector<std::shared_ptr<Element>> assigned_elements(const std::shared_ptr<Element>& slot_el);
    /// The slot a light node is assigned to -- the slot of its own name in the
    /// shadow tree its parent hosts, else the default slot, else nothing
    /// (DOM §4.2.2's "find a slot"). A closed tree distributes as an open one
    /// does; only `Element.assignedSlot` hides it (Phase 1657).
    static std::shared_ptr<Node> assigned_slot_of(const Node& node);
    /// `node` retargeted into `root`'s tree: the host of the outermost shadow
    /// tree between the two, which is what a page outside the tree is shown
    /// (DOM §2.7). Nullptr when `node` is in no tree of `root` (Phase 1657).
    static std::shared_ptr<Node> retargeted_into(std::shared_ptr<Node> node, const Node* root);
    /// The tree `node` is in: the document, a shadow root, or the top of a
    /// detached subtree.
    static std::shared_ptr<Node> tree_of(const Node& node);

protected:
    void dump_open(std::ostream& os, const std::string& indent, bool has_content) const override;

private:
    std::weak_ptr<Element> m_host;
    ShadowRootMode m_mode{ShadowRootMode::Open};
    bool m_available_to_element_internals{false};
    std::vector<std::string> m_stylesheets;
    std::vector<StyleSheet> m_parsed_stylesheets;
};

} // namespace litebird
