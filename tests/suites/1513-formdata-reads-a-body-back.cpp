// Phase 1513, finding 1513: `Response.prototype.formData()` and
// `Request.prototype.formData()` read a body back — `multipart/form-data` the
// way RFC 7578 writes it and Chromium's `MultipartParser` reads it, and
// `application/x-www-form-urlencoded` through the URL encoding parser. Each
// case is a body and a content type; the line it answers was recorded from
// Chromium 158 with the probes in the phase notes, and this suite was red
// before the reader existed (`formData` was not a method of Response at all).
//
// The last case is a body read once and then read again: the engine's own
// sentence for an unusable body is the one every Body member already answered
// ("Body is unusable: Body has already been read.", where Chromium says "body
// stream already read"), so only the error's name is held here, and the
// wording difference is recorded in the finding.
TEST(form_data_reads_a_body_back) {
    struct Case {
        const char* name;
        const char* expected;
    };
    static const Case kCases[] = {
        {"two-text", "ok [[\"a\",\"string\",\"one\"],[\"b\",\"string\",\"two\"]]"},
        {"two-text-lf", "reject TypeError: Failed to fetch"},
        {"no-close", "reject TypeError: Failed to fetch"},
        {"preamble", "ok [[\"a\",\"string\",\"one\"]]"},
        {"epilogue", "ok [[\"a\",\"string\",\"one\"]]"},
        {"padding-after-boundary", "ok [[\"a\",\"string\",\"x\"]]"},
        {"close-only", "ok []"},
        {"boundary-quoted", "ok [[\"a\",\"string\",\"one\"]]"},
        {"boundary-spaces", "ok [[\"a\",\"string\",\"one\"]]"},
        {"charset-first", "ok [[\"a\",\"string\",\"one\"]]"},
        {"type-uppercase", "ok [[\"a\",\"string\",\"one\"]]"},
        {"header-case", "ok [[\"a\",\"string\",\"x\"]]"},
        {"folded-header", "ok [[\"a\",\"string\",\"x\"]]"},
        {"empty-header-block", "reject TypeError: Failed to fetch"},
        {"ends-in-headers", "reject TypeError: Failed to fetch"},
        {"value-holds-delimiter-prefix", "ok [[\"a\",\"string\",\"--bndx\"],[\"b\",\"string\",\"y\"]]"},
        {"data-ends-with-cr", "ok [[\"a\",\"string\",\"x\\r\"]]"},
        {"crlf-in-value", "ok [[\"a\",\"string\",\"line1\\r\\nline2\"]]"},
        {"duplicate-names", "ok [[\"a\",\"string\",\"one\"],[\"a\",\"string\",\"two\"]]"},
        {"empty-value", "ok [[\"a\",\"string\",\"\"]]"},
        {"nonascii", "ok [[\"caf\303\251\",\"string\",\"na\303\257ve\"],[\"euro\",\"string\",\"\342\202\254\"]]"},
        {"file-type", "ok [[\"f\",\"file\",\"a.txt\",\"text/plain\",5]]"},
        {"file-no-type", "ok [[\"f\",\"file\",\"a.bin\",\"text/plain\",1]]"},
        {"file-empty-type", "ok [[\"f\",\"file\",\"a.bin\",\"\",1]]"},
        {"file-type-uppercase", "ok [[\"f\",\"file\",\"a.txt\",\"TEXT/PLAIN\",1]]"},
        {"file-type-params", "ok [[\"f\",\"file\",\"a.txt\",\"text/plain; charset=utf-8\",1]]"},
        {"file-empty-filename", "ok [[\"f\",\"file\",\"\",\"text/plain\",1]]"},
        {"file-no-decode", "ok [[\"f\",\"file\",\"x.bin\",\"application/octet-stream\",3]]"},
        {"file-name-semicolon", "ok [[\"f\",\"file\",\"a;b.txt\",\"text/plain\",1]]"},
        {"file-name-quote", "ok [[\"f\",\"file\",\"a\\\"b.txt\",\"text/plain\",1]]"},
        {"no-disposition", "reject TypeError: Failed to fetch"},
        {"name-less-part", "reject TypeError: Failed to fetch"},
        {"filename-star-only", "ok [[\"f\",\"string\",\"x\"]]"},
        {"type-mixed-case", "reject TypeError: Failed to fetch"},
        {"text-bad-utf8", "reject TypeError: Failed to fetch"},
        {"text-bom-kept", "ok [[\"a\",\"string\",\"\357\273\277z\"]]"},
        {"text-nul", "ok [[\"a\",\"string\",\"a\\u0000b\"]]"},
        {"urlencoded", "ok [[\"a\",\"string\",\"1\"],[\"b\",\"string\",\"2\"]]"},
        {"urlencoded-repeat", "ok [[\"a\",\"string\",\"1\"],[\"a\",\"string\",\"2\"]]"},
        {"urlencoded-plus", "ok [[\"a b\",\"string\",\"c d\"]]"},
        {"urlencoded-percent", "ok [[\"a\",\"string\",\"\342\202\254\"]]"},
        {"urlencoded-bad-percent", "ok [[\"a\",\"string\",\"\357\277\275\"]]"},
        {"urlencoded-lone-percent", "ok [[\"a\",\"string\",\"%zz\"]]"},
        {"urlencoded-no-value", "ok [[\"a\",\"string\",\"\"],[\"b\",\"string\",\"\"]]"},
        {"urlencoded-empty-pairs", "ok [[\"a\",\"string\",\"1\"]]"},
        {"urlencoded-semicolon", "ok [[\"a\",\"string\",\"1;b=2\"]]"},
        {"urlencoded-charset", "ok [[\"a\",\"string\",\"\357\277\275\"]]"},
        {"urlencoded-bom", "ok [[\"\357\273\277a\",\"string\",\"1\"]]"},
        {"urlencoded-empty", "ok []"},
        {"not-a-type", "reject TypeError: Failed to fetch"},
        {"no-type", "reject TypeError: Failed to fetch"},
        {"no-body-multipart", "reject TypeError: Invalid MIME type"},
        {"no-body-urlencoded", "ok []"},
        {"no-body-plain", "reject TypeError: Invalid MIME type"},
        {"boundary-unclosed-quote", "reject TypeError: Invalid MIME type"},
        {"multipart-no-boundary", "reject TypeError: Invalid MIME type"},
        {"roundtrip", "ok [[\"a\",\"string\",\"one\"],[\"f\",\"file\",\"n.txt\",\"text/x-note\",5]]"},
        {"body-used", "reject TypeError"},
    };
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var results = [];
function OUT(s) { results.push(String(s)); }
var CRLF = '\r\n';
var B = 'bnd';
var CT = 'multipart/form-data; boundary=' + B;
var FORM = 'application/x-www-form-urlencoded';

// parts: an array of [headerLines, bodyText]
function body(parts, boundary, closing, eol) {
  boundary = boundary === undefined ? B : boundary;
  eol = eol || CRLF;
  var text = '';
  for (var i = 0; i < parts.length; i++) {
    text += '--' + boundary + eol;
    for (var h = 0; h < parts[i][0].length; h++) text += parts[i][0][h] + eol;
    text += eol + parts[i][1] + eol;
  }
  if (closing !== false) text += '--' + boundary + '--' + eol;
  return text;
}
// A body as raw bytes, with byte lists spliced in at \u0001 markers.
function bytesOf(text, inserts) {
  var out = [];
  var pieces = text.split('\u0001');
  for (var i = 0; i < pieces.length; i++) {
    for (var j = 0; j < pieces[i].length; j++) out.push(pieces[i].charCodeAt(j) & 0xff);
    if (i < inserts.length) for (var k = 0; k < inserts[i].length; k++) out.push(inserts[i][k]);
  }
  return new Uint8Array(out);
}
function text(name, value) { return [['Content-Disposition: form-data; name="' + name + '"'], value]; }
function file(name, filename, type, value) {
  var headers = ['Content-Disposition: form-data; name="' + name + '"; filename="' + filename + '"'];
  if (type !== null) headers.push('Content-Type: ' + type);
  return [headers, value];
}

var cases = [];
function add(name, bodyValue, contentType) { cases.push([name, bodyValue, contentType]); }

// --- the shape a body has -------------------------------------------------
add('two-text', body([text('a', 'one'), text('b', 'two')]), CT);
add('two-text-lf', body([text('a', 'one')], B, true, '\n'), CT);
add('no-close', body([text('a', 'one')], B, false), CT);
add('preamble', 'preamble\r\n' + body([text('a', 'one')]), CT);
add('epilogue', body([text('a', 'one')], B, false) + '--' + B + '--\r\ntrailing', CT);
add('padding-after-boundary', '--' + B + ' \t\r\nContent-Disposition: form-data; name="a"\r\n\r\nx\r\n--' + B + '--\r\n', CT);
add('close-only', '--' + B + '--', CT);
add('boundary-quoted', body([text('a', 'one')]), 'multipart/form-data; boundary="' + B + '"');
add('boundary-spaces', body([text('a', 'one')]), 'multipart/form-data; boundary= ' + B + ' ');
add('charset-first', body([text('a', 'one')]), 'multipart/form-data; charset=utf-8; boundary=' + B);
add('type-uppercase', body([text('a', 'one')]), 'MULTIPART/FORM-DATA; boundary=' + B);
add('header-case', body([[['content-disposition: form-data; name="a"'], 'x']]), CT);
add('folded-header', body([[['Content-Disposition: form-data;', ' name="a"'], 'x']]), CT);
add('empty-header-block', '--' + B + '\r\n\r\nx\r\n--' + B + '--\r\n', CT);
add('ends-in-headers', '--' + B + '\r\nContent-Disposition: form-data; name="a"\r\n', CT);
add('value-holds-delimiter-prefix', body([text('a', '--' + B + 'x'), text('b', 'y')]), CT);
add('data-ends-with-cr', body([text('a', 'x\r')]), CT);
add('crlf-in-value', body([text('a', 'line1\r\nline2')]), CT);
add('duplicate-names', body([text('a', 'one'), text('a', 'two')]), CT);
add('empty-value', body([text('a', '')]), CT);
add('nonascii', body([text('caf\u00e9', 'na\u00efve'), text('euro', '\u20ac')]), CT);

// --- a part that is a file ------------------------------------------------
add('file-type', body([file('f', 'a.txt', 'text/plain', 'hello')]), CT);
add('file-no-type', body([file('f', 'a.bin', null, 'x')]), CT);
add('file-empty-type', body([[['Content-Disposition: form-data; name="f"; filename="a.bin"', 'Content-Type:'], 'x']]), CT);
add('file-type-uppercase', body([file('f', 'a.txt', 'TEXT/PLAIN', 'x')]), CT);
add('file-type-params', body([file('f', 'a.txt', 'text/plain; charset=utf-8', 'x')]), CT);
add('file-empty-filename', body([file('f', '', 'text/plain', 'x')]), CT);
add('file-no-decode', body([file('f', 'x.bin', 'application/octet-stream', '\u00ff\u0000')]), CT);
add('file-name-semicolon', body([[['Content-Disposition: form-data; name="f"; filename="a;b.txt"'], 'x']]), CT);
add('file-name-quote', body([[['Content-Disposition: form-data; name="f"; filename="a\\"b.txt"'], 'x']]), CT);

// --- a disposition the browser refuses ------------------------------------
add('no-disposition', body([[['Content-Type: text/plain'], 'x']]), CT);
add('name-less-part', body([[['Content-Disposition: form-data'], 'x']]), CT);
add('filename-star-only', body([[['Content-Disposition: form-data; name="f"; filename*=utf-8\'\'a.txt'], 'x']]), CT);
add('type-mixed-case', body([[['Content-Disposition: Form-Data; name="a"'], 'x']]), CT);

// --- the bytes a text part may not have -----------------------------------
add('text-bad-utf8', bytesOf(body([text('a', '\u0001')]), [[0xff, 0xfe]]), CT);
add('text-bom-kept', bytesOf(body([text('a', '\u0001z')]), [[0xef, 0xbb, 0xbf]]), CT);
add('text-nul', bytesOf(body([text('a', 'a\u0001b')]), [[0x00]]), CT);

// --- the content type that is not multipart -------------------------------
add('urlencoded', 'a=1&b=2', FORM);
add('urlencoded-repeat', 'a=1&a=2', FORM);
add('urlencoded-plus', 'a+b=c+d', FORM);
add('urlencoded-percent', 'a=%E2%82%AC', FORM);
add('urlencoded-bad-percent', 'a=%FF', FORM);
add('urlencoded-lone-percent', 'a=%zz', FORM);
add('urlencoded-no-value', 'a&b=', FORM);
add('urlencoded-empty-pairs', '&&a=1&&', FORM);
add('urlencoded-semicolon', 'a=1;b=2', FORM);
add('urlencoded-charset', 'a=%E9', FORM + '; charset=iso-8859-1');
add('urlencoded-bom', bytesOf('\u0001a=1', [[0xef, 0xbb, 0xbf]]), FORM);
add('urlencoded-empty', '', FORM);
add('not-a-type', 'a=1', 'text/plain');
add('no-type', 'a=1', null);
add('no-body-multipart', null, CT);
add('no-body-urlencoded', null, FORM);
add('no-body-plain', null, 'text/plain');
add('boundary-unclosed-quote', body([text('a', 'one')]), 'multipart/form-data; boundary="' + B);
add('multipart-no-boundary', body([text('a', 'one')]), 'multipart/form-data');

function describe(fd) {
  var out = [];
  fd.forEach(function (value, name) {
    if (typeof value === 'string') out.push([name, 'string', value]);
    else out.push([name, 'file', value.name, value.type, value.size]);
  });
  return out;
}
function describe_error(e) { return 'reject ' + e.name + ': ' + e.message; }

function run(i) {
  var c = cases[i];
  var headers = {};
  if (c[2] !== null) headers['content-type'] = c[2];
  var source = new Response(c[1], {headers: headers});
  var p;
  try {
    p = source.formData();
  } catch (e) {
    return Promise.resolve('throw ' + e.name + ': ' + e.message);
  }
  return Promise.resolve(p).then(function (fd) { return 'ok ' + JSON.stringify(describe(fd)); }, describe_error);
}

var chain = Promise.resolve();
for (var i = 0; i < cases.length; i++) {
  (function (index) {
    chain = chain.then(function () {
      return run(index).then(function (line) { OUT(cases[index][0] + '\t' + line); });
    });
  })(i);
}

// A Request whose body is a FormData: the serialiser and the reader, once.
chain = chain.then(function () {
  var form = new FormData();
  form.append('a', 'one');
  form.append('f', new File([new Blob(['bytes'])], 'n.txt', {type: 'text/x-note'}));
  return new Request('https://example.test/p', {method: 'POST', body: form}).formData().then(function (fd) {
    OUT('roundtrip\tok ' + JSON.stringify(describe(fd)));
  }, function (e) { OUT('roundtrip\t' + describe_error(e)); });
});
// A body read once is unusable for the second reader.
chain = chain.then(function () {
  var source = new Response(body([text('a', 'one')]), {headers: {'content-type': CT}});
  return source.text().then(function () {
    return source.formData().then(function (fd) {
      OUT('body-used\tok ' + JSON.stringify(describe(fd)));
    }, function (e) { OUT('body-used\treject ' + e.name); });
  });
});
)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(30));
    const std::string got = js.eval("results.join('\\n')").to_string();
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
        const std::string want = std::string(kCases[i].name) + "\t" + kCases[i].expected;
        if (lines[i] != want) {
            std::fprintf(stderr, "case %zu %s\n  want [%s]\n  got  [%s]\n", i, kCases[i].name,
                         want.c_str(), lines[i].c_str());
        }
        assert(lines[i] == want);
    }
}
