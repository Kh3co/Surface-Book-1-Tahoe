from icons import *
plain=icons("Minimal")
blue=icons("Flavours-OSX26")
hybrid=plain.copy()
for key in ('mac','Windows','Tool'):hybrid[key]=blue[key]
assert {k for k in plain if plain[k]!=hybrid[k]}=={'mac','Windows','Tool'}
assert all(hybrid[k]==plain[k] for k in ('Selected','Selector','Restart','Shutdown'))
before=hybrid.copy()
hybrid['Windows']=uri(P('../../outputs/Windows-Dark.png').read_bytes())
assert [k for k in before if before[k]!=hybrid[k]]==['Windows']
rows=[dict(name=label,icons={k:d[k] for k in ('mac','Windows','Tool','Selected','Selector','Restart','Shutdown')}) for label,d in [('Blue',before),('Dark',hybrid)]]
base=P("theme.html").read_text("utf-8")
style=base.split('<style>')[1].split('</style>')[0]
demo=base[base.index('function demo'):base.index("el('grid').innerHTML")]
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Windows 图标 · 深黑底</title><style>"""+style+"""
body{background:#15171b;color:#f3f5f8}main{width:100%;margin:auto;max-width:1440px;padding:32px}
#pair{display:grid;grid-template-columns:1fr 1fr;gap:16px}
.panel{border-radius:14px;overflow:hidden;background:#24272d}
.caption{padding:14px 16px;display:flex;justify-content:center;font:500 16px/1.4 "Segoe UI","Microsoft YaHei",sans-serif;color:#eee}
.caption b{color:#97c9ff;font-weight:500}
.demo{aspect-ratio:1.73}.items{transform:translateY(-57%)}.os{font-size:2.46cqw}
.os img.frame{pointer-events:none}.os img.arrow{top:23.5cqw}.os:focus-visible{outline:1px solid #fff}
nav{display:flex;align-items:center;justify-content:center;gap:15px;flex-wrap:wrap;margin-top:20px;color:#adb6c2}
nav button{background:#30343b;color:white;border-radius:25px;padding:7px 16px}
.full .demo{aspect-ratio:1.5}.full #pair{grid-template-columns:1fr;max-width:min(110vh,100%);margin:auto}
.full .panel:first-child{display:none}
.full .items{gap:3cqw}.full .os{width:10.8cqw;font-size:1.28cqw}.full .os img{width:8.53cqw}.full .os img.frame{width:9.6cqw;left:.6cqw;top:-.535cqw}.full .os span{margin-top:.9cqw}.full .os img.arrow{width:2.6cqw;top:12cqw;left:4.1cqw}.full .power img{width:2.7cqw}.full .power{gap:2.4cqw}
.shot main{padding:0}.shot #pair{gap:12px}.shot nav{display:none}.shot .caption{font-size:17px;padding:12px}
@media(max-width:760px){#pair{grid-template-columns:1fr}main{padding:10px}nav{font-size:13px}}
</style><body><main><div id="pair"></div>
<nav><span>点图标或按 ← → 切换选中项</span><button id="size">查看新版 3∶2 全屏布局</button></nav>
</main><script>const themes="""+json.dumps(rows)+""",labels=['macOS','Windows','Factory Mode'];let sel=0;
"""+demo+"""
const pair=document.getElementById('pair');
function draw(){pair.innerHTML=themes.map((t,i)=>'<div class="panel">'+demo(t,true)+'<div class="caption">'+(i?'<b>新版　深黑底</b>':'原版　亮蓝底')+'</div></div>').join('')}
pair.onclick=e=>{let b=e.target.closest('[data-i]');if(b){sel=+b.dataset.i;draw()}};
onkeydown=e=>{if(['ArrowLeft','ArrowRight'].includes(e.key)){e.preventDefault();sel=(sel+(e.key==='ArrowLeft'?2:1))%3;draw()}};
document.getElementById('size').onclick=e=>{e.target.textContent=document.body.classList.toggle("full")?'返回对比':'查看新版 3∶2 全屏布局'};
draw();
</script></body></html>"""
P('../../outputs/OC-Windows-Dark.html').write_text(html,'utf-8')
P('darkshot.html').write_text(html.replace('<body>','<body class="shot">'),'utf-8')
