function OUT(s) { console.log(s); }
function row(label, f) { var t = Date.now(), a; try { a = f(); } catch (e) { a = "threw " + e.name; } OUT("t " + label + " => " + a + " in " + (Date.now() - t) + " ms"); }
var cv = document.getElementById("cv"), x = cv.getContext("2d");
var tile = document.createElement("canvas"); tile.width = 8; tile.height = 8; var tx = tile.getContext("2d"); tx.fillStyle = "rgb(255, 0, 0)"; tx.fillRect(0, 0, 4, 8); tx.fillStyle = "rgb(0, 0, 255)"; tx.fillRect(4, 0, 4, 8);
var big = document.createElement("canvas"); big.width = 256; big.height = 256; big.getContext("2d").fillRect(0, 0, 256, 256);
row("20,000 patterns of an 8 by 8 canvas", function () { var n = 0; for (var i = 0; i < 20000; i++) { if (x.createPattern(tile, "repeat")) n++; } return n; });
row("2,000 patterns of a 256 by 256 canvas", function () { var n = 0; for (var i = 0; i < 2000; i++) { if (x.createPattern(big, "repeat")) n++; } return n; });
row("20,000 patterns with the four repetitions and the empty one in turn", function () { var r = ["repeat", "repeat-x", "repeat-y", "no-repeat", ""], n = 0; for (var i = 0; i < 20000; i++) { if (x.createPattern(tile, r[i % 5])) n++; } return n; });
row("20,000 calls that throw for their source", function () { var n = 0; for (var i = 0; i < 20000; i++) { try { x.createPattern({}, "repeat"); } catch (e) { n++; } } return n; });
row("20,000 calls that throw for their repetition", function () { var n = 0; for (var i = 0; i < 20000; i++) { try { x.createPattern(tile, "bogus"); } catch (e) { n++; } } return n; });
row("1,000 fills of 64 by 64 with a pattern made once", function () { var p = x.createPattern(tile, "repeat"); x.fillStyle = p; for (var i = 0; i < 1000; i++) x.fillRect(0, 0, 64, 64); return x.getImageData(5, 5, 1, 1).data.join(","); });
row("1,000 times: a pattern made, set and a 16 by 16 fill", function () { for (var i = 0; i < 1000; i++) { x.fillStyle = x.createPattern(tile, "repeat"); x.fillRect(0, 0, 16, 16); } return x.getImageData(1, 1, 1, 1).data.join(","); });
row("20,000 patterns on an OffscreenCanvas context", function () { var o = new OffscreenCanvas(8, 8).getContext("2d"), n = 0; for (var i = 0; i < 20000; i++) { if (o.createPattern(tile, "repeat")) n++; } return n; });
OUT("t the end => reached in 0 ms");
