function OUT(s) { console.log(s); }
var root=document.getElementById('root');
var words=['中文测试','alpha-beta','alpha\u00adbeta','ab\u200bcd','a/b/c','😀😀😀','漢字test','abc-def','a—b','abc\u00a0def'];
for(var i=0;i<words.length;i++){var h=document.createElement('div');h.className='host';h.innerHTML='<i class=f></i><span class=target></span>';root.appendChild(h);h.querySelector('.target').textContent=words[i];var clear=document.createElement('div');clear.style.clear='both';root.appendChild(clear);var a=h.getBoundingClientRect(),b=h.querySelector('.target').getBoundingClientRect();OUT('case '+i+' => '+Math.round(b.left-a.left)+','+Math.round(b.top-a.top)+','+Math.round(a.height));}
OUT('end => reached');
