// The web page of the handset and the senders. Nothing in it comes from the internet, as a phone on
// the board's own network has none. What is on it depends on what the board reports.
#ifndef WebPage_h
#define WebPage_h

#include <Arduino.h>

static const char WEB_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DPV</title>
<style>
:root{--bg:#f3f6f8;--card:#fff;--fg:#14202b;--mut:#5d6b78;--line:#d8e0e7;--acc:#0a7ea4;--acc-fg:#fff;--bad:#c62828;--ok:#1f8a4c}
@media(prefers-color-scheme:dark){:root{--bg:#0d141b;--card:#16212c;--fg:#e6edf3;--mut:#9aa8b5;--line:#283543;--acc:#2bb3dc;--acc-fg:#04141c;--bad:#ff6b6b;--ok:#4cc27f}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;padding:16px}
main{max-width:640px;margin:0 auto;display:grid;gap:16px}
h1{margin:0;font-size:1.5rem}h2{margin:0 0 8px;font-size:1.1rem}h3{margin:18px 0 0;font-size:.95rem;color:var(--acc)}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:16px;min-width:0}
.mut{color:var(--mut);font-size:.9rem}p{margin:8px 0}
label{display:grid;grid-template-columns:1fr minmax(0,55%);gap:12px;align-items:center;margin-top:10px}
label.wide{grid-template-columns:1fr;gap:2px}
input,select{width:100%;min-width:0;padding:9px;border:1px solid var(--line);border-radius:8px;background:var(--bg);color:var(--fg);font:inherit}
input[type=checkbox]{width:22px;height:22px}
.unit{display:flex;gap:8px;align-items:center;white-space:nowrap}
button{font:inherit;border:0;border-radius:8px;padding:10px 16px;background:var(--acc);color:var(--acc-fg);font-weight:600;cursor:pointer}
button.ghost{background:transparent;color:var(--fg);border:1px solid var(--line)}
button:disabled{opacity:.5;cursor:default}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin-top:12px}
.tool{display:grid;grid-template-columns:minmax(0,1fr) auto;gap:8px;margin-top:8px}.tool button:only-child{grid-column:1/3}
.bar{height:10px;background:var(--line);border-radius:5px;overflow:hidden;margin-top:12px}.bar i{display:block;height:100%;width:0;background:var(--acc)}
.ok{color:var(--ok)}.bad{color:var(--bad)}
pre{margin:12px 0 0;padding:10px;background:var(--bg);border-radius:8px;white-space:pre-wrap;overflow-wrap:anywhere;font-size:.85rem}
#reading{font-size:1.15rem;font-weight:600;white-space:pre-wrap}
[hidden]{display:none!important}
</style></head><body><main>
<header><h1 id="title">DPV</h1><div class="mut" id="about">Connecting&hellip;</div></header>

<section class="card"><h2>Page password</h2>
<label class="wide"><span class="mut">Shown on the board's screen while Wi-Fi is on. Needed to change anything. This browser remembers it.</span>
<input id="key" autocomplete="off" autocapitalize="none" spellcheck="false" maxlength="16"></label>
<div id="keyMsg" class="mut" role="status"></div></section>

<section class="card"><h2>Load firmware</h2>
<label class="wide"><span class="mut">Choose the firmware.bin of this board</span><input type="file" id="file" accept=".bin"></label>
<div id="fileMsg" class="mut" role="status"></div>
<div class="bar" id="bar" hidden><i></i></div>
<div class="row"><button id="load" disabled>Load</button></div></section>

<section class="card" id="toolCard" hidden><h2>Battery sensor</h2>
<div id="reading"></div><div id="tools"></div><pre id="log"></pre></section>

<section class="card" id="pairCard" hidden><h2>Paired DPV</h2>
<p class="mut">Save changes below first. Each DPV has its own settings, which load when it is paired.</p>
<label>Sender id<input id="sender" maxlength="4" autocomplete="off" autocapitalize="characters" spellcheck="false"></label>
<div class="row"><button id="pair">Pair</button><span id="pairMsg" class="mut" role="status"></span></div></section>

<section class="card"><h2>Settings</h2><form id="set"><div id="fields"></div>
<div class="row"><button>Save settings</button><span id="setMsg" class="mut" role="status"></span></div></form>
<p class="mut" id="compassNote" hidden>The compass is calibrated on the handset itself: Settings &gt; Compass.</p></section>

<section class="card"><h2>Wi-Fi</h2><form id="net">
<label>When turned on<select id="home"><option value="1">Home network</option><option value="0">Its own network</option></select></label>
<label>Home network<input id="ssid" maxlength="32" autocomplete="off" autocapitalize="none" spellcheck="false"></label>
<label>Its password<input id="pass" type="password" maxlength="63" placeholder="Unchanged" autocomplete="new-password"></label>
<label>It has no password<input id="open" type="checkbox"></label>
<label>New page password<input id="page" minlength="8" maxlength="16" placeholder="Unchanged" autocomplete="off" autocapitalize="none" spellcheck="false"></label>
<p class="mut">The page password is also the one for the board's own network, <span id="own"></span>, which it makes if the home network can't be joined within 15 seconds.</p>
<div class="row"><button>Save Wi-Fi</button><span id="netMsg" class="mut" role="status"></span></div></form></section>
<p class="mut">Wi-Fi turns off by itself after 10 minutes without use.</p>
</main><script>
const $=id=>document.getElementById(id),el=(t,p)=>Object.assign(document.createElement(t),p);
const say=(id,text,cls)=>{$(id).textContent=text;$(id).className=cls||'mut'};
let board={},sent={},fw=null,busy=false;
try{$('key').value=localStorage.dpvKey||''}catch(e){}

async function post(path,values){
  let r;
  try{r=await fetch(path,{method:'POST',headers:{'X-DPV-Password':$('key').value.trim()},body:new URLSearchParams(values||{x:1})})}
  catch(e){throw Error('No answer. Is Wi-Fi still on?')}
  const text=await r.text();
  if(!r.ok)throw Error(text);
  return text;
}
async function run(msg,action){
  say(msg,'Saving…');
  try{say(msg,await action(),'ok')}catch(e){say(msg,e.message,'bad')}
}
async function checkKey(){
  if(!$('key').value.trim())return say('keyMsg','');
  try{await post('/api/check');say('keyMsg','Correct','ok');try{localStorage.dpvKey=$('key').value.trim()}catch(e){}}
  catch(e){say('keyMsg',e.message,'bad')}
}
$('key').onchange=checkKey;

async function status(first){
  if(busy)return;
  let s;
  try{s=await(await fetch('/api/status')).json()}catch(e){$('about').textContent='No answer. Is Wi-Fi still on?';return}
  board=s;
  document.title=$('title').textContent=s.name.replace(/-/g,' ').replace(/ (\w+) /,(m,k)=>' '+k+' ');
  $('about').textContent='Firmware '+s.version+' ('+s.build+')'+(s.own?'':', signal '+s.rssi+' dBm');
  $('own').textContent=s.name;
  if(first){$('ssid').value=s.home;$('home').value=s.useHome?1:0;$('sender').value=s.live.sender||''}
  $('pairCard').hidden=$('compassNote').hidden=s.kind!='handset';
  if(s.live.tools){
    if($('toolCard').hidden)tools(s.live.tools);
    $('toolCard').hidden=false;
    $('reading').textContent=s.live.reading;$('log').textContent=s.live.log;
  }
}
function tools(list){
  for(const[command,name,unit]of list){
    const row=el('div',{className:'tool'}),b=el('button',{className:'ghost',textContent:name});
    let input;
    if(unit){input=el('input',{placeholder:unit,ariaLabel:name+', '+unit});row.append(input)}
    // A second press within 4 seconds, as these replace the calibration
    let sure=0;
    b.onclick=async()=>{
      if(unit&&!input.value.trim())return input.focus();
      if(Date.now()-sure>4000&&command!='cal'&&command!='ads'){sure=Date.now();b.textContent='Press again';setTimeout(()=>b.textContent=name,4000);return}
      sure=0;b.textContent=name;
      try{await post('/api/command',{command:command+(unit?' '+input.value.trim().replace(',','.'):'')})}catch(e){alertLog(e.message)}
      status();
    };
    row.append(b);$('tools').append(row);
  }
}
const alertLog=t=>say('keyMsg',t,'bad');

async function settings(){
  const list=await(await fetch('/api/settings')).json(),box=$('fields'),groups={};
  box.textContent='';sent={};
  for(const f of list){
    if(!groups[f.group]){groups[f.group]=el('div');groups[f.group].append(el('h3',{textContent:f.group}));box.append(groups[f.group])}
    const label=el('label',{textContent:f.name});
    let input;
    if(f.options){
      input=el('select');
      for(const[v,n]of f.options)input.append(el('option',{value:v,textContent:n}));
      input.value=f.value;label.append(input);
    }else if(f.longest){
      input=el('input',{maxLength:f.longest,value:f.text,autocomplete:'off',spellcheck:false});label.append(input);
    }else{
      const scale=10**f.decimals,unit=el('span',{className:'unit'});
      input=el('input',{type:'number',min:0,max:f.most/scale,step:1/scale,placeholder:'Not set',value:f.value?f.value/scale:''});
      input.dataset.scale=scale;unit.append(input,f.unit);label.append(unit);
    }
    input.name=f.key;groups[f.group].append(label);
    sent[f.key]=read(input);
  }
}
const read=i=>i.dataset.scale?String(Math.round(Number(i.value||0)*i.dataset.scale)):i.value;
$('set').onsubmit=e=>{e.preventDefault();run('setMsg',async()=>{
  const changed={};
  for(const i of $('fields').querySelectorAll('input,select'))if(read(i)!=sent[i.name])changed[i.name]=read(i);
  if(!Object.keys(changed).length)return'Nothing changed';
  const text=await post('/api/settings',changed);await settings();return text})};
$('pair').onclick=()=>run('pairMsg',async()=>{
  await post('/api/settings',{sender:$('sender').value.trim()});await settings();return'Paired'});
$('net').onsubmit=e=>{e.preventDefault();run('netMsg',async()=>{
  const text=await post('/api/network',{home:$('home').value,ssid:$('ssid').value,pass:$('open').checked?'':$('pass').value,open:$('open').checked?1:0,page:$('page').value});
  $('pass').value=$('page').value='';return text})};

$('file').onchange=async()=>{
  fw=null;$('load').disabled=true;$('load').textContent='Load';
  const f=$('file').files[0];
  if(!f)return say('fileMsg','');
  // Split up, or this page itself, inside the firmware, would match first
  const text=new TextDecoder('latin1').decode(await f.arrayBuffer()),m=text.match(new RegExp('DPV'+'FW\\|([^|]{1,40})\\|([^|]{1,40})\\|([^|]{1,40})\\|'));
  if(!m)return say('fileMsg','This is not DPV firmware, or it is too old to have Wi-Fi updates','bad');
  if(m[1]!=board.board)return say('fileMsg','This is for another board: '+m[1]+'. This one is '+board.board,'bad');
  fw=f;$('file').dataset.version=m[3];$('load').disabled=false;
  const other=m[2]!=board.build;
  if(other)$('load').textContent='Load '+m[2]+' instead';
  say('fileMsg','Loads '+m[2]+' '+m[3]+' over '+board.build+' '+board.version+(other?'. That is a different version of the firmware: check that you want it.':''),other?'bad':'mut');
};
$('load').onclick=async()=>{
  if(!fw||busy)return;
  try{await post('/api/check');await status()}catch(e){return say('fileMsg',e.message,'bad')}
  busy=true;$('load').disabled=$('file').disabled=true;$('bar').hidden=false;
  const bar=$('bar').firstChild,x=new XMLHttpRequest();
  const end=(text,cls)=>{busy=false;$('load').disabled=$('file').disabled=false;$('bar').hidden=true;bar.style.width=0;say('fileMsg',text,cls)};
  // A weak signal can stop it for good, so give up after 20 seconds without progress. Once all is
  // sent, some of it may still be waiting in this device, and the board takes time to write it.
  let last=Date.now(),all=false;const watch=setInterval(()=>{if(Date.now()-last>(all?120000:20000))x.abort()},1000);
  x.onloadend=()=>clearInterval(watch);
  x.upload.onprogress=e=>{last=Date.now();const p=Math.round(e.loaded*100/e.total);all=p==100;bar.style.width=p+'%';say('fileMsg',all?'Sent. The board is writing and checking it…':p+'%')};
  x.onload=()=>x.status==200?outcome(true):end(x.responseText,'bad');
  x.onerror=x.onabort=()=>outcome(false);
  // The connection can drop although the board got everything, so ask the board what it runs.
  // It doesn't answer while it is loading, and turns Wi-Fi on again after a load.
  const before=board,version=$('file').dataset.version;
  const outcome=async loaded=>{
    const until=Date.now()+90000;
    say('fileMsg',loaded?'Loaded. Waiting for the board to restart…':'The connection dropped. Asking the board what it runs…');
    while(Date.now()<until){
      await new Promise(done=>setTimeout(done,1500));
      const stop=new AbortController(),late=setTimeout(()=>stop.abort(),4000);
      let s=null;
      try{s=await(await fetch('/api/status',{signal:stop.signal})).json()}catch(e){}
      clearTimeout(late);
      if(!s)continue;
      if(s.boot===before.boot){
        if(loaded)continue;
        return end('Not loaded. '+s.version+' is still running. Move closer and try again.','bad');
      }
      if(s.version!=version)return end('The board restarted, but runs '+s.version+' and not '+version+'. If '+version+' was loaded, it did not run for 10 seconds and the board went back.','bad');
      if(s.confirmed===false){say('fileMsg',version+' has started. Checking that it keeps running…');continue}
      end('Loaded. The board now runs '+version+'. Reload this page to use the new one.','ok');
      return status();
    }
    const look=' Turn its Wi-Fi on and reload this page: the version it runs is at the top.';
    if(loaded)end('Loaded and checked, but the board has not answered since it restarted, so it is not known whether '+version+' runs.'+look,'bad');
    else end('The connection dropped and the board does not answer, so it is not known whether '+version+' was loaded.'+look,'bad');
  };
  x.open('POST','/api/firmware');
  x.setRequestHeader('X-DPV-Password',$('key').value.trim());x.setRequestHeader('Content-Type','application/octet-stream');
  x.send(fw);
};
(async()=>{await status(true);await settings().catch(()=>{});await checkKey();setInterval(()=>{if(board.live&&board.live.tools)status()},2000)})();
</script></body></html>)HTML";

#endif
