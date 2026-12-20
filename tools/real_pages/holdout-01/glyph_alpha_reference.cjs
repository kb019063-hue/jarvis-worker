// Isolated glyph alpha sweep: FONT.ttf OUTPUT.png
const fs = require('node:fs');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const [fontPath, output] = process.argv.slice(2);
if (!fontPath || !output) throw Error('expected font and output PNG');
(async () => {
  const browser = await puppeteer.launch({executablePath:await chromium.executablePath(),
    args:chromium.args.filter(a => a !== '--single-process'), headless:true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:576,height:480,deviceScaleFactor:1});
    const font = fs.readFileSync(fontPath).toString('base64');
    await page.setContent(`<style>@font-face{font-family:OracleFace;src:url(data:font/ttf;base64,${font})}body{margin:0}canvas{display:block}span{font:13px OracleFace;position:absolute;left:700px}</style><canvas width=576 height=480></canvas><span>Update Cancel confirm</span>`);
    await page.evaluate(() => document.fonts.ready);
    await page.evaluate(() => {
      const chars = [...new Set('UpdateCnclofirm')];
      const pairs = [ ['rgb(239,239,239)','rgba(0,0,0,1)'],
                      ['rgb(239,239,239)','rgba(0,0,0,0.25)'],
                      ['rgb(239,239,239)','rgba(0,0,0,0.5)'],
                      ['rgb(239,239,239)','rgba(0,0,0,0.75)'],
                      ['rgb(49,95,162)','rgba(212,41,83,1)'],
                      ['rgb(49,95,162)','rgba(212,41,83,0.25)'],
                      ['rgb(49,95,162)','rgba(212,41,83,0.5)'],
                      ['rgb(49,95,162)','rgba(212,41,83,0.75)'] ];
      const ctx = document.querySelector('canvas').getContext('2d');
      ctx.textBaseline='alphabetic'; ctx.font='13px OracleFace';
      let i=0;
      for (const ch of chars) for (const [bg,fg] of pairs) {
        const x=(i%12)*48, y=Math.floor(i/12)*48;
        ctx.save(); ctx.beginPath(); ctx.rect(x,y,48,48); ctx.clip();
        ctx.fillStyle=bg; ctx.fillRect(x,y,48,48);
        ctx.fillStyle=fg; ctx.fillText(ch,x+8,y+32); ctx.restore(); i++;
      }
    });
    const cdp = await page.createCDPSession();
    await cdp.send('DOM.enable'); await cdp.send('CSS.enable');
    const {root} = await cdp.send('DOM.getDocument');
    const {nodeId} = await cdp.send('DOM.querySelector',{nodeId:root.nodeId,selector:'span'});
    const {fonts} = await cdp.send('CSS.getPlatformFontsForNode',{nodeId});
    await page.screenshot({path:output});
    console.log(JSON.stringify({version:await browser.version(),span_fonts:fonts},null,2));
  } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exitCode=1});
