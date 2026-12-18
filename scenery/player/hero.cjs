// Replace just the avatar sheets. Leave the bottom 96 event rows intact.
module.exports = ({make, fs}) => {
    const path = require('path')
    const base = path.join(process.env.NSMB_DUAL_OUT || path.resolve(__dirname, '../..'), 'scenery')
    function layer(name, y, height) {
        const image = fs.readFileSync(path.join(base, name + '.png')).toString('base64')
        return '<image x="0" y="' + y + '" width="256" height="' + height +
            '" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,' + image + '"/>'
    }
    const props = process.env.TWIN_MAP_PROPS === '1' ? layer(process.env.TWIN_MAP_ACTION==='1'?'events/ActionProps':'events/Props', 416, 96) : ''
    for (const actor of ['Mario', 'Luigi']) {
        const grips = process.env.TWIN_CLIMB === '1' ? layer('climb/' + actor, 0, 448) : ''
        make(actor === 'Mario' ? 'TwinWalk' : 'TwinLuigi', 256, 512,
             layer('hero/' + actor, 0, 416) + props + grips)
    }
}
