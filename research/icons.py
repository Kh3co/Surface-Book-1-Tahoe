from pathlib import Path as P
import zipfile,struct,base64,json
def uri(b):return 'data:image/png;base64,'+base64.b64encode(b).decode()
def icons(n):
 z=zipfile.ZipFile(n+'.zip');res={}
 for x in z.namelist():
  k=P(x).stem.replace('ShutDown','Shutdown')
  if k not in 'Apple26 Apple Windows HardDrive Tool Selected Selector Restart Shutdown Background'.split() or not x.endswith('.icns') or '__MACOSX' in x:continue
  b=z.read(x);s=8;l=[]
  while s+8<=len(b):
   tag,length=struct.unpack('>4sI',b[s:s+8]);v=b[s+8:s+length]
   assert length>=8
   if v[:4]==b'\x89PNG':l.append(v)
   s+=length
  if l:res[k]=uri(l[0] if k=='Background' else l[-1])
 res['mac']=res.get('Apple26',res.get('Apple',res['HardDrive']))
 return res
if __name__=='__main__':
 text='<style>body{background:#888;font:15px Arial;margin:0;display:grid;grid-template-columns:repeat(2,1fr);gap:2px}div{background:#000 center/cover;color:white;text-align:center;padding:6px}img{width:118px;height:118px;vertical-align:middle;object-fit:contain}</style>'
 for p in sorted(P().glob('*.zip')):
  d=icons(p.stem); text+='<div style="background-image:url('+d.get('Background','')+')">'+p.stem+'<br>'+''.join('<img src="'+d[i]+'">' for i in ['mac','Windows','Tool','Selected'])+'</div>'
 P('detail.html').write_text(text)
