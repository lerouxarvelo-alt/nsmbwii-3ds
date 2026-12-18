// Lower-screen atlas. No layout allocations or thumbnail reads at runtime.
// WiySlot, WiyLabel and WiyCoins share the tile grid with the existing hit tests.
'use strict'
const {make,fs,rect,circle,path,group,txt,grad,title}=require('./paint.cjs')
const {image,mark,word,defs,rail,key,bracket}=require('./game_faces.cjs')
const grass=process.env.TWIN_GRASSLAND==='1'?require('../modules/grassland/board.cjs'):null
const hunt=process.env.TWIN_COIN_HUNT==='1'
const stock=process.env.TWIN_STOCK!=='0'
const goals=process.env.TWIN_MILESTONES==='1'
const friends=require('../scenery/friends/friends.cjs')({fs,make})
function coin(x,y,size){
 const mid=path('M0 -10L3 -4L10 -3L5.5 1.8L6.4 9L0 5.5L-6.4 9L-5.5 1.8L-10 -3L-3 -4Z','#fff582','#ac6500',1.5)
 return group(x,y,circle(0,.3,13,'#bb6307','#71430a',1)+circle(-.5,-.7,12,'url(#foil)','#fff88c',1.7)+
  circle(-.5,-.7,10.2,'#e9950e','#cb7b0d',1)+mid,'scale('+(size/27)+')')
}
function bezel(x,y,w,h){
 return group(x,y,rect(.5,1.5,w-1,h-1,8,'#a9a7ad','#fff',1)+rect(.5,.5,w-1,h-1,8,'url(#inlay)','#a9abb1',1)+
  rect(2,2,w-4,h-4,6,'url(#linen)','#fff',1))
}
let g=defs+'<defs>'+grad('locked','#ededef','#c5c5ca')+grad('stop','#ffd534','#f98900')+
 grad('dark','#323943','#10141f')+grad('chosen','#fffdad','#ffea73','#ffca32')+
 grad('wood','#755537','#5f411b')+'</defs>'
g+=rect(0,0,320,240,0,'#efedef')+'<g opacity=".78">'+rect(0,0,320,240,0,'url(#hatch)')+'</g>'
g+=rail(33)+word('WORLD',44,16,17,58,'gold')+rect(99,3.5,97,25,12.5,'#080b15bb','#676671',1)+
   txt(156.8,21.4,'/',14,'#f7f7f7')+txt(252,22,'Wii File',15,'#111219')+txt(252,21,'Wii File',15,'#fff')
g+=bezel(5,77,310,126)
if(hunt){
 g+=key(0,73,35,'Back',2,12)+key(73,29,35,'','L')+key(102,65,35,'World','R',12)+key(167,78,35,'Coins',4,12)
 if(stock)g+=key(245,75,35,'Items',3,12)
 else g+=rect(245,205,75,35,0,'url(#edge)')
}else{
 g+=key(0,91,35,'Back',2)+key(91,37,35,'','L')+key(128,88,35,'World','R')
 if(stock)g+=key(216,104,35,'Items',3)
 else g+=rect(216,205,104,35,0,'url(#edge)')
}
function chip(i){
 const current=i===3, locked=i===0
 const dot=['#a7a7ab','#eb2a20','#268cf4','#f58000','#3cbb35','#b576eb'][i]
 const face=locked?'url(#locked)':current?'url(#chosen)':'url(#file)'
 let skin=rect(2,3,55,34,6,locked?'#acaaaf':'#8d8789','#78767b',.7)+
  rect(2,1,55,34,5,face,locked?'#cbc9cc':current?'#fd9300':'#ccc9c9',1.1)+
  rect(3.4,2.4,52.2,30.5,4,'none','#ffffffde',1)
 if(locked){
   skin+=path('M6.8 13V10a2.5 2.5 0 0 1 5 0v3','none','#8c8b90',1.8)+rect(5,11.8,8.5,6.5,1.6,'#979699')+circle(9.2,15,1.1,'#e7e7ea')
 }else if(!current){
   skin+=circle(10,10.5,4.6,'#815019','#fff',1)+circle(10,10.3,4,'url(#foil)')+circle(10,10,3.3,dot,'#433720',.5)+circle(9,8.7,1.25,'#ffffffba')
 }
 if(current)skin+=bracket(2.7,2.7,53.6,32.2,7,3)
 return skin
}
for(let i=0;i<6;i++)g+=group(322+62*(i%3),42*Math.floor(i/3),chip(i))
// Reuse the actual background of each world rather than a flat color swatch.
// Match the center to stage 1 so moving a node doesn't disconnect its image.
const scenes=(process.env.NSMB_DUAL_OUT||__dirname+'/..')+'/scenery/out/'
for(let i=0;i<9;i++){
 const w=i+1,file=scenes+'W'+w
 const info=JSON.parse(fs.readFileSync(file+'.json','utf8'))
 const [x,y]=info.points['W'+w+'01']
 const bmp=fs.readFileSync(file+'.png').toString('base64')
 const crop='<svg x="2" y="1" width="29" height="29" overflow="hidden" viewBox="'+[Math.round(x)-89,Math.round(y)-110,178,178].join(' ')+'">'+
    image(bmp,0,0,info.width,info.height)+'</svg>'
 const badge=circle(16.5,16.5,14.8,'#b8c0c7','#908b90',1)+circle(16.5,15,14,'#9ad9ff')+
    '<defs><clipPath id="orb'+i+'"><circle cx="16.5" cy="15" r="13.4"/></clipPath></defs>'+
    '<g clip-path="url(#orb'+i+')">'+crop+'</g>'+circle(16.5,15,13.8,'none','#fff',1.3)+
    '<path d="M5 11Q16.5 -4 28 11Q18.5 6.5 5 11" fill="#fff" opacity=".5"/>'+mark(16+w,17,16,21)
 g+=group(322+36*(i%5),86+34*Math.floor(i/5),badge)
}
// A neutral badge is paired with the corresponding native digit when locked.
g+=group(322+4*36,120,circle(16.5,15.5,14.3,'url(#locked)','#b3b2b8',1.3)+circle(16.5,15,12.6,'none','#fff',1)+
 path('M21 23V20A3.7 3.7 0 0 1 28.4 20V23','none','#5d5f68',2.4)+
 rect(18.6,22.2,12.4,8.5,2,'#717380','#fff',1.2)+circle(24.8,26.2,1.6,'#fff'))
