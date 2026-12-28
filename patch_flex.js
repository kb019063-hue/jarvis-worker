const fs = require('fs');
let code = fs.readFileSync('src/js/DomStyleBindings.cpp', 'utf8');

const old_flex_number = `bool flex_number(const std::string& part, std::string& word) {
    if (is_plain_number(part)) {
        word = part;
        return true;
    }
    if (litebird::grid_calc_family(part).empty()) return false;`;

const new_flex_number = `bool flex_number(const std::string& part, std::string& word) {
    std::size_t at = 0;
    double number = 0;
    if (parse_css_number(part, at, number) && at == part.size()) {
        if (number < 0) return false;
        word = part;
        return true;
    }
    if (litebird::grid_calc_family(part).empty()) return false;`;

const old_flex_loop = `            for (const auto& part : parts) {
                if (ascii_lower(part) == "none") return false; // "none" stands alone or not at all
                std::string number_word;
                const bool is_number = flex_number(part, number_word);
                if (is_number && grow.empty()) {
                    grow = number_word;
                    continue;
                }
                if (is_number && shrink.empty()) {
                    shrink = number_word;
                    continue;
                }
                if (basis.empty()) {
                    if (is_number) {`;

const new_flex_loop = `            std::size_t index = 0;
            for (const auto& part : parts) {
                if (ascii_lower(part) == "none") return false; // "none" stands alone or not at all
                std::string number_word;
                const bool is_number = flex_number(part, number_word);
                if (is_number && grow.empty()) {
                    grow = number_word;
                    ++index;
                    continue;
                }
                if (is_number && shrink.empty()) {
                    shrink = number_word;
                    ++index;
                    continue;
                }
                if (basis.empty()) {
                    if (parts.size() == 3 && index == 1) return false;
                    if (is_number) {`;

const old_flex_endloop = `                    basis = part; // auto, content, a length, a percentage, a non-static calc(...)
                    continue;
                }
                return false;
            }`;

const new_flex_endloop = `                    basis = part; // auto, content, a length, a percentage, a non-static calc(...)
                    ++index;
                    continue;
                }
                return false;
            }`;

if (code.includes(old_flex_number) && code.includes(old_flex_loop) && code.includes(old_flex_endloop)) {
    code = code.replace(old_flex_number, new_flex_number);
    code = code.replace(old_flex_loop, new_flex_loop);
    code = code.replace(old_flex_endloop, new_flex_endloop);
    fs.writeFileSync('src/js/DomStyleBindings.cpp', code);
    console.log("Patched");
} else {
    console.log("Could not find parts to patch");
}
