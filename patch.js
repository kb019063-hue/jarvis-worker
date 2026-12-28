const fs = require('fs');
let code = fs.readFileSync('src/js/DomNodeBindings.cpp', 'utf8');

const old_fn = `void normalize_subtree(Node& root) {
    // Parents whose children hold text, listed first: merging changes child lists.
    std::vector<std::shared_ptr<Node>> parents{root.shared_from_this()};
    for_each_descendant(root, [&](Node& node) {
        if (!node.children().empty()) parents.push_back(node.shared_from_this());
        return true;
    });
    for (const auto& parent : parents) {
        const NodeVector children = parent->children();
        std::shared_ptr<Node> run;         // the text node the following ones are merged into
        for (const auto& child : children) {
            // A CDATA section stays what it is: only plain text is merged.
            if (!child->is_text() || child->is_cdata_section()) {
                run.reset();
                continue;
            }
            const std::string& data = character_data(*child);
            if (data.empty()) {
                parent->remove_child(child);
                continue;
            }
            if (!run) {
                run = child;
                continue;
            }
            // Boundaries in the node that goes move into the one that stays.
            live_note_text_merged(*child, run, utf16_length(character_data(*run)));
            store_character_data(*run, character_data(*run) + data);
            parent->remove_child(child);
        }
    }
}`;

const new_fn = `void normalize_subtree(Node& root) {
    std::vector<std::shared_ptr<Node>> text_nodes;
    for_each_descendant(root, [&](Node& node) {
        if (node.is_text()) text_nodes.push_back(node.shared_from_this());
        return true;
    });

    for (const auto& node : text_nodes) {
        if (!node->parent()) continue;

        const std::string& data = character_data(*node);
        if (data.empty()) {
            node->parent()->remove_child(node);
            continue;
        }

        std::string extra_data;
        std::vector<std::shared_ptr<Node>> to_remove;
        for (auto curr = node->next_sibling(); curr; ) {
            if (!curr->is_text() || curr->is_cdata_section()) break;
            const std::string& cdata = character_data(*curr);
            extra_data += cdata;
            to_remove.push_back(curr);
            curr = curr->next_sibling();
        }

        if (!extra_data.empty()) {
            size_t length = utf16_length(data);
            store_character_data(*node, data + extra_data);
            for (const auto& curr : to_remove) {
                const std::string& cdata = character_data(*curr);
                live_note_text_merged(*curr, node, length);
                length += utf16_length(cdata);
                curr->parent()->remove_child(curr);
            }
        }
    }
}`;

if (code.includes(old_fn)) {
    fs.writeFileSync('src/js/DomNodeBindings.cpp', code.replace(old_fn, new_fn));
    console.log("Patched");
} else {
    console.log("Could not find old_fn");
}
