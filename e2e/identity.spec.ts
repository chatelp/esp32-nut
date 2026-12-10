import { test, expect } from '@playwright/test';
import * as fs from 'fs';
import * as path from 'path';
import { serveIndex, serveLogin } from './support/webui';

// NUTshell identity: hex nut logo as inline SVG (no logo.png request), graphite and
// amber palette, Inter and Share Tech Mono only (Orbitron dropped).
const WWW = path.resolve(__dirname, '../data/www');

test.describe('NUTshell identity', () => {
  test('the sidebar shows the hex nut logo inline, with no image request', async ({ page }) => {
    const images: string[] = [];
    page.on('request', req => { if (req.resourceType() === 'image') images.push(req.url()); });
    await serveIndex(page);
    await page.goto('http://esp32.local/');

    const logo = page.locator('.sidebar .brand-icon svg[aria-label="NUTshell logo"]');
    await expect(logo).toBeVisible();
    await expect(page.locator('.brand-name b')).toHaveText('NUT');
    expect(images.filter(u => u.includes('logo.png'))).toEqual([]);
    // The logo takes the accent colour of the palette
    const color = await logo.evaluate(el => getComputedStyle(el).color);
    expect(color).toBe('rgb(242, 163, 58)');
  });

  test('the login page shows the same logo', async ({ page }) => {
    await serveLogin(page);
    await page.goto('http://esp32.local/login');
    await expect(page.locator('.auth-brand svg[aria-label="NUTshell logo"]')).toBeVisible();
  });

  test('the stylesheet embeds no Orbitron font and keeps Inter and Share Tech Mono', () => {
    const css = fs.readFileSync(path.join(WWW, 'bundle.css'), 'utf8');
    expect(css).not.toContain('Orbitron');
    expect(css).toContain("font-family: 'Inter'");
    expect(css).toContain("font-family: 'Share Tech Mono'");
    expect(fs.existsSync(path.join(WWW, 'logo.png'))).toBe(false);
  });
});
