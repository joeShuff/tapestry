// Tapestry player portal. Served gzipped from the ESP32's flash; talks to
// the player's /api/v1 JSON API (the same shapes as the Tapestry server).
const $=(s,e=document)=>e.querySelector(s);
const h=(t,a,...k)=>{const e=document.createElement(t);if(a===null||a===undefined||typeof a!=='object'||a instanceof Node||Array.isArray(a)){if(a!=null)k.unshift(a);a={}}
  for(const[n,v]of Object.entries(a))n.startsWith('on')?e.addEventListener(n.slice(2),v):n==='class'?e.className=v:e.setAttribute(n,v);
  e.append(...k.flat().filter(x=>x!=null&&x!==false));return e};
async function api(p,o={}){const r=await fetch('/api/v1'+p,o);if(!r.ok){let m=r.statusText;try{m=(await r.json()).detail||m}catch{}throw new Error(typeof m==='string'?m:'Something went wrong')}return r.status===204?null:r.json()}
const json=(method,b)=>({method,headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
const agoS=s=>s<60?'just now':s<3600?Math.floor(s/60)+' min ago':s<86400?Math.floor(s/3600)+' h ago':Math.floor(s/86400)+' days ago';
const size=n=>n>1e9?(n/1e9).toFixed(1)+' GB':n>1e6?(n/1e6).toFixed(1)+' MB':Math.max(1,Math.round(n/1e3))+' KB';
const mmss=s=>Math.floor(s/60)+':'+String(s%60).padStart(2,'0');
function toast(m,bad){const t=$('#toast');t.textContent=m;t.className='show'+(bad?' bad':'');clearTimeout(toast.id);toast.id=setTimeout(()=>t.className='',3200)}
const act=async(fn,ok)=>{try{await fn();if(ok)toast(ok);await load()}catch(e){toast(e.message,1)}};
const ACCEPT='.mp3,audio/mpeg';

let S={tab:null,status:null,settings:null,files:[],maps:[],failed:[]};
const serverMode=()=>S.status&&S.status.source==='server';

async function load(){
  const [st,se,f,m,w]=await Promise.all([api('/status'),api('/settings'),api('/files'),api('/mappings'),api('/failed')]);
  Object.assign(S,{status:st,settings:se,files:f,maps:m,failed:w});
  if(!S.tab)S.tab=st.wifi.setup_mode?'settings':w.length?'waiting':'cards';
  render();
}

function render(){
  const st=S.status;
  document.title=st.name;$('#name').textContent=st.name;
  $('#sub').textContent=st.wifi.setup_mode?'Set-up mode: connect the player to your Wi-Fi below.':`${st.host}, ${st.storage.total?size(st.storage.total-st.storage.used)+' free':'SD card'}`;
  renderNow();
  const tabs=[['waiting','Waiting',S.failed.length],['cards','Cards',S.maps.length],['audio','Audio',S.files.length],['settings','Settings',null]];
  $('#tabs').replaceChildren(...tabs.map(([k,l,n])=>h('button',{class:k===S.tab?'on':'',onclick:()=>{S.tab=k;render()}},l,
    n===null||serverMode()?null:h('span',{class:'n'+(k==='waiting'&&n?' hot':'')},n))));
  const v=S.tab==='settings'?vSettings():serverMode()?vServer():({waiting:vWaiting,cards:vCards,audio:vAudio}[S.tab])();
  $('#view').replaceChildren(...v.flat());
}

function renderNow(){
  const p=S.status.player,cmd=(action,extra)=>api('/player',json('POST',{action,...extra})).then(()=>setTimeout(poll,300)).catch(e=>toast(e.message,1));
  $('#now').replaceChildren(h('div',{class:'now'},
    h('button',{class:'icon play','aria-label':p.playing?'Pause':'Play',onclick:()=>cmd('play_pause')},p.playing?'❚❚':'▶'),
    h('div',{class:'main'},h('div',{class:'t'},p.title||(p.uid?'Card '+p.uid:'Nothing playing')),
      h('div',{class:'m'},p.title?(p.playing?'Playing':'Paused')+(p.duration?`, ${mmss(p.position)} of ${mmss(p.duration)}`:''):'Put a card on the player.')),
    h('div',{class:'vol'},
      h('button',{class:'icon','aria-label':'Volume down',onclick:()=>cmd('volume_down')},'−'),
      h('span',{title:'Volume (limit '+p.max_volume+'%)'},p.volume+'%'),
      h('button',{class:'icon','aria-label':'Volume up',onclick:()=>cmd('volume_up')},'+'))));
}

const vServer=()=>[h('div',{class:'banner'},'This player gets its cards and audio from your Tapestry server at ',
  h('a',{href:S.status.server_url,target:'_blank',rel:'noopener'},S.status.server_url),'. Manage them there, or switch back to "On this player" under Settings.')];

const vWaiting=()=>[
  h('p',{class:'lead'},'Cards the player read but doesn\'t know yet. Tap a card on the player and it appears here, ready to assign.'),
  S.failed.length?h('div',{class:'grid'},S.failed.map(f=>h('div',{class:'tag'},
    h('button',{class:'x',title:'Dismiss','aria-label':'Dismiss '+f.uid,onclick:()=>act(()=>api('/failed/'+f.uid,{method:'DELETE'}))},'×'),
    h('div',{class:'uid'},f.uid),
    h('div',{class:'meta'},f.ago<30?h('span',{class:'live'},'Just scanned'):'Last scan '+agoS(f.ago),f.count>1?', '+f.count+' scans':''),
    h('button',{class:'btn',onclick:()=>assign({uid:f.uid})},'Assign audio'))))
  :h('div',{class:'empty'},'Nothing waiting. Unknown cards show up here as soon as they are scanned.')];

const vCards=()=>[
  h('div',{class:'top'},h('p',{class:'lead',style:'margin:0'},'Every card that plays something.'),h('button',{class:'btn',onclick:()=>assign({})},'Add card')),
  S.maps.length?S.maps.map(m=>h('div',{class:'row'},
    h('div',{class:'main'},h('div',{class:'t'},m.label||m.file_title),h('div',{class:'m'},h('span',{class:'mono'},m.uid),m.label?', plays '+m.file_title:'')),
    h('div',{class:'acts'},
      h('button',{class:'ghost',onclick:()=>assign({uid:m.uid,label:m.label,file_id:m.file_id})},'Change'),
      h('button',{class:'ghost danger',onclick:()=>confirm('Remove this card? It will show up under Waiting next time it is scanned.')&&act(()=>api('/mappings/'+m.uid,{method:'DELETE'}),'Card removed')},'Remove'))))
  :h('div',{class:'empty'},'No cards assigned yet. Add one here, or tap a card on the player and assign it under Waiting.')];

const vAudio=()=>[
  h('div',{class:'top'},h('p',{class:'lead',style:'margin:0'},'Audio stored on the player\'s SD card.'),h('button',{class:'btn',onclick:upload},'Upload audio')),
  S.files.length?S.files.map(f=>h('div',{class:'row'},
    h('div',{class:'main'},h('div',{class:'t'},f.title),
      h('div',{class:'m'},f.filename+', '+size(f.size)+', '+(f.uses?f.uses+(f.uses>1?' cards':' card'):'not on any card')),
      h('audio',{controls:'',preload:'none',src:f.download_url})),
    h('div',{class:'acts'},
      h('button',{class:'ghost',title:'Play it on the player\'s speaker',onclick:()=>act(()=>api('/player',json('POST',{action:'play_file',file_id:f.id})),'Playing on the player')},'Play on player'),
      h('button',{class:'ghost',onclick:()=>{const t=prompt('New title',f.title);if(t&&t.trim())act(()=>api('/files/'+f.id,json('PATCH',{title:t})),'Renamed')}},'Rename'),
      h('button',{class:'ghost',onclick:()=>replaceFile(f)},'Replace file'),
      h('button',{class:'ghost danger',onclick:()=>confirm(f.uses?`Delete "${f.title}"? ${f.uses} card${f.uses>1?'s':''} will move back to Waiting.`:`Delete "${f.title}"?`)&&act(()=>api('/files/'+f.id,{method:'DELETE'}),'Deleted')},'Delete'))))
  :h('div',{class:'empty'},'No audio yet. Upload an MP3 file.')];

// Uploads use XHR for a progress bar: audiobooks can be hundreds of MB and
// the player writes to its SD card at roughly 0.5 to 1 MB/s.
function send(method,url,fd,bar,label){
  return new Promise((ok,bad)=>{const x=new XMLHttpRequest();x.open(method,'/api/v1'+url);
    x.upload.onprogress=e=>{if(!e.lengthComputable)return;const p=Math.round(e.loaded/e.total*100);bar.style.width=p+'%';label.textContent=p<100?`Uploading… ${p}% of ${size(e.total)}`:'Saving on the player…'};
    x.onload=()=>{let b=null;try{b=JSON.parse(x.responseText)}catch{}x.status<300?ok(b):bad(new Error(b&&b.detail||'Upload failed ('+x.status+')'))};
    x.onerror=()=>bad(new Error('Lost the connection to the player.'));x.send(fd)});
}
const isMp3=f=>/\.mp3$/i.test(f.name);

function replaceFile(f){
  const i=h('input',{type:'file',accept:ACCEPT});
  i.onchange=async()=>{const file=i.files[0];if(!file)return;if(!isMp3(file))return toast('The player plays MP3 files.',1);
    const d=$('#dlg'),bar=h('i'),label=h('p',{class:'hint'},'Starting…');
    d.replaceChildren(h('h2',{},'Replacing '+f.title),h('div',{class:'bar'},bar),label);d.showModal();
    const fd=new FormData();fd.append('file',file);
    try{await send('PUT',`/files/${f.id}/content`,fd,bar,label);d.close();toast('File replaced');await load()}catch(x){d.close();toast(x.message,1)}};
  i.click();
}

async function uploadFile(file,title,bar,label){const fd=new FormData();fd.append('title',title);fd.append('file',file);return send('POST','/files',fd,bar,label)}

function upload(){
  const d=$('#dlg'),fIn=h('input',{type:'file',accept:ACCEPT}),tIn=h('input',{placeholder:'Defaults to the file name'}),err=h('p',{class:'err'}),bar=h('i'),label=h('p',{class:'hint'});
  const prog=h('div',{hidden:''},h('div',{class:'bar'},bar),label);
  d.replaceChildren(h('h2',{},'Upload audio'),h('label',{},'Audio file (MP3)'),fIn,h('label',{},'Title'),tIn,prog,err,
    h('div',{class:'foot'},h('button',{class:'ghost',onclick:()=>d.close()},'Cancel'),
      h('button',{class:'btn',onclick:async e=>{const file=fIn.files[0];if(!file){err.textContent='Choose an audio file.';return}
        if(!isMp3(file)){err.textContent='The player plays MP3 files. Convert this one to MP3 first.';return}
        e.target.disabled=true;err.textContent='';prog.hidden=false;
        try{await uploadFile(file,tIn.value,bar,label);d.close();toast('Uploaded');await load()}
        catch(x){err.textContent=x.message;e.target.disabled=false;prog.hidden=true}}},'Upload')));
  d.showModal();
}

function assign({uid='',label='',file_id=''}){
  const d=$('#dlg');let mode=S.files.length?'pick':'new';
  const uidIn=h('input',{class:'mono',placeholder:'Tap a card on the player, or type its ID',value:uid,...(uid?{readonly:''}:{})});
  const scanBox=h('div');
  const labelIn=h('input',{placeholder:'Optional, e.g. Bedtime story',value:label});
  const sel=h('select',{},S.files.map(f=>h('option',{value:f.id,...(f.id==file_id?{selected:''}:{})},f.title)));
  const fIn=h('input',{type:'file',accept:ACCEPT}),tIn=h('input',{placeholder:'Title (defaults to the file name)'});
  const bar=h('i'),plabel=h('p',{class:'hint'}),prog=h('div',{hidden:''},h('div',{class:'bar'},bar),plabel);
  const pickBox=h('div',{},h('label',{},'Audio'),sel),newBox=h('div',{},h('label',{},'Audio file (MP3)'),fIn,h('label',{},'Title'),tIn,prog);
  const err=h('p',{class:'err'});
  const bPick=h('button',{onclick:()=>set('pick')},'Use existing audio'),bNew=h('button',{onclick:()=>set('new')},'Upload new');
  const set=m=>{mode=m;bPick.className=m==='pick'?'on':'';bNew.className=m==='new'?'on':'';pickBox.hidden=m!=='pick';newBox.hidden=m!=='new';err.textContent=''};
  // Offer the card most recently tapped on the player, so nobody types UIDs.
  let watch=null;
  const showScan=()=>{const ls=S.status.last_scan;if(uid||!ls||ls.ago>120){scanBox.replaceChildren();return}
    scanBox.replaceChildren(h('div',{class:'pick'},h('span',{},'Last card tapped: ',h('b',{class:'mono'},ls.uid),' ',h('span',{class:'hint'},agoS(ls.ago))),
      h('button',{class:'ghost small',onclick:()=>{uidIn.value=ls.uid}},'Use it')))};
  if(!uid){showScan();watch=setInterval(()=>api('/status').then(s=>{S.status=s;showScan()}).catch(()=>{}),2000);d.addEventListener('close',()=>clearInterval(watch),{once:true})}
  d.replaceChildren(h('h2',{},uid?'Assign audio to '+uid:'Add a card'),
    ...(uid?[]:[h('label',{},'Card ID'),uidIn,scanBox]),
    h('label',{},'Name'),labelIn,
    ...(S.files.length?[h('div',{class:'seg'},bPick,bNew)]:[]),pickBox,newBox,err,
    h('div',{class:'foot'},h('button',{class:'ghost',onclick:()=>d.close()},'Cancel'),
      h('button',{class:'btn',onclick:async e=>{
        try{const id0=uidIn.value.trim();if(!id0)throw new Error('Tap the card on the player, or type its ID.');let fid=sel.value;
          e.target.disabled=true;
          if(mode==='new'){const file=fIn.files[0];if(!file)throw new Error('Choose an audio file.');if(!isMp3(file))throw new Error('The player plays MP3 files.');
            prog.hidden=false;fid=(await uploadFile(file,tIn.value,bar,plabel)).id}
          if(!fid)throw new Error('Choose an audio file.');
          await api('/mappings/'+encodeURIComponent(id0),json('PUT',{file_id:+fid,label:labelIn.value}));
          d.close();toast('Card assigned');await load()}
        catch(x){err.textContent=x.message;e.target.disabled=false}}},'Assign audio')));
  set(mode);d.showModal();
}

function vSettings(){
  const se=S.settings,st=S.status;
  const msg=(el,t,bad)=>{el.textContent=t;el.className=bad?'err':'hint'};
  const save=async(body,out,okText)=>{try{const r=await api('/settings',json('PUT',body));
    if(r.restarting){msg(out,'Saved. The player is restarting to join the network. Reconnect your phone to your home Wi-Fi, then open http://'+st.host+'/');return}
    msg(out,okText);await load()}catch(x){msg(out,x.message,1)}};

  // Name
  const nameIn=h('input',{value:se.name,maxlength:'40'}),nameOut=h('p',{class:'hint'});
  const nameCard=h('div',{class:'card'},h('h3',{},'Name'),h('p',{class:'hint'},'Shown in the app and on your network.'),nameIn,nameOut,
    h('div',{class:'foot'},h('button',{class:'btn',onclick:()=>save({name:nameIn.value},nameOut,'Name saved.')},'Save')));

  // Wi-Fi
  const ssidIn=h('input',{value:se.wifi_ssid,list:'nets',autocomplete:'off'}),nets=h('datalist',{id:'nets'}),passIn=h('input',{type:'password',placeholder:se.wifi_ssid?'Leave blank to keep the saved password':''}),wifiOut=h('p',{class:'hint'});
  const scan=async b=>{b.disabled=true;b.textContent='Scanning…';try{for(let i=0;i<15;i++){const r=await api('/wifi/scan');if(!r.scanning){
    nets.replaceChildren(...r.networks.sort((a,b)=>b.rssi-a.rssi).map(n=>h('option',{value:n.ssid})));msg(wifiOut,r.networks.length+' networks found. Pick one in the name box.');break}
    await new Promise(r=>setTimeout(r,1000))}}catch(x){msg(wifiOut,x.message,1)}b.disabled=false;b.textContent='Find networks'};
  const wifiCard=h('div',{class:'card'},h('h3',{},'Wi-Fi'),
    h('p',{class:'hint'},st.wifi.setup_mode?'The player isn\'t on your Wi-Fi yet. Enter your network and it will restart and join it.':
      `Connected to ${st.wifi.ssid} (${st.wifi.ip}). Changing it restarts the player.`),
    h('label',{},'Network name'),ssidIn,nets,h('label',{},'Password'),passIn,wifiOut,
    h('div',{class:'foot'},h('button',{class:'ghost',onclick:e=>scan(e.target)},'Find networks'),
      h('button',{class:'btn',onclick:()=>{const b={wifi_ssid:ssidIn.value};if(passIn.value||!se.wifi_ssid)b.wifi_password=passIn.value;save(b,wifiOut,'Wi-Fi unchanged.')}},'Save and join')));

  // Audio source
  let src=se.source;
  const urlIn=h('input',{value:se.server_url,placeholder:'http://192.168.0.15:8120'}),srcOut=h('p',{class:'hint'});
  const urlBox=h('div',{},h('label',{},'Server address'),urlIn,h('p',{class:'hint'},'Cards and audio are looked up on the server and cached on this player\'s SD card. Use this to share one library between several players.'));
  const bL=h('button',{},'On this player'),bS=h('button',{},'From a Tapestry server');
  const setSrc=s=>{src=s;bL.className=s==='local'?'on':'';bS.className=s==='server'?'on':'';urlBox.hidden=s!=='server'};
  bL.onclick=()=>setSrc('local');bS.onclick=()=>setSrc('server');setSrc(src);
  const srcCard=h('div',{class:'card'},h('h3',{},'Where cards and audio come from'),h('div',{class:'seg'},bL,bS),urlBox,srcOut,
    h('div',{class:'foot'},h('button',{class:'btn',onclick:()=>save({source:src,server_url:urlIn.value},srcOut,'Saved.')},'Save')));

  // About
  const about=h('div',{class:'card'},h('h3',{},'About this player'),h('dl',{class:'kv'},
    h('dt',{},'Address'),h('dd',{},'http://'+st.host+'/ ('+st.wifi.ip+')'),
    h('dt',{},'Firmware'),h('dd',{},st.fw),
    h('dt',{},'Player ID'),h('dd',{class:'mono'},st.id),
    h('dt',{},'SD card'),h('dd',{},st.storage.total?`${size(st.storage.used)} used of ${size(st.storage.total)}`:'Not available')),
    h('div',{class:'foot'},h('button',{class:'ghost',onclick:()=>confirm('Restart the player?')&&api('/restart',{method:'POST'}).then(()=>toast('Restarting…'))},'Restart')));

  return st.wifi.setup_mode?[wifiCard,nameCard,about]:[nameCard,srcCard,wifiCard,about];
}

// Keep the now-playing bar and the Waiting tab fresh without reloading.
async function poll(){if($('#dlg').open)return;try{
  const st=await api('/status');const changed=JSON.stringify(st.player)!==JSON.stringify(S.status.player);S.status=st;
  if(S.tab==='waiting'){const f=await api('/failed');if(JSON.stringify(f.map(x=>x.uid+x.count))!==JSON.stringify(S.failed.map(x=>x.uid+x.count))){S.failed=f;render();return}}
  if(changed)renderNow();}catch{}}
setInterval(poll,3000);
load().catch(e=>toast(e.message,1));
