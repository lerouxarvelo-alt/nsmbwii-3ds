// World 1 maps all states to the existing two ETC1A4 sheets. Game glyphs,
// faces and Star Coins are read from the player's own native layouts.
'use strict'
const {fs,make,rect,circle,path,group,txt,grad}=require('../../select/paint.cjs')
const {word,image,mark,defs}=require('../../select/game_faces.cjs')
const {scene,oval,paint,hills}=require('./postcard.cjs')
const parts=JSON.parse(fs.readFileSync('BoardParts.json','utf8'))
// Both landmarks fit the 20x18 cells already used by the course legend.
// Draw at the destination resolution. Narrow dark jambs keep their amber
// doors visible inside a locked socket as well as a blue cleared one.
function landmark(castle,x,y) {
 const rim='#341a2c',stone='#fdf2c5',shade='#937976'
 const gate=path('M7.4 16V12a2.6 2.6 0 0 1 5.2 0V16Z','#f77a19',rim,1.25)+
   path('M8.4 12Q8.4 10 10 10h1','none','#ffd95b',.85)+
   path('M10 11V16M7.7 13H12.3','none','#6c2817',.8)
 let g
 if(castle){
   const spire=rect(-1.9,0,3.8,7,1,'#f6efff',rim,1)+rect(-.6,2,1.2,2,.5,'#584067')+
     path('M-2.8 .7L0 -4.4L2.8 .7Z','#9654fd',rim,.9)+path('M-1.45 0L-.2 -2.9','none','#ff92ff',.8)
   g=rect(6,5,8,9,1,'#eadcf8',rim,1.2)+
     path('M4.5 6Q8 3 10 1Q12 3 15.5 6Z','#9960ff',rim,1.15)+
     path('M7.4 5L10 2.7','none','#ffbcff',1.1)+
     rect(4,7.5,12,8.5,1,'#bbb5ca',rim,1.3)+rect(4,8,12,2,.4,'#fffce4')+
     group(4,9,spire)+group(16,9,spire)
 }else{
   g=path('M4 5H16L17 15Q11 18 3 15Z',stone,rim,1.2)+
     path('M11 7H15L16 15H11Z',shade)+
     path('M3.9 11H16M3.9 13.5H16M5.7 13V11.3M14 13.5V15','none','#bf8c5f',.85)+
     path('M3 2H6V4H8V2H12V4H14V2H17V7Q10 9 3 7Z',stone,rim,1.1)+
     path('M3.7 6Q10 7 16.4 6V7Q10 8 3.7 7Z','#ba8061')+
     path('M5 8V10M15 8V10','none',rim,1.5)
 }
 return group(x-2,y-1,g+gate)
}
const icon=(name,x,y,w,h=w)=>name==='tower'||name==='castle'?
  landmark(name==='castle',x,y):image(parts[name],x,y,w,h)
const hunt=process.env.TWIN_COIN_HUNT==='1',stock=process.env.TWIN_STOCK!=='0'
const peach=process.env.TWIN_HINT_THEATER==='1'
function clip(x,y,w,h,contents) {
 return '<svg x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" overflow="hidden">'+contents+'</svg>'
}
const colors='<defs>'+
 grad('coinRim','#fffdd2','#ffdd34','#ee9100')+
 grad('trailRim','#feffc3','#ffda2d','#f39704','#ffc943')+
 grad('label','#fffef8','#fffad6','#ffefb5')+
 grad('ocean','#087da1','#13c6df','#008ecb','#005997')+
 grad('button','#74e7ff','#00afee','#0062bc')+
 grad('go','#fff34a','#ffbb02','#ff8700')+
 grad('shadow','#10395c','#025984','#002d57')+
 grad('sleep','#020d25','#1d3547','#314655')+
 grad('unplayed','#ff3d2b','#df0011','#a40400')+
 grad('clear','#27bcff','#0061f5','#1235ac')+
 grad('secret','#d3ff2b','#3ac224','#048c49')+
 grad('home','#fffeeb','#fff6b2','#ffb801')+
 '<clipPath id="medal"><circle cx="24" cy="24" r="20"/></clipPath></defs>'

