// Host test of the hub's setup-page script (hub 0.15.1, SETUP_JS in the hub sketch), run against a simulated hub:
// waits through a dropped poll, shows "Connected" or the reason it failed (escaped), and after "Finish setup" opens the
// app with the sticker's code only once the phone is back on the internet. Run from the tools folder: node setup_page_test.mjs
import { readFileSync } from 'node:fs';
const ino = readFileSync(new URL('../hub/GroundwellHub/GroundwellHub.ino', import.meta.url), 'utf8');
const block = ino.slice(ino.indexOf('static const char SETUP_JS[] PROGMEM = R"JS('), ino.indexOf(')JS";', ino.indexOf('static const char SETUP_JS[]')) + 4);
const app = /#define APP_URL\s+"([^"]+)"/.exec(ino)[1];
const parts = [...block.matchAll(/R"JS\(([\s\S]*?)\)JS"/g)].map(m => m[1]);
const src = (parts[0] + app + parts[1]).replace('<script>', '').replace('</script>', '');
let fails = 0; const check = (c, m) => { if (!c) { console.log('FAIL', m); fails++; } };
function run(script) {   // script: list of /setup/status answers; then finish; images fail twice then load
  const el = { id: 'w', innerHTML: '', getAttribute: () => 'Fish <Seven>' };
  const btn = { disabled: false, onclick: null };
  const doc = { getElementById: id => id === 'w' ? el : id === 'f' ? btn : null,
    createElement: () => { const d = { set textContent(t) { d.innerHTML = t.replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;'); } }; return d; } };
  const timers = []; const loc = { href: '' }; let imgTries = 0, finishCalls = 0;
  const fetch = async (url, opt) => {
    if (url === '/setup/status') { const j = script.length ? script.shift() : { st: 'testing' }; if (j === 'down') throw new Error('offline'); return { json: async () => j }; }
    if (url === '/setup/finish' && opt.method === 'POST') { finishCalls++; return { json: async () => ({ ok: true, next: 'https://app.groundwellgrows.com/claim?c=K7M2Q9XH4T' }) }; }
    throw new Error('unexpected ' + url);
  };
  class Image { set src(v) { imgTries++; this._v = v; setTimeoutFake(() => (imgTries < 3 ? this.onerror() : this.onload()), 0); } }
  function setTimeoutFake(fn) { timers.push(fn); }
  new Function('document', 'fetch', 'setTimeout', 'Image', 'location', src)(doc, fetch, setTimeoutFake, Image, loc);
  return { el, btn, timers, loc, get imgTries() { return imgTries; }, get finishCalls() { return finishCalls; } };
}
const tick = async (r, n = 30) => { for (let i = 0; i < n; i++) { await new Promise(res => setImmediate(res)); const t = r.timers.shift(); if (t) t(); } };
// 1. testing, a dropped poll (phone off the hotspot), then ok -> finish -> waits for internet -> app with the code
let r = run([{ st: 'testing' }, 'down', { st: 'ok' }]);
await tick(r);
check(/Connected to <b>Fish &lt;Seven&gt;<\/b>/.test(r.el.innerHTML), 'connected shown, SSID escaped: ' + r.el.innerHTML);
check(typeof r.btn.onclick === 'function', 'finish button wired');
r.btn.onclick(); await tick(r, 40);
check(r.finishCalls === 1 && r.btn.disabled, 'finish posted once');
check(r.imgTries === 3 && r.loc.href === 'https://app.groundwellgrows.com/claim?c=K7M2Q9XH4T', 'opens the app with the code once the internet is back: ' + r.loc.href);
// 2. failure: the reason is shown, escaped
r = run([{ st: 'testing' }, { st: 'fail', msg: 'the password was <refused>' }]);
await tick(r);
check(/Couldn't join <b>Fish &lt;Seven&gt;<\/b>: the password was &lt;refused&gt;/.test(r.el.innerHTML) && /href=\/setup/.test(r.el.innerHTML), 'failure shown: ' + r.el.innerHTML);
console.log(fails ? `${fails} FAILED` : 'setup page: all checks passed'); process.exit(fails ? 1 : 0);
