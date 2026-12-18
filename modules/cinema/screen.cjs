// The standard board does not share memory with the movie layout.
const path=require('path')
module.exports=({make,fs,rect,grad,txt,circle,group})=>{
 const raw=fs.readFileSync(path.join(process.env.NSMB_DUAL_OUT,'opening','Logo.png'))
 const base='<defs>'+grad('levels','#1053a3','#087fd3','#11b9eb')+grad('gold','#fff9bc','#ffce08','#ec8500')+'</defs>'
 let scene=base+rect(0,0,320,240,0,'url(#levels)')
 for(let i=0;i<16;i++)scene+=group(160,119,'<path d="M0 0L-17 -241 L21 -241Z" fill="#e6f8ff" opacity=".07"/>','rotate('+(22.5*i)+')')
 const img='<image x="23" y="44" width="274" height="113" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,'+raw.toString('base64')+'"/>'
 scene+=img+rect(0,195,320,45,0,'#122746')+rect(0,195,320,2,0,'#c3f3ff')
 scene+=rect(33,173,254,8,4,'#073964','#cdedff',1.4)
 scene+=rect(109,207,50,21,10,'#f9fbff','#071528',2)+txt(134,221.5,'START',11,'#172d53')+txt(189,223,'Skip',15,'#fff')
 // Store the playhead under the image in the unused bottom rows.
 scene+=rect(33,245,254,6,3,'url(#gold)')
 make('WScenerySkip',320,256,scene)
 make('WSceneryFilm',512,256,rect(0,0,512,256,0,'#000'))
}
