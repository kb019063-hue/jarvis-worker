function OUT(s) { console.log(s); }
// Phase 1296: one declaration collection or computed pair per answer.
// Keep priority cases visible even when the two references disagree on order.
var inputs = {
  alias: 'word-wrap:break-word;',
  canonical: 'overflow-wrap:anywhere;',
  mixed: 'overflow-wrap:normal; color:red; word-wrap:break-word; height:20px;',
  reversed: 'word-wrap:break-word; color:red; overflow-wrap:anywhere; height:20px;',
  identical: 'word-wrap:normal; color:red; overflow-wrap:normal;',
  uppercase: 'WORD-WRAP:BREAK-WORD;',
  invalid: 'overflow-wrap:anywhere; word-wrap:banana;',
  earlierImportant: 'word-wrap:break-word !important; overflow-wrap:anywhere;',
  laterImportant: 'overflow-wrap:normal; word-wrap:break-word !important;',
  equalImportant: 'word-wrap:normal !important; overflow-wrap:anywhere !important;',
  pending: 'word-wrap:var(--wrap);',
  custom: '--word-wrap:one; --overflow-wrap:two; word-wrap:break-word;'
};
function snapshot(s) {
  var names = [];
  for (var i = 0; i < s.length; i++) names.push(s.item(i));
  return [names.join(','), s.cssText, s.getPropertyValue('word-wrap'),
    s.getPropertyValue('overflow-wrap'), s.wordWrap, s.overflowWrap,
    s.getPropertyPriority('word-wrap'), s.getPropertyPriority('overflow-wrap')].join(' / ');
}
for (var label in inputs) {
  for (var index = 0; index < 3; index++) {
    var door = ['cssText', 'attribute', 'rule'][index];
    var e = document.createElement('div'), s = e.style, sheetHost = null;
    if (door === 'cssText') s.cssText = inputs[label];
    else if (door === 'attribute') e.setAttribute('style', inputs[label]);
    else {
      sheetHost = document.createElement('style');
      sheetHost.textContent = '.x {' + inputs[label] + '}';
      document.head.appendChild(sheetHost); s = sheetHost.sheet.cssRules[0].style;
    }
    OUT(label + ':' + door + ' => ' + snapshot(s));
    if (sheetHost) sheetHost.remove();
  }
}
var writes = {
  setAlias: function(s) { s.setProperty('word-wrap', 'break-word'); },
  setCanonical: function(s) { s.setProperty('overflow-wrap', 'anywhere'); },
  idlAlias: function(s) { s.wordWrap = 'break-word'; },
  idlCanonical: function(s) { s.overflowWrap = 'anywhere'; },
  dashedAlias: function(s) { s['word-wrap'] = 'break-word'; },
  invalidAlias: function(s) { s.setProperty('word-wrap', 'banana'); },
  invalidIdlAlias: function(s) { s.wordWrap = 'banana'; },
  priorityAlias: function(s) { s.setProperty('word-wrap', 'break-word', 'important'); },
  emptyAlias: function(s) { s.setProperty('word-wrap', ''); }
};
for (var seedIndex = 0; seedIndex < 2; seedIndex++) {
  for (var write in writes) {
    var target = document.createElement('div').style;
    target.cssText = (seedIndex ? 'word-wrap:normal;' : 'overflow-wrap:normal;') + 'color:red;';
    writes[write](target);
    OUT('script:' + seedIndex + ':' + write + ' => ' + snapshot(target));
  }
}
for (var removeIndex = 0; removeIndex < 2; removeIndex++) {
  for (var seed = 0; seed < 2; seed++) {
    var removable = document.createElement('div').style;
    removable.cssText = (seed ? 'word-wrap:break-word;' : 'overflow-wrap:break-word;') + 'color:red;';
    var removed = removable.removeProperty(removeIndex ? 'word-wrap' : 'overflow-wrap');
    OUT('remove:' + seed + ':' + removeIndex + ' => ' + removed + ' / ' + snapshot(removable));
  }
}
var controls = document.createElement('div').style;
controls.cssText = 'word-break:break-all; --word-wrap:one; --Word-wrap:two; -webkit-text-fill-color:red;';
OUT('control:distinct => ' + snapshot(controls));
var ruleHost = document.createElement('style');
ruleHost.textContent = '.x {word-wrap:normal; color:red;}'; document.head.appendChild(ruleHost);
var ruleStyle = ruleHost.sheet.cssRules[0].style;
ruleStyle.overflowWrap = 'anywhere'; OUT('rule:script => ' + snapshot(ruleStyle));
ruleStyle.cssText = 'word-wrap:normal; color:red; overflow-wrap:break-word;';
OUT('rule:reparse => ' + snapshot(ruleStyle));
ruleHost.remove();
function computedPair(element) {
  var computed = getComputedStyle(element);
  return [computed.getPropertyValue('word-wrap'), computed.getPropertyValue('overflow-wrap'),
    computed.wordWrap, computed.overflowWrap].join(' / ');
}
var computedInputs = {
  initial: '', alias: 'word-wrap:break-word;', canonical: 'overflow-wrap:anywhere;',
  mixed: 'overflow-wrap:normal; word-wrap:break-word;',
  reversed: 'word-wrap:break-word; overflow-wrap:anywhere;',
  important: 'word-wrap:break-word !important; overflow-wrap:anywhere;',
  importantReversed: 'overflow-wrap:anywhere !important; word-wrap:break-word;'
};
for (var computedLabel in computedInputs) {
  var child = document.createElement('div'); child.className = 'alias-target';
  document.body.appendChild(child);
  child.style.cssText = computedInputs[computedLabel];
  OUT('computed:inline:' + computedLabel + ' => ' + computedPair(child));
  child.style.cssText = '';
  var computedHost = document.createElement('style');
  computedHost.textContent = '.alias-target {' + computedInputs[computedLabel] + '}';
  document.head.appendChild(computedHost);
  OUT('computed:rule:' + computedLabel + ' => ' + computedPair(child));
  computedHost.remove(); child.remove();
}
var parent = document.createElement('div'), inherited = document.createElement('span');
parent.style.wordWrap = 'break-word'; parent.appendChild(inherited); document.body.appendChild(parent);
OUT('computed:inherited => ' + computedPair(inherited));
inherited.style.overflowWrap = 'anywhere'; OUT('computed:overridden => ' + computedPair(inherited));
parent.remove();
