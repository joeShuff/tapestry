import sys, xml.etree.ElementTree as ET, design
t=ET.parse(sys.argv[1]).getroot()
sch={}
for n in t.iter('net'):
    nm=n.get('name').lstrip('/')
    for nd in n.iter('node'):
        sch[(nd.get('ref'),nd.get('pin'))]=nm
want={}
for p in design.PARTS:
    for pin,net in p['pins'].items(): want[(p['ref'],pin)]=net
bad=0
for k,v in want.items():
    if sch.get(k)!=v: print('MISMATCH',k,'want',v,'sch',sch.get(k)); bad+=1
for k,v in sch.items():
    if k not in want and not v.startswith('unconnected'): print('EXTRA',k,v); bad+=1
print('parity mismatches:',bad, 'pins checked:',len(want))
