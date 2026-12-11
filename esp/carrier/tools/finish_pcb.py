import os, sys, pcbnew
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import design
OUT=os.path.abspath(os.environ.get('OUT','out'))
pcb=f'{OUT}/tapestry-carrier.kicad_pcb'
b=pcbnew.LoadBoard(pcb)
from ses_import import import_ses
print('imported',import_ses(b,'/tmp/carrier.ses'))
mm=pcbnew.FromMM; OX,OY=50,50
gnd=b.FindNet('GND')
for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
    z=pcbnew.ZONE(b); z.SetLayer(layer); z.SetNet(gnd); z.SetZoneName('GND_'+('F' if layer==pcbnew.F_Cu else 'B'))
    ol=z.Outline(); ol.NewOutline()
    for x,y in [(0,0),(100,0),(100,100),(0,100)]: ol.Append(mm(x+OX),mm(y+OY))
    z.SetLocalClearance(mm(0.3)); z.SetMinThickness(mm(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL); z.SetThermalReliefGap(mm(0.4)); z.SetThermalReliefSpokeWidth(mm(0.5))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    z.SetAssignedPriority(0)
    b.Add(z)
# stitching vias on a grid where the board is empty (both pours)
import math
segs=[(t.GetStart(),t.GetEnd(),t.GetWidth()/2) for t in b.GetTracks() if t.GetClass()=='PCB_TRACK']
pts=[(t.GetPosition(),t.GetWidth()/2) for t in b.GetTracks() if t.GetClass()=='PCB_VIA']
boxes=[]
for fp in b.GetFootprints():
    for pad in fp.Pads():
        bb=pad.GetBoundingBox(); boxes.append((bb.GetLeft(),bb.GetTop(),bb.GetRight(),bb.GetBottom(),pad.GetNetname()=='GND'))
    if fp.GetReference().startswith('H'):
        c=fp.GetPosition(); boxes.append((c.x-mm(3.8),c.y-mm(3.8),c.x+mm(3.8),c.y+mm(3.8),False))
for d in b.GetDrawings():
    if d.GetClass()=='PCB_TEXT':
        bb=d.GetBoundingBox(); boxes.append((bb.GetLeft(),bb.GetTop(),bb.GetRight(),bb.GetBottom(),False))
for fp in b.GetFootprints():
    for t in [fp.Reference(),fp.Value()]+[g for g in fp.GraphicalItems() if g.GetClass()=='FP_TEXT']:
        if t.IsVisible() and t.GetLayer() in (pcbnew.F_SilkS,):
            bb=t.GetBoundingBox(); boxes.append((bb.GetLeft(),bb.GetTop(),bb.GetRight(),bb.GetBottom(),False))
def dseg(p,a,c):
    ax,ay,cx,cy,px,py=a.x,a.y,c.x,c.y,p[0],p[1]
    dx,dy=cx-ax,cy-ay; L=dx*dx+dy*dy
    t=0 if L==0 else max(0,min(1,((px-ax)*dx+(py-ay)*dy)/L))
    return math.hypot(px-(ax+t*dx),py-(ay+t*dy))
R=mm(0.4); CL=mm(0.35)
kx0,ky0,kx1,ky1=design.KEEPOUT
added=[]
def ok(x,y):
    lx,ly=x/1e6-OX,y/1e6-OY
    if lx<2 or ly<2 or lx>98 or ly>98: return False
    if kx0-1<lx<kx1+1 and ky0-1<ly<ky1+1: return False
    for a,c,w in segs:
        if dseg((x,y),a,c)<w+R+CL: return False
    for p,w in pts+[(q,R) for q in added]:
        if math.hypot(x-p.x,y-p.y)<w+R+mm(1.5): return False
    for l,t,r,bt,isg in boxes:
        if l-R-CL-mm(0.3)<x<r+R+CL+mm(0.3) and t-R-CL-mm(0.3)<y<bt+R+CL+mm(0.3): return False
    return True
def add(x,y):
    v=pcbnew.PCB_VIA(b); v.SetPosition(pcbnew.VECTOR2I(int(x),int(y))); v.SetWidth(mm(0.8)); v.SetDrill(mm(0.4))
    v.SetLayerPair(pcbnew.F_Cu,pcbnew.B_Cu); v.SetNet(gnd); b.Add(v); added.append(pcbnew.VECTOR2I(int(x),int(y)))
# 1) one via near each SMD GND pad
for fp in b.GetFootprints():
    for pad in fp.Pads():
        if pad.GetNetname()=='GND' and pad.GetAttribute()==pcbnew.PAD_ATTRIB_SMD:
            c=pad.GetPosition(); done=False
            for r in (1.6,2.0,2.5,3.0,3.5,4.0):
                for ang in range(0,360,30):
                    x=c.x+mm(r)*math.cos(math.radians(ang)); y=c.y+mm(r)*math.sin(math.radians(ang))
                    if ok(x,y): add(x,y); done=True; break
                if done: break
# 2) grid stitching every 6 mm
for gx in range(4,97,6):
    for gy in range(4,97,6):
        x,y=mm(gx+OX),mm(gy+OY)
        if ok(x,y): add(x,y)
print('stitch vias',len(added))
filler=pcbnew.ZONE_FILLER(b); filler.Fill(b.Zones())
pcbnew.SaveBoard(pcb,b)
print('tracks',len([t for t in b.GetTracks() if t.GetClass()=='PCB_TRACK']),'vias',len([t for t in b.GetTracks() if t.GetClass()=='PCB_VIA']))
