function OUT(s) { console.log(s); }
var target = document.getElementById('target');
var properties = ['opacity', 'fill-opacity', 'stroke-opacity', 'flex-grow', 'flex-shrink', 'font-weight', 'line-height', 'zoom'];
var values = ['abs(-0.5)', 'calc(abs(-0.5))', 'abs(0.5)', 'abs(-2)', 'sign(-1)', 'sign(0)', 'sign(1)', 'sign(-1px)', 'sign(1px)', 'sign(-4em)', 'calc(sign(-4em))', 'sign(4em)', 'calc(sign(4em))', 'sign(0em)', 'sign(1em - 16px)', 'sign(50%)', 'calc(sign(50%))', 'sign(-50%)', 'sign(0%)', 'abs(-50%)', 'calc(abs(-50%))', 'abs(50%)', 'calc(abs(1px))', 'calc(1 + sign(-4em))', 'calc(sign(-4em) * 2)', 'calc(sign(4em) * 0.5)', 'calc(abs(-0.5) * 2)', 'calc(sign(-1px) * 2)', 'sign(1s)', 'sign(1deg)', 'sign(1em + 2px)', 'calc(1 + sign(50%))', 'calc(sign(-4em) + sign(2em))', 'calc(sign(1px) + sign(-4em))', 'calc(1 + 50%)'];
for (var p = 0; p < properties.length; ++p) {
    var property = properties[p];
    for (var v = 0; v < values.length; ++v) {
        target.style.cssText = '';
        target.style.setProperty(property, values[v]);
        OUT(property + ' ' + values[v] + ' declared => ' + JSON.stringify(target.style.getPropertyValue(property)));
        OUT(property + ' ' + values[v] + ' computed => ' + JSON.stringify(getComputedStyle(target).getPropertyValue(property)));
    }
}
var sheet = document.createElement('style');
sheet.textContent = '#target { opacity: calc(sign(-4em)); flex-grow: calc(sign(4em)); }';
document.head.appendChild(sheet);
target.style.cssText = '';
OUT('sheet opacity => ' + JSON.stringify(sheet.sheet.cssRules[0].style.opacity) + ' / ' + JSON.stringify(getComputedStyle(target).opacity));
OUT('sheet flex-grow => ' + JSON.stringify(sheet.sheet.cssRules[0].style.flexGrow) + ' / ' + JSON.stringify(getComputedStyle(target).flexGrow));
sheet.parentNode.removeChild(sheet);
for (var a = 0; a < 3; ++a) {
    var input = ['calc(sign(-4em))', 'calc(sign(50%))', 'calc(abs(-50%))'][a];
    target.setAttribute('style', 'opacity: ' + input);
    OUT('attribute ' + input + ' => ' + JSON.stringify(target.style.opacity) + ' / ' + JSON.stringify(getComputedStyle(target).opacity));
    target.style.cssText = 'opacity: ' + input;
    OUT('cssText ' + input + ' => ' + JSON.stringify(target.style.opacity) + ' / ' + JSON.stringify(getComputedStyle(target).opacity));
}
for (var f = 0; f < 3; ++f) {
    var font = ['10px', '16px', '20px'][f];
    target.style.cssText = 'font-size: ' + font + '; opacity: sign(1em - 16px); flex-grow: sign(1em - 16px); line-height: sign(1em - 16px);';
    var style = getComputedStyle(target);
    OUT('font ' + font + ' => ' + JSON.stringify(target.style.opacity) + ' / ' + JSON.stringify(style.opacity) + ' / ' + JSON.stringify(style.flexGrow) + ' / ' + JSON.stringify(style.lineHeight));
}
target.style.cssText = '';
var flexValues = ['sign(4em) 1 0%', 'calc(sign(-4em)) 1 0%', 'calc(sign(1px) + sign(-4em)) 1 0%'];
for (var g = 0; g < flexValues.length; ++g) {
    target.style.cssText = '';
    target.style.flex = flexValues[g];
    OUT('flex ' + flexValues[g] + ' => ' + JSON.stringify(target.style.flexGrow) + ' / ' + JSON.stringify(getComputedStyle(target).flexGrow));
}
OUT('supports opacity sign(50%) => ' + CSS.supports('opacity', 'sign(50%)'));
OUT('supports flex-grow abs(-50%) => ' + CSS.supports('flex-grow', 'abs(-50%)'));
var extras = ['sign(-1s)', 'sign(1s - 2s)', 'sign(-1deg)', 'sign(1turn - 180deg)', 'sign(1s + 2px)', 'sign(1px - 50%)', 'abs(-4em)', 'calc(abs(-4em))', 'calc(abs(-50%) * 2)', 'calc(sign(0%) * 2)', 'min(sign(4em), 2)', 'max(1, sign(-4em))', 'clamp(0, sign(4em), 2)', 'min(abs(-0.5), 2)', 'calc(2 * sign(50%))', 'calc(sign(50%) + sign(-4em))', 'calc(abs(-50%) + 25%)', 'calc(sign(-4em) / 2)', 'calc(sign(4em) * sign(2em))', 'calc(abs(-2) + sign(-4em))', 'calc(sign(abs(-1s)))', 'sign(1s / 2s)', 'sign(1deg / 2deg)', 'calc(sign(1s / 2s) * 2)', 'calc(abs(-0.5) * sign(-4em))', 'abs(-1e6)', 'calc(sign(4em) * 0)'];
for (var x = 0; x < properties.length; ++x) {
    for (var y = 0; y < extras.length; ++y) {
        target.style.cssText = '';
        target.style.setProperty(properties[x], extras[y]);
        OUT(properties[x] + ' ' + extras[y] + ' declared => ' + JSON.stringify(target.style.getPropertyValue(properties[x])));
        OUT(properties[x] + ' ' + extras[y] + ' computed => ' + JSON.stringify(getComputedStyle(target).getPropertyValue(properties[x])));
    }
}
for (var w = 0; w < 3; ++w) {
    var width = ['20px', '200px', '800px'][w];
    target.style.cssText = 'width: ' + width + '; font-size: 16px;';
    var wrapper = target.parentNode;
    wrapper.style.width = width;
    var tests = ['sign(1px - 50%)', 'sign(50px - 50%)', 'sign(51px - 50%)', 'sign(1px - 1%)', 'sign(2px - 1%)', 'sign(1px + 0%)', 'sign(50%)', 'sign(0%)', 'calc(sign(4em) * 0)', 'calc(sign(4em) * sign(2em) * 2)'];
    for (var t = 0; t < tests.length; ++t) {
        target.style.opacity = tests[t];
        OUT('width ' + width + ' ' + tests[t] + ' => ' + JSON.stringify(target.style.opacity) + ' / ' + JSON.stringify(getComputedStyle(target).opacity));
    }
}
