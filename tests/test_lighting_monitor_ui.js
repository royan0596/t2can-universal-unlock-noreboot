'use strict';
// Run with node tests/test_lighting_monitor_ui.js. No browser, network or hardware.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const stats = '/api/lighting/stats', monitor = '/api/summon/monitor';
const update = '/api/lighting/update?';
const lights = (fields = {}) => ({
  ok: true, previewOnly: true, supported: true, stalkSupported: true, blocked: false,
  highBeamStrobe: false, rearFogStrobe: false, highBeamStrobeRunning: false,
  rearFogStrobeRunning: false, highBeamEvents: 0, rearFogEvents: 0, ...fields
});
const session = (fields = {}) => ({
  ok: true, readOnly: true, distanceKnown: false, state: 'active', ageMs: 20, validForMs: 650, ...fields
});
const flush = () => new Promise(resolve => setImmediate(resolve));

function fixture(file, cn) {
  const html = fs.readFileSync(path.resolve(__dirname, '..', file), 'utf8');
  for (const script of html.matchAll(/<script\b[^>]*>([\s\S]*?)<\/script>/gi))
    new vm.Script(script[1], {filename: file});
  function section(start, end) {
    const a = html.indexOf(start), b = html.indexOf(end, a);
    assert(a >= 0 && b > a, 'Missing ' + start);
    return html.slice(a, b);
  }
  const markup = section('<section class="panel" id="panelLighting">', '<section class="panel" id="panelBatteryPreheat">');
  assert.equal((html.match(/data-panel="panelLighting"/g) || []).length, 1);
  assert.equal((markup.match(/<input /g) || []).length, 2);
  assert.doesNotMatch(markup.slice(markup.indexOf('id="summonMonitor"')), /<(input|select|button|form|a)\b/);
  assert.match(markup, cn ? /不发 CAN，不驱动车灯/ : /No CAN transmission or lamp control/);
  assert.match(markup, cn ? /会话状态不代表车辆是否移动/ : /does not indicate vehicle movement/);
  assert.match(markup, cn ? /未知不等于空闲/ : /Unknown does not mean idle/);
  const elements = {};
  for (const match of markup.matchAll(/<[^>]*\bid="([^"]+)"[^>]*>([^<]*)/g)) {
    const [, id, textContent] = match;
    assert(!elements[id], 'Duplicate ID ' + id);
    elements[id] = {id, textContent, checked: /\bchecked\b/.test(match[0]), disabled: /\bdisabled\b/.test(match[0])};
  }
  const high = elements.lightingHighStrobe, fog = elements.lightingRearFog;
  for (const input of [high, fog]) assert(input.disabled && !input.checked);
  const panel = elements.panelLighting;
  panel.classList = new Set();
  panel.classList.remove = panel.classList.delete;
  panel.classList.contains = panel.classList.has;
  panel.dataset = {};
  panel.addEventListener = () => {};
  const row = {dataset: {panel: 'panelLighting'}}, back = {closest: () => panel};
  const mounted = () => panel.classList.contains('show') ? panel : null;
  let visibility;
  const document = {
    hidden: false, getElementById: id => elements[id],
    querySelector: selector => selector === '.panel.show' && mounted(),
    querySelectorAll(selector) {
      if (selector === '[data-panel]') return [row];
      if (selector === '.backbtn') return [back];
      if (selector === '.panel.show') return mounted() ? [panel] : [];
      throw Error(selector);
    },
    addEventListener(type, callback) { assert.equal(type, 'visibilitychange'); visibility = callback; }
  };
  let now = 10000, id = 0;
  const timers = new Map(), requests = [];
  function advance(ms) {
    now += ms;
    for (const [key, timer] of timers) if (timer.at <= now) {timers.delete(key); timer.fn();}
  }
  const env = vm.createContext({
    document, window: {__t2ProfileId:3, __t2TopologyId:2},
    universalBootReady: true, otaUploading: false, downloadInProgress: false,
    Date: {now: () => now}, AbortController, ok() {}, tuPollAfterMotion() {},
    setTimeout(fn, ms) {timers.set(++id, {fn, at:now + ms}); return id;},
    clearTimeout(key) {timers.delete(key);},
    fetch(url, options) {
      const method = options.method || 'GET';
      return new Promise((resolve, reject) => requests.push({
        url, method, options,
        send(data, status = 200) {resolve({ok: status >= 200 && status < 300, status, json: async () => data});},
        // Route handler output to the real panel without filling in missing fields.
        sendRaw(raw, status = 200) {
          assert.equal(typeof raw, 'string', 'Expected a JSON response body');
          assert(Number.isInteger(status) && status >= 100 && status <= 599, 'Invalid HTTP status');
          const body = JSON.parse(raw);
          assert(body && typeof body === 'object' && !Array.isArray(body), 'Expected a JSON object');
          resolve({ok:status >= 200 && status < 300, status, json:async () => body});
        },
        fail() {reject(Error('offline'));}
      }));
    }
  });
  // Use the actual production navigation, request helpers, panel and poll dispatcher.
  vm.runInContext([
    section('const $=id=>document.getElementById(id);', ';let nagCfg=') + ';',
    section('function tuHidePanel(', 'function showPage('),
    section('function openPanel(', "$('nagAdvancedOpen').onclick="),
    section('async function jget(', 'let reconnectWatchSeq='),
    section('const lightingPanel=(()=>{', 'function forcePoll(')
  ].join('\n'), env, {filename:file});
  function take(url, method = 'GET') {
    const req = requests.shift();
    assert(req, 'Expected ' + url);
    assert.equal(req.url, url);
    assert.equal(req.method, method);
    if (method === 'GET') assert.equal(req.options.cache, 'no-store');
    return req;
  }
  function poll(force = true) {env.pollTick(force);}
  function pair() {poll(); return [take(stats), take(monitor)];}
  async function sample(a = lights(), b = session()) {
    const [r,s] = pair(); r.send(a); s.send(b); await flush();
  }
  function change(input, checked) {input.checked = checked; return input.onchange();}
  function none() {assert.deepEqual(requests.map(r => r.method+' '+r.url), []);}
  return {env, row, back, high, fog, elements, requests, take, advance, poll, pair, sample, change, none,
          hide(hidden) {document.hidden = hidden; visibility();}};
}

