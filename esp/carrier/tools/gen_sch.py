import os, sys, uuid, math, copy
sys.path.insert(0, os.path.dirname(__file__))
from sexp import parse, dump, find, Sym
import design
OUT=os.environ.get('OUT','out')
LIBDIR='/usr/share/kicad/symbols/'
def u(): return str(uuid.uuid4())
_libcache={}
def libsyms(lib):
    if lib not in _libcache:
        path = f'{OUT}/tapestry.kicad_sym' if lib=='tapestry' else LIBDIR+lib+'.kicad_sym'
        d=parse(open(path).read())[0]
        _libcache[lib]={s[1]:s for s in find(d,'symbol')}
    return _libcache[lib]
def resolve(lib_id):
    lib,name=lib_id.split(':')
    s=copy.deepcopy(libsyms(lib)[name])
    ext=find(s,'extends')
    if ext:
        parent=resolve(f'{lib}:{ext[0][1]}')
        pname=parent[1].split(':')[1]
        props={p[1]:p for p in find(s,'property')}
        out=[Sym('symbol'), lib_id]
        for item in parent[2:]:
            if isinstance(item,list) and item and item[0]=='property' and item[1] in props:
                out.append(props.pop(item[1]))
            elif isinstance(item,list) and item and item[0]=='symbol':
                it=copy.deepcopy(item); it[1]=it[1].replace(pname, name, 1); out.append(it)
            else: out.append(item)
        # extra props of child
        idx=max(i for i,x in enumerate(out) if isinstance(x,list) and x and x[0]=='property')
        for p in props.values(): idx+=1; out.insert(idx,p)
        return out
    s[1]=lib_id
    return s
def pins_of(sym):
    res=[]
    def walk(x):
        for i in x:
            if isinstance(i,list):
                if i and i[0]=='pin':
                    at=find(i,'at')[0]; num=find(i,'number')[0][1]
                    res.append((num,float(at[1]),float(at[2]),float(at[3]) if len(at)>3 else 0.0))
                else: walk(i)
    walk(sym)
    return res

G=2.54
def snap(v): return round(v/1.27)*1.27
items=[]; libs={}
groups=[("power","USB-C power input, protection and power path"),("reg","3.3 V regulator (readers) and 3V3 link"),
        ("dev","DevKit 5 V branch (ferrite + Schottky)"),("mcu","ESP32-S3-DevKitC-1 (plug-in)"),
        ("audio","MAX98357A amp, I2S damping, gain and optional mute"),("nfc","PN532 readers: JST-PH cables, switched 3.3 V supply"),
        ("sd","microSD breakout (5 V module)"),("btn","Buttons (internal pull-ups)"),("spare","Spare GPIO, mounting holes")]
# region layout: page A2 594x420
regions={"power":(10,12,215,0),"reg":(220,12,310,0),"dev":(315,12,410,0),
         "mcu":(10,110,115,0),"audio":(120,110,265,0),"nfc":(270,110,410,0),
         "sd":(10,240,75,0),"btn":(80,240,215,0),"spare":(220,240,298,0)}
real={}
labels_out=[]; wires=[]; ncs=[]; texts=[]; symbols=[]
for g,title in groups:
    x0,y0,x1,y1=regions[g]
    texts.append((title,x0,y0+3))
    cx=x0+8; cy=y0+16; rowh=0
    for p in [p for p in design.PARTS if p['grp']==g]:
        lid=p['lib']
        if lid not in libs: libs[lid]=resolve(lid)
        pins=pins_of(libs[lid])
        # extents
        def ext(sx,sy):
            xs=[];ys=[]
            for num,px,py,a in pins:
                ex,ey=sx+px,sy-py
                ox,oy=-math.cos(math.radians(a)),math.sin(math.radians(a))
                net=p['pins'].get(num,'')
                L=2.54+len(net)*1.05+1.5
                xs+= [ex,ex+ox*L]; ys+=[ey,ey+oy*L]
            if not pins: xs=[sx-3,sx+3]; ys=[sy-3,sy+3]
            x0_,x1_=min(xs)-2,max(xs)+2
            if p['lib'].startswith(('Device','Jumper')) and x1_-x0_<16: x1_=x0_+16
            return x0_,x1_,min(ys)-4,max(ys)+4
        a,b,c,d=ext(0,0)
        w=b-a; h=d-c
        if cx+w>x1: cx=x0+8; cy+=rowh+4; rowh=0
        sx=snap(cx-a); sy=snap(cy-c)
        cx+=w+4; rowh=max(rowh,h)
        symbols.append((p,sx,sy,pins))
        seen=set()
        for num,px,py,ang in pins:
            ex,ey=sx+px,sy-py
            net=p['pins'].get(num)
            key=(round(ex,2),round(ey,2))
            if not net:
                if key not in seen: ncs.append((ex,ey)); seen.add(key)
                continue
            if key in seen: continue
            seen.add(key)
            ox,oy=-round(math.cos(math.radians(ang))),round(math.sin(math.radians(ang)))
            lx,ly=ex+ox*G,ey+oy*G
            wires.append((ex,ey,lx,ly))
            lang={(1,0):0,(-1,0):180,(0,-1):90,(0,1):270}[(ox,oy)]
            labels_out.append((net,lx,ly,lang))
    real[g]=(x0,y0,x1,cy+rowh+2)

