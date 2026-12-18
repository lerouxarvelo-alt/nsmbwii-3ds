// Miniature World 1. All positions below are in lower-screen pixels. The
// scenery bakes once, behind the real links and live course markers.
'use strict'
const {rect,circle,path,group,grad}=require('../../select/paint.cjs')

const oval=(x,y,rx,ry,color)=>'<ellipse cx="'+x+'" cy="'+y+'" rx="'+rx+'" ry="'+ry+'" fill="'+color+'"/>'
const paint=name=>'url(#'+name+')'
const layer=(name,contents)=>'<g clip-path="url(#'+name+')">'+contents+'</g>'
const mask=(id,shape)=>'<clipPath id="'+id+'">'+shape+'</clipPath>'
const gloss=(name,light,mid,dark)=>'<radialGradient id="'+name+'" cx=".32" cy=".18" r=".85">'+
  '<stop stop-color="'+light+'"/><stop offset=".57" stop-color="'+mid+'"/>'+
  '<stop offset="1" stop-color="'+dark+'"/></radialGradient>'
const palette='<defs>'+
  grad('horizon','#148bf6','#57bbff','#c8f4ff')+
  grad('cloud','#fff','#ecfdff','#9be3ff')+
  grad('meadow','#bbeb4c','#9bdb39','#74c22a','#6bbb2c')+
  grad('summit','#9bd73c','#b5e747','#78bd16')+
  grad('shore','#14a8ca','#29d9e8','#00bde8','#078dd1')+
  grad('cap','#fc6d31','#e2190c','#8a0f21')+
  grad('stone','#fffef9','#fff5cd','#e2ad7d')+
  gloss('leaf','#d6fa35','#79ce11','#0b9226')+
  gloss('ruby','#ffdf72','#fa4425','#9e0913')+
  gloss('hLime','#e0f78a','#acd958','#7cbd42')+
  gloss('hBlue','#b9f8ec','#55bfce','#3b92be')+
  gloss('hGold','#fff89b','#ffdb65','#eab450')+
  gloss('hCoral','#ffdeaf','#f7af92','#e99572')+
  mask('postcard',rect(3,3,314,134,10,'white'))+
  '</defs>'

function hills(x,y,w,paintName,spots){
  const h=52-y, r=w/2
  let g=rect(0,0,w,h+r,r,paint(paintName))
  if(spots){
    for(let j=0;j<5;j++)g+=oval(w*(j%2?.73:.31),r*.74+j*9,w*.123,3.5,'#ffffef88')
  }else{
    for(let j=r*.7;j<=h;j+=9)g+=path('M1 '+j+'q3 -3 6 0t6 0t6 0t6 0','none','#b97a1638',2.8)
  }
  return group(x,y,g+oval(r*.65,r*.35,r*.32,1.6,'#fff8'))
}

function puff(x,y,w){
  return group(x,y,oval(0,1,13,3.3,'#4caafa66')+oval(0,0,13,3.3,paint('cloud'))+
    oval(-2,-1,8,1.65,'#ffffffd9'),'scale('+w/26+')')
}

// Grassy shelves use the same scalloped turf and light soil seam as the
// larger island, including the cove below the tower and the W1-4 crossing.
function shelf(turf,edge,depth,fill){
  let g=group(0,depth+1.9,path(turf,'#08646560','#faffec',1.4))+
    group(0,depth,path(turf,'#713317'))+
    group(0,depth*.68,path(turf,'#f9b557'))+
    group(0,depth*.48,path(turf,'#964924'))+
    group(0,2,path(turf,'#397322'))+path(turf,paint(fill))
  return g+path(edge,'none','#b3ee42',1.4)
}

function tree(x,y,k,fruit=false){
  const bunch=(cx,cy,r)=>circle(cx,cy+.6,r,'#157728')+circle(cx,cy,r,paint('leaf'))
  let g=oval(1,1,8,2.9,'#245c1766')+rect(-2,-10,4,12,1,'#94532a')+
    bunch(-3,-7,5)+bunch(3,-7,5)+bunch(0,-12,5.6)+bunch(-.5,-6,3.8)
  if(fruit)g+=circle(-3.8,-7,2.2,paint('ruby'))+circle(3.3,-9,2.1,paint('ruby'))
  return group(x,y,g,'scale('+k+')')
}
function florets(x,y){
  let g=''
  for(const [dx,dy,c] of [[0,0,'#fff9bf'],[6,-3,'#f75960'],[10,1,'#fffc9b']]){
    g+=group(dx,dy,oval(0,1.8,2.3,1.2,'#33812c')+
      circle(-1,0,1.3,c)+circle(1,0,1.3,c)+circle(0,-1,1.25,c)+circle(0,.1,.78,'#ffc33a'))
  }
  return group(x,y,g)
}
function fence(x,y){
  let g=oval(12,1,12,2,'#5c931e')
  for(const dx of [2,10,18])g+=rect(dx,-7,3.3,8.5,1,'#b36226')+rect(dx,-7,2.5,7,.7,'#ffc36b')
  for(const dy of [-5.7,-2])g+=rect(-1,dy,25,2.3,1,'#8c491e')+rect(-1,dy,25,1.4,.7,'#ffe090')
  return group(x,y,g)
}
function cap(x,y,k,fill){
  const g=oval(0,0,7,2,'#31581e77')+rect(-2,-10,4,11,1,paint('stone'))+
    path('M-7 -7C-8 -16 7 -16 7 -7C6 -4 -6 -4 -7 -7',fill,'#76320e66',.6)+
    oval(-.7,-10,2.4,2.6,'#fffeee')+oval(5,-8.2,1.3,1.9,'#fff')+oval(-5.8,-8,1,1.6,'#fff')
  return group(x,y,g,'scale('+k+')')
}
function peachCastle(){
  const roof=path('M-6 0L0 -9L6 0Q3 1 0 0Q-3 1 -6 0',paint('cap'),'#992c25',.65)+
    path('M-3.8 -2L-.6 -7.4','none','#ffc699',.8)
  const window=rect(-.9,1.5,1.8,3,1,'#693e30')
  const top=rect(-3.8,0,7.6,10,1,paint('stone'),'#bf855d',.7)+roof+window
  let g=oval(0,1,17,4,'#3d842b99')+
    path('M0 -35v8','none','#7a4d2d',1)+path('M.5 -35l8 2.2L.5 -31','#fb3649','#fff',.55)+
    group(0,-19,top)+rect(-10,-11,20,11,2,paint('stone'),'#bc7550',.6)+
    path('M-12 -9L0 -18L12 -9Z',paint('cap'),'#b9401e',.6)
  for(const x of [-11,11])g+=group(x,-10,top,'scale(.85 1)')
  return group(27,47,g+circle(0,-10,4,'#fff5d0','#fbab32')+
    circle(0,-10,2.5,'#f88192')+rect(-3.5,-6,7,7,2,'#76331d')+
    rect(-2.4,-5.5,1.8,6,1,'#be6c2a'))
}