function frame(x,y,w,h,r,fill){
 return group(x,y,
  rect(.5,1.5,w-1,h-2,r,'#aa5901','#663615',1)+
  rect(.5,.5,w-1,h-3,r,paint('trailRim'),'#fff6b4',1)+
  rect(3,3,w-6,h-8,r-2,fill,'#bc6b02',1)+
  rect(3.8,3.8,w-7.6,h-9.6,r-2.5,'none','#fffde6',1.1))
}
function glossButton(w,h,primary){
 const r=(h-4)/2
 return rect(1.5,3,w-3,h-4,r,primary?'#b14e01':'#023b74',primary?'#953709':'#032d5a',1.4)+
  rect(1.5,1,w-3,h-4,r,paint(primary?'go':'button'),primary?'#a64b00':'#b6faff',1.2)+
  rect(3,2.7,w-6,h-7,r-1.2,'none',primary?'#fffca0':'#64e6ff',1.2)+
  path('M5 '+(r+1)+'Q7 3 '+r+' 3H'+(w-r)+'Q'+(w-7)+' 3 '+(w-5)+' '+(r+1)+
    'Q'+(w/2)+' '+(r-6)+' 5 '+(r+1),'#ffffff58')
}
function action(x,w,label,button){
 const tw=label==='Coin Hunt'?78:label==='Items'?51:44
 const left=(w-tw-26)/2
 return group(x,204,glossButton(w,34,false)+mark(button,left+12,16,24)+word(label,left+26+tw/2,16,14,tw))
}
function medal(){
 const glass=rect(0,0,48,48,0,paint('horizon'))+
  oval(11,12,8,1.65,'white')+hills(19,9,20,'hBlue',true)+hills(7,16,20,'hLime',false)+
  path('M0 34 Q16 22 48 28V48H0Z',paint('meadow'))
 return circle(24,25,24,'#91430c')+circle(24,23,23.5,paint('coinRim'),'#c36e0f',1)+
   '<g clip-path="url(#medal)">'+glass+'</g>'+
   circle(24,24,20,'none','#fff9c3',1.5)+path('M5 19Q19 -5 41 15Q21 11 5 19','#ffffff88')+
   mark(55,18,31,24)+mark(17,32,31,22)
}
function socket(i) {
 const face=['sleep','unplayed','clear','secret','home'][i]
 const edge=i?'#ffed62':'#d8b660'
 return oval(16,20,14,10,'#17311873')+
   circle(16,17.7,12.6,i?'#a34304':'#735425','#522f12',1)+
   circle(16,16,12.6,paint('coinRim'),i?'#fff5ae':'#f6dd89',1)+
   circle(16,16,10.7,paint(face),i?'#b85804':'#745724',.9)+
   path('M7.4 14Q15 1.3 24.6 14Q15.6 11.1 7.4 14',i?'#ffffff78':'#ffffff22')+
   path('M7 22Q16 30 25 22','none',edge,.9)
}
function selector(luigi) {
 return circle(22,22,14.5,'none','#88260c',4.4)+circle(22,22,14.5,'none','white',3.8)+
   circle(22,22,14.5,'none',luigi?'#049b43':'#ff1006',2.1)+
   circle(9,8,8.3,'#fff')+icon(luigi?'luigi':'mario',1,0,16)
}
function plate(x,w){
 return group(x,104,rect(.5,1.5,w-1,24,12,'#085361')+
   rect(.5,.5,w-1,24,12,paint('shadow'),'#ffed94',1.5)+
   rect(2,2,w-4,21,10,'none','#00364c',.9))
}
function landscape(){
 let g=rect(0,0,320,240,0,paint('ocean'))
 for(let i=0;i<18;i++)g+=oval((i*61)%322,143+(31*i)%96,4+(i%4)*3,.9,'#a7fffc57')
 g+=frame(0,0,320,142,14,'#fff')+scene(peach)
 g+=plate(215,88)+icon('coin',217,105,23)+txt(270,122,'/',15,'#fff')
 g+=plate(7,124) // Live caption uses WiyCurrent. See RouteBoard.hpp.
 g+=frame(5,142,310,59,17,paint('label'))+group(13,145,medal())
 g+=hunt?action(4,88,'Back',2)+action(96,118,'Coin Hunt',4)+(stock?action(218,98,'Items',3):''):
         action(4,150,'Back',2)+(stock?action(166,150,'Items',3):'')
 return g
}

