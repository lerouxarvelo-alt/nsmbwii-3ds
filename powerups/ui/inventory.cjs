// Convert the two stockItem HUD textures on the user's original Wii disc.
// Input is 4x4 tiled GX_TF_RGB5A3, output uses the same 8x8 Morton RGBA4
// layout as Gold's 64px Fire Flower and Mushroom reserve pictures.
const fs = require('fs'), path = require('path'), { createHash }=require('crypto')
const sources = {
  BoxPeng: ['im_penguin_02.tpl', '7103a8e505137f9bb07702cedad14b822cb25ed12bd6a9ffdeb1846632de6a6e'],
  BoxProp: ['im_propeller_02.tpl', 'b1ed70e1bbf095cd7addb65ba16ccd0154e9957fac690a5fffbfa8dc8da8c0a7']
}
const decode5 = n => ((n&31)<<3) | ((n&31)>>2)
const morton = n => (n&1) | ((n&2)<<1) | ((n&4)<<2)
const index = (x,y) => 2*(64*((y>>3)*8+(x>>3))+morton(x)+2*morton(y))

function decode(file, sha) {
  const src=fs.readFileSync(file)
  if(createHash('sha256').update(src).digest('hex')!==sha ||
    src.readUInt32BE(20)!==0x00400040 || src.readUInt32BE(24)!==5 ||
    src.readUInt32BE(28)!==64) throw new Error('Unrecognized stock texture '+file)
  const pixels=[]
  for (let y=0;y<64;y++) for(let x=0;x<64;x++) {
    const p=src.readUInt16BE(64+2*(16*((y>>2)*16+(x>>2))+4*(y&3)+(x&3)))
    pixels.push(p&0x8000
      ? [decode5(p>>10),decode5(p>>5),decode5(p),255]
      : [((p>>8)&15)*17,((p>>4)&15)*17,(p&15)*17,Math.round((p>>12)*255/7)])
  }
  return pixels
}

// The Wii inventory adds a black stroke to the outside of every object.
// Only follow the matte connected to the border. Interior black in eyes,
// mouth, joints and grooves is part of the item. Recover edge coverage
// from the color mixed with the matte. Gold supplies its own moving shadow.
function unmatte(pixels) {
  const hi = p => Math.max(p[0],p[1],p[2])
  const outside = new Uint8Array(4096), fringe = new Uint8Array(4096), q=[]
  function visit(i) {
    if(outside[i])return
    if(pixels[i][3] && hi(pixels[i])>25) {fringe[i]=1;return}
    outside[i]=1
    q.push(i)
  }
  function each(i,fn) {
    const x=i%64, y=i>>6
    if(x)fn(i-1)
    if(x<63)fn(i+1)
    if(y)fn(i-64)
    if(y<63)fn(i+64)
  }
  for(let i=0;i<64;i++){visit(i);visit(i+4032);visit(i*64);visit(i*64+63)}
  while(q.length)each(q.pop(),visit)
  return pixels.map((p,i)=>{
    if(outside[i])return [0,0,0,0]
    if(!fringe[i])return p
    const v=hi(p), values=[]
    for(let y=Math.max(0,(i>>6)-1);y<=Math.min(63,(i>>6)+1);y++)
      for(let x=Math.max(0,i%64-1);x<=Math.min(63,i%64+1);x++) {
        const j=y*64+x
        if(!outside[j] && !fringe[j])values.push(hi(pixels[j]))
      }
    const target=values.length ? values.reduce((a,b)=>a+b)/values.length : v
    const a=Math.min(1, v/Math.max(1,target))
    return [...p.slice(0,3).map(x=>Math.round(x/a)),Math.round(p[3]*a)]
  })
}

function encode(pixels) {
  const out=Buffer.alloc(8232)
  for(let i=0;i<4096;i++) {
    const [r,g,b,a]=pixels[i].map(n=>Math.round(n/17))
    if(a)out.writeUInt16LE((r<<12)|(g<<8)|(b<<4)|a,index(i%64,i>>6))
  }
  Buffer.from('434c494dfffe1400000002022820000001000000696d616710000000400040000800000000200000','hex').copy(out,8192)
  return out
}
// Preview and menu sprite use the quantized 3DS pixels to keep the menu,
// pouch and map in agreement. No image libraries are needed here.
function png(tile) {
  const z = require('zlib')
  function word(n){const v=Buffer.alloc(4);v.writeUInt32BE(n);return v}
  function chunk(name,data) {
    const body=Buffer.concat([Buffer.from(name),data])
    return Buffer.concat([word(data.length),body,word(z.crc32(body))])
  }
  const rows=Buffer.alloc(64*257)
  for(let y=0;y<64;y++)for(let x=0;x<64;x++) {
    const c=tile.readUInt16LE(index(x,y))
    for(let i=0;i<4;i++)rows[257*y+1+x*4+i]=((c>>(12-i*4))&15)*17
  }
  return Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),
      chunk('IHDR',Buffer.concat([word(64),word(64),Buffer.from([8,6,0,0,0])])),
      chunk('IDAT',z.deflateSync(rows)),chunk('IEND',Buffer.alloc(0))])
}
if(require.main===module) {
  const folder=process.argv[2]
  if(!folder)throw new Error('Pass the Inventory directory from your prepared Wii folder')
  for(const [name,[file,sha]] of Object.entries(sources)) {
    const dst=encode(unmatte(decode(path.join(folder,file),sha)))
    fs.writeFileSync(path.join(process.cwd(),name+'.bclim'),dst)
    fs.writeFileSync(path.join(process.cwd(),name+'.png'),png(dst))
    console.log(name,createHash('sha256').update(dst).digest('hex'))
  }
}
module.exports={png,index,encode,decode,unmatte,sources}
