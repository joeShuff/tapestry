#!/bin/bash
set -e
cd "${OUTDIR:-out}"
rm -rf fab && mkdir -p fab/gerbers
PCB=tapestry-carrier.kicad_pcb
kicad-cli pcb export gerbers -o fab/gerbers/ -l F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts --subtract-soldermask $PCB >/dev/null
kicad-cli pcb export drill -o fab/gerbers/ --format excellon --excellon-separate-th $PCB >/dev/null
kicad-cli pcb export pos -o fab/pos-raw.csv --side front --format csv --units mm --smd-only $PCB >/dev/null
kicad-cli sch export pdf -o fab/tapestry-carrier-schematic.pdf tapestry-carrier.kicad_sch >/dev/null
( cd fab/gerbers && zip -q ../tapestry-carrier-revA-test-gerbers.zip * )
ls fab fab/gerbers
