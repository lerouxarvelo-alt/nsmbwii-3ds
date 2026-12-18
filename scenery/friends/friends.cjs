'use strict'
const path = require('path')

// Board sprites sit outside the visible 320 x 240 portion of TwinBoard and
// in the blank 24-pixel gap between the digits and Star Coin on TwinNumbers.
module.exports = ({fs,make}, top=false) => {
    if (process.env.TWIN_FRIENDS!=='1') return {tags:'', help:''}
    const root = process.env.NSMB_DUAL_OUT || path.resolve(__dirname, '../..')
    function sprite(file,x,y,w,h) {
        const data = fs.readFileSync(path.join(root,'scenery','friends',file+'.png'))
        return '<image x="'+x+'" y="'+y+'" width="'+w+'" height="'+h+
            '" xmlns:xlink="http://www.w3.org/1999/xlink" xlink:href="data:image/png;base64,'+
            data.toString('base64')+'"/>'
    }
    if (top) {
        make('TwinEventGuest',128,128,sprite('Guest',0,0,128,128))
        make('TwinEventFriend',128,64,sprite('Friends',0,0,128,64))
        if (process.env.TWIN_HOUSE_EVENTS==='1')
            make('TwinEventHouses',128,64,sprite('World1Houses',0,0,128,64))
        return
    }
    return {
        tags:[1,2,3].map(i=>sprite('Gift'+i,1+16*(i-1),241,14,14)).join(''),
        help:sprite('Help',202,25,22,22)
    }
}
