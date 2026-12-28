function OUT(s) { console.log(s); }
// Main acquired sticky geometry while this phase awaited classification.
// ScrollIntoView must use the same current geometry, not the original flow box.
for (var mode = 0; mode < 4; mode++) {
 var host = document.createElement('div');
 host.innerHTML = '<div id="port" style="width:100px;height:100px;overflow:hidden"><div style="height:100px"></div><div id="sticky" style="position:sticky;top:0;width:80px;height:20px"><div id="child" style="margin-top:5px;width:10px;height:10px"></div></div><div style="height:400px"></div></div>';
 document.body.appendChild(host);
 var port=host.querySelector('#port'), sticky=host.querySelector('#sticky'), child=host.querySelector('#child');
 port.scrollTop=150;
 var target=mode===1 ? child : sticky;
 target.scrollIntoView(mode===2 ? {block:'end'} : mode===3 ? {block:'nearest'} : {});
 OUT('sticky:'+mode+' => '+port.scrollTop);
 host.remove();
}
