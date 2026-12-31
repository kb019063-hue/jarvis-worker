function OUT(s) { console.log(s); }
const c = document.createElement("canvas").getContext("2d");
document.body.appendChild(c.canvas);
let checksum = 0;
for (let i = 0; i < 6000; i++) {
  c.font = "20px serif";
  checksum += Math.round(c.measureText("WWWW").width * 1000);
  c.font = "calc(1ch + 1ex + 1rem + 10vw) monospace";
  c.font = "min(50%, 30px) serif";
  c.font = "1rlh serif";
}
OUT("font-relative-units checksum=" + checksum);
