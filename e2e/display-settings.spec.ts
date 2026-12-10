import { test, expect, Page } from '@playwright/test';
import { serveIndex } from './support/webui';

// Display tab (docs/fork/oled-display.md). GET/POST
// /api/display are mocked with the shape of WebApiJson::displaySettingsJson(); the section
// is shown only with available:true, and every save sends all the settings.

interface DisplayJson {
  available: boolean;
  has_button: boolean;
  default_pins: { sda: number | null; scl: number | null };
  enabled: boolean;
  sda: number | null;
  scl: number | null;
  address: number;
  brightness: number;
  rotate_180: boolean;
  pixel_shift: boolean;
  auto_off_min: number;
  history: boolean;
  button: boolean;
  night_dim: boolean;
  night_schedule: boolean;
  night_start_min: number;
  night_end_min: number;
  page_return: number;
  page_network: boolean;
  page_nut: boolean;
  page_system: boolean;
  page_vu: boolean;
  page_flow: boolean;
  page_terminal: boolean;
  page_life: boolean;
  admin_qr: boolean;
}

interface Mock {
  display: DisplayJson | null;  // null: 404, as on a board without a display
  posts: Record<string, unknown>[];
  gets: number;
  postStatus: number;
  postError: string;
}

function s3Display(): DisplayJson {
  return {
    available: true, has_button: true, default_pins: { sda: 8, scl: 9 },
    enabled: false, sda: 8, scl: 9, address: 60, brightness: 2, rotate_180: false,
    pixel_shift: true, auto_off_min: 0, history: true, button: true,
    night_dim: false, night_schedule: false, night_start_min: 1320, night_end_min: 420,
    page_return: 0, page_network: true, page_nut: true, page_system: true,
    page_vu: true, page_flow: true, page_terminal: true, page_life: true, admin_qr: true,
  };
}

let mock: Mock;

async function routeAll(page: Page) {
  await serveIndex(page);
  await page.route('**/api/config', route => route.fulfill({ json: {} }));
  await page.route('**/api/system-status', route => route.fulfill({
    json: { wifi: { status: 'Connected', ssid: 'lab', ip: '192.168.1.50' }, ups: { status: 'Connected' } },
  }));
  await page.route('**/api/auth/status', route => route.fulfill({
    json: { configured: true, authenticated: true, ap_mode: false, username: 'admin' },
  }));
  await page.route('**/api/board', route => route.fulfill({
    json: {
      id: 'esp32s3_devkit', label: 'ESP32-S3 DevKitC-1',
      led: { present: true, on: true, level: 3, levels: 5 },
      usb: { ports: [{ id: 'otg', label: 'USB OTG' }], port: 'otg' },
      auto_shutdown: { on: false, available: true },
    },
  }));
  await page.route('**/api/display', route => {
    const req = route.request();
    if (req.method() === 'GET') {
      mock.gets++;
      if (!mock.display) return route.fulfill({ status: 404, body: 'Not found' });
      return route.fulfill({ json: mock.display });
    }
    const body = req.postDataJSON() as Record<string, unknown>;
    mock.posts.push(body);
    if (mock.postStatus !== 200) {
      return route.fulfill({ status: mock.postStatus, json: { error: mock.postError } });
    }
    Object.assign(mock.display!, body);
    return route.fulfill({ json: { success: true } });
  });
}

// The checkbox is hidden behind the slider: click the switch, as a user does
async function toggle(page: Page, id: string) {
  await page.locator(`label.switch:has(#${id})`).click();
}

// The page reads /api/display once at start, to show the tab, and again when the tab opens
async function openDisplayTab(page: Page) {
  await page.goto('http://esp32.local/');
  await expect.poll(() => mock.gets).toBe(1);
  await page.locator('button.tab[data-target="display"]').click();
  await expect(page.locator('#content-display')).toHaveClass(/active/);
}

