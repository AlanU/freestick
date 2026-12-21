// Copyright (C) 2026 Alan Uthoff. zlib License (see LICENSE).
// Runs a web export of the demo project (project/) in headless Chrome, with
// simulated controllers, and checks what the demo prints. Node 22 or later;
// no packages.
//
//   node test_web.mjs <folder of the export> [--isolated]
//
// --isolated serves the pages cross-origin isolated, which exports with thread
// support need. CHROME names the browser, when it is not where it usually is.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';

const folder = process.argv[2];
const isolated = process.argv.includes('--isolated');
const chrome = process.env.CHROME || [
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  '/usr/bin/google-chrome', '/usr/bin/chromium',
  'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe',
].find((file) => fs.existsSync(file));
if (!folder || !fs.existsSync(path.join(folder, 'index.html')) || !chrome) {
  console.error('usage: node test_web.mjs <folder with index.html> [--isolated]   (needs Chrome: set CHROME)');
  process.exit(2);
}
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

// An Xbox controller in the browser's standard layout (Gamepad API).
function simulateGamepad() {
  const pad = {
    id: 'Xbox Wireless Controller (STANDARD GAMEPAD Vendor: 045e Product: 0b13)', index: 0, connected: true,
    mapping: 'standard', timestamp: 1, axes: [0, 0, 0, 0],
    buttons: Array.from({ length: 17 }, () => ({ value: 0, pressed: false, touched: false })),
    vibrationActuator: {
      playEffect: (type, effect) => { console.log(`VIBRATE ${type} ${effect.duration}`); return Promise.resolve('complete'); },
      reset: () => Promise.resolve('complete'),
    },
  };
  let pads = [pad, null, null, null];
  navigator.getGamepads = () => pads;
  window.press = (index, down) => { pad.buttons[index] = { value: down ? 1 : 0, pressed: down, touched: down }; pad.timestamp++; };
  window.unplug = () => { pads = [null, null, null, null]; };
}

// A HID gamepad with a button for A at usage 2 (WebHID). No gamepads.
function simulateHID() {
  navigator.getGamepads = () => [null, null, null, null];
  const item = (values) => ({ isConstant: false, isArray: false, isRange: false, logicalMinimum: 0, logicalMaximum: 255,
                              reportSize: 8, reportCount: 1, usages: [], ...values });
  const device = Object.assign(new EventTarget(), {
    vendorId: 0x046d, productId: 0xc216, productName: 'Logitech Dual Action', opened: false,
    open: async () => { device.opened = true; },
    collections: [{ usagePage: 1, usage: 4, children: [], inputReports: [{ reportId: 0, items: [
      item({ reportCount: 4, usages: [0x10030, 0x10031, 0x10032, 0x10035] }),
      item({ logicalMaximum: 7, reportSize: 4, usages: [0x10039] }),
      item({ isRange: true, logicalMaximum: 1, reportSize: 1, reportCount: 12, usageMinimum: 0x90001, usageMaximum: 0x9000c }),
    ] }] }],
  });
  const hid = new EventTarget();
  let allow = false; // The player cancels the first request.
  hid.getDevices = async () => [];
  hid.requestDevice = async () => {
    if (!navigator.userActivation.isActive) throw new DOMException('Must be handling a user gesture', 'SecurityError');
    const chosen = allow ? [device] : [];
    allow = true;
    return chosen;
  };
  Object.defineProperty(navigator, 'hid', { value: hid });
  window.report = (bytes) => {
    const event = new Event('inputreport');
    Object.assign(event, { device, reportId: 0, data: new DataView(new Uint8Array(bytes).buffer) });
    device.dispatchEvent(event);
  };
  window.unplug = () => { const event = new Event('disconnect'); event.device = device; hid.dispatchEvent(event); };
}

const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.png': 'image/png' };
const server = http.createServer((request, response) => {
  const name = new URL(request.url, 'http://localhost').pathname;
  const file = path.join(folder, name === '/' ? 'index.html' : path.basename(name));
  if (!fs.existsSync(file)) return response.writeHead(404).end();
  response.writeHead(200, {
    'Content-Type': types[path.extname(file)] || 'application/octet-stream',
    ...(isolated && { 'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' }),
  });
  fs.createReadStream(file).pipe(response);
});
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));