g+=group(322,156,circle(18,16,14.25,'none','#a75907',3.3)+circle(18,15.4,14.4,'none','#ffcb00',2.7)+
 path('M8.5 5.5Q18 -1.5 27 5.5','none','#fffca8',1.6))
function notice(w,h){
 return rect(1,1,w-2,h-2,7,'url(#charcoal)','#fff',2)+rect(3.5,3.5,w-7,h-7,5,'none','#777985',1)
}
let notices=group(360,156,notice(140,29)+txt(70,20,'New route!',15,'white'))
notices+=group(322,190,notice(186,53)+word('Locked',93,17,15,113,'gold')+(goals?'':txt(93,40,'Find a new path.',12,'white')))
if(goals)notices+=txt(103,252,'Open a path first.',11,'white')+txt(226,252,'All Star Coins in World',12,'white')
if(grass)grass.board(notices+friends.tags)
else make('TwinBoard',512,256,g+notices+friends.tags)

// Temporal overlays reuse upper row numerals, lower row legends, and
// the original bottom 28 px reserved for the Coin Hunt overlay.
let n=defs+friends.help+(grass?grass.rings():coin(238,36,22))
for(let i=0;i<10;i++){
 n+=mark(16+i,10+i*20,11.5,21)
 n+=mark(16+i,10+i*20,34.5,20)
}
if(grass)n+=grass.coins()
else for(let i=0;i<8;i++)n+=group(32*i,48,[0,1,2].map(k=>i&(1<<k)?
  coin(k*10.5+5.5,5.6,10):circle(k*10.5+5.5,5.5,4.4,'#b5b2b3','#f4f4f8',.8)+
   circle(k*10.5+5.5,5.4,3.7,'#d6d4d4','#8f8c90',.8)).join(''))
// Two 12-cell rows of 20x18. Only the top strip in each tile needs
// the pictogram. Lower captions use the same pane as collected coins.
for(let [k,icon] of [43,40,41,39,38,42,0,44,8,9,40,0].entries()){
 if(grass&&k<2)n+=grass.icon(k?'castle':'tower',2+20*k,63,16)
 else if(icon)n+=mark(icon,10+20*k,71,20)
}
n+=group(120,62,rect(2,5,16,10,4,'#f92512','#712117',1.5)+rect(1,13,18,3,1,'#fa4131','#712117')+txt(10,13,'!',11,'#fff'))
n+=group(200,62,path('M0 8L5 1L10 8H7V14H3V8Z','#ffe80e','#352309',1.2))
const peach=scenes+'Peach.png'
n+=fs.existsSync(peach)?image(fs.readFileSync(peach).toString('base64'),221,62,18,18):mark(26,230,71,20)
if(!grass)n+=group(200,0,txt(25,12,'Hints',11,'#181a21','#181a21',.14))
// The right 156 pixels in the lower two rows belong to Coin Hunt.
if(grass)n+=word('WORLD 1-',48,89,15,92)
else for(let [k,label] of ['Match','Match 1','Match 2','1-Up','Star','Star 1','Star 2','Warp','Switch'].entries()){
 if(k>=7)k+=3
 n+=group((k%5)*50,81+16*Math.floor(k/5),txt(25,11.4,label,10.7,'#181a21','#181a21',.14))
}
if(hunt){
 // Keep the lettering and the two button glyphs inside their UV cells.
 const crop=(x,y,w,h,draw)=>'<svg x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" overflow="hidden">'+draw+'</svg>'
 n+=crop(100,99,84,15,word('Coin Hunt',41,7.2,13,78,'gold'))
 n+=crop(184,99,56,15,txt(28,12,'Best',13,'#172330'))
 n+=crop(240,99,16,15,txt(8,12,'/',14,'#202230'))
 if(grass)n+=crop(100,114,150,14,txt(75,11.4,'Go for a coin record!',12,'#454247'))
 else n+=crop(100,114,150,14,mark(1,20,7,13)+txt(47,11.3,'Play',12.2,'#262a31')+mark(2,90,7,13)+txt(117,11.3,'Back',12.2,'#262a31'))
}
make('TwinNumbers',256,128,n)
