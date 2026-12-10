import { test, expect, Page } from '@playwright/test';
import { serveIndex } from './support/webui';

// Overview: status facts, Device panel, quick settings and quick actions. Each quick
// control drives the control of the page that owns the setting (Commands, Variables,
// Hardware, Display, Firmware), so both show the same value and the same message.
// Serves the real data/www sources (support/webui.ts) and mocks every API with page.route.

interface Variable {
  name: string; description: string; value: string; max_length: number;
  enum: string[]; driver_side: boolean; confirm: boolean;
}

interface Mock {
  vars: Record<string, string>;
  commands: string[];
  variables: Variable[];
  board: {
    id: string; label: string;
    led?: { present: boolean; on: boolean; level: number; levels: number };
    usb: { ports: { id: string; label: string }[]; port: string };
    auto_shutdown?: { on: boolean; available: boolean };
  };
  display: Record<string, unknown> | null;
  commandPosts: Record<string, unknown>[];
  variablePosts: Record<string, unknown>[];
  boardPosts: Record<string, unknown>[];
  displayPosts: Record<string, unknown>[];
  restarts: number;
}

function variable(name: string, value: string): Variable {
  return { name, description: name, value, max_length: 10, enum: [], driver_side: false, confirm: false };
}

function display(): Record<string, unknown> {
  return {
    available: true, has_button: true, default_pins: { sda: 8, scl: 9 },
    enabled: true, sda: 8, scl: 9, address: 60, brightness: 2, rotate_180: false,
    pixel_shift: true, auto_off_min: 0, history: true, button: true,
    night_dim: false, night_schedule: false, night_start_min: 1320, night_end_min: 420,
    page_return: 0, page_network: true, page_nut: true, page_system: true,
    page_vu: true, page_flow: true, page_terminal: true, page_life: true, admin_qr: true,
  };
}

function fullMock(): Mock {
  return {
    vars: {
      'ups.status': 'OL', 'battery.charge': '100', 'battery.runtime': '3900',
      'ups.load': '15', 'input.voltage': '230', 'output.voltage': '229',
      'ups.mfr': 'EATON', 'ups.model': 'Eaton 3S 700', 'ups.beeper.status': 'enabled',
    },
    commands: ['beeper.enable', 'beeper.disable', 'beeper.mute', 'test.battery.start.quick'],
    variables: [variable('battery.charge.low', '20'), variable('battery.runtime.low', '180')],
    board: {
      id: 'esp32s3_devkit', label: 'ESP32-S3 DevKitC-1',
      led: { present: true, on: true, level: 3, levels: 5 },
      usb: { ports: [{ id: 'otg', label: 'USB OTG' }], port: 'otg' },
      auto_shutdown: { on: false, available: true },
    },
    display: display(),
    commandPosts: [], variablePosts: [], boardPosts: [], displayPosts: [], restarts: 0,
  };
}

let mock: Mock;

