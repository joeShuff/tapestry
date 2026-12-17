import sys, os, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pcbnew, design
OUT=os.path.abspath(os.environ.get('OUT','out'))
FPLIB='/usr/share/kicad/footprints/'
OX,OY=50.0,50.0
def V(x,y): return pcbnew.VECTOR2I(pcbnew.FromMM(x+OX), pcbnew.FromMM(y+OY))
mm=pcbnew.FromMM
uu=json.load(open(f'{OUT}/.symuuids.json'))
b=pcbnew.BOARD()
b.SetCopperLayerCount(2)
ds=b.GetDesignSettings()
ds.m_TrackMinWidth=mm(0.2); ds.m_ViasMinSize=mm(0.6); ds.m_MinThroughDrill=mm(0.3)
ds.m_MinClearance=mm(0.2); ds.m_CopperEdgeClearance=mm(0.4); ds.m_HoleClearance=mm(0.25); ds.m_HoleToHoleMin=mm(0.25)
ds.m_ViasMinAnnularWidth=mm(0.13); ds.m_SilkClearance=mm(0)
tb=b.GetTitleBlock(); tb.SetTitle('Tapestry carrier - test board'); tb.SetRevision('A-test'); tb.SetDate('2026-12-11'); tb.SetCompany('Tapestry')
nets={}
def net(n):
    if n not in nets:
        ni=pcbnew.NETINFO_ITEM(b,n); b.Add(ni); nets[n]=ni
    return nets[n]
for p in design.PARTS:
    lib,name=p['fp'].split(':')
    path=f'{OUT}/tapestry.pretty' if lib=='tapestry' else FPLIB+lib+'.pretty'
    fp=pcbnew.FootprintLoad(path,name)
    assert fp, p['fp']
    fp.SetReference(p['ref']); fp.SetValue(p['value'])
    b.Add(fp)
    fp.SetPosition(V(*p['at'])); fp.SetOrientationDegrees(p['rot'])
    fp.SetPath(pcbnew.KIID_PATH('/'+uu[p['ref']]))
    if p.get('lcsc'): fp.SetProperty('LCSC',p['lcsc'])
    for k in ('MPN','Manufacturer','Description'):
        if p[{'MPN':'mpn','Manufacturer':'mfr','Description':'desc'}[k]]:
            fp.SetProperty(k,p[{'MPN':'mpn','Manufacturer':'mfr','Description':'desc'}[k]])
    if p['dnp']:
        fp.SetAttributes(fp.GetAttributes()|pcbnew.FP_EXCLUDE_FROM_POS_FILES|pcbnew.FP_EXCLUDE_FROM_BOM)
    if p['ref'].startswith('H'):
        fp.Reference().SetVisible(False); fp.Value().SetVisible(False)
    for pad in fp.Pads():
        n=p['pins'].get(pad.GetNumber())
        if n: pad.SetNet(net(n))
# outline: rounded rectangle
W,H,R=design.BOARD_W,design.BOARD_H,2.0
def seg(x1,y1,x2,y2,layer=pcbnew.Edge_Cuts,w=0.1):
    s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetStart(V(x1,y1)); s.SetEnd(V(x2,y2)); s.SetLayer(layer); s.SetWidth(mm(w)); b.Add(s)
def arc(cx,cy,sx,sy,ang):
    s=pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_ARC); s.SetCenter(V(cx,cy)); s.SetStart(V(sx,sy)); s.SetArcAngleAndEnd(pcbnew.EDA_ANGLE(ang,pcbnew.DEGREES_T)); s.SetLayer(pcbnew.Edge_Cuts); s.SetWidth(mm(0.1)); b.Add(s)
seg(R,0,W-R,0); seg(W,R,W,H-R); seg(W-R,H,R,H); seg(0,H-R,0,R)
arc(W-R,R,W-R,0,90); arc(W-R,H-R,W,H-R,90); arc(R,H-R,R,H,90); arc(R,R,0,R,90)
# antenna keep-out (both copper layers)
def poly(pts):
    sp=pcbnew.SHAPE_POLY_SET(); sp.NewOutline()
    for x,y in pts: sp.Append(pcbnew.FromMM(x+OX),pcbnew.FromMM(y+OY))
    return sp
x0,y0,x1,y1=design.KEEPOUT
z=pcbnew.ZONE(b); z.SetIsRuleArea(True); ls=pcbnew.LSET(); ls.AddLayer(pcbnew.F_Cu); ls.AddLayer(pcbnew.B_Cu); z.SetLayerSet(ls)
z.SetDoNotAllowCopperPour(True); z.SetDoNotAllowTracks(True); z.SetDoNotAllowVias(True); z.SetDoNotAllowPads(False); z.SetDoNotAllowFootprints(False)
z.SetZoneName('ANTENNA_KEEPOUT'); ol=z.Outline(); ol.NewOutline()
for x,y in [(x0,y0),(x1,y0),(x1,y1),(x0,y1)]: ol.Append(pcbnew.FromMM(x+OX),pcbnew.FromMM(y+OY))
b.Add(z)
# silkscreen
def text(s,x,y,size=1.0,rot=0,layer=pcbnew.F_SilkS,bold=False,just=0):
    t=pcbnew.PCB_TEXT(b); t.SetText(s); t.SetPosition(V(x,y)); t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size),mm(size))); t.SetTextThickness(mm(size*0.15 if not bold else size*0.2))
    t.SetTextAngleDegrees(rot)
    if just<0: t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    b.Add(t)
text('TAPESTRY',89,40,2.0,90,bold=True)
text('carrier rev A-test',93,40,1.0,90)
text('2026-12  first spin',95.5,40,0.8,90)
text('SD MODULE',75.4,7.4,1.0)
text('G V MI MO CK CS',75.4,1.5,0.8)
text('NFC FIGURE',15,34.6,0.8); text('NFC CARD',26,34.6,0.8)
text('GND 3V3 SDA SCL',15,28.6,0.0001) if False else None
text('PWR',31,11.3,0.8)
text('IN SYS GND',38.5,1.5,0.8)
text('3V3 G 8 9 14 1',28.4,77.6,0.8)
for ref,net_,label,cx,cy in design.BTN:
    text(label,cx,cy+7.6,1.0)
text('Back',50,8,1.2,layer=pcbnew.B_SilkS) if False else None
pcbnew.SaveBoard(f'{OUT}/tapestry-carrier.kicad_pcb', b)
print('pcb saved', len(list(b.GetFootprints())),'footprints', len(nets),'nets')
