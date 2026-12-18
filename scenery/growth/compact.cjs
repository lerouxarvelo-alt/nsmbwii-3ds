'use strict'

// Keep the top-screen sections of the UI verbatim. The bottom screen already
// has its own atlas. An ETC1A4 block occupies 16 bytes per 4 x 4 texels.
module.exports = ({fs}) => {
    const src = fs.readFileSync('TwinGlyph.bclim')
    const footer = src.subarray(-40)
    if (src.length !== 256 * 256 + 40 || footer.toString('ascii', 0, 4) !== 'CLIM' ||
        footer.readUInt16LE(28) !== 256 || footer.readUInt16LE(30) !== 256 ||
        footer.readUInt32LE(32) !== 11) throw Error('Expected the original 256 x 256 ETC1A4 map glyph sheet')
    const index = (x, y) => ((y >> 3) * 32 + (x >> 3)) * 64 + (y & 4) * 8 + (x & 4) * 4
    function sheet(height) {
        const out = Buffer.alloc(256 * height + 40)
        footer.copy(out, out.length - 40)
        out.writeUInt32LE(out.length, out.length - 28)
        out.writeUInt16LE(height, out.length - 10)
        out.writeUInt32LE(256 * height, out.length - 4)
        return out
    }
    function copy(out, x, y, width, height, dx, dy) {
        if ((x | y | width | height | dx | dy) & 3) throw Error('Unaligned ETC1A4 block')
        for (let j = 0; j < height; j += 4) for (let i = 0; i < width; i += 4) {
            const offset = index(x + i, y + j)
            const to = index(dx + i, dy + j)
            if (to + 16 > out.length - 40) throw Error('Map texture overflow')
            src.copy(out, to, offset, offset + 16)
        }
    }
    const main = sheet(128), marks = sheet(32)
    copy(main, 0, 0, 256, 24, 0, 0)       // Numerals
    copy(main, 0, 60, 256, 40, 0, 24)    // Course type
    copy(main, 0, 116, 256, 28, 0, 64)   // Stop markers, gold coin and buttons
    copy(main, 0, 176, 256, 36, 0, 92)    // HUD panels
    copy(main, 188, 144, 24, 20, 120, 64) // Empty coin slot occupies unused violet stop
    copy(marks, 0, 144, 256, 32, 0, 0)   // Shadow, warning, flags, enter button and sparks
    fs.writeFileSync('TwinGlyph.bclim', main)
    fs.writeFileSync('TwinMark.bclim', marks)
}
