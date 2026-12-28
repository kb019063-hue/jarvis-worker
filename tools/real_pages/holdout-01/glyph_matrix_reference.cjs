// Chromium glyph coverage matrix. node glyph_matrix_reference.cjs FONT.ttf OUTPUT.png
const fs = require('node:fs');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const [fontPath, output] = process.argv.slice(2);
if (!fontPath || !output) throw Error('expected font and output PNG');
(async () => {
  const browser = await puppeteer.launch({executablePath:await chromium.executablePath(),
    args:chromium.args.filter(a => a !== '--single-process'),headless:true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:576,height:720,deviceScaleFactor:1});
    const font = fs.readFileSync(fontPath).toString('base64');
    await page.setContent(`<style>@font-face{font-family:OracleFace;src:url(data:font/ttf;base64,${font})}body{margin:0}canvas{display:block}span{font:13px OracleFace;position:absolute;left:700px}</style><canvas width=576 height=720></canvas><span>Update details Cancel Confirm</span>`);
    await page.evaluate(() => document.fonts.ready);
    const config = await page.evaluate(() => {
      const chars = 'Updat eCnclofirm'.replaceAll(' ', '').split('').filter((x,i,a)=>a.indexOf(x)===i);
      const sizes = [13,13.3333,16], phases = [0,0.25,0.5,0.75];
      const ctx = document.querySelector('canvas').getContext('2d');
      ctx.fillStyle = 'white'; ctx.fillRect(0,0,576,720);
      ctx.fillStyle = 'black'; ctx.textBaseline = 'alphabetic';
      let i=0;
      for (const ch of chars) for (const size of sizes) for (const phase of phases) {
        const x=(i%12)*48, y=Math.floor(i/12)*48;
        ctx.save(); ctx.beginPath(); ctx.rect(x,y,48,48); ctx.clip();
        ctx.font = `${size}px OracleFace`; ctx.fillText(ch,x+8+phase,y+32); ctx.restore(); i++;
      }
      return {chars,sizes,phases,count:i};
    });
    const cdp = await page.createCDPSession();
    await cdp.send('DOM.enable'); await cdp.send('CSS.enable');
    const {root} = await cdp.send('DOM.getDocument');
    const {nodeId} = await cdp.send('DOM.querySelector',{nodeId:root.nodeId,selector:'span'});
    const {fonts} = await cdp.send('CSS.getPlatformFontsForNode',{nodeId});
    await page.screenshot({path:output});
    console.log(JSON.stringify({version:await browser.version(),config,span_fonts:fonts},null,2));
  } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exitCode=1});
