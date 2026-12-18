// All image content comes from game_faces.py in this build's layout cache.
const {fs,rect,path,group,grad,circle,txt}=require('./paint.cjs')
const faces=JSON.parse(fs.readFileSync('GameFaces.json','utf8'))
function image(source,x,y,w,h) {
 return '<image x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" preserveAspectRatio="none" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,'+source+'"/>'
}
function stamp(key,cx,cy,w,h=w) {
 if(!faces[key]) throw Error('Missing UI image '+key)
 return image(faces[key].png,cx-w/2,cy-h/2,w,h)
}
const mark=(id,x,y,w,h=w)=>stamp('p'+id,x,y,w,h)
// MarioFont32 uses an outline and a negative side bearing on some shapes.
// Place each origin from the original CWDH advance, not its crop width.
function word(label,cx,cy,height,maxWidth=320,tint='white') {
 const glyphs=Array.from(label,c=>faces[tint+c])
 const len=glyphs.reduce((v,g)=>v+g.advance,0)
 const scale=Math.min(height/24,maxWidth/len)
 let pen=cx-len*scale/2, line=''
 for(let i=0;i<glyphs.length;i++) {
   const g=glyphs[i]
   if(label[i]!==' ') line+=image(g.png,pen+g.left*scale,cy-19*scale,g.w*scale,g.h*scale)
   pen+=g.advance*scale
 }
 return line
}
function bolt(x,y,dark=false) {
 return group(x,y,circle(0,.5,2.6,dark?'#79818c':'#fff')+circle(0,-.25,2.45,dark?'#16171e':'#adadb1')+
   circle(.15,.35,1.7,dark?'#40414a':'#d6d5d7')+path('M-1 .95L1 -.95','none',dark?'#171a20':'#a6a6aa',.8))
}
const defs='<defs>'+
  grad('charcoal','#57585c','#333539','#23252b','#101522')+
  grad('edge','#868388','#424147','#1d1d25','#1b1a21')+
  grad('file','#fff','#fbfafb','#f7f6f7','#edebed')+
  grad('inlay','#aca9ab','#fdfdfd','#c8c7c8')+
  grad('foil','#fef396','#ffc538','#ff9500')+
  grad('amber','#ffeb17','#ffbc00','#ff8a00')+
  grad('cyan','#3887af','#a9e3f7','#54b8dd')+
  grad('linen','#fdfcfd','#ebe8ec','#f9f8fa')+
  '<pattern id="hatch" patternUnits="userSpaceOnUse" width="9" height="9">'+
   path('M-2 2L2 -2 M-2 11L11 -2 M7 11L11 7','none','#fff',4)+'</pattern></defs>'
function rail(height) {
 const band=rect(0,0,320,height,0,'url(#charcoal)')+
    '<g opacity=".038">'+rect(0,0,320,height,0,'url(#hatch)')+'</g>'+
    rect(0,height-1,320,1,0,'#19191f')+rect(0,height,320,1,0,'#10171d66')
 return band+[6,314].map(x=>bolt(x,6,true)+bolt(x,height-6,true)).join('')
}
function key(x,w,h,name,symbol,size=13) {
 let g=rect(0,0,w,h,0,'url(#edge)')+rect(0,0,w,1,0,'#ffffffbb')+
     rect(0,1,1,h-1,0,'#141419')+rect(1,1,1,h-1,0,'#ffffff40')
 const width=Array.from(name,s=>(/[ilI]/.test(s)?.32:/[MW]/.test(s)?.89:s===' '?.28:.58)*size).reduce((x,y)=>x+y,0)
 const pos=(w-width-22)/2
 if(typeof symbol==='number')g+=mark(symbol,pos+9,h/2+1,23)
 else g+=group(pos+9,h/2+1,rect(-10,-8.5,20,17,5,'#fff','#101018',1.5)+txt(0,4.6,symbol,13,'#15161e'))
 if(name)g+=txt(pos+22+width/2,h/2+size*.39+1,name,size,'#090a0e')+txt(pos+22+width/2,h/2+size*.39,name,size,'white')
 return group(x,240-h,g)
}
function bracket(x,y,w,h,r=12,thick=4) {
 const d='M0 '+r+'V4Q0 0 4 0H'+r
 return [[x,y,1,1],[x+w,y,-1,1],[x,y+h,1,-1],[x+w,y+h,-1,-1]].map(([a,b,s,t])=>
   group(a,b,path(d,'none','#995000',thick+1.8)+path(d,'none','#ffaa03',thick)+
     path(d,'none','#ffe54d',thick*.46),'scale('+s+' '+t+')')).join('')
}
const present=key=>!!faces[key]
module.exports={present,image,mark,stamp,word,bolt,defs,rail,key,bracket}
