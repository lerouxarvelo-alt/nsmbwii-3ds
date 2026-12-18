#pragma once

namespace wii_pipe {
constexpr unsigned marker=0xb1d0;

struct Definition {
    unsigned short level,x,anchor,first,second;
    unsigned char halfPixels,color,slot,down;
    float top(float height) const {
        if(!down)return height-anchor;
        const float maximum=first>second?first:second;
        return maximum-height-anchor;
    }
    float lip(float height) const {
        return (down?-height:height)-anchor;
    }
};
struct ModelInfo {
    const char* key;
    const char* path;
    unsigned bytes,vertices;
};

struct Motion {
    float height;
    bool reverse;
    // Wii USA 2 0x80063f80/0x80064030 initialize the body one tile
    // shorter than the whole pipe. Travel by (speed + 1) half-pixels
    // each frame, clamp at each end, reverse with no dwell.
    void start(const Definition& def) {
        height=def.first;
        reverse=false;
    }
    void advance(const Definition& def) {
        const float target=reverse?def.first:def.second;
        const float delta=def.halfPixels*.5f;
        if(height<target-delta)height+=delta;
        else if(height>target+delta)height-=delta;
        else {
            height=target;
            reverse=!reverse;
        }
    }
};
}
