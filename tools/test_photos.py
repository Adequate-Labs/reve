import argparse
import re
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--browser", default="C:/Program Files/Google/Chrome/Application/chrome.exe")
args = parser.parse_args()
root = Path(__file__).resolve().parent.parent
source = (root / "transfer_page.h").read_text(encoding="utf-8")
page = re.search(r'R"PAGE\((.*?)\)PAGE"', source, re.S).group(1)
tests = r"""
(async()=>{
 const sendResult=window.fetch.bind(window);
 const results=[];
 const check=(ok,message)=>{if(!ok)throw new Error(message);results.push(message)};
 try{
  const c=document.createElement('canvas');c.width=200;c.height=100;
  const cx=c.getContext('2d');cx.fillStyle='red';cx.fillRect(0,0,100,100);
  cx.fillStyle='blue';cx.fillRect(100,0,100,100);
  const file=new File([await new Promise(r=>c.toBlob(r,'image/png'))],'landscape.PNG',{type:'image/png'});
  check(isPhoto(file)&&isPhoto(new File([],'portrait.JPEG'))&&!isPhoto(new File([],'clip.mp4')),'photo classification');
  const it={file,edit:{sx:100,sy:0},state:'idle',pct:0};
  const jpeg=await convert(it);
  check(jpeg[0]===255&&jpeg[1]===216&&jpeg[jpeg.length-1]===217,'photo is a standalone JPEG');
  const img=await loadPhoto(new File([jpeg],'photo.jpg',{type:'image/jpeg'}));
  check(img.naturalWidth===466&&img.naturalHeight===466,'photo output is 466x466');
  const sample=document.createElement('canvas');sample.width=sample.height=1;
  sample.getContext('2d').drawImage(img,0,0,1,1);
  let px=sample.getContext('2d').getImageData(0,0,1,1).data;
  check(px[2]>200&&px[0]<30,'chosen crop is preserved');
  await openEditor(it);
  check(pv.hidden&&!photo.hidden&&document.querySelector('.trim').style.display==='none','photo editor hides video and trim controls');
  check(box._sx===100&&box._sy===0&&scale()>0,'photo editor restores crop');
  placeBox(0,0);closeEditor(true);
  check(it.edit.sx===0&&it.edit.sy===0,'photo crop saves');
  const centered=await convert({file,edit:null});
  check(centered.length>0,'unedited photo uses default crop');
  cx.clearRect(0,0,200,100);
  const transparent=new File([await new Promise(r=>c.toBlob(r,'image/png'))],'transparent.png',{type:'image/png'});
  const black=await convert({file:transparent,edit:null});
  const blackImg=await loadPhoto(new File([black],'black.jpg',{type:'image/jpeg'}));
  sample.getContext('2d').drawImage(blackImg,0,0,1,1);
  px=sample.getContext('2d').getImageData(0,0,1,1).data;
  check(px[0]<5&&px[1]<5&&px[2]<5,'transparent photos become black and black photos are accepted');
  let rejected=false;
  try{await convert({file:new File(['bad image'],'bad.heic',{type:'image/heic'}),edit:null})}catch(e){rejected=/cannot decode this photo/.test(e.message)}
  check(rejected,'unsupported photos report a useful error');
  const avi=buildAVI([jpeg,jpeg],FPS);
  check(new TextDecoder().decode(avi.slice(0,4))==='RIFF'&&new TextDecoder().decode(avi.slice(8,12))==='AVI ','video AVI builder still works');
  const requests=[];
  window.fetch=async(url,options)=>{requests.push({url,file:options.body.get('file')});return {ok:true,status:200}};
  queue.push(it,{file:transparent,edit:null,state:'idle',pct:0});
  await $('go').onclick();
  check(requests.length===2&&requests.every(r=>r.url==='/upload'&&r.file.name.endsWith('.jpg')),'batch photos upload with JPEG filenames');
  check(queue.length===0&&logEl.textContent.includes('All files uploaded.'),'mixed-media completion wording');
  document.body.replaceChildren();
  const out=document.createElement('pre');out.id='result';out.textContent='PASS '+results.length+' checks\n'+results.join('\n');document.body.appendChild(out);
 }catch(e){document.body.replaceChildren();const out=document.createElement('pre');out.id='result';out.textContent='FAIL '+e.stack;document.body.appendChild(out)}
 await sendResult('/result',{method:'POST',body:document.getElementById('result').textContent});
})();
"""
page = page.replace("</script>", tests + "</script>")
done = threading.Event()
result = []


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(page.encode("utf-8"))

    def do_POST(self):
        result.append(self.rfile.read(int(self.headers["Content-Length"])).decode("utf-8"))
        self.send_response(200)
        self.end_headers()
        done.set()

    def log_message(self, *args):
        pass


server = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
threading.Thread(target=server.serve_forever, daemon=True).start()
with tempfile.TemporaryDirectory(prefix="ornament-photo-test-") as tmp:
    browser = subprocess.Popen([
        args.browser, "--headless", "--disable-gpu", "--no-first-run",
        "--no-default-browser-check", f"--user-data-dir={tmp}/profile",
        f"http://127.0.0.1:{server.server_port}",
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        if not done.wait(60):
            raise SystemExit("Browser tests did not finish.")
        print(result[0])
        if not result[0].startswith("PASS"):
            raise SystemExit(1)
    finally:
        browser.terminate()
        browser.wait(timeout=10)
        server.shutdown()
