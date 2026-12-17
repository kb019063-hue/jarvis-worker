function OUT(s) { console.log(s); }
function ask(k, f) {
  try { OUT(k + ' => ' + JSON.stringify(f())); }
  catch (e) { OUT(k + ' => THROW ' + e.name); }
}

// 1 & 2. Basic removed frame: document, element, window, prototypes, methods
var f1 = document.createElement('iframe');
document.body.appendChild(f1);
var fd = f1.contentDocument;
var fw = f1.contentWindow;
var fe = fd.createElement('div');
fe.id = 'kept';
fe.setAttribute('data-k', 'v');
fd.body.appendChild(fe);

var logEvents = [];
fe.addEventListener('ping', function() { logEvents.push('fe'); });
fd.addEventListener('ping', function() { logEvents.push('fd'); });
fw.addEventListener('ping', function() { logEvents.push('fw'); });

var timerFiredBefore = false;
var timerFiredAfter = false;
var microtaskFired = false;
fw.setTimeout(function() { timerFiredBefore = true; }, 0);

f1.remove();

fw.setTimeout(function() { timerFiredAfter = true; }, 0);
fw.queueMicrotask(function() { microtaskFired = true; });

ask('1. f1.contentDocument', function() { return f1.contentDocument; });
ask('1. f1.contentWindow', function() { return f1.contentWindow; });
ask('1. fd.defaultView', function() { return fd.defaultView; });
ask('1. fd.location', function() { return fd.location; });
ask('1. fd.body tag', function() { return fd.body && fd.body.tagName; });
ask('1. fd.head tag', function() { return fd.head && fd.head.tagName; });
ask('1. fd.documentElement tag', function() { return fd.documentElement && fd.documentElement.tagName; });
ask('1. fd.URL', function() { return fd.URL; });
ask('1. fd.hasFocus()', function() { return fd.hasFocus(); });
ask('1. fd.hidden', function() { return fd.hidden; });
ask('1. fd.visibilityState', function() { return fd.visibilityState; });
ask('1. fd.getElementById', function() { return fd.getElementById('kept') === fe; });
ask('1. fd.querySelector', function() { return fd.querySelector('#kept') === fe; });
ask('1. fd.createElement owner', function() { return fd.createElement('span').ownerDocument === fd; });
ask('1. fe.ownerDocument === fd', function() { return fe.ownerDocument === fd; });
ask('1. fe.isConnected (still in fd)', function() { return fe.isConnected; });
ask('1. fe.getAttribute', function() { return fe.getAttribute('data-k'); });

ask('2. fw.closed', function() { return fw.closed; });
ask('2. fw.window === fw', function() { return fw.window === fw; });
ask('2. fw.self === fw', function() { return fw.self === fw; });
ask('2. fw.frames === fw', function() { return fw.frames === fw; });
ask('2. fw.parent', function() { return fw.parent; });
ask('2. fw.top', function() { return fw.top; });
ask('2. fw.frameElement', function() { return fw.frameElement; });
ask('2. fw.length', function() { return fw.length; });
ask('2. fw.document === fd', function() { return fw.document === fd; });
ask('2. fw.location href', function() { return fw.location && fw.location.href; });
ask('2. fw.navigator ok', function() { return typeof fw.navigator === 'object' && fw.navigator !== null; });
ask('2. fw.DOMException ok', function() {
  var ex = new fw.DOMException('m', 'InvalidStateError');
  return ex instanceof fw.DOMException && ex.name === 'InvalidStateError';
});

// Event bubbling on fe -> fd -> fw?
fe.dispatchEvent(new Event('ping', { bubbles: true }));
ask('5. bubble targets after remove', function() { return logEvents.join(','); });

var winDirect = 0;
fw.addEventListener('direct', function() { winDirect++; });
fw.dispatchEvent(new Event('direct'));
ask('5. fw direct dispatch', function() { return winDirect; });

// 3. Re-inserting f1 into document.body
document.body.appendChild(f1);
var fw2 = f1.contentWindow;
var fd2 = f1.contentDocument;
ask('3. reinsert new window', function() { return fw2 !== null && fw2 !== fw; });
ask('3. reinsert new doc', function() { return fd2 !== null && fd2 !== fd; });
ask('3. old fw.closed still true', function() { return fw.closed; });
ask('3. old fw.parent still null', function() { return fw.parent; });
ask('3. old fw.top still null', function() { return fw.top; });
ask('3. old fw.frameElement still null', function() { return fw.frameElement; });
ask('3. old fd.defaultView still null', function() { return fd.defaultView; });
ask('3. old fe.ownerDocument === fd', function() { return fe.ownerDocument === fd; });
ask('3. new fw2.closed', function() { return fw2.closed; });
ask('3. new fw2.parent === window', function() { return fw2.parent === window; });
ask('3. new fw2.frameElement === f1', function() { return fw2.frameElement === f1; });
ask('3. new fd2.defaultView === fw2', function() { return fd2.defaultView === fw2; });
f1.remove();

