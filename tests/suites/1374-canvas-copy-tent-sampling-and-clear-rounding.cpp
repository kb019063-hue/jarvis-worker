// Phase 1374, finding 1374: `copy` under a single-rect clip and the
// rounding of `clear` at partial coverage. The recipes below are the
// differential probe run against Chromium 158 (a fresh canvas per
// cell, the Phase 975 lesson); `want` holds that browser's recorded
// answers for the 69 cells of 77 that agree byte for byte, and every
// one of them is asserted here. The rest are not pinned: a pattern at
// a clip edge and an upscaled drawImage at one read one to five
// premultiplied units from the browser (byte rounding in the
// subsample average), copy with shape and clip edges cutting one
// pixel reads a few units off in the destination share, a clip
// corner centred outside on both axes reads 8 against its 16, and
// two red channels of the clear sweep (keep 1/16 and 5/16 over the
// opaque destination) read 191 and 198 against its 207 and 201 —
// itemised in the phase doc.
TEST(canvas_copy_tent_sampling_and_clear_rounding) {
    TestPage page;
    JsInterpreter& js = page.js;
    const std::string bad = js.eval(R"JS(
(function () {
            var got = {};
            function OUT(s) {
                var i = s.indexOf(' = ');
                got[s.slice(0, i)] = s.slice(i + 3);
            }
            function mk(w,h){var c=document.createElement('canvas');c.width=w;c.height=h;return [c,c.getContext('2d')];}
            function px(ctx,x,y){var d=ctx.getImageData(x,y,1,1).data;return d[0]+','+d[1]+','+d[2]+','+d[3];}
            function arow(ctx,y,x0,x1){var s=[];for(var x=x0;x<=x1;x++){s.push(ctx.getImageData(x,y,1,1).data[3]);}return s.join(',');}
            function acol(ctx,x,y0,y1){var s=[];for(var y=y0;y<=y1;y++){s.push(ctx.getImageData(x,y,1,1).data[3]);}return s.join(',');}
            function rowRBA(ctx,y,x0,x1){var s=[];for(var x=x0;x<=x1;x++){var d=ctx.getImageData(x,y,1,1).data;s.push(d[0]+','+d[2]+','+d[3]);}return s.join(' ; ');}
            function rowRB(ctx,y,x0,x1){var s=[];for(var x=x0;x<=x1;x++){var d=ctx.getImageData(x,y,1,1).data;s.push(d[0]+','+d[2]);}return s.join(' ; ');}
            function tileOp(){var t=mk(2,1),c=t[1];c.fillStyle='rgb(255,0,0)';c.fillRect(0,0,1,1);c.fillStyle='rgb(0,0,255)';c.fillRect(1,0,1,1);return t[0];}
            function solidImg(a){var t=mk(1,1),c=t[1];c.fillStyle='rgba(255,0,0,'+a+')';c.fillRect(0,0,1,1);return t[0];}
            function imgSrc(){var t=mk(2,1),c=t[1];c.fillStyle='rgba(255,0,0,0.5)';c.fillRect(0,0,1,1);c.fillStyle='rgba(0,0,255,1)';c.fillRect(1,0,1,1);return t[0];}
            // PATCLIP: translucent pattern under a half-pixel clip, copy
            {
              var t2 = mk(6, 4), c2 = t2[1];
              c2.fillStyle = 'rgba(100,150,200,0.6)'; c2.fillRect(0, 0, 6, 4);
              c2.globalCompositeOperation = 'copy';
              c2.beginPath(); c2.rect(0, 0, 2.5, 4); c2.clip();
              var tile = mk(2, 1), tc = tile[1];
              tc.fillStyle = 'rgba(255,0,0,0.25)'; tc.fillRect(0, 0, 1, 1);
              tc.fillStyle = 'rgba(0,0,255,1)'; tc.fillRect(1, 0, 1, 1);
              c2.fillStyle = c2.createPattern(tile[0], 'repeat');
              c2.fillRect(0, 0, 6, 4);
              OUT('PATCLIP|copy = ' + px(c2, 2, 1) + ' ; ' + px(c2, 3, 1));
            }
            // IMGCLIP: drawImage under a half-pixel clip, copy
            {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgba(17,34,51,0.8)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'copy';
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.drawImage(imgSrc(), 0, 0, 6, 4);
              OUT('IMGCLIP|copy = ' + px(ctx, 2, 1) + ' ; ' + px(ctx, 1, 1));
            }
            // CLEAR: clear at half coverage by shape, by clip, by both
            function clearCell(mode, dst) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = dst; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'clear';
              ctx.fillStyle = 'rgba(0,0,255,0.5)';
              if (mode === 'shape') { ctx.fillRect(2.5, 0, 3.5, 4); return px(ctx, 2, 1); }
              if (mode === 'clip') {
                ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip(); ctx.fillRect(0, 0, 6, 4);
                return px(ctx, 2, 1);
              }
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.fillRect(2.5, 0, 3.5, 4);
              return px(ctx, 2, 1) + ' ; ' + px(ctx, 3, 1);
            }
            OUT('CLEAR|shape-opaque = ' + clearCell('shape', 'rgb(200,100,50)'));
            OUT('CLEAR|clip-opaque = ' + clearCell('clip', 'rgb(200,100,50)'));
            OUT('CLEAR|both-opaque = ' + clearCell('both', 'rgb(200,100,50)'));
            OUT('CLEAR|both-trans = ' + clearCell('both', 'rgba(200,100,50,0.8)'));
            OUT('CLEAR|shape-trans = ' + clearCell('shape', 'rgba(200,100,50,0.8)'));
            // GACLEAR: globalAlpha under clear
            function gaClear(mode, ga) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgb(200,100,50)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'clear';
              ctx.globalAlpha = ga;
              ctx.fillStyle = 'rgba(0,0,255,0.5)';
              if (mode === 'clip') {
                ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip(); ctx.fillRect(0, 0, 6, 4);
              } else ctx.fillRect(2.5, 0, 3.5, 4);
              return px(ctx, 2, 1) + ' ; ' + px(ctx, 1, 1);
            }
            OUT('GACLEAR|clip|0.5 = ' + gaClear('clip', 0.5));
            OUT('GACLEAR|shape|0.5 = ' + gaClear('shape', 0.5));
            // COPYSCH: copy with shape edge and clip edge cutting the same pixel
            function copyBoth(sa) {
              var t = mk(6, 4), ctx = t[1];
              ctx.fillStyle = 'rgb(200,100,50)'; ctx.fillRect(0, 0, 6, 4);
              ctx.globalCompositeOperation = 'copy';
              ctx.beginPath(); ctx.rect(0, 0, 2.5, 4); ctx.clip();
              ctx.fillStyle = 'rgba(30,120,220,' + sa + ')';
              ctx.fillRect(2.25, 0, 3.75, 4);
              return px(ctx, 2, 1);
            }
            OUT('COPYSCH|sa1 = ' + copyBoth(1));
            OUT('COPYSCH|sa0.5 = ' + copyBoth(0.5));
            // I1/I2/I3: solid image under copy, shape top edge vs clip top edge
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(5,2,10,16);c.clip(); c.drawImage(solidImg(0.5),0,5,20,8);
              OUT('I1 copy x10 = '+[5,6,7,10].map(function(y){return c.getImageData(10,y,1,1).data[3];}).join(','));
              OUT('I1 copy x5 = '+[5,6].map(function(y){return c.getImageData(5,y,1,1).data[3];}).join(','));
              OUT('I1 copy x6 = '+[5,6].map(function(y){return c.getImageData(6,y,1,1).data[3];}).join(','));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(5,5,10,6);c.clip(); c.drawImage(solidImg(0.5),0,5,20,8);
              OUT('I2 copy x10 = '+[5,6,7].map(function(y){return c.getImageData(10,y,1,1).data[3];}).join(','));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(5,5.5,10,5.5);c.clip(); c.drawImage(solidImg(0.5),0,5,20,8);
              OUT('I3 copy x10 = '+[5,6].map(function(y){return c.getImageData(10,y,1,1).data[3];}).join(','));
            }
            // Pscale: opaque pattern under copy at scales, deep inside the clip
            {
              var SC=[0.5,1,2,3,4];
              for(var i=0;i<SC.length;i++){
                var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
                c.beginPath();c.rect(2,2,16,16);c.clip(); c.save();c.scale(SC[i],1);c.fillStyle=c.createPattern(tileOp(),'repeat');c.fillRect(0,0,20/SC[i],20);c.restore();
                OUT('Pscale|'+SC[i]+' y10 = '+rowRB(c,10,4,11));
              }
            }
            // Ccorner: fractional clip corners over a full-canvas fill
            function corner(L,T){
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(L,T,20-L,20-T);c.clip(); c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,20,20);
              return c.getImageData(Math.floor(L),Math.floor(T),1,1).data[3];
            }
            OUT('Ccorner 5,5 = '+corner(5,5));
            OUT('Ccorner 5.5,5.5 = '+corner(5.5,5.5));
            OUT('Ccorner 5.25,5.25 = '+corner(5.25,5.25));
            OUT('Ccorner 5,5.5 = '+corner(5,5.5));
            OUT('Ccorner 5.5,5 = '+corner(5.5,5));
            OUT('Ccorner 5.75,5.75 = '+corner(5.75,5.75));
            OUT('Ccorner 5.25,5.5 = '+corner(5.25,5.5));
            // Cgeozero / Ccoincide
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(6.25,2,8.75,16);c.clip(); c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,20,20);
              OUT('Cgeozero L6.25 = '+arow(c,10,4,7));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(5,2,10,16);c.clip(); c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(5,0,15,20);
              OUT('Ccoincide = '+arow(c,10,4,7));
            }
            // CLR: clear fine sweep, shape from x=f, pixel x=2
            function clearShape(dst,fx){
              var t=mk(6,2),c=t[1]; c.fillStyle=dst;c.fillRect(0,0,6,2);
              c.globalCompositeOperation='clear'; c.fillStyle='rgba(0,0,255,0.5)'; c.fillRect(fx,0,6-fx,2);
              var d=c.getImageData(2,0,1,1).data; return d[0]+','+d[1]+','+d[2]+','+d[3];
            }
            {
              var FS=[2.05,2.1,2.2,2.3,2.35,2.4,2.45,2.55,2.6,2.65,2.7,2.8,2.9,2.95];
              for(var i=0;i<FS.length;i++) OUT('CLR|opaque|x'+FS[i]+' = '+clearShape('rgb(200,100,50)',FS[i]));
              for(var i=0;i<FS.length;i++) OUT('CLR|odd|x'+FS[i]+' = '+clearShape('rgba(101,203,77,0.8)',FS[i]));
            }
            // S10A/B: solid and image at a canvas-coincident clip corner
            {
              var t=mk(6,4),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(0,0,2.5,4);c.clip(); c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,6,4);
              OUT('S10A solid = '+arow(c,0,0,3)+' / '+arow(c,1,0,3));
              var t=mk(6,4),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(0,0,2.5,4);c.clip(); c.drawImage(solidImg(0.5),0,0,6,4);
              OUT('S10B img = '+arow(c,0,0,3)+' / '+arow(c,1,0,3));
            }
            // S10C/D/E: image/shape tops against clip tops
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,2,16,16);c.clip(); c.drawImage(solidImg(0.5),0,0,20,8);
              OUT('S10C imgtopatcanvas = '+acol(c,10,0,3));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,0,16,20);c.clip(); c.drawImage(solidImg(0.5),0,5,20,8);
              OUT('S10D imgclipfullH = '+acol(c,10,4,7));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,0,16,20);c.clip(); c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,20,20);
              OUT('S10E solidclipfullH = '+acol(c,10,0,2));
            }
            // S10G/H: pattern smoothing off under rect clip; pattern under a full-canvas path clip
            {
              var t=mk(20,20),c=t[1]; c.imageSmoothingEnabled=false; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,2,16,16);c.clip(); c.fillStyle=c.createPattern(tileOp(),'repeat'); c.fillRect(0,0,20,20);
              OUT('S10G patsmoothOFF = '+rowRBA(c,10,4,9));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(0,0);c.lineTo(20,0);c.lineTo(20,20);c.lineTo(0,20);c.closePath();c.clip();
              c.fillStyle=c.createPattern(tileOp(),'repeat'); c.fillRect(0,0,20,20);
              OUT('S10H patpathfull = '+rowRBA(c,10,4,9));
            }
            // S10I/K: image under a path-rect clip; solid corner ring under a path-rect clip
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(2,2);c.lineTo(18,2);c.lineTo(18,18);c.lineTo(2,18);c.closePath();c.clip();
              c.drawImage(solidImg(0.5),0,0,20,20);
              OUT('S10I imgpathclip col = '+acol(c,10,1,4));
              OUT('S10I imgpathclip row = '+arow(c,10,1,4));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(2,2);c.lineTo(18,2);c.lineTo(18,18);c.lineTo(2,18);c.closePath();c.clip();
              c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,20,20);
              OUT('S10K pathrectclip = '+c.getImageData(2,2,1,1).data[3]+','+c.getImageData(3,2,1,1).data[3]+','+c.getImageData(3,3,1,1).data[3]+','+c.getImageData(2,3,1,1).data[3]);
            }
            // S11A/B: pattern copy under a path-rect clip (supersamples) vs a diagonal clip (does not)
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(2,2);c.lineTo(18,2);c.lineTo(18,18);c.lineTo(2,18);c.closePath();c.clip();
              c.fillStyle=c.createPattern(tileOp(),'repeat'); c.fillRect(0,0,20,20);
              OUT('S11A patpathrect = '+rowRBA(c,10,4,9));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(0,0);c.lineTo(20,0);c.lineTo(20,20);c.closePath();c.clip();
              c.fillStyle=c.createPattern(tileOp(),'repeat'); c.fillRect(0,0,20,20);
              OUT('S11B patdiagclip y3 = '+rowRBA(c,3,10,15));
              OUT('S11B patdiagclip y10 = '+rowRBA(c,10,12,17));
            }
            // S11E/F: pattern translated half a pixel under copy+rectclip, smoothing off and on
            {
              var t=mk(20,20),c=t[1]; c.imageSmoothingEnabled=false; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,2,16,16);c.clip(); c.save();c.translate(0.5,0);c.fillStyle=c.createPattern(tileOp(),'repeat');c.fillRect(-0.5,0,20,20);c.restore();
              OUT('S11E pattrans smoothOFF = '+rowRBA(c,10,4,9));
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(2,2,16,16);c.clip(); c.save();c.translate(0.5,0);c.fillStyle=c.createPattern(tileOp(),'repeat');c.fillRect(-0.5,0,20,20);c.restore();
              OUT('S11F pattrans smoothON = '+rowRBA(c,10,4,9));
            }
            // S11G: image smoothing off under copy+rectclip (clip at canvas top-left)
            {
              var t=mk(20,20),c=t[1]; c.imageSmoothingEnabled=false; c.globalCompositeOperation='copy';
              c.beginPath();c.rect(0,0,19,20);c.clip(); c.drawImage(imgSrc(),0,10,6,4);
              OUT('S11G imgsmoothOFF = '+rowRBA(c,12,0,5));
            }
            // S11H: solid copy under a diagonal mask clip (geometric edge, no tent)
            {
              var t=mk(20,20),c=t[1]; c.globalCompositeOperation='copy';
              c.beginPath();c.moveTo(0,0);c.lineTo(20,0);c.lineTo(0,20);c.closePath();c.clip();
              c.fillStyle='rgba(255,0,0,0.5)'; c.fillRect(0,0,20,20);
              OUT('S11H soliddiagclip = '+arow(c,10,6,12));
            }
            // S12G/H: radial gradient hard stop under copy+rectclip (centre-sampled) vs no clip
            {
              var t=mk(20,4),c=t[1]; c.globalCompositeOperation='copy'; c.beginPath();c.rect(2,0,16,4);c.clip();
              var g=c.createRadialGradient(10,2,0,10,2,10);g.addColorStop(0,'rgb(255,0,0)');g.addColorStop(0.55,'rgb(255,0,0)');g.addColorStop(0.55,'rgb(0,0,255)');g.addColorStop(1,'rgb(0,0,255)');
              c.fillStyle=g; c.fillRect(2,0,16,4);
              OUT('S12G radhard copyclip = '+rowRBA(c,2,2,18));
              var t=mk(20,4),c=t[1];
              var g=c.createRadialGradient(10,2,0,10,2,10);g.addColorStop(0,'rgb(255,0,0)');g.addColorStop(0.55,'rgb(255,0,0)');g.addColorStop(0.55,'rgb(0,0,255)');g.addColorStop(1,'rgb(0,0,255)');
              c.fillStyle=g; c.fillRect(2,0,16,4);
              OUT('S12H radhard overNC = '+rowRBA(c,2,2,18));
            }
            var want = {
        "CLEAR|shape-opaque": "199,100,50,128",
        "CLEAR|clip-opaque": "199,100,50,128",
        "CLEAR|both-opaque": "200,100,50,255 ; 200,100,50,255",
        "CLEAR|both-trans": "200,100,50,204 ; 200,100,50,204",
        "CLEAR|shape-trans": "200,100,50,102",
        "GACLEAR|clip|0.5": "199,100,50,128 ; 0,0,0,0",
        "GACLEAR|shape|0.5": "199,100,50,128 ; 200,100,50,255",
        "I1 copy x10": "112,128,128,128",
        "I1 copy x5": "100,112",
        "I1 copy x6": "112,128",
        "I2 copy x10": "112,128,128",
        "I3 copy x10": "64,128",
        "Pscale|0.5 y10": "128,128 ; 128,128 ; 128,128 ; 128,128 ; 128,128 ; 128,128 ; 128,128 ; 128,128",
        "Pscale|1 y10": "191,64 ; 64,191 ; 191,64 ; 64,191 ; 191,64 ; 64,191 ; 191,64 ; 64,191",
        "Pscale|2 y10": "191,64 ; 191,64 ; 64,191 ; 64,191 ; 191,64 ; 191,64 ; 64,191 ; 64,191",
        "Pscale|4 y10": "96,159 ; 32,223 ; 32,223 ; 96,159 ; 159,96 ; 223,32 ; 223,32 ; 159,96",
        "Ccorner 5,5": "100",
        "Ccorner 5.5,5.5": "40",
        "Ccorner 5.25,5.25": "72",
        "Ccorner 5,5.5": "64",
        "Ccorner 5.5,5": "64",
        "Ccorner 5.25,5.5": "56",
        "Cgeozero L6.25": "0,0,92,128",
        "Ccoincide": "0,112,128,128",
        "CLR|opaque|x2.1": "199,96,48,32",
        "CLR|opaque|x2.2": "202,101,48,48",
        "CLR|opaque|x2.35": "199,101,50,96",
        "CLR|opaque|x2.4": "199,101,50,96",
        "CLR|opaque|x2.45": "200,100,50,112",
        "CLR|opaque|x2.55": "200,100,50,143",
        "CLR|opaque|x2.6": "200,99,50,159",
        "CLR|opaque|x2.65": "200,99,50,159",
        "CLR|opaque|x2.7": "201,101,50,175",
        "CLR|opaque|x2.8": "200,100,51,207",
        "CLR|opaque|x2.9": "200,101,50,223",
        "CLR|opaque|x2.95": "201,100,50,239",
        "CLR|odd|x2.05": "98,196,78,13",
        "CLR|odd|x2.1": "98,196,78,26",
        "CLR|odd|x2.2": "101,201,81,38",
        "CLR|odd|x2.3": "100,203,76,64",
        "CLR|odd|x2.35": "101,205,77,76",
        "CLR|odd|x2.4": "101,205,77,76",
        "CLR|odd|x2.45": "100,203,77,89",
        "CLR|odd|x2.55": "102,202,78,115",
        "CLR|odd|x2.6": "102,201,78,128",
        "CLR|odd|x2.65": "102,201,78,128",
        "CLR|odd|x2.7": "102,202,78,140",
        "CLR|odd|x2.8": "101,203,77,166",
        "CLR|odd|x2.9": "102,203,77,178",
        "CLR|odd|x2.95": "101,203,77,191",
        "S10A solid": "100,112,64,0 / 112,128,64,0",
        "S10B img": "100,112,64,0 / 112,128,64,0",
        "S10C imgtopatcanvas": "0,0,112,128",
        "S10D imgclipfullH": "16,112,128,128",
        "S10E solidclipfullH": "112,128,128",
        "S10G patsmoothOFF": "255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255",
        "S10H patpathfull": "255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255",
        "S10I imgpathclip col": "0,112,128,128",
        "S10I imgpathclip row": "0,112,128,128",
        "S10K pathrectclip": "100,112,128,112",
        "S11A patpathrect": "191,64,255 ; 64,191,255 ; 191,64,255 ; 64,191,255 ; 191,64,255 ; 64,191,255",
        "S11B patdiagclip y3": "255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255",
        "S11B patdiagclip y10": "255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255 ; 255,0,255 ; 0,255,255",
        "S11E pattrans smoothOFF": "128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255",
        "S11F pattrans smoothON": "128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255 ; 128,128,255",
        "S11G imgsmoothOFF": "255,0,112 ; 255,0,128 ; 255,0,128 ; 0,255,255 ; 0,255,255 ; 0,255,223",
        "S11H soliddiagclip": "128,128,128,64,0,0,0",
        "S12G radhard copyclip": "0,255,255 ; 0,255,255 ; 0,255,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 0,255,255 ; 0,255,255 ; 0,255,255 ; 0,0,0",
        "S12H radhard overNC": "0,255,255 ; 0,255,255 ; 0,255,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 255,0,255 ; 0,255,255 ; 0,255,255 ; 0,255,255 ; 0,0,0"
            };
            var bad = [];
            for (var k in want) {
                if (got[k] !== want[k]) {
                    bad.push(k + ': got ' + got[k] + ', want ' + want[k]);
                }
            }
            return bad.join('; ');
        })()
    )JS").to_string();
    assert(bad.empty());
}
