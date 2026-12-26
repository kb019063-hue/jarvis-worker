// Page-controlled attribute fields must not forge a line in a human DOM dump.
TEST(terminal_attribute_line_safety) {
    using namespace litebird;
    auto element = std::make_shared<Element>("p");
    const std::string value = "one\n#document\tforged\x1b";
    element->set_attribute("title", value);
    element->set_attribute("lang", "caf\xc3\xa9");
    std::ostringstream output;
    element->dump(output);
    assert(output.str() == "<p title=\"one\\n#document\\tforged\xef\xbf\xbd\" lang=\"caf\xc3\xa9\" />\n");
    assert(element->get_attribute("title") == value);
}
