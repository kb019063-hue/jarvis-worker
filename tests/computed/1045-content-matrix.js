function OUT(s) { console.log(s); }
var x=document.getElementById('x'),r=document.getElementById('rules');
var groups=['"a"','"a" "b"','"" "x"','"A\\22 B" "C"','attr(title)','"a" attr(title)','attr(missing, "F") "b"','"a" attr(missing)','attr(title) attr(data-x)'];
var sep=['counter(n)','counter(n, upper-roman)','counters(n, ".")','counters(n, ") ")','open-quote','close-quote','no-open-quote','no-close-quote','counter(a) counter(b)'];
for(var i=0;i<groups.length;i++)for(var j=0;j<sep.length;j++)for(var k=0;k<3;k++){
 var val=k===0?groups[i]+' '+sep[j]:k===1?sep[j]+' '+groups[i]:'"L" '+sep[j]+' '+groups[i];
 x.style.cssText='';x.style.setProperty('content',val);r.textContent='#x::before{content:'+val+'}';
 OUT('case '+i+' '+j+' '+k+' declared => '+JSON.stringify(x.style.content));
 OUT('case '+i+' '+j+' '+k+' computed => '+JSON.stringify(getComputedStyle(x).content));
 OUT('case '+i+' '+j+' '+k+' before => '+JSON.stringify(getComputedStyle(x,'::before').content));
}
