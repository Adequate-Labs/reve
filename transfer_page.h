#pragma once

// Readable source of the upload page. The sketch serves transfer_page_gz.h
// instead; flasher/build.ps1 regenerates it via tools/page_gz.py when this
// file is newer, or run: python tools/page_gz.py transfer_page.h transfer_page_gz.h
static const char TRANSFER_PAGE[] PROGMEM = R"PAGE(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Memory Ornament</title><style>
:root{--bg:#eef0e9;--surface:#fbfbf8;--ink:#2b352b;--muted:#7d8a7a;--line:#dfe3d8;
 --accent:#5f8a6f;--accent-ink:#3c5a46;--danger:#b2543f}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);
 font-family:system-ui,"Segoe UI",sans-serif;font-size:15px;line-height:1.5}
.page{max-width:720px;margin:0 auto;padding:32px 24px 64px}
header{display:flex;align-items:baseline;justify-content:space-between;
 padding-bottom:24px;border-bottom:1px solid var(--line)}
.wordmark{font-size:17px;font-weight:600;letter-spacing:-.01em}
.status{display:flex;align-items:center;gap:8px;font-size:13px;color:var(--muted)}
.dot{width:8px;height:8px;border-radius:50%;background:var(--accent)}
section{margin-top:32px}
h2{font-size:13px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;
 color:var(--muted);margin:0 0 12px}
.hint{font-size:13px;color:var(--muted);margin:6px 0 0}
.drop{border:1px dashed #b9c2b2;border-radius:10px;background:var(--surface);
 padding:40px 24px;text-align:center;cursor:pointer}
