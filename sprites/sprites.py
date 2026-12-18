"""Translate private Wii course sprites to native Gold course actors.

Coordinates in both formats are pixels, 16 per tile, positive y down.
The Wii uses 2 flag bytes plus one big-endian settings word. Gold's flag
semantics depend on the actor. Gold stores two LE words, movement separately.
Actor/setting references: Reggie-Next reggiedata/spritedata.xml and
CoinKiller coinkiller_data/spritedata.xml. IDs checked against CourseSpriteMgr
and settings/placement against the supplied original course archives.
"""
from collections import Counter
from math import sqrt, sin, cos, pi
from struct import pack, unpack_from
from itertools import groupby
import os

# A default Gold actor is appropriate here. New settings are added explicitly
# for types which cannot safely share the Wii settings.
BASIC = {
    20:135,21:138,24:158,25:232,26:233,47:77,48:76,54:104,60:159,
    61:229,65:183,66:167,67:182,68:181,69:171,70:168,71:170,72:169,
    73:175,74:176,75:177,76:178,80:32,94:31,95:33,100:8,101:29,
    104:16,111:95,112:96,118:110,119:111,120:34,130:99,131:228,
    134:140,145:227,146:244,148:106,158:82,161:1,176:26,177:113,
    180:3,193:240,196:83,200:137,259:69,269:184,276:73,277:75,
    278:70,386:27,388:227,395:200,452:72,
}
ALIASES = {
    102:29,170:136,195:33,197:56,198:135,199:135,230:175,232:136,
    233:194,238:228,240:99,263:175,264:175,271:137,272:32,303:135,
    352:33,369:158,414:33,425:16,476:29,
}
# Safe cosmetic omissions that should not acquire collision.
SCENERY={345,64,110,185,202,284,305,306,314,317,358,359,374,387,399,
         408,409,412,424,428,429,430,435,436,442,443,446,447,453,
         459,461,463,465,468,477,482}

MINIGAME={185,202,412,428,429,430,454}
CHAMBER={189,192,211,336,337,340,344,347,348,349,363,364,365,372,375,381,
         383,405,406,407,419,427,431,439,445,449,456,478,479,480,482}
UNSUPPORTED={206,284,307,313,399,442,443,474,477}

# Layout of the five lift_zen_kaiten models. Each tuple gives the first
# tile offset from the rotation pivot and the width and height in tiles.
# Gold checkered platforms have a minimum thickness of three tiles, so
# the short end stops on B and E extend one or two tiles farther inward.
ROTATING_FRAMES=(
    ((-7,-7,15,3),(5,-4,3,9),(-7,5,15,3)),
    ((-7,-7,15,3),(-7,-4,3,9),(5,-4,3,5),(-7,5,15,3)),
    ((4,-5,3,4),(-6,-1,13,3),(-6,2,3,4)),
    ((-1,-6,7,3),(-1,-3,3,7),(-5,4,7,3)),
    ((-7,-7,15,3),(-7,-4,3,3),(5,-4,3,3),
     (-7,5,15,3),(-7,2,3,3),(5,2,3,3)),
)

def sprite(t,x,y,zone=0,d=0,f=0,e=0,d2=0,m=0,layer=0,d3=0):
    return pack('<HHHBBIIBBBB4x', t, max(0,min(65535,round(x))),
                max(0,min(65535,round(y))),f,e,d,d2,zone,layer,m,d3)

def native_objects(b):
    for off in range(0,len(b)-15,16):
        yield unpack_from('<5H',b,off)

def new_object(i,x,y,w,h):
    return pack('<5H6x',i,x,y,w,h)

def records(b):
    for off in range(0,len(b)-15,16):
        yield unpack_from('>HHHBBIBB2x',b,off)

def prize(value):
    """Convert unsupported Wii rewards into the native Fire Flower family."""
    return 2 if value in (3,4,5,9,15) else value

