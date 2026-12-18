// Compact standalone picker. The native game supplies all forms and audio.
const {make,rect,txt,title,grad,group,star}=require('../../select/paint.cjs')
const defs='<defs>'+grad('g','#5199d8','#173f6a')+grad('b','#63d9ff','#046ee8')+grad('tile','#fff','#b5e0f6')+'</defs>'
let body=defs+rect(1,1,178,124,10,'url(#g)','#e1f6ff',2)
const ice=process.env.TWIN_ICE==='1',peng=process.env.TWIN_PENGUIN==='1',prop=process.env.TWIN_PROPELLER==='1'
if(peng||prop){
 if(peng)body+=rect(4,4,85,28,7,'url(#tile)','#fff',1.5)+txt(46,22,'Penguin',13,'#173964')
 if(prop)body+=rect(91,4,85,28,7,'url(#tile)','#fff',1.5)+txt(133,22,'Propeller',13,'#173964')
}else body+=title(90,22,'Power-Ups',14,'#ffdd4e','#143255',2)
for(let [i,label] of [ice?'Ice':'Small','Fire','Gold','Super','Mini','Mega','Leaf','White','Star'].entries()){
 const x=4+(i%3)*58, y=34+30*Math.floor(i/3)
 body+=group(x,y,rect(0,0,56,28,7,'url(#tile)','#fff',1.5)+txt(28,19,label,13,'#173964'))
}
const key=rect(1,1,126,26,13,'url(#b)','#fff',2)+group(15,14,star,'scale(.78)')+title(73,18,'POWER-UPS',13,'#fff','#004784',2)
make('FrostPad',256,128,body+group(224,0,key,'rotate(90)'))