.drop:hover,.drop.over{border-color:var(--accent)}
.drop .t1{font-size:15px;font-weight:600}
.drop .t2{font-size:13px;color:var(--muted);margin-top:4px}
.drop svg{display:block;margin:0 auto 12px;color:var(--muted)}
.queue{border:1px solid var(--line);border-radius:10px;background:var(--surface);overflow:hidden}
.qrow{display:flex;align-items:center;gap:12px;padding:10px 16px}
.qrow+.qrow{border-top:1px solid var(--line)}
.qrow .thumb{width:44px;height:44px;border-radius:6px;flex:0 0 auto;background:#3a4438}
.qrow .info{flex:1;min-width:0}
.qrow .nm{font-weight:600;font-size:14px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.qrow .meta{font-size:12px;color:var(--muted)}
.tag{font-size:11px;font-weight:600;color:var(--accent-ink);background:#dfe8dc;
 border-radius:4px;padding:1px 6px;margin-left:6px;vertical-align:1px}
.iconbtn{background:none;border:none;padding:6px;color:var(--muted);cursor:pointer;
 border-radius:6px;display:flex}
.iconbtn:hover{color:var(--ink);background:#edeee6}
.iconbtn.danger:hover{color:var(--danger)}
.bar{height:3px;background:var(--line);border-radius:2px;margin-top:6px;overflow:hidden}
.bar i{display:block;height:100%;width:0;background:var(--accent);border-radius:2px}
.qrow.up .bar i{width:100%;animation:ind 1.2s ease-in-out infinite alternate}
@keyframes ind{from{transform:translateX(-60%)}to{transform:translateX(60%)}}
.qrow.done .meta{color:var(--accent-ink)}
.qrow.err .meta{color:var(--danger)}
.actions{display:flex;align-items:center;gap:12px;margin-top:16px}
.btn{font:inherit;font-size:14px;font-weight:600;padding:8px 18px;border-radius:8px;
 border:1px solid transparent;cursor:pointer}
.btn.primary{background:var(--accent);color:#fff}
.btn.primary:disabled{background:#b9c6ba;cursor:default}
.btn.ghost{background:none;border-color:var(--line);color:var(--ink)}
.btn.ghost:hover{border-color:#b9c2b2}
.log{font-family:ui-monospace,Consolas,monospace;font-size:12px;color:var(--muted);
 background:var(--surface);border:1px solid var(--line);border-radius:10px;
 padding:12px 16px;white-space:pre-wrap;max-height:140px;overflow:auto}
.log .ok{color:var(--accent-ink)}
.log .bad{color:var(--danger)}
#editor{display:none}
.namelabel{display:block;font-size:13px;color:var(--muted);margin-bottom:6px}
.namefield{display:flex;align-items:center;border:1px solid var(--line);border-radius:8px;
 background:var(--surface);margin-bottom:16px;overflow:hidden}
#filename{flex:1;min-width:0;border:0;padding:10px 12px;font:inherit;color:var(--ink);background:none}
#fileext{padding:10px 12px;color:var(--muted);border-left:1px solid var(--line)}
.stage{position:relative;border-radius:10px;overflow:hidden;background:#20261f;
 touch-action:none;user-select:none}
#pv,#photo{width:100%;display:block}
#photo[hidden],#pv[hidden]{display:none}
.stage.loading #pv,.stage.loading #box{visibility:hidden}
.stage.loading::after{content:"Loading preview";position:absolute;inset:0;
 display:flex;align-items:center;justify-content:center;font-size:13px;color:#8b9a88}
#box{position:absolute;border:1.5px solid #fff;cursor:move;box-sizing:border-box;
 box-shadow:0 0 0 9999px rgba(20,26,20,.55)}
.trim{margin-top:16px}
.trimlabel{display:flex;justify-content:space-between;font-size:13px;color:var(--muted);
 margin-bottom:8px}
.trimlabel b{color:var(--ink);font-weight:600;font-variant-numeric:tabular-nums}
#strip{position:relative;height:56px;padding:0 14px;border-radius:8px;
 overflow:hidden;background:#20261f;touch-action:none;user-select:none}
#strip canvas{position:absolute;top:0;bottom:0;width:12.5%;pointer-events:none}
.dim{position:absolute;top:0;bottom:0;background:rgba(238,240,233,.55);pointer-events:none}
#sel{position:absolute;top:0;bottom:0;border:2px solid #fff;border-radius:8px;
 box-sizing:border-box;box-shadow:0 0 0 1px rgba(0,0,0,.3)}
.hd{position:absolute;top:0;bottom:0;width:22px;display:flex;align-items:center;
 justify-content:center;cursor:ew-resize}
.hd::before{content:"";width:10px;height:30px;border-radius:5px;background:#fff;
 box-shadow:0 0 0 1px rgba(0,0,0,.3)}
.hd::after{content:"";position:absolute;width:6px;height:6px;
 border:solid #20261f;border-width:0 2px 2px 0}
#hl{left:-2px}#hl::after{transform:rotate(135deg)}
#hr{right:-2px}#hr::after{transform:rotate(-45deg)}
</style></head><body>
<div class="page">
<header><span class="wordmark">Memory Ornament</span>
 <span class="status"><span class="dot"></span><span id="dev"></span></span></header>
<div id="picker">
<section>
 <h2>Add photos and videos</h2>
 <div class="drop" id="drop">
  <svg width="28" height="28" viewBox="0 0 24 24" fill="none" stroke="currentColor"
   stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round">
   <path d="M12 16V4m0 0l-4 4m4-4l4 4"/><path d="M4 16v3a1 1 0 0 0 1 1h14a1 1 0 0 0 1-1v-3"/>
  </svg>
  <div class="t1">Drop photos or videos here, or browse</div>
  <div class="t2">Converted to 466&times;466 JPEG photos or MJPEG videos before upload. Photos display for 15 seconds in slideshow mode.</div>
 </div>
 <input type="file" id="f" accept="video/*,image/*" multiple hidden>
</section>
<section id="qwrap" hidden>
 <h2>Queue</h2>
 <div class="queue" id="queue"></div>
 <div class="actions">
  <button class="btn primary" id="go" disabled>Upload</button>
  <button class="btn ghost" id="clear">Clear</button>
 </div>
</section>
<section id="logwrap" hidden>
 <h2>Activity</h2>
 <div class="log" id="log"></div>
</section>
</div>
<div id="editor">
<section>
 <h2 id="edname">Crop &amp; trim</h2>
 <label class="namelabel" for="filename">Upload filename</label>
 <div class="namefield"><input id="filename" type="text" maxlength="100" required aria-describedby="fileext namehint" autocomplete="off" spellcheck="false"><span id="fileext"></span></div>
 <p class="hint" id="namehint" style="margin:-10px 0 16px">Use letters, numbers, dots, hyphens or underscores. The extension is fixed by the upload format.</p>
 <div class="stage"><video id="pv" muted playsinline loop></video><img id="photo" alt="Photo crop preview" hidden><div id="box"></div></div>
 <p class="hint">Drag the square to set the crop region for the round display.</p>
 <div class="trim">
  <div class="trimlabel"><span>Clip length</span><b id="tr"></b></div>
  <div id="strip"><div class="dim" id="dL"></div><div class="dim" id="dR"></div>
   <div id="sel"><div class="hd" id="hl"></div><div class="hd" id="hr"></div></div></div>
 </div>
 <div class="actions" style="margin-top:24px">
  <button class="btn primary" id="save">Save</button>
  <button class="btn ghost" id="back">Back</button>
 </div>
</section>
</div>
</div>
<script>
const FPS=15,SIZE=466,MAXS=180;
const $=id=>document.getElementById(id);
$('dev').textContent=location.host;
const queue=[]; // {file,edit,thumb,state,pct,row}
const isPhoto=file=>file.type.startsWith('image/')||/\.(jpe?g|png|webp|gif|bmp|avif|heic|heif)$/i.test(file.name);
async function loadPhoto(file,img=new Image()){
 const url=URL.createObjectURL(file);
 try{img.src=url;await img.decode();return img}
 catch(e){throw new Error('browser cannot decode this photo - try JPEG or PNG')}
 finally{URL.revokeObjectURL(url)}
}
const baseName=file=>file.name.replace(/\.[^.]+$/,'').replace(/[^\w.-]/g,'_');
const uploadExt=file=>isPhoto(file)?'.jpg':'.avi';
const uploadName=it=>(it.name??baseName(it.file))+uploadExt(it.file);
const displayName=it=>it.name===undefined?it.file.name:uploadName(it);
const fmt=n=>n>1e6?(n/1e6).toFixed(1)+' MB':Math.max(1,n>>10)+' KB';
const logEl=$('log');
const log=(m,cls,it)=>{$('logwrap').hidden=false;
 const d=document.createElement('div');if(cls)d.className=cls;d.textContent=m;
 logEl.appendChild(d);logEl.scrollTop=logEl.scrollHeight;
 if(it)(it.logs=it.logs||[]).push(d)};

/* ---------- picker ---------- */
$('drop').onclick=()=>$('f').click();
['dragover','dragleave','drop'].forEach(ev=>$('drop').addEventListener(ev,e=>{
 e.preventDefault();$('drop').classList.toggle('over',ev==='dragover');
 if(ev==='drop')addFiles(e.dataTransfer.files)}));
$('f').addEventListener('change',()=>addFiles($('f').files));
function addFiles(fs){
 for(const f of fs){const it={file:f,edit:null,state:'idle',pct:0};queue.push(it);thumb(it)}
 renderQueue();
}
// one seek to grab a poster frame for the queue row
async function thumb(it){
 if(isPhoto(it.file)){
  try{
   const img=await loadPhoto(it.file),s=Math.min(img.naturalWidth,img.naturalHeight);
   const c=document.createElement('canvas');c.width=c.height=44;
   c.getContext('2d').drawImage(img,(img.naturalWidth-s)/2,(img.naturalHeight-s)/2,s,s,0,0,44,44);
   it.thumb=c;
  }catch(e){}
  renderQueue();return;
 }
 const v=document.createElement('video');v.muted=true;v.playsInline=true;
 v.src=URL.createObjectURL(it.file);
 try{
  await new Promise((r,j)=>{v.onloadedmetadata=r;v.onerror=j});
  it.dur=v.duration;
  v.currentTime=Math.min(1,v.duration/4);
  await new Promise(r=>v.onseeked=r);
  const c=document.createElement('canvas');c.width=c.height=44;
  const s=Math.min(v.videoWidth,v.videoHeight);
  c.getContext('2d').drawImage(v,(v.videoWidth-s)/2,(v.videoHeight-s)/2,s,s,0,0,44,44);
  it.thumb=c;
 }catch(e){}
 URL.revokeObjectURL(v.src);renderQueue();
}
function stateText(it){
 if(it.state==='done')return 'uploaded';
 if(it.state==='err')return 'failed (see activity)';
 if(it.state==='conv')return 'converting '+it.pct+'%';
 if(it.state==='up')return 'uploading';
 return fmt(it.file.size)+(isPhoto(it.file)?' · photo · 15s slideshow':it.dur?` · ${it.dur.toFixed(0)}s`:'');
}
function renderQueue(){
 $('qwrap').hidden=!queue.length;
 const el=$('queue');el.innerHTML='';
 queue.forEach((it,i)=>{
  const r=document.createElement('div');
  r.className='qrow'+(it.state!=='idle'?' '+it.state:'');
  const th=it.thumb||document.createElement('canvas');
  th.className='thumb';if(!it.thumb){th.width=th.height=44}
  const info=document.createElement('div');info.className='info';
  info.innerHTML=`<div class="nm"></div>
   <div class="meta">${stateText(it)}</div>
   ${(it.state==='conv'||it.state==='up')?`<div class="bar"><i style="width:${it.pct}%"></i></div>`:''}`;
  const nm=info.querySelector('.nm');nm.textContent=displayName(it);
  if(it.edit)nm.insertAdjacentHTML('beforeend','<span class="tag">edited</span>');
  const ed=document.createElement('button');ed.className='iconbtn';ed.title='Edit';
  ed.innerHTML='<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round"><path d="M4 20l4.5-1L20 7.5a2.1 2.1 0 0 0-3-3L5.5 16 4 20z"/></svg>';
  ed.onclick=()=>openEditor(it);
  const rm=document.createElement('button');rm.className='iconbtn danger';rm.title='Remove';
  rm.innerHTML='<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linecap="round"><path d="M6 6l12 12M18 6L6 18"/></svg>';
  rm.onclick=()=>{queue.splice(i,1);
   (it.logs||[]).forEach(d=>d.remove());
   if(!logEl.children.length)$('logwrap').hidden=true;
   renderQueue()};
  r.append(th,info,ed,rm);el.appendChild(r);
 });
 $('go').disabled=!queue.length;
}
$('clear').onclick=()=>{queue.length=0;renderQueue()};

/* ---------- editor ---------- */
const pv=$('pv'),box=$('box'),strip=$('strip'),sel=$('sel'),
 dL=$('dL'),dR=$('dR'),hl=$('hl'),hr=$('hr'),tr=$('tr');
let cur=null,side=0,dur=0,f0=0,f1=1;
let cropW=0,cropH=0;
const photo=$('photo');
async function openEditor(it){
 cur=it;
 $('filename').value=it.name??baseName(it.file);
 $('filename').setCustomValidity('');
 $('fileext').textContent=uploadExt(it.file);
 $('picker').style.display='none';$('editor').style.display='block';
 document.querySelector('.stage').classList.add('loading');
 const still=isPhoto(it.file);
 pv.hidden=still;photo.hidden=!still;
 document.querySelector('.trim').style.display=still?'none':'';
 $('edname').textContent=(still?'Crop: ':'Crop & trim: ')+it.file.name;
 if(still){
  try{
   await loadPhoto(it.file,photo);
   if(cur!==it)return;
   cropW=photo.naturalWidth;cropH=photo.naturalHeight;
   side=Math.min(cropW,cropH);
   const e=it.edit||{sx:(cropW-side)/2,sy:(cropH-side)/2};
   document.querySelector('.stage').classList.remove('loading');
   placeBox(e.sx,e.sy);
  }catch(e){closeEditor(false);log('Error on '+it.file.name+': '+e.message,'bad',it)}
  return;
 }
 it._url=it._url||URL.createObjectURL(it.file);pv.src=it._url;
 try{await new Promise((r,j)=>{pv.onloadedmetadata=r;
  pv.onerror=()=>j(new Error('cannot read this file'))})}
 catch(e){closeEditor(false);log('Error on '+it.file.name+': '+e.message,'bad',it);return}
 dur=pv.duration;
 // HEVC and other unsupported codecs: metadata loads but frames decode black or not at all
 if(!pv.videoWidth||!(await probeFrames(pv)))
  {closeEditor(false);log('Error on '+it.file.name+': cannot decode this codec - try H.264 MP4','bad',it);return}
 cropW=pv.videoWidth;cropH=pv.videoHeight;
 side=Math.min(cropW,cropH);
 const e=it.edit||{t0:0,t1:Math.min(dur,MAXS),sx:(pv.videoWidth-side)/2,sy:(pv.videoHeight-side)/2};
 f0=e.t0/dur;f1=e.t1/dur;
 pv.currentTime=e.t0;
 updSel();placeBox(e.sx,e.sy);
 // stay paused through probing + filmstrip; playback starts once thumbs finish
 strip.querySelectorAll('canvas').forEach(i=>i.remove());
 thumbs(0,cur);
}
// draw a few sampled frames and check for any non-black pixel
async function probeFrames(v){
 const c=document.createElement('canvas');c.width=c.height=8;
 const cx=c.getContext('2d');
 for(const t of [0.1,0.5,0.9]){
  v.currentTime=v.duration*t;
  await Promise.race([new Promise(r=>v.onseeked=r),new Promise(r=>setTimeout(r,2000))]);
  try{cx.drawImage(v,0,0,8,8)}catch(e){continue}
  const px=cx.getImageData(0,0,8,8).data;
  for(let k=0;k<px.length;k+=4)if(px[k]>16||px[k+1]>16||px[k+2]>16)return true;
 }
 return false;
}
// filmstrip: 8 thumbnails spread across the video; drawn one seek at a time
// preview loops inside the trimmed window only
pv.addEventListener('timeupdate',()=>{
 if(cur&&!pv.paused&&pv.currentTime>=f1*dur)pv.currentTime=f0*dur;
});
async function thumbs(i,mine){
 if(i>=8||cur!==mine){if(cur===mine){pv.currentTime=f0*dur;
  pv.oncanplay=()=>{pv.oncanplay=null;
   document.querySelector('.stage').classList.remove('loading');
   pv.play().catch(()=>{})};
  if(pv.readyState>=3)pv.oncanplay()}return}
 pv.currentTime=dur*i/8;
 await Promise.race([new Promise(r=>pv.onseeked=r),new Promise(r=>setTimeout(r,3000))]);
 const c=document.createElement('canvas');c.height=56;
 c.width=Math.max(8,Math.round(56*pv.videoWidth/pv.videoHeight));
 try{c.getContext('2d').drawImage(pv,0,0,c.width,c.height)}catch(e){}
 c.style.left=i*12.5+'%';
 strip.insertBefore(c,dL);
 thumbs(i+1,mine);
}
// selection window is a fraction of duration: f0..f1, min gap 0.1s, max span MAXS
function updSel(){
 const mn=0.1/dur,mx=Math.min(1,MAXS/dur);
 f1=Math.min(Math.max(f1,f0+mn),f0+mx,1);
 f0=Math.min(Math.max(f0,0),f1-mn);
 sel.style.left=f0*100+'%';sel.style.width=(f1-f0)*100+'%';
 dL.style.width=f0*100+'%';dR.style.left=f1*100+'%';dR.style.width=(1-f1)*100+'%';
 tr.textContent=(f0*dur).toFixed(1)+'s - '+(f1*dur).toFixed(1)+'s';
}
// track width excludes the strip's horizontal padding
const fracAt=x=>{const r=strip.getBoundingClientRect();
 return Math.min(1,Math.max(0,(x-r.left-14)/(r.width-28)))};
let td=null;
const tstart=mode=>e=>{td={mode,x:fracAt(e.clientX),f0,f1};sel.setPointerCapture(e.pointerId)};
hl.addEventListener('pointerdown',tstart('l'));
hr.addEventListener('pointerdown',tstart('r'));
sel.addEventListener('pointerdown',e=>{if(!e.target.classList.contains('hd'))tstart('m')(e)});
sel.addEventListener('pointermove',e=>{
 if(!td)return;
 const d=fracAt(e.clientX)-td.x;
 if(td.mode==='l')f0=td.f0+d;
 else if(td.mode==='r')f1=td.f1+d;
 else{const w=td.f1-td.f0;f0=Math.min(1-w,Math.max(0,td.f0+d));f1=f0+w}
 updSel();
 pv.currentTime=(td.mode==='r'?f1:f0)*dur;
});
sel.addEventListener('pointerup',()=>td=null);
// crop box is a fixed-size square; only its position changes
const scale=()=>(cur&&isPhoto(cur.file)?photo:pv).clientWidth/cropW;
function placeBox(sx,sy){
 const s=scale(),bs=side*s;
 box.style.width=box.style.height=bs+'px';
 box.style.left=sx*s+'px';box.style.top=sy*s+'px';
 box._sx=sx;box._sy=sy;
}
let drag=null;
box.addEventListener('pointerdown',e=>{drag={x:e.clientX,y:e.clientY,sx:box._sx,sy:box._sy};
 box.setPointerCapture(e.pointerId)});
box.addEventListener('pointermove',e=>{
 if(!drag)return;
 const s=scale(),maxX=cropW-side,maxY=cropH-side;
 placeBox(Math.min(maxX,Math.max(0,drag.sx+(e.clientX-drag.x)/s)),
        Math.min(maxY,Math.max(0,drag.sy+(e.clientY-drag.y)/s)));
});
box.addEventListener('pointerup',()=>drag=null);
$('filename').addEventListener('input',()=>$('filename').setCustomValidity(''));
function closeEditor(save){
 if(save&&cur){
  const input=$('filename'),name=input.value.trim();
  input.setCustomValidity(/^[\w.-]+$/.test(name)&&/[^.]/.test(name)?'':'Enter a filename using letters, numbers, dots, hyphens or underscores.');
  if(!input.reportValidity())return;
  cur.name=name;
  cur.edit={t0:f0*dur,t1:f1*dur,sx:box._sx,sy:box._sy};
 }
 cur=null;
 $('editor').style.display='none';$('picker').style.display='block';
 pv.pause();pv.removeAttribute('src');pv.load();
 renderQueue();
}
$('save').onclick=()=>closeEditor(true);
$('back').onclick=()=>closeEditor(false);

/* ---------- conversion + upload ---------- */
function u8(v){const b=new Uint8Array(4);new DataView(b.buffer).setUint32(0,v,true);return b}
function str(s){return[...s].map(c=>c.charCodeAt(0))}
function buildAVI(frames,fps){
 const us=Math.round(1e6/fps);
 const moviLen=4+frames.reduce((s,f)=>s+8+f.length+(f.length&1),0);
 const strlLen=4+64+48, hdrlLen=4+64+8+strlLen, idxLen=16*frames.length;
 const out=new Uint8Array(8+4+8+hdrlLen+8+moviLen+8+idxLen);let p=0,off=[];
 const W=a=>{out.set(a,p);p+=a.length};
 W(str('RIFF'));W(u8(4+8+hdrlLen+8+moviLen+8+idxLen));W(str('AVI '));
 W(str('LIST'));W(u8(hdrlLen));W(str('hdrl'));
 W(str('avih'));W(u8(56));W(u8(us));W(u8(0));W(u8(0));W(u8(0x10));W(u8(frames.length));W(u8(0));W(u8(1));W(u8(0));W(u8(SIZE));W(u8(SIZE));W(u8(0));W(u8(0));W(u8(0));W(u8(0));
 W(str('LIST'));W(u8(strlLen));W(str('strl'));
 W(str('strh'));W(u8(56));W(str('vidsMJPG'));W(u8(0));W(u8(0));W(u8(0));W(u8(1));W(u8(fps));W(u8(0));W(u8(frames.length));W(u8(0));W(u8(0xFFFFFFFF));W(u8(0));W(u8(SIZE<<16));W(u8(SIZE));
 W(str('strf'));W(u8(40));W(u8(40));W(u8(SIZE));W(u8(SIZE));W(u8(1|24<<16));W(str('MJPG'));W(u8(SIZE*SIZE*3));W(u8(0));W(u8(0));W(u8(0));W(u8(0));
 W(str('LIST'));W(u8(moviLen));W(str('movi'));
 const movi=p;
 for(const f of frames){off.push(p-movi);W(str('00dc'));W(u8(f.length));W(f);if(f.length&1)p++}
 W(str('idx1'));W(u8(idxLen));
 for(let i=0;i<frames.length;i++){W(str('00dc'));W(u8(0x10));W(u8(off[i]));W(u8(frames[i].length))}
 return out;
}
async function convert(it){
 const file=it.file,e=it.edit;
 if(isPhoto(file)){
  const img=await loadPhoto(file),sd=Math.min(img.naturalWidth,img.naturalHeight);
  const cv=document.createElement('canvas');cv.width=cv.height=SIZE;
  const cx=cv.getContext('2d');cx.fillStyle='#000';cx.fillRect(0,0,SIZE,SIZE);
  cx.drawImage(img,e?e.sx:(img.naturalWidth-sd)/2,e?e.sy:(img.naturalHeight-sd)/2,sd,sd,0,0,SIZE,SIZE);
  const blob=await new Promise(r=>cv.toBlob(r,'image/jpeg',0.6));
  if(!blob)throw new Error('could not convert this photo');
  it.pct=100;return new Uint8Array(await blob.arrayBuffer());
 }
 const v=document.createElement('video');v.muted=true;v.playsInline=true;
 v.src=URL.createObjectURL(file);
 await new Promise((r,j)=>{v.onloadedmetadata=r;v.onerror=()=>j(new Error('browser cannot read this file'))});
 if(!v.videoWidth)throw new Error('browser cannot decode this codec - try H.264 MP4');
 const sd=Math.min(v.videoWidth,v.videoHeight);
 const t0=e?e.t0:0, t1=e?e.t1:v.duration;
 const sx=e?e.sx:(v.videoWidth-sd)/2, sy=e?e.sy:(v.videoHeight-sd)/2;
 const n=Math.min(Math.max(1,Math.round((t1-t0)*FPS)),FPS*MAXS);
 const cv=document.createElement('canvas');cv.width=cv.height=SIZE;
 const cx=cv.getContext('2d');
 const frames=[];let anyBright=false;
 for(let i=0;i<n;i++){
  v.currentTime=t0+i/FPS;await new Promise(r=>v.onseeked=r);
  cx.drawImage(v,sx,sy,sd,sd,0,0,SIZE,SIZE);
  // catch browsers that decode nothing: every frame comes out solid black
  const px=cx.getImageData(0,0,SIZE,SIZE).data;
  for(let k=0;k<px.length;k+=997*4){if(px[k]>16||px[k+1]>16||px[k+2]>16){anyBright=true;break}}
  frames.push(new Uint8Array(await(await new Promise(r=>cv.toBlob(r,'image/jpeg',0.6))).arrayBuffer()));
  it.pct=Math.round((i+1)/n*100);renderQueue();
 }
 URL.revokeObjectURL(v.src);
 if(!anyBright)throw new Error('video decoded to black - codec unsupported, try H.264 MP4');
 return buildAVI(frames,FPS);
}
$('go').onclick=async()=>{
 const go=$('go');
 if(!queue.length)return;
 let uploaded=0;
 go.disabled=true;
 for(const it of queue){
  const file=it.file;
  const name=uploadName(it);
  it.state='conv';it.pct=0;renderQueue();
  log('Converting '+file.name+' ...',null,it);
  try{
   const avi=await convert(it);
   it.state='up';renderQueue();
   log('Uploading '+name+' ('+(avi.length>>10)+' KB) ...',null,it);
   const fd=new FormData();fd.append('file',new Blob([avi]),name);
   const r=await fetch('/upload',{method:'POST',body:fd});
   it.state=r.ok?'done':'err';renderQueue();
   if(r.ok)uploaded++;
   log(r.ok?'Done: '+name:'Upload failed: '+r.status,r.ok?'ok':'bad',it);
  }catch(e){it.state='err';renderQueue();log('Error on '+file.name+': '+e.message,'bad',it)}
 }
 if(queue.length>1)
  log(uploaded===queue.length?'All files uploaded.':
   'Batch complete: '+uploaded+' of '+queue.length+' files uploaded. See errors above.');
 queue.length=0;renderQueue();$('f').value='';
 go.disabled=false;
};
</script></body></html>
)PAGE";
