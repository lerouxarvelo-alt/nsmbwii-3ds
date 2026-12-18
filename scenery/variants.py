"""Render the alternative map states and crop exactly the changed windows."""
import json, subprocess
from render import Scene, raster, png, CACHE, OUT, CAMERAS
VAR=CACHE/'variants'
VAR.mkdir(exist_ok=True)
def rawmap(w,variant):
 p=Scene(w,variant).run()
 return subprocess.run([str(raster()),str(p)],stdout=subprocess.PIPE,check=True).stdout
def alt(w,kind):
 c=CAMERAS[w]
 width=c.width;height=c.height;cut=width*height*3
 allA=rawmap(w,'');allB=rawmap(w,kind)
 main=allA[:cut];alt=allB[:cut]
 k=f'W{w}';name=k+kind
 png(OUT/(k+'.png'),width,height,main)
 png(OUT/(k+'@2x.png'),width*2,height*2,allA[cut:])
 png(VAR/(name+'.png'),width,height,alt)
 png(VAR/(name+'@2x.png'),width*2,height*2,allB[cut:])
 diffs=[(i%width,i//width)for i in range(width*height)if main[i*3:i*3+3]!=alt[i*3:i*3+3]]
 assert diffs
 xs,ys=zip(*diffs)
 x0=max(0,8*((min(xs)-2)//8));x1=min(width,8*((max(xs)+10)//8))
 y0=max(0,8*((min(ys)-2)//8));y1=min(height,8*((max(ys)+10)//8))
 for suffix,img in [(kind,alt),('bridgeRaised' if kind=='bridgeOnly' else 'complete',main)]:
  region=b''.join(img[3*(y*width+x0):3*(y*width+x1)]for y in range(y0,y1))
  png(VAR/(k+suffix+'-patch.png'),x1-x0,y1-y0,region)
 obj=dict(x=x0,y=y0,width=x1-x0,height=y1-y0,changed=len(diffs))
 print(name,obj)
 return obj
if __name__=='__main__':
 (VAR/'patches.json').write_text(json.dumps({'W3off':alt(3,'off'),'W8broken':alt(8,'broken'),'W8bridgeOnly':alt(8,'bridgeOnly')},indent=2)+'\n')
