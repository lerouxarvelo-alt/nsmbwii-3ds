"""World 1. Project the user's terrain, skyline, course branches and plant rig.

The route graph stays in its original 1024 x 256 coordinate plane. Only the
render models and camera change. No normal campaign or save fields are shared.
"""
import os

def active(world):
    return world==1 and os.environ.get('TWIN_GRASSLAND')=='1'

# Project to the two map pages, keeping the scrolling sky separately addressable.
SKY_SIZE=(1024,128)
CLOUD_SIZE=(64,32)
BREEZE=15

class Island:
    # The mask under an unopened route is the first row of texMaskOpaque.
    # The 1-3 cannon route has a different mask with a fully transparent start.
    patrol=('mtKuribo','mtKuriboBrown','mtKuriboGray')
    # The tower and castle use these same offsets for the door, boss and flag.
    tower_lift=0
    castle_lift=0

    def __init__(self,pulse=(0.,0.)):
        self.pulse=pulse

    def place(self,archive,matrix):
        # The camera never passes the far-left bank. Project its single
        # castle around the midpoint between startPan and the 1-1 lock.
        if archive=='cobPeachCastle':
            return (matrix[0]*.9, matrix[1], matrix[2]*.9, matrix[3]+22., *matrix[4:])
        return matrix

    @staticmethod
    def bend(name,vertices):
        # Anchor the promontory to the left camera stop. Reproject the nearer
        # hill cylinders as a unit so the seams of their caps stay closed.
        # Distant hills project around the moving lens in Parallax.hpp.
        for i,((x,y,z),*attrs) in enumerate(vertices):
            if name.startswith('mtYama'):
                if z < -604.:
                    # Fit the outer two hilltops back into the far page.
                    # The visible span includes 110 units of edge overscan,
                    # while the moving part covers 778 units at this depth.
                    x=1080.+(x-1080.)*(778./888.)
                else:
                    near=320 if x<410 else (1260 if x<1860 else 2100)
                    x=near+(x-near)/(1.-(.8859*z+.46385*min(135.,max(75.,y)))/2245.)
            elif name in ('mtCloud','mtCloudFar','W1_sky'):
                continue
            elif x < 0.:
                x+=min(1.,-x/180.)*22.
            else:continue
            vertices[i]=((x,y,z),*attrs)

    def waiting(self,name,gate,vertices):
        from roads import GATES
        if name not in GATES or GATES[name]==gate:return
        return 'Unmarked' if name in self.patrol else 'Unlit'

    def deform(self,name,model,poly,vertices):
        # W1sound scales each tier from its actual joint pivot. Several shapes
        # share one material, but the two crossing mushrooms belong to the road.
        if not any(self.pulse):return
        pivots={'altitude0a':(0,0),'altitude70a1':(70,0),
                'altitude0b':(0,1),'altitude70b':(70,1),'altitude100':(100,1)}
        if not name.startswith(('mtKinoko','mtKonoko','mtKusa','mtFlower','mtFruit')):return
        raw=model.shape(poly)[0]
        for i,(bone,*_) in enumerate(raw):
            joint=model.bones.get(bone,('',))[0]
            if joint not in pivots:continue
            base,channel=pivots[joint]
            amp=self.pulse[channel]
            if not amp:continue
            (x,y,z),(nx,ny,nz),*attrs=vertices[i]
            vertices[i]=((x,y+(y-base)*amp,z),(nx,ny/(1+amp),nz),*attrs)

    def surface(self,name,model,poly,vertices):
        self.bend(name,vertices)
        self.deform(name,model,poly,vertices)
        if name=='mtCloudFar':return 'CloudBank'
        if name=='mtCloud':return 'CloudSheet'
        if name=='mtKusaFruits':return 'Orchard'
        if name=='mtKusa':return 'Hedge'
        if name=='mtGuardrail':return 'Rail'
        if name=='mtGakeFar':return 'CutBank'
        if name=='mtKuriboBrown' or name=='mtKuriboGray':return 'Paving'
        if name=='mtDokan':return 'Enamel'
        if name=='mtFruit':return 'Fruit'
        if name=='CS_common_takamura_mtFlowerA':return 'Bloom'
