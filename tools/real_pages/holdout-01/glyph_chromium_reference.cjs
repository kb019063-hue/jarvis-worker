// Chromium canvas control: node glyph_chromium_reference.cjs FONT.ttf OUTPUT.png
const fs = require('node:fs');
const puppeteer = require('puppeteer-core');
const chromium = require('@sparticuz/chromium');
const [fontPath, output] = process.argv.slice(2);
if (!fontPath || !output) throw Error('expected output PNG');
(async () => {
  const browser = await puppeteer.launch({executablePath:await chromium.executablePath(),
    args:chromium.args.filter(a => a !== '--single-process'),headless:true});
  try {
    const page = await browser.newPage();
    await page.setViewport({width:100,height:100,deviceScaleFactor:1});
    const font = fs.readFileSync(fontPath).toString('base64');
    await page.setContent(`<style>@font-face{font-family:OracleFace;src:url(data:font/ttf;base64,${font})}body{margin:0}canvas{display:block}span{font:13px OracleFace;position:absolute;left:200px}</style><canvas width=100 height=100></canvas><span>H</span>`);
    await page.evaluate(() => document.fonts.ready);
    const metrics = await page.evaluate(() => {
      const ctx = document.querySelector('canvas').getContext('2d');
      ctx.fillStyle = 'white'; ctx.fillRect(0,0,100,100);
      ctx.fillStyle = 'black'; ctx.font = '13px OracleFace';
      ctx.textBaseline = 'alphabetic'; ctx.fillText('H',10,40);
      return {font:ctx.font, width:ctx.measureText('H').width};
    });
    const cdp = await page.createCDPSession();
    await cdp.send('DOM.enable'); await cdp.send('CSS.enable');
    const {root} = await cdp.send('DOM.getDocument');
    const {nodeId} = await cdp.send('DOM.querySelector', {nodeId:root.nodeId,selector:'span'});
    const {fonts} = await cdp.send('CSS.getPlatformFontsForNode', {nodeId});
    await page.screenshot({path:output});
    console.log(JSON.stringify({version:await browser.version(), metrics, span_fonts:fonts}, null, 2));
  } finally { await browser.close(); }
})().catch(e => {console.error(e);process.exitCode=1});
