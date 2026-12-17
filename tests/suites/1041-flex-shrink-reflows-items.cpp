// CSS Flexbox's negative free space must shrink the items and reflow their
// contents at the assigned size before scrollable overflow is measured.
TEST(flex_shrink_reflows_items_before_scrollable_overflow_is_measured) {
    using namespace litebird;

    struct Page {
        std::shared_ptr<Document> document;
        std::shared_ptr<LayoutBox> root;
    };
    auto build = [](const std::string& html) {
        auto document = HtmlParser::parse(html);
        StyleResolver resolver;
        auto root = LayoutTree::build(document, resolver, 800.0f, 600.0f);
        assert(root);
        return Page{std::move(document), std::move(root)};
    };
    auto find_by_id = [](auto&& self, const std::shared_ptr<LayoutBox>& box,
                         const std::string& id) -> std::shared_ptr<LayoutBox> {
        if (!box) return nullptr;
        if (box->node && box->node->is_element() &&
            box->node->as_element()->get_attribute("id") == id) {
            return box;
        }
        for (const auto& child : box->children) {
            if (auto found = self(self, child, id)) return found;
        }
        return nullptr;
    };
    auto near = [](float got, float want) { return std::abs(got - want) < 0.02f; };
    auto scroll_height = [](const Page& page, const std::string& id) {
        auto element = page.document->get_element_by_id(id);
        assert(element);
        return element->scrollable_overflow_height();
    };
    auto scroll_width = [](const Page& page, const std::string& id) {
        auto element = page.document->get_element_by_id(id);
        assert(element);
        return element->scrollable_overflow_width();
    };

    // One item shrinks from 120px to the 50px definite main size. Its used
    // height and the parent's scrollHeight agree after the layout pass.
    Page one_item = build(R"html(
        <body style="margin:0">
          <div id="parent" style="display:flex;flex-direction:column;width:100px;height:50px;overflow:hidden">
            <div id="item" style="width:30px;height:120px"></div>
          </div>
        </body>
    )html");
    const auto one_parent = find_by_id(find_by_id, one_item.root, "parent");
    const auto one_child = find_by_id(find_by_id, one_item.root, "item");
    assert(one_parent && one_child);
    assert(near(one_child->dimensions.border_box().height, 50.0f));
    assert(near(scroll_height(one_item, "parent"), 50.0f));

    // A percentage-height descendant depends on the flexed item's new definite
    // height, so the content reflow must still run for this case (50% of 50).
    Page percentage_child = build(R"html(
        <body style="margin:0">
          <div id="parent" style="display:flex;flex-direction:column;width:100px;height:50px;overflow:hidden">
            <div id="item" style="width:30px;height:120px"><div id="child" style="height:50%"></div></div>
          </div>
        </body>
    )html");
    const auto percentage_item = find_by_id(find_by_id, percentage_child.root, "item");
    const auto percentage_box = find_by_id(find_by_id, percentage_child.root, "child");
    assert(percentage_item && percentage_box);
    assert(near(percentage_item->dimensions.border_box().height, 50.0f));
    assert(near(percentage_box->dimensions.border_box().height, 25.0f));

    // Margins are not shrinkable flex space: two 30px items with 10px margins
    // each take 5px of content height apiece in a 50px column.
    Page margins = build(R"html(
        <body style="margin:0">
          <div id="parent" style="display:flex;flex-direction:column;width:100px;height:50px;overflow:hidden">
            <div id="first" style="width:30px;height:30px;margin:10px"></div>
            <div id="second" style="width:30px;height:30px;margin:10px"></div>
          </div>
        </body>
    )html");
    const auto first = find_by_id(find_by_id, margins.root, "first");
    const auto second = find_by_id(find_by_id, margins.root, "second");
    assert(first && second);
    assert(near(first->dimensions.content.height, 5.0f));
    assert(near(second->dimensions.content.height, 5.0f));
    assert(near(scroll_height(margins, "parent"), 50.0f));

    // A table flex item is laid out again at the final height. Otherwise its
    // hypothetical 80px table box survives the 50px flex allocation and
    // incorrectly extends the parent's scrollHeight.
    Page column_table = build(R"html(
        <body style="margin:0">
          <div id="parent" style="display:flex;flex-direction:column;width:100px;height:50px;overflow:hidden">
            <table id="table" style="border-spacing:0;width:150px;height:80px"><tr><td style="padding:0"></td></tr></table>
          </div>
        </body>
    )html");
    const auto column_table_box = find_by_id(find_by_id, column_table.root, "table");
    assert(column_table_box);
    assert(near(column_table_box->dimensions.border_box().height, 50.0f));
    assert(near(scroll_height(column_table, "parent"), 50.0f));
    assert(near(scroll_width(column_table, "parent"), 150.0f));

    // A row flex item has the same requirement on the inline axis: table,
    // row and cell boxes must all use the final 100px width, not retain the
    // 150px widths from the first layout pass.
    Page row_table = build(R"html(
        <body style="margin:0">
          <div id="parent" style="display:flex;width:100px;height:50px;overflow:hidden">
            <table id="table" style="border-spacing:0;width:150px;height:80px"><tr id="row"><td id="cell" style="padding:0"></td></tr></table>
          </div>
        </body>
    )html");
    const auto row_table_box = find_by_id(find_by_id, row_table.root, "table");
    const auto row_box = find_by_id(find_by_id, row_table.root, "row");
    const auto cell_box = find_by_id(find_by_id, row_table.root, "cell");
    assert(row_table_box && row_box && cell_box);
    assert(near(row_table_box->dimensions.border_box().width, 100.0f));
    assert(near(row_box->dimensions.border_box().width, 100.0f));
    assert(near(cell_box->dimensions.border_box().width, 100.0f));
    assert(near(scroll_width(row_table, "parent"), 100.0f));
}
