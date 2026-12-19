'use strict';
// Real lighting API UI contract; no browser, network, CAN or hardware.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict'),path=require('node:path');
const flush=()=>new Promise(r=>setImmediate(r));
const status=(v={})=>({ok:true,supported:true,stalkSupported:true,transportReady:true,apForcedHighBeam:false,highBeamStrobe:false,rearFogStrobe:false,highBeamStrobeRunning:false,rearFogStrobeRunning:false,dynamicBrakeMode:0,running:false,apActive:false,bus:'CAN A',txOk:0,txFail:0,...v});
async function test(file){
 const html=fs.readFileSync(path.resolve(__dirname,'..',file),'utf8');
 const part=(a,b)=>{let s=html.indexOf(a),e=html.indexOf(b,s);assert(s>=0&&e>s);return html.slice(s,e)};
 const src=part('const lightingPanel=(()=>{','const pollLast=');
 const ids=['lightingHighStrobe','lightingRearFog','lightingHighState','lightingFogState','lightingStatus','summonMonitorState','summonMonitorDistance','summonRangeToggle','summonRangeState','summonRangeStatus'];
 const nodes=Object.fromEntries(ids.map(id=>[id,{checked:false,disabled:true,indeterminate:false,textContent:''}]));
 let shown=true,hidden=false,time=10000,requests=[],seq=0,timers=new Map(),events={};
 const ctx=vm.createContext({document:{getElementById:id=>nodes[id],get hidden(){return hidden},addEventListener:(n,f)=>events[n]=f},window:{__t2ProfileId:3,__t2TopologyId:2},Date:{now:()=>time},AbortController,universalBootReady:true,otaUploading:false,downloadInProgress:false,activePanelId:()=>shown?'panelLighting':'','$':id=>nodes[id],setTimeout:(fn,ms)=>{let n=++seq;timers.set(n,{fn,at:time+ms});return n},clearTimeout:n=>timers.delete(n),jget:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject})),featurePostJson:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject}))});
 vm.runInContext(src,ctx,{filename:file});
 const refresh=()=>vm.runInContext('lightingPanel.refresh()',ctx);
 const take=url=>{let i=requests.findIndex(r=>r.url===url);assert(i>=0,'Missing '+url+' have '+requests.map(x=>x.url));return requests.splice(i,1)[0]};
 const drain=()=>requests.splice(0).forEach(r=>r.reject(Error('untested')));
 const stats='/api/lighting/stats',monitor='/api/summon/monitor',range='/api/summon/range';
 refresh();const [light,session,rangeRead]=[take(stats),take(monitor),take(range)];drain();
 light.resolve(status({highBeamStrobe:true,txOk:2,txFail:1}));session.resolve({ok:true,readOnly:true,distanceKnown:false,state:'active',ageMs:10,validForMs:500});rangeRead.resolve({ok:true,enabled:false,supported:true,active:false,rx309:0,rx3db:0,echoOk:0,echoFail:0,hbOk:0,hbFail:0,busy:0,gated:0});
 await flush();
 assert(nodes.lightingHighStrobe.checked&&nodes.lightingHighStrobe.disabled===false);
 assert(/On/.test(nodes.lightingHighState.textContent)||/开启/.test(nodes.lightingHighState.textContent));
 assert(/2\s*\/\s*1/.test(nodes.lightingHighState.textContent));
 // Actual POST contract and confirmed response.
 nodes.lightingRearFog.checked=true;let change=nodes.lightingRearFog.onchange();let post=take('/api/lighting/update?rearFogStrobe=1');
 assert(nodes.lightingRearFog.disabled);post.resolve(status({rearFogStrobe:true,rearFogStrobeRunning:true,txOk:3}));await change;await flush();
 assert(nodes.lightingRearFog.checked&&/3/.test(nodes.lightingFogState.textContent));
 // A closed transport is reported without fabricating lamp activity.
 refresh();let next=take(stats);take(monitor);take(range);drain();next.resolve(status({transportReady:false,highBeamStrobe:true}));await flush();
 assert(nodes.lightingHighStrobe.disabled===false);assert(/Transport blocked|传输受限/.test(nodes.lightingHighState.textContent));
 // Invalid payload is not accepted as a fresh status; an already-enabled setting remains revocable.
 refresh();next=take(stats);drain();next.resolve(status({previewOnly:true,transportReady:null}));await flush();
 assert(nodes.lightingHighStrobe.checked&&!nodes.lightingHighStrobe.disabled);
 // Lost POST remains unconfirmed; fresh read resolves it.
 nodes.lightingHighStrobe.checked=false;change=nodes.lightingHighStrobe.onchange();take('/api/lighting/update?highBeamStrobe=0').reject(Error('lost'));await change;
 assert(nodes.lightingHighStrobe.checked&&!nodes.lightingHighStrobe.disabled);
 refresh();const fresh=take(stats);drain();fresh.resolve(status({highBeamStrobe:false}));await flush();
 assert(!nodes.lightingHighStrobe.checked&&!nodes.lightingHighStrobe.disabled);
 // Leaving panel revokes stale state; unsupported profile makes no calls.
 shown=false;vm.runInContext('lightingPanel.leave()',ctx);assert(nodes.lightingHighStrobe.disabled);
 ctx.window.__t2ProfileId=2;refresh();assert(!requests.some(r=>r.url.startsWith(range)||r.url.startsWith(stats)||r.url.startsWith(monitor)));drain();
 console.log('PASS '+file+' real lighting status/POST, transport gate, stale response, lost POST, panel leave');
}
(async()=>{for(const file of ['dashboard_source.html','zh-CN/dashboard_source_zh-CN.html'])await test(file)})().catch(e=>{console.error(e);process.exitCode=1});









