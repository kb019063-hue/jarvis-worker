// Phase 709, finding 709: the HTML table UA rule supplies 2px of spacing,
// including between the table edge and the row grid.
TEST(table_ua_border_spacing_positions_rows_and_cells) {
    using namespace litebird;

    auto doc = HtmlParser::parse(R"HTML(
        <!doctype html>
        <html><head><style>
            html, body { margin: 0; padding: 0; }
            table { table-layout: fixed; width: 300px; border-collapse: separate; }
            td { height: 20px; padding: 0; }
        </style></head><body>
            <table id="t"><tbody id="g"><tr id="r">
                <td id="a" style="width:100px"></td><td id="b"></td>
            </tr></tbody></table>
        </body></html>
    )HTML");
    auto resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);

    auto find_by_id = [&](const std::string& id) -> const LayoutBox* {
        std::function<const LayoutBox*(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& box) -> const LayoutBox* {
                if (!box) return nullptr;
                if (box->node && box->node->is_element() &&
                    box->node->as_element()->get_attribute("id") == id) {
                    return box.get();
                }
                for (const auto& child : box->children) {
                    if (const auto* found = walk(child)) return found;
                }
                return nullptr;
            };
        return walk(root);
    };
    auto near = [](float actual, float expected) {
        return std::fabs(actual - expected) < 0.05f;
    };

    const auto* table = find_by_id("t");
    const auto* group = find_by_id("g");
    const auto* row = find_by_id("r");
    const auto* first = find_by_id("a");
    const auto* second = find_by_id("b");
    assert(table && group && row && first && second);

    // The table retains its 300px content width. The rows occupy the grid
    // inside the two 2px outer spacings; cells also retain the inner gap.
    assert(near(table->dimensions.content.x, 0.0f));
    assert(near(table->dimensions.content.width, 300.0f));
    assert(near(group->dimensions.content.x, 2.0f));
    assert(near(group->dimensions.content.width, 296.0f));
    assert(near(row->dimensions.content.x, 2.0f));
    assert(near(row->dimensions.content.y, 2.0f));
    assert(near(row->dimensions.content.width, 296.0f));
    assert(near(first->dimensions.content.x, 2.0f));
    assert(near(first->dimensions.content.width, 100.0f));
    assert(near(second->dimensions.content.x, 104.0f));
    assert(near(second->dimensions.content.width, 194.0f));
}
