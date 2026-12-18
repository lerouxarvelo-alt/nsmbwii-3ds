"""World 1 map markers. Render small chamfered badges directly at atlas scale."""
from math import atan2, cos, exp, hypot, pi
from patches import Patch

# Keep the first five states in the established lock/open/clear/start/secret
# order. Seven in-between red samples share the same page and material.
WIDTH, HEIGHT = 40, 24


def clamp(t):
    return max(0., min(t, 1.))


def blend(a, b, t):
    k=clamp(t)
    return tuple(x + k*(y-x) for x,y in zip(a,b))


def arrow(x,y):
    """Indented shaft and a broad triangular tip, expressed on the cap."""
    return (-.69 < x < .23 and abs(y)<.172) or (-.04<x<.68 and abs(y)<(.68-x)*.9)


def surface(x,y,kind,level):
    # Project a 16-sided bevel. The origin is the course point, independent
    # of the cropped shadow. The top looks slightly away from the viewer.
    x/=17.1
    y=(y+.80)/9.55
    angle=atan2(y,x)
    faceted=cos(angle%(pi/8)-pi/16)/cos(pi/16)
    radius=hypot(x,y)*faceted
    if radius>1:
        foot=hypot(x,y-.21)
        if y>0 and foot*faceted<1:
            return (*blend((207,154,0),(130,94,3),4*(foot-.84)),255)
        shade=clamp((1.16-hypot(x,y-.17))*6)
        return (45,25,9,round(113*shade*shade))
    if radius>.759:
        glint=exp(-32*(x+.32)**2)
        band=blend((255,221,0),(255,255,15),.64-.28*y-.26*x)
        band=blend(band,(255,255,80),.42*glint+clamp((.816-radius)*7))
        return (*band,255)

    # The center of each inset is brightest above and to the left. Warm
    # reflected light wraps around its lower lip against the metal.
    if kind==3:
        if arrow(x+.018,y+.048):
            return (*blend((255,51,21),(233,0,0),y+.34),255)
        if arrow(x-.02,y-.10) or arrow(x-.012,y+.017):
            return 150,26,13,255
        return (*blend((255,252,239),(162,139,126),6*(radius-.59)),255)
    base=((6,6,6),(252,3,5),(4,3,255),(0,0,0),(6,214,43))[kind]
    if kind==1:
        base=blend((41,1,5),base,level)
    glow=exp(-((x+.092)**2/.065+(y+.175)**2/.060))
    cap=blend(base,(255,255,243),.68*glow)
    cap=blend(cap,(255,250,234),(.17+.61*clamp(.64+y))*clamp(8*(radius-.58)))
    return (*cap,255)


def badge(kind,level=1.):
    data=bytearray()
    for y in range(HEIGHT):
        for x in range(WIDTH):
            samples=[surface(x+dx-WIDTH/2,y+dy-HEIGHT/2,kind,level)
                     for dy in (.125,.375,.625,.875) for dx in (.125,.375,.625,.875)]
            alpha=sum(p[3] for p in samples)
            data.extend(round(sum(p[i]*p[3] for p in samples)/(alpha or 1)) for i in range(3))
            data.append(round(alpha/16))
    return Patch(0,0,WIDTH,HEIGHT,bytes(data))


def materials():
    for kind in range(5):
        yield badge(kind)
    for step in range(7):
        yield badge(1,step/7.)
