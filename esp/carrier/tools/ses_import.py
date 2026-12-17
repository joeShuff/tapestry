import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sexp import parse, find
import pcbnew
def import_ses(b, path):
    d=parse(open(path).read())[0]
    res=find(find(d,'placement')[0],'resolution')[0]
    scale=1000.0/float(res[2])  # units -> nm  (um/10 -> nm: 1 unit = 0.1um = 100nm)
    def P(x,y): return pcbnew.VECTOR2I(int(round(float(x)*scale*1000/1000)), int(round(-float(y)*scale)))
    lay={'F.Cu':pcbnew.F_Cu,'B.Cu':pcbnew.B_Cu}
    routes=find(d,'routes')[0]
    vias={}
    for ps in find(find(routes,'library_out')[0],'padstack') if find(routes,'library_out') else []:
        circ=find(ps,'shape')[0][1]
        vias[ps[1]]=float(circ[2])*scale
    nt=n_v=0
    for net in find(find(routes,'network_out')[0],'net'):
        ni=b.FindNet(net[1])
        for w in find(net,'wire'):
            path=find(w,'path')[0]
            layer=lay[path[1]]; width=int(float(path[2])*scale)
            pts=path[3:]; pts=[(pts[i],pts[i+1]) for i in range(0,len(pts),2)]
            for a,c in zip(pts,pts[1:]):
                t=pcbnew.PCB_TRACK(b); t.SetStart(P(*a)); t.SetEnd(P(*c)); t.SetWidth(width); t.SetLayer(layer); t.SetNet(ni); b.Add(t); nt+=1
        for v in find(net,'via'):
            name=v[1]
            via=pcbnew.PCB_VIA(b); via.SetPosition(P(v[2],v[3]))
            # name like Via[0-1]_800:400_um
            dia,drill=name.split('_')[1].split(':')
            via.SetWidth(pcbnew.FromMM(float(dia)/1000)); via.SetDrill(pcbnew.FromMM(float(drill)/1000))
            via.SetLayerPair(pcbnew.F_Cu,pcbnew.B_Cu); via.SetNet(ni); b.Add(via); n_v+=1
    return nt,n_v