async function routeAll(page: Page) {
  await serveIndex(page);
  await page.route('**/api/config', route => route.fulfill({ json: {} }));
  await page.route('**/api/system-status', route => route.fulfill({
    json: {
      version: '9.9.9-test', uptime_s: 3700,
      network: { type: 'wifi', ssid: 'lab', rssi: -58, ip: '192.168.1.50' },
      wifi: { status: 'Connected', ssid: 'lab', ip: '192.168.1.50' }, ups: { status: 'Connected' },
    },
  }));
  await page.route('**/api/auth/status', route => route.fulfill({
    json: { configured: true, authenticated: true, ap_mode: false, username: 'admin' },
  }));
  await page.route('**/api/ups-vars', route => route.fulfill({ json: mock.vars }));
  await page.route('**/api/ups/commands', route => route.fulfill({
    json: {
      connected: true,
      commands: mock.commands.map(name => ({ name, description: name, destructive: false })),
    },
  }));
  await page.route('**/api/ups/command', route => {
    mock.commandPosts.push(route.request().postDataJSON());
    return route.fulfill({ json: { success: true } });
  });
  await page.route('**/api/ups/variables', route => route.fulfill({
    json: { connected: true, variables: mock.variables },
  }));
  await page.route('**/api/ups/variable', route => {
    const body = route.request().postDataJSON() as { name: string; value: string };
    mock.variablePosts.push(body);
    const v = mock.variables.find(x => x.name === body.name);
    if (v) v.value = body.value;
    return route.fulfill({ json: { success: true, value: body.value } });
  });
  await page.route('**/api/board', route => {
    const req = route.request();
    if (req.method() === 'GET') return route.fulfill({ json: mock.board });
    const body = req.postDataJSON() as Record<string, unknown>;
    mock.boardPosts.push(body);
    if (typeof body.led_on === 'boolean' && mock.board.led) mock.board.led.on = body.led_on;
    if (typeof body.auto_shutdown === 'boolean' && mock.board.auto_shutdown) {
      mock.board.auto_shutdown.on = body.auto_shutdown;
    }
    return route.fulfill({ json: { success: true, restart: false } });
  });
  await page.route('**/api/display', route => {
    const req = route.request();
    if (req.method() === 'GET') {
      if (!mock.display) return route.fulfill({ status: 404, body: 'Not found' });
      return route.fulfill({ json: mock.display });
    }
    const body = req.postDataJSON() as Record<string, unknown>;
    mock.displayPosts.push(body);
    Object.assign(mock.display!, body);
    return route.fulfill({ json: { success: true } });
  });
  await page.route('**/api/system/restart', route => {
    mock.restarts++;
    return route.fulfill({ json: { success: true, restart: true } });
  });
}

// The checkbox is hidden behind the slider: click the switch, as a user does
async function toggle(page: Page, id: string) {
  await page.locator(`label.switch:has(#${id})`).click();
}

async function openTab(page: Page, target: string) {
  await page.locator(`button.tab[data-target="${target}"]`).click();
  await expect(page.locator(`#content-${target}`)).toHaveClass(/active/);
}

