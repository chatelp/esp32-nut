import { test, expect } from '@playwright/test';
import { serveIndex } from './support/webui';

// Grouped menu: UPS / Connectivity / Device / Maintenance, short names, the same
// data-target names as before (#ups, #board, ...). The Firmware page holds the
// installed version, the link to /update, the update check and the restart.

const MENU = [
  ['UPS', [['ups', 'Overview'], ['commands', 'Commands'], ['settings', 'Variables']]],
  ['Connectivity', [['network', 'Network'], ['nut', 'NUT Server']]],
  ['Device', [['board', 'Hardware'], ['display', 'Display'], ['weblogin', 'Access']]],
  ['Maintenance', [['logs', 'Logs'], ['ota', 'Firmware']]],
] as const;

test.describe('Grouped navigation', () => {
  test.beforeEach(async ({ page }) => {
    await serveIndex(page);
    await page.route('**/api/system-status', route => route.fulfill({
      json: { wifi: { status: 'HomeNetwork' }, ups: { status: 'Connected' }, version: 'v2.1.0' },
    }));
  });

  test('four groups in order, each with its entries', async ({ page }) => {
    await page.goto('http://esp32.local/');
    const items = await page.locator('nav.tabs > *').evaluateAll(els => els.map(e =>
      e.classList.contains('tab-group')
        ? `# ${e.textContent!.trim()}`
        : `${e.getAttribute('data-target')}=${e.textContent!.trim()}`));
    const expected = MENU.flatMap(([group, entries]) =>
      [`# ${group}`, ...entries.map(([target, name]) => `${target}=${name}`)]);
    expect(items).toEqual(expected);
    // Group titles are not buttons and not read out as entries
    await expect(page.locator('nav.tabs .tab-group').first()).toHaveAttribute('aria-hidden', 'true');
  });

  test('Firmware is a page: version, update page link, update check and restart', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await page.locator('button.tab[data-target="ota"]').click();
    await expect(page).toHaveURL(/#ota$/);
    await expect(page.locator('.page-title')).toHaveText('Firmware');
    await expect(page.locator('#fw-installed')).toHaveText('v2.1.0');
    await expect(page.locator('#btn-open-update')).toHaveAttribute('href', '/update');
    await expect(page.locator('#content-ota #fwcheck-section')).toBeVisible();
    await expect(page.locator('#content-ota #restart-section')).toBeVisible();
  });

  test('Hardware no longer holds the update check and the restart', async ({ page }) => {
    await page.goto('http://esp32.local/#board');
    await expect(page.locator('.page-title')).toHaveText('Hardware');
    await expect(page.locator('#content-board #fwcheck-section')).toHaveCount(0);
    await expect(page.locator('#content-board #restart-section')).toHaveCount(0);
    await expect(page.locator('#content-board #time-section')).toHaveCount(1);
  });

  test('#ota in the address opens the Firmware page', async ({ page }) => {
    await page.goto('http://esp32.local/#ota');
    await expect(page.locator('.tab.active')).toHaveAttribute('data-target', 'ota');
    await expect(page.locator('#content-ota')).toHaveClass(/active/);
  });
});