// 4. Nested frames: outer -> inner, then outer.remove()
var outer = document.createElement('iframe');
document.body.appendChild(outer);
var outerDoc = outer.contentDocument;
var outerWin = outer.contentWindow;
var inner = outerDoc.createElement('iframe');
outerDoc.body.appendChild(inner);
var innerDoc = inner.contentDocument;
var innerWin = inner.contentWindow;
var innerEl = innerDoc.createElement('p');
innerDoc.body.appendChild(innerEl);

ask('4. before remove outerWin.length', function() { return outerWin.length; });
ask('4. before remove innerWin.top === window', function() { return innerWin.top === window; });
outer.remove();
ask('4. after outer.remove inner.isConnected', function() { return inner.isConnected; });
ask('4. after outer.remove inner.contentWindow', function() { return inner.contentWindow; });
ask('4. after outer.remove inner.contentDocument', function() { return inner.contentDocument; });
ask('4. after outer.remove outerWin.length', function() { return outerWin.length; });
ask('4. after outer.remove innerDoc.defaultView', function() { return innerDoc.defaultView; });
ask('4. after outer.remove innerDoc.location', function() { return innerDoc.location; });
ask('4. after outer.remove innerDoc.body tag', function() { return innerDoc.body && innerDoc.body.tagName; });
ask('4. after outer.remove innerEl.ownerDocument === innerDoc', function() { return innerEl.ownerDocument === innerDoc; });
ask('4. after outer.remove innerWin.closed', function() { return innerWin.closed; });
ask('4. after outer.remove innerWin.parent', function() { return innerWin.parent; });
ask('4. after outer.remove innerWin.top', function() { return innerWin.top; });
ask('4. after outer.remove innerWin.frameElement', function() { return innerWin.frameElement; });

// 6 & 7. Async check: timers in removed frame + srcdoc navigation
var navFrame = document.createElement('iframe');
navFrame.srcdoc = '<div id="n1">one</div>';
document.body.appendChild(navFrame);
var navInitDoc = navFrame.contentDocument;
var navInitEl = navInitDoc.createElement('em');
navInitDoc.body.appendChild(navInitEl);
var navWin = navFrame.contentWindow;

navFrame.onload = function() {
  var navDoc1 = navFrame.contentDocument;
  var navEl1 = navDoc1.getElementById('n1');
  ask('7. after load1 initDoc !== navDoc1', function() { return navInitDoc !== navDoc1; });
  ask('7. after load1 initDoc.defaultView', function() { return navInitDoc.defaultView; });
  ask('7. after load1 initDoc.location', function() { return navInitDoc.location; });
  ask('7. after load1 initDoc.body tag', function() { return navInitDoc.body && navInitDoc.body.tagName; });
  ask('7. after load1 initEl.ownerDocument === initDoc', function() { return navInitEl.ownerDocument === navInitDoc; });
  ask('7. after load1 contentWindow === navWin', function() { return navFrame.contentWindow === navWin; });

  navFrame.onload = function() {
    var navDoc2 = navFrame.contentDocument;
    ask('7. after load2 navDoc1 !== navDoc2', function() { return navDoc1 !== navDoc2; });
    ask('7. after load2 navDoc1.defaultView', function() { return navDoc1.defaultView; });
    ask('7. after load2 navDoc1.location', function() { return navDoc1.location; });
    ask('7. after load2 navDoc1.body tag', function() { return navDoc1.body && navDoc1.body.tagName; });
    ask('7. after load2 navEl1.ownerDocument === navDoc1', function() { return navEl1.ownerDocument === navDoc1; });
    ask('7. after load2 navDoc1.createElement owner', function() { return navDoc1.createElement('b').ownerDocument === navDoc1; });
    ask('7. after load2 contentWindow === navWin', function() { return navFrame.contentWindow === navWin; });

    setTimeout(function() {
      ask('6. timerFiredBefore', function() { return timerFiredBefore; });
      ask('6. timerFiredAfter', function() { return timerFiredAfter; });
      ask('6. microtaskFired', function() { return microtaskFired; });
    }, 30);
  };
  navFrame.srcdoc = '<div id="n2">two</div>';
};