test.describe('Overview', () => {
  test.beforeEach(async ({ page }) => {
    mock = fullMock();
    await routeAll(page);
  });

  test('status facts, model without the manufacturer twice, Device panel', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await expect(page.locator('#ups-model')).toHaveText('Eaton 3S 700');
    await expect(page.locator('#ups-runtime')).toHaveText('1 h 05 min');
    await expect(page.locator('#ups-input-v')).toHaveText('230');
    await expect(page.locator('#ups-output-v')).toHaveText('229');
    await expect(page.locator('#ups-beeper')).toHaveText('enabled');

    await expect(page.locator('#ov-network-label')).toHaveText('Wi-Fi');
    await expect(page.locator('#ov-network')).toHaveText('lab · -58 dBm');
    await expect(page.locator('#ov-ip')).toHaveText('192.168.1.50');
    await expect(page.locator('#ov-firmware')).toHaveText('9.9.9-test');
    await expect(page.locator('#ov-uptime')).not.toHaveText('--');

    // The full table stays on the page, open
    await expect(page.locator('details.ov-all')).toHaveAttribute('open', '');
    await expect(page.locator('#ups-table-body tr').first()).toBeVisible();
  });

  test('every quick setting and action is shown when its page has the control', async ({ page }) => {
    await page.goto('http://esp32.local/');
    for (const id of ['ov-row-beeper', 'ov-row-charge-low', 'ov-row-runtime-low', 'ov-row-autosd',
      'ov-row-display', 'ov-row-led', 'ov-row-test', 'ov-row-restart']) {
      await expect(page.locator(`#${id}`), id).toBeVisible();
    }
    await expect(page.locator('#ov-quick-empty')).toBeHidden();
    await expect(page.locator('#ov-charge-low')).toHaveValue('20');
    await expect(page.locator('#ov-runtime-low')).toHaveValue('180');
    await expect(page.locator('#ov-autosd')).not.toBeChecked();
    await expect(page.locator('#ov-led')).toBeChecked();
    await expect(page.locator('#ov-display')).toBeChecked();
    await expect(page.locator('#ov-display-level')).toHaveValue('2');
  });

  test('a UPS without the commands and variables, a board without LED nor display', async ({ page }) => {
    mock.commands = [];
    mock.variables = [];
    delete mock.board.led;
    delete mock.board.auto_shutdown;
    mock.display = null;
    await page.goto('http://esp32.local/');
    // The automatic shutdown is a firmware feature: the Hardware page always has it
    await expect(page.locator('#ov-row-autosd')).toBeVisible();
    await expect(page.locator('#ov-row-restart')).toBeVisible();
    for (const id of ['ov-row-beeper', 'ov-row-charge-low', 'ov-row-runtime-low',
      'ov-row-display', 'ov-row-led', 'ov-row-test']) {
      await expect(page.locator(`#${id}`), id).toBeHidden();
    }
    await expect(page.locator('#ov-quick-empty')).toBeHidden();
  });

  test('beeper and quick test run the command of the Commands page', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await page.locator('#ov-beeper-disable').click();
    await expect.poll(() => mock.commandPosts.length).toBe(1);
    expect(mock.commandPosts[0]).toMatchObject({ name: 'beeper.disable' });
    await expect(page.locator('#ov-beeper-result')).toContainText('Command sent');

    await page.locator('#ov-test-quick').click();
    await expect.poll(() => mock.commandPosts.length).toBe(2);
    expect(mock.commandPosts[1]).toMatchObject({ name: 'test.battery.start.quick' });
  });

  test('low battery threshold: Apply on the Overview saves it, the Variables page shows it', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await page.locator('#ov-charge-low').fill('30');
    await page.locator('#ov-charge-low-apply').click();
    await expect.poll(() => mock.variablePosts.length).toBe(1);
    expect(mock.variablePosts[0]).toMatchObject({ name: 'battery.charge.low', value: '30' });
    await expect(page.locator('#ov-charge-low-result')).not.toBeEmpty();

    await openTab(page, 'settings');
    await expect(page.locator('.set-row[data-var="battery.charge.low"] .set-current')).toContainText('30');
  });

  test('automatic shutdown and LED: the Overview switch saves it, the Hardware page follows', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await expect(page.locator('#ov-row-autosd')).toBeVisible();
    await toggle(page, 'ov-autosd');
    await expect.poll(() => mock.boardPosts.length).toBe(1);
    expect(mock.boardPosts[0]).toMatchObject({ auto_shutdown: true });

    await toggle(page, 'ov-led');
    await expect.poll(() => mock.boardPosts.length).toBe(2);
    expect(mock.boardPosts[1]).toMatchObject({ led_on: false });

    await openTab(page, 'board');
    await expect(page.locator('#autosd-on')).toBeChecked();
    await expect(page.locator('#led-on')).not.toBeChecked();
  });

  test('a change on the Hardware page shows on the Overview', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await openTab(page, 'board');
    await toggle(page, 'led-on');
    await expect.poll(() => mock.boardPosts.length).toBe(1);
    await openTab(page, 'ups');
    await expect(page.locator('#ov-led')).not.toBeChecked();
  });

  test('display: switch and brightness save through the Display page', async ({ page }) => {
    await page.goto('http://esp32.local/');
    await expect(page.locator('#ov-row-display')).toBeVisible();
    await page.locator('#ov-display-level').selectOption('4');
    await expect.poll(() => mock.displayPosts.length).toBe(1);
    expect(mock.displayPosts[0]).toMatchObject({ brightness: 4 });

    await toggle(page, 'ov-display');
    await expect.poll(() => mock.displayPosts.length).toBe(2);
    expect(mock.displayPosts[1]).toMatchObject({ enabled: false });

    await openTab(page, 'display');
    await expect(page.locator('#display-enabled')).not.toBeChecked();
  });

  test('restart: same confirmation and request as the Firmware page', async ({ page }) => {
    await page.goto('http://esp32.local/');
    let dialogs = 0;
    page.on('dialog', d => { dialogs++; void d.dismiss(); });
    await page.locator('#ov-restart').click();
    expect(dialogs).toBe(1);
    expect(mock.restarts).toBe(0);

    page.removeAllListeners('dialog');
    page.on('dialog', d => void d.accept());
    await page.locator('#ov-restart').click();
    await expect.poll(() => mock.restarts).toBe(1);
  });
});
