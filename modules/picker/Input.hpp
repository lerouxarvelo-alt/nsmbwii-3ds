#pragma once
namespace picker_ui {
// Rows are ordered exactly as in the generated 320x240 lower-screen texture.
inline int pick(int x,int y,bool penguin,bool propeller) {
    if(x<9||x>=183||y<115||y>=235)return 0;
    if(y<145)return x<96?(penguin?10:0):(propeller?11:0);
    return 1+(x>=67)+(x>=125)+3*((y>=175)+(y>=205));
}
inline bool button(int x,int y){return x>=30&&x<166&&y>=134&&y<170;}
struct State {
    bool open,down;
    int selected;
    unsigned age;
    void close(){open=false;selected=0;age=0;}
    void poll(bool enabled,bool held,int x,int y,bool penguin,bool propeller){
        const bool press=held&&!down;
        down=held;
        if(!enabled){close();return;}
        if(!press)return;
        if(!open){open=button(x,y);return;}
        open=false;
        selected=pick(x,y,penguin,propeller);
        age=0;
    }
    int consume(bool ready){
        if(!selected)return 0;
        if(++age>150){selected=0;return 0;}
        if(!ready)return 0;
        int result=selected;
        selected=0;
        return result;
    }
};
}