function scene(peach){
  let g=rect(0,0,320,140,0,paint('shore'))+rect(0,0,320,55,0,paint('horizon'))
  for(const [x,y,w,c,d] of [[-10,20,25,'Gold',1],[42,10,25,'Lime',0],[60,19,21,'Blue',1],
    [126,9,22,'Coral',1],[157,7,26,'Gold',0],[181,18,19,'Blue',1],[258,20,25,'Coral',0],
    [269,11,25,'Lime',1],[302,19,25,'Gold',0]])g+=hills(x,y,w,'h'+c,d)
  for(const args of [[24,11,25],[79,16,32],[114,9,16],[200,11,31],[281,19,22],[311,11,15]])g+=puff(...args)
  g+=path('M0 43Q18 25 52 39Q82 36 98 28Q121 20 142 37Q159 44 181 34Q213 24 234 39Q268 47 289 34Q306 26 320 37V59H0Z','#86cb40','#cbef74',1.3)
  for(const [x,y,w] of [[20,106,26],[9,132,19],[111,126,18],[132,135,32],[198,121,14],[207,112,22],
    [154,133,13],[234,100,17],[309,129,29],[293,134,23],[89,135,17],[262,131,16]])
    g+=oval(x,y,w/2,1.3,'#daffff99')+oval(x+6,y+3,w/4,.7,'#009fb4aa')
  const coast='M-3 95Q14 97 22 91T61 96Q81 103 107 99Q120 99 130 109Q138 120 151 120L165 120Q185 129 193 116Q198 110 194 99Q192 90 204 88L225 88Q240 89 240 98Q244 105 259 102T289 99Q313 97 323 103'
  const top='L323 42Q306 39 279 50Q248 50 227 38Q207 30 191 43Q173 45 163 41Q119 29 91 36Q76 46 52 48Q31 37 -3 44Z'
  g+=shelf(coast+top,coast,8,'meadow')
  // Carry the alternating swaths of turf across the meadow west of 1-3.
  g+=path('M0 55Q18 66 69 54T139 45Q169 39 202 58Q156 41 114 56T0 64Z','#d3fb4c66')+
    path('M0 85Q24 71 91 83T170 88Q140 97 96 90T0 94Z','#b7e44a88')+
    path('M195 68Q258 38 320 60V69Q254 53 196 75Z','#c8f56855')
  // Middle peak. The route still crosses the top of the rise horizontally.
  g+=path('M142 76 Q154 35 179 33 Q201 36 209 76Q174 88 142 76Z',paint('summit'))+
    path('M150 68Q164 40 184 39Q161 37 150 68','#d8fb6988')
  g+=shelf('M76 37Q91 40 102 36Q113 33 126 38Q149 45 155 38Q154 29 131 28Q94 18 76 37Z',
    'M76 37Q91 40 102 36Q113 33 126 38Q149 45 155 38',5,'summit')
  g+=shelf('M200 35Q216 42 230 36Q234 30 216 29Q204 28 200 35Z','M200 35Q216 42 230 36',5,'summit')
  if(!peach)g+=path('M27 45V64','none','#965429',6)+path('M27 45V64','none','#f5b650',4)+peachCastle()
  // The east fork leads onto the red-capped ridge of 1-5.
  // Leave sky on both sides of the 4-to-5 turn and clear the coin row.
  g+=cap(278,51,1.14,paint('cap'))+cap(284,54,.76,'#3786f3')
  for(const args of [[6,70,.86],[47,51,.9,1],[116,51,.68],[157,50,.55],
    [201,50,.75,1],[280,93,.86],[310,59,.84,1],[130,103,.7]])g+=tree(...args)
  for(const args of [[52,49],[9,86],[150,104]])g+=fence(...args)
  for(const args of [[37,90,.77,paint('cap')],[46,91,.88,'#187ddd'],[83,56,.95,paint('cap')],
    [84,99,.64,'#f89615'],[189,104,.78,paint('cap')],[268,99,.69,paint('cap')]])
    g+=cap(...args)
  for(const args of [[10,52],[104,96],[87,46],[157,90],[288,53],[196,83],[301,93],[54,89]])g+=florets(...args)
  return palette+layer('postcard',g)
}
module.exports={scene,oval,paint,hills}
