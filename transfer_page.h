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
</style></head><body>
<h2>Memory Ornament</h2>
<p>Videos are center-cropped to 466x466 and converted to 15 fps AVI on this device before upload.</p>
<input type="file" id="f" accept="video/*" multiple><span id="spin"></span>
<button id="go">Convert &amp; upload</button>
<div id="log"></div>
<script>
const FPS=15, SIZE=466, MAXS=180;
const log=m=>document.getElementById('log').textContent+=m+'\n';
const fi=document.getElementById('f');
let picked=false;
fi.addEventListener('click',()=>{picked=false;document.body.classList.add('busy')});
fi.addEventListener('change',()=>{picked=true;document.body.classList.remove('busy');
 log(fi.files.length+' file(s) selected')});
// dialog cancelled -> no change event; clear spinner when focus returns
addEventListener('focus',()=>setTimeout(()=>{if(!picked)document.body.classList.remove('busy')},300));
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
async function convert(file){
 const v=document.createElement('video');v.muted=true;v.playsInline=true;
 v.src=URL.createObjectURL(file);
 await new Promise((r,j)=>{v.onloadedmetadata=r;v.onerror=()=>j(new Error('browser cannot read this file'))});
 if(!v.videoWidth)throw new Error('browser cannot decode this codec - try H.264 MP4');
 const n=Math.min(Math.max(1,Math.round(v.duration*FPS)),FPS*MAXS);
 const cv=document.createElement('canvas');cv.width=cv.height=SIZE;
 const cx=cv.getContext('2d');
 const side=Math.min(v.videoWidth,v.videoHeight);
 const sx=(v.videoWidth-side)/2,sy=(v.videoHeight-side)/2;
 const frames=[];let anyBright=false;
 for(let i=0;i<n;i++){
  v.currentTime=i/FPS;await new Promise(r=>v.onseeked=r);
  cx.drawImage(v,sx,sy,side,side,0,0,SIZE,SIZE);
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
 const files=document.getElementById('f').files;
 const go=document.getElementById('go');
 if(!files.length)return;
 let uploaded=0;
 go.disabled=true;document.body.classList.add('busy');
 for(const file of files){
  const name=file.name.replace(/\.[^.]+$/,'').replace(/[^\w.-]/g,'_')+'.avi';
  log('Converting '+file.name+' ...');
  try{
   const avi=await convert(file);
   log('Uploading '+name+' ('+(avi.length>>10)+' KB) ...');
   const fd=new FormData();fd.append('file',new Blob([avi]),name);
   const r=await fetch('/upload',{method:'POST',body:fd});
   if(r.ok)uploaded++;
   log(r.ok?'Done: '+name:'Upload failed: '+r.status);
  }catch(e){log('Error on '+file.name+': '+e.message)}
 }
 log(uploaded===files.length?'All videos uploaded.':'Batch complete: '+uploaded+' of '+files.length+' videos uploaded. See errors above.');
 go.disabled=false;document.body.classList.remove('busy');
};
</script></body></html>
)PAGE";
