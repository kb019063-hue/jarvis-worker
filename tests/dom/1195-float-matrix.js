function OUT(s) { console.log(s); }
var root=document.getElementById('root');
var contents=['<span class=target>one</span>','<span class=target>longword</span>','<span class=target>one two</span>','<span class="target x"></span>','<span>hi </span><span class=target>host</span>','<span class=target>h</span><span>ost</span>'];
var styles=['','white-space:nowrap','text-indent:10px','text-indent:-20px'];
for (var f=0;f<2;f++) for(var w=0;w<4;w++) for(var ht=0;ht<3;ht++) for(var c=0;c<contents.length;c++) for(var st=0;st<styles.length;st++) {
 var h=document.createElement('div');h.className='host';h.style.cssText=styles[st];
 h.innerHTML='<i class=f style="float:'+(f?'right':'left')+';width:'+[0,20,35,47][w]+'px;height:'+[0,12,35][ht]+'px"></i>'+contents[c];root.appendChild(h);var clear=document.createElement('div');clear.style.cssText='clear:both';root.appendChild(clear);
 var r=h.getBoundingClientRect(),x=h.querySelector('.target').getBoundingClientRect();
 OUT('f'+f+'w'+w+'h'+ht+'c'+c+'s'+st+' => '+Math.round(x.left-r.left)+','+Math.round(x.top-r.top)+','+Math.round(r.height));
}
OUT('end => reached');
