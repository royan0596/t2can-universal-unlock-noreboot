'use strict';
// Read-only audit of real panel JavaScript; fake DOM, clock and transport.
// Failures below are preserved as failures; no production code is patched.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const base=path.resolve(process.argv[2]||path.join(__dirname,'..'));
const flush=()=>new Promise(resolve=>setImmediate(resolve));
const output=[];
function fixture(file){
 const text=fs.readFileSync(path.join(base,file),'utf8');
 const start=text.indexOf('const lightingPanel=(()=>{'),end=text.indexOf('const pollLast=',start);
 assert(start>=0&&end>start);
 const ids=['lightingHighStrobe','lightingRearFog','lightingHighState','lightingFogState','lightingStatus','summonMonitorState','summonMonitorDistance','summonRangeToggle','summonRangeState','summonRangeStatus'];
 const nodes=Object.fromEntries(ids.map(id=>[id,{checked:false,disabled:true,indeterminate:false,textContent:''}]));
 let shown=true,time=10000,id=0;
 const requests=[],timers=new Map();
 const context=vm.createContext({document:{getElementById:id=>nodes[id],hidden:false,addEventListener(){}},window:{__t2ProfileId:3,__t2TopologyId:2},Date:{now:()=>time},AbortController,
 universalBootReady:true,otaUploading:false,downloadInProgress:false,activePanelId:()=>shown?'panelLighting':'', '$':id=>nodes[id],
 setTimeout:(fn,ms)=>{timers.set(++id,{fn,at:time+ms});return id},clearTimeout:n=>timers.delete(n),
 jget:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject})),
 featurePostJson:(url,signal)=>new Promise((resolve,reject)=>requests.push({url,signal,resolve,reject}))});
 vm.runInContext(text.slice(start,end),context,{filename:file});
 function advance(ms){time+=ms;for(const [key,timer] of [...timers])if(timer.at<=time){timers.delete(key);timer.fn()}}
 function take(url){const i=requests.findIndex(r=>r.url===url);assert(i>=0,'Missing '+url);return requests.splice(i,1)[0]}
 return {nodes,context,requests,advance,take,refresh:()=>vm.runInContext('lightingPanel.refresh()',context),
 leave(){shown=false;vm.runInContext('lightingPanel.leave()',context)},enter(){shown=true},
 discardOther(){for(let i=requests.length-1;i>=0;i--)if(!requests[i].url.startsWith('/api/summon/range'))requests.splice(i,1)[0].reject(Error('not under test'))}};
}
const valid=(v={})=>({ok:true,enabled:false,supported:true,active:false,rx309:0,rx3db:0,echoOk:0,echoFail:0,hbOk:0,hbFail:0,busy:0,gated:0,...v});
async function record(file,name,fn){try{const details=await fn();output.push({file,name,result:'PASS',...details})}catch(error){output.push({file,name,result:'FAIL',error:String(error.message)})}}
module.exports={fixture,flush};
if(require.main===module)(async()=>{
 for(const file of ['dashboard_source.html','zh-CN/dashboard_source_zh-CN.html']){
  await record(file,'pending POST -> leave -> return must recover GET',async()=>{
   const f=fixture(file);f.refresh();f.take('/api/summon/range').resolve(valid());f.discardOther();await flush();
   f.nodes.summonRangeToggle.checked=true;const changing=f.nodes.summonRangeToggle.onchange();const post=f.take('/api/summon/range?enabled=1');
   f.leave();f.enter();f.refresh();f.discardOther();post.resolve(valid({enabled:true}));await changing;await flush();
   f.refresh();f.discardOther();f.advance(5000);await flush();f.refresh();f.discardOther();
   const rangeReads=f.requests.filter(r=>r.url==='/api/summon/range').length;
   assert(rangeReads>0,`No new range GET after old POST settled and 5 s elapsed; disabled=${f.nodes.summonRangeToggle.disabled}`);
  });
  await record(file,'delayed GET must expire 2000 ms from request start',async()=>{
   const f=fixture(file);f.refresh();const request=f.take('/api/summon/range');f.discardOther();
   f.advance(1500);request.resolve(valid({enabled:true}));await flush();
   assert.equal(f.nodes.summonRangeToggle.disabled,false);
   f.advance(501);await flush();
   assert(f.nodes.summonRangeToggle.disabled&&f.nodes.summonRangeToggle.indeterminate,
    `Status still actionable at request age 2001 ms; checked=${f.nodes.summonRangeToggle.checked}, disabled=${f.nodes.summonRangeToggle.disabled}`);
  });
  await record(file,'delayed POST must expire 2000 ms from write start',async()=>{
   const f=fixture(file);f.refresh();f.take('/api/summon/range').resolve(valid());f.discardOther();await flush();
   f.nodes.summonRangeToggle.checked=true;const changing=f.nodes.summonRangeToggle.onchange();const post=f.take('/api/summon/range?enabled=1');
   f.advance(1500);post.resolve(valid({enabled:true}));await changing;
   assert(!f.nodes.summonRangeToggle.disabled&&f.nodes.summonRangeToggle.checked);
   f.advance(501);await flush();
   assert(f.nodes.summonRangeToggle.disabled&&f.nodes.summonRangeToggle.indeterminate,'POST display exceeded absolute deadline');
  });
  await record(file,'navigation plus POST timeout releases write ownership',async()=>{
   const f=fixture(file);f.refresh();f.take('/api/summon/range').resolve(valid());f.discardOther();await flush();
   f.nodes.summonRangeToggle.checked=true;const changing=f.nodes.summonRangeToggle.onchange();f.take('/api/summon/range?enabled=1');
   f.leave();f.enter();f.advance(2001);await changing;await flush();f.refresh();f.discardOther();
   f.take('/api/summon/range').resolve(valid());await flush();
   assert(!f.nodes.summonRangeToggle.disabled&&!f.nodes.summonRangeToggle.checked,'New GET must resolve uncertainty after timeout');
  });
 }

 for(const row of output)console.log(JSON.stringify(row));
 process.exitCode=output.some(x=>x.result==='FAIL')?1:0;
})().catch(e=>{console.error(e);process.exitCode=2});
