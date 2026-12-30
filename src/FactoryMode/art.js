const assets={};
function sprite(id,w,h,paint){
 const c=document.createElement('canvas'); c.width=w*2;c.height=h*2;
 const g=c.getContext('2d');g.scale(2,2);g.fillStyle='#000';g.fillRect(0,0,w,h);
 const box=(x,y,w,h,r,col)=>{g.beginPath();g.roundRect(x,y,w,h,r);g.fillStyle=col;g.fill()};
 const grad=(y,b,...cols)=>{const l=g.createLinearGradient(0,y,0,b);cols.forEach((cl,i)=>l.addColorStop(i/(cols.length-1),cl));return l};
 const txt=(str,x,y,size,wt,col)=>{g.textAlign='center';g.textBaseline='middle';g.fillStyle=col;g.font=wt+' '+size+'px "Segoe UI", Arial, sans-serif';g.fillText(str,x,y)};
 paint(g,box,grad,txt); assets[id]=c;
}
const light='#f7f7fa',muted='#a5a5ae',green='#40d978';
sprite("title",300,50,(g,b,l,t)=>t('Factory Mode',150,23,29,600,light));
for(const [i,name] of ['Back','Off','On'].entries()){
 sprite('item'+i,160,162,(g,box,grad,t)=>{
  g.save();g.translate(24,5);
  box(0,0,112,112,26,grad(0,112,'#616164','#29292c','#333337'));
  box(1.2,1.3,109.6,109.5,25,grad(1,111,'#323233','#202022','#111113','#111112'));
  if(!i){
   g.lineWidth=9;g.lineCap='round';g.lineJoin='round';
   g.strokeStyle=grad(31,81,'#fff','#e7e7ea','#b9bac0');g.shadowColor='#000b';g.shadowOffsetY=4;g.shadowBlur=7;
   g.beginPath();g.moveTo(53,32);g.lineTo(29,56);g.lineTo(53,80);g.moveTo(31,56);g.lineTo(82,56);g.stroke()
  }else{
   const on=i===2;
   box(19,33,74,46,23,'#080809');
   box(19.6,33.6,72.8,44.8,22.4,on?grad(34,78,'#69ef92','#26c55a'):grad(34,78,'#85858c','#505056'));
   box(20.2,34.7,71.6,43,21.5,on?grad(34,78,'#31db68','#32cb62'):grad(34,78,'#525258','#68686e'));
   g.shadowColor='#0007';g.shadowBlur=6;g.shadowOffsetY=3;
   box(on?51:23,37,38,38,19,grad(37,75,'#fff','#f1f1f4'));
  }
  g.restore();t(name,80,142,18,500,light)
 })
}
sprite('arrow',40,40,(g,b,l,t)=>{
 g.beginPath();g.arc(20,20,13,0,7);g.strokeStyle='#fff';g.lineWidth=1.15;g.stroke();
 g.fillStyle='white';g.beginPath();g.moveTo(20,11);g.lineTo(27,26);g.lineTo(13,26);g.closePath();g.fill()
});
for(let i=0;i<9;i++)sprite('line'+i,530,34,(g,b,l,t)=>{
 const m=i%3,s=Math.floor(i/3);
 const state=['On','Off','Unknown'];
 const labels=['Current',state[m],'Restore on boot',state[s]];
 const parts=labels.map((v,j)=>{g.font=(j%2?'600':'400')+' 15px "Segoe UI",Arial';return g.measureText(v).width});
 let x=265-(parts.reduce((a,b)=>a+b,0)+2*9+2*13+35)/2;
 for(let j=0;j<4;j++){
  if(j===2){b(x+17,10,1,16,.5,'#49494e');x+=35}
  if(j%2){x+=9;const a=j===1?m:s;b(x,14,8,8,4,[green,'#93939b','#ffbf5f'][a]);x+=13}
  t(labels[j],x+parts[j]/2,17,15,j%2?600:400,j%2?light:muted);x+=parts[j]
 }
});
const messages=['','Saved and verified','Could not save. Check Restore on boot.','Could not verify mode. Press R to retry.','Mode changed. Check status and select again.','Change failed. Check current mode.','EC unavailable. R to retry or 0 to disable restore.','EC unavailable. Press R to retry.'];
messages.forEach((m,i)=>sprite('msg'+i,560,36,(g,b,l,t)=>t(m,280,18,15,500,i===1?green:'#ffbc50')));
sprite('pointer',22,28,(g,b,l,t)=>{g.beginPath();g.moveTo(1,1);g.lineTo(1,22);g.lineTo(6,17);g.lineTo(10,26);g.lineTo(14,24);g.lineTo(10,15);g.lineTo(18,15);g.closePath();g.lineWidth=1.3;g.strokeStyle='#000';g.stroke();g.fillStyle='white';g.fill()});
function makeArt(){
 const packed={};
 for(const [name,c] of Object.entries(assets)){
  const m=c.getContext('2d').getImageData(0,0,c.width,c.height).data;
  const bytes=[];let last=-1,count=0;
  function push(){if(count)bytes.push(count,last&255,last>>8&255,last>>16&255)}
  for(let i=0;i<m.length;i+=4){
   const v=m[i]*65536+m[i+1]*256+m[i+2];if(last!==v||count===255){push();last=v;count=0}count++;
  }push();let s='';for(let i=0;i<bytes.length;i+=4096)s+=String.fromCharCode(...bytes.slice(i,i+4096));
  packed[name]=[c.width,c.height,btoa(s)]
 }
 document.body.textContent=JSON.stringify(packed);
}