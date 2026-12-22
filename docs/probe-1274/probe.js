function OUT(s) { console.log(s); }
function pb(id) { return JSON.stringify(getComputedStyle(document.getElementById(id), '::before').content); }
var ids = ['s1','s2','s3','s4','s5','s6'];
for (var i = 0; i < ids.length; i++) {
  var el = document.getElementById(ids[i]);
  OUT(ids[i] + ' decl=' + JSON.stringify(el.style.content) + ' computed=' + JSON.stringify(getComputedStyle(el).content));
}
var rs = ['r1','r2','r3','r4','r5','r6'];
for (var j = 0; j < rs.length; j++) OUT(rs[j] + ' before=' + pb(rs[j]));
var sheet = document.styleSheets[0];
for (var k = 0; k < sheet.cssRules.length; k++) OUT('rule ' + k + ' ' + sheet.cssRules[k].cssText);
var p = document.getElementById('p');
p.style.content = '"x"';
p.style.content = '"a" b';
OUT('p after invalid=' + JSON.stringify(p.style.content));
p.style.content = 'inherit';
OUT('p inherit=' + JSON.stringify(p.style.content));
p.style.content = 'none';
OUT('p none=' + JSON.stringify(p.style.content));
p.style.content = '"p"/"q"';
OUT('p slash=' + JSON.stringify(p.style.content) + ' computed=' + JSON.stringify(getComputedStyle(p).content));
p.style.content = '"a" /';
OUT('p dangling=' + JSON.stringify(p.style.content));
p.style.content = 'normal';
OUT('p normal=' + JSON.stringify(p.style.content));
