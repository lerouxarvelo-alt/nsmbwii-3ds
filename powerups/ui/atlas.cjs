// Original vector art baked into a 128x128 3DS tiled RGBA4 texture.
// Rebuild with Node and @resvg/resvg-js. The game needs only the header.
const fs=require('fs'),{Resvg}=require('@resvg/resvg-js')
const grad=(id,c,radial=false)=>{
 const type=radial?'radialGradient':'linearGradient'
 return '<'+type+' id="'+id+'" '+(radial?'cx=".37" cy=".28" r=".72"':'x2="0" y2="1"')+'>'+
 c.map((v,i)=>'<stop offset="'+i/(c.length-1)+'" stop-color="'+v+'"/>').join('')+'</'+type+'>'
}
let svg='<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" viewBox="0 0 128 128"><defs>'+
grad('bud',['#e0feff','#5cf6ff','#0799ff','#0945d0'],true)+
grad('blue',['#76f5ff','#209dff','#0050e9','#102fa0'])+
grad('sky',['#e8ffff','#79ffff','#23e2fe','#009af1'])+
grad('face',['#fff','#fff','#fffee0','#e7f4ff'],true)+
grad('leaf',['#deff69','#8ef425','#12c338','#008941'])+
grad('snow',['#ffffff','#f2ffff','#73fbff','#1dbfee','#1277fe','#233bf2'],true)+
grad('surf',['#fff','#acfeff','#00b7ff','#3f74ff'])+
grad('side',['#aaf7ff','#27cafe','#1264df'])+
'<radialGradient id="fog"><stop stop-color="white"/><stop offset=".35" stop-color="#63faff" stop-opacity=".83"/><stop offset="1" stop-color="#4091ff" stop-opacity="0"/></radialGradient></defs>'
const petal='<path d="M33 61C20 63 5 59 4 44Q24 39 33 56" fill="url(#leaf)" stroke="#005c3e" stroke-width="2.7"/><path d="M7 45Q18 44 23 49Q17 47 8 49Z" fill="#deff98"/><path d="M12 49L29 59Q19 58 12 49" fill="#069248"/>'
svg+='<g transform="translate(0 0)"><path d="M32 36V60" stroke-linecap="round" stroke="#00571d" stroke-width="9"/><path d="M32 36V60" stroke="#5ce420" stroke-width="5"/>'+petal+'<g transform="translate(64 0) scale(-1 1)">'+petal+'</g>'+
'<ellipse cx="32" cy="23" rx="29" ry="20.7" fill="url(#bud)" stroke="#07367c" stroke-width="2.5"/>'+
'<ellipse cx="32" cy="24" rx="23.5" ry="16" fill="url(#sky)" stroke="#236cf7" stroke-width="2.3"/>'+
'<ellipse cx="32" cy="24.6" rx="17.2" ry="12.6" fill="url(#face)" stroke="#48c4ff" stroke-width="1.3"/>'+
'<path d="M6 20Q8 8 26 5Q13 10 10 20" fill="white"/><path d="M41 6Q54 8 57 18L53 14Q51 10 41 6" fill="#fff" opacity=".84"/>'+
[26.4,37.6].map(x=>'<ellipse cx="'+x+'" cy="24.5" rx="2.65" ry="6.65" fill="#081541"/><ellipse cx="'+(x-.5)+'" cy="21.1" rx=".94" ry="1.6" fill="white"/>').join('')+'</g>'
// The light face remains transparent, so the captured enemy can still be seen.
svg+='<g transform="translate(64 0)"><path d="M8 1H56L63 8V56L56 63H8L1 56V8Z" fill="#0963ed" fill-opacity=".31" stroke="#0557bc" stroke-width="2"/>'+
'<path d="M8 2H56L62 8V56L56 62H8L2 56V8Z M12 10L10 13V51L13 54H51L54 51V13L51 10Z" fill-rule="evenodd" fill="url(#side)" fill-opacity=".88"/>'+
'<path d="M3 9L9 3H55L61 9L54 13L50 9H14L10 13Z" fill="#d8ffff"/>'+
'<path d="M4 10L10 15V49L4 54Z" fill="#61ffff" opacity=".96"/><path d="M60 10L54 15V49L60 54Z" fill="#4ab9ff"/>'+
'<path d="M4 55L11 50L14 54H50L53 50L60 55L55 60H9Z" fill="#28e2ff"/>'+
'<path d="M10 13L14 10H50L54 14V50L50 54H14L10 50Z" fill="#55e3ff" fill-opacity=".19" stroke="#bdffff" stroke-width="2" stroke-opacity=".67"/>'+
'<path d="M11 37L39 10H26L10 24ZM53 43L42 54H34L53 35Z" fill="white" opacity=".31"/>'+
'<path d="M13 6H40M6 13V25M57 39V53L52 57H45" stroke="white" stroke-linecap="round" stroke-width="3"/>'+
'<path d="M16 6L19 13L26 16L19 18L16 26L14 18L6 16L14 13Z" fill="white"/></g>'
const star=(x,y,size,color)=>'<g transform="translate('+x+' '+y+') scale('+size/16+')"><path d="M0-15Q2-2 13 0Q2 2 0 15Q-2 2-13 0Q-2-2 0-15Z" fill="'+color+'"/></g>'
svg+='<g transform="translate(0 64)"><circle cx="24" cy="24" r="22.5" fill="url(#snow)" stroke="#0446a5" stroke-width="2"/><path d="M5 24Q9 4 27 6Q10 10 9 25M16 40Q35 38 41 23Q39 40 16 40" fill="#aaffff"/><circle cx="22" cy="21" r="11" fill="#f5ffff"/><path d="M19 12L16 32M9 19L27 27M11 28L27 15" stroke="white" stroke-linecap="round" stroke-width="3.5"/>'+star(33,13,12,'white')+'</g>'+
'<circle cx="72" cy="88" r="24" fill="url(#fog)"/>'+star(112,80,16,'white')+
'<circle cx="112" cy="112" r="12" stroke="#ceffff" stroke-width="2.5" fill="#5efaff" fill-opacity=".35"/><ellipse cx="108" cy="107" rx="4" ry="2" fill="white" transform="rotate(-36 108 107)"/>'+
'<path d="M1 115H14V127H1Z" fill="white"/>'+
'<path d="M53 114L59 111L69 116L90 112L81 119L90 126L64 122L55 126L62 119Z" fill="#bffaff"/>'+
'<path d="M50 116L58 112L70 120L84 116L92 119" stroke="#1670d5" stroke-width="2.5" fill="none"/></svg>'
const frame=new Resvg(svg,{fitTo:{mode:'width',value:128}}).render()
const data=frame.pixels,bytes=Buffer.alloc(32768)
const morton=i=>(i&1)|((i&2)<<1)|((i&4)<<2)
for(let y=0;y<128;++y)for(let x=0;x<128;++x){
 const k=(y*128+x)*4,a=data[k+3]
 const c=i=>a?Math.min(15,Math.round(data[k+i]*15/a)):0
 const offset=(((y>>3)*16+(x>>3))*64+morton(x)+2*morton(y))*2
 bytes.writeUInt16LE((c(0)<<12)|(c(1)<<8)|(c(2)<<4)|Math.round(a/17),offset)
}
fs.writeFileSync('FrostAtlas.png',frame.asPng())
const rows=[]
for(let i=0;i<bytes.length;i+=32)rows.push([...bytes.subarray(i,i+32)].join(','))
fs.writeFileSync('../src/FrostAtlas.hpp','#pragma once\n// Generated by ui/atlas.cjs\nnamespace art {\nalignas(4) static const unsigned char atlas[32768]={\n'+rows.join(',\n')+'\n};\n}\n')
