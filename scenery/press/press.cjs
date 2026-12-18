'use strict'
const path=require('path')
module.exports=({make,fs})=>{
    const root=process.env.NSMB_DUAL_OUT||path.resolve(__dirname,'../..')
    const source=fs.readFileSync(path.join(root,'scenery','press','Press.png'))
    if(source.readUInt32BE(16)!==128||source.readUInt32BE(20)!==256)
        throw new Error('Incorrect World 3 switch sheet size')
    const image='<image width="128" height="256" xmlns:xlink="http://www.w3.org/1999/xlink" '+
        'xlink:href="data:image/png;base64,'+source.toString('base64')+'"/>'
    make('TwinPatch3',128,256,image)
}
