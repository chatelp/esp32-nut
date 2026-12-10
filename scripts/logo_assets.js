// Renders docs/images/logo.svg into the raster files derived from it:
//   data/www/favicon.ico   16, 32 and 48 px (PNG entries)
//   docs/images/logo.png   256 px (README)
// Usage: node scripts/logo_assets.js   (Playwright's Chromium, as for the e2e tests)
const fs = require('fs');
const path = require('path');
const { chromium } = require('@playwright/test');

const ROOT = path.join(__dirname, '..');
const SVG = fs.readFileSync(path.join(ROOT, 'docs', 'images', 'logo.svg'), 'utf8');

async function render(page, size) {
  await page.setViewportSize({ width: size, height: size });
  await page.setContent(
    `<html><body style="margin:0;background:transparent">${SVG.replace(
      /width="\d+" height="\d+"/, `width="${size}" height="${size}"`)}</body></html>`);
  return page.screenshot({ omitBackground: true, clip: { x: 0, y: 0, width: size, height: size } });
}

// ICO container with PNG images (supported by every current browser)
function ico(images) {
  const header = Buffer.alloc(6 + 16 * images.length);
  header.writeUInt16LE(0, 0);
  header.writeUInt16LE(1, 2);
  header.writeUInt16LE(images.length, 4);
  let offset = header.length;
  images.forEach(({ size, png }, i) => {
    const e = 6 + 16 * i;
    header.writeUInt8(size >= 256 ? 0 : size, e);
    header.writeUInt8(size >= 256 ? 0 : size, e + 1);
    header.writeUInt16LE(1, e + 4);
    header.writeUInt16LE(32, e + 6);
    header.writeUInt32LE(png.length, e + 8);
    header.writeUInt32LE(offset, e + 12);
    offset += png.length;
  });
  return Buffer.concat([header, ...images.map(i => i.png)]);
}

(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage();
  const images = [];
  for (const size of [16, 32, 48]) images.push({ size, png: await render(page, size) });
  fs.writeFileSync(path.join(ROOT, 'data', 'www', 'favicon.ico'), ico(images));
  fs.writeFileSync(path.join(ROOT, 'docs', 'images', 'logo.png'), await render(page, 256));
  await browser.close();
  console.log('favicon.ico and logo.png written');
})();
