// Phase 1774: scrollIntoView interruption and completion semantics.
// The independent fixture is tests/computed/1774-scroll-into-view-interruption.{html,js}.
// Consecutive scroll events are normalized because this slice retains Phase
// 1373's single queued jump rather than implementing interpolated frames.
TEST(scroll_into_view_interrupts_and_ends) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Phase 1774 scrollIntoView interruption</title><style>html,body{margin:0}::-webkit-scrollbar{width:0;height:0}</style><body></body>
)HTML");
    page.js.eval(R"JS(
var lines = [];
function OUT(s) { lines.push(String(s)); }
var cases = [], pending = [];
function normalized(events) {
 var out = [];
 for (var i=0;i<events.length;i++) {
  if (events[i] === 'scroll' && out[out.length-1] === 'scroll') continue;
  out.push(events[i]);
 }
 return out.join(',');
}
function makeCase(label) {
 var host = document.createElement('div');
 host.innerHTML = '<div id="port" style="width:100px;height:80px;overflow:hidden"><div style="width:400px;height:380px;position:relative"><div id="target" style="position:absolute;left:160px;top:150px;width:30px;height:20px"></div></div></div>';
 document.body.appendChild(host);
 var c = {label:label,host:host,port:host.querySelector('#port'),target:host.querySelector('#target'),events:[],results:[]};
 c.port.addEventListener('scroll',function(){c.events.push('scroll');});
 c.port.addEventListener('scrollend',function(){c.events.push('scrollend');});
 cases.push(c);
 return c;
}
function track(c, promise, label) {
 pending.push(promise.then(function(result){c.results.push(label+':'+result.interrupted);},function(error){c.results.push(label+':rejected');}));
}
var basic = makeCase('basic');
var basicPromise = basic.target.scrollIntoView({behavior:'smooth'});
track(basic,basicPromise,'done');
pending.push(basicPromise.then(function(){basic.events.push('promise');}));
var instantCase = makeCase('instant');
var instantPromise = instantCase.target.scrollIntoView({behavior:'instant'});
track(instantCase,instantPromise,'done');
pending.push(instantPromise.then(function(){instantCase.events.push('promise');}));
var smooth = makeCase('smooth-supersede');
track(smooth,smooth.target.scrollIntoView({behavior:'smooth'}),'first');
track(smooth,smooth.target.scrollIntoView({behavior:'smooth',block:'end'}),'second');
var instantSupersede = makeCase('instant-supersede');
track(instantSupersede,instantSupersede.target.scrollIntoView({behavior:'smooth'}),'first');
track(instantSupersede,instantSupersede.target.scrollIntoView({behavior:'instant',block:'end'}),'second');
var direct = makeCase('direct-setter');
track(direct,direct.target.scrollIntoView({behavior:'smooth'}),'first');
direct.port.scrollTop = 20;
var noChange = makeCase('no-change');
noChange.target.style.left = '20px';
noChange.target.style.top = '20px';
track(noChange,noChange.target.scrollIntoView({behavior:'instant',block:'nearest',inline:'nearest'}),'done');

// A scrollIntoView can own operations on several ancestor ports. Interrupting
// one port must not cancel the others; these cases assert the final positions
// and aggregate results, not Chromium's frame-by-frame smooth-scroll events.
var nestedCases = [];
function makeNested(label) {
 var host = document.createElement('div');
 host.innerHTML = '<div id="outer" style="position:relative;width:200px;height:160px;overflow:hidden"><div style="width:600px;height:600px;position:relative"><div id="inner" style="position:absolute;left:260px;top:240px;width:100px;height:80px;overflow:hidden"><div style="width:400px;height:380px;position:relative"><div id="item" style="position:absolute;left:160px;top:150px;width:30px;height:20px"></div></div></div></div></div>';
 document.body.appendChild(host);
 var c = {label:label,host:host,outer:host.querySelector('#outer'),inner:host.querySelector('#inner'),item:host.querySelector('#item'),results:[]};
 nestedCases.push(c);
 return c;
}
function trackNested(c, promise, label) {
 var index = c.results.push(label+':pending') - 1;
 pending.push(promise.then(function(result){c.results[index]=label+':'+result.interrupted;},function(error){c.results[index]=label+':rejected';}));
}
var nestedInner = makeNested('nested-interrupt-inner');
trackNested(nestedInner,nestedInner.item.scrollIntoView({behavior:'smooth'}),'all');
nestedInner.inner.scrollTop = 20;
var nestedOuter = makeNested('nested-interrupt-outer');
trackNested(nestedOuter,nestedOuter.item.scrollIntoView({behavior:'smooth'}),'all');
nestedOuter.outer.scrollTop = 20;
var nestedNearest = makeNested('nested-nearest-supersede');
trackNested(nestedNearest,nestedNearest.item.scrollIntoView({behavior:'smooth'}),'all');
trackNested(nestedNearest,nestedNearest.item.scrollIntoView({behavior:'smooth',container:'nearest'}),'nearest');
var nestedSameSetter = makeNested('nested-same-setter');
trackNested(nestedSameSetter,nestedSameSetter.item.scrollIntoView({behavior:'smooth'}),'all');
nestedSameSetter.inner.scrollTop = 0;
var nestedSameScrollTo = makeNested('nested-same-scrollTo');
trackNested(nestedSameScrollTo,nestedSameScrollTo.item.scrollIntoView({behavior:'smooth'}),'all');
nestedSameScrollTo.inner.scrollTo(0,0);
Promise.all(pending).then(function(){setTimeout(function(){
 for (var i=0;i<cases.length;i++) {
  var c=cases[i];
  OUT(c.label+' => '+c.port.scrollTop+' | '+normalized(c.events)+' | '+c.results.join(','));
  c.host.remove();
 }
 for (var j=0;j<nestedCases.length;j++) {
  var n=nestedCases[j];
  OUT(n.label+' => '+n.inner.scrollTop+'/'+n.outer.scrollTop+' | '+n.results.join(','));
  n.host.remove();
 }
},20);});
)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(1000));
    const std::string expected = R"EXPECTED(basic => 150 | scroll,promise,scrollend | done:false
instant => 150 | promise,scroll,scrollend | done:false
smooth-supersede => 90 | scroll,scrollend | first:true,second:false
instant-supersede => 90 | scroll,scrollend | first:true,second:false
direct-setter => 20 | scroll,scrollend | first:true
no-change => 0 |  | done:false
nested-interrupt-inner => 20/240 | all:true
nested-interrupt-outer => 150/20 | all:true
nested-nearest-supersede => 150/240 | all:true,nearest:false
nested-same-setter => 0/240 | all:true
nested-same-scrollTo => 0/240 | all:true)EXPECTED";
    assert(page.js.eval("lines.join(String.fromCharCode(10))").to_string() == expected);
}
