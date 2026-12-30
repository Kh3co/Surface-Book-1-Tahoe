import sys,base64,json
from pathlib import Path as P
sys.path.insert(0,'../theme-preview')
from icons import icons,uri
art=P('art.js').read_text('utf8')
P('atlas.html').write_text('<!doctype html><meta charset="utf-8"><body><script>'+art+'\nmakeArt()</script></body>','utf-8')
d=icons('../theme-preview/Flavours-OSX26')
web=P('web.html').read_text('utf8').replace('/*ART*/',art).replace('/*MENU*/',json.dumps([d['mac'],uri(P('../../outputs/Windows-Dark.png').read_bytes()),d['Tool']]))
P('../../outputs/Factory-Mode-Preview.html').write_text(web,encoding='utf8')
test="""function ck(ok){if(!ok)throw Error('navigation')}
const key=k=>document.body.dispatchEvent(new KeyboardEvent("keydown",{key:k,bubbles:true}));
try{
buttons[1].click();ck(!on&&saved&&pick===0);
buttons[0].click();ck(!sub&&pick===2);buttons[2].click();ck(sub&&!on&&pick===0);
key("ArrowRight");key("ArrowRight");key("Enter");ck(on&&saved&&pick===0);
key("Enter");ck(!sub&&pick===2);key("Enter");ck(sub&&on&&pick===0);
document.body.className='shot';paint()
}catch(e){document.body.innerText='Failed: '+String(e)}"""
P('shot.html').write_text(web.replace('/*TEST*/',test),'utf8')
if not P('sprites.json').exists():sys.exit()
rows=json.loads(P('sprites.json').read_text())
with P('sprites.h').open('w') as f:
 for name,(w,h,b) in rows.items():
  v=base64.b64decode(b);assert sum(v[::4])==w*h
  f.write('static const U8 data_'+name+'[]={\n')
  for i in range(0,len(v),64):f.write(','.join(map(str,v[i:i+64]))+',\n')
  f.write('};\nstatic const Sprite '+name+'={'+str(w)+','+str(h)+',data_'+name+'};\n')
 for ident,n in [('item',3),('line',9),('msg',8)]:
  f.write('static const Sprite *const '+ident+'s[]={'+','.join('&'+ident+str(i) for i in range(n))+'};\n')
