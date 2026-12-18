const fs=require('fs'), {Resvg}=require('@resvg/resvg-js')
const defs='<defs>'+[['b','#6deafa','#0477ef'],['y','#fff68a','#fc9813'],['p','#4176b5','#123262'],['w','#fff','#c4e6fa'],['c','#47dfff','#d7faff']].map(([n,a,b])=>'<linearGradient id="'+n+'" x2="0" y2="1"><stop stop-color="'+a+'"/><stop offset="1" stop-color="'+b+'"/></linearGradient>').join('')+'</defs>'
const box=(x,y,w,h,r,c,b='#14345c',s=1)=>'<rect x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" rx="'+r+'" fill="'+c+'" stroke="'+b+'" stroke-width="'+s+'"/>'
const txt=(x,y,t,s,c,st='none',sw=0)=>'<text text-anchor="middle" x="'+x+'" y="'+y+'" font-family="Arial Rounded MT Bold, Arial" font-weight="900" font-size="'+s+'" fill="'+c+'" stroke="'+st+'" stroke-width="'+sw+'">'+t+'</text>'
const eyes='<path d="M-2 0v3m4-3v3" stroke="#2a1a18" stroke-linecap="round" stroke-width="1.6"/>'
const star='<path d="M0 -10L3 -3L10 -3L5 2L6 9L0 5L-6 9L-5 2L-10 -3L-3 -3Z" fill="url(#y)" stroke="#9c4706" stroke-width="1.2"/><g transform="translate(0,-2)">'+eyes+'</g>'
const refresh=process.argv.includes('--write-lettering')
function icon(kind){
 if(refresh)return '' // Never use game pixels in the lettering sample.
 let c=({Super:'#ee3028',Mini:'#218ced',Mega:'#ffad19',Ice:'#228cee',Fire:'#ff3e16',Gold:'#f4a700'})[kind]
 if(kind=='Star')return star
 if(kind==='Penguin'||kind==='Propeller'){
   const key=kind==='Penguin'?'BoxPeng':'BoxProp'
   const img=fs.readFileSync(key+'.png').toString('base64')
   return '<image x="-12" y="-12" width="24" height="24" href="data:image/png;base64,'+img+'"/>'
 }
 if(kind=='White'||kind=='Leaf')return '<g transform="rotate(-35)"><path d="M-7 10Q-3 7 -4 4Q-15 -5 -3 -10Q5 -11 10 -5Q6 -6 5 -1L2 -2L4 1Q3 6 -2 6L-5 11Z" stroke="#713318" fill="'+(kind==='White'?'white':'#e97013')+'"/><g transform="translate(-1,-4)">'+eyes+'</g></g>'
 if(['Ice','Fire','Gold'].includes(kind))return '<path d="M0 8Q-10 8 -9 3Q-4 1 0 6Q5 1 9 3Q9 8 0 8Z" stroke="#155422" fill="#76e541"/><ellipse cy="-3" rx="9" ry="7" fill="'+c+'" stroke="#20365e"/><ellipse cy="-3" rx="6.3" ry="4.7" fill="'+(kind==='Ice'?'#a0faff':'#ffe138')+'"/><ellipse cy="-3" rx="4.6" ry="3.6" fill="#fff"/><g transform="translate(0,-4.5)">'+eyes+'</g>'
 return '<g transform="scale('+(kind=='Mini'?.73:1)+')"><path d="M-8 4C-12 -2 -6 -10 0 -10C6 -10 12 -2 8 4Q0 8 -8 4Z" fill="'+c+'" stroke="#692716"/><g fill="'+(kind=='Mega'?'#e9331a':'white')+'"><circle cy="-5" r="3.4"/><ellipse cx="-6.6" cy="-.5" rx="1.6" ry="2.6"/><ellipse cx="6.6" cy="-.5" rx="1.6" ry="2.6"/></g>'+box(-6,1,12,8,3,'#ffe9ac','#692716')+'<g transform="translate(0,2.6)">'+eyes+'</g></g>'
}
// Cache only the pixels changed by our text, on the actual button colors.
// The reference machine has Arial Rounded MT Bold. Ordinary builds need no fonts.
function lettering(svg,plain,w,h){
 const ink=new Resvg(svg).render().pixels
 const base=new Resvg(plain).render().pixels
 const paths=new Map()
 for(let y=0;y<h;y++){
   for(let x=0;x<w;x++){
     const i=4*(x+y*w)
     if(ink.readUInt32LE(i)===base.readUInt32LE(i))continue
     if(ink[i+3]!==255)throw new Error('Text must stay on an opaque button')
     const color=Array.from(ink.subarray(i,i+3),n=>Math.round(n/17).toString(16)).join('')
     paths.set(color,(paths.get(color)||'')+'M'+x+' '+y+'h1v1h-1z')
   }
 }
 if(paths.size<2)throw new Error('Missing fonts for the lettering generator')
 const out=['<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'">']
 for(const [color,d] of paths)out.push('<path fill="#'+color+'" d="'+d+'"/>')
 return out.concat('</svg>','').join('\n')
}
function make(n,w,h,content){
 let svg='<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'">'+defs+content+'</svg>'
 const plain=svg.replace(/<text\b[^>]*>[^<]*<\/text>/g,'')
 if(refresh){
   process.stdout.write(lettering(svg,plain,w,h))
   return
 }
 const letters=fs.readFileSync(__dirname+'/lettering.svg','utf8')
 svg=plain.replace('</svg>',()=>letters+'</svg>')
 let img=new Resvg(svg,{background:'rgba(0,0,0,0)',font:{loadSystemFonts:false}}).render()
 fs.writeFileSync(n+'.png',img.asPng())
 const W=2**Math.ceil(Math.log2(w)), H=2**Math.ceil(Math.log2(h))
 let a=Buffer.alloc(W*H*2+40),pixels=img.pixels
 function morton(i){return (i&1)|((i&2)<<1)|((i&4)<<2)}
 for(let y=0;y<h;y++)for(let x=0;x<w;x++){
 let j=4*(x+y*w), i=2*(((y>>3)*(W>>3)+(x>>3))*64+morton(x)+2*morton(y))
 let [r,g,b,alpha]=pixels.subarray(j,j+4)
 if(alpha){let v=[r,g,b].map(z=>Math.min(15,Math.round(15*z/alpha)))
 a.writeUInt16LE((v[0]<<12)|(v[1]<<8)|(v[2]<<4)|(alpha>>4),i)}
 }
 let o=a.length-40
 Buffer.from('434c494dfffe1400000002022800010001000000696d6167100000004001f0000800000000000100','hex').copy(a,o)
 a.writeUInt32LE(a.length,o+12);a.writeUInt16LE(w,o+28);a.writeUInt16LE(h,o+30);a.writeUInt32LE(o,o+36)
 fs.writeFileSync(n+'.bclim',a)
}
let label=box(1,2,126,26,13,'#16457b')+box(1,1,126,24,12,'url(#b)','#f6ffff',2)+'<g transform="translate(16 13)">'+star+'</g>'+txt(70,18,'POWER-UPS',13,'#123f72','#123f72',2.3)+txt(70,17,'POWER-UPS',13,'white')+'<path d="M112 10l4 5 4-5" stroke="white" stroke-width="2.3" fill="none"/>'
let ui=box(1,1,178,124,10,'url(#p)','#f5fdff',2)
;['Penguin','Propeller'].forEach((n,i)=>{
 ui+='<g transform="translate('+(4+87*i)+' 4)">'+box(0,0,85,28,6,i?'#ffe1a1':'#9fe6ff','#fff')+'<g transform="translate(15 14)">'+icon(n)+'</g>'+txt(53,18,n,11.2,'#0d3361')+'</g>'
})
;['Ice','Fire','Gold','Super','Mini','Mega','Leaf','White','Star'].forEach((n,i)=>{
 ui+='<g transform="translate('+(4+58*(i%3))+' '+(34+30*Math.floor(i/3))+')">'+box(0,0,56,28,6,i===0?'url(#c)':'url(#w)','#fff')+'<g transform="translate(12 14)">'+icon(n)+'</g>'+txt(38,18,n,10.5,'#0d3361')+'</g>'
})

// Both HUD states are resident in one power-of-two texture.
make('FrostPad',256,128,ui+'<g transform="translate(224 0) rotate(90)">'+label+'</g>')
