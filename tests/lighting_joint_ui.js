'use strict';
// Consume the response bodies captured from the C++ handlers, not the unit
// suite's sample()/lights()/session() helpers. No HTTP server or CAN traffic.
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {fixture, flush, stats, monitor, update} = require('./test_lighting_monitor_ui.js');
const records = new Map(), used = new Set();
for (const line of fs.readFileSync(process.argv[2], 'utf8').trimEnd().split(/\r?\n/)) {
  const parts = line.split('\t');
  assert.equal(parts.length, 4);
  const [name, kind, status, raw] = parts, key = name+':'+kind;
  assert(!records.has(key), 'duplicate '+key);
  assert.equal(status, name==='denied'?'409':'200');
  records.set(key, {status:Number(status), raw});
}
function body(name, kind) {
  const key = name+':'+kind;
  assert(records.has(key), 'missing '+key);
  used.add(key);
  return records.get(key);
}
function dispatch(req, name, kind) {
  const response = body(name,kind);
  req.sendRaw(response.raw,response.status);
}

// Expected facts, NOT response objects: state, preview blocked, TTL, oldest age.
const cases = {
  no_session_data:['unknown',false,0,null], both_fresh_idle:['idle',false,750,0],
  at_first_expiry:['unknown',false,0,750], session_active:['active',true,750,0],
  usb_hold:['unknown',true,0,0], usb_idle:['unknown',true,0,0],
  short_limits:['idle',false,10,2450], long_limits:['idle',false,10,2490],
  wrap:['idle',false,730,45], zero_timestamp:['unknown',false,0,null],
  missing_spr:['unknown',false,0,null], latch_disagrees:['unknown',false,0,0],
  maintenance:['unknown',true,0,0]
};
for (const [suffix,delta] of [['before',-1],['at',0],['after',1]]) {
  for (const [key,deadline] of [['aca',750],['spr',2500]]) {
    cases[key+'_'+suffix]=[delta<0?'idle':'unknown',false,delta<0?1:0,deadline+delta];
    // Freshness is inclusive in priority, but a session requires positive TTL.
    cases[key+'_one_'+suffix]=['unknown',delta<=0,0,deadline+delta];
  }
  cases['gear_'+suffix]=['idle',delta>0,750,0];
}

