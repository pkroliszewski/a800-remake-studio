"""Build a self-contained local index. No web server or remote requests."""
from pathlib import Path
import html
import json

root=Path(__file__).resolve().parents[1]
folder=root/'captures'
items=[]
for path in sorted(folder.glob('*/frame_*/enhanced.png')):
    if path.parent.parent.name not in ('standard','lit') or not path.with_name('original.png').exists():
        continue
    number=path.parent.name.split('_')[-1]
    if not number.isdigit():
        continue
    label=('Bump' if path.parent.parent.name=='lit' else 'Artwork')+' · '+str(int(number))
    items.append((str(path.parent.relative_to(folder)),label))
if not items:
    raise SystemExit('No samples')
options=''.join('<option value="'+html.escape(p)+'">'+html.escape(label)+'</option>' for p,label in items)
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>A800 Remake Studio · Frame review</title>
<style>
*{box-sizing:border-box}body{max-width:1392px;margin:3vh auto;padding:0 20px;background:#091215;color:#e3f1ea;font:16px system-ui}
header,nav{display:flex;align-items:center;gap:14px;flex-wrap:wrap;margin:16px 0}
strong{font-size:22px;margin-right:auto}select,button{background:#163039;color:inherit;padding:9px 14px;border:1px solid #39616b;border-radius:7px;font:inherit;cursor:pointer}
input{flex:1;accent-color:#ffc878}figure{position:relative;margin:0;aspect-ratio:7/5;background:black}
img{image-rendering:pixelated;width:100%;position:absolute;inset:0}i{position:absolute;height:100%;border-right:2px solid #ffc878}
small{color:#8cb5bb}a{color:#ffc878}
</style>
<header><strong>A800 Remake Studio</strong><small>H.E.R.O. · local review</small><select id="scene" aria-label="Frame">OPTIONS</select></header>
<nav><button id="native">Atari</button><input id="range" type="range" min="0" max="100" value="36" aria-label="Comparison split"><button id="art">ANTIC-II</button></nav>
<figure><img id="after" alt="Artwork"><img id="before" alt="Original raster"><i></i></figure>
<nav><small>Drag the divider or select a full view.</small><a id="open">Open PNG</a></nav>
<script>
const el=id=>document.getElementById(id)
function show(){
 const path=el('scene').value
 el('before').src=path+'/original.png'
 el('open').href=el('after').src=path+'/enhanced.png'
}
function split(n){
 el('range').value=n
 el('before').style.clipPath='inset(0 '+(100-n)+'% 0 0)'
 const line=document.querySelector('i')
 line.style.left=n+'%';line.hidden=n==0||n==100
}
el('native').onclick=()=>split(100)
el('art').onclick=()=>split(0)
el('range').oninput=e=>split(e.target.value)
el('scene').onchange=show
show();split(36)
</script></html>"""
(folder/'index.html').write_text(page.replace('OPTIONS',options))
print('Review:',len(items),'frames')
