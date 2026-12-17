import csv, os, design, collections
OUT=os.environ.get('OUT','out'); fab=f'{OUT}/fab'
groups=collections.OrderedDict()
for p in design.PARTS:
    if p['typ']=='NONE' or p['lib'].startswith('Jumper:'): continue
    key=('' if p['ref'].startswith(('SW','Q2','Q3','R12','R13')) else p['value'],p['fp'],p['mpn'],p['dnp'])
    groups.setdefault(key,[]).append(p)
rows=[]
for i,((val,fp,mpn,dnp),ps) in enumerate(sorted(groups.items(),key=lambda kv:(kv[0][3],kv[1][0]['typ'],kv[1][0]['ref'])),1):
    p=ps[0]
    refs=",".join(sorted((q['ref'] for q in ps),key=lambda r:(r.rstrip('0123456789'),int(''.join(c for c in r if c.isdigit()) or 0))))
    desc=p['desc'] or val
    if p['ref'].startswith('SW'): val='Tactile 12 mm'; desc='12 mm tactile switch, THT (add 12 mm key caps)'
    if p['ref'] in('Q2','Q3'): val='AO3401A'; desc='P-FET high-side switch for each reader 3.3 V (GPIO21/47 high = off)'
    if p['ref'] in('R12','R13'): val='10k'; desc='Gate pull-down, keeps readers powered by default'
    rows.append([i,len(ps),refs,mpn,p['mfr'],f"{val} - {desc}",fp.split(':')[1],p['typ'],"DNF (do not fit)" if dnp else "",p.get("lcsc","")])
with open(f'{fab}/tapestry-carrier-BOM.csv','w',newline='') as f:
    w=csv.writer(f); w.writerow(["Line#","Qty","Designator","MPN","Manufacturer","Description","Package","Type","Fit","LCSC"]); w.writerows(rows)
# JLCPCB assembly BOM: fitted SMD parts with LCSC numbers
jl=collections.OrderedDict()
for p in design.PARTS:
    if p['dnp'] or p['typ']!='SMD' or p['lib'].startswith('Jumper:'): continue
    jl.setdefault((p['lcsc'],p['fp']),[]).append(p)
with open(f'{fab}/tapestry-carrier-BOM-JLCPCB.csv','w',newline='') as f:
    w=csv.writer(f); w.writerow(["Comment","Designator","Footprint","LCSC Part #","Basic/Extended"])
    for (lc,fp),ps in jl.items():
        w.writerow([ps[0]['value'] if not ps[0]['ref'].startswith('Q') else ps[0]['mpn'],",".join(q['ref'] for q in ps),fp.split(':')[1],lc,"Basic" if ps[0]['basic'] else "Extended"])
# off-board / loose parts
extra=[["2","PinSocket 1x22 2.54 mm female header (for U1)","Sullins PPTC221LFBN-RC or any"],
       ["1","PinSocket 1x07 2.54 mm female header (for U2)","any"],
       ["1","PinSocket 1x06 2.54 mm female header (for J5)","any"],
       ["1","PinHeader 1x06 2.54 mm male header (J7)","any"],
       ["6","12 mm key caps for B3F-4055","Omron B32-1000 or any"],
       ["2","JST-PH 4 pin cable, 100-150 mm (reader leads)","pre-crimped PH 2.0 mm"]]
with open(f'{fab}/tapestry-carrier-BOM-extras.csv','w',newline='') as f:
    w=csv.writer(f); w.writerow(["Qty","Item","Suggested part"]); w.writerows(extra)
JLC_OFFSET={'J1':(0.9,0.0)}
# JLCPCB's SOT-23 / SOT-223 models are 180 deg from KiCad's (seen in their preview)
JLC_ROT={'Package_TO_SOT_SMD:SOT-23':180,'Package_TO_SOT_SMD:SOT-223-3_TabPin2':180}
FPOF={p['ref']:p['fp'] for p in design.PARTS}
# CPL in PCBWay/JLC format, SMD only, fitted only
dnp={p['ref'] for p in design.PARTS if p['dnp']}
with open(f'{fab}/pos-raw.csv') as f, open(f'{fab}/tapestry-carrier-CPL.csv','w',newline='') as g:
    r=csv.DictReader(f); w=csv.writer(g); w.writerow(["Designator","Mid X","Mid Y","Layer","Rotation"])
    for row in r:
        if row['Ref'] in dnp: continue
        # Same coordinate frame as the Gerbers (KiCad absolute, Y up), so JLCPCB/PCBWay overlay them directly.
        x=float(row['PosX']); y=float(row['PosY'])
        # JLCPCB's model for C3151650 (USB4125-GF-A) has its origin about 0.9 mm further
        # towards the mating face than KiCad's footprint origin (seen in JLCPCB's 3D preview:
        # model shifted towards the board edge). J1 faces -X, so move the centroid +X.
        x+=JLC_OFFSET.get(row['Ref'],(0,0))[0]; y+=JLC_OFFSET.get(row['Ref'],(0,0))[1]
        w.writerow([row['Ref'],f"{x:.3f}mm",f"{y:.3f}mm","Top",f"{(float(row['Rot'])+JLC_ROT.get(FPOF[row['Ref']],0))%360:.0f}"])
os.remove(f'{fab}/pos-raw.csv')
print(len(rows),'BOM lines')
