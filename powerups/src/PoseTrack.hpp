#pragma once

// Each component stores its minimum and a slice of the frame's bitstream.
// A fixed stride allows arbitrary seeks, including the first tick of a blend.
// No decompression buffer, SD reads or heap allocations during play.
namespace poses {
struct Channel {
    short base;
    unsigned short range;  // upper five bits are width, low eleven are offset
    short read(const unsigned short* row) const {
        const unsigned width=range>>11;
        if(!width)return base;
        const unsigned offset=range&2047;
        auto* p=row+(offset>>4);
        // The encoder emits a final zero guard word for the last component.
        unsigned bits=unsigned(p[0]) | (unsigned(p[1])<<16);
        return short(int(base)+int((bits>>(offset&15))&((1u<<width)-1u)));
    }
};
static_assert(sizeof(Channel)==4,"Motion data requires 16-bit components");
struct Table {
    const Channel* columns;
    const unsigned short* words;
    int last;
    unsigned stride;
    const unsigned short* row(unsigned i) const {return words+i*stride;}
};
}
