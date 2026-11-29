// Rendert die Produktbilder (Geräte-Mockups mit echten Simulator-Screenshots).
// Aufruf: node tools/produktbilder/make_produktbilder.js <screenshot-ordner> <ausgabe-ordner>
const { chromium } = require('playwright');
const path = require('path'); const fs = require('fs');
const [shots, out] = process.argv.slice(2).map(p => path.resolve(p));
const S = n => 'file://' + path.join(shots, n + '.png');
const scenes = {
  'tdeck':          { items: [{ dev: 'tdeck',  img: S('tdeck-funk'),   scale: 1.1 }] },
  'tdeck-senden':   { items: [{ dev: 'tdeck',  img: S('tdeck-senden'), scale: 1.1 }] },
  'cyd':            { items: [{ dev: 'cyd',    img: S('cyd-240x320'),  scale: 1.0 }] },
  'tembed':         { items: [{ dev: 'tembed', img: S('tembed-cc1101'), scale: 0.88 }] },
  'familie':        { gap: 40, items: [
                      { dev: 'cyd',    img: S('cyd-240x320'),  scale: 0.62 },
                      { dev: 'tdeck',  img: S('tdeck-funk'),   scale: 0.62 },
                      { dev: 'tembed', img: S('tembed-cc1101'), scale: 0.62 } ] },
};
(async () => {
  fs.mkdirSync(out, { recursive: true });
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: 1600, height: 1200 }, deviceScaleFactor: 1.5 });
  const html = 'file://' + path.join(__dirname, 'geraete.html');
  for (const [name, sc] of Object.entries(scenes)) {
    for (const transparent of [false, true]) {
      await p.goto(html);
      await p.evaluate(s => window.scene(s), { ...sc, transparent });
      const f = path.join(out, `${name}${transparent ? '-freigestellt' : ''}.png`);
      await p.screenshot({ path: f, omitBackground: transparent });
      console.log(f);
    }
  }
  await b.close();
})();
