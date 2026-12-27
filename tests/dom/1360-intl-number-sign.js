function OUT(s) { console.log(s); }
var locales=['en-US','en-GB','fr-FR','de-DE'];
var styles=['decimal','percent','currency'];
var modes=['auto','always','never','exceptZero','negative'];
var vals=[-Infinity,-1234.5,-1,-0.51,-0.49,-0.004,-0,0,0.004,0.49,0.51,1,1234.5,Infinity,NaN];
for(var l=0;l<locales.length;l++) for(var s=0;s<styles.length;s++) for(var m=0;m<modes.length;m++) {
 var opts={style:styles[s],signDisplay:modes[m],maximumFractionDigits:0};
 if(styles[s]==='currency') { opts.currency='USD'; opts.minimumFractionDigits=0; }
 var key=locales[l]+'/'+styles[s]+'/'+modes[m];
 try { var f=new Intl.NumberFormat(locales[l],opts);
  OUT(key+'/resolved => '+f.resolvedOptions().signDisplay);
  for(var v=0;v<vals.length;v++) { try {OUT(key+'/'+v+' => '+JSON.stringify(f.format(vals[v])));} catch(e) {OUT(key+'/'+v+' => '+e.name);} }
 } catch(e) {OUT(key+'/constructor => '+e.name);}
}
var options=[undefined,'auto','always','never','exceptZero','negative','',null,false,1,'Auto','accounting',{},Symbol('s')];
for(var i=0;i<options.length;i++) try {
 var fmt=new Intl.NumberFormat('en-US',{signDisplay:options[i]});OUT('option/'+i+' => '+fmt.resolvedOptions().signDisplay);
} catch(e){OUT('option/'+i+' => '+e.name);}
var calls=[];var opt={get signDisplay(){calls.push('get');return {toString:function(){calls.push('string');return 'always';}}}};
try {var f=new Intl.NumberFormat('en-US',opt);OUT('getter => '+calls.join(',')+'|'+f.format(2));} catch(e){OUT('getter => '+e.name);}