class Convert:
    def __init__(self,stage,area,blocks,layers,ctx):
        self.stage,self.area=stage,area
        self.blocks=blocks
        self.entries=list(records(blocks[7]))
        self.pathids={blocks[12][i] for i in range(0,len(blocks[12]),8)}
        self.controllers={(t,z,(d&255) if t in (96,149) else
                           d>>24 if t==260 else (d>>4)&15):(x,y,b,d)
                         for t,x,y,a,b,d,z,l in self.entries if t in (96,149,159,260)}
        self.movement={}
        self.nextid=1
        self.hillrows=[]
        self.motion_rows=[]
        self.ctx=ctx
        self.zones={z['id']:z for z in ctx['zones']}
        if stage in ('05-05','07-06') and area==1 and 0 in self.zones:
            # The third Star Coin in 5-5 sits above the original camera
            # limit. Allow room to jump off a rising shell in 7-6 too.
            # Leave each lower boundary and all actor coordinates intact.
            z=self.zones[0]
            top=128 if stage=='05-05' else 240
            if z['y']>top:
                z['h']+=z['y']-top
                z['y']=top
        self.ent={e['id']:e for e in ctx['entrances']}
        self.objs=[]
        self.pipe_tiles=[]
        self.out=[]
        self.ball_coins=0
        self.motion_coins=Counter()
        self.counts=Counter()
        self.flight=0
        self.unhandled=Counter()
        self.adapted=Counter()
        self.decor=Counter()
        self.side=Counter()
        self.boss=Counter()
        self.surface=blocks[0][32:64].split(bytes(1))[0].decode('ascii')
        self.locations={blocks[10][i+8]:unpack_from('>4H',blocks[10],i)
                        for i in range(0,len(blocks[10]),12)}
        self.liquids=set()
        self.layers=ctx['native_layers']
        self.base=list(native_objects(self.layers.get(1,b'')))
        self.hills=[]
        self.original=layers

    def add(self,t,d=0,f=0,e=0,d2=0,m=0,x=None,y=None,layer=None,d3=0):
        self.out.append(sprite(t,self.x if x is None else x,self.y if y is None else y,
                               self.z,d,f,e,d2,m,self.layer if layer is None else layer,d3))
    def tile(self,i,x,y,w=1,h=1):
        if w>=1 and h>=1 and min(x,y)>=0:
            self.objs.append(new_object(i,x,y,w,h))
    def rolling(self,t,x,y,d,z):
        """Build the exposed arc as strips. Keep layer terrain in the valleys."""
        # Reggie-Next's auxiliary circle uses a top-centre anchor (x+8,y).
        radius=25 if t!=212 else (1+(d>>8&255),9,16,25,32,5,7,10)[(d>>20)&7]
        if not radius or radius>65:return
        cx=x/16+.5
        top=y/16
        zone=self.zones[z]
        floor=(zone['y']+zone['h']+15)//16
        left=zone['x']//16
        right=(zone['x']+zone['w'])//16
        mid=floor if t!=212 else min(floor,int(top+radius))
        # Use grass tiles only in stages with a compatible terrain group.
        grass=self.surface in ('Pa1_nohara','Pa1_koopa_out','Pa1_chika')
        def record(x0,w,h,slope=0):
            # slope +1 descends right. Keep the helper's bounds identical to
            # the collision object, in particular the flat strip near a pipe.
            speed=(1+min((d>>4)&15,5))*(1 if d&1 else -1)
            self.motion_rows.append((16*x0,16*(x0+w),16*h,slope,speed))
        heights={}
        for col in range(max(left,int(cx-radius)),min(right,int(cx+radius)+1)):
            u=col+.5-cx
            if abs(u)>=radius:continue
            ty=round(top+radius-sqrt(radius*radius-u*u))
            if ty>=mid:continue
            bot=mid
            # Stop at the original visible floor and leave existing pipes intact.
            for i,xx,yy,w,h in self.base:
                if xx<=col<xx+w and (i>=4096 or 75<=i<=82) and yy+h>ty:
                    if yy>=ty-1 or yy<=ty<yy+h:
                        bot=min(bot,yy)
            if bot>ty:heights[col]=(ty,bot)
        for _,grp in groupby(enumerate(heights),key=lambda p:(p[1]-p[0],heights[p[1]][0])):
            cols=[c for i,c in grp]
            top_=heights[cols[0]][0]
            bot=max(heights[c][1] for c in cols)
            start=cols[0]; w=len(cols)
            # Blend the arc to its surrounding floor. A Wii 4:1 slope is
            # two rows deep including its soil apron. Cover the old apron.
            if grass:
                direction=-1 if start+w/2<cx else 1
                cap=4 if w>=4 and self.surface=='Pa1_nohara' else (2 if w>=2 else 1)
                rise=top_>round(top)
                # The inner rim meets the next strip one tile higher.
                if rise and cap in (1,2,4):
                    shape={1:13,2:15,4:17}[cap]+int(direction>0)
                    sx=start+w-cap if direction<0 else start
                    self.hillrows.append(new_object(0x1000+shape,sx,top_-1,cap,2))
                    record(sx,cap,top_-1,direction)
                    if cap<w:
                        flat=start if direction<0 else start+cap
                        self.hillrows.append(new_object(0x1000,flat,top_,w-cap,1))
                        record(flat,w-cap,top_)
                else:
                    self.hillrows.append(new_object(0x1000,start,top_,w,1))
                    record(start,w,top_)
                # Hide the full apron of any background slope clipped by
                # the overlay, including its last-row grass on 2x3 pieces.
                self.hillrows.append(new_object(0x1001,start,top_+1,w,max(1,min(mid,bot+3)-top_)))
            else:
                self.tile(54,start,top_,w)
                record(start,w,top_)
        self.hills.append([t,x,y,d,z,radius,len(heights)])
        if t in (355,360):
            ent=self.ent.get((d>>8)&15)
            if ent is None:return
            px=round(cx-1)
            py=max(1,round(top)-1)
            ent.update(x=16*px,y=16*py,type=3,zone=z)
            self.pipe_tiles.append(new_object(75,px,py,2,3))

    def run(self):
        for t,x,y,a,b,d,z,l in self.entries:
            self.x,self.y,self.z,self.layer=x,y,z,l
            self.counts[t]+=1
            if z not in self.zones:
                if not self.zones:continue
                self.z=z=min(self.zones,key=lambda k:abs(x-self.zones[k]['x'])+abs(y-self.zones[k]['y']))
            if (t in (201,265,311) and os.getenv('TWIN_ICICLES')=='1' or
                t==475 and os.getenv('TWIN_FLOES')=='1' or
                t==166 and os.getenv('TWIN_ICE_SNAKE')=='1' or
                t==310 and os.getenv('TWIN_SIGNS')=='1' or
                t in (355,360) and os.getenv('TWIN_PIPE_HILLS')=='1'):
                self.adapted[t]+=1
            elif t==422:
                # daEnBlockHatenaPlayer defaults to contents 1 (one coin).
                # Floor half-tile origins to the same cell used by the guest
                # visit. Only the active rescue branch changes the contents.
                self.pipe_tiles.append(new_object(30,x//16,y//16,1,1))
                self.adapted[t]+=1
            elif t==386 and os.getenv('TWIN_POW_BLOCKS')=='1':
                import tilepacks
                if not self.surface:
                    self.surface='Pa1_nohara'
                    self.ctx['tilesets'][1]=tilepacks.NAMES[self.surface]
                self.tile(tilepacks.pow_id(self.surface),(x+7)//16,(y+7)//16)
                self.adapted[t]+=1
            elif t==424 and os.getenv('TWIN_PALMS')=='1':
                # The lift actor provides the room lifetime. Dedicated palm
                # collision and rendering replace its rectangular surface.
                index=sorted((xx,yy) for tt,xx,yy,*_ in self.entries if tt==424).index((x,y))
                if index>=32:raise ValueError('Too many palms in one area')
                self.add(145,3,d2=0x504d0000|(index<<4)|(d&7),x=x-24,y=y-56-16*(d&7))
                self.adapted[t]+=1
            elif t in (371,459,461,474) and os.getenv('TWIN_COIN_MOTION')=='1':
                # Linked orbit positions and conductor tracks come from
                # coin_assets. The editor's off-map staging strip is unused.
                self.adapted[t]+=1
            elif t==212 and os.getenv('TWIN_ROLLING_HILLS')=='1':
                # A continuous circular collision surface and the original
                # Wii mesh own the entire wheel, including its hidden arc.
                self.adapted[t]+=1
            elif t in (212,355,360):
                self.rolling(t,x,y,d,z)
                self.adapted[t]+=1
            elif self.actors(t,x,y,a,b,d,z) or self.motion(t,x,y,a,b,d,z) or self.reward(t,x,y,a,b,d,z) or self.special(t,x,y,a,b,d,z) or self.machinery(t,x,y,a,b,d,z):
                pass
            elif t==90 and self.stage=='02-04' and self.area==1:
                # The wind controller is rebuilt by storm_assets from this
                # source record. The optional extension owns its lifetime.
                self.adapted[t]+=1
            elif t==357:
                # The native mount extension owns berry contacts and models.
                # A regular coin at this position would collect twice.
                self.adapted[t]+=1
            elif t==146 and self.stage=='07-02':
                # Gold's chain anchor sits below its sprite origin.
                self.add(BASIC[t],y=y-32)
            elif t in BASIC:self.add(BASIC[t])
            elif t==230 and self.stage=='05-03' and self.area==1 and x==6952:
                # The replacement piranha is stationary. Leave the pipe
                # mouth clear and restore the missing two-tile foothold.
                self.add(ALIASES[t],x=6688,y=480)
                self.pipe_tiles.append(new_object(54,434,33,2,1))
                self.adapted[t]+=1
            elif t in ALIASES:
                self.add(ALIASES[t])
                self.adapted[t]+=1
            elif t in CHAMBER:self.boss[t]+=1
            elif t in MINIGAME:self.side[t]+=1
            elif t in UNSUPPORTED:self.unhandled[t]+=1
            elif t in SCENERY:self.decor[t]+=1
            else:self.unhandled[t]+=1
        if self.objs or self.pipe_tiles or self.hillrows:
            self.layers[1]=b''.join([*self.objs,self.layers.get(1,b'')[:len(self.base)*16],*self.hillrows,*self.pipe_tiles,b'\xff\xff'])
        self.ctx['stats']['sprites']=dict(total=len(self.entries),native=len(self.out),
               terrain_rows=len(self.objs)+len(self.pipe_tiles)+len(self.hillrows),hills=self.hills,
               adapted=dict(self.adapted),omitted=dict(self.unhandled),cosmetic=dict(self.decor),
               side_games=dict(self.side),boss_chambers=dict(self.boss))
        return self.out

    def link(self,key):
        # IDs for unrelated Wii systems overlap. Give each native mechanism
        # its own key, shared with precisely its children.
        if key not in self.movement:
            if self.nextid>255:raise ValueError('too many movement links')
            self.movement[key]=self.nextid
            self.nextid+=1
        return self.movement[key]

    def rot(self,z,i):
        for kind in (96,149):
            if (kind,z,i) in self.controllers:
                return self.link((kind,z,i))
        return 0

    def newpath(self,nodes,speed=1.0):
        # Append private native paths through the common Wii node converter.
        ident=next((i for i in range(1,256) if i not in self.pathids),None)
        if ident is None or len(nodes)<2:return None
        self.pathids.add(ident)
        self.blocks[12]+=pack('>BBHHH',ident,0,len(self.blocks[13])//16,len(nodes),0)
        self.blocks[13]+=b''.join(pack('>HHffh2x',max(0,int(xx)),max(0,int(yy)),speed,.08,0)
                                   for xx,yy in nodes)
        return ident

    def lift(self,nodes,width=8,speed=1.0,hold=False,auto=False):
        key=self.newpath(nodes,speed)
        if key is None:return False
        # The collision engine stores the width in a four-bit tile count.
        # A 17-tile visual lift has only a one-tile floor in USA Gold.
        self.add(320,(key<<4)|max(0,min(13,width-2)),d2=(int(auto)<<28)|(0x210000 if hold else 0x110000),x=nodes[0][0],y=nodes[0][1])
        return True

    def linked_rail(self,t,x,y,z):
        # Some Wii lines have a free fall between two rail objects. Gold's
        # plain rail lift keeps falling there. Stitch only the connected
        # stages that need a continuous ride, retaining the original bends.
        if self.area!=1:return False
        width,speed,hold=9,1.02,False
        if t==106 and self.stage=='04-20':
            width,speed=14,.90
            track=[(59,45),(88,45),(93,41),(109,41),(110,40),(116,40),
                   (117,41),(125,41),(129,37),(157,37),(159,41),(198,41),
                   (202,45),(251,45),(251,30),(280,30)]
        elif t==106 and self.stage=='07-03':
            track={
                160:[(160,34),(191,34),(191,37),(210,37),(210,40),(228,40)],
                381:[(381,32),(397,32),(397,35),(421,35),(421,38),(414,38),
                     (414,45),(427,45),(427,35),(435,35)],
                430:[(430,31),(461,31),(461,41),(483,41),(483,27),(501,27)],
            }.get(x//16)
        elif t==327 and self.stage=='08-38':
            width,speed=7,.85
            track={
                219:[(222,45),(233,45)],
                279:[(282,92),(293,92),(293,86)],
                308:[(311,93),(340,93)],
            }.get(x//16)
        elif t==333 and self.stage=='07-04':
            if os.getenv('TWIN_TILT_PLATFORMS')!='1':return False
            from rail_shapes import controlled_deck
            nodes=controlled_deck(x,y)
            if not self.lift(nodes,4,1,True):return False
            self.adapted[t]+=1
            return True
        else:return False
        if not track:return False
        if not self.lift([(i*16+8,j*16)for i,j in track],width,speed,hold):return False
        self.adapted[t]+=1
        return True

    def motion(self,t,x,y,a,b,d,z):
        add=self.add
        n4,n5,n6,n7,n8,n9,na,nb=((d>>i)&15 for i in (28,24,20,16,12,8,4,0))
        if t in (23,31):
            add(144 if t==23 else 145,d&0x11010f0f,b&127)
        elif t in (50,122):
            width=max(2,nb+1)
            if t==50:
                cx=x+8 if width%2 else x+16
                self.lift([(cx,y),(cx,y+128)],width,.8 if na&1 else 1.5,True)
            else:
                # The one-way platform waits until boarded. A distance
                # index of one means fourteen tiles, then multiples of
                # sixteen. Zero travels to the edge of the source zone.
                width=nb+2 if nb else 4
                if self.stage=='03-22' and self.area==1 and width==17:
                    # Gold's longest lift can lose contact on the first
                    # frame of ascent. Keep the same axis with 13 tiles.
                    width=13
                cx=x+8 if width%2 else x+16
                direction=min(4,n7&7)
                dx,dy=((0,-1),(0,1),(1,0),(-1,0),(1,1))[direction]
                distance=16*(14 if n6==1 else n6*16)
                if not distance:
                    zone=self.zones[z]
                    distance=max(16,zone['x']+zone['w']-cx-8*width)
                speed=(1.0,.5,.25,.25)[n5&3]
                start=y
                if (self.stage,self.area,x,y)==('03-22',1,640,4160):
                    # The lower tower lift is hidden under a solid shelf
                    # on Gold. Keep its destination and raise its starting
                    # surface one tile above the shelf so it can be ridden.
                    start=4096
                self.lift([(cx,start),(cx+distance*dx,y+distance*dy)],
                          width,speed,True)
            self.adapted[t]+=1
        elif t==51 and self.stage in ('01-02','02-04') and os.getenv('TWIN_BEAMS')=='1':
            # The room owns this one-way line and its original linked joints.
            self.adapted[t]+=1
        elif t in (51,133,135):
            add(150,x=x if t==51 else x-96,y=y-(8 if t==51 else 0))
            self.adapted[t]+=1
        elif t==56:
            stop=next((yy for tt,xx,yy,aa,bb,dd,zz,ll in self.entries if zz==z and tt==281 and yy<y),None)
            if stop is None:stop=self.zones[z]['y']+80
            cx=x+64
            self.lift([(cx,y-8),(cx,stop)],14,.64,True)
            self.adapted[t]+=1
        elif t==281:pass # paired end location used by the rising girder
        elif t==59:
            # 8-5's weight-controlled trolleys use special rail switches
            # which do not drive Gold rail actors. Follow the source bends
            # on contact. Stop at the checkpoint before beginning route 2.
            if x<1600:
                route=[(43,28),(101,28),(105,26),(128,26)]
            else:
                route=[(142,26),(163,26),(167,24),(176,24),(180,28),
                       (199,28),(201,27),(219,27),(220,26),(223,22),
                       (224,21),(226,21),(228,27),(240,27),
                       (242,26),(244,26)]
                # The 13-tile Gold lift must end before the red pipe
                # so the rider can drop to the ledge below the lip.
                # Preserve a landing under the sideways exit pipe.
                self.tile(54,250,28,5)
            # Match the two autoscroll legs so a rider cannot outrun
            # the camera in builds without the remote-control extension.
            self.lift([(i*16+8,j*16)for i,j in route],13,.375 if x<1600 else .4,True)
            self.adapted[t]+=1
        elif t==103:
            add(153,((n4&1)<<28)|((n7&3)<<16)|(nb&1),d2=na<<8)
        elif t==106:
            if self.linked_rail(t,x,y,z):return True
            add(146,d&0x10111000,b&127,d2=(min(n5,5)<<16)|(nb<<8))
        elif t==178:
            add(151,d&0x10000fff,b&127,d2=n8<<8)
        elif t==96:
            marker=0
            if os.getenv('TWIN_CRYSTALS')=='1' and (self.stage,self.area,z)==('01-02',2,0):
                marker=0xbf+(d&255)
            add(53,(d&0x1000)|marker,d2=(n7<<28)|(n4<<20)|(n6<<16),m=self.link((t,z,d&255)))
        elif t==149:
            add(54,d&0xff031300,b&127,d2=(n6&7)<<16,m=self.link((t,z,d&255)))
        elif t==159:
            if n6 not in self.pathids:return False
            add(188,d&0xfffb0f00,m=self.link((t,z,na)))
        elif t==260:
            add(166,((n7&3)<<16)|1,d2=(n8<<28)|(n9<<24)|(na<<20)|(((nb&3) or 4)<<16),
                m=self.link((t,z,d>>24)))
        elif t==253:
            m=self.rot(z,d&255)
            add(59,m=m) if m else add(55)
            if not m:self.adapted[t]+=1
        elif t in (255,256):
            m=self.rot(z,d&255)
            if m:add(100 if t==255 else 203,(((-n8 if n7&1 else n8)&15)<<12),
                     d2=prize(n9),m=m)
            else:self.block(t,n9,x,y)
        elif t==438:
            m=self.rot(z,d&255)
            if not m or n9>=len(ROTATING_FRAMES):return False
            for dx,dy,w,h in ROTATING_FRAMES[n9]:
                add(250,d2=((w-3)<<8)|(h-3),m=m,x=x+dx*16,y=y+dy*16)
            self.adapted[t]+=1
        elif t==361 and os.getenv('TWIN_CRYSTALS')=='1' and (self.stage,self.area,z)==('01-02',2,0):
            # Allocate the original link in order, even if its first child is a body.
            if not self.rot(z,d&255):return False
            self.adapted[t]+=1
        elif t in (346,361,362,366):
            m=self.rot(z,d&255)
            if t==361:w,h=((12,10),(16,10),(21,6),(21,6))[n9&3]
            elif t==366:w=h=15 if n9&1 else 5
            elif t==346:
                w,h=(5,7,9,9)[n9&3],3
                x-=8*(w-1)
            else:w,h=n8+1,n9+1
            # Gold stalls loading 7-1 A2 when the six moving pipes add
            # another shape to the rotating platform model cache. Reuse
            # the existing 3×3 here, keeping the walkable top at y=368.
            if t==362 and self.stage=='07-01' and self.area==2 and (x,y)==(4760,368):
                w=h=3
            if m:
                # A native rotated platform ranges from 3 to 18 tiles.
                # Split wide shapes into adjacent pieces sharing the same pivot.
                for off in range(0,w,12):
                    width=min(12,w-off)
                    if width<3:off-=3-width;width=3
                    add(250,d2=((width-3)<<8)|max(0,min(15,h-3)),m=m,x=x+off*16,y=y)
            else:self.tile(54,x//16,y//16,w)
            self.adapted[t]+=1
        elif t==274:
            # Gears which carried no rotation tag on Wii provide their own
            # angular velocity. Their origin is at the hub, unlike platforms.
            i=d&255
            m=self.rot(z,i) if i else 0
            if not m:
                m=self.link(('gear',z,x,y))
                add(54,(d&0x1000)|0x10000,d2=(n6&7)<<16,m=m)
            width=17 if n9&1 else 11
            # Crossed arms leave usable teeth and approximate a rim without
            # sweeping the full diagonal of a solid square through the walls.
            for w,h in ((width,width-6),(width-6,width)):
                add(250,d2=((w-3)<<8)|(h-3),m=m,x=x-8*(w-1),y=y-8*(h-1))
            self.adapted[t]+=1
        elif t in (354,356):
            f=b&127
            if t==354:
                c=self.controllers.get((260,z,d>>24))
                if not c:return False
                _,_,f,ctl=c
                di=(ctl>>16)&3;start=(ctl>>12)&15;end=(ctl>>8)&15
                distance=(ctl>>4)&15;speed=ctl&3
            else:
                di=n5&11;start=n6;end=n7;distance=n8;speed=n9&3
            v=(di<<24)|((2<<28)|distance if f else 0)
            v2=(start<<28)|(end<<24)|(distance<<20)|(speed<<16)|(nb<<8)|na
            add(189,v,f&127,d2=v2)
        elif t==441:
            if os.getenv('TWIN_CAPS')=='1' and (self.stage,self.area,z)==('01-05',1,0):
                if os.getenv('TWIN_BOLT_MUSHROOMS')!='1' or os.getenv('TWIN_FLORA')!='1':
                    raise ValueError('Stationary caps require bolt mushrooms and flora')
                self.adapted[t]+=1
                return True
            width=min(18,(nb+2)*(2 if na&1 else 1))
            add(124,(min(15,max(0,(self.zones[z]['y']+self.zones[z]['h']-y)//16-5))<<28)|
                    (max(width-3,0)<<12),x=x+(8 if na&1 else 0))
            self.adapted[t]+=1
        elif t==228:add(121,d&0x11f)
        elif t==231:add(124,((n7&4)<<26)|((n7&3)<<16)|(d&0xffff))
        elif t in (172,382):
            if os.getenv('TWIN_BOLT_MUSHROOMS')=='1':
                if os.getenv('TWIN_COIN_MOTION')!='1':
                    raise ValueError('Bolt mushrooms require linked coin motion')
                self.adapted[t]+=1
                return True
            add(120,((min(15,(d>>8)&255))<<8)|0x37)
            self.adapted[t]+=1
        elif t in (396,397):
            add(148 if t==396 else 248,((n6&3)<<20)|(n8<<12)|((2 if n9&1 else 0)<<8)|
                (na<<4)|nb,d2=(min(n7,3)<<16))
            self.adapted[t]+=1
        elif t==166:
            if na not in self.pathids:return False
            add(217,((1 if n9>1 else 0)<<20)|(d&0xff000)|(na<<4)|max(0,nb-3),
                d2=(min(n4,3)<<28)|0x10000)
        elif t==91:
            if nb not in self.pathids:return False
            control=d&0xff33ff0f
            # Gold shows 192 vertical stage pixels. Let the camera follow
            # low rides and upper jumps as the source auto-scroll advances.
            # These authored endpoints leave the exit beyond the edge of
            # Gold's viewport. Release the horizontal lock at the last node.
            if self.stage in ('05-05','07-06','09-08'):
                control=(control&~0x330000)|0x100000
            add(0,control,b&127,a&127)
        elif t==214:
            ctl=self.controllers.get((159,z,na))
            if not ctl:return False
            data=ctl[-1];path=(data>>20)&15
            if path not in self.pathids:return False
            add(152,((data>>24)<<12)|(path<<4)|6,d2=0x10100000)
            self.adapted[t]+=1
        elif t==475:
            if n6 not in self.pathids:return False
            if self.stage=='03-04' and self.area==1 and n6==1:
                # Gold's replacement platform is just 16 pixels thick.
                # Recover from a missed landing without a Propeller Suit.
                self.tile(54,42,31,3)
            w=(3,4,5,4,5,7,14,11,2,3,6,2,3,4,4,4)[nb]
            add(320,((d>>24)<<12)|(n6<<4)|max(0,w-2),d2=0x10100000|((n7&1)<<24))
            self.adapted[t]+=1
        elif t==78:
            add(123,16,d2=(n8&1)<<8)
            self.adapted[t]+=1
        elif t==129:add(154)
        else:return False
        return True

    def block(self,t,value,x,y):
        # Stationary rewards become native Pa0 objects, so Gold owns
        # small/large item choice, hits, vine extension and persistence.
        # An offset question block above the 1-4 bonus outlet is centered
        # between grid cells. Keep its exact coordinates using a native
        # angle block with no controller, as in the Gold 2-16 brick row.
        if t==207 and (self.stage,self.area)==('01-04',2) and (x|y)&15:
            self.add(100,d2=prize(value),x=x,y=y)
            if value in (4,5,15):
                self.ctx.setdefault('sprite_rewards',[]).append(
                    dict(id=t,x=x,y=y,reward=value,actor=100))
            self.adapted[t]+=1
            return
        if value in (4,5,9,15):
            self.ctx.setdefault('sprite_rewards',[]).append(
                dict(id=t,x=(x+8)//16,y=(y+8)//16,reward=value))
        value=prize(value)
        if t in (209,256,403):
            i={0:16,1:17,2:20,6:23,7:24,8:24,10:18,11:26,12:27,13:40,14:20}.get(value,16)
        elif t in (221,416):
            i={0:5,1:5,2:6,6:10,7:7,8:7,10:5,11:8,12:9,13:40,14:6}.get(value,5)
        else:
            # Value 14 gives small players a Mushroom and a coin otherwise.
            # Gold question block 31 uses content 7, independently of Fire (32).
            i={0:41,1:30,2:32,6:35,7:37,8:38,10:18,11:26,12:39,13:40,14:31}.get(value,30)
        self.pipe_tiles.append(new_object(i,(x+8)//16,(y+8)//16,1,1))
        self.adapted[t]+=1

    def reward(self,t,x,y,a,b,d,z):
        add=self.add
        if t in (402,403) and os.getenv('TWIN_RAIL_BLOCKS')=='1':
            if __package__:
                from . import rail_blocks
            else:
                import rail_blocks
            if rail_blocks.add(self,t,x,y,d,z,prize(d&15)):
                return True
        if t in (147,207,209,221,402,403,433):
            kind={0:159,1:260}.get((d>>20)&15)
            key=kind,z,d>>24
            if kind and key in self.controllers and t in (147,207,209):
                if kind!=159 or (self.controllers[key][3]>>20)&15 in self.pathids:
                    add({147:60,207:101,209:204}[t],d2=0 if t==147 else prize(d&15),m=self.link(key))
                    return True
            if t==147:
                if os.getenv('TWIN_COIN_MOTION')=='1' and (d>>20)&15 in (4,6,7,8):
                    # Match the original per-zone sequence before Gold sorts
                    # these native coins to stream with the course camera.
                    add(55,d2=0x574d0000|(z<<8)|self.motion_coins[z])
                    self.motion_coins[z]+=1
                elif self.stage=='07-02' and (d>>20)&15==3:
                    # The optional runtime moves each coin with its own
                    # water volume. Stock coins ignore this extra word.
                    add(55,d2=0x57430000|self.ball_coins)
                    self.ball_coins+=1
                else:add(55)
                if (d>>20)&15:self.adapted[t]+=1
            else:self.block(t,d&15,x,y)
        elif t==237:
            self.pipe_tiles.append(new_object(14,(x+8)//16,(y+8)//16,1,1))
        elif t==416:self.block(t,11,x,y)
        elif t==371:
            # The Wii editor displays these in a staging strip away from the
            # hill. Derive positions from their actual orbit, never from x/y.
            parent=next(((xx,yy,dd) for tt,xx,yy,_,_,dd,zz,_ in self.entries if
                          tt==212 and zz==z and dd>>24==d&255),None)
            if parent:
                xx,yy,hd=parent
                r=(1+(hd>>8&255),9,16,25,32,5,7,10)[(hd>>20)&7]*16
                theta=((d>>8)&255)*pi/128
                rad=r+24+16*((d>>16)&15)
                xx=round(xx+sin(theta)*rad)
                yy=round(yy+r-cos(theta)*rad)
                zone=self.zones[z]
                if zone['y']<=yy<zone['y']+zone['h']-12:
                    add(55,x=xx,y=yy)
            else:add(55)
            self.adapted[t]+=1
        elif t==197:
            # The shell owns its rewards. No separate item may spawn while
            # the shell is closed, or before a player enters the mouth.
            if os.getenv('TWIN_CLAMPY')!='1':return False
            self.adapted[t]+=1
        else:return False
        return True

    def actors(self,t,x,y,a,b,d,z):
        add=self.add
        n4,n5,n6,n7,n8,n9,na,nb=((d>>i)&15 for i in (28,24,20,16,12,8,4,0))
        if self.stage=='01-04' and os.getenv('TWIN_SEA_ENEMIES')=='1':
            # The Wii sizes share the same model and state machine, including
            # side-to-side patrols. All four children spawn together. Their own
            # runtime rolls determine the formation, size and swim speed.
            if t in (115,334):
                kind=nb if nb in (0,1,3,7,8) else 0
                add(194,((d>>31)<<28)|(d&0xf3000)|kind,d2=0x59000000|int(t==334))
                return True
            if t==335:
                group=self.adapted[t]
                if group>=16:raise ValueError('Too many fish schools')
                for child in range(4):
                    tag=0x59400000|(group<<18)|(child<<16)|(d&0xffff)
                    add(194,(d>>31)<<28,d2=tag)
                self.adapted[t]+=1
                return True
            if t==395:
                # The Wii low-bit patrol starts the native tethered state,
                # which starts pursuit only inside a 96-pixel radius.
                facing=1 if d>>31 else 2
                add(200,(facing<<28)|(d&0xf3000)|int(not nb),b&127)
                return True
            if t==193:
                mode=(nb&1) if na else 2
                travel=max(0,2*na-1)
                if travel>15:raise ValueError('Unizo path too long')
                # Use the full-size unizo resource. Its editor anchor is
                # one half-tile farther from the center than the Wii anchor.
                add(240,(mode<<20)|(travel<<16)|((1-(n9&1))<<8)|1,
                    d2=0x59c00000|(d&0xfff),x=x-8,y=y-8)
                return True
        if t in (20,21):add(BASIC[t],d&0x10000)
        elif t in (24,25):add(BASIC[t],d&0x100003)
        elif t in (47,48):add(BASIC[t],d&2)
        elif t in (60,104):add(BASIC[t],d&0x31)
        elif t in (61,131,73,74,75,76,95,111,112,158):add(BASIC[t],d&1)
        elif t==100:add(8,n9&1)
        elif t in (125,126):add(t+38,d&1)
        elif t==161:
            # Both games use a 96 px jet at setting 0. A thawed Urchin
            # can plug the mouth. Keep the short bypass for builds that
            # lack the Wii release and landing behavior.
            short=((self.stage,self.area,x,y)==('01-04',2,4448,480)
                   and os.getenv('TWIN_SEA_ENEMIES')!='1')
            add(1,(0x30 if short else 0)|(nb&3),b&127)
        elif t==46:add(35,nb)
        elif t==62:add(78,(d&0x10101f),d2=(n9&1)<<16)
        elif t in (63,98):add(234 if t==63 else 236,d&0x1033)
        elif t==92:add(115,d&0x0f0703f1)
        elif t==93:add(117,d&0xff070301,x=x-32,y=y-64)
        elif t==99:add(68,d&0x10013)
        elif t==105:
            # Preserve the original segment count for the native Pokey bridge.
            tag=0x504b0000|(nb&7) if os.getenv('TWIN_POKEY')=='1' else 0
            add(213,max(0,(nb&7)-1),d2=tag)
        elif t==124:add(105,d&0x0100ff00)
        elif t==136:add(116,d&0x1ff7ffff)
        elif t==154:add(90,d&0xffff)
        elif t==175:add(24,((n9&1)<<16)|((na&3)<<4)|(n8&3),d2=prize(nb))
        elif t==181:add(198,d&0xff000)
        elif t in (193,194):
            mode=(nb&1) if na else 2
            add(240,(mode<<20)|(min(15,na*2)<<16)|((n9&1)<<8)|int(t==194))
        elif t==196:add(83,((1-(na&1))<<4)|nb)
        elif t==227:add(66,nb if nb<7 else 4)
        elif t==388 and self.stage=='02-02' and self.area==1 and x in (8004,8027):
            # Gold barrels take two cells. Keep a clear strip by the mini pipe.
            add(227,x=7960 if x==8004 else 7992)
        elif t==395:add(200,((n4>>3)<<28)|(d&0xf0000)|(nb&3),b&127)
        elif t==293:add(112,(14<<8)|nb,d2=int(nb==0))
        elif t==343:add(51,d&0x0171)
        elif t==309:add((4,6,7,5)[nb&3])
        elif t==335:
            # A school has no single Gold actor. Preserve the formation
            # through matched positions, ranges, sizes and initial headings.
            loc=[(0,0),(-32,0),(32,0),(0,-26),(0,26)]
            if nb==1:loc=[(-64+i*32,0) for i in range(5)]
            if nb==2:loc=[(0,-48+i*24) for i in range(5)]
            for j,(dx,dy) in enumerate(loc):
                add(195 if j<n8 else 194,((n4>>3)<<28)|((na&1)<<12),x=x+dx,y=y+dy)
            self.adapted[t]+=1
        elif t==338:
            add(115,((n6&3)<<8)|(max(na,nb)<<4))
            self.adapted[t]+=1
        elif t in (298,299,300,301):
            if t==299 and n8 in (1,2):
                add(215,((n7 or 2)<<16)|((n9&1)<<8)|(nb&1))
            else:
                add(115,((1 if nb&1 else 2)<<8)|((na&1)<<28))
            self.adapted[t]+=1
        elif t==323:
            add(230,(min(15,n5)<<20)|(n7<<16)|(min(na,2)<<4)|(nb&1))
            self.adapted[t]+=1
        elif t in (162,163,248,249):
            add({162:156,163:157,248:161,249:160}[t],d&0x13001fff)
        elif t==203:
            add(251,({0:0,2:1,6:6,7:7,15:11}.get(nb,2)<<28),
                0 if n9 else b&127)
            self.adapted[t]+=1
        elif t==235 and self.stage=='05-05':
            # Leave a short moving platform here in the stock fallback.
            # With flying lifts active, this position starts a ray group.
            add(144,0x605,d2=0x57460000|self.flight)
            self.flight+=1
            self.adapted[t]+=1
        elif t in (217,258,384,270,418,326):
            add({217:113,258:194,384:158,270:184,418:119,326:119}[t])
            self.adapted[t]+=1
        elif t==215:
            for dy in range(max(1,min(n7,4))):add(118,1,y=y+dy*32)
            self.adapted[t]+=1
        elif t==434:add(294,0)
        elif t==432:add(296)
        elif t==464:add(209 if nb&1 else 239,0xb054)
        elif t==186:
            # Secret passage to small-character pickups.
            self.tile(74,x//16,y//16)
            self.adapted[t]+=1
        elif t in (201,342):
            if t==342 and nb&1:
                # Frozen Munchers function as ground until defrosted.
                self.tile(53,x//16,y//16)
            else:self.tile(68 if t==201 else 67,x//16,y//16,1,1+int(t==201 and nb&1))
            self.adapted[t]+=1
        elif t in (265,311):
            if not n4:
                if t==311:add(76,x=x-8,y=y+16)
                else:add(233)
            self.adapted[t]+=1
        elif t in (339,353,377,378):
            moving=t in (339,353)
            up=t in (339,377)
            color=(n7 if moving else na)&3
            height=2+(min(na,nb) if moving else nb)
            top=(y//16)+1-height if up else y//16
            self.pipe_tiles.append(new_object(75+color*2+int(not up),x//16,max(0,top),2,height))
            self.adapted[t]+=1
        elif t==385:
            # Single-size Wii cubes become slippery, liftable layer-1 units.
            # Keep the old moving box fallback for third-party packs.
            import tilepacks
            if self.stage=='06-01' and self.area==2 and not self.surface:
                # The Wii bonus room stores all four cubes as free actors
                # and uses no slot 1 scenery. Give them a collision atlas.
                self.surface='Pa1_setsugen'
                self.ctx['tilesets'][1]=tilepacks.NAMES[self.surface]
            if not d and hasattr(tilepacks,'ice_cube_id') and self.surface:
                self.tile(tilepacks.ice_cube_id(self.surface),x//16,y//16)
            else:add(114)
            self.adapted[t]+=1
        elif t in (289,280):
            if t==280:
                # Wii giant ice cubes are 64px. Empty ones carry the initial
                # spawn. The second half needs breakable walls for Bob-ombs.
                if nb in (1,2):
                    self.tile(16,x//16,y//16,4,4)
                    add(29 if nb==1 else 234,x=x+24,y=y-24)
                else:
                    import tilepacks
                    if hasattr(tilepacks,'ice_id') and self.surface:
                        self.tile(tilepacks.ice_id(self.surface),x//16,y//16,4,4)
                    else:
                        self.tile(0x1000,x//16,y//16,4,1)
                        self.tile(0x1001,x//16,y//16+1,4,3)
            else:
                w=2+2*(na&1);h=2+(na&2)
                # A movable Wii crate sits directly over the final airship
                # transfer. Preserve its right half and clear the 2-tile mouth.
                if self.stage=='08-38' and self.area==1 and x==412*16 and y==89*16:
                    x+=32;w-=2
                self.tile(53 if n9&1 else 16,x//16,y//16,w,h)
                if nb and not (n9&1):self.block(209,nb,x,y)
            self.adapted[t]+=1
        elif t==223:add(21,(nb&1)<<8)
        elif t==268:
            add(35,1+(n9&3),y=y-(8 if nb&1 else 0))
            self.adapted[t]+=1
        elif t in (224,291,292):
            if t==224:
                width=9;span=10
                if n9&1:x-=152
            else:
                width=3 if t==291 else 6
                span=5
                # Wii starts the entire flock when the zone opens. Gold
                # spawns near the camera. Move each spawn to the point at
                # which the leftward flight meets the 0.5px autoscroll.
                if self.stage=='07-06' and na&1:
                    x=round((2*x+n9*836)/(2+n9))
                x-=(width-1)*8
            add(144,(int((na&1) if t!=224 else (n9&1))<<16)|(span<<8)|(width-1),
                x=x,y=y-(48 if t==292 else 8),d2=0x57460000|self.flight)
            self.flight+=1
            self.adapted[t]+=1
        elif t==229:
            # The high marker and original floor depth are consumed only
            # by the optional geyser extension. Gold lift 145 ignores d2.
            index=sorted(xx for tt,xx,*_ in self.entries if tt==229).index(x)
            assert index<64 and y<4096
            add(145,0x01000903,d2=0x53d00000|(index<<12)|y,x=x-24,y=y-16)
            self.adapted[t]+=1
        elif t==242:
            if self.stage=='04-02' and self.area==1 and (x,y)==(6688,480):
                # Gold stone walkways do not drop on a ground pound.
                # A collapsing entrance lets Mario get under the first
                # wall. The central falling lift and exit ledge have
                # one tile less freeboard for Gold's water jump.
                for old,new in (((0x101c,413,30,5,1),(44,413,30,3,1)),
                                ((0x101c,423,30,4,1),(0x101c,425,31,2,1))):
                    self.layers[1]=self.layers[1].replace(new_object(*old),new_object(*new))
                self.lift([(x+40,y+16),(x+40,y+128)],3,.62,True)
            else:self.tile(44,x//16,y//16,3)
            self.adapted[t]+=1
        elif t in (234,435):
            if z not in self.liquids and not any(q[0] in (138,139,216) and q[6]==z for q in self.entries):
                add(14)
                self.liquids.add(z)
            else:self.adapted[t]+=1
        elif t in (393,420,391):
            self.block(t,2,x,y)
        elif t==297:
            if __package__:
                from . import spines
            else:
                import spines
            if self.stage!='08-07' or not spines.add(self,x,y,z):
                add(146,(na&1)<<20,d2=(min(n9,3)<<16)|(min(15,2+nb*2)<<8),x=x-16)
            self.adapted[t]+=1
        elif t==205:
            # Stock 123 remains playable in builds without water balls.
            add(123,0x10,x=x,y=y-24,d2=0x57540000|(self.counts[t]-1))
            self.adapted[t]+=1
        else:return False
        return True

    def rectangle(self,x,y,w,h,direction,distance,speed=1,start=1,end=1,spikes=0,t=189):
        # Half-open adjacent rectangles keep spike collision on the outside.
        def segments(n):
            offset=0
            while offset<n:
                size=min(16,n-offset)
                if n-offset==17:size=15
                yield offset,max(2,size)
                offset+=size
        for dx,ww in segments(w):
            for dy,hh in segments(h):
                face=spikes
                if (face==4 and dx) or (face==5 and dx+ww<w) or (face==1 and dy) or (face==2 and dy+hh<h):
                    face=0
                word=(direction<<24)|(face<<16)
                word2=(start<<28)|(end<<24)|(min(distance,15)<<20)|((speed&3)<<16)|((ww-1)<<8)|(hh-1)
                self.add(t,word,d2=word2,x=x+16*dx,y=y+16*dy)

    def fence(self,nodes,medium=True,speed=.52):
        key=self.newpath(nodes,speed)
        if key is None:return
        cx,cy=nodes[0]
        size=48 if medium else 24
        self.add(291 if medium else 290,((key&15)<<24)|(key<<4),
                 d2=0x10100000,x=cx-size,y=cy-size)

    def machinery(self,t,x,y,a,b,d,z):
        add=self.add
        n4,n5,n6,n7,n8,n9,na,nb=((d>>i)&15 for i in (28,24,20,16,12,8,4,0))
        if t==376:
            # 291 is 6x6, 290 is 3x3. Long panels move their sections in
            # parallel. Every path begins at the panel centre, not its edge.
            width,height=((4,4),(4,8),(4,14),(12,4))[n8&3]
            shift=na*16*(1 if n9&1 else -1)
            dx,dy=(shift,0) if nb&1 else (0,shift)
            if not shift:dy=2
            offsets=([(0,-64),(0,0),(0,64)] if height==14 else
                     [(-48,0),(48,0)] if width==12 else [(0,0)])
            for ox,oy in offsets:
                xx=x+ox;yy=y+oy
                self.fence([(xx,yy),(xx+dx,yy+dy),(xx-dx,yy-dy)],n8!=0)
        elif t==266:
            for side in (-1,1):
                ring=[(x+8+side*round(72*cos(i*pi/4)),
                       y+8+(1 if nb&1 else -1)*side*round(72*sin(i*pi/4))) for i in range(9)]
                self.fence(ring,True,.72+.1*na)
        elif t==267:
            dx,dy=((0,-56),(0,56),(-56,0),(56,0))[nb&3]
            self.fence([(x+dx,y+dy),(x+dx+dy,y+dy+dx),(x+dx-dy,y+dy-dx)])
        elif t in (127,128):
            r=24 if t==127 else 48
            self.fence([(x+r,y+r),(x+r+2,y+r)],t==128,.1)
        elif t in (327,333,367):
            if self.linked_rail(t,x,y,z):return True
            if self.stage=='02-06' and self.area==1 and t==367:
                # Authored rail pivots avoid falling off Gold's half-tile
                # start cells, including the drop immediately after the ring.
                if x<2000:
                    route=[(55,45),(86,45),(95,36),(125,36),(125,45),(170,45)]
                else:
                    route=[(241,45),(272,45),(272,38),(289,38),(294,33),
                           (313,33),(313,39),(306,39),(306,45),(346,45)]
                    # Give the Propeller Suit a second launch between the
                    # flat lift and the original hidden ceiling entrance.
                    self.tile(54,336,35,4)
                self.lift([(i*16+8,j*16) for i,j in route],10,1.15)
                self.adapted[t]+=1
                return True
            if self.stage=='03-05' and self.area==2 and t==367:
                # Short end-room rails. Let the player board on contact
                # and keep cycling so a missed jump is recoverable.
                if z==3:
                    route=[(55*16+8,43*16),(65*16+8,43*16)]
                else:
                    route=[(52*16+8,89*16),(52*16+8,85*16),(52*16+8,94*16)]
                self.lift(route,9,.8)
                self.adapted[t]+=1
                return True
            if self.stage=='03-05' and self.area==1 and t==367:
                # Follow each bend of the original slot-3 rail. Gold's
                # rail lift falls when placed at the Wii mushroom pivot.
                # Start within one running jump of the arrival floor.
                if z==1:
                    route=[(78,155),(87,155),(87,150),(75,150),(75,141),
                           (82,141),(82,133),(87,133),(87,130),(79,130),
                           (73,124),(73,113),(85,113),(85,109),(79,103),
                           (72,102),(72,94),(82,94),(82,83),(75,83),
                           (75,80),(79,80),(79,65)]
                    self.tile(54,76,61,6,1)
                else:
                    route=[(27,155),(32,155),(32,150),(37,150),(37,146),
                           (23,132),(23,119),(32,119),(37,114),(37,109),
                           (28,100),(28,91),(33,86),(39,86),(39,82),
                           (24,67),(24,64)]
                self.lift([(i*16+8,j*16)for i,j in route],10,.95,True)
                self.adapted[t]+=1
                return True
            width={327:7,333:4,367:6}[t]
            add(146,((n7&1)<<16) if t==367 else 0,b&127,
                d2=(min(3,n9 if t==367 else nb if t==327 else 1)<<16)|(width<<8),
                x=x+8*width-32,y=y-8)
        elif t in (330,437):
            length=nb+3 if t==437 else 8+nb*2
            add(209,0x01000000|min(8,max(0,length-4)),x=x,y=y)
            if length>12:add(209,0x01000000|(length-13),x=x,y=y+16*9)
        elif t==440:
            length=(d&63)+3
            # Joins share one cell to keep a continuous walkable line.
            while length>1:
                width=min(16,length)
                add(210,((width-1)<<28)|int(x!=self.x)|(2 if width<length else 0),x=x+8,y=y+8)
                x+=16*(width-1); length-=width-1
        elif t in (315,312,470):pass # consumed by paired lifts
        elif t in (316,469,219):
            ctrl=312 if t==219 else 315
            distance=next(((dd>>8)&15 if t==219 else dd&15 for tt,_,_,_,_,dd,zz,_ in self.entries
                           if zz==z and tt==ctrl and dd>>28==n4),0)
            if t==316:self.rectangle(x,y,nb+2,na+2,n5&3,distance or 6,1,2,2)
            else:
                distance=distance or (n9 if t==219 else 10)
                width=max(na,nb) if t==219 else nb+2
                down=n8&1 if t==219 else n9&1
                # Bolt-controlled lifts become slow native reciprocating lifts.
                add(145,0x01000000|(down<<16)|(max(distance,1)<<8)|max(1,min(15,width-1)))
        elif t==460:
            c=self.controllers.get((260,z,d>>24))
            if c is None:return False
            data=c[3]
            self.rectangle(x,y,(7,4,14,8)[nb&3],9,(data>>16)&3,(data>>4)&15,
                           data&3,(data>>12)&15,(data>>8)&15,t=192)
        elif t==462:
            # The final column on the spike side belongs to the metal teeth.
            w,h=((18,28),(18,16),(18,41),(18,47),(24,31))[(nb>>1)%5]
            self.rectangle(x+16*(nb&1),y,w-1,h,n5&1,n8,n9,n6,n7,4 if nb&1 else 5)
        elif t in (466,467,471):
            if t==466:w,h,di=8,4,n5&3
            elif t==467:w,h,di=4,4,2+(n5&1)
            else:w,h,di=5,2,3
            self.rectangle(x,y,w,h,di,n8,n9,n6,n7,t=192)
        elif t in (137,140,401,404):
            # There is no vertical skewer actor in Gold. Use a timed block
            # whose moving face carries native spike collision.
            up=t in (140,404)
            big=t in (401,404)
            dist=8 if big else (12,6,12,9)[n6&3]
            w=10 if big else 4
            if self.stage=='07-24' and self.area==1 and t==404 and x==4592 and y in (640,1200):
                # Keep the moving face two tiles short of the bonus pipe.
                w=6
            h=dist+1
            start=min(15,max(2,(d>>8&255)//16+(n5//4)))
            end=min(6,max(1,(d&255)//16))
            self.rectangle(x,y if up else y-16*(h-1),w,h,2 if up else 3,dist,
                           2 if big else (2,3,1,0)[n4&3],start,end,1 if up else 2,t=192)
        elif t in (141,142,398):
            add(63 if t==142 else 64,(d&0x1f30ffff))
        elif t==286:
            add(154,0x300000|((na&1)<<16)|int(nb<2))
        elif t in (331,455,457,458):
            m=self.rot(z,d&255)
            if not m:return False
            def plane(xx,yy,ww,hh):
                add(250,d2=((ww-3)<<8)|(hh-3),m=m,x=xx,y=yy)
            if t==331:
                w=13 if n9&1 else 9
                plane(x-16*w,y,w+1,3)
                plane(x+16,y,w,3)
            if t==455:
                plane(x-16,y,3,10)
                plane(x-32,y+128,5,4)
            if t==457:
                plane(x-112,y-16,15,3)
                plane(x-16,y-112,3,15)
            if t==458:
                plane(x-168,y-16,11,3)
                plane(x+8,y-16,11,3)
        elif t==257:
            # On-contact sinking into lava. A bounded path avoids a full
            # 12-tile Gold raft crossing its neighbor on small platforms.
            width=(5,8,11,8)[nb&3]
            cx=x+8*width
            ox,oy=((128,0),(-128,0),(0,-128),(0,128))[n6&3]
            self.lift([(cx,y),(cx+ox,y+oy)],width,.27+.14*n7,True)
        elif t==275:
            add(148,((n8&1)<<20)|0x100,d2=((6 if n7&1 else 4)<<16)|0x200,y=y-8)
        elif t==368:
            if n6 not in self.pathids:return False
            start=d>>24
            # The 48-node Wii path starts just off the midpoint of the raft.
            add(320,(start<<12)|(n6<<4)|12,d2=((n7&1)<<24)|0x210000,x=x+80)
        elif t==373:
            if z not in self.liquids:
                self.liquids.add(z)
                add(15)
        elif t==173:add(150,x=x-128,y=y-32)
        elif t==295:add(145,0x01000803,x=x-16)
        elif t in (109,304):
            add(78,((na&1)<<12)|(5 if t==109 else 4+min(nb,8)))
        elif t==53:
            # Gold's cQuicksand is in Pa1 collision 13/4, not an actor.
            loc=self.locations.get(d&127)
            if not loc:return False
            sid={'Pa1_sabaku':24,'Pa1_sabaku_chika':26,'Pa1_toride_boss2':3}.get(self.surface,107)
            xx,yy,ww,hh=loc
            if not any(i==4096+sid and tx*16<xx+ww and ty*16<yy+hh and
                (tx+tw)*16>xx and (ty+th)*16>yy for i,tx,ty,tw,th in self.base):
                if self.surface.startswith(('Pa1_toride','Pa1_sabaku')):
                    self.tile(0x1000+sid,xx//16,yy//16,max(1,ww//16),max(1,hh//16))
        elif t==262:
            if nb&1:self.tile(54,x//16,y//16,3)
            else:self.block(207,1,x,y)
        elif t==325:self.tile(54,x//16,y//16,3)
        elif t==187 and self.stage=='07-04' and os.getenv('TWIN_TILT_PLATFORMS')=='1':
            import tilepacks
            self.tile(tilepacks.command_id(self.surface),x//16,y//16)
        elif t==187:add(21)
        elif t==370:
            # The four bonus and six regular cloud blocks are drawn and
            # simulated by cloud-blocks. No placeholder is emitted.
            if os.getenv('TWIN_CLOUD_BLOCKS')!='1':return False
            self.adapted[t]+=1
        elif t==341:self.tile(54,max(0,x//16-5),max(0,y//16-8),11)
        elif t==448:self.tile(53,x//16,y//16,6)
        elif t==392:
            if na not in self.locations:return False
            add(112,(max(32,8*n8)<<8)|na)
        elif t==426:
            # The cave in 2-3 has horizontal fireballs at each emitter's
            # height. Launch a native fading flame from off the right edge
            # as the camera approaches, instead of a shower of meteors.
            add(127,0x100,x=x+96)
            self.adapted[t]+=1
        elif t==394:add(279,(1 if n4&1 else 2)<<4)
        elif t==318:add(153,0x10001,d2=0x300)
        elif t==204:add(237,(d&0x33f00),d2=(d&255)<<20)
        elif t in (472,473):add(153,0x30001,d2=0x500)
        elif t==451:add(29)
        elif t==34:
            # 08-01's second plate follows the first on a one-way path.
            # No native four-input AND, so use the last plate to gate event 3.
            ids=[i for i in (a,d>>24,(d>>16)&255,(d>>8)&255) if i]
            if ids:add(84,d&0x31,b&127,ids[-1]&127)
        else:return False
        self.adapted[t]+=1
        return True

    def special(self,t,x,y,a,b,d,z):
        add=self.add
        if t==113:
            # Native pole sprites are at the top, 160px above ground.
            add(97,d&0x10000000,y=y-144)
        elif t==188:
            # Gold checkpoints sit 32px above ground. Include the Wii entry.
            add(52,(d&0xff0000)|0x100|(d&1),y=y-16)
        elif t in (32,155,389):
            drop=t==32 and (d&0x10) and os.getenv('TWIN_POW_BLOCKS')=='1'
            add(219,((d>>8)&3)<<12,a&127 if (d&0x100000) else 0,
                0 if (d&0x100000) else a&127,d2=0x57504330 if drop else 0)
            if t!=32:self.adapted[t]+=1
        elif t==310:add(109,d&7)
        elif t in (277,278,452):
            dx,dy=(32,64) if t==452 else (16,48)
            expected=x+(16 if t==452 else 0),y+32
            q=min((q for q in self.ent.values() if q.get('zone')==z and 'x' in q),
                  default=None,key=lambda v:abs(v['x']-expected[0])+abs(v['y']-expected[1]))
            if q and abs(q['x']-expected[0])+abs(q['y']-expected[1])<=32:
                q['type']=15
                expected=q['x'],q['y']
            add({277:75,278:70,452:72}[t],x=expected[0]-dx,y=expected[1]-dy)
        elif t==276:add(73,d&0x10000)
        elif t==179:
            eid=((d>>16)&0xf0)|(d&15)
            if eid in self.ent:
                v=d&0xf00fff
                if d&0x04000000:v|=0xc000000
                add(22,v,a&127)
            else:self.unhandled[t]+=1
        elif t==33:add(86,(d&0xff000000)|(0 if d&16 else 1),b&127)
        elif t==37:add(84,d&0xff110031,b&127,a&127)
        elif t==38:
            if (d>>12)&15==7:d|=0x8000
            add(85,d,b&127)
        elif t==39:add(87,d&0xff000011,b&127,a&127)
        elif t==35:
            for f in set([a,d>>24,(d>>16)&255,(d>>8)&255])-{0}:
                add(84,d&0x31,b&127,f&127)
            self.adapted[t]+=1
        elif t==191:
            idx=(d>>12)&15
            add(18,(d&0x10030100)|((idx if idx<=6 else 3)<<12),
                b&127,d2=(max((d>>4)&15,1)<<8)|max(1,d&15))
        elif t==236:add(98,d&0x0f000000)
        elif t in (144,156):
            if t==144:add(61,d&1,b&127)
            else:
                # t156 starts at (x+8, y+16) in positive-down course units,
                # t205 starts at (x+16, y+24). Both move right eight more
                # pixels for bit 0. Leave the linked red coins untouched.
                if x<8 or y<8:raise ValueError('Red ring outside Gold coordinate range')
                add(205,d&1,b&127,x=x-8,y=y-8)
        elif t==390:add(55,0)
        elif t in (40,41,43,44):
            add({40:223,41:225,43:224,44:226}[t],d&0x90111111,b&127)
        elif t==57:add(165,d&0x110011)
        elif t==58:add(185,d&0x113131)
        elif t in (115,334):
            kind={1:1,3:3,7:1,8:8}.get(d&15,0)
            add(194 if t==115 else 195,((1 if d>>31 else 0)<<28)|(d&0xf3000)|kind)
        elif t in (138,139,216):
            # Gold's native liquid spans its zone and is shared by every actor.
            # A bounded pool must not flood the lower rooms of a vertical level.
            loc=self.locations.get(d&255) if d&255 else None
            if t==139 and loc and self.stage!='08-07' and loc[2]<self.zones[z]['w']:
                import tilepacks
                xx,yy,w,h=loc
                left,top=(xx+8)//16,(yy+8)//16
                wt,ht=max(1,w//16),max(1,h//16)
                if hasattr(tilepacks,'lava_id') and self.surface:
                    self.tile(tilepacks.lava_id(self.surface,True),left,top,wt)
                    self.tile(tilepacks.lava_id(self.surface,False),left,top+1,wt,ht-1)
                else:self.tile(67,left,top,wt)
                self.adapted[t]+=1
            elif z not in self.liquids:
                if t==138:
                    y=max(row[2] for row in self.entries if row[0]==t and row[6]==z)
                    if self.stage=='05-01' and self.area==1 and z==0:y=544
                if t==139 and self.stage=='08-24' and self.area==2:
                    # The Wii controller moves the lava with the camera.
                    # Start at the bottom to keep the descent and exit open.
                    y,d=1280,0
                add({138:15,139:12,216:13}[t],d&0xfffff800,e=a&127,y=y)
                self.liquids.add(z)
            else:self.adapted[t]+=1
        else:return False
        return True

def convert(stage,area,blocks,layers,ctx):
    """Return 24-byte Gold records. The course packer adds sorting and terminators."""
    return Convert(stage,area,blocks,layers,ctx).run()