test.describe('Status display section', () => {
  test.beforeEach(async ({ page }) => {
    mock = { display: s3Display(), posts: [], gets: 0, postStatus: 200, postError: '' };
    await routeAll(page);
  });

  test('shows the saved settings; Save is enabled only after a change', async ({ page }) => {
    await openDisplayTab(page);
    const section = page.locator('#display-section');
    await expect(section).toBeVisible();
    // Once at start, to show the tab, and once when the tab opens
    await expect.poll(() => mock.gets).toBe(2);
    await expect(page.locator('#display-enabled')).not.toBeChecked();
    await expect(page.locator('#display-enabled-state')).toHaveText('Off');
    await expect(page.locator('#display-sda')).toHaveValue('8');
    await expect(page.locator('#display-scl')).toHaveValue('9');
    await expect(page.locator('#display-address')).toHaveValue('60');
    await expect(page.locator('#display-auto-off')).toHaveValue('0');
    await expect(page.locator('#display-level-picker button[data-level="2"]')).toHaveAttribute('aria-checked', 'true');
    await expect(page.locator('#display-pixel-shift')).toBeChecked();
    await expect(page.locator('#display-history')).toBeChecked();
    await expect(page.locator('#row-display-button')).toBeVisible();
    await expect(page.locator('#display-button')).toBeChecked();
    await expect(page.locator('#display-default-pins')).toHaveText('SDA 8, SCL 9');
    await expect(page.locator('#display-night-mode')).toHaveValue('off');
    await expect(page.locator('#display-night-schedule')).not.toBeChecked();
    await expect(page.locator('#display-night-start')).toHaveValue('22:00');
    await expect(page.locator('#display-night-end')).toHaveValue('07:00');
    // Night mode and times sit in the night schedule box; the times wait for the switch
    await expect(page.locator('#row-display-night #display-night-mode')).toBeEnabled();
    // The choice says what the night shows: nothing, or the clock
    await expect(page.locator('#display-night-mode option')).toHaveText(['Display off', 'Night clock (brightness 1)']);
    await expect(page.locator('#row-display-night #display-night-start')).toBeDisabled();
    await expect(page.locator('#row-display-night #display-night-end')).toBeDisabled();
    await expect(page.locator('#btn-save-display')).toBeDisabled();

    await toggle(page, 'display-enabled');
    await expect(page.locator('#display-enabled-state')).toHaveText('On');
    await expect(page.locator('#btn-save-display')).toBeEnabled();
    await toggle(page, 'display-enabled');
    await expect(page.locator('#btn-save-display')).toBeDisabled();
  });

  test('Save sends every setting and applies without a restart', async ({ page }) => {
    await openDisplayTab(page);
    await toggle(page, 'display-enabled');
    await page.locator('#display-sda').fill('4');
    await page.locator('#display-scl').fill('5');
    await page.locator('#display-address').selectOption('61');
    await page.locator('#display-auto-off').selectOption('60');
    await page.locator('#display-level-picker button[data-level="5"]').click();
    await toggle(page, 'display-rotate');
    await toggle(page, 'display-pixel-shift');
    await toggle(page, 'display-history');
    await toggle(page, 'display-button');
    await page.locator('#btn-save-display').click();

    await expect(page.locator('#display-result')).toContainText('Saved · applied now');
    expect(mock.posts).toEqual([{
      enabled: true, sda: 4, scl: 5, address: 61, brightness: 5, rotate_180: true,
      pixel_shift: false, auto_off_min: 60, history: false, button: false,
      night_dim: false, night_schedule: false, night_start_min: 1320, night_end_min: 420,
      page_return: 0, page_network: true, page_nut: true, page_system: true,
      page_vu: true, page_flow: true, page_terminal: true, page_life: true, admin_qr: true,
    }]);
    await expect(page.locator('#btn-save-display')).toBeDisabled();
    await expect(page.locator('#display-level-readout')).toHaveText('Level 5');
  });

  test('night mode: level 1 or off, with a schedule', async ({ page }) => {
    await openDisplayTab(page);
    await page.locator('#display-night-mode').selectOption('dim');
    await toggle(page, 'display-night-schedule');
    await expect(page.locator('#display-night-schedule-state')).toHaveText('On');
    await expect(page.locator('#display-night-start')).toBeEnabled();
    await page.locator('#display-night-start').fill('23:00');
    await page.locator('#display-night-end').fill('06:30');
    await page.locator('#btn-save-display').click();

    await expect(page.locator('#display-result')).toContainText('Saved');
    expect(mock.posts[0]).toMatchObject({
      night_dim: true, night_schedule: true, night_start_min: 1380, night_end_min: 390,
    });
    await expect(page.locator('#btn-save-display')).toBeDisabled();
  });

  test('screens: what follows a page change and one switch per screen', async ({ page }) => {
    mock.display = { ...s3Display(), page_return: 2, page_nut: false };
    await openDisplayTab(page);
    await expect(page.locator('#display-page-return')).toHaveValue('2');
    await expect(page.locator('#display-page-network')).toBeChecked();
    await expect(page.locator('#display-page-nut')).not.toBeChecked();
    await expect(page.locator('#display-page-nut-state')).toHaveText('Off');
    await page.locator('#display-page-return').selectOption('3');
    await toggle(page, 'display-page-nut');
    await toggle(page, 'display-page-system');
    await page.locator('#btn-save-display').click();

    await expect(page.locator('#display-result')).toContainText('Saved');
    expect(mock.posts[0]).toMatchObject({
      page_return: 3, page_network: true, page_nut: true, page_system: false,
    });
  });

  test('geek screens: one switch each, and a thumbnail next to every screen', async ({ page }) => {
    mock.display = { ...s3Display(), page_life: false };
    await openDisplayTab(page);
    await expect(page.locator('#display-page-vu')).toBeChecked();
    await expect(page.locator('#display-page-life')).not.toBeChecked();
    for (const key of ['network', 'nut', 'system', 'vu', 'flow', 'terminal', 'life']) {
      const thumb = page.locator(`.display-thumb-${key}`);
      await expect(thumb).toBeVisible();
      const image = await thumb.evaluate(el => getComputedStyle(el).backgroundImage);
      expect(image, key).toContain('data:image/png;base64,');
    }
    await toggle(page, 'display-page-vu');
    await toggle(page, 'display-page-life');
    await toggle(page, 'display-page-terminal');
    await page.locator('#btn-save-display').click();

    await expect(page.locator('#display-result')).toContainText('Saved');
    expect(mock.posts[0]).toMatchObject({
      page_vu: false, page_flow: true, page_terminal: false, page_life: true,
    });
  });

  test('admin access QR code: on by default, one switch with the BOOT button', async ({ page }) => {
    await openDisplayTab(page);
    await expect(page.locator('#row-display-admin-qr')).toBeVisible();
    await expect(page.locator('#display-admin-qr')).toBeChecked();
    await expect(page.locator('#display-admin-qr-state')).toHaveText('On');
    await toggle(page, 'display-admin-qr');
    await expect(page.locator('#display-admin-qr-state')).toHaveText('Off');
    await page.locator('#btn-save-display').click();

    await expect(page.locator('#display-result')).toContainText('Saved');
    expect(mock.posts[0]).toMatchObject({ admin_qr: false, button: true });
  });

  test('a schedule that starts and ends at the same time is refused before the POST', async ({ page }) => {
    await openDisplayTab(page);
    await toggle(page, 'display-night-schedule');
    await page.locator('#display-night-start').fill('07:00');
    await page.locator('#btn-save-display').click();
    await expect(page.locator('#display-error-text')).toHaveText('Night start and end must differ');
    await expect(page.locator('#f-display-night-start')).toHaveClass(/invalid/);
    expect(mock.posts).toHaveLength(0);
  });

  test('reopening the tab keeps a form being edited', async ({ page }) => {
    await openDisplayTab(page);
    await expect.poll(() => mock.gets).toBe(2);
    await page.locator('#display-sda').fill('4');
    await page.locator('button.tab[data-target="board"]').click();
    await page.locator('button.tab[data-target="display"]').click();
    await expect.poll(() => mock.gets).toBe(3);
    await expect(page.locator('#display-sda')).toHaveValue('4');
    await expect(page.locator('#btn-save-display')).toBeEnabled();
  });

  test('client-side checks stop the POST and frame the field', async ({ page }) => {
    await openDisplayTab(page);
    await page.locator('#display-sda').fill('');
    await page.locator('#btn-save-display').click();
    await expect(page.locator('#display-error-text')).toHaveText('Enter the GPIO number of SDA');
    await expect(page.locator('#f-display-sda')).toHaveClass(/invalid/);

    await page.locator('#display-sda').fill('9');
    await expect(page.locator('#display-error')).toBeHidden();
    await page.locator('#btn-save-display').click();
    await expect(page.locator('#display-error-text')).toHaveText('GPIO 9 is used for both SDA and SCL');
    await expect(page.locator('#f-display-sda')).toHaveClass(/invalid/);
    await expect(page.locator('#f-display-scl')).toHaveClass(/invalid/);
    expect(mock.posts).toHaveLength(0);
  });

  test('a 400 of the firmware is shown inline on the field it names; the form keeps the input', async ({ page }) => {
    mock.postStatus = 400;
    mock.postError = 'GPIO 19 cannot be used for SCL: USB port of the UPS';
    await openDisplayTab(page);
    await page.locator('#display-scl').fill('19');
    await page.locator('#btn-save-display').click();
    await expect(page.locator('#display-error-text')).toHaveText(mock.postError);
    await expect(page.locator('#f-display-scl')).toHaveClass(/invalid/);
    await expect(page.locator('#f-display-sda')).not.toHaveClass(/invalid/);
    await expect(page.locator('#display-scl')).toHaveValue('19');
    expect(mock.posts).toHaveLength(1);
  });

  test('no BOOT button on the board: the row is hidden and button is sent false', async ({ page }) => {
    mock.display = { ...s3Display(), has_button: false, button: false };
    await openDisplayTab(page);
    await expect(page.locator('#row-display-button')).toBeHidden();
    await expect(page.locator('#row-display-admin-qr')).toBeHidden();
    await expect(page.locator('.display-page-row')).toHaveCount(7);
    for (const row of await page.locator('.display-page-row').all()) await expect(row).toBeHidden();
    await toggle(page, 'display-enabled');
    await page.locator('#btn-save-display').click();
    await expect(page.locator('#display-result')).toContainText('Saved');
    expect(mock.posts[0]).toMatchObject({ enabled: true, button: false });
  });
});

test.describe('Display tab on a board without a display', () => {
  test('404: the tab stays hidden', async ({ page }) => {
    mock = { display: null, posts: [], gets: 0, postStatus: 200, postError: '' };
    await routeAll(page);
    await page.goto('http://esp32.local/');
    await expect.poll(() => mock.gets).toBe(1);
    await expect(page.locator('button.tab[data-target="display"]')).toBeHidden();
    await expect(page.locator('#display-section')).toBeHidden();
  });

  test('available:false: the tab stays hidden', async ({ page }) => {
    mock = {
      display: { ...s3Display(), available: false, has_button: false, default_pins: { sda: null, scl: null } },
      posts: [], gets: 0, postStatus: 200, postError: '',
    };
    await routeAll(page);
    await page.goto('http://esp32.local/');
    await expect.poll(() => mock.gets).toBe(1);
    await expect(page.locator('button.tab[data-target="display"]')).toBeHidden();
  });
});
