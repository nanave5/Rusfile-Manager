#pragma once
#include <cstdint>
#include <initializer_list>

// XInput button masks; kept independent of Qt/Windows for deterministic tests.
namespace pad {
constexpr uint16_t Up=0x0001, Down=0x0002, Left=0x0004, Right=0x0008;
constexpr uint16_t LB=0x0100, RB=0x0200, A=0x1000, B=0x2000, X=0x4000, Y=0x8000;
constexpr uint16_t Actions=LB|RB|A|B|X|Y;
inline uint16_t direction(uint16_t buttons,int x,int y) {
    const auto d=buttons&(Up|Down|Left|Right);
    if(d) { for(auto bit:{Up,Down,Left,Right}) if(d&bit)return bit; }
    const int ax=x<0?-x:x, ay=y<0?-y:y;
    if(ax<14000&&ay<14000)return 0;
    return ax>ay?(x>0?Right:Left):(y>0?Up:Down);
}
struct Event { uint16_t pressed=0, move=0; };
class Input {
    bool armed=false;
    uint16_t previous=0,lastDirection=0;
    int64_t nextRepeat=0;
public:
    void reset(){armed=false;previous=lastDirection=0;nextRepeat=0;}
    Event update(uint16_t buttons,int x,int y,int64_t now){
        const auto d=direction(buttons,x,y);
        const auto actions=uint16_t(buttons&Actions);
        if(!armed){if(!actions&&!d)armed=true;return {};}
        Event e; e.pressed=uint16_t(actions&~previous); previous=actions;
        if(d!=lastDirection){lastDirection=d;nextRepeat=now+330;e.move=d;}
        else if(d&&now>=nextRepeat){nextRepeat=now+115;e.move=d;}
        return e;
    }
};
inline bool selfTest(){
    Input p;
    if(p.update(A,0,0,0).pressed)return false; // held on focus must not activate
    p.update(0,0,0,1);
    if(p.update(A,0,0,2).pressed!=A||p.update(A,0,0,3).pressed)return false;
    if(p.update(0,0,0,4).pressed||p.update(B,0,0,5).pressed!=B)return false;
    if(p.update(0,0,20000,10).move!=Up||p.update(0,0,20000,339).move||p.update(0,0,20000,340).move!=Up)return false;
    if(p.update(0,-20000,0,341).move!=Left||p.update(0,9000,0,342).move)return false;
    p.reset();if(p.update(RB,0,0,343).pressed)return false;
    return true;
}
}
