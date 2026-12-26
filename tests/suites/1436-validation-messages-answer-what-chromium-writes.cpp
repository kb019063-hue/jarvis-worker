// Phase 1436, finding 1436: the sentence a control answers, word for word as
// Chromium 158 words it. Each case is one control built from markup, its
// validationMessage read back, and the two joined in order; the expected text
// below was recorded from Chromium with the probe in the phase notes, and this
// suite was red before the FormState rewrite (the engine said "Please enter a
// value of the right kind.", "The value is too small." and friends).
TEST(validation_message_answers_what_chromium_writes) {
    struct Case {
        const char* name;
        const char* message;
    };
    static const Case kCases[] = {
        {"vm-file", "Please select a file."},
        {"vm-file-multi", "Please select one or more files."},
        {"vm-checkbox", "Please check this box if you want to proceed."},
        {"vm-radio", "Please select one of these options."},
        {"vm-select", "Please select an item in the list."},
        {"vm-text", "Please fill out this field."},
        {"vm-textarea", "Please fill out this field."},
        {"url", "Please enter a URL."},
        {"email-no-at", "Please include an '@' in the email address. 'nope' is missing an '@'."},
        {"email-empty-local", "Please enter a part followed by '@'. '@b' is incomplete."},
        {"email-empty-domain", "Please enter a part following '@'. 'a@' is incomplete."},
        {"email-local-symbol", "A part followed by '@' should not contain the symbol ' '."},
        {"email-domain-symbol", "A part following '@' should not contain the symbol '_'."},
        {"email-dots", "'.' is used at a wrong position in 'b..c'."},
        {"email-hyphen", "Please enter an email address."},
        {"email-long-label", "Please enter an email address."},
        {"email-punycode", "Please enter a part followed by '@'. '@\303\274' is incomplete."},
        {"email-punycode-dots", "'.' is used at a wrong position in '.\303\274'."},
        {"multi-no-at", "Please include an '@' in the email address. 'c' is missing an '@'."},
        {"multi-empty", "Please enter a non-empty email address."},
        {"multi-generic", "Please enter a comma separated list of email addresses."},
        {"number-exponent", "Value must be greater than or equal to 1e+3."},
        {"number-plain", "Value must be greater than or equal to 1000."},
        {"number-small-exponent", "Value must be greater than or equal to 1e-7."},
        {"number-fraction", "Value must be greater than or equal to 0.000001."},
        {"number-mantissa", "Value must be greater than or equal to 12345.6."},
        {"number-long", "Value must be greater than or equal to 1.23456789012346e+15."},
        {"number-maximum", "Value must be less than or equal to 1e+3."},
        {"number-one-bound", "Value must be 1.7976931348623157e+308."},
        {"number-crossed", "Minimum value (10) must be less than the maximum value (1)."},
        {"step-two", ""},
        {"step-negative", ""},
        {"step-tenth", ""},
        {"step-from-base", "Please enter a valid value. The two nearest valid values are 0.1 and 2.1."},
        {"step-at-limit", ""},
        {"date-minimum", "Value must be 01/09/2020 or later."},
        {"date-maximum", "Value must be 01/09/2020 or earlier."},
        {"date-step", ""},
        {"date-one-bound", "Value must be 01/01/0001."},
        {"date-crossed", "Minimum date (01/01/2020) must come before Maximum date (01/01/2019)."},
        {"time-minimum", "Value must be 9:00\342\200\257AM or later."},
        {"time-seconds", "Value must be 12:00:30\342\200\257PM or later."},
        {"time-milliseconds", "Value must be 11:59:59.999\342\200\257PM."},
        {"time-step", "Please enter a valid value. The two nearest valid values are 10:00:00\342\200\257AM and 10:01:30\342\200\257AM."},
        {"time-crossed", "Value must be between 10:00\342\200\257PM and 2:00\342\200\257AM."},
        {"time-crossed-past", "Value must be 2:00\342\200\257AM or earlier."},
        {"month-minimum", "Value must be February 2020 or later."},
        {"week-minimum", "Value must be Week 02, 2020 or later."},
        {"week-step", ""},
        {"datetime-minimum", "Value must be 01/02/2020, 9:30\342\200\257AM or later."},
        {"pattern", "Please match the requested format."},
        {"custom", "mine"},
    };
    TestPage page;
    JsInterpreter& js = page.js;
    const std::string got = js.eval(R"JS(
function build() {
  var out = [];
  var box = document.createElement('div');
  document.body.appendChild(box);
  var cases = [
    ["vm-file", "<input type=\"file\" required>"],
    ["vm-file-multi", "<input type=\"file\" required multiple>"],
    ["vm-checkbox", "<input type=\"checkbox\" required>"],
    ["vm-radio", "<input type=\"radio\" name=\"r\" required>"],
    ["vm-select", "<select required><option value=\"\">--</option><option value=\"a\">A</option></select>"],
    ["vm-text", "<input type=\"text\" required>"],
    ["vm-textarea", "<textarea required></textarea>"],
    ["url", "<input type=\"url\" value=\"http://\">"],
    ["email-no-at", "<input type=\"email\" value=\"nope\">"],
    ["email-empty-local", "<input type=\"email\" value=\"@b\">"],
    ["email-empty-domain", "<input type=\"email\" value=\"a@\">"],
    ["email-local-symbol", "<input type=\"email\" value=\"a b@c\">"],
    ["email-domain-symbol", "<input type=\"email\" value=\"a@b_c\">"],
    ["email-dots", "<input type=\"email\" value=\"a@b..c\">"],
    ["email-hyphen", "<input type=\"email\" value=\"a@-b\">"],
    ["email-long-label", "<input type=\"email\" value=\"a@xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\">"],
    ["email-punycode", "<input type=\"email\" value=\"@xn--tda\">"],
    ["email-punycode-dots", "<input type=\"email\" value=\"a@.xn--tda\">"],
    ["multi-no-at", "<input type=\"email\" multiple value=\"a@b,c\">"],
    ["multi-empty", "<input type=\"email\" multiple value=\"a@b,\">"],
    ["multi-generic", "<input type=\"email\" multiple value=\"a@b,a@-b\">"],
    ["number-exponent", "<input type=\"number\" min=\"1e3\" value=\"0\">"],
    ["number-plain", "<input type=\"number\" min=\"1000\" value=\"0\">"],
    ["number-small-exponent", "<input type=\"number\" min=\"1e-7\" value=\"0\">"],
    ["number-fraction", "<input type=\"number\" min=\"0.000001\" value=\"0\">"],
    ["number-mantissa", "<input type=\"number\" min=\"123.456e2\" value=\"0\">"],
    ["number-long", "<input type=\"number\" min=\"1234567890123456.78\" value=\"0\">"],
    ["number-maximum", "<input type=\"number\" max=\"1e3\" value=\"5000\">"],
    ["number-one-bound", "<input type=\"number\" min=\"1.7976931348623157e308\" value=\"0\">"],
    ["number-crossed", "<input type=\"number\" min=\"10\" max=\"1\" value=\"5\">"],
    ["step-two", "<input type=\"number\" step=\"2\" value=\"3\">"],
    ["step-negative", "<input type=\"number\" step=\"2\" value=\"-2.5\">"],
    ["step-tenth", "<input type=\"number\" step=\"0.1\" value=\"1e-6\">"],
    ["step-from-base", "<input type=\"number\" step=\"2\" min=\"0.1\" value=\"0.15\">"],
    ["step-at-limit", "<input type=\"number\" step=\"3\" max=\"10\" value=\"9\">"],
    ["date-minimum", "<input type=\"date\" min=\"2020-01-09\" value=\"2020-01-01\">"],
    ["date-maximum", "<input type=\"date\" max=\"2020-01-09\" value=\"2020-03-01\">"],
    ["date-step", "<input type=\"date\" step=\"86400\" value=\"2020-01-03\">"],
    ["date-one-bound", "<input type=\"date\" max=\"0001-01-01\" value=\"2020-01-01\">"],
    ["date-crossed", "<input type=\"date\" min=\"2020-01-01\" max=\"2019-01-01\" value=\"2019-06-01\">"],
    ["time-minimum", "<input type=\"time\" min=\"09:00\" value=\"08:00\">"],
    ["time-seconds", "<input type=\"time\" min=\"12:00:30\" value=\"10:00\">"],
    ["time-milliseconds", "<input type=\"time\" min=\"23:59:59.999\" value=\"10:00\">"],
    ["time-step", "<input type=\"time\" min=\"10:00\" step=\"90\" value=\"10:00:30\">"],
    ["time-crossed", "<input type=\"time\" min=\"22:00\" max=\"02:00\" value=\"12:00\">"],
    ["time-crossed-past", "<input type=\"time\" min=\"22:00\" max=\"02:00\" value=\"23:00\">"],
    ["month-minimum", "<input type=\"month\" min=\"2020-02\" value=\"2020-01\">"],
    ["week-minimum", "<input type=\"week\" min=\"2020-W02\" value=\"2020-W01\">"],
    ["week-step", "<input type=\"week\" step=\"1.5\" value=\"2020-W03\">"],
    ["datetime-minimum", "<input type=\"datetime-local\" min=\"2020-01-02T09:30\" value=\"2020-01-02T08:00\">"],
    ["pattern", "<input type=\"text\" pattern=\"[0-9]+\" value=\"abc\">"],
    ["custom", "<input type=\"text\" required>"],
  ];
  for (var i = 0; i < cases.length; i++) {
    box.innerHTML = cases[i][1];
    var el = box.firstElementChild;
    if (cases[i][0] === 'custom') el.setCustomValidity('mine');
    out.push(cases[i][0] + '=' + el.validationMessage);
  }
  return out.join('\n');
}
build()
)JS").to_string();
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= got.size()) {
        const std::size_t end = got.find('\n', start);
        lines.push_back(got.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    assert(lines.size() == sizeof(kCases) / sizeof(kCases[0]));
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string want = std::string(kCases[i].name) + "=" + kCases[i].message;
        if (lines[i] != want) {
            std::fprintf(stderr, "case %zu %s\n  want [%s]\n  got  [%s]\n", i, kCases[i].name,
                         want.c_str(), lines[i].c_str());
        }
        assert(lines[i] == want);
    }
}
