const fs=require('fs'), {Resvg}=require('@resvg/resvg-js')
const fontList=['Arial Rounded Bold','Arial Black','Arial Bold','Arial'].map(s=>'/System/Library/Fonts/Supplemental/'+s+'.ttf').filter(s=>fs.existsSync(s))
const rect=(x,y,w,h,r,fill,border='none',sw=1)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'" fill="'+fill+'" stroke="'+border+'" stroke-width="'+sw+'"/>'
const circle=(x,y,r,c,b='none',sw=1)=>'<circle cx="'+x+'" cy="'+y+'" r="'+r+'" fill="'+c+'" stroke="'+b+'" stroke-width="'+sw+'"/>'
const path=(d,c,b='none',sw=1)=>'<path d="'+d+'" fill="'+c+'" stroke="'+b+'" stroke-width="'+sw+'" stroke-linejoin="round" stroke-linecap="round"/>'
const group=(x,y,content,tr='')=>'<g transform="translate('+x+','+y+') '+tr+'">'+content+'</g>'
const txt=(x,y,t,s,c,st='none',sw=0,anchor='middle')=>'<text text-anchor="'+anchor+'" x="'+x+'" y="'+y+'" font-family="Arial Rounded MT Bold,Arial" font-weight="900" font-size="'+s+'" fill="'+c+'" stroke="'+st+'" stroke-width="'+sw+'" stroke-linejoin="round">'+t+'</text>'
const grad=(id,...colors)=>'<linearGradient id="'+id+'" x2="0" y2="1">'+colors.map((c,i)=>'<stop offset="'+(i/(colors.length-1))+'" stop-color="'+c+'"/>').join('')+'</linearGradient>'
const title=(x,y,t,s,c='#fff',stroke='#102b47',width=3)=>txt(x,y+1.5,t,s,stroke,stroke,width+0.6)+txt(x,y,t,s,stroke,stroke,width)+txt(x,y,t,s,c)
const star=path('M0 -11L3.6 -4L11 -3L5.6 2.4L6.6 10L0 6.5L-6.6 10L-5.6 2.4L-11 -3L-3.6 -4Z','#ffdf39','#784206',1.3)+path('M-2.1 -1.3v3.7M2.1 -1.3v3.7','none','#482610',1.6)
function raster(w,h,content,opts={}){
 const svg='<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'" viewBox="0 0 '+w+' '+h+'">'+content+'</svg>'
 return new Resvg(svg,{font:{fontFiles:fontList,loadSystemFonts:!fontList.length},...opts}).render()
}
function make(n,w,h,content,opts={}){
 const img=raster(w,h,content,opts)
 fs.writeFileSync(n+'.png',img.asPng())
 bake(n,w,h,img.pixels)
}
function bake(n,w,h,pixels){
 const W=2**Math.ceil(Math.log2(w)), H=2**Math.ceil(Math.log2(h))
 let a=Buffer.alloc(W*H*2+40)
 function morton(i){return (i&1)|((i&2)<<1)|((i&4)<<2)}
 for(let y=0;y<h;y++)for(let x=0;x<w;x++){
   let j=4*(x+y*w), i=2*(((y>>3)*(W>>3)+(x>>3))*64+morton(x)+2*morton(y))
   let [r,g,b,alpha]=pixels.subarray(j,j+4)
   if(alpha){
     let v=[r,g,b].map(z=>Math.min(15,Math.round(15*z/alpha)))
     a.writeUInt16LE((v[0]<<12)|(v[1]<<8)|(v[2]<<4)|(alpha>>4),i)
   }
 }
 let format=8
 if(n.startsWith('WScenery')||n.startsWith('TwinPatch')||n==='TwinNumbers'||n.startsWith('TwinEvent')||['TwinBoard','TwinGlyph','TwinWalk','TwinLuigi','TwinPatch','TwinKit'].includes(n)){
    const alpha=!n.startsWith('WScenery')&&n!=='TwinPatch8'
    const b=require('child_process').execFileSync((process.env.TWIN_UI_CACHE||__dirname+'/generated')+'/encode',[String(w),String(h),String(+alpha)],{input:pixels,maxBuffer:4000000})
    a=Buffer.concat([b,Buffer.alloc(40)])
    format=alpha?11:10
 }
 let o=a.length-40
 Buffer.from('434c494dfffe1400000002022800010001000000696d6167100000004001f0000800000000000100','hex').copy(a,o)
 a.writeUInt32LE(a.length,o+12);a.writeUInt16LE(W,o+28);a.writeUInt16LE(H,o+30);a.writeUInt32LE(o,o+36);a.writeUInt32LE(format,o+32)
 fs.writeFileSync(n+'.bclim',a)
}
module.exports={raster,bake,fs,rect,circle,path,group,txt,grad,title,star,make}
