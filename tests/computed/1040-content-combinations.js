function OUT(s) { console.log(s); }
var x=document.getElementById('x'),rules=document.getElementById('rules');
var a=['attr(title, "f")','attr(missing, "f")','attr(data-empty, "f")','attr(missing, "a) b, c")','attr(missing, "A\\1f642 !")','attr(missing, "a" "b")','attr(missing, "")','attr(title)','attr(missing)','"hello"','none','normal'];
var b=['', '"X" ','"A" F "B"','F "Z"','F F','attr(title) F','F attr(missing)','F counter(n)','F / "alternative"'];
for(var i=0;i<a.length;i++)for(var j=0;j<b.length;j++) {
 var v=b[j] ? (b[j].indexOf('F')>=0?b[j].replace(/F/g,a[i]):b[j]+a[i]) : a[i];
 x.style.cssText='';x.style.setProperty('content',v);rules.textContent='#x::before{content:'+v+'}';
 OUT('case '+i+' '+j+' declared => '+JSON.stringify(x.style.getPropertyValue('content')));
 OUT('case '+i+' '+j+' computed => '+JSON.stringify(getComputedStyle(x).content));
 OUT('case '+i+' '+j+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));
}
