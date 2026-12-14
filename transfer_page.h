#pragma once

// --- upload page: browser crops to 466x466, encodes MJPEG AVI, POSTs to /upload ---
static const char TRANSFER_PAGE[] PROGMEM = R"PAGE(
<!DOCTYPE html><html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Memory Ornament</title><style>
body{font-family:sans-serif;max-width:480px;margin:2rem auto;padding:0 1rem}
button{font-size:1rem;padding:.6rem 1rem}#log{white-space:pre-wrap;font-size:.85rem}
#spin{display:none;width:1.1em;height:1.1em;margin-left:.6em;vertical-align:-.15em;
 border:3px solid #ccc;border-top-color:#333;border-radius:50%;animation:r .8s linear infinite}
body.busy #spin{display:inline-block}
@keyframes r{to{transform:rotate(360deg)}}
.row{display:flex;align-items:center;gap:.5rem;padding:.4rem 0;border-bottom:1px solid #ddd}
.row .nm{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.row .meta{font-size:.8rem;color:#666}
#editor{display:none}
#stage{position:relative;width:100%;touch-action:none;user-select:none}
#pv{width:100%;display:block}
#box{position:absolute;border:2px solid #0af;box-shadow:0 0 0 9999px rgba(0,0,0,.45);
 cursor:move;box-sizing:border-box}
input[type=range]{width:100%}
</style></head><body>
<h2>Memory Ornament</h2>
<div id="picker">
 <input type="file" id="f" accept="video/*" multiple><span id="spin"></span>
 <div id="list"></div>
 <button id="go" disabled>Upload</button>
</div>
<div id="editor">
 <div id="stage"><video id="pv" muted playsinline></video><div id="box"></div></div>
 <p>Trim: <span id="tr"></span><br>
 <input type="range" id="t0"><input type="range" id="t1"></p>
 <p>Drag the blue box to choose the crop area.</p>
 <button id="save">Save</button>
</div>
<div id="log"></div>
<script>
const FPS=15, SIZE=466, MAXS=180;
const log=m=>document.getElementById('log').textContent+=m+'\n';
const fi=document.getElementById('f');
let queue=[]; // {file, edit:{t0,t1,sx,sy} or null}
let picked=false;
fi.addEventListener('click',()=>{picked=false;document.body.classList.add('busy')});
fi.addEventListener('change',()=>{picked=true;document.body.classList.remove('busy');
 for(const f of fi.files)queue.push({file:f,edit:null});
 renderList()});
// dialog cancelled -> no change event; clear spinner when focus returns
addEventListener('focus',()=>setTimeout(()=>{if(!picked)document.body.classList.remove('busy')},300));

function renderList(){
 const l=document.getElementById('list');l.innerHTML='';
 queue.forEach((it,i)=>{
  const r=document.createElement('div');r.className='row';
  const nm=document.createElement('span');nm.className='nm';nm.textContent=it.file.name;
  const meta=document.createElement('span');meta.className='meta';
  meta.textContent=it.edit?'edited':'default';
  const b=document.createElement('button');b.textContent='Edit';
  b.onclick=()=>openEditor(it,meta);
  r.append(nm,meta,b);l.appendChild(r);
 });
 document.getElementById('go').disabled=!queue.length;
}

// --- per-file editor ---
const pv=document.getElementById('pv'),box=document.getElementById('box'),
 t0=document.getElementById('t0'),t1=document.getElementById('t1'),tr=document.getElementById('tr');
let cur=null,side=0;
async function openEditor(it,metaEl){
 cur={it,metaEl};
 document.getElementById('picker').style.display='none';
 document.getElementById('editor').style.display='block';
 if(!pv.src||cur.url!==it._url){it._url=it._url||URL.createObjectURL(it.file);pv.src=it._url;cur.url=it._url}
 await new Promise((r,j)=>{pv.onloadedmetadata=r;pv.onerror=()=>j(new Error('cannot read this file'))});
 const d=pv.duration;
 side=Math.min(pv.videoWidth,pv.videoHeight);
 const e=it.edit||{t0:0,t1:Math.min(d,MAXS),sx:(pv.videoWidth-side)/2,sy:(pv.videoHeight-side)/2};
 // slider range is milliseconds so short videos still get fine control
 for(const t of[t0,t1]){t.min=0;t.max=Math.round(Math.min(d,MAXS)*1000);t.step=100}
 t0.value=e.t0*1000;t1.value=e.t1*1000;
 updTrim();placeBox(e.sx,e.sy);
}
function updTrim(){
 let a=+t0.value,b=+t1.value;
 if(a>b-100){if(document.activeElement===t0)t0.value=a=b-100;else t1.value=b=a+100}
 tr.textContent=(a/1000).toFixed(1)+'s - '+(b/1000).toFixed(1)+'s';
 pv.currentTime=(document.activeElement===t0?a:b)/1000;
}
t0.oninput=t1.oninput=updTrim;
// crop box is a fixed-size square; only its position changes
function scale(){return pv.clientWidth/pv.videoWidth}
function placeBox(sx,sy){
 const s=scale(),bs=side*s;
 box.style.width=box.style.height=bs+'px';
 box.style.left=sx*s+'px';box.style.top=sy*s+'px';
 box._sx=sx;box._sy=sy;
}
let drag=null;
box.addEventListener('pointerdown',e=>{drag={x:e.clientX,y:e.clientY,sx:box._sx,sy:box._sy};box.setPointerCapture(e.pointerId)});
box.addEventListener('pointermove',e=>{
 if(!drag)return;
 const s=scale(),maxX=pv.videoWidth-side,maxY=pv.videoHeight-side;
 const nx=Math.min(maxX,Math.max(0,drag.sx+(e.clientX-drag.x)/s));
 const ny=Math.min(maxY,Math.max(0,drag.sy+(e.clientY-drag.y)/s));
 placeBox(nx,ny);
});
box.addEventListener('pointerup',()=>drag=null);
document.getElementById('save').onclick=()=>{
 cur.it.edit={t0:+t0.value/1000,t1:+t1.value/1000,sx:box._sx,sy:box._sy};
 cur.metaEl.textContent='edited';
 document.getElementById('editor').style.display='none';
 document.getElementById('picker').style.display='block';
 pv.removeAttribute('src');pv.load();
};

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
async function convert(file,e){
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
 }
 URL.revokeObjectURL(v.src);
 if(!anyBright)throw new Error('video decoded to black - codec unsupported, try H.264 MP4');
 return buildAVI(frames,FPS);
}
document.getElementById('go').onclick=async()=>{
 const go=document.getElementById('go');
 if(!queue.length)return;
 let uploaded=0;
 go.disabled=true;document.body.classList.add('busy');
 for(const it of queue){
  const file=it.file;
  const name=file.name.replace(/\.[^.]+$/,'').replace(/[^\w.-]/g,'_')+'.avi';
  log('Converting '+file.name+' ...');
  try{
   const avi=await convert(file,it.edit);
   log('Uploading '+name+' ('+(avi.length>>10)+' KB) ...');
   const fd=new FormData();fd.append('file',new Blob([avi]),name);
   const r=await fetch('/upload',{method:'POST',body:fd});
   if(r.ok)uploaded++;
   log(r.ok?'Done: '+name:'Upload failed: '+r.status);
  }catch(e){log('Error on '+file.name+': '+e.message)}
 }
 log(uploaded===queue.length?'All videos uploaded.':'Batch complete: '+uploaded+' of '+queue.length+' videos uploaded. See errors above.');
 queue=[];renderList();fi.value='';
 go.disabled=false;document.body.classList.remove('busy');
};
</script></body></html>
)PAGE";
