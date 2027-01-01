// The hub's page (v0.18.0), served at /: Health, Sensors, Nodes, Log, Details, Settings. Plain HTML and JS, no outside
// files. Data: /api/live (readings), /api/diag (everything else, records since ?since=), /api/history, /api/settings.
// Buttons: /api/do, /api/diag/check, /api/config. The health checks (nodeHealth, evaluate) work out a verdict from the
// raw numbers in /api/diag and what the firmware expects ("expect"). Try it without a hub: tools/hub_page_demo.py.
#pragma once
const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang=en><head><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>groundwell hub</title><style>
:root{--bg:#F6EFE8;--card:#FFFBF7;--ink:#2F261E;--mute:#6F6255;--line:#E6D9CB;--acc:#5A6B50;--ok:#4E8A5B;--low:#C8962E;--dry:#B5483A;--wet:#3E6E94;--okB:#E4F0E5;--lowB:#F8EBCD;--badB:#F6DDD7;--non:#B8AA9A;--nonB:#EEE8E0;--s0:#2f7d5b;--s1:#c4572f;--s2:#3b6fb6;--s3:#a37a1c;--s4:#8a4fa8;--s5:#1f8f9e}
@media(prefers-color-scheme:dark){:root{--bg:#1B1713;--card:#25201B;--ink:#F1E8DE;--mute:#B3A596;--line:#3A322A;--acc:#9DB48E;--ok:#7DBB8A;--low:#E0B04E;--dry:#E57F6E;--wet:#7FB0D6;--okB:#22352a;--lowB:#3b3019;--badB:#42251f;--non:#6b5f53;--nonB:#332c25;--s0:#5fc08f;--s1:#ec8a63;--s2:#79a6ec;--s3:#d9b04e;--s4:#b98ad4;--s5:#55c3cf}}
*{box-sizing:border-box}[hidden]{display:none!important}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
a{color:var(--acc)}header,main{max-width:1000px;margin:0 auto;padding:0 16px}header{padding-top:16px}main{padding-bottom:60px}
.hd{display:flex;justify-content:space-between;align-items:center;gap:10px;flex-wrap:wrap}h1{font-size:24px;letter-spacing:-.02em;margin:0}h2{font-size:17px;margin:22px 0 8px}h3{font-size:15px;margin:0 0 6px}
.small{color:var(--mute);font-size:13px}.mono{font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12.5px}
nav{display:flex;gap:2px;overflow-x:auto;border-bottom:1px solid var(--line);margin:12px 0 16px;scrollbar-width:none}nav button{border:0;background:none;color:var(--mute);font:600 15px inherit;font-family:inherit;padding:10px 12px;border-bottom:3px solid transparent;border-radius:0;white-space:nowrap}nav button.on{color:var(--ink);border-color:var(--acc)}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 16px;margin:0 0 12px}
button{font:inherit;font-weight:600;font-size:14px;padding:8px 14px;border-radius:99px;border:1px solid var(--line);background:var(--card);color:var(--ink);cursor:pointer}button:hover{border-color:var(--acc)}button.pri{background:var(--acc);border-color:var(--acc);color:var(--card)}button:disabled{opacity:.5}button.s{padding:5px 11px;font-size:13px}
input,select{font:inherit;padding:7px 9px;border:1px solid var(--line);border-radius:9px;background:var(--bg);color:var(--ink);min-width:0;max-width:100%}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center}
.ver{display:flex;gap:14px;align-items:center;border-radius:16px;padding:18px;margin:0 0 12px;background:var(--okB)}.ver.v1{background:var(--lowB)}.ver.v2{background:var(--badB)}.ver.vn{background:var(--nonB)}.ver b{display:block;font-size:22px;letter-spacing:-.01em;line-height:1.2}.ver i{width:18px;height:18px;border-radius:50%;background:var(--ok);flex:none}.ver.v1 i{background:var(--low)}.ver.v2 i{background:var(--dry)}.ver.vn i{background:var(--non)}
.dot{display:inline-block;width:10px;height:10px;border-radius:50%;margin-right:7px;background:var(--ok);flex:none}.off,.l2{background:var(--dry)}.warn,.l1{background:var(--low)}.l0{background:var(--ok)}.ln{background:var(--non)}
.chain{display:grid;grid-template-columns:repeat(5,1fr);gap:8px;margin:0 0 12px}.chain button{text-align:left;border-radius:14px;padding:10px 12px;font-weight:400;position:relative}.chain b{display:flex;align-items:center;font-size:14px}.chain span{display:block;color:var(--mute);font-size:12.5px;margin-top:2px}
.fx{list-style:none;margin:0;padding:0}.fx li{display:grid;grid-template-columns:12px 1fr;gap:10px;padding:9px 0;border-top:1px solid var(--line)}.fx li:first-child{border-top:0}.fx .dot{margin:6px 0 0}.fx b{font-weight:600}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(270px,1fr));gap:12px}.grid .card{margin:0}
.pct{font-size:40px;font-weight:700;letter-spacing:-.02em;line-height:1.1;margin:4px 0}.pct small{font-size:16px;color:var(--mute);font-weight:500}.tr{position:relative;height:9px;background:var(--nonB);border-radius:99px;margin:6px 0}.tr i{display:block;height:100%;border-radius:99px}.tr u{position:absolute;top:-3px;bottom:-3px;width:2px;background:var(--ink);opacity:.45}
.vals{display:grid;grid-template-columns:repeat(auto-fit,minmax(104px,1fr));gap:10px;margin-top:10px}.vals span{display:block;font-size:12.5px;color:var(--mute)}.vals b{font-weight:600}
.pill{display:inline-block;font-size:12.5px;font-weight:700;padding:2px 10px;border-radius:99px;background:var(--nonB);color:var(--mute);white-space:nowrap}.pill.p0{background:var(--okB);color:var(--ok)}.pill.p1{background:var(--lowB);color:var(--ink)}.pill.p2{background:var(--badB);color:var(--dry)}
table{border-collapse:collapse;width:100%}td,th{padding:5px 8px 5px 0;text-align:left;vertical-align:top;border-top:1px solid var(--line);font-size:14px}tr:first-child td{border-top:0}.kv td:first-child{color:var(--mute);width:42%}.kv td{overflow-wrap:anywhere}
.op{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:12px 16px;margin:0 0 12px}.op.bad{border-color:var(--dry)}.op h3{margin:0 0 2px}.op summary,summary{cursor:pointer}
.steps{list-style:none;margin:8px 0 0;padding:0}.steps li{display:grid;grid-template-columns:20px 1fr auto;gap:8px;padding:6px 0;border-top:1px solid var(--line)}.steps .i{font-weight:700;text-align:center}.steps .d,.steps .t{font-size:13px;color:var(--mute)}.s0{color:var(--mute)}.s1 .i{color:var(--wet)}.s2 .i{color:var(--ok)}.s3 .i{color:var(--dry)}.s4 .i{color:var(--low)}
.bar{height:9px;background:var(--nonB);border-radius:99px;overflow:hidden;margin:6px 0}.bar i{display:block;height:100%;background:var(--acc)}
.ev{display:grid;grid-template-columns:96px 1fr;gap:2px 10px;padding:7px 0;border-top:1px solid var(--line);font-size:14px}.ev .small{white-space:nowrap}#evr>:first-child{border-top:0}nav{position:relative}.ev.w .t{color:var(--dry);font-weight:600}.ev.c .t{font-weight:600}.sep{padding:8px 0;border-top:1px solid var(--line);font-size:13px;color:var(--mute);font-weight:600}
.leg{display:flex;flex-wrap:wrap;gap:6px 14px;font-size:13px;margin:8px 0}.leg span{cursor:pointer}.leg .off2{opacity:.35}.sw{display:inline-block;width:14px;height:3px;border-radius:2px;margin-right:6px;vertical-align:3px}
.set{display:grid;grid-template-columns:1fr 110px;gap:2px 12px;align-items:center;padding:9px 0;border-top:1px solid var(--line)}.set .small{grid-column:1/-1}.set.ch{background:var(--lowB);margin:0 -8px;padding:9px 8px}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:var(--ink);color:var(--bg);padding:10px 16px;border-radius:12px;font-size:14px;max-width:92vw}
#chartwrap{position:relative}#chart{width:100%;height:240px;display:block;touch-action:pan-y}.axis{font-size:11px;fill:var(--mute)}
#tip{position:absolute;top:8px;pointer-events:none;background:var(--card);border:1px solid var(--line);border-radius:8px;padding:6px 9px;font-size:12.5px;display:none;white-space:nowrap}#tip b{display:block}
@media(max-width:620px){.chain{grid-template-columns:1fr 1fr}.chain button:first-child{grid-column:1/-1}.ev{grid-template-columns:1fr}}
</style></head><body><header><div class=hd><h1 id=name>groundwell hub</h1><div class=small id=sub>Connecting…</div></div><nav id=nav aria-label=Pages></nav></header><main id=v></main><script>
const $=id=>document.getElementById(id),esc=x=>String(x==null?'':x).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
let last=null,live=null,health=null,samples=[],open={},paused=0,evrs=[],evSeq=0,evBoot=0,fmod='',fsev=1,lastOk=0,timer=0,tab='health',sel='',locked=false,names={},pin='',sets=null,chg={};
try{pin=sessionStorage.getItem('gwPin')||'';if(sessionStorage.getItem('gwOpen'))locked=null}catch(e){}
const SEV=['DIAGNOSTIC','ACTIVITY_LO','ACTIVITY_HI','COMMAND','WARNING_LO','WARNING_HI','FATAL'];
const MODS=[['NODE','Nodes'],['BLE','Bluetooth'],['SENSORS','Hub sensors'],['HUB','Hub'],['WIFI','Wi-Fi'],['CLOUD','Cloud'],['UPDATE','Node updates'],['OPERATOR','You']],MN=Object.fromEntries(MODS);
const TABS=[['health','Health'],['sensors','Sensors'],['nodes','Nodes'],['log','Log'],['details','Details'],['settings','Settings']];
const nodeName=m=>{const s=live&&live.sensors.find(x=>x.node==m);return s&&!/^Capacitive [0-9A-F:]{5}$/.test(s.name)?s.name:m=='hub'?'the hub':'Node '+m.slice(-5)};
const F=c=>(c*9/5+32).toFixed(1)+' °F';
// How many copies of a reading the node sends: its settings (5 burst_s, 4 adv_ms) when known, else by version.
function copiesOf(n){const g=(n.set||'').split('c=')[1],m={};(g||'').split(',').forEach(p=>{const[a,b]=p.split(':');m[a]=+b});const s=m[5]||(vcmp(n.fw||'0','0.17.0')>=0?4:6);return Math.round(s*1000/(m[4]||250))}
let tT=0;function toast(t){let e=$('toast');if(!e){e=document.createElement('div');e.id='toast';e.setAttribute('role','status');document.body.appendChild(e)}e.textContent=t;e.hidden=false;clearTimeout(tT);tT=setTimeout(()=>e.hidden=true,6000)}
function ago(s){if(s==null||s<0)return'never';if(s<90)return s+' s ago';if(s<5400)return Math.round(s/60)+' min ago';if(s<172800)return(s/3600).toFixed(1)+' h ago';return Math.round(s/86400)+' d ago'}
function dur(s){if(s==null||s<0)return'?';const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+' d ':'')+(d||h?h+' h ':'')+m+' min'}
function mins(s){return s<90?Math.round(s)+' s':Math.round(s/60)+' min'}
function inS(s){return s<=0?'when it next sends':'in '+(s<5400?Math.round(s/60)+' min':(s/3600).toFixed(1)+' h')}
function kb(b){return(b/1024).toFixed(0)+' KB'}
function dot(ok,warn){return'<span class="dot'+(ok?(warn?' warn':''):' off')+'"></span>'}
function ld(l){return'<span class="dot l'+(l<0?'n':l)+'"></span>'}
function kv(rows){return'<table class=kv>'+rows.filter(r=>r).map(([k,v])=>'<tr><td>'+k+'</td><td>'+v+'</td></tr>').join('')+'</table>'}
function hms(s){s=Math.round(s);return Math.floor(s/3600)+':'+String(Math.floor(s%3600/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0')}
function evWhen(e){if(e.e){const t=new Date(e.e*1000);return(Date.now()-t>8e7?t.toLocaleDateString()+' ':'')+t.toLocaleTimeString()}return(e.b!=evBoot?'boot '+e.b+' ':'')+'+'+hms(e.ms/1000)}
function evAge(e,d){return e.b==d.evrBoot?d.uptimeS-e.ms/1000:e.e&&d.epoch?d.epoch-e.e:-1}
function secs(ms){return ms<1e4?(ms/1000).toFixed(1)+' s':ms<9e4?Math.round(ms/1000)+' s':Math.floor(ms/6e4)+' min '+Math.round(ms%6e4/1000)+' s'}
function sevI(s){return SEV.indexOf(s)}
// The steps the hub runs (evr.h, GroundwellHub.ino nodeCheck/nodeTransfer, node_dfu.h): the ones still to come show as waiting.
const P0=['Connect during its broadcast','Read its version and state'],P1=['Connect to its bootloader','Send the size; it erases flash','Send the update header','Send the firmware','Bootloader checks the image','Activate the new firmware','Check that the new firmware started'];
const PLAN={Update:P0.concat(['Prove the link key','Check its battery','Ask it to start its bootloader'],P1),Link:P0.concat(['Write this hub\'s link key','Prove the link key']),Recover:P1,
 Hub:['Download it from the cloud','Check its signature','Install it in the spare slot','Restart into it'],Node:['Download it from the cloud','Check its signature','Keep it for the node updates']};
const who=o=>o.node=='hub'?'':', '+esc(nodeName(o.node));   // the hub's own updates (v0.14.0) are about the hub
function ago(s){if(s==null||s<0)return'never';if(s<90)return s+' s ago';if(s<5400)return Math.round(s/60)+' min ago';if(s<172800)return(s/3600).toFixed(1)+' h ago';return Math.round(s/86400)+' d ago'}
function dur(s){if(s==null||s<0)return'?';const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?d+' d ':'')+(d||h?h+' h ':'')+m+' min'}
function mins(s){return s<90?Math.round(s)+' s':Math.round(s/60)+' min'}
function inS(s){return s<=0?'when it next sends':'in '+(s<5400?Math.round(s/60)+' min':(s/3600).toFixed(1)+' h')}
function kb(b){return(b/1024).toFixed(0)+' KB'}
function dot(ok,warn){return'<span class="dot'+(ok?(warn?' warn':''):' off')+'"></span>'}
function ld(l){return'<span class="dot l'+(l<0?'n':l)+'"></span>'}
function kv(rows){return'<table class=kv>'+rows.filter(r=>r).map(([k,v])=>'<tr><td>'+k+'</td><td>'+v+'</td></tr>').join('')+'</table>'}
function hms(s){s=Math.round(s);return Math.floor(s/3600)+':'+String(Math.floor(s%3600/60)).padStart(2,'0')+':'+String(s%60).padStart(2,'0')}
function evWhen(e){if(e.e){const t=new Date(e.e*1000);return(Date.now()-t>8e7?t.toLocaleDateString()+' ':'')+t.toLocaleTimeString()}return(e.b!=evBoot?'boot '+e.b+' ':'')+'+'+hms(e.ms/1000)}
function evAge(e,d){return e.b==d.evrBoot?d.uptimeS-e.ms/1000:e.e&&d.epoch?d.epoch-e.e:-1}
function secs(ms){return ms<1e4?(ms/1000).toFixed(1)+' s':ms<9e4?Math.round(ms/1000)+' s':Math.floor(ms/6e4)+' min '+Math.round(ms%6e4/1000)+' s'}
function sevI(s){return SEV.indexOf(s)}
// ---- node updates and checks: the operation the hub is running, the last update or link, the last routine check ----
function stepsOf(o,live){
 const st=o.steps.slice(),key=o.what.split(' ')[0],P=live&&PLAN[key];
 if(P){let i=-1;for(let k=st.length-1;k>=0&&i<0;k--)i=P.lastIndexOf(st[k].n);if(i>=0||!st.length)P.slice(i+1).forEach(n=>st.push({n,st:0,d:'',ms:0}))}
 if(live&&key=='Update')st.push({n:'Confirm it runs '+o.what.split(' to ')[1],st:0,d:'at its next broadcast',ms:0});
 return st;
}
function opHtml(o,live,d){
 const st=stepsOf(o,live),done=st.filter(x=>x.st>=2).length,run=st.find(x=>x.st==1),fail=st.find(x=>x.st==3);
 const I=['○','●','✓','✗','!'],cls=live?'':o.ok?(st.some(x=>x.st==0)?'':' ok'):' bad';
 let h='<div class="op'+cls+'"><h3>'+esc(o.what)+who(o)+'</h3><div class=small>';
 if(live)h+='Running for '+secs(o.startS*1000)+(run?' · step '+(st.indexOf(run)+1)+' of '+st.length+': '+esc(run.n):'')+' · '+done+' confirmed';
 else h+=(o.ok?'':'<b style="color:#c9573b">Failed</b> · ')+'Ended '+ago(o.endS)+' after '+secs((o.startS-o.endS)*1000)+': '+esc(o.result);
 h+='</div><ol class=steps>';
 st.forEach(x=>{
  let extra='';
  if(x.st==1&&(x.n=='Send the firmware'||x.n=='Download it from the cloud')&&o.total){const p=o.bytes/o.total,r=o.xferMs?o.bytes/o.xferMs:0,left=r?(o.total-o.bytes)/r:0;
   extra='<div class=bar><i style="width:'+(100*p).toFixed(1)+'%"></i></div><div class=d>'+Math.floor(100*p)+'% · '+kb(o.bytes)+' of '+kb(o.total)+(r?' · '+(r/1.024).toFixed(2)+' KB/s · about '+secs(left)+' left':'')+'</div>'}
  h+='<li class=s'+x.st+'><span class=i>'+I[x.st]+'</span><div>'+esc(x.n)+(x.d?'<div class=d>'+esc(x.d)+'</div>':x.st==1&&!extra?'<div class=d>working on it…</div>':'')+extra+'</div><span class=t>'+(x.st&&x.ms?secs(x.ms):'')+'</span></li>'});
 return h+'</ol>'+(fail&&!live?'<div class=small>Each step is in the Log tab (module Node updates).</div>':'')+'</div>';
}
function opPanel(d){
 const o=d.op,u=d.opUpd,c=d.opChk;let h='';
 if(o&&o.active&&o.loud)h+=opHtml(o,true,d);
 else if(o&&o.active)h+='<div class="op idle"><b>Checking '+esc(nodeName(o.node))+'</b></div>';
 if(u&&!(o&&o.active&&o.loud&&o.startS<=u.startS)){
  const wait=u.steps.length&&u.steps[u.steps.length-1].st==0,fresh=u.endS<3600||!u.ok||wait;
  h+='<details class=card'+(fresh?' open':'')+'><summary class=small>Last update, link or recovery: '+esc(u.what)+who(u)+', '+(wait?'waiting to confirm':u.ok?'done':'failed')+' '+ago(u.endS)+'</summary>'+opHtml(u,false,d)+'</details>';
 }
 if(c&&!c.active)h+='<details class=card><summary class=small>Last routine check: '+esc(nodeName(c.node))+', '+ago(c.endS)+': '+esc(c.result)+'</summary>'+opHtml(c,false,d)+'</details>';
 return h;
}

// ---- event records ----
function takeEvr(d){
 if(d.evrSeq<evSeq||d.evrBoot<evBoot)evrs=[];                      // power cut: the hub's records start over
 const have=new Set(evrs.map(e=>e.q));
 evrs=d.evr.filter(e=>!have.has(e.q)).concat(evrs).sort((a,b)=>b.q-a.q).slice(0,600);
 evSeq=d.evrSeq;evBoot=d.evrBoot;
}
function rateN(key){if(samples.length<2)return null;const a=samples[0],b=samples[samples.length-1],dt=(b.t-a.t)/60;return dt>0?Math.round((b[key]-a[key])/dt):null}
function rate(key){const r=rateN(key);return r==null?'…':r+' a minute'}
function pd(s){const o={};(s||'').split(';').forEach(p=>{const i=p.indexOf('=');if(i>0)o[p.slice(0,i)]=p.slice(i+1)});return o}
function vcmp(a,b){a=String(a).split(/[.-]/).map(x=>parseInt(x)||0);b=String(b).split(/[.-]/).map(x=>parseInt(x)||0);for(let i=0;i<3;i++)if((a[i]||0)!=(b[i]||0))return(a[i]||0)<(b[i]||0)?-1:1;return 0}
const DIAG={up:['Uptime',v=>dur(+v)],rst:['Last restart',v=>v],n:['Readings since start',v=>v],air:['Air sensor',v=>v],airfail:['Air read failures',v=>v],
 light:['Light sensor',v=>v],cal:['Factory calibration',v=>v=='1'?'yes':'no'],link:['Linked to a hub',v=>v=='1'?'yes':'no'],
 win:['Open to its hub nonstop',v=>+v>0?Math.ceil(v/60)+' min more':'no, every 10 min'],rwerr:['Failed replies',v=>v],brd:['Board',v=>v.toUpperCase()],ecc:['EC calibrated',v=>v=='1'?'yes':'no'],cm:['Calibrated',v=>{const m=parseInt(v,16),L=['moisture','EC','light','air','soil temperature'].filter((_,i)=>m>>i&1);return L.length==5?'everything':L.join(', ')||'nothing'}],tx:['Radio power',v=>v+' dBm'],ivl:['Reading every',v=>v+' s'],
 con:['Connections since start',v=>v],authfail:['Failed link-key attempts',v=>v]};
function diagRows(n){
 if(!n.diag)return'<span class=small>Not reported yet. It comes with the next check.</span>';
 const rows=n.diag.split(';').map(p=>{const i=p.indexOf('='),k=p.slice(0,i),v=p.slice(i+1);const f=DIAG[k];return f?[f[0],esc(f[1](v))]:[esc(k),esc(v)]});
 return kv(rows)+'<div class=small>Reported '+ago(n.diagS)+(n.diagS>=0?' (uptime then; add the time since)':'')+'</div>';
}
// ---- health: each check gives a level (0 fine, 1 needs attention, 2 problem; -1 a note) and what to do ----
function nodeHealth(n,d){
 const E=d.expect,f=[],g=pd(n.diag),loc=n.local,who=loc?'Hub sensors':nodeName(n.mac);
 const add=(l,what,todo)=>f.push({l,who,what,todo:todo||''});
 const med=n.dtMed/1000,mn=n.dtMin/1000,mx=n.dtMax/1000;
 let exp=E.nodeIvlS,five=false;
 if(loc&&d.hub.sens.fast)exp=5;
 if(!loc&&n.dtN>=3&&med>4&&med<6.5){exp=5;five=g.ivl!=='5'}       // 5 s: FAST mode, or firmware before 0.9
 if(!n.online)add(2,'Offline: nothing heard '+ago(n.seenS),loc?'The hub stopped reading its own sensors. Restart the hub; if it happens again, download a snapshot.':'Check its battery and its distance to the hub, then click its button and watch the Log tab.');
 else if(n.freshS>3*exp)add(2,'Heard, but no new reading for '+mins(n.freshS)+' (expected every '+exp+' s)','Click its button.');
 // Its own update (v0.13.7): a node sends nothing while it updates, so that time isn't missed readings.
 const U=d.op&&d.op.active&&d.op.loud&&d.op.node==n.mac?d.op:d.opUpd&&d.opUpd.node==n.mac&&/^(Update|Recover)/.test(d.opUpd.what)?d.opUpd:null;
 const win=Math.min(E.hourS,n.firstS>=0?n.firstS:0),upd=U&&U.endS<win?Math.min(win,U.startS)-Math.max(U.endS,0):0;
 const expN=Math.max(0,win-upd)/exp,got=n.hRx,lost=n.hLost,inUpd=upd>0&&mx<upd+2.5*exp;
 if(n.dtN>=3){
  const dev=Math.abs(med-exp)/exp,t='Readings every '+med.toFixed(1)+' s (middle of the last '+n.dtN+'), expected '+exp+' s';
  if(dev>.25)add(2,t,'The node is running a different interval than the hub expects: update it, or check REPORT_MS.');else if(dev>.1)add(1,t,'Its clock or schedule drifts: worth a reset.');
  if(mn<.75*exp)add(upd?-1:1,'Two readings came only '+mn.toFixed(1)+' s apart'+(upd?', around its update':''),'It sent early or restarted: see its restarts and the event records.');
  if(mx>1.9*exp)add(inUpd?-1:1,'Longest gap '+mx.toFixed(0)+' s'+(inUpd?', while it was updating ('+mins(upd)+')':', about '+Math.round(mx/exp-1)+' readings missed'),loc?'The hub was busy or restarting.':inUpd?'Expected: it sends nothing while it updates.':'See dropped readings and the link checks.');
 }
 // Percentages need enough readings to mean something (v0.12.2): under 20 expected, a miss or two is only a note.
 const few=expN<20,sure=(l)=>few?Math.min(l,got+lost>=6&&lost>=3?1:-1):l;
 if(expN>=4){const p=100*got/expN,t='Received '+got+' of about '+Math.round(expN)+' readings in the last '+mins(win)+' ('+Math.min(100,Math.round(p))+'%)';
  if(p<80)add(sure(2),t,loc?'Hub sensor readings are going missing: download a snapshot.':'Readings are going missing: weak link (below), a flat battery, or the node restarting.');else if(p<95)add(sure(1),t,'A few readings missing: watch the link checks.')}
 if(lost){const lp=100*lost/(got+lost);add(sure(lp>5?2:lp>1?1:-1),lost+' reading'+(lost>1?'s':'')+' dropped in the last '+mins(win)+' ('+lp.toFixed(1)+'%)'+(few?', early days':''),'Packets the hub never heard. Move the node or hub closer, or raise its radio power on the admin site (Settings, tx_dbm).')}
 if(n.hStale)add(n.hStale>got?1:-1,n.hStale+' old packet'+(n.hStale>1?'s':'')+' heard late in the last '+mins(win)+' (not counted as readings)','Normal for a node in its link window, which advertises nonstop. Outside the window it points at a radio repeating itself: worth a reset.');
 if(!loc&&got>=3&&d.ble.dutyX10==null&&!(n.windowS>=0&&n.windowS<3600&&vcmp(n.fw||'0','0.17.0')<0)){
  const cp=n.hAdv/got,E={copies:copiesOf(n)};
  if(cp<2)add(2,'Only '+cp.toFixed(1)+' copies of each reading heard (a burst sends '+E.copies+')','The link is at its edge: one more wall and readings drop. Move the node or hub closer, or raise its radio power.');
  else if(cp<E.copies/8)add(1,'Thin link margin: '+cp.toFixed(1)+' copies of each reading heard (a burst sends '+E.copies+')','Fine for now. Closer gives it headroom.');
  if(n.hRssi<=-90)add(2,'Weak signal: '+n.hRssi+' dBm on average','Move the node or hub closer, or fit the hub\'s external antenna.');else if(n.hRssi<=-82)add(1,'Signal '+n.hRssi+' dBm on average: on the weak side','Fine for now; closer is better.');
 }
 if(!loc&&n.mv){const v=(n.mv/1000).toFixed(2);if(n.mv<E.minMv)add(2,'Battery '+v+' V: below '+(E.minMv/1000).toFixed(1)+' V, so firmware updates wait','Replace the coin cell.');else if(n.mv<2900)add(1,'Battery '+v+' V: getting low','Replace the coin cell soon.')}
 if(!loc){
  if(!n.fw||n.fw=='?'){if(d.uptimeS>1500)add(1,'Not checked yet','Its hub reaches it within 10 minutes of a start. Press Check now on the Nodes tab.')}
  else if(/-dvt1$/.test(n.fw)?E.nodeFw2:E.bundled){const W=/-dvt1$/.test(n.fw)?E.nodeFw2:E.nodeFw,c=vcmp(n.fw,W);if(c<0)add(1,'Firmware '+n.fw+', expected '+W+(n.upd?' (updating now)':''),n.upd?'Leave it in range until it finishes.':'The hub updates it by itself when the node next opens up, within 10 minutes.');else if(c>0)add(1,'Firmware '+n.fw+' is newer than the '+W+' this hub carries','Update the hub so the two match.')}
  if(five)add(1,'Sends every 5 s: FAST mode','It goes back to normal by itself after 5 minutes.');
  const st=n.st||'';if(/fail|stuck|press its reset|refused|no update service/.test(st))add(/stuck|update failed/.test(st)?2:1,'Update status: '+st,'See the Log tab, module Node updates.');
  if(n.restarts)add(n.restarts>3?1:-1,'Restarted '+n.restarts+' time'+(n.restarts>1?'s':'')+' since the hub started','Repeated restarts usually mean a sagging coin cell or a loose battery.');
 }
 if(n.diag){
  const N=+g.n||0,af=+g.airfail||0;
  if(g.air&&g.air!='none'&&N>=4){if(af>=N-1)add(2,'Air sensor ('+g.air+') not answering','Check its DATA, + and - wires; a bare 4-pin DHT11 needs a 10 kOhm pull-up to 3V3.');else if(af/N>.1)add(1,'Air sensor fails '+Math.round(100*af/N)+'% of reads','A DHT11 does this near radios; an SHT40 on I2C is steadier.')}
  if(g.cal==='0')add(-1,'Not factory calibrated: sends raw counts','Calibrate it with the EVT1 station, or set dry and wet on the Sensors tab.');
  if(!loc&&g.link==='0')add(1,'Not linked to a hub','Press Add a sensor, hold it beside the hub and click its button.');
  if(+g.authfail>0)add(-1,g.authfail+' refused link-key proof'+(+g.authfail>1?'s':'')+' since it started','Another hub tried it and was turned away. Hubs on 0.18.0 or later leave it alone.');
  if(+g.rwerr>0)add(2,g.rwerr+' Bluetooth replies the node failed to send','The node couldn\'t answer a write: the hub sees "no reply". Send a snapshot.');
  if(/watchdog|lockup/.test(g.rst||''))add(1,'It last restarted from a '+g.rst,'A hang on the node: download a snapshot and report it.');
  if(g.air&&g.air!='none'&&(n.airS<0||n.airS>5*exp)&&N>=4&&af<N-1)add(1,'No air reading has reached the hub '+(n.airS<0?'yet':'for '+mins(n.airS)),'Readings are being held back as glitches: check the air sensor.');
 }
 if(d.cloud.on&&d.cloud.clock&&n.online){
  if(n.cloudS<0){if(got>0&&d.uptimeS>3*E.uploadS+60)add(1,'None of its readings has reached the cloud yet','See the cloud check.')}
  else if(n.cloudS>Math.max(900,5*exp))add(2,'Newest reading in the cloud is '+ago(n.cloudS),'See the cloud check.');
  else if(n.cloudS>3*E.uploadS+exp)add(1,'Newest reading in the cloud is '+ago(n.cloudS),'Uploads are running behind.');
 }
 return{l:f.reduce((m,x)=>Math.max(m,x.l),0),f,exp,med,mn,mx,win,expN,got,lost};
}
function evaluate(d){
 const E=d.expect,h=d.hub,s=h.sens,w=d.wifi,b=d.ble,c=d.cloud,out=[],nh={},tiles=[];
 const add=(l,who,what,todo)=>out.push({l,who,what,todo:todo||''});
 d.nodes.forEach(n=>{if(!n.mine)return;const r=nodeHealth(n,d);nh[n.i]=r;out.push(...r.f)});
 const radio=d.nodes.filter(n=>!n.local&&n.mine),wired=d.nodes.find(n=>n.local);
 // hub sensors
 if(s.on){
  if(!wired){if(d.uptimeS>60)add(2,'Hub sensors','Switched on, but no reading has come through','Restart the hub; if it stays this way, download a snapshot.')}
  if(s.cap<50)add(2,'Hub sensors','Capacitive probe reads '+s.cap+' (near 0)','Check its yellow wire on D0, red on D1 and black on GND.');
  else if(s.cap>4050)add(2,'Hub sensors','Capacitive probe reads full scale ('+s.cap+')','Probe unplugged, or its timer chip is an NE555 (needs a TLC555 at 3.3 V).');
  if(s.i2c&&!s.i2cFound)add(1,'Hub sensors','I2C ticked on the setup page, but no sensor answered on D4/D5','Check SDA on D4, SCL on D5, 3V3 and GND, then restart the hub (sensors are found at start).');
  if(s.dht&&s.air!='dht11'&&s.air!='none')add(-1,'Hub sensors','DHT11 ticked, but the '+s.air+' on I2C is used for air','');
 }
 if(wired){const r=nh[wired.i];r.f.push(...out.filter(x=>x.who=='Hub sensors'&&r.f.indexOf(x)<0));r.l=r.f.reduce((m,x)=>Math.max(m,x.l),0)}
 // Bluetooth
 const all=rateN('all');
 paused=b.scanning||b.rest||b.job||/update/.test(d.now)?0:paused+1;
 if(paused>=3)add(2,'Bluetooth','Scan stopped and not resuming','Restart the hub. If it happens again, download a snapshot.');
 if(d.uptimeS>120&&all===0&&b.scanning&&!b.hard&&b.dutyX10==null)add(2,'Bluetooth','Hears nothing at all, from any device','The radio isn\'t receiving: check the antenna setting (USE_EXTERNAL_ANTENNA) and restart the hub.');
 if(d.uptimeS>120&&!radio.length)add(s.on?-1:1,'Bluetooth','No node linked to this hub yet',s.on?'Fine if the hub\'s own sensors are all you have.':'Press Add a sensor, then hold a node beside the hub.');
 // hub
 if(!E.bundled)add(radio.length?1:-1,'Hub','No node firmware yet, so nodes are checked but not updated','Install a release on the cloud dashboard (Updates), or upload node-fw.bin on /update.');
 if(!h.fwKey)add(-1,'Hub','Built without the release key: no updates from the cloud','Use the GitHub build: it builds the key in.');
 if(h.cfw&&h.cfw.err)add(h.cfw.fails>=3?2:1,'Hub','Update from the cloud: '+h.cfw.err,h.cfw.st);
 if(h.heapBlock<20480)add(2,'Hub','Largest free memory block '+kb(h.heapBlock)+': too small for a secure upload','Restart the hub and download a snapshot if it comes back.');
 else if(h.heapMin<30000)add(1,'Hub','Free memory dipped to '+kb(h.heapMin),'Watch it; a steady fall means a leak worth reporting.');
 if(/crash|watchdog|brownout/.test(h.reset))add(1,'Hub','Last restart: '+h.reset,h.reset=='brownout'?'The power supply sagged: try another USB cable or charger.':'Download a snapshot and report it.');
 if(h.trial)add(-1,'Hub','Firmware '+h.fw+' is on trial','It is kept after 10 minutes on Wi-Fi with a reading heard and an upload accepted.');
 if(h.crash&&h.crashMine)add(/crash|watchdog/.test(h.reset)?1:-1,'Hub','This firmware has a crash on record: '+h.crash.split(';')[0],'Download a snapshot and send it: it holds the crash addresses.');
 // Wi-Fi
 if(!w.up)add(2,'Wi-Fi',w.ssid?'Down'+(w.downS>=0?' since '+ago(w.downS):''):'No network saved','Readings queue in memory meanwhile. '+(w.ssid?'Check the router; the hub retries every 30 s.':'Set it up on the setup page.'));
 else if(w.rssi<=-88)add(2,'Wi-Fi','Weak signal: '+w.rssi+' dBm','Move the hub closer to a Wi-Fi point, or fit the external antenna.');
 else if(w.rssi<=-80)add(1,'Wi-Fi','Signal '+w.rssi+' dBm: on the weak side','Uploads may fail now and then.');
 if(w.ups>1)add(-1,'Wi-Fi','Reconnected '+(w.ups-1)+' time'+(w.ups>2?'s':'')+' since start','Normal if the router restarts on a schedule.');
 if(!w.updatePw)add(-1,'Hub','No password on this page','Anyone on your Wi-Fi can use it. Set one under Settings; it also turns on updates from a file.');
 // cloud
 if(!c.clock)add(2,'Cloud','Clock not set (no internet time yet)','Readings wait until the time is known: check the internet connection.');
 if(!c.on)add(1,'Cloud','Upload is off (no cloud URL)','Fill in the cloud URL on the setup page.');
 else{
  const why=c.code==401?' (wrong ingest key)':c.err?' ('+c.err+')':c.code&&c.code!=200?' (HTTP '+c.code+')':'';
  if(c.okS<0){if(d.uptimeS>3*E.uploadS)add(2,'Cloud','No upload has worked since the hub started'+why,c.code==401?'The ingest key on the setup page must match INGEST_KEY in Cloudflare.':'Check the cloud URL and the internet connection.')}
  else if(c.okS>900||c.streak>=3)add(2,'Cloud','Last upload that worked: '+ago(c.okS)+', '+c.streak+' failed since'+why,c.code==401?'The ingest key must match INGEST_KEY in Cloudflare.':'Check the internet connection and the Worker.');
  else if(c.okS>3*E.uploadS)add(1,'Cloud','Last upload that worked: '+ago(c.okS)+why,'One or two failures are normal; more is worth a look.');
  if(c.q>.9*c.qMax)add(2,'Cloud','Queue '+Math.round(100*c.q/c.qMax)+'% full: the oldest readings are about to be dropped','Get uploads working again.');
  else if(c.q>.5*c.qMax)add(1,'Cloud','Queue '+Math.round(100*c.q/c.qMax)+'% full','Uploads are falling behind.');
  if(c.oldestS>1800)add(2,'Cloud','The cloud is '+mins(c.oldestS)+' behind (oldest reading waiting)','Get uploads working again.');else if(c.oldestS>600)add(1,'Cloud','The cloud is '+mins(c.oldestS)+' behind','Uploads are falling behind.');
  if(c.ms>8000)add(1,'Cloud','The last upload took '+(c.ms/1000).toFixed(1)+' s','Slow internet or Worker; the Bluetooth scan pauses while it runs.');
 }
 const worst=k=>out.filter(x=>x.who==k||(k=='Nodes'&&!/^(Hub sensors|Bluetooth|Hub|Wi-Fi|Cloud)$/.test(x.who))).reduce((m,x)=>Math.max(m,x.l),0);
 const on=radio.filter(n=>n.online).length,rx=radio.reduce((a,n)=>a+nh[n.i].got,0),ex=radio.reduce((a,n)=>a+Math.max(nh[n.i].expN,0),0);
 tiles.push(['NODE',radio.length?worst('Nodes'):(s.on?-1:1),radio.length?on+' of '+radio.length+' online'+(ex>=4?', '+Math.min(100,Math.round(100*rx/ex))+'% of readings in':''):'none linked']);
 tiles.push(['BLE',worst('Bluetooth'),b.job?'talking to a node':b.rest?'resting':b.scanning?'listening':'paused']);
 if(s.on)tiles.push(['SENSORS',worst('Hub sensors'),wired?'reading '+ago(s.lastS):'no reading yet']);
 tiles.push(['HUB',worst('Hub'),h.fw+', '+kb(h.heap)+' free']);
 tiles.push(['WIFI',worst('Wi-Fi'),w.up?w.rssi+' dBm':'down']);
 tiles.push(['CLOUD',worst('Cloud'),!c.on?'off':c.okS>=0?'upload OK '+ago(c.okS):'no upload yet']);
 out.sort((a,b)=>b.l-a.l);
 const l=out.reduce((m,x)=>Math.max(m,x.l),0),n1=out.filter(x=>x.l==1).length,n2=out.filter(x=>x.l==2).length;
 return{l,out,nh,tiles,text:l==0?'Everything works':l==1?(n1>1?n1+' things':'One thing')+' worth a look':(n2>1?n2+' things are':'One thing is')+' not working'};
}

// ---- actions ----
async function post(u,o,hint){
 try{const r=await fetch(u,{method:'POST',headers:{'X-GW':'1'},body:new URLSearchParams(o)});
  if(r.status==403&&u=='/api/config'){const p=prompt('Admin PIN');if(p==null)return false;pin=p;try{sessionStorage.setItem('gwPin',p)}catch(e){}return post(u,Object.assign({},o,{pin:p}),hint)}
  if(!r.ok){toast(await r.text()||'Refused ('+r.status+')');return false}if(hint)toast(hint);return true}catch(e){toast('The hub did not answer.');return false}}
const ACT={upload:'Sending what is waiting to the cloud now.',check:'Checks each node when it next opens up, within 10 minutes. A click of a node\'s button makes it at once.',blink:'Look for the blinking light.',pair:'Pairing is open for 10 minutes. Hold the new node right beside the hub and click its button.',unpair:'Pairing closed.',restart:'Restarting. This page comes back in about 20 seconds.'};
async function act(a){if(a=='restart'&&!confirm('Restart the hub? It is back in about 20 seconds. Readings still waiting to upload are lost.'))return;if(await post('/api/do',{a},ACT[a]))setTimeout(poll,600)}
async function check(i){if(await post('/api/diag/check',{i},'The hub checks it when it next opens up, within 10 minutes. Click its button to do it now.'))setTimeout(poll,600)}
// ---- draw ----
const pill=(l,t)=>'<span class="pill p'+(l<0?'n':l)+'">'+t+'</span>';
const find=(x,w)=>'<li>'+ld(x.l)+'<div>'+(w?'<b>'+esc(x.who)+':</b> ':'')+esc(x.what)+(x.todo?'<div class=small>'+esc(x.todo)+'</div>':'')+'</div></li>';
const list=(a,w)=>'<ul class=fx>'+a.map(x=>find(x,w)).join('')+'</ul>';
function vHealth(){
 const d=last,H=health;
 if(!d)return locked?'<div class="ver vn"><i></i><div><b>Locked</b><span class=small>Enter the password set on this hub (user name admin) to see its health.</span></div></div><button class=pri data-open>Unlock</button>':'<p class=small>Asking the hub…</p>';
 const T={};H.tiles.forEach(x=>T[x[0]]=x);
 const chain=[['NODE','Nodes'],['BLE','Bluetooth'],['HUB','Hub'],['WIFI','Wi-Fi'],['CLOUD','Cloud']],NM={NODE:'Nodes',BLE:'Bluetooth',HUB:'Hub',WIFI:'Wi-Fi',CLOUD:'Cloud'};
 const isIn=x=>!sel||(sel=='NODE'?!/^(Bluetooth|Hub|Wi-Fi|Cloud)$/.test(x.who):x.who==NM[sel]||(sel=='HUB'&&x.who=='Hub sensors'));
 const bad=H.out.filter(x=>x.l>0&&isIn(x)),note=H.out.filter(x=>x.l<0&&isIn(x)),op=opPanel(d),ours=d.nodes.filter(n=>n.mine);
 return'<div class="ver v'+H.l+'"><i></i><div><b>'+H.text+'</b><span class=small>'+esc(d.now)+'. Up '+dur(d.uptimeS)+', firmware '+esc(d.hub.fw)+(d.hub.trial?' (on trial)':'')+'.</span></div></div>'+
  (d.ble.pairS?'<div class="ver v1"><i></i><div><b style="font-size:17px">Pairing is open, '+Math.ceil(d.ble.pairS/60)+' min left</b><span class=small>Hold the new node right beside the hub and click its button.</span></div><button class=s data-act=unpair>Stop</button></div>':'')+
  '<div class=chain>'+chain.map(([k,n])=>'<button data-sel='+k+' aria-pressed='+(sel==k)+(sel==k?' style="border-color:var(--acc)"':'')+'><b>'+ld(T[k][1])+n+'</b><span>'+esc(T[k][2])+'</span></button>').join('')+'</div>'+
  (bad.length?'<div class=card><h3>What to do</h3>'+list(bad,1)+'</div>':sel?'<div class=card><span class=small>Nothing to do about '+NM[sel]+'.</span></div>':'')+op+
  (note.length?'<details class=card><summary class=small>Good to know ('+note.length+')</summary>'+list(note,1)+'</details>':'')+
  '<h2>Now</h2><div class=grid>'+ours.map(n=>{const s=live&&live.sensors.filter(x=>x.node==n.mac)||[],r=H.nh[n.i];return'<div class=card><div class=hd><b>'+esc(n.local?(s[0]?s[0].name:'This hub'):nodeName(n.mac))+'</b>'+pill(r.l,r.l==2?'Problem':r.l==1?'Look':'Good')+'</div><div class=vals>'+s.map(x=>'<div><span>Soil moisture</span><b>'+x.pct+'%</b></div>').join('')+'<div><span>Last reading</span><b>'+ago(n.freshS)+'</b></div>'+(n.local?'':'<div><span>Signal</span><b>'+n.hRssi+' dBm</b></div><div><span>Battery</span><b>'+(n.mv/1000).toFixed(2)+' V</b></div>')+'</div></div>'}).join('')+'</div>'+
  '<h2>Do something</h2><div class=row><button data-act=pair>Add a sensor</button><button data-act=check>Check nodes</button><button data-act=upload>Upload now</button><button data-act=blink>Blink the light</button><button data-act=restart>Restart</button><button data-snap>Download debug file</button></div>';
}
function vNodes(){
 const d=last;if(!d)return vHealth();const H=health,ours=d.nodes.filter(n=>n.mine),near=d.nodes.filter(n=>!n.mine);
 return(ours.length?'':'<div class=card><span class=small>No node is linked to this hub. Press Add a sensor on the Health tab.</span></div>')+ours.map(n=>{
  const r=H.nh[n.i],nx=r.expN>=1?Math.min(100,Math.round(100*n.hRx/r.expN))+'%':'-';
  const V=[['Last reading',ago(n.freshS)],['Arrived, last hour',nx],['Missed, last hour',n.hLost]];
  if(!n.local)V.push(['Signal',n.hRssi+' dBm'],['Battery',n.mv?(n.mv/1000).toFixed(2)+' V':'-']);
  V.push(['Firmware',esc(n.fw)||'-']);
  return'<div class=card><div class=hd><div><b style="font-size:17px">'+esc(n.local?'This hub\'s own sensors':nodeName(n.mac))+'</b> <span class="small mono">'+esc(n.mac)+'</span></div>'+pill(r.l,r.l==2?'Problem':r.l==1?'Worth a look':'Healthy')+'</div>'+
   '<div class=vals>'+V.map(v=>'<div><span>'+v[0]+'</span><b>'+v[1]+'</b></div>').join('')+'</div>'+
   (n.local?'':'<p class=small style="margin:10px 0 0">'+(n.upd?'Updating, '+n.pct+'%.':esc(n.st)+(n.st?'. ':''))+(n.checks?'Checked '+ago(n.checkS)+', next '+inS(n.nextS)+'.':'Its first check comes within 10 minutes.')+(n.nextS<=0&&!n.upd?' Waiting for it to open up.':'')+'</p>')+
   '<div class=row style="margin-top:10px">'+(n.local?'':'<button class=s data-check='+n.i+'>Check now</button>')+'<button class=s data-tog='+n.i+'>'+(open[n.i]?'Less':'More')+'</button></div>'+
   (open[n.i]?'<div style="margin-top:12px">'+(r.f.length?list(r.f):'<p class=small>Every check is fine.</p>')+'<div class=grid style="margin-top:10px"><div><h3>As this hub hears it</h3>'+kv([['Every',n.dtN?r.med.toFixed(1)+' s (expected '+r.exp+')':'-'],n.dtN?['Shortest, longest gap',r.mn.toFixed(1)+' s, '+r.mx.toFixed(1)+' s']:null,['Since the hub started',n.rx+' in, '+n.lost+' missed'],n.local?null:['Signal range',n.rssiMin+' to '+n.rssiMax+' dBm'],['Restarts seen',n.restarts],['Newest in the cloud',ago(n.cloudS)],n.setNote?['Settings',esc(n.setNote)]:null])+'</div><div><h3>What it says about itself</h3>'+diagRows(n)+'</div></div></div>':'')+'</div>'}).join('')+
  '<h2>Nearby, not this hub\'s</h2><div class=card>'+(near.length?'<p class=small style="margin-top:0">This hub hears them but never connects to them, so they spend nothing on it.</p><table>'+near.map(n=>'<tr><td class=mono>'+esc(n.mac)+'</td><td>'+n.rssi+' dBm</td><td>'+ago(n.seenS)+'</td><td class=small>'+(n.other?'Another hub\'s':esc(n.st)||'Not linked here')+'</td></tr>').join('')+'</table>':'<span class=small>None heard.</span>')+'</div>';
}
function vLog(){
 return'<div class=row style="margin-bottom:8px"><select id=fsev aria-label="How much"><option value=0>Everything</option><option value=1>Activity and warnings</option><option value=2>Milestones and warnings</option><option value=4>Warnings only</option></select><select id=fmod aria-label="Part"><option value="">Every part</option>'+MODS.map(([k,n])=>'<option value='+k+'>'+n+'</option>').join('')+'</select><input id=fq placeholder="Search" aria-label="Search" size=14><span id=fcount class=small></span></div><div class=card id=evr></div>';
}
function drawLog(){
 const d=last,box=$('evr');if(!d||!box)return;const q=$('fq').value.toLowerCase();
 const rows=evrs.filter(e=>sevI(e.s)>=fsev&&(!fmod||e.m==fmod)&&(!q||(e.m+' '+e.n+' '+e.t).toLowerCase().includes(q)));let b=d.evrBoot,t='';
 rows.slice(0,300).forEach(e=>{if(e.b!=b){b=e.b;t+='<div class=sep>The hub restarted here</div>'}
  const s=sevI(e.s);t+='<div class="ev'+(s>=5?' w':s==3?' c':'')+'"><span class=small>'+evWhen(e)+'</span><div><span class=t>'+(s>=4?ld(s>=5?2:1):'')+esc(e.t)+'</span><div class=small>'+(MN[e.m]||e.m)+' <span class=mono>'+esc(e.n)+'</span></div></div></div>'});
 box.innerHTML=t||'<span class=small>'+(evrs.length?'Nothing matches.':'Nothing yet.')+'</span>';$('fcount').textContent=rows.length+' of '+evrs.length;
}
function vDetails(){
 const d=last;if(!d)return vHealth();const h=d.hub,s=h.sens,w=d.wifi,b=d.ble,c=d.cloud,C=(t,r)=>'<div class=card><h3>'+t+'</h3>'+r+'</div>';
 return'<div class=grid style="grid-template-columns:repeat(auto-fill,minmax(300px,1fr))">'+
 C('Cloud',kv([['Upload',c.on?'on, every '+d.expect.uploadS+' s':dot(false)+'off (no address)'],c.on?['Last try',c.lastS<0?'not yet':dot(c.code==200)+'HTTP '+c.code+', '+ago(c.lastS)+', took '+(c.ms/1000).toFixed(1)+' s']:null,c.on?['Last success',ago(c.okS)+(c.streak?', '+c.streak+' failed since':'')]:null,c.err?['Last error',esc(c.err)]:null,['Since the start',c.ok+' worked, '+c.fail+' failed'],['Waiting',c.q+' soil, '+c.c+' air, '+c.l+' light, '+c.s+' EC'],['Behind by',c.oldestS>=0?mins(c.oldestS):'nothing'],['Certificate check',c.tlsCheck?'on':'off'],['Address','<span class=mono>'+esc(c.url)+'</span>']]))+
 C('Wi-Fi',kv([['State',w.up?dot(true)+'connected':dot(false)+(w.downS>=0?'down since '+ago(w.downS):'not connected')],['Network',esc(w.ssid)||'none saved'],w.up?['Name','<a href="http://'+esc(w.host)+'/">'+esc(w.host)+'</a>'+(w.mdns?'':' (not announced)')]:null,w.up?['Address',esc(w.ip)]:null,w.up?['Signal',w.rssi+' dBm, channel '+w.ch]:null,w.up?['Access point','<span class=mono>'+esc(w.bssid)+'</span>']:null,['Hub address','<span class=mono>'+esc(w.mac)+'</span>'],['Connections since start',w.ups],['Setup hotspot',w.hotspot?esc(w.hsName)+', '+w.hsClients+' connected':'closed']]))+
 C('Bluetooth',kv([['Now',b.job?'talking to '+esc(nodeName(b.jobNode)):b.rest?dot(true)+'resting until the next reading':b.scanning?dot(true)+'listening'+(b.hard?', a reading is due':''):dot(false,true)+'paused'],['Receiver on',(b.dutyX10/10).toFixed(1)+'% since the start'],['Readings met',b.hardN+' times'],['All devices',b.all+', '+rate('all')],['GROUNDWELL packets',b.gw+', '+rate('gw')],['New readings',b.fresh+', '+rate('fresh')],['Pairing',b.pairS?'open, '+Math.ceil(b.pairS/60)+' min left':'closed'],['Linked nodes',h.mine=='all'?'every node (no identity)':'<span class=mono>'+(esc(h.mine).replace(/,/g,'<br>')||'none')+'</span>']]))+
 C('Hub',kv([['ID',esc(h.id)+(h.ident?'':' (not provisioned)')],['Firmware',esc(h.fw)+(h.trial?' (on trial)':'')],['Space used',Math.round(100*h.sketch/h.slotSize)+'% of '+kb(h.slotSize)+', slot '+esc(h.slot)],['Up',dur(d.uptimeS)],['Last start',esc(h.reset)],['Free memory',kb(h.heap)+', lowest '+kb(h.heapMin)+', largest block '+kb(h.heapBlock)],['Chip temperature',h.chipX10>-900?F(h.chipX10/10):'-'],['Processor',h.cpuMhz+' MHz now'],['Node firmware it hands out',h.nodeFw?esc(h.nodeFw+(d.expect.nodeFw2?', '+d.expect.nodeFw2:'')):'none yet'],['Updates',h.cfw?esc(h.cfw.st):'?'],h.cfw&&h.cfw.err?['Update problem',esc(h.cfw.err)]:null,h.note?['Last update',esc(h.note)]:null,h.crash?['Crash on record',esc(h.crash)]:null,['Clock',c.clock?new Date(d.epoch*1000).toLocaleString():dot(false)+'not set yet']]))+
 C('This hub\'s own sensors',s.on?kv([['Air sensor',esc(s.air)+(s.airFail?', '+s.airFail+' failed reads':'')],['Light sensor',esc(s.light)],['Moisture, raw',s.cap],['Factory calibration',s.cal?'air '+s.calAir+', water '+s.calWater:'not yet'],['Air correction',s.airTOff+' °C'],['Readings',s.n+', last '+ago(s.lastS)]]):'<span class=small>Off. Turn them on under Settings, Wi-Fi and sensors.</span>')+
 C('Probes',d.probes.length?'<table>'+d.probes.map(q=>{const k=q.fcal?100:1;return'<tr><td>'+esc(q.name)+'</td><td>raw '+q.raw/k+'</td><td>'+q.pct+'%</td><td class=small>dry '+q.dry/k+', wet '+q.wet/k+'</td></tr>'}).join('')+'</table>':'<span class=small>None yet.</span>')+'</div>';
}
// ---- settings ----
const SL={2:['Upload every','s','Shorter is fresher in the app. Longer is cooler and lighter on the cloud.'],30:['Read its own sensors every','s',''],15:['Check each node every','h','Battery, version and settings.'],17:['Pair only closer than','dBm','Nearer to zero means closer.'],16:['Update a node only above','V','A weak coin cell can sag during an update.'],3:['Call a node quiet after','s',''],8:['Listen','ms of each period','More hears more copies and runs warmer. Only used while it looks for a node: it rests between readings.'],7:['Listening period','ms',''],9:['Processor when idle','MHz','80 or 160. 0 stays at 160.'],10:['Wi-Fi sleep','0 to 2','0 none, 1 light, 2 deep. Deeper is cooler, and this page answers slower.'],11:['Retry Wi-Fi after','s',''],12:['Restart if Wi-Fi is down for','min',''],13:['Reconnect if nothing gets through for','min',''],14:['Restart if nothing gets through for','min',''],1:['Node interval it expects','s',''],4:['Air and light to the cloud every','s',''],18:['Upload carries','add up','1 air, 2 light, 4 soil EC, 8 UV. Moisture always goes.'],5:['Dry soil, calibrated probes','%',''],6:['Wet soil, calibrated probes','%','']};
const MAIN=[2,30,15,17,16,3];
async function loadSets(){try{const r=await fetch('/api/settings',{cache:'no-store'});if(!r.ok)throw 0;sets=await r.json();chg={};if(tab=='settings')show()}catch(e){if($('sets'))$('sets').innerHTML='<span class=small>Could not read the settings.</span>'}}
const setRow=(s,ro)=>{const L=SL[s[0]]||[s[1],'',''];return'<div class=set data-s='+s[0]+'><label for=s'+s[0]+'>'+L[0]+(L[1]?' <span class=small>'+L[1]+'</span>':'')+'</label><input id=s'+s[0]+' type=number step=any value="'+s[2]+'"'+(ro?' disabled':'')+'><div class=small>'+(L[2]?L[2]+' ':'')+'Normal: '+s[3]+'. From '+s[4]+' to '+s[5]+'.</div></div>'};
function vSettings(){
 const d=last,w=d&&d.wifi;let h='<div class=card><h3>Connection and firmware</h3><table><tr><td>Wi-Fi'+(w&&w.ssid?': '+esc(w.ssid):'')+', password, sensors</td><td style="text-align:right"><a href=/setup>Change</a></td></tr><tr><td>Firmware'+(d?' '+esc(d.hub.fw)+(d.hub.nodeFw?', nodes '+esc(d.hub.nodeFw):''):'')+'</td><td style="text-align:right"><a href=/update>From a file</a></td></tr></table><p class=small style="margin-bottom:0">Releases install from the admin site. Names, dry and wet points are on the Sensors tab.</p></div>';
 if(!sets)return h+'<div class=card id=sets><span class=small>Loading the settings…</span></div>';
 const ro=sets.ver>0,S=sets.s;
 return h+'<div class=card id=sets><h3>How this hub works</h3>'+(ro?'<p class=small>These are managed on the admin site (version '+sets.ver+'), so change them there.</p>':'')+(sets.trial?'<div class="ver v1" style="padding:12px"><i></i><span>On trial: kept once uploads and nodes still get through, or put back in '+Math.ceil(sets.trialS/60)+' min.</span></div>':'')+
  MAIN.map(i=>S.find(s=>s[0]==i)).filter(Boolean).map(s=>setRow(s,ro)).join('')+'<details style="margin-top:10px"><summary>Everything else</summary>'+S.filter(s=>!MAIN.includes(s[0])).map(s=>setRow(s,ro)).join('')+'</details>'+
  (ro?'':'<div class=row style="margin-top:14px"><button class=pri id=setGo disabled>Save</button><button id=setDef>All back to normal</button></div><p class=small style="margin-bottom:0">A change that could cut the hub off runs on trial for up to 20 minutes and goes back by itself if it does.</p>')+'</div>';
}
function bindSettings(){
 if(!sets){loadSets();return}const go=$('setGo');if(!go)return;
 document.querySelectorAll('.set input').forEach(i=>i.oninput=()=>{const id=+i.id.slice(1),s=sets.s.find(x=>x[0]==id),ch=i.value!==''&&+i.value!=s[2];if(ch)chg[id]=i.value;else delete chg[id];i.closest('.set').classList.toggle('ch',ch);go.disabled=!Object.keys(chg).length});
 const save=async c=>{if(await post('/api/settings',{c},'Saved.')){await loadSets()}};
 go.onclick=()=>save(Object.entries(chg).map(([k,v])=>k+'='+v).join(','));
 $('setDef').onclick=()=>{if(confirm('Put every setting of this hub back to normal?'))save(sets.s.map(s=>s[0]+'=').join(','))};
}
// ---- sensors: chart, cards, calibration ----
let chart=null,range='live',unit='pct',hidden={},geo=null;
const SC=i=>'var(--s'+(i%6)+')',tone=(p,t)=>p<t?'var(--dry)':p<t+15?'var(--low)':p>90?'var(--wet)':'var(--ok)',word=(p,t)=>p<t?'Thirsty':p<t+15?'Drying out':p>90?'Soaked':'Happy';
const pctF=(raw,s)=>!s||s.dry===s.wet?0:Math.max(0,Math.min(100,(s.dry-raw)*100/(s.dry-s.wet)));
const clock=(t,sec)=>new Date(t).toLocaleTimeString([],sec?{hour:'numeric',minute:'2-digit',second:'2-digit'}:{hour:'numeric',minute:'2-digit'});
function vSensors(){
 return'<div class=card><div class=hd><h3 style="margin:0">Soil moisture</h3><div class=row><select id=rg aria-label="Time"><option value=live>Last hour</option><option value=day>24 hours</option></select><select id=un aria-label="Unit"><option value=pct>Percent</option><option value=raw>Raw</option></select></div></div><div class=leg id=leg></div><div id=chartwrap><svg id=chart role=img aria-label="Soil moisture over time"></svg><div id=tip></div></div></div><div class=grid id=cards></div>';
}
function drawCards(){
 const box=$('cards');if(!box||!live||box.contains(document.activeElement)&&/INPUT/.test(document.activeElement.tagName))return;
 const L=live.sensors;$('leg').innerHTML=L.length>1?L.map(s=>'<span data-hide='+s.id+' class="'+(hidden[s.id]?'off2':'')+'"><i class=sw style="background:'+SC(s.id)+'"></i>'+esc(s.name)+'</span>').join(''):'';
 box.innerHTML=L.length?L.map(s=>{const st=s.ageS>300,V=[],k=s.fcal?100:1;if(s.air){V.push(['Air',F(s.temp)],['Humidity',s.rh+'%'])}if(s.luxOk)V.push(['Light',Number(s.lux).toLocaleString()+' lux']);if(s.uv!=null)V.push(['UV',s.uv]);if(s.soilC!=null)V.push(['Soil',F(s.soilC)]);if(s.ec!=null)V.push(['Soil EC',(s.ec&32767)+' µS/cm'+(s.ec>=32768?' *':'')]);
  return'<div class=card><div class=hd><b><i class=sw style="background:'+SC(s.id)+'"></i>'+esc(s.name)+'</b><span class=small>'+(st?'No signal, ':'')+ago(s.ageS)+'</span></div><div class=pct>'+s.pct+'<small>% '+word(s.pct,s.thr)+'</small></div><div class=tr><i style="width:'+s.pct+'%;background:'+(st?'var(--non)':tone(s.pct,s.thr))+'"></i><u style="left:'+s.thr+'%" title="Thirsty below"></u></div><div class=vals>'+V.map(v=>'<div><span>'+v[0]+'</span><b>'+v[1]+'</b></div>').join('')+'</div>'+(s.ec>=32768?'<p class=small style="margin:8px 0 0">* EC is not calibrated on this board.</p>':'')+
  '<details data-cal='+s.id+(open['c'+s.id]?' open':'')+' style="margin-top:10px"><summary class=small>Name and calibration</summary><div class=row style="margin-top:8px"><input data-f=name maxlength=24 size=14 value="'+esc(s.name)+'" aria-label=Name><button class=s data-cs='+s.id+'>Save</button></div><p class=small>Reading now: '+s.raw/k+(s.fcal?'%':' raw')+'. Dry is in air or bone-dry soil. Wet is soil right after a full watering.</p><div class=row><label class=small>Dry <input data-f=dry type=number step=any style="width:82px" value="'+s.dry/k+'"></label><label class=small>Wet <input data-f=wet type=number step=any style="width:82px" value="'+s.wet/k+'"></label><label class=small>Thirsty below <input data-f=thr type=number min=0 max=100 style="width:64px" value="'+s.thr+'"></label></div><div class=row style="margin-top:8px"><button class=s data-pt=dry data-i='+s.id+'>Dry = now</button><button class=s data-pt=wet data-i='+s.id+'>Wet = now</button><button class=s data-pt=defaults data-i='+s.id+'>Defaults</button></div></details></div>'}).join(''):'<p class=small>No reading yet.</p>';
}
async function loadChart(){try{const r=await fetch('/api/history'+(range=='live'?'?range=live':''),{cache:'no-store'}),d=await r.json();d.t=Date.now();chart=d;drawChart()}catch(e){}}
function drawChart(){
 const g=$('chart');if(!g||!chart||!live)return;const C=live.sensors;
 const W=Math.max(g.clientWidth,280),H=240,L=unit=='pct'?40:48,R=10,T=10,B=24,pw=W-L-R,ph=H-T-B;g.setAttribute('viewBox','0 0 '+W+' '+H);
 const iv=chart.intervalMs,tE=chart.t-chart.ageMs,win=range=='live'?36e5:864e5,t0=tE-win,big=C.some(s=>s.fcal),ym=unit=='pct'?100:big?1e4:4095,Y=v=>T+ph-v/ym*ph,X=t=>L+(t-t0)/win*pw,val=(r,s)=>unit=='pct'?pctF(r,s):r;let n=0,h='';
 (unit=='pct'?[0,25,50,75,100]:big?[0,2500,5000,7500,10000]:[0,1000,2000,3000,4000]).forEach(v=>h+='<line x1='+L+' x2='+(W-R)+' y1='+Y(v)+' y2='+Y(v)+' stroke="var(--line)"/><text class=axis x='+(L-6)+' y='+(Y(v)+4)+' text-anchor=end>'+v+(unit=='pct'?'%':'')+'</text>');
 const step=range=='live'?(W<500?12e5:6e5):(W<500?216e5:144e5);for(let t=Math.ceil(t0/step)*step;t<=tE;t+=step)h+='<text class=axis x='+X(t)+' y='+(H-6)+' text-anchor=middle>'+clock(t)+'</text>';
 C.forEach(s=>{const a=chart.series[s.id]||[];n=Math.max(n,a.length);if(hidden[s.id]||a.length<2)return;h+='<polyline points="'+a.map((r,k)=>X(tE-(a.length-1-k)*iv).toFixed(1)+','+Y(val(r,s)).toFixed(1)).join(' ')+'" fill=none stroke="'+SC(s.id)+'" stroke-width=2 stroke-linejoin=round />'});
 if(n<2)h+='<text class=axis x='+(L+pw/2)+' y='+(T+ph/2)+' text-anchor=middle>Collecting readings</text>';g.innerHTML=h+'<g id=hov></g>';geo={L,pw,T,ph,iv,tE,t0,win,X,Y,val};
}
function hover(ev){const g=geo,s0=$('chart');if(!g||!chart||!s0)return;const r=s0.getBoundingClientRect(),x=ev.clientX-r.left;if(x<g.L)return unhover();
 const bk=Math.round((g.tE-(g.t0+(x-g.L)/g.pw*g.win))/g.iv),tx=g.X(g.tE-bk*g.iv);let h='<line x1='+tx+' x2='+tx+' y1='+g.T+' y2='+(g.T+g.ph)+' stroke="var(--mute)" stroke-dasharray="3 3"/>',t='<b>'+clock(g.tE-bk*g.iv,range=='live')+'</b>',any=0;
 live.sensors.forEach(s=>{const a=chart.series[s.id]||[],k=a.length-1-bk;if(hidden[s.id]||k<0||k>=a.length)return;any=1;const v=g.val(a[k],s);h+='<circle cx='+tx+' cy='+g.Y(v)+' r=4 fill="'+SC(s.id)+'" stroke="var(--card)" stroke-width=2 />';t+='<div>'+esc(s.name)+': '+Math.round(v)+(unit=='pct'?'%':'')+'</div>'});
 if(!any)return unhover();$('hov').innerHTML=h;const p=$('tip');p.innerHTML=t;p.style.display='block';const w=p.offsetWidth;p.style.left=(tx+12+w>r.width?tx-12-w:tx+12)+'px'}
function unhover(){if($('hov'))$('hov').innerHTML='';if($('tip'))$('tip').style.display='none'}
// ---- shell ----
function show(){
 const m=$('v');document.querySelectorAll('nav button').forEach(b=>{b.classList.toggle('on',b.dataset.tab==tab);b.setAttribute('aria-current',b.dataset.tab==tab?'page':'false')});
 m.innerHTML=tab=='health'?vHealth():tab=='sensors'?vSensors():tab=='nodes'?vNodes():tab=='log'?(last?vLog():vHealth()):tab=='details'?vDetails():vSettings();
 if(tab=='sensors'){$('rg').value=range;$('un').value=unit;$('rg').onchange=e=>{range=e.target.value;loadChart()};$('un').onchange=e=>{unit=e.target.value;drawChart()};const c=$('chart');c.onpointermove=hover;c.onpointerleave=unhover;drawCards();loadChart()}
 if(tab=='log'&&last){$('fsev').value=fsev;$('fmod').value=fmod;$('fsev').onchange=e=>{fsev=+e.target.value;drawLog()};$('fmod').onchange=e=>{fmod=e.target.value;drawLog()};$('fq').oninput=drawLog;drawLog()}
 if(tab=='settings')bindSettings();
 const o=document.querySelector('nav .on'),v=$('nav');if(o&&(o.offsetLeft+o.offsetWidth>v.scrollLeft+v.clientWidth||o.offsetLeft<v.scrollLeft))v.scrollLeft=o.offsetLeft-60;
}
function head(){
 const d=last,l=health?health.l:-1,id=d?d.hub.id.toUpperCase():(live&&live.id||'hub').toUpperCase();$('name').textContent=id;document.title=(l>0?'! ':'')+id;
 const age=lastOk?Math.round((Date.now()-lastOk)/1000):-1;$('sub').innerHTML=age>20?dot(false)+'Not answering. This is from '+ago(age)+'.':live?dot(live.cloud.ageS>=0&&live.cloud.ageS<330,0)+(live.cloud.enabled?live.cloud.ageS<0?'Waiting for the first upload':'In the cloud '+ago(live.cloud.ageS):'Cloud upload is off'):'Connecting…';
}
function render(d){
 const first=!last;last=d;if(d.evr)takeEvr(d);samples.push({t:d.uptimeS,all:d.ble.all,gw:d.ble.gw,fresh:d.ble.fresh});while(samples.length>2&&(samples[samples.length-1].t-samples[0].t>60||samples[samples.length-1].t<samples[0].t))samples.shift();
 health=evaluate(d);
 if(first)return show();
 const a=document.activeElement,busy=a&&$('v').contains(a)&&/INPUT|SELECT/.test(a.tagName);
 if(tab=='log')drawLog();else if(!busy&&(tab=='health'||tab=='nodes'||tab=='details')){const o=[...document.querySelectorAll('#v details')].map(e=>e.open),f=a&&$('v').contains(a)?[...$('v').querySelectorAll('button')].indexOf(a):-1;show();document.querySelectorAll('#v details').forEach((e,i)=>{if(i<o.length)e.open=o[i]});if(f>=0){const b=$('v').querySelectorAll('button')[f];if(b)b.focus({preventScroll:true})}}
}
document.addEventListener('click',e=>{const t=e.target.closest('[data-tab],[data-sel],[data-act],[data-check],[data-tog],[data-snap],[data-open],[data-hide],[data-cs],[data-pt]');if(!t)return;const D=t.dataset;
 if(D.tab){tab=D.tab;location.replace('#'+tab);show()}else if(D.sel){sel=sel==D.sel?'':D.sel;show()}else if(D.act)act(D.act);else if(D.check)check(D.check);else if(D.tog){open[D.tog]=!open[D.tog];show()}else if('snap'in D)snapshot();
 else if('open'in D){locked=null;try{sessionStorage.setItem('gwOpen',1)}catch(x){}poll()}else if(D.hide){hidden[D.hide]=!hidden[D.hide];drawCards();drawChart()}
 else if(D.cs||D.pt){const id=D.cs||D.i,s=live.sensors.find(x=>x.id==id),c=t.closest('details'),k=s.fcal?100:1,v=f=>c.querySelector('[data-f='+f+']').value,o=pin?{pin}:{};
  if(D.pt){if(D.pt!='defaults'&&!confirm('Use the reading now ('+s.raw/k+') as the '+D.pt+' point of '+s.name+'?'))return;Object.assign(o,{id,action:D.pt})}
  else Object.assign(o,{id,name:v('name'),dry:Math.round(v('dry')*k),wet:Math.round(v('wet')*k),thr:v('thr')});
  document.activeElement.blur();post('/api/config',o,'Saved.').then(ok=>ok&&getLive())}});
document.addEventListener('toggle',e=>{if(e.target.dataset&&e.target.dataset.cal)open['c'+e.target.dataset.cal]=e.target.open},true);
async function snapshot(){const ok=await poll();if(!last)return;const now=Date.now(),meta={takenAt:new Date(now).toISOString(),dataFrom:new Date(lastOk).toISOString(),hubAnswering:ok},a=document.createElement('a');a.href=URL.createObjectURL(new Blob([JSON.stringify({meta,diag:Object.assign({},last,{evr:undefined}),live,settings:sets,evr:evrs,health:health&&{verdict:health.text,findings:health.out}},null,1)],{type:'application/json'}));a.download=last.hub.id+'-debug-'+new Date().toISOString().replace(/[:.]/g,'-')+'.json';document.body.appendChild(a);a.click();a.remove()}
async function getLive(){try{const r=await fetch('/api/live',{cache:'no-store'});live=await r.json();lastOk=Date.now();if(locked!==null)locked=live.lock;if(tab=='sensors'){drawCards();drawChart()}}catch(e){}head()}
async function poll(){try{const r=await fetch('/api/diag?since='+evSeq,{cache:'no-store'});if(r.status==401){locked=true;try{sessionStorage.removeItem('gwOpen')}catch(x){}show();return false}if(!r.ok)throw 0;const d=await r.json();lastOk=Date.now();render(d);head();return true}catch(e){head();return false}}
let n=0;async function tick(){clearTimeout(timer);if(!document.hidden){if(n++%2==0||!live)await getLive();if(!locked)await poll();else if(!last&&tab!='sensors'&&tab!='settings'&&!$('v').querySelector('[data-open]'))show();if(tab=='sensors'&&n%8==0)loadChart()}timer=setTimeout(tick,3000)}
document.addEventListener('visibilitychange',()=>{if(!document.hidden)tick()});addEventListener('resize',()=>{if(tab=='sensors')drawChart()});
{const h=location.hash.slice(1);if(TABS.some(t=>t[0]==h))tab=h}
$('nav').innerHTML=TABS.map(([k,l])=>'<button data-tab='+k+'>'+l+'</button>').join('');show();tick();
</script></body></html>)HTML";
