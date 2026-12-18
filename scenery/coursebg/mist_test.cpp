#include "WiiMist.hpp"
#include <cassert>
#include <cmath>

using namespace wii_mist;

int main() {
    constexpr Site source{0x0101,0,0,540,300,210,128,7};
    Cluster a{}, b{};
    a.fill(source);
    b.fill(source);
    for(unsigned i=0;i<count;++i) {
        const Puff& p=a.puffs[i];
        const Puff& q=b.puffs[i];
        assert(p.x==q.x && p.y==q.y && p.phase==q.phase);
        assert(p.x>=540 && p.x<=750 && p.y>=-428 && p.y<=-300);
        assert(p.radius>=20 && p.radius<=50 && p.opacity==255);
        float u,v;
        p.corner(u,v);
        float r=std::sqrt(u*u+v*v)/p.radius;
        assert(r>=.849f && r<=1.151f);
    }

    Puff p=a.puffs[0];
    p.advance({p.x-80,p.y-10,0},true);
    assert(p.state==Puff::Rest && !p.dx);
    p.advance({p.x-80,p.y-10,1},true);
    float push=p.vx;
    assert(push>0 && p.state==Puff::Parting && p.opacity==238);
    p.advance({p.x+80,p.y-10,1},true);
    assert(p.vx==push && p.dx==push*2);
    for(int i=0;i<13;++i)p.advance({},false);
    assert(!p.opacity && p.state==Puff::Parting);
    for(int i=0;i<800;++i)p.advance({},false);
    assert(p.opacity==255 && p.state==Puff::Rest && !p.dx && !p.dy);
    p.advance({p.x,p.y-10,0},true);
    assert(p.state==Puff::Hidden && p.opacity==238 && !p.dx);
    for(int i=0;i<600;++i)p.advance({},false);
    assert(p.state==Puff::Returning && p.opacity==2);

    Field field{};
    Site sites[slots+1];
    for(unsigned i=0;i<=slots;++i) {
        sites[i]=source;
        sites[i].location+=i;
    }
    View screen{490,-250,800,-470};
    unsigned emitted=0;
    auto record=[&](const Puff&, unsigned index) {
        assert(index<3);
        ++emitted;
    };
    field.update(0x0101,0,0,screen,{},sites,1);
    assert(field.visible(screen,record)==75 && emitted==75);
    emitted=0;
    field.update(0x0101,0,0,screen,{},sites,slots+1);
    assert(field.visible(screen,record)==maxRendered && emitted==maxRendered);
    field.update(0x0101,1,0,screen,{},sites,slots+1);
    assert(field.visible(screen,record)==0);
    field.update(0x0101,0,0,screen,{},sites,slots+1);
    field.update(0x0101,0,0,{1024,-250,1234,-470},{},sites,slots+1);
    assert(field.visible(screen,record)==0);
    field.reset();
    assert(!field.frame && field.force==0 && !field.active[0].site);
}
