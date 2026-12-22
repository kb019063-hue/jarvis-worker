function OUT(s) { console.log(s); }
// Phase 1315: comment-separated shorthand inputs and token-boundary controls.
var inputs = {
  "four": [
    "margin",
    "1px/**/2px/**/3px/**/4px"
  ],
  "two": [
    "margin",
    "1px/**/2px"
  ],
  "three": [
    "margin",
    "1px/**/2px/**/3px"
  ],
  "same": [
    "margin",
    "1px/**/1px"
  ],
  "auto": [
    "margin",
    "auto/**/2px"
  ],
  "negative": [
    "margin",
    "1px/**/-2px"
  ],
  "percent": [
    "margin",
    "1%/**/2%"
  ],
  "zero": [
    "margin",
    "0/**/0"
  ],
  "edges": [
    "margin",
    "/*lead*/1px/**/2px/*tail*/"
  ],
  "text-comment": [
    "margin",
    "1px/* ; } !important ' \" */2px"
  ],
  "consecutive": [
    "margin",
    "1px/**//**/2px"
  ],
  "open-comment": [
    "margin",
    "1px/*unfinished"
  ],
  "only-comment": [
    "margin",
    "/**/"
  ],
  "five": [
    "margin",
    "1px/**/2px/**/3px/**/4px/**/5px"
  ],
  "split-unit": [
    "margin",
    "1/**/px"
  ],
  "split-number": [
    "margin",
    "1/**/2px"
  ],
  "split-keyword": [
    "margin",
    "in/**/herit"
  ],
  "two-globals": [
    "margin",
    "inherit/**/initial"
  ],
  "invalid-word": [
    "margin",
    "1px/**/banana"
  ],
  "calc": [
    "margin",
    "calc(1px + 2px)/**/4px"
  ],
  "calc-no-ws": [
    "margin",
    "calc(1px/**/+/**/2px) 4px"
  ],
  "calc-ws": [
    "margin",
    "calc(1px /*a*/+ /*b*/2px)/**/4px"
  ],
  "escaped-unit": [
    "margin",
    "1p\\78/**/2px"
  ],
  "escaped-delimiter": [
    "margin",
    "1px/\\*x*/2px"
  ],
  "pending": [
    "margin",
    "var(--m)/**/2px"
  ],
  "global": [
    "margin",
    "/*a*/inherit/*b*/"
  ],
  "priority": [
    "margin",
    "1px/**/2px !important"
  ],
  "split-priority": [
    "margin",
    "1px/**/2px !im/**/portant"
  ],
  "global-length": [
    "margin",
    "inherit/**/1px"
  ],
  "length-global": [
    "margin",
    "1px/**/unset"
  ],
  "trailing": [
    "margin",
    "1px/**/"
  ],
  "hex-space": [
    "margin",
    "1p\\78 /**/2px"
  ],
  "hex-nextdigit": [
    "margin",
    "1p\\78/**/23px"
  ],
  "escaped-global": [
    "margin",
    "inhe\\72it/**/"
  ],
  "open-calc": [
    "margin",
    "/*a*/calc(1px + 2px"
  ],
  "padding": [
    "padding",
    "1px/**/2px"
  ],
  "border-width": [
    "border-width",
    "1px/**/2px"
  ],
  "color": [
    "color",
    "r/**/ed"
  ],
  "width": [
    "width",
    "1/**/px"
  ],
  "custom": [
    "--x",
    "1px/**/2px"
  ],
  "quoted": [
    "content",
    "\"a/**/b\""
  ]
};
function snapshot(s, property) {
 var names = []; for (var i = 0; i < s.length; i++) names.push(s.item(i));
 return [names.join(','), s.cssText, s.getPropertyValue(property), s.getPropertyPriority(property),
   s.marginTop, s.marginRight, s.marginBottom, s.marginLeft].join(' / ');
}
for (var label in inputs) {
 var property = inputs[label][0], value = inputs[label][1];
 for (var index = 0; index < 5; index++) {
  var door = ['cssText', 'attribute', 'rule', 'setProperty', 'idl'][index];
  if (door === 'idl' && property !== 'margin') continue;
  var e = document.createElement('div'), s = e.style, host = null;
  var text = property + ':' + value;
  if (door === 'cssText') s.cssText = text;
  else if (door === 'attribute') e.setAttribute('style', text);
  else if (door === 'rule') {
   host = document.createElement('style'); host.textContent = '.x {' + text + '}';
   document.head.appendChild(host); s = host.sheet.cssRules[0].style;
  } else if (door === 'setProperty') s.setProperty(property, value);
  else s.margin = value;
  OUT(label + ':' + door + ' => ' + snapshot(s, property));
  if (host) host.remove();
 }
}
var replacements = {
 invalidUnit: '1/**/px', onlyComment: '/**/', globals: 'inherit/**/initial',
 tooMany: '1px/**/2px/**/3px/**/4px/**/5px', valid: '1px/**/2px'
};
for (var replacement in replacements) {
 var previous = document.createElement('div').style; previous.margin = '9px';
 previous.setProperty('margin', replacements[replacement], 'important');
 OUT('replace:' + replacement + ' => ' + snapshot(previous, 'margin'));
}
// A different expansion path feeds computed reads. Reject a CSS-wide keyword
// as one side there too, not only in the inline collection's expansion.
var computedInputs = {
 mixedInitial: '10px/*c*/initial', mixedInherit: 'inherit/**/20px',
 mixedUnset: '10px/**/unset', mixedRevert: '10px/**/revert-layer',
 plainInvalid: '10px initial', valid: '10px/**/20px',
 keyword: '/*c*/initial', priority: '10px/*a*/!important',
 commentBang: '10px/*!important*/20px',
 escapedDimension: '\\31 0px/*c*/20px', escapedNumber: '\\31/*c*/2px'
};
for (var computedLabel in computedInputs) {
 for (var computedIndex = 0; computedIndex < 5; computedIndex++) {
  var computedDoor = ['cssText', 'attribute', 'rule', 'setProperty', 'idl'][computedIndex];
  var computedElement = document.createElement('div'), computedHost = null;
  computedElement.className = 'margin-computed'; document.body.appendChild(computedElement);
  var computedValue = computedInputs[computedLabel];
  if (computedDoor === 'cssText') computedElement.style.cssText = 'margin:' + computedValue;
  else if (computedDoor === 'attribute') computedElement.setAttribute('style', 'margin:' + computedValue);
  else if (computedDoor === 'rule') {
   computedHost = document.createElement('style');
   computedHost.textContent = '.margin-computed {margin:' + computedValue + '}';
   document.head.appendChild(computedHost);
  } else if (computedDoor === 'setProperty') computedElement.style.setProperty('margin', computedValue);
  else computedElement.style.margin = computedValue;
  var computedStyle = getComputedStyle(computedElement);
  OUT('computed:' + computedLabel + ':' + computedDoor + ' => ' +
    [computedStyle.marginTop, computedStyle.marginRight, computedStyle.marginBottom, computedStyle.marginLeft].join(' / '));
  if (computedHost) computedHost.remove(); computedElement.remove();
 }
}
