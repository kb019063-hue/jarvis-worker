function OUT(s) { console.log(s); }
// Phase 1278: each snapshot is one declaration collection, never a group of
// unrelated cases. Include the known priority/alias/pending-value boundaries.
var inputs = {
  "normal": "width:10px; color:red; width:30px; height:20px;",
  "identical": "width:10px; color:red; width:10px; height:20px;",
  "lower-loses": "width:10px !important; color:red; width:30px; height:20px;",
  "higher-wins": "width:10px; color:red; width:30px !important; height:20px;",
  "important-duplicate": "width:10px !important; color:red; width:30px !important; height:20px;",
  "priority-order": "width:10px !important; color:red; height:20px !important;",
  "invalid-later": "width:10px; color:red; width:banana; height:20px;",
  "multi": "width:10px; color:red; height:20px; width:30px; color:blue;",
  "custom": "--x:one; color:red; --x:two; height:20px;",
  "alias": "overflow-wrap:normal; color:red; word-wrap:break-word; height:20px;",
  "sh-after": "margin-top:1px; color:red; margin:2px; height:20px;",
  "lh-after": "margin:1px; color:red; margin-top:2px; height:20px;",
  "sh-duplicate": "margin:1px; color:red; margin:2px; height:20px;",
  "sh-identical": "margin:1px; color:red; margin:1px; height:20px;",
  "sh-loses": "margin:1px !important; color:red; margin:2px; height:20px;",
  "sh-partial-loses": "margin-top:1px !important; color:red; margin:2px; height:20px;",
  "lh-loses": "margin:1px !important; color:red; margin-top:2px; height:20px;",
  "lh-wins": "margin:1px; color:red; margin-top:2px !important; height:20px;",
  "sh-wins": "margin-top:1px; color:red; margin:2px !important; height:20px;",
  "custom-loses": "--x:one !important; color:red; --x:two; height:20px;",
  "logical": "margin-left:1px; color:red; margin-inline-start:2px; margin-left:3px;",
  "pending": "margin:var(--a); color:red; margin:var(--b); height:20px;"
};
function snapshot(style) {
  var names = [];
  for (var i = 0; i < style.length; i++) names.push(style.item(i));
  return names.join(',') + ' / ' + style.cssText;
}
for (var label in inputs) {
  for (var doorIndex = 0; doorIndex < 3; doorIndex++) {
    var door = ['cssText', 'attribute', 'rule'][doorIndex];
    var element = document.createElement('div'), style = element.style, host = null;
    if (door === 'cssText') style.cssText = inputs[label];
    else if (door === 'attribute') element.setAttribute('style', inputs[label]);
    else {
      host = document.createElement('style'); host.textContent = '.x {' + inputs[label] + '}';
      document.head.appendChild(host); style = host.sheet.cssRules[0].style;
    }
    OUT(label + ':' + door + ' => ' + snapshot(style));
    if (host) host.remove();
  }
}
var scriptStyle = document.createElement('div').style;
scriptStyle.cssText = 'width:10px; color:red; height:20px;';
scriptStyle.setProperty('width', '30px'); scriptStyle.color = 'blue';
OUT('script:replace => ' + snapshot(scriptStyle));
scriptStyle.cssText = 'width:10px !important; color:red;';
scriptStyle.setProperty('width', '30px');
OUT('script:replace-important => ' + snapshot(scriptStyle));