// Live path swatches. Both orientations have their own texels, avoiding
// hairline borders when the game stretches a segment during the reveal.
function paths(){
 let off=rect(0,2,32,4,1,'#704522a0')
 for(const x of [1,9,17,25])off+=rect(x,2,5.6,4,1.6,'#fff9cf','#765a24',1.1)
 let g=group(328,156,off)+group(328,156,off,'rotate(90)')
 for(let i=0;i<2;i++){
   const road=rect(0,1,8,6,0,i?'#053f30':'#773817')+
     rect(0,2,8,4,0,i?'#24de84':'#ffad23')+rect(0,2,8,1,0,i?'#d5ff91':'#fff186')
   g+=group(328,164+8*i,road)+group(344,164+8*i,road,'rotate(90)')
 }
 // The challenge panel borrows the idle route panes as a nine-slice.
 return g+frame(344,164,16,24,7,paint('label'))
}

function board(notices){
 let g=defs+colors+landscape()
 for(let i=0;i<5;i++)g+=group(320+32*i,0,socket(i))
 g+=group(480,0,circle(16,17,14,'#925c03')+circle(16,15.5,14,paint('foil'),'#a2670c',.9)+
    circle(16,15.5,11,'#21a035','#fff5b0',1.2)+
    path('M8.5 15L13.5 20L23 10','none','#11661c',4.8)+
    path('M8.5 14.5L13.5 19.5L23 9.5','none','#fff',3.4))
 g+=group(320,32,selector(false))+group(364,32,selector(true))
 g+=group(410,34,glossButton(102,38,true)+mark(1,22,17,26)+word('Play',63,17.7,18,55))
 // Pack the three short labels together to make a full-height SELECT
 // key. Keep the other prompts below the notice strip in the last 12 rows.
 for(const [i,t] of ['Start','Warp','Hints','Match 1','Match 2','Star House','Castle','Tower'].entries()){
    const w=i<3?64:i===7?72:96
    const x=i<3?64*i:(i-3)%2*96
    const y=i<3?76:96+20*Math.floor((i-3)/2)
    g+=clip(320+x,y,w,20,word(t,w/2,10,15,w-4))
 }
 g+=clip(392,136,120,20,
    txt(28,7.5,'HOLD',9,'#ffef99')+
    rect(6,8.5,44,11,3,'#f1fcff','#9ddcf7',1)+
    txt(28,17.6,'SELECT',9.7,'#032e55','#042844',.18)+
    txt(84,14.8,'View map',13,'white'))
 g+=clip(300,244,100,12,txt(50,10,'Tap to travel',13,'white'))
 g+=clip(400,244,112,12,txt(56,10,'Release to return',12.5,'white'))
 make('TwinBoard',512,256,g+paths()+notices)
}

function coins(){
 let n=''
 for(let i=0;i<8;i++)n+=group(32*i,48,rect(.5,0,31,12,6,'#4a4813bd')+
   [0,1,2].map(k=>i&(1<<k)?icon('coin',k*10.5+.3,1,10):
     circle(k*10.5+5.5,6,3.8,'#746038','#ffedad',1.2)).join(''))
 return n
}
function rings(){
 const socket=circle(212,12,10,'#fffcea','#b67422',1.2)+
   circle(212,12,8.6,'#ddad51','#fff8c5',.8)+circle(212,12,7.4,'#f4d788','#b87920',.7)
 return icon('coin',226,24,24)+socket+word('1-Up House',154,89,14,96)+word('Match',47,106,15,84)
}
module.exports={board,coins,icon,rings}
