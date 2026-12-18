import re
from maps import mesh, load, s, u
from model import Model
from pose import clips, apply
# Select the completed routes only, excluding demolition, switch-off and
# alternate-location states belonging to other events.
TRACKS={
 'CS_W1':[('RW105W1C0','kinoko')],
 'CS_W2a':[('RKinoko1','RedKinoko|pCube1$|polySurface|CS_W3b'),('RW206W2W0','OrangeKinoko|pCube8|pCube1_1$'),('RFd01W2C0','LiftWood|kageLift'),('RStair','BallLeft')],
 'CS_W3b':[('RIce4','kinoko'),('SwitchOn','On')],
 'CS_W6a':[('RFd01W6C0','LiftWood'),('RCloud','CloudLarge')],
 'CS_W7':[('RW7T0W706','MoveCloud01'),('RW706W7C0','MoveCloud0[23]')],
 'CS_W8':[('Rbridge','^bridge|^mountain$'),('Rstone','tobiishi0'),('RW807W8A0','tobiishi1'),('RW803W8T0','sanbashi[01][0-9]$'),('RW804W805','sanbashi2')],
}
def posed(n,o,items,variant=""):
 m=Model(o)
 clips_by_name=clips(items)
 names=TRACKS.get(n,[])
 if variant=='broken' and n=='CS_W8':
  names=[r for r in names if r[0]!='Rbridge']
 if variant=='bridgeOnly' and n=='CS_W8':
  names=[(k,'^mountain$' if k=='Rbridge'else v)for k,v in names]
 if variant=='off' and n=='CS_W3b':
  names=[('RIce4','kinoko'),('SwitchOff','Off')]
 if n.endswith('_Palm') or n.startswith('CS_W7_') or n=='CS_W6aCloud':names=[(n,'.*')]
 if n.startswith('cobKinoko'):
  if 'cobKinokoAppear' not in clips_by_name:
   # The star and 1-Up houses share the animation of the red model.
   saved=mesh.data
   other=load('cobKinokoRed')
   reference=posed('cobKinokoRed',next(o for g,k,o in other if g.startswith('3D')),other)
   mesh.load(saved)
   m.bones=reference.bones.copy()
  else:names=[('cobKinokoAppear','.*')]
 if n=='cobKoopaShip':names=[('cobKoopaShip','.*')]
 if names:
  track=[(clips_by_name[k],pat) for k,pat in names]
  original=m.bones.copy()
  apply(m,track)
  if not any(v=='.*'for k,v in track):
   # Retain exact original matrices outside the named route branches.
   effective={}
   for k,p in m.group[1]:
    parent=s(mesh.data,p+92)
    aimed=any(k in cl and re.match(pat,k) for cl,pat in track)
    effective[p]=aimed or (parent and effective[p+parent])
    mid=u(mesh.data,p+16)
    if not effective[p]:m.bones[mid]=original[mid]
 return m
