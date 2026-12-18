const {fs,make}=require('./paint.cjs')
for(let n=1;n<=9;n++){
 const dir=(process.env.NSMB_DUAL_OUT||__dirname+'/..')+'/scenery/out/W'+n
 const {width:w,height:h}=JSON.parse(fs.readFileSync(dir+'.json','utf8'))
 const png=fs.readFileSync(dir+'.png')
 if(png.readUInt32BE(16)!==w||png.readUInt32BE(20)!==h)throw Error('Scenery/route size mismatch: '+n)
 const item='<rect width="100%" height="100%" fill="#82d3ff"/><image width="'+w+'" height="'+h+'" href="data:image/png;base64,'+png.toString('base64')+'"/>'
 make('WScenery'+n,w,h,item.replace(' href=', ' xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href='))
}
