'use strict';
// Real bilingual panel logic in a minimal DOM/transport; no CAN or network.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict'),path=require('node:path');
const files=['dashboard_source.html','zh-CN/dashboard_source_zh-CN.html'];
const flush=()=>new Promise(r=>setImmediate(r));
const valid=(v={})=>({ok:true,enabled:false,supported:true,active:false,rx309:0,rx3db:0,echoOk:0,echoFail:0,hbOk:0,hbFail:0,busy:0,gated:0,...v});
async function test(file){
 const html=fs.readFileSync(path.resolve(__dirname,'..',file),'utf8');
 const part=(a,b)=>{let start=html.indexOf(a),end=html.indexOf(b,start);assert(start>=0&&end>start);return html.slice(start,end)};
 const src=part('const lightingPanel=(()=>{','const pollLast=');
 const ids=['lightingHighStrobe','lightingRearFog','lightingHighState','lightingFogState','lightingStatus','summonMonitorState','summonRangeToggle','summonRangeState','summonRangeStatus'];
 const nodes=Object.fromEntries(ids.map(id=>[id,{checked:false,disabled:true,indeterminate:false,textContent:''}]));
 let shown=true,hidden=false,time=10000,seq=0,events={},requests=[],timers=new Map();
 const ctx=vm.createContext({
  document:{getElementById:id=>nodes[id],get hidden(){return hidden},addEventListener:(name,fn)=>events[name]=fn},
  window:{__t2ProfileId:3,__t2TopologyId:2},Date:{now:()=>time},AbortController,
  universalBootReady:true,otaUploading:false,downloadInProgress:false,
  activePanelId:()=>shown?'panelLighting':'', '$':id=>nodes[id],
  setTimeout:(fn,ms)=>{const n=++seq;timers.set(n,{fn,at:time+ms});return n},clearTimeout:n=>timers.delete(n),
  jget:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject})),
  featurePostJson:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject}))
 });
 vm.runInContext(src,ctx,{filename:file});
 const run=()=>vm.runInContext('lightingPanel.refresh()',ctx);
 const take=url=>{let index=requests.findIndex(r=>r.url===url);assert(index>=0,'Missing '+url+' '+requests.map(x=>x.url));return requests.splice(index,1)[0]};
 const drain=()=>{for(let req of requests.splice(0)) req.reject(Error('not tested'));};
 const range='/api/summon/range';
 run();let first=take(range);drain();first.resolve(valid());await flush();
 assert.equal(nodes.summonRangeToggle.disabled,false,'real API status enables toggle');
 assert.equal(nodes.summonRangeToggle.checked,false);
 assert.match(nodes.summonRangeState.textContent,/0x309/);
 // Send disabled->enabled, verify POST and explicit success confirmation.
 nodes.summonRangeToggle.checked=true;let change=nodes.summonRangeToggle.onchange();let post=take(range+'?enabled=1');
 assert(nodes.summonRangeToggle.disabled);post.resolve(valid({enabled:true,echoOk:4}));await change;
 assert.equal(nodes.summonRangeToggle.checked,true);assert.match(nodes.summonRangeState.textContent,/4/);
 // Invalid actual payload must not count as confirmed, nor show an available toggle.
 run();take(range).resolve({ok:true,sru:valid()});drain();await flush();
 assert(nodes.summonRangeToggle.disabled&&nodes.summonRangeToggle.indeterminate);
 run();take(range).resolve(valid());drain();await flush();
 assert(!nodes.summonRangeToggle.disabled);
 // Uncertain POST: do not claim enabled, demand fresh status.
 nodes.summonRangeToggle.checked=true;change=nodes.summonRangeToggle.onchange();take(range+'?enabled=1').reject(Error('lost'));await change;
 assert(nodes.summonRangeToggle.disabled&&nodes.summonRangeToggle.indeterminate);
 run();take(range).resolve(valid());drain();await flush();
 assert(!nodes.summonRangeToggle.checked&&!nodes.summonRangeToggle.disabled);
 // Old read that resolves after leaving panel must not resurrect controls.
 run();let pending=take(range);drain();shown=false;vm.runInContext('lightingPanel.leave()',ctx);pending.resolve(valid({enabled:true}));await flush();
 assert(nodes.summonRangeToggle.disabled&&nodes.summonRangeToggle.indeterminate);
 shown=true;run();take(range).resolve(valid());drain();await flush();
 assert(!nodes.summonRangeToggle.disabled);
 // Unsupported profile: no range request; stale status revoked on leave.
 ctx.window.__t2ProfileId=2;vm.runInContext('lightingPanel.leave()',ctx);run();
 assert(!requests.some(r=>r.url.startsWith(range)),'unsupported profile range request');drain();
 assert(nodes.summonRangeToggle.disabled);
 console.log('PASS '+file+' range GET/POST, invalid JSON, lost reply, stale reply, profile gate');
}
(async()=>{for(const file of files)await test(file)})().catch(e=>{console.error(e);process.exitCode=1});