// B4: uncertain writes. These are scheduling faults in a fake transport, not
// claims about the outcome on a controller. Only a fresh read can resolve it.
async function uncertainWrites(file, cn) {
  const {row, back, high, fog, elements, take, none, change, poll, pair, advance, hide} = fixture(file, cn);
  async function readback(name='off_saved') {
    const [l,s]=pair();
    dispatch(l,name,'lights'); dispatch(s,name,'session');
    await flush(); none();
  }
  const status = elements.lightingStatus;
  function unknown(input, label, other) {
    assert.match(status.textContent, cn ? /写入未确认.*未知/ : /not confirmed.*unknown/);
    assert(input.indeterminate && !input.disabled, 'Possibly enabled: keep the off request available');
    assert.match(label.textContent, cn ? /^未知.*仅可请求关闭/ : /^Unknown.*Off request only/);
    assert(other.disabled && !other.checked, 'Do not enable a different permission while uncertain');
    none();
  }
  function settled(input, enabled) {
    assert.equal(input.checked, enabled);
    assert(!input.indeterminate, 'Fresh read must resolve the permission');
    none();
  }
  row.onclick(); await readback();

  // A dropped reply need not mean the server rejected the permission.
  const lost = change(high, true);
  take(update+'highBeamStrobe=1','POST').fail();
  await lost;
  unknown(high, elements.lightingHighState, fog);
  await change(fog,true); await change(high,true); none();
  advance(500); poll(false);
  take(stats).fail(); dispatch(take(monitor),'high_saved','session'); await flush();
  unknown(high, elements.lightingHighState, fog);
  advance(500); poll(false);
  dispatch(take(stats),'high_saved','lights'); dispatch(take(monitor),'high_saved','session'); await flush();
  settled(high,true);

  // A failed off request cannot assert that the permission has been cleared.
  const failedOff = change(high, false);
  take(update+'highBeamStrobe=0','POST').fail();
  await failedOff;
  unknown(high,elements.lightingHighState,fog);
  await readback('high_saved'); settled(high,true);

  // At the precise deadline the reply is lost. Even a late, well-formed
  // success must not overwrite a newer GET showing the permission still on.
  const timeout = change(high,false);
  const late = take(update+'highBeamStrobe=0','POST');
  advance(1999); await flush();
  assert(!late.options.signal.aborted && high.disabled && fog.disabled);
  poll(); dispatch(take(monitor),'high_saved','session'); await flush(); none();
  advance(1); await timeout;
  assert(late.options.signal.aborted);
  unknown(high,elements.lightingHighState,fog);
  await readback('high_saved'); settled(high,true);
  dispatch(late,'high_off','write'); await flush(); settled(high,true);

  // A delayed enable reply also cannot turn the UI on after a newer off read.
  await readback();
  const timeoutOn = change(fog,true);
  const lateOn = take(update+'rearFogStrobe=1','POST');
  advance(2000); await timeoutOn;
  unknown(fog,elements.lightingFogState,high);
  await readback(); settled(fog,false);
  dispatch(lateOn,'fog_on','write'); await flush(); settled(fog,false);

  // Reopening before or after the old reply must invalidate the old view.
  for (const background of [false,true]) {
    const pending = change(high,true);
    const reply = take(update+'highBeamStrobe=1','POST');
    if (background) hide(true); else back.onclick();
    if (background) {poll(); none();} else row.onclick();
    advance(100); dispatch(reply,'high_on','write'); await pending;
    if (background) hide(false);
    unknown(high,elements.lightingHighState,fog);
    const [lightRead,sessionRead] = pair();
    dispatch(lightRead,'off_saved','lights'); dispatch(sessionRead,'off_saved','session'); await flush();
    settled(high,false);
  }
  console.log('PASS '+file+': B4 lost/failed POST, readback, deadline, late reply and re-entry; no automatic writes');
}