async function run(file, cn) {
  const f = fixture(file, cn);
  const {env, row, back, high, fog, elements: el, none, take, advance, poll, pair, sample, change, hide} = f;
  const unknown = cn ? '未知' : 'Unknown', active = cn ? '会话中' : 'Active', idle = cn ? '空闲' : 'Idle';
  const status = el.lightingStatus, state = el.summonMonitorState;
  // Existing helper callers get exactly the original fetch options (no signal field).
  const read = env.jget('fixture:read'), write = env.featurePostJson('fixture:write');
  const a = take('fixture:read'), b = take('fixture:write','POST');
  assert.deepEqual({...a.options}, {cache:'no-store'});
  assert.deepEqual({...b.options}, {method:'POST'});
  a.send({}); b.send({}); await Promise.all([read, write]);
  row.onclick();
  assert(high.disabled && fog.disabled);
  await change(high,true); none();
  const [first, observation] = pair();
  poll(); none(); // deduplicate pending reads
  assert(first.options.signal && observation.options.signal);
  first.send(lights()); observation.send(session()); await flush();
  assert(!high.checked && !fog.checked && !high.disabled && !fog.disabled);
  assert.equal(state.textContent,active);
  poll(false); none();
  advance(650); assert.equal(state.textContent,unknown);
  await sample(lights({stalkSupported:false}), session({state:'idle'}));
  assert(high.disabled && !fog.disabled);
  assert.equal(state.textContent,idle);
  await change(high,true); none();
  for (const [profile,topology] of [[2,2],[3,3],[0,0]]) {
    Object.assign(env.window, {__t2ProfileId:profile,__t2TopologyId:topology});
    await sample(); assert(high.disabled && fog.disabled);
    await change(fog,true); none();
  }
  Object.assign(env.window, {__t2ProfileId:3,__t2TopologyId:2});
  for (const bad of [{supported:false},{blocked:true},{ok:false},{previewOnly:false},{highBeamEvents:-1},{blocked:null}]) {
    await sample(lights(bad)); assert(high.disabled && fog.disabled);
    await change(high,true); none();
  }
  await sample();
  const [slow, live] = pair(); live.send(session()); await flush();
  const enabling = change(high,true);
  assert(high.disabled && fog.disabled);
  await change(fog,true);
  const enable = take(update+'highBeamStrobe=1','POST'); none();
  enable.send(lights({highBeamStrobe:true})); await enabling;
  slow.send(lights()); await flush();
  assert(high.checked && !fog.checked && !fog.disabled, 'stale read overwrote write');
  const enableFog = change(fog,true);
  take(update+'rearFogStrobe=1','POST').send(lights({highBeamStrobe:true,rearFogStrobe:true}));
  await enableFog;
  await sample(lights({highBeamStrobe:true,rearFogStrobe:true,highBeamStrobeRunning:true,highBeamEvents:3}));
  assert.match(el.lightingHighState.textContent, cn ? /预览中.*3/ : /Preview running.*3/);
  await sample(lights({highBeamStrobe:true,rearFogStrobe:true,blocked:true}));
  assert(!high.disabled && !fog.disabled);
  const off = change(high,false);
  take(update+'highBeamStrobe=0','POST').send(lights({rearFogStrobe:true,blocked:true})); await off;
  assert(high.disabled && !fog.disabled && fog.checked);
  const offFog = change(fog,false);
  take(update+'rearFogStrobe=0','POST').send(lights({blocked:true})); await offFog;
  assert(!high.checked && !fog.checked && high.disabled && fog.disabled);
  await sample();
  const failed = change(high,true);
  take(update+'highBeamStrobe=1','POST').send({error:'blocked'},409); await failed;
  assert.match(status.textContent,cn ? /写入未确认.*未知/ : /not confirmed.*unknown/);
  assert(high.indeterminate && !high.disabled && fog.disabled);
  await change(fog,true); none();
  const retryOff = change(high,false);
  take(update+'highBeamStrobe=0','POST').send(lights()); await retryOff;
  assert(!high.indeterminate && !high.checked);
  const [lost, silent] = pair(); lost.fail(); silent.fail(); await flush();
  assert(high.disabled && fog.disabled && status.textContent.includes(unknown.toLowerCase()));
  assert.equal(state.textContent, unknown);
  await sample(); advance(2000); assert(high.disabled && fog.disabled);
  const [hung, late] = pair(); advance(2000); await flush();
  assert(hung.options.signal.aborted && late.options.signal.aborted);
  hung.send(lights()); late.send(session()); await flush();
  assert(high.disabled && fog.disabled); assert.equal(state.textContent,unknown);
  for (const invalid of [{ok:false},{readOnly:false},{state:'unknown'},{state:'moving'},{distanceKnown:true},
      {ageMs:null},{ageMs:-1},{ageMs:2500},{validForMs:0},{validForMs:751},{validForMs:null},{validForMs:0.5}]) {
    await sample(lights(),session(invalid));
    assert.equal(state.textContent,unknown);
    assert.equal(el.summonMonitorDistance.textContent,unknown);
  }
  const [r,s] = pair(); advance(90); r.send(lights()); s.send(session({validForMs:100})); await flush();
  assert.equal(state.textContent,active); advance(10); assert.equal(state.textContent,unknown);
  await sample(lights(),session({ageMs:2490})); advance(10); assert.equal(state.textContent,unknown);
  const [r2,s2] = pair(); advance(50); r2.send(lights()); s2.send(session({validForMs:40})); await flush();
  assert.equal(state.textContent,unknown);
  const [old,oldSession] = pair(); hide(true); poll(); none();
  hide(false); await sample(lights({blocked:true}),session({state:'idle'}));
  old.send(lights()); oldSession.send(session()); await flush();
  assert(high.disabled && fog.disabled); assert.equal(state.textContent,idle);
  const [closing, closingSession] = pair(); back.onclick(); row.onclick();
  closing.send(lights()); closingSession.send(session()); await flush();
  assert(high.disabled && fog.disabled); assert.equal(state.textContent,unknown);
  none();
  console.log('PASS '+file+': panel, permissions, lockouts, HTTP errors, expiry, races and read-only session');
}

module.exports = {fixture, flush, stats, monitor, update};
if (require.main === module) {
  let complete = false;
  process.once('beforeExit', () => {
    if (!complete) {console.error('Unit VM did not finish'); process.exitCode = 1;}
  });
  (async () => {
    await run('dashboard_source.html',false);
    await run('zh-CN/dashboard_source_zh-CN.html',true);
    complete = true;
  })().catch(error => {console.error(error); process.exitCode=1;});
}
