// The local resources include the original credit portraits and coin.
const path=require('path')
module.exports=({title,make,group,rect,circle,grad,star,fs,txt})=>{
 const data=path.join(process.env.NSMB_DUAL_OUT,'credits')
 const icon=(id,x,y,w,h)=>'<image x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+'" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,'+fs.readFileSync(path.join(data,id+'.png')).toString('base64')+'"/>'
 const defs='<defs>'+grad('sky','#0871d2','#26adf2','#afe4fe')+grad('floor','#1c4d8d','#103369','#102c5d')+grad('btn','#fff3a6','#ffcd24','#fd9922')+'</defs>'
 let s=defs+rect(0,0,512,256,0,'url(#sky)')
 for(let i=-8;i<12;i++)s+=group(i*43,-45,rect(0,0,21,390,1,'#fff1'),'rotate(26)')
 s+=rect(0,183,320,57,0,'url(#floor)')+rect(0,183,320,2,0,'#f9f9ff')
 s+=title(90,29,'Staff Roll',22)+group(23,20,star)
 s+=rect(167,7,142,30,14,'#142e60','#d8ecff',1.4)+txt(180,27,'Best',14,'#fff','none',0,'start')+icon('coin',214,12,19,20)
 const shades=['#ed3737','#1db555','#ffb30b','#1571ea']
 const chars=['marioIcon','luijiIcon','kinopioIcon_Yellow','kinopioIcon_Blue']
 for(let i=0;i<4;i++){
  const x=12+(i%2)*152,y=47+Math.floor(i/2)*66
  s+=rect(x,y+4,144,57,16,'#154271')+rect(x,y,144,57,16,shades[i],'#fff',2.4)
  s+=circle(x+27,y+28,20,'#fff')+icon(chars[i],x+5,y+6,43,44)
  s+=rect(x+51,y+12,86,33,12,'#102d57')+icon('coin',x+54,y+18,17,21)
 }
 s+=rect(212,197,94,31,15,'url(#btn)','#fff',2)+title(259,218,'Skip',16,'#28201b','#fff0bd',1)
 s+=txt(14,207,'Jump into the letters',14.5,'#fff','none',0,'start')
 s+=txt(14,224,'to collect coins.',14.5,'#fff','none',0,'start')
 for(let i=0;i<10;i++){
   const x=329+18*i
   s+=rect(x,0,18,29,0,'#102d57')+title(x+9,21,String(i),17,'#fff','#102d57',1)
 }
 for(let i=0;i<2;i++){
   let x=326,y=38+64*i
   s+=rect(x,y,150,62,18,'#ffdf34','#fff8c5',2)
   s+=rect(x+3,y+3,144,56,16,'#624104')
   s+=i?title(x+75,y+37,'High score!',19,'#fff3a4'):title(x+75,y+37,'Your score',18)
 }
 s+=rect(329,176,50,21,10,'#173463')+txt(354,191,'1P',14,'white')
 s+=rect(329,199,50,21,10,'#623619')+txt(354,214,'Top',14,'#ffdf43')
 s+=rect(328,226,147,23,10,'#142e60')+txt(401,242,'New record!',15,'#ffdc54')
 make('WSceneryScores',512,256,s)
}
