// Run after route.cjs so the World 6 background contains empty pipe sockets.
'use strict'
const path = require('path')
module.exports = ({make, fs}) => {
    const root = process.env.NSMB_DUAL_OUT || path.resolve(__dirname, '../..')
    const base = path.join(root, 'scenery', 'growth')
    function texture(key, name, w, h) {
        const image = fs.readFileSync(path.join(base, name + '.png'))
        if (image.readUInt32BE(16) !== w || image.readUInt32BE(20) !== h)
            throw Error('Stale map animation sheet: ' + name)
        make(key, w, h, '<image width="' + w + '" height="' + h +
            '" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,' +
            image.toString('base64') + '"/>')
    }
    texture('WScenery6', 'Base6', 512, 1024)
    texture('TwinEventPipes', 'Pipes', 128, 64)
    texture('TwinEventStems', 'Stems', 128, 128)
}
