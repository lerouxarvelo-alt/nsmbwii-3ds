// The touch rectangles match frontTick. Keep any row highlight and switch
// sprites separate so the original save and animations keep their own state.
const {make,fs,rect,circle,path,group,txt,grad}=require('./paint.cjs')
const {mark,stamp,word,bolt,defs,rail,key,bracket,image}=require('./game_faces.cjs')
const any=process.env.TWIN_ANY!=='0'
const face=process.env.NSMB_DUAL_OUT+'/scenery/player/out/Mario_propeller@2x.png'
const raw=fs.existsSync(face)?fs.readFileSync(face).toString('base64'):null
function propeller(){
 if(!raw)return mark(83,33,30,42)
 return '<svg x="0" y="0" width="67" height="62" overflow="hidden" viewBox="340 87 80 80">'+image(raw,0,0,512,512)+'</svg>'
}
let g=defs+'<defs>'+grad('hot','#fff486','#ffbf00','#f78300')+grad('cold','#80deff','#28b8f9','#0081ce')+
  grad('green','#16bd42','#1fa63c','#178236')+grad('grey','#989ba9','#6e7383','#525767')+
  grad('knob','#fff','#fff','#dbe0e1')+'</defs>'
g+=rect(0,0,320,240,0,'url(#cyan)')+'<g opacity=".15">'+rect(0,0,320,240,0,'url(#hatch)')+'</g>'
g+=rail(31)+txt(160,23,'Choose a game.',18,'#090a10')+txt(160,22,'Choose a game.',18,'#fff')
for(let i=0;i<2;i++){
 const y=43+73*i
 let card=rect(0,3,292,60,7,'#26435db3')+rect(0,1,292,60,6,'#9d999c','#52535a',1.25)+
   rect(.8,0,290.4,58.5,5,'url(#file)','#fff',1.5)+
   rect(3.4,2.9,285.2,53.4,3,'none','#ccccce',.9)
 // A file plate, with an enamel portrait on the left.
 card+=group(5,4,rect(0,0,58,51,3,i?'url(#cold)':'url(#hot)',i?'#2982b3':'#d5810b',1.25)+
   '<g opacity=".14">'+rect(1,1,56,49,2,'url(#hatch)')+'</g>')
 card+=i?propeller():stamp('hero',34,29,46,57)
 card+=bolt(71,8)+bolt(71,50)+bolt(284,8)+bolt(284,50)
 const cx=any?130:172
 card+=word(i?'Wii Save':'3DS Save',cx,29.5,25,any?110:148,'gold')
 if(any)card+=rect(192,7,1,45,0,'#bbbec3')+rect(193,7,1,45,0,'white')+
   txt(238,17,'Any Item',12.5,'#303641')
 g+=group(14,y,card)
}
g+=any?key(0,113,44,'Main menu',2,13)+key(113,111,44,'Any Item',3,13)+key(224,96,44,'Play',1,14):
    key(0,160,44,'Main menu',2,14)+key(160,160,44,'Play',1,14)
for(let i=0;i<2;i++){
 const knob=i?16:68
 const track=rect(3,3,78,29,15,'#fff','#cbcbce')+rect(3,2,78,28,14,i?'url(#grey)':'url(#green)',i?'#3a414d':'#075424',1.7)+
   rect(6,4,72,11,6,'#ffffff27')+
   circle(knob,17,11,'#16171e70')+circle(knob,15.5,10.7,'url(#knob)','#fff',1)+
   txt(i?51:32,21,i?'OFF':'ON',14,'#1218228c')+txt(i?51:32,20,i?'OFF':'ON',14,'white')
 g+=group(322+88*i,0,track)
}
// The highlights start at each edge of a plate, 276 pixels apart.
g+='<svg x="322" y="42" width="24" height="73" overflow="hidden">'+bracket(6,6,296,62)+'</svg>'+
   '<svg x="348" y="42" width="24" height="73" overflow="hidden">'+bracket(-278,6,296,62)+'</svg>'
g+=group(322,119,rect(1,1,179,31,6,'#9d1818','#fff',2)+txt(90,21,'Check SD save file',14,'#fff'))
make('TwinStart',512,256,g)

// The native heading, selection, copy and erase dialogs remain animated.
// These small plates travel with the existing title bar on both campaigns.
function fileLabel(i){
 return rect(1,1,48,19,5,'#090a0d','#0c0c10',1)+rect(2,1,46,18,4,i?'url(#cold)':'url(#hot)','#f8f8f9',1)+
   word(i?'Wii':'3DS',25,10.4,13,37)
}
make('TwinFiles',64,64,defs+'<defs>'+grad('hot','#ffc933','#eb8000')+grad('cold','#26bfff','#127ad5')+
   '</defs>'+group(0,0,fileLabel(0))+group(0,24,fileLabel(1)))