root=u()
o=[]
o.append(f'(kicad_sch (version 20230121) (generator eeschema)\n\n  (uuid {root})\n\n  (paper "A3")\n\n')
o.append('  (title_block\n    (title "Tapestry carrier - test board")\n    (date "2026-12-11")\n    (rev "A-test")\n    (company "Tapestry")\n    (comment 1 "First spin: hand-solderable, USB powered, battery ready")\n    (comment 2 "Card reader I2C GPIO10/11, figure reader GPIO12/13, reader power GPIO21/47 (high = off)")\n  )\n\n')
o.append('  (lib_symbols\n')
for lid,s in libs.items():
    o.append('    '+dump(s,2)+'\n')
o.append('  )\n\n')
for (ex,ey,lx,ly) in wires:
    o.append(f'  (wire (pts (xy {ex:.2f} {ey:.2f}) (xy {lx:.2f} {ly:.2f}))\n    (stroke (width 0) (type default))\n    (uuid {u()})\n  )\n')
for (x,y) in ncs:
    o.append(f'  (no_connect (at {x:.2f} {y:.2f}) (uuid {u()}))\n')
for (net,x,y,a) in labels_out:
    just='left' if a in (0,90) else 'right'
    o.append(f'  (label "{net}" (at {x:.2f} {y:.2f} {a}) (fields_autoplaced)\n    (effects (font (size 1.27 1.27)) (justify {just} bottom))\n    (uuid {u()})\n  )\n')
for (t,x,y) in texts:
    o.append(f'  (text "{t}" (at {x:.2f} {y:.2f} 0)\n    (effects (font (size 2.54 2.54) (thickness 0.508) bold) (justify left bottom))\n    (uuid {u()})\n  )\n')
for g,(x0,y0,x1,y1) in real.items():
    o.append(f'  (rectangle (start {x0} {y0}) (end {x1} {y1})\n    (stroke (width 0) (type dash))\n    (fill (type none))\n    (uuid {u()})\n  )\n')
notes=["Notes:",
 "1. GPIO21 / GPIO47 HIGH turns the card / figure reader's 3.3 V off,",
 "   so firmware can power-cycle a hung PN532. Floating or LOW = on.",
 "2. Q1, R6, R7 (amp mute) not fitted. Fit them only once the",
 "   firmware drives GPIO18 LOW to unmute.",
 "3. JP2 open: DevKit runs from its own regulator via its 5V pin.",
 "   Bridge JP2 only if the DevKit's 5V pin does not power it.",
 "4. The microSD breakout runs from +5V_SYS (own regulator).",
 "5. U1 J3 side has two rows (22.86 / 25.4 mm): solder the socket",
 "   in whichever row fits the DevKit."]
for i,n in enumerate(notes):
    o.append(f'  (text "{n}" (at 140 {300+ (i*0)} 0)\n    (effects (font (size 1.5 1.5)) (justify left bottom))\n    (uuid {u()})\n  )\n' if False else '')
y=8
for i,n in enumerate(notes):
    o.append(f'  (text "{n}" (at 15 {412+ i*0 if False else 0} 0)\n' if False else '')
# put notes under the title block area left
for i,n in enumerate(notes):
    o.append(f'  (text "{n}" (at 215 {380+i*0} 0)\n' if False else '')
noteblock="\\n".join(notes)
o.append(f'  (text "{noteblock}" (at 12 205 0)\n    (effects (font (size 1.27 1.27)) (justify left bottom))\n    (uuid {u()})\n  )\n')
symuuids={}
for (p,sx,sy,pins) in symbols:
    hide_ref = p['lib'].startswith('Mechanical') and False
    suid=u(); symuuids[p['ref']]=suid
    o.append(f'  (symbol (lib_id "{p["lib"]}") (at {sx:.2f} {sy:.2f} 0) (unit 1)\n    (in_bom {"no" if p["typ"]=="NONE" else "yes"}) (on_board yes) (dnp {"yes" if p["dnp"] else "no"})\n    (uuid {suid})\n')
    ys = min([sy-py for _,px,py,_ in pins]+[sy])-1.5
    ye = max([sy-py for _,px,py,_ in pins]+[sy])+1.5
    xr = sx+ (3.5 if p['lib'].startswith(('Device','Jumper')) else 0)
    fields=[("Reference",p['ref'],xr,ys if not p['lib'].startswith('Device') else sy-1.27,False),
            ("Value",p['value'],xr,ye if not p['lib'].startswith('Device') else sy+1.27,False),
            ("Footprint",p['fp'],sx,sy,True),("Datasheet","~",sx,sy,True),
            ("MPN",p['mpn'],sx,sy,True),("LCSC",p.get('lcsc',''),sx,sy,True),("Manufacturer",p['mfr'],sx,sy,True),("Description",p['desc'],sx,sy,True)]
    for k,v,fx,fy,hid in fields:
        just=' (justify left)' if p['lib'].startswith(('Device','Jumper')) and k in ('Reference','Value') else ''
        o.append(f'    (property "{k}" "{v}" (at {fx:.2f} {fy:.2f} 0)\n      (effects (font (size 1.27 1.27)){just}{" hide" if hid else ""})\n    )\n')
    for num in sorted(set(n for n,_,_,_ in pins)):
        o.append(f'    (pin "{num}" (uuid {u()}))\n')
    o.append(f'    (instances\n      (project "tapestry-carrier"\n        (path "/{root}"\n          (reference "{p["ref"]}") (unit 1)\n        )\n      )\n    )\n  )\n')
o.append('\n  (sheet_instances\n    (path "/" (page "1"))\n  )\n)\n')
open(f'{OUT}/tapestry-carrier.kicad_sch','w').write(''.join(o))
print('sch ok', len(symbols), 'symbols', len(labels_out),'labels')

import json
json.dump(symuuids,open(f'{OUT}/.symuuids.json','w'))
