// Called by the optional map layout build. Only replace generated UI textures.
'use strict'
const path=require('path')
module.exports=({make,fs})=>{
    const root=process.env.NSMB_DUAL_OUT||path.resolve(__dirname,'../..')
    const dir=path.join(root,'scenery','routes')
    const data=JSON.parse(fs.readFileSync(path.join(dir,'routes.json'),'utf8'))
    if(data.mapProps!==(process.env.TWIN_MAP_PROPS==='1'))
        throw new Error('Rebuild route_art.py with the same TWIN_MAP_PROPS setting as the UI')
    function texture(name,file,w,h,div=1){
        const source=fs.readFileSync(path.join(dir,file+'.png'))
        if(source.readUInt32BE(16)!==w||source.readUInt32BE(20)!==h)
            throw new Error('Wrong route texture dimensions for '+file)
        w/=div;h/=div
        const image='<image width="'+w+'" height="'+h+'" xmlns:xlink="http://www.w3.org/1999/xlink" '+
          'xlink:href="data:image/png;base64,'+source.toString('base64')+'"/>'
        make(name,w,h,image)
    }
    if(process.env.TWIN_GRASSLAND==='1'){
        texture('WScenerySky','Base1Sky',1024,128)
        texture('TwinEventGuard','Lookout',256,128)
        texture('TwinEventBreeze','Base1Cloud',64,32)
    }
    texture('TwinEventPaths','W1Roads',512,128)
    for(const n of [1,2,3,6,7,8]){
        const world=data.worlds[n]
        if(!world||world.tracks.length>(n===8?9:4))throw new Error('Wrong route pane count for W'+n)
        // The emergency background is visible only if the detailed pages
        // could not be read. Reserve the saved 96 KiB for the moving skyline.
        const div=n===1&&process.env.TWIN_GRASSLAND==='1'?2:1
        texture('WScenery'+n,'Base'+n,world.width,world.height,div)
        texture('TwinEventRoute'+n,'Atlas'+n,...world.sheet)
    }
}
