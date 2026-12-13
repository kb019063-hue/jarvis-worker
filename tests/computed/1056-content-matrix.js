function OUT(s) { console.log(s); }
var x=document.getElementById('x'),r=document.getElementById('rules');
var urls=['url(a.png)','url("a.png")','url(../b.png)','url(https://other.test/c.png)','url(#mask)','url("")','url(data:image/png;base64,AAAA)','url("a)b.png")','url("a\\22 b.png")'];
var groups=['"a"','"a" "b"','"" "x"','"url(a.png)"','attr(title)','"a" attr(title)','attr(missing, "F") "b"','counter(n)','open-quote','"a" counter(n) "b"','"a" url(b.png) "b"'];
for(var i=0;i<urls.length;i++)for(var j=0;j<groups.length;j++)for(var k=0;k<3;k++){
 var val=k===0?groups[j]+' '+urls[i]:k===1?urls[i]+' '+groups[j]:'"L" '+urls[i]+' '+groups[j];
 x.style.cssText='';x.style.setProperty('content',val);r.textContent='#x::before{content:'+val+'}';
 OUT('case '+i+' '+j+' '+k+' declared => '+JSON.stringify(x.style.content));
 OUT('case '+i+' '+j+' '+k+' computed => '+JSON.stringify(getComputedStyle(x).content));
 OUT('case '+i+' '+j+' '+k+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));
}
