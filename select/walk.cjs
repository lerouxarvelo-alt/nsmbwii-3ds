// Build the small map-only animation set. Keep level models out of the map heap.
const {raster,make,fs}=require('./paint.cjs')
const dir=(process.env.NSMB_DUAL_OUT||__dirname+'/..')+'/scenery/'
const src=(file)=>'data:image/png;base64,'+fs.readFileSync(dir+file+'.png').toString('base64')
function cut(n,w,h){return '<image x="0" y="0" width="'+w+'" height="'+h+'" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="'+src(n)+'"/>'}
if(process.env.TWIN_MAP_ARRIVAL==='1'){
    make('TwinEventArrival',256,64,cut('out/Arrival',256,64))
    make('TwinKoopa',128,64,cut('out/Larry',128,64))
}
if(process.env.TWIN_HINT_THEATER==='1')
    make('TwinEventCastle',32,32,cut('out/Peach',32,32))
const frames=[0,2,4,6,8,10,12,13,14,16,18,20,22,23,24,26,30,34]
for(let actor of ['Mario','Luigi']){
 let n=0,defs='<defs>',panel=''
 for(let form of ['small','super','fire','ice','penguin','propeller']){
    defs+='<g id="'+form+'">'+cut('player/out/'+actor+'_'+form,256,256)+'</g>'
    for(let i of frames){
        let x=1+n%8*32,y=1+Math.floor(n/8)*32
        let u=3+i%6*42,v=3+Math.floor(i/6)*42
        panel+='<svg x="'+x+'" y="'+y+'" width="30" height="30" viewBox="'+u+' '+v+' 40 40" overflow="hidden"><use xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="#'+form+'"/></svg>'
        n++
    }
 }
 if(process.env.TWIN_MAP_PROPS==='1')panel+='<g transform="translate(0,416)">'+cut(process.env.TWIN_MAP_ACTION==='1'?'events/ActionProps':'events/Props',256,96)+'</g>'
 make(actor==='Mario'?'TwinWalk':'TwinLuigi',256,512,defs+'</defs>'+panel)
}
for(let i=1;i<=9;i++)make('TwinEvent'+i,128,128,cut((process.env.TWIN_MAP_ACTION==='1'&&i<9?'events/Action':'events/W')+i,128,128))
if(process.env.TWIN_VINE_EVENTS==='1')require('../scenery/vines/vine.cjs')(require('./paint.cjs'))
if(process.env.TWIN_ROUTE_EVENTS==='1')require('../scenery/routes/route.cjs')(require('./paint.cjs'))
if(process.env.TWIN_MAP_GROWTH==='1')require('../scenery/growth/growth.cjs')(require('./paint.cjs'))
const patches=JSON.parse(fs.readFileSync(dir+'variants/patches.json','utf8'))
for(const [k,file] of [[3,'W3off'],[8,'W8bridgeOnly']]){
 const {width:w,height:h}=patches[file]
 make('TwinPatch'+k,w,h,cut('variants/'+file+'-patch',w,h))
}

if(process.env.TWIN_SWITCH_EVENTS==='1')require('../scenery/press/press.cjs')(require('./paint.cjs'))
if(process.env.TWIN_HERO_MOTION==='1')require('../scenery/player/hero.cjs')(require('./paint.cjs'))
if(process.env.TWIN_CINEMA==='1')require('../modules/cinema/screen.cjs')(require('./paint.cjs'))
require('../scenery/friends/friends.cjs')({fs,make},true)
if(process.env.TWIN_CREDITS==='1')require('../modules/credits/scoreboard.cjs')(require('./paint.cjs'))