async function check(file,cn) {
  used.clear();
  const words=cn?{unknown:'未知',idle:'空闲',active:'会话中'}:{unknown:'Unknown',idle:'Idle',active:'Active'};
  const f=fixture(file,cn);
  const {row, high, fog, elements:el, pair, none, advance, take, change}=f;
  const state=el.summonMonitorState;
  row.onclick();
  async function get(name,delay=0,reverse=false) {
    const [l,s]=pair();
    if (delay) {advance(delay); await flush();}
    if (reverse) {dispatch(s,name,'session'); await flush(); dispatch(l,name,'lights');}
    else {dispatch(l,name,'lights'); await flush(); dispatch(s,name,'session');}
    await flush(); none();
    assert.equal(el.summonMonitorDistance.textContent,words.unknown);
  }
  let n=0;
  for (const [name,[wanted,blocked,ttl,age]] of Object.entries(cases)) {
    const l=JSON.parse(body(name,'lights').raw), s=JSON.parse(body(name,'session').raw);
    assert.deepEqual([s.ok,s.readOnly,s.distanceKnown,s.state,s.validForMs,s.ageMs],
                     [true,true,false,wanted,ttl,age],name);
    assert.deepEqual([l.ok,l.previewOnly,l.blocked,l.highBeamStrobe,l.rearFogStrobe,
                      l.highBeamStrobeRunning,l.rearFogStrobeRunning],
                     [true,true,blocked,false,false,false,false],name);
    await get(name,0,n++%2===1);
    assert.equal(state.textContent,words[wanted],name);
    for(const input of [high,fog]){
      assert.equal(input.disabled,blocked,name);
      assert(!input.checked && !input.indeterminate,name);
    }
    console.log(file,name,'blocked='+blocked,'state='+state.textContent,'ttl='+ttl,'age='+age);
    if(ttl>0) {
      advance(ttl-1); assert.equal(state.textContent,words[wanted],name);
      advance(1); assert.equal(state.textContent,words.unknown,name+' expiry');
    }
  }
  for (const [name,ttl] of [['aca_before',1],['spr_before',1],['short_limits',10],['long_limits',10]]) {
    await get(name,ttl-1,true); assert.equal(state.textContent,words.idle);
    advance(1); assert.equal(state.textContent,words.unknown);
    // A late response never gets a new TTL starting at its arrival time.
    await get(name,ttl); assert.equal(state.textContent,words.unknown);
  }
  // These two GETs are not atomic. Different generations must not be fused.
  const [l,s]=pair(); dispatch(l,'both_fresh_idle','lights'); dispatch(s,'no_session_data','session');
  await flush(); none();
  assert(!high.disabled && !fog.disabled);
  assert.equal(state.textContent,words.unknown);

  // B4: backend accepted a write but the browser timed out. Feed the real
  // subsequent GET, then deliver the outdated response after a newer OFF.
  await get('both_fresh_idle');
  const pending=change(high,true);
  const late=take(update+'highBeamStrobe=1','POST');
  advance(1999); none(); assert(high.disabled && fog.disabled);
  advance(1); await pending; none();
  assert(late.options.signal.aborted && high.indeterminate && fog.disabled);
  assert.match(el.lightingStatus.textContent,cn?/写入未确认/:/not confirmed/);
  await get('high_saved'); assert(high.checked && !high.indeterminate);
  async function write(input,key,on,name) {
    const p=change(input,on);
    dispatch(take(update+key+'='+(on?'1':'0'),'POST'),name,'write');
    await p; none();
    if(name!=='denied'){
      assert.equal(input.checked,on,name);
      assert(!input.indeterminate,name+' needs positive POST confirmation before a GET');
      assert.doesNotMatch(el.lightingStatus.textContent,cn?/写入未确认/:/not confirmed/);
    }
  }
  await write(high,'highBeamStrobe',false,'high_off');
  await get('off_saved'); dispatch(late,'high_on','write'); await flush();
  assert(!high.checked && !high.indeterminate);
  await write(fog,'rearFogStrobe',true,'fog_on');
  await get('fog_saved'); assert(fog.checked && !high.checked);
  await write(high,'highBeamStrobe',true,'both_on');
  await get('both_saved'); assert(fog.checked && high.checked);
  await get('preview_running');
  for(const label of [el.lightingHighState,el.lightingFogState])
    assert.match(label.textContent, cn?/预览中/:/Preview running/);
  await get('interrupted');
  assert.equal(state.textContent,words.active);
  assert(!high.disabled && !fog.disabled && high.checked && fog.checked);
  await write(fog,'rearFogStrobe',false,'fog_off_while_blocked');
  await get('fog_off_readback');
  assert(high.checked && !fog.checked && fog.disabled && !high.disabled);
  await write(high,'highBeamStrobe',false,'high_off_while_blocked');
  assert(high.disabled && fog.disabled && !high.checked && !fog.checked);
  // A server rejection after a previously permitted GET is not confirmed OFF.
  await get('off_saved');
  await write(high,'highBeamStrobe',true,'denied');
  assert(high.indeterminate && !high.disabled && fog.disabled);
  await get('recovered');
  assert(!high.checked && !fog.checked && !high.indeterminate && !fog.indeterminate);
  assert.equal(state.textContent,words.idle); none();
  await uncertainWrites(file,cn);
  assert.deepEqual([...used].sort(),[...records.keys()].sort(),'unused backend row');
  console.log('PASS',file,n,'paired conditions;',used.size,'real handler bodies; B4 + deadlines;',
              cn?'未知不等于空闲':'Unknown does not mean idle');
}
let complete=false;
process.once('beforeExit',()=>{if(!complete) {console.error('Joint VM did not finish');process.exitCode=1;}});
(async()=>{
  await check('dashboard_source.html',false);
  await check('zh-CN/dashboard_source_zh-CN.html',true);
  complete=true;
})().catch(e=>{console.error(e);process.exitCode=1;});
