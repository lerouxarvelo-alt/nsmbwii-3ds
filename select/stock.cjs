// Keep the 64 x 53 touch targets. Reuse the actual stock icons with
// the native counters in a separate row.
const {rect,txt,group,grad,make}=require('./paint.cjs')
const {present,mark,stamp,word,defs,bracket}=require('./game_faces.cjs')
let panel=defs+'<defs>'+grad('body','#53535c','#262733','#151621')+
  grad('ice','#e4fbff','#8cdeff')+grad('honey','#fffbbb','#ffc356')+'</defs>'
panel+=rect(1.5,1.5,253,128,8,'url(#body)','#fff',2)+word('Items',128,14,17,106,'gold')
const names=['Super','Fire','Ice','Penguin','Propeller','Mini','Star','Close']
for(let i=0;i<8;i++){
 const x=3+64*(i%4),y=26+Math.floor(i/4)*53
 let tile=rect(0,1.7,58,47,5,i===7?'#17191e':'#a3a3a9')+
   rect(0,0,58,47,5,i===7?'url(#edge)':i===2||i===3?'url(#ice)':i===4||i===6?'url(#honey)':'url(#file)','#fff',1.1)
 if(i===7){
    tile+=mark(2,29,15,23)+txt(29,38,'Close',13,'#fff')
 }else{
   if(present('item'+i))tile+=stamp('item'+i,29,13.5,27)
   else tile+=txt(29,18,names[i],11,'#103458')
   tile+=rect(11,27,36,18.5,9,'#20212f','#898a91',.7)
 }
 panel+=group(x,y,tile)
}
panel+=group(0,132,bracket(3,2.8,58,46.4,9,3.5))
panel+=group(64,132,rect(3,3,58,46,7,'none','#e7301c',4.5)+rect(3,3,58,46,7,'none','#fff',2))
// Dim the board underneath the popup. The pane samples inside this swatch.
panel+=rect(202,188,32,32,0,'#030b1b9a')
for(let i=0;i<2;i++)panel+=group(0,186+34*i,rect(2,2,190,28,14,'url(#body)','#fff',2)+txt(97,21,i?'Item added!':'+3 Super Mushrooms',14,'#fff'))
make('TwinKit',256,256,panel)
