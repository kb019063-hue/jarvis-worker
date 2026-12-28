"""Measure computed background shorthand and longhands in three engines.

Run from the repository root after make diff-computed installs references.

Since Phase 963 a computed `url()` is the absolute address it resolves to, so
the three engines only agree when they read the page from the *same* address.
jsdom and Chromium are handed `ref.PAGE_URL`; the engine is given the page over
a local HTTP server registered at that address, because `--run-script` resolves
against the file it was handed and a `file://` path would answer `file:///...`.
"""
from pathlib import Path
import http.server, socketserver, subprocess, sys, tempfile, threading
sys.path.insert(0,'tools/selectors')
import diff_selectors as ref

# jsdom and Chromium are handed ref.PAGE_URL; the engine reads the page from a
# local address it can resolve against, as the request's own base.
BASE = 'http://example.test/'
styles=['background:url(x.png) red;background-color:blue','background:url(x.png) red;background-color:red','background:url(x.png) red','background:no-repeat url(x.png);background-color:red','background:url(x.png) no-repeat 10px 20px / 30px 40px red;background-color:blue','background:linear-gradient(red, blue) yellow;background-color:green','background:url(x.png),url(y.png) red;background-color:blue','background-color:blue','background:red;background-color:blue','background: url(x.png) transparent;background-color: transparent','background: no-repeat center url(x.png) red;background-color:blue !important','background: url(x.png) red!important;background-color:blue','background: url(x.png) red;background-color:currentcolor;color:green','background-image:url(x.png); background-repeat:no-repeat; background-color:blue','background: url(x.png) red; background-color:blue; background-image:none']
cases=[]
for i,style in enumerate(styles):
 # A <base> of the address the other two engines read the page from, so a
 # computed url() is the same absolute address in all three (Phase 963).
 html='<html><head><base href="'+BASE+'"><style>#x {'+style+'}</style></head><body><div id="x">t</div></body></html>'
 code="function OUT(s) { console.log(s); }\nvar c=getComputedStyle(document.getElementById('x')); ['background','background-color','background-image','background-position','background-repeat','background-size','background-attachment','background-origin','background-clip'].forEach(function(p){ OUT(p+' | hits='+c.getPropertyValue(p)); });"
 cases.append({'name':str(i),'html':html,'code':code})
a=ref.run_jsdom(cases,Path('build/jsdom'),2,40); b=ref.run_chromium(cases,'build/reference',40)


class _SameAddress(http.server.BaseHTTPRequestHandler):
    """The engine's page, served from a local address it can resolve against."""

    def do_GET(self):  # noqa: N802 - the base class's name
        body = self.server.pages.get(self.path)
        if body is None:
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header('Content-Type', 'text/html; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *_args):
        pass


with socketserver.TCPServer(('127.0.0.1', 0), _SameAddress) as server, \
        tempfile.TemporaryDirectory() as tmp:
    server.pages = {}
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_address[1]
    for i, item in enumerate(cases):
        server.pages[f'/case{i}.html'] = item['html'].encode('utf-8')
    server.pages['/x.png'] = b''
    for i, item in enumerate(cases):
        script = Path(tmp) / f'{i}.js'
        script.write_text(item['code'], encoding='utf-8')
        done = subprocess.run(['build/litebird', '--run-script', str(script),
                               f'http://127.0.0.1:{port}/case{i}.html'],
                              capture_output=True, timeout=40)
        _order, answers, _canary = ref.parse_output(done.stdout.decode('utf-8', 'replace'))
        e = ref.Answer(answers=answers, error='')
        print('\n', i, styles[i])
        print('J', a[str(i)].answers, a[str(i)].error)
        print('C', b[str(i)].answers, b[str(i)].error)
        print('E', e.answers, e.error)
    server.shutdown()
