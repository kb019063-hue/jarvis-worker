// Phase 1774: the document viewport is a scrollport too. Its events bubble
// from document through window, with document remaining the event target.
TEST(scroll_into_view_viewport_events) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><style>html,body{margin:0}::-webkit-scrollbar{width:0;height:0}</style><body></body>
)HTML");
    page.js.eval(R"JS(
document.body.style.cssText = 'margin:0;width:2600px;height:2600px;position:relative';
var target = document.createElement('div');
target.style.cssText = 'position:absolute;left:1100px;top:1200px;width:30px;height:20px';
document.body.appendChild(target);
var events = [], result = 'pending';
function record(name) {
 return function(event) {
  events.push(name + ':' + (event.target === document ? 'document' : 'other'));
 };
}
document.addEventListener('scroll', record('document:scroll'));
window.addEventListener('scroll', record('window:scroll'));
document.addEventListener('scrollend', record('document:scrollend'));
window.addEventListener('scrollend', record('window:scrollend'));
var promise = target.scrollIntoView({behavior:'instant'});
promise.then(function(value) { result = String(value.interrupted); });
setTimeout(function() {}, 100);
)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(1000));
    // Chromium's viewport Promise reaction can race rendering-step event
    // delivery. Pin the stable event path and result, not that race.
    assert(page.js.eval("events.join(',') + ' | ' + result").to_string() ==
           "document:scroll:document,window:scroll:document,document:scrollend:document,window:scrollend:document | false");
}
