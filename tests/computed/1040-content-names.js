function OUT(s) { console.log(s); }
var ids=['x','svg'], names=['title','TITLE','data-Foo','data-foo','DATA-FOO','missing','MISSING','data\\2d foo'];
for(var i=0;i<ids.length;i++){var x=document.getElementById(ids[i]);for(var j=0;j<names.length;j++){for(var k=0;k<2;k++){var val='attr('+names[j]+(k?', "F"':'')+')';x.style.setProperty('content',val);OUT('case '+i+' '+j+' '+k+' => '+JSON.stringify(getComputedStyle(x).content));}}}
