// Axis-aligned transforms must not change which image filter quality selects.
TEST(canvas_image_quality_survives_axis_aligned_transforms) {
    TestPage page;
    auto S=[&](const std::string& s){return page.js.eval_ast(s).to_string();};
    S(R"JS(
      var src=document.createElement('canvas');src.width=9;src.height=9;var s=src.getContext('2d');
      for(var y=0;y<9;y++)for(var x=0;x<9;x++){s.fillStyle=(x+y)%2?'black':'white';s.fillRect(x,y,1,1)}
      function sample(q,enabled,mode){var c=document.createElement('canvas');c.width=8;c.height=8;var g=c.getContext('2d');
        g.imageSmoothingQuality=q;g.imageSmoothingEnabled=enabled;
        if(mode==='translate'){g.translate(1,1);g.drawImage(src,0,0,3,3)}
        else if(mode==='scale'){g.translate(1,1);g.scale(1/3,1/3);g.drawImage(src,0,0,9,9)}
        else if(mode==='mirror'){g.translate(4,1);g.scale(-1,1);g.drawImage(src,0,0,3,3)}
        else g.drawImage(src,1,1,3,3);
        var d=g.getImageData(1,1,3,3).data,a=[];for(var i=0;i<d.length;i+=4)a.push(d[i]);return a.join(',')}
      var src2=document.createElement('canvas');src2.width=2;src2.height=1;var g2=src2.getContext('2d');
      g2.fillStyle='red';g2.fillRect(0,0,1,1);g2.fillStyle='lime';g2.fillRect(1,0,1,1);
      function up(q,enabled,translated){var c=document.createElement('canvas');c.width=10;c.height=3;var g=c.getContext('2d');
        g.imageSmoothingQuality=q;g.imageSmoothingEnabled=enabled;if(translated)g.translate(1,1);
        g.drawImage(src2,translated?0:1,translated?0:1,8,1);var d=g.getImageData(1,1,8,1).data,a=[];
        for(var i=0;i<d.length;i+=4)a.push(d[i]+','+d[i+1]+','+d[i+2]+','+d[i+3]);return a.join('|')}
    )JS");
    const std::string low="255,0,255,0,255,0,255,0,255";
    const std::string avg="142,113,142,113,142,113,142,113,142";
    assert(S("sample('low',true,'translate')")==low);
    assert(S("sample('medium',true,'translate')")==avg);
    assert(S("sample('high',true,'translate')")==avg);
    assert(S("sample('medium',true,'scale')")==avg);
    assert(S("sample('high',true,'mirror')")==avg);
    assert(S("sample('high',false,'translate')")==low);
    assert(S("sample('high',true,'translate')===sample('high',true,'identity')")=="true");
    assert(S("up('high',true,true)===up('high',true,false)")=="true");
    assert(S("up('low',true,true)!==up('high',true,true)")=="true");
    assert(S("up('low',false,true)===up('high',false,true)")=="true");
    assert(S(R"JS((function(){var c=document.createElement('canvas');c.width=12;c.height=3;var g=c.getContext('2d');
      g.translate(1,1);g.imageSmoothingQuality='high';g.drawImage(src,0,0);
      var d=g.getImageData(1,1,4,1).data;return [d[0],d[4],d[8],d[12]].join(',')})())JS")=="255,0,255,0");
    // Rotations and shears followed the quality like the axis-aligned cases
    // do until Phase 779 generalised the footprint to their parallelograms —
    // this used to assert they kept the old bilinear path at every quality
    // (`low` equal to `high`); they differ now, and 779's suite pins their
    // values. Large axis-aligned footprints are also deliberately bounded
    // rather than walked unboundedly.
    assert(S(R"JS((function(){function draw(q,mode){var c=document.createElement('canvas');c.width=8;c.height=8;var g=c.getContext('2d');
      g.imageSmoothingQuality=q;if(mode===0){g.translate(4,0);g.rotate(Math.PI/2)}else{g.transform(1,0,0.25,1,0,0)}
      g.drawImage(src,0,0,6,6);return Array.from(g.getImageData(0,0,8,8).data).join(',')}
      return draw('low',0)!==draw('high',0)&&draw('low',1)!==draw('high',1)})())JS")=="true");
    // The 129-pixel checker into a 1-pixel destination has a 129-pixel
    // footprint, past the bound: `low` keeps the bilinear tent (255, the
    // aliased cell it lands on), and since Phase 885 `medium`/`high` take a
    // mip level and average the whole footprint on it — the checker's mean,
    // 128. This used to assert `high` equal to `low`, the deliberate
    // fallback Phase 701 recorded ("deliberately bounded rather than walked
    // unboundedly"); the sampling row's mip clause moves it.
    assert(S(R"JS((function(){var c=document.createElement('canvas');c.width=129;c.height=129;var g=c.getContext('2d');
      for(var y=0;y<129;y++)for(var x=0;x<129;x++){g.fillStyle=(x+y)%2?'black':'white';g.fillRect(x,y,1,1)}
      function draw(q){var d=document.createElement('canvas');d.width=3;d.height=3;var h=d.getContext('2d');
        h.translate(1,1);h.imageSmoothingQuality=q;h.drawImage(c,0,0,1,1);return h.getImageData(1,1,1,1).data[0]}
      return draw('low')===255&&draw('high')===128&&draw('medium')===128})())JS")=="true");

}
