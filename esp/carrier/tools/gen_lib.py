import os, uuid, design
OUT=os.environ.get('OUT','out')
os.makedirs(f'{OUT}/tapestry.pretty',exist_ok=True)
def u(): return str(uuid.uuid4())
def txt(layer,s,x,y,size=1.0,rot=0,kind='user',hide=False):
    return f'  (fp_text {kind} "{s}" (at {x:.3f} {y:.3f} {rot}) (layer "{layer}"){" hide" if hide else ""}\n    (effects (font (size {size} {size}) (thickness {size*0.15:.3f}))) (tstamp {u()}))\n'
def line(layer,x1,y1,x2,y2,w=0.12):
    return f'  (fp_line (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) (stroke (width {w}) (type solid)) (layer "{layer}") (tstamp {u()}))\n'
def rect(layer,x1,y1,x2,y2,w=0.12):
    return f'  (fp_rect (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) (stroke (width {w}) (type solid)) (fill none) (layer "{layer}") (tstamp {u()}))\n'
def pad(num,x,y,shape='circle',size=1.7,drill=1.0):
    return f'  (pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size {size} {size}) (drill {drill}) (layers "*.Cu" "*.Mask") (tstamp {u()}))\n'

# ---- DevKitC-1 dual-row socket footprint ----
P=2.54; RA=22.86; RB=25.4
s=f'(footprint "ESP32-S3-DevKitC-1_Socket_DualRow" (version 20221018) (generator pcbnew)\n  (layer "F.Cu")\n'
s+='  (descr "ESP32-S3-DevKitC-1 on two 1x22 female sockets. J1 row fixed; J3 side has two rows (22.86 mm = Espressif, 25.4 mm = wide clones), pads paired. Solder the J3 socket in whichever row fits.")\n  (tags "ESP32-S3 DevKitC devkit socket")\n  (attr through_hole)\n'
s+=txt('F.SilkS','REF**',-27,-3.2,1.0,kind='reference')+txt('F.Fab','ESP32-S3-DevKitC-1',-27,12.5,1.0,kind='value')
for n in range(1,23):
    s+=pad(n,-(n-1)*P,0,'rect' if n==1 else 'circle')
for n in range(23,45):
    x=-(n-23)*P
    s+=pad(n,x,RA,'rect' if n==23 else 'circle'); s+=pad(n,x,RB,'rect' if n==23 else 'circle')
L=-21*P
# silk outlines around rows
s+=rect('F.SilkS',L-1.4,-1.4,1.4,1.4)+rect('F.SilkS',L-1.4,RA-1.4,1.4,RB+1.4)
s+=txt('F.SilkS','J1',2.9,0,0.9)+txt('F.SilkS','22.86',4.1,RA,0.8)+txt('F.SilkS','25.4',3.8,RB,0.8)
s+=txt('F.SilkS','USB END',L-2.6,12.7,1.0,90)+txt('F.SilkS','ANTENNA >',8.5,12.7,1.0,90)
s+=txt('F.SilkS','3V3',0,-2.6,0.8)+txt('F.SilkS','GND',L,-2.6,0.8)
# fab: genuine (25.4 wide) and wide clone
s+=rect('F.Fab',L-6.0,-1.27,4.8,RA+1.27,0.1)+rect('F.Fab',L-6.0,-1.27,4.8,RB+1.27,0.1)
s+=rect('F.CrtYd',L-6.2,-1.6,5.0,RB+1.6,0.05)
s+=')\n'
open(f'{OUT}/tapestry.pretty/ESP32-S3-DevKitC-1_Socket_DualRow.kicad_mod','w').write(s)

# ---- MAX98357A breakout socket ----
s='(footprint "MAX98357A_Breakout_Socket" (version 20221018) (generator pcbnew)\n  (layer "F.Cu")\n'
s+='  (descr "Adafruit MAX98357A breakout (3006) on a 1x7 female socket, Adafruit pin order. Module outline on F.Fab")\n  (tags "MAX98357A I2S amplifier breakout")\n  (attr through_hole)\n'
s+=txt('F.SilkS','REF**',-3.3,0,1.0,90,kind='reference')+txt('F.Fab','MAX98357A',7.62,-9,1.0,kind='value')
names=['LRC','BCLK','DIN','GAIN','SD','GND','VIN']
for i,nm in enumerate(names):
    s+=pad(i+1,i*P,0,'rect' if i==0 else 'circle')
    s+=txt('F.SilkS',nm,i*P,-2.9,0.8,90)
s+=rect('F.SilkS',-1.4,-1.4,6*P+1.4,1.4)
s+=rect('F.Fab',-1.28,-18.0,16.52,1.27,0.1)
s+=rect('F.CrtYd',-1.8,-1.8,6*P+1.8,1.8,0.05)
s+=')\n'
open(f'{OUT}/tapestry.pretty/MAX98357A_Breakout_Socket.kicad_mod','w').write(s)

# ---- symbol: DevKit ----
def spin(num,name,x,y,ang):
    return f'      (pin passive line (at {x} {y} {ang}) (length 2.54)\n        (name "{name}" (effects (font (size 1.27 1.27))))\n        (number "{num}" (effects (font (size 1.27 1.27))))\n      )\n'
H=22*2.54
sym='(kicad_symbol_lib (version 20220914) (generator tapestry_gen)\n'
sym+='  (symbol "ESP32-S3-DevKitC-1" (in_bom yes) (on_board yes)\n'
sym+='    (property "Reference" "U" (at 0 30.48 0) (effects (font (size 1.27 1.27))))\n'
sym+='    (property "Value" "ESP32-S3-DevKitC-1" (at 0 -30.48 0) (effects (font (size 1.27 1.27))))\n'
sym+='    (property "Footprint" "tapestry:ESP32-S3-DevKitC-1_Socket_DualRow" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))\n'
sym+='    (property "Datasheet" "https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide.html" (at 0 0 0) (effects (font (size 1.27 1.27)) hide))\n'
sym+='    (symbol "ESP32-S3-DevKitC-1_0_1"\n      (rectangle (start -12.7 29.21) (end 12.7 -29.21) (stroke (width 0.254) (type default)) (fill (type background)))\n'
sym+='      (text "J1" (at -8.89 30.48 0) (effects (font (size 1.27 1.27))))\n      (text "J3" (at 8.89 30.48 0) (effects (font (size 1.27 1.27))))\n    )\n'
sym+='    (symbol "ESP32-S3-DevKitC-1_1_1"\n'
for i,nm in enumerate(design.J1_NAMES):
    sym+=spin(i+1,nm,-15.24,26.67-i*2.54,0)
for i,nm in enumerate(design.J3_NAMES):
    sym+=spin(i+23,nm,15.24,26.67-i*2.54,180)
sym+='    )\n  )\n)\n'
open(f'{OUT}/tapestry.kicad_sym','w').write(sym)
open(f'{OUT}/sym-lib-table','w').write('(sym_lib_table\n  (lib (name "tapestry")(type "KiCad")(uri "${KIPRJMOD}/tapestry.kicad_sym")(options "")(descr "Tapestry carrier parts"))\n)\n')
open(f'{OUT}/fp-lib-table','w').write('(fp_lib_table\n  (lib (name "tapestry")(type "KiCad")(uri "${KIPRJMOD}/tapestry.pretty")(options "")(descr "Tapestry carrier footprints"))\n)\n')
print('lib ok')
