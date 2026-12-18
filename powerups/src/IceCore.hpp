#pragma once

// Stage units are pixels. Boxes are anchored at bottom centre, Y points up.
// The game and native tests use the same deterministic rules.
namespace ice {
constexpr int maxBlocks = 6, maxShots = 2;
constexpr int lifetime=300, warning=60, hover=120;
constexpr float gravity=.1875f;
inline float absval(float a) { return a<0?-a:a; }
inline float maxf(float a,float b) { return a>b?a:b; }
inline float minf(float a,float b) { return a<b?a:b; }
inline float clamp(float x,float lo,float hi) { return minf(hi,maxf(lo,x)); }
struct Box {
    float x,y,r,h;
    float top() const { return y+h; }
    bool touches(const Box& b) const {
        return absval(x-b.x)<=r+b.r && top()>=b.y && y<=b.top();
    }
};
enum class Kind : unsigned char {
    Walk, Fly, Swim, Heavy, Immune, Rooted, Large, SpinyFish, Urchin, Bill,
    Quench, Fire, Attached, Stun, Geyser, Ghost, Swarm, Cruise
};
enum class Phase : unsigned char { Empty, Rest, Hover, Falling, Held, Sliding, Buoyant, Anchor, Sinking, Diving, Melting };
enum class End : unsigned char { Thaw, Smash, Lost };
enum class Tile : unsigned char { Air, Solid, Platform, Underside, Slab };
struct Target { int id; Kind kind; Box body; float vx=0,vy=0; };
struct Player {
    Box body;
    int facing;
    bool shoot,hold,pound,canGrab;
    float vx=0, vy=0;
    bool invincible=false,swim=false,air=false,shortForm=false,swimming=false;
    int idle=0;
    // Gold supplies this position on the frame the hand opens. Native
    // tests and paired spin shots use the facing-based release instead.
    bool handRelease=false;
    float releaseX=0,releaseY=0;
    bool fromHand(float x,float y,int dir) {
        const float ahead=(x-body.x)*dir, lift=y-body.y;
        if((dir!=1 && dir!=-1) || !(ahead>=4 && ahead<=26 && lift>=4 && lift<=36))return false;
        facing=dir; handRelease=true;releaseX=x;releaseY=y;
        return true;
    }
};
struct Shot {
    Box body;
    float dx,dy;
    int life;
    bool bounced;
    bool wet;
    int direction;
    // Only the release art eases away from a moving flipper. Retain
    // the same hit box, trajectory and collision timing for both suits.
    float handX=0,handY=0;
    float shift(int past=0) const {
        if(bounced || !wet)return 0;
        return clamp((life+past-119)*.2f,0,1);
    }
    // Clear the foreshortened flipper before the full glow opens.
    float castScale() const {
        if((handX || handY) && wet && !bounced && life>=123)
            return life==124?.64f:.85f;
        return 1.f;
    }
    // A short history follows the actual arc, including the first
    // bounce. Never reconstruct a trail below the floor from a new dy.
    struct Point {float x,y;bool wet;};
    Point path[4]={};
    unsigned count=0,head=0;
    const Point& past(unsigned ticks) const {return path[(head-ticks)&3u];}
    void remember() {
        if(life>=125)return;
        if(count<4)++count;
        path[head]={drawX(),drawY(),wet};
        head=(head+1)&3u;
    }
    float drawX() const {return body.x+handX*shift();}
    float drawY() const {return body.y+3+handY*shift();}
};
inline bool brief(Kind k) { return k==Kind::Heavy || k==Kind::Stun || k==Kind::Ghost || k==Kind::Cruise; }
inline bool fixed(Kind k) { return k==Kind::Rooted || k==Kind::Attached || k==Kind::Swarm || brief(k); }
inline bool temporary(Kind k) { return k==Kind::SpinyFish || k==Kind::Urchin; }
struct Block {
    Target enemy;
    Box body;
    Phase phase;
    int time,airTime;
    float dx,dy;
    float dropHeight,waterPush,waterDrift;
    bool ridden,crashOnFall,clearing,slowSink;
    unsigned bob;
    int dip;
    bool active() const { return phase!=Phase::Empty; }
    bool solid() const { return active() && !clearing && phase!=Phase::Held && phase!=Phase::Sinking && phase!=Phase::Melting; }
    bool canBreak() const {
        return phase!=Phase::Buoyant && phase!=Phase::Diving && phase!=Phase::Melting && !brief(enemy.kind);
    }
    float riderSpeed() const {
        const float area=body.r*2*body.h;
        return area<600?.3f:area<1536?.35f:area<3072?.425f:.8f;
    }
    bool liftable() const {
        const auto k=enemy.kind;
        return (phase==Phase::Rest || (phase==Phase::Hover && k==Kind::Bill)) &&
               !fixed(k) && k!=Kind::Large && k!=Kind::Urchin && body.r*2*body.h<1536;
    }
    bool cracking() const {
        if(phase==Phase::Held || phase==Phase::Diving || phase==Phase::Melting ||
           (phase==Phase::Buoyant && !temporary(enemy.kind))) return false;
        return (phase==Phase::Hover && airTime<=40) || time<=warning;
    }
};
// The animation clock and the carried actor share one state. The ice
// remains attached through the windup, then the pose finishes separately.
enum class Act : unsigned char { Lift, Wait, WaitL, WaitR, Walk, Throw, SwimThrow, Off };
struct Motion {
    Act action;
    bool active;
    bool startLift, startThrow, released;
    bool wet,air;
    int age,wind,dir;
    float frame,fromX,fromY,waterSpeed;
    bool floating;
    bool lifting() const {return active && action==Act::Lift;}
    bool locked() const {return lifting() && age<18;}
    bool throwing() const {return active && (action==Act::Throw || action==Act::SwimThrow);}
    int releaseAt() const {return wet?12:5;}
    void begin(const Player& p,const Box& ice) {
        *this={};active=startLift=true;action=Act::Lift;
        fromX=ice.x-p.body.x;fromY=ice.y-p.body.y;dir=p.facing;
    }
    // Chase the waterline with the Wii carry acceleration. Remember the
    // last result because the host already applies its own swim gravity.
    float buoyancy(float depth,float vy,bool blocked,bool paddle) {
        if(!floating || blocked || paddle || absval(vy-waterSpeed)>.25f)waterSpeed=vy;
        floating=true;
        if(absval(depth)<.2f && absval(waterSpeed)<.1f)return waterSpeed=0;
        const float target=depth>0?1.f:-1.5f;
        if(depth<=0 && waterSpeed>0)waterSpeed=maxf(0,waterSpeed-.1f);
        return waterSpeed+=clamp(target-waterSpeed,-.04296875f,.04296875f);
    }
    void advance(const Player& p) {
        startLift=startThrow=released=false;
        if(!active) return;
        if(throwing()) {
            ++wind; frame=float(wind);
            if(wind==releaseAt()) released=true;
            if(wind>=(wet?35:((absval(p.vx)>.05f||p.air)?20:30))) active=false;
            return;
        }
        ++age;
        if(!p.hold && age>18) {
            // A swimming player hands off the actor in SwimAction_Swim.
            // Only a throw that enters the common state has a windup.
            if(p.swimming) {
                dir=p.facing; startThrow=released=true; active=false;
                return;
            }
            wet=p.swim;
            action=wet?Act::SwimThrow:Act::Throw;
            dir=p.facing; wind=0; frame=0; startThrow=true;
            return;
        }
        if(action==Act::Lift && age<40 && !(age>18 && p.air && p.vy>1)) {
            frame=float(age);
            return;
        }
        float speed=absval(p.vx);
        air=p.air;
        Act next=(speed>.03f && !air)?Act::Walk:
                 p.idle<0?Act::WaitL:p.idle>0?Act::WaitR:Act::Wait;
        dir=p.facing;
        if(action!=next) {action=next;frame=0;}
        else {
            float length=next==Act::Walk?60:next==Act::Wait?318:160;
            float rate=next==Act::Walk ? (speed<=1.5f?maxf(2.f,speed*2.f):minf(4.f,speed*1.5f)) :
                       next==Act::Wait?1.f:1.2f;
            frame+=rate;if(frame>=length)frame-=length;
        }
    }
    void position(Box& ice,const Player& p) const {
        // Hand midpoint supplies X in the game adapter. The spin-lift
        // flag selects the player's height offset even during a windup.
        float reach=0,high=p.shortForm?16.f:28.f;
        if(lifting()) {
            float pull=minf(1,age*(1.f/8));
            reach=fromX*(1-pull);
            high=fromY+(high-fromY)*minf(1,age*(1.f/30));
        }
        ice.x=p.body.x+reach;
        ice.y=p.body.y+high;
    }
};
struct Sim {
    Motion motion;
    Block blocks[maxBlocks];
    Shot shots[maxShots];
    int delay;
    bool carrying() const {
        for(const auto& b:blocks) if(b.phase==Phase::Held) return true;
        return false;
    }
    static bool canPick(const Block& b,const Player& p) {
        if(!b.liftable() || !p.canGrab || !p.hold || p.pound) return false;
        return absval(p.body.x-b.body.x)<=p.body.r+b.body.r+3 &&
               p.body.y<b.body.top()-6 && p.body.top()>b.body.y;
    }
    bool wantsGrab(const Player& p) const {
        for(const auto& b:blocks) if(canPick(b,p))return true;
        return false;
    }
    bool busy() const {
        if(motion.active)return true;
        for(const auto& b:blocks) if(b.active()) return true;
        for(const auto& s:shots) if(s.life) return true;
        return delay>0;
    }
    // Test before the native animation starts. A shot waiting for the
    // next simulation tick already owns one of the two projectile slots.
    bool canWindUp(bool queued) const {
        if(motion.active || carrying()) return false;
        unsigned free=0;
        for(const auto& s:shots)if(!s.life)++free;
        return free>unsigned(queued);
    }
    bool fire(const Player& p) {
        if(delay || motion.active || carrying() || wantsGrab(p)) return false;
        for(auto& s:shots) if(!s.life) {
            const float x=p.handRelease?p.releaseX:p.body.x+p.facing*9.f;
            const float y=p.handRelease?p.releaseY-3.f:p.body.y+p.body.h*.55f;
            s={{x,y,3,6},
               p.facing*3.6f,-3.f,125,false,false,p.facing};
            delay=10;
            return true;
        }
        return false;
    }
    template<class World>
    bool freeze(World& w,const Target& t) {
        Kind k=t.kind;
        if(k==Kind::Immune) return false;
        for(const auto& b:blocks) if(b.active() && b.enemy.id==t.id) return false;
        if(k==Kind::Quench || k==Kind::Fire || k==Kind::Geyser) { w.defeat(t); return true; }
        for(int i=0;i<maxBlocks;++i) {
            Block& b=blocks[i];
            if(b.active()) continue;
            b={};
            b.enemy=t;
            b.body={t.body.x,t.body.y,maxf(8,t.body.r+1.5f),maxf(16,t.body.h+3)};
            b.phase=fixed(k)?Phase::Anchor:(k==Kind::Fly || k==Kind::Bill ?Phase::Hover:Phase::Rest);
            b.time=k==Kind::Heavy?14:(k==Kind::Stun || k==Kind::Cruise)?28:k==Kind::Ghost?40:
                   k==Kind::SpinyFish?150:k==Kind::Urchin?210:lifetime;
            b.airTime=hover;
            if(k==Kind::Cruise) { b.dx=t.vx; b.dy=t.vy; }
            float water=0;
            if(!fixed(k) && w.water(b.body,water) && b.body.y<water) {
                b.phase=Phase::Buoyant; b.dip=30;
            }
            if(!w.capture(i,b)) { b={};return false; }
            return true;
        }
        return false;
    }
    template<class World>
    void finish(World& w,int i,End reason) {
        if(!blocks[i].active()) return;
        Block old=blocks[i];
        if(old.phase==Phase::Held) motion={};
        blocks[i]={};
        w.release(i,old,reason);
    }
    template<class World>
    void clear(World& w) {
        for(int i=0;i<maxBlocks;++i) finish(w,i,End::Thaw);
        for(auto& s:shots) s={};
        delay=0;motion={};
    }
    template<class World>
    static bool wall(World& w,const Box& a,float dx) {
        float x=a.x+(dx<0?-a.r:a.r)+dx;
        return w.tile(x,a.y+1)==Tile::Solid || w.tile(x,a.top()-1)==Tile::Solid ||
               w.tile(x,a.y+a.h*.5f)==Tile::Solid;
    }
    template<class World>
    static bool ceiling(World& w,const Box& a,float dy) {
        for(int k=-1;k<=1;++k) {
            float x=a.x+k*(a.r-.75f);
            Tile t=w.tile(x,a.top()+dy);
            if(t==Tile::Solid || ((t==Tile::Underside || t==Tile::Slab) &&
               w.tile(x,a.top()-.01f)==Tile::Air))return true;
        }
        return false;
    }
    template<class World>
    static bool floorAt(World& w,const Box& a,float dy) {
        for(int k=-1;k<=1;++k) {
            float x=a.x+k*(a.r-.5f);
            Tile t=w.tile(x,a.y+dy);
            if(t==Tile::Solid || ((t==Tile::Platform || t==Tile::Slab) &&
               w.tile(x,a.y+.01f)==Tile::Air)) return true;
        }
        return false;
    }
    // Optional support for moving one-way floors. A world without this
    // adapter keeps the original tile-only path, including the host tests.
    template<class World>
    static auto carrier(World& w,Block& b,float dy,int) -> decltype(w.support(b,dy)) {
        return w.support(b,dy);
    }
    template<class World>
    static int carrier(World&,Block&,float,long) {return 0;}
    template<class World>
    static bool drop(World& w,Block& b) {
        const float fall=b.crashOnFall ? maxf(b.dy-1,-6) : maxf(b.dy-gravity,-4);
        int ride=carrier(w,b,fall,0);
        if(ride)return ride<0;
        if(b.phase==Phase::Rest && floorAt(w,b.body,-1)) {b.dy=0;return false;}
        b.dy=fall;
        for(float left=-b.dy;left>0;left-=1) {
            float step=minf(1,left);
            if(floorAt(w,b.body,-step)) {
                b.dy=0;
                if(b.crashOnFall && b.dropHeight-b.body.y>=23.5f) return true;
                b.crashOnFall=false;
                if(b.phase!=Phase::Sliding)b.phase=Phase::Rest;
                return false;
            }
            b.body.y-=step;
        }
        if(b.phase==Phase::Rest)b.phase=Phase::Falling;
        return false;
    }
    template<class World>
    void floatBlock(World& w,int i,float level,bool above,const Player& p) {
        auto& b=blocks[i];
        b.dx=0;
        b.crashOnFall=false;
        // Fresh ice dips, loses its downward speed, then rises. If the
        // ice rests on the seabed it can start rising straight away.
        if(b.dip>0) {
            b.dy=-.5f*float(b.dip--)/30;
            if(!floorAt(w,b.body,b.dy)) {b.body.y+=b.dy;return;}
            b.dip=0;
            b.dy=0;
        }
        if(above && (!b.ridden || (p.pound && b.waterPush==0)))
            b.waterDrift=p.pound?4.5f:.85f;
        b.ridden=above;
        b.waterPush=clamp(b.waterPush+b.waterDrift,0,13);
        b.waterDrift=b.waterDrift*.74f-b.waterPush*.075f;
        if(b.waterPush<=0 && b.waterDrift<0)b.waterDrift=0;
        const float target=level-b.body.h*.5f;
        float wave=0;
        if(absval(target-b.body.y)<1 || b.bob) {
            // One cycle takes about 102 frames. Begin at the waterline.
            unsigned q=(b.bob++ +26)%104;
            float f=(q<52?int(q):104-int(q))*(1.f/26.f)-1;
            wave=f*(2-absval(f))*5;
        }
        const float cap=temporary(b.enemy.kind)?.5f:.8f;
        float rise=b.bob?1.25f:clamp(b.dy+.06f,.06f,above?minf(cap,b.riderSpeed()):cap);
        b.dy=clamp(target+wave-b.waterPush-b.body.y,-4.5f,rise);
        // Yield before the rider is squeezed against low rock. Once the
        // rider leaves, the block is free to hit the ceiling on its own.
        if(above && b.dy>0 && ceiling(w,p.body,b.dy+2)) b.dy=-1;
        if(above && b.waterDrift>0) b.dy=minf(b.dy,-b.waterDrift);
        if(b.dy>0 && ceiling(w,b.body,b.dy)) {finish(w,i,End::Smash);return;}
        if(b.dy<0 && floorAt(w,b.body,b.dy)) b.dy=0;
        b.body.y+=b.dy;
    }
    template<class World>
    bool strike(World& w,int i) {
        auto& b=blocks[i];
        for(int j=0;j<maxBlocks;++j) if(j!=i && blocks[j].solid() && b.body.touches(blocks[j].body)) {
            if(blocks[j].canBreak()) finish(w,j,End::Smash);
            finish(w,i,End::Smash);return true;
        }
        Target t;
        if(!w.target(b.body,t))return false;
        const bool blocked=brief(t.kind) || t.kind==Kind::Immune;
        if(!blocked)w.defeat(t);
        if(blocked || b.phase==Phase::Held) {
            finish(w,i,End::Smash);return true;
        }
        return false;
    }
    template<class World>
    void stepBlock(World& w,int i,const Player& p) {
        auto& b=blocks[i];
        if(!b.active()) return;
        if(!w.live(i,b)) {finish(w,i,End::Lost);return;}
        if(b.phase==Phase::Melting) {
            if(--b.time<=0) {finish(w,i,End::Lost);return;}
            b.dx+=clamp(-b.dx,-.35f,.35f);
            b.dy+=clamp(-.33f-b.dy,-.75f,.75f);
            b.body.x+=b.dx; b.body.y+=b.dy;
            w.sync(i,b);
            return;
        }
        if(b.phase==Phase::Sinking) {
            // An Urchin sheds the ice and sinks before normal AI resumes.
            // A marked slow sink follows the floor instead of an elapsed timer.
            b.dy=b.slowSink?maxf(b.dy-.08f,-.8f):maxf(b.dy-.09f,-2.f);
            bool gone=b.slowSink?p.body.y-b.body.y>560:--b.time<=0;
            if(floorAt(w,b.body,b.dy) || gone || absval(p.body.x-b.body.x)>560) {
                finish(w,i,End::Thaw);return;
            }
            b.body.y+=b.dy;
            w.sync(i,b);
            return;
        }
        if(b.enemy.kind==Kind::Cruise) {
            // Huge Bills keep their trajectory under a temporary shell.
            b.body.x+=b.dx; b.body.y+=b.dy;
        }
        const bool aligned=absval(p.body.x-b.body.x)<p.body.r+b.body.r;
        // Don't insert a solid collider through the thrower's head.
        // Other actors and terrain still interact during the hand-off.
        if(b.clearing && (!aligned || b.phase==Phase::Buoyant || b.phase==Phase::Rest))b.clearing=false;
        const bool above=aligned && p.body.y>=b.body.top()-6 && p.body.y<=b.body.top()+3;
        const bool head=aligned && p.body.top()>=b.body.y-2 && p.body.top()<=b.body.y+5 && p.vy>0;
        if(b.solid() && b.canBreak() && ((above && p.pound) || head ||
           (p.invincible && p.body.touches(b.body)))) {finish(w,i,End::Smash);return;}
        if(!motion.active && canPick(b,p)) {
            b.phase=Phase::Held; b.dx=b.dy=0; b.time=lifetime;
            motion.begin(p,b.body);
        }
        if(b.phase==Phase::Held) {
            if(!p.canGrab || p.pound || (!motion.active && !motion.released)) {
                motion={};
                b.phase=Phase::Falling;b.dy=0;b.time=lifetime;b.clearing=true;
            } else {
                const float prev=b.body.y;
                // Release from the last attached position, before applying
                // the initial velocity. Never teleport in front of the player.
                if(!motion.released)motion.position(b.body,p);
                if((b.body.y>prev || motion.lifting()) && ceiling(w,b.body,0)) {
                    finish(w,i,End::Smash);return;
                }
                if(!motion.released) {
                    if(!motion.lifting() && (wall(w,b.body,.1f)||wall(w,b.body,-.1f))) {
                        finish(w,i,End::Smash);return;
                    }
                    if(!motion.lifting() && strike(w,i))return;
                    w.sync(i,b);
                    return;
                }
                b.phase=Phase::Sliding;
                b.clearing=true;
                b.time=lifetime;
                b.dx=motion.dir*maxf(1.f,3.f+motion.dir*p.vx*.75f);
                b.dy=-1.f;
                if(wall(w,b.body,motion.dir*.1f)) {finish(w,i,End::Smash);return;}
            }
        }
        float level=0;
        bool water=w.water(b.body,level);
        if(!fixed(b.enemy.kind) && w.hostileLiquid(b.body)) {
            b.phase=Phase::Melting; b.time=30; b.dy=minf(-.33f,b.dy*.25f);
            w.burst(b.body); w.sync(i,b); return;
        }
        if(water && !fixed(b.enemy.kind) && b.phase!=Phase::Buoyant && b.phase!=Phase::Diving) {
            if(b.phase==Phase::Sliding && b.body.y+.2f*b.body.h<level) {
                b.phase=Phase::Diving; b.bob=0; b.dip=0; b.dy*=.8f; b.crashOnFall=false;
                w.splash(b.body.x,level);
            } else if(b.phase!=Phase::Sliding && b.body.y<level) {
                b.phase=Phase::Buoyant; b.bob=0; b.dip=30;
            }
        }
        if((b.phase==Phase::Buoyant || b.phase==Phase::Diving) && !water) b.phase=Phase::Falling;
        if(b.phase==Phase::Diving) {
            // A thrown block skims ahead as it dives and slows to a stop.
            b.dy+=clamp(-b.dy*.085f,0,.5f);
            if(b.dy>-.25f || floorAt(w,b.body,b.dy)) b.dy=0;
            b.dx+=clamp(-b.dx,-.06f,.06f);
            if(wall(w,b.body,b.dx)) {finish(w,i,End::Smash);return;}
            b.body.x+=b.dx; b.body.y+=b.dy;
            // A thrown block retains its shell attack throughout the dive.
            if(strike(w,i))return;
            if(b.dy==0 && absval(b.dx)<.06f) {b.dx=0;b.phase=Phase::Buoyant;}
            w.sync(i,b);
            return;
        }
        if((b.phase!=Phase::Buoyant || temporary(b.enemy.kind)) && --b.time<=0) {
            if(b.phase==Phase::Buoyant && b.enemy.kind==Kind::Urchin) {
                b.phase=Phase::Sinking; b.time=145; b.dy=0;
                w.burst(b.body); w.sync(i,b); return;
            }
            finish(w,i,b.phase==Phase::Sliding?End::Smash:End::Thaw);
            return;
        }
        if(b.phase==Phase::Buoyant) {
            floatBlock(w,i,level,above,p);
            if(!b.active()) return;
        }
        if(b.phase==Phase::Hover && --b.airTime<=0) {
            b.phase=Phase::Falling;
            b.crashOnFall=true;
            b.dropHeight=b.body.y;
        }
        if(b.phase==Phase::Sliding) {
            const float goal=b.dx<0?-4.f:4.f;
            b.dx+=clamp(goal-b.dx,-.0625f,.0625f);
            if(wall(w,b.body,b.dx)) {finish(w,i,End::Smash);return;}
            b.body.x+=b.dx;
            if(strike(w,i))return;
        }
        if((b.phase==Phase::Falling || b.phase==Phase::Sliding || b.phase==Phase::Rest) && drop(w,b)) {
            finish(w,i,End::Smash);return;
        }
        if(absval(p.body.x-b.body.x)>560 || b.body.y<p.body.y-360) {
            finish(w,i,End::Lost);return;
        }
        w.sync(i,b);
    }
    // Optional live-geometry adapter. Called at the new X, before Y
    // advances. Negative = blocked, positive = positioned on a floor.
    template<class World>
    static auto shotContact(World& w,Shot& s,const Player& p,int)
        -> decltype(w.shotContact(s,p)) { return w.shotContact(s,p); }
    template<class World>
    static int shotContact(World&,Shot&,const Player&,long) { return 0; }
    template<class World>
    void stepShot(World& w,Shot& s,const Player& p) {
        if(!s.life) return;
        if(s.life==125 && p.handRelease) {
            // A fully extended glove can reach across the near edge of
            // a solid tile. Stop the shot on the player's side of it.
            const float gap=(s.body.x-p.body.x)*s.direction;
            for(float d=5.f;d<gap+3;d+=2.f) {
                float x=p.body.x+s.direction*d;
                if(w.tile(x,s.body.y+3)==Tile::Solid) {
                    s.body.x=x-3*s.direction;s.life=0;w.pop(s.body);return;
                }
            }
        }
        s.remember();
        if(!--s.life || wall(w,s.body,s.dx)) {s.life=0;w.pop(s.body);return;}
        s.body.x+=s.dx;
        s.dy=maxf(s.dy-(s.bounced?.15f:.4375f),s.bounced?-3.f:-4.f);
        const int contact=shotContact(w,s,p,0);
        if(contact<0) {s.life=0;w.pop(s.body);return;}
        if(contact>0 || (s.dy<0 && floorAt(w,s.body,s.dy))) {
            if(s.bounced) {s.life=0;w.pop(s.body);return;}
            // The first contact is the only bounce. Recover the contact
            // height instead of gaining a few extra pixels of clearance.
            if(!contact)for(int i=0;i<4 && !floorAt(w,s.body,-1);++i)s.body.y-=1;
            s.bounced=true;
            const float base=clamp(p.vx,-.75f,.75f);
            s.dx=3.f*s.direction+base*1.05f+.6f*(p.vx-base);
            s.dy=3.7f;
        } else if(s.dy>0 && ceiling(w,s.body,s.dy)) {
            s.life=0;w.pop(s.body);return;
        } else {
            s.body.y+=s.dy;
            if(s.bounced) s.dx+=clamp(1.5f*s.direction-s.dx,-.04f,.04f);
        }
        float level=0;
        if(w.hostileLiquid(s.body)) {s.life=0;w.pop(s.body);return;}
        bool nowWet=w.water(s.body,level) && s.body.y<level;
        if(nowWet && !s.wet && s.life<124) w.splash(s.body.x,level);
        s.wet=nowWet;
        // A narrow terrain sensor and a larger circular-looking hit envelope.
        Box hit={s.body.x,s.body.y-3,6,12};
        for(const auto& b:blocks) if(b.solid() && hit.touches(b.body)) {s.life=0;w.pop(s.body);return;}
        Target t;
        if(w.target(hit,t)) {s.life=0;freeze(w,t);w.burst(s.body);}
    }
    template<class World>
    void tick(World& w,const Player& p) {
        motion.advance(p);
        if(delay>0)--delay;
        if(p.shoot) fire(p);
        for(int i=0;i<maxBlocks;++i)stepBlock(w,i,p);
        for(auto& s:shots)stepShot(w,s,p);
    }
};
} // namespace ice
