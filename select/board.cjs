const {make,fs,rect,circle,path,group,txt,grad,title,star}=require('./paint.cjs')
const defs='<defs>'+grad('sky','#ebfcff','#b4e9fb','#82c7ec')+grad('black','#65656c','#1b1b24')+grad('gold','#fff989','#ffb816')+grad('steel','#d7e6ef','#94b1c8')+grad('paper','#ffffff','#f3faff','#dbe6f2')+grad('blue','#27b1ff','#0065d6')+grad('selected','#fffa9c','#ffae19')+grad('red','#ff895e','#df160d')+grad('disabled','#9fb0bc','#718799')+grad('green','#91fa6b','#0b983a')+'<pattern id="tiles" width="20" height="20" patternUnits="userSpaceOnUse" patternTransform="rotate(35)">'+rect(0,0,10,10,0,'#fff')+rect(10,10,10,10,0,'#fff')+'</pattern></defs>'
require('./board_skin.cjs')
const toptext=(x,y,t,s)=>title(x,y,t,s,'#fff','#20212e',2.2)
const icon=(x,y,r=5)=>group(x,y,circle(0,0,r,'#ffcf2b','#7a4200',.9)+circle(-.3,-.6,r-1,'#ffc430','#fff399',.9)+group(-.1,-.5,path('M0 -10 3 -3 10 -3 5 1 6 9 0 5 -6 9 -5 1 -10 -3 -3 -3Z','#fff686','#b8760e',1.3),'scale('+(r*.069)+')'))
let sheet=defs
for(let i=0;i<10;i++){
  sheet+=group(i*20,0,toptext(10,18,''+i,18))
  sheet+=group(i*20,24,txt(10,16,''+i,15,'#102e49','#102e49',.3))
}
sheet+=group(200,0,toptext(10,18,'-',18))+group(220,0,toptext(10,18,'W',17))
for(let i=0;i<8;i++)sheet+=group(32*i,48,[0,1,2].map(k=>i&(1<<k)?icon(k*10+6,5.5,4.8):circle(k*10+6,5.5,4.25,'#9aacc1','#d6e4ef',1)).join(''))
const special=['Tower','Castle','Ghost','Ship','House','Warp','Switch','Start','Clash','Battle','Upper','Off']
const legends=(bright)=>special.map((name,i)=>group(50*(i%5),62+18*Math.floor(i/5),bright?toptext(25,13,name,12):txt(25,13,name,12,'#14324f','#14324f',.18))).join('')
for(let i=0;i<6;i++){
  let c=['#526379','url(#red)','url(#blue)','url(#gold)','url(#green)','#9f58e2'][i]
  sheet+=group(12+24*i,130,rect(-9,-3,19,11,5,'#382514')+circle(0,1,8.4,c,i===0?'#8a98a9':'#fff3bc',1.9)+path('M-5 -1Q-2 -6 3 -4','none','#ffffff',1.4))
}
sheet+=group(144,118,icon(12,12,10.4))+group(168,118,star,'translate(12 12)')
sheet+=group(192,118,circle(12,12,10.5,'#253651','#fffaeb',1.5)+txt(12,17,'A',15,'#fff'))
sheet+=group(216,118,path('M2 4 H22 L12 19 Z','#f93d1d','white',2.5)+path('M6 6 L18 6 L12 11 Z','#ffab2b'))
sheet+=group(0,146,'<ellipse cx="14" cy="5" rx="13" ry="4" fill="#291c11" opacity=".42"/>')
sheet+=group(30,146,path('M5 20V2H20L15 7L20 12H5','#fc2f24','#48290a',1.2)+circle(5,2.5,1.8,'#ffde46')+group(11,7,star,'scale(.32)'))
sheet+=group(56,146,circle(8,8,7,'#e12c18','#f8f7eb',1)+txt(8,12,'!',12,'#fff'))
sheet+=group(74,146,circle(8,8,7,'#358fe9','#f8f7eb',1)+txt(8,12,'?',12,'#fff'))
sheet+=group(96,144,rect(0,1,94,28,14,'#0e1d3cdd','#fff',1.5)+txt(56,20,'Enter',15,'white'))
sheet+=group(192,146,circle(8,8,7,'#4e5a6b','#fff',1.4))
sheet+=group(0,177,rect(1,1,125,29,9,'#122037d9','#fff',1.6))
sheet+=group(130,177,rect(1,1,97,29,9,'#122037d9','#fff',1.6))
sheet+=group(0,211,rect(1,2,248,30,15,'#14273af0','#fff',2))
sheet+=group(208,144,path("M9 0L11.4 6.5 18 9 11.4 11.5 9 18 6.5 11.5 0 9 6.5 6.5Z","#fffed1","#ff9d16",1))
sheet+=group(232,144,circle(9,9,7,'url(#gold)','#ffffe1',2)+circle(7,6,2.5,'white'))
make('TwinGlyph',256,256,sheet+legends(true))
require('../scenery/growth/compact.cjs')(require('./paint.cjs'))
