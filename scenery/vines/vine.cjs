'use strict'
const path=require('path')
module.exports=({make,fs})=>{
    const root=process.env.NSMB_DUAL_OUT||path.resolve(__dirname,'../..')
    const source=fs.readFileSync(path.join(root,'scenery','vines','Atlas.png'))
    if(source.readUInt32BE(16)!==256||source.readUInt32BE(20)!==512)
        throw new Error('Incorrect World 5 vine sheet size')
    const image='<image width="256" height="512" xmlns:xlink="http://www.w3.org/1999/xlink" '+
        'xlink:href="data:image/png;base64,'+source.toString('base64')+'"/>'
    make('TwinEventVine',256,512,image)
}