const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'freestick-web-'));
const browser = spawn(chrome, ['--headless=new', '--remote-debugging-port=0', '--no-first-run', '--enable-unsafe-swiftshader',
                               `--user-data-dir=${profile}`, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const address = await new Promise((resolve, reject) => {
  let text = '';
  browser.stderr.on('data', (data) => {
    text += data;
    const match = /DevTools listening on ws:\/\/([^/]+)/.exec(text);
    if (match) resolve(match[1]);
  });
  browser.on('exit', () => reject(new Error(`Chrome did not start:\n${text}`)));
});

let failed = 0;

/** Opens the demo in a new page and gives the test its console and helpers. */
async function run(name, simulate, test) {
  const tab = await (await fetch(`http://${address}/json/new?about:blank`, { method: 'PUT' })).json();
  const socket = new WebSocket(tab.webSocketDebuggerUrl);
  await new Promise((resolve) => { socket.onopen = resolve; });
  const waiting = new Map();
  const lines = [];
  let id = 0;
  const send = (method, params = {}) => new Promise((resolve) => {
    waiting.set(++id, resolve);
    socket.send(JSON.stringify({ id, method, params }));
  });
  socket.onmessage = ({ data }) => {
    const message = JSON.parse(data);
    if (message.id) waiting.get(message.id)(message.result);
    else if (message.method === 'Runtime.consoleAPICalled') lines.push(message.params.args.map((a) => a.value ?? a.description).join(' '));
    else if (message.method === 'Runtime.exceptionThrown') lines.push(`EXCEPTION ${message.params.exceptionDetails.exception?.description}`);
  };
  const page = {
    js: (expression) => send('Runtime.evaluate', { expression }),
    click: async (x, y) => {
      for (const type of ['mousePressed', 'mouseReleased']) {
        await send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
        await sleep(100);
      }
    },
    /** Waits until the demo has printed text, count times. */
    expect: async (text, count = 1, seconds = 10) => {
      for (let wait = 0; wait < seconds * 10; wait++) {
        if (lines.filter((line) => line.includes(text)).length >= count) return;
        await sleep(100);
      }
      throw new Error(`the demo did not print "${text}"`);
    },
  };
  try {
    await send('Runtime.enable');
    await send('Page.enable');
    await send('Emulation.setDeviceMetricsOverride', { width: 1152, height: 648, deviceScaleFactor: 1, mobile: false });
    await send('Page.addScriptToEvaluateOnNewDocument', { source: `(${simulate})()` });
    await send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/` });
    await page.expect('Godot Engine', 1, 40);
    await test(page);
    const bad = lines.find((line) => /EXCEPTION|SCRIPT ERROR|Aborted/.test(line));
    if (bad) throw new Error(bad);
    console.log(`ok - ${name}`);
  } catch (error) {
    failed++;
    console.log(`not ok - ${name}: ${error.message}\n${lines.map((line) => `    ${line}`).join('\n')}`);
  }
  socket.close();
  await fetch(`http://${address}/json/close/${tab.id}`);
}

await run('Gamepad API: connect, input, vibration, disconnect', simulateGamepad, async (page) => {
  await page.expect('Controller 1 connected: Microsoft Xbox Wireless Controller', 1, 30);
  await page.js('press(0, true)');
  await page.expect('Controller 1: A');
  await page.click(550, 46); // Vibrate
  await page.expect('VIBRATE dual-rumble 250');
  await page.js('unplug()');
  await page.expect('Controller 1 disconnected');
});

await run('WebHID: refused request, allowed controller, input, disconnect', simulateHID, async (page) => {
  await sleep(3000); // The demo has no line for "ready".
  await page.click(420, 46); // Allow a controller...
  await page.expect('Controllers allowed: 0');
  await page.click(420, 46);
  await page.expect('Controllers allowed: 1');
  await page.expect('Controller 1 connected: Logitech Dual Action');
  await page.js('report([128, 128, 128, 128, 8, 0])');
  await page.js('report([128, 128, 128, 128, 0x28, 0])');
  await page.expect('Controller 1: A');
  await page.js('unplug()');
  await page.expect('Controller 1 disconnected');
});

browser.removeAllListeners('exit');
browser.kill();
server.close();
await sleep(500);
fs.rmSync(profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
console.log(failed ? `${failed} failed` : 'All web tests passed.');
process.exit(failed ? 1 : 0);
