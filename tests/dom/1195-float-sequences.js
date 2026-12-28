function OUT(s) { console.log(s); }
var root=document.getElementById('root');
var contents=['<span>a</span> <span class=target>host</span>','<span>a</span><br><span class=target>host</span>','<br><br><span class=target>host</span>',' <br><span class=target>host</span>','<span class=t></span><span class=target>host</span>','<span style="font-size:30px;line-height:50px">a </span><span class=target>host</span>','<span class=target>host</span><br><span>word</span>'];
for(var fl=0;fl<2;fl++)for(var c=0;c<contents.length;c++)for(var align=0;align<3;align++){
 var h=document.createElement('div');h.className='host';h.style.textAlign=['left','right','center'][align];h.innerHTML=(fl?'<i class=f></i>':'')+contents[c];root.appendChild(h);var clear=document.createElement('div');clear.style.clear='both';root.appendChild(clear);
 var a=h.getBoundingClientRect(),b=h.querySelector('.target').getBoundingClientRect();
 OUT('f'+fl+'c'+c+'a'+align+' => '+Math.round(b.left-a.left)+','+Math.round(b.top-a.top)+','+Math.round(a.height));
}
OUT('end => reached');
