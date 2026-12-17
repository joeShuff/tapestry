import re, sys, design
src,dst=sys.argv[1],sys.argv[2]
s=open(src).read()
OX,OY=50,50
def X(x): return f'{(x+OX)*1000:.0f}'
def Y(y): return f'{-(y+OY)*1000:.0f}'
x0,y0,x1,y1=design.KEEPOUT
s=s.replace('    (via "Via[0-1]_600:300_um")\n    (rule\n      (width 200)\n      (clearance 200.1)',
            f'    (keepout "" (rect signal {X(x0)} {Y(y1)} {X(x1)} {Y(y0)}))\n    (via "Via[0-1]_800:400_um")\n    (rule\n      (width 250)\n      (clearance 200.1)',1)
s=s.replace('    (padstack "Via[0-1]_600:300_um"','    (padstack "Via[0-1]_800:400_um"\n      (shape (circle F.Cu 800))\n      (shape (circle B.Cu 800))\n      (attach off)\n    )\n    (padstack "Via[0-1]_600:300_um"',1)
i=s.index('    (class kicad_default')
# find end of class block
depth=0
for j in range(i,len(s)):
    if s[j]=='(': depth+=1
    elif s[j]==')':
        depth-=1
        if depth==0: break
allnets=set(re.findall(r'\(net (\S+)\n',s))
special={}
for n,c in design.NETCLASSES.items():
    for net in c['nets']: special[net]=(n,c['width'],c['clearance'])
special['GND']=('Ground',0.4,0.2)
for n in ['BCLK_MCU','LRC_MCU','DIN_MCU','I2S_BCLK','I2S_LRC','I2S_DIN']: special[n]=('I2S',0.25,0.2)
blocks=[]
groups={}
for net in allnets:
    k=special.get(net,('Default',0.25,0.2))
    groups.setdefault(k,[]).append(net)
for (name,w,cl),nets in groups.items():
    blocks.append(f'    (class {name} {" ".join(sorted(nets))}\n      (circuit\n        (use_via Via[0-1]_{"800:400" if name not in ("Default","I2S") else "600:300"}_um){chr(10)+"        (use_layer F.Cu)" if name=="I2S" else ""}\n      )\n      (rule\n        (width {w*1000:.0f})\n        (clearance {cl*1000+0.1:.1f})\n      )\n    )')
s=s[:i]+'\n'.join(blocks)+s[j+1:]
open(dst,'w').write(s)
print('classes:',{k[0]:len(v) for k,v in groups.items()})
