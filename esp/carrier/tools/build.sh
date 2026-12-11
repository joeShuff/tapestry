#!/bin/bash
# Regenerates the whole carrier board from design.py: libraries, schematic, PCB, autoroute, pours, DRC and fab outputs.
# Needs: KiCad 7+ (kicad-cli and the pcbnew Python module), Java 25 + Freerouting 2.6 jar (FREEROUTING_JAR), Python 3.
# Writes into a scratch folder (OUT, default ./out); copy the results into ../kicad and ../fab when happy.
set -e
cd "$(dirname "$0")"
export OUT=${OUT:-out}
PY=${KICAD_PYTHON:-/usr/bin/python3}      # the Python that can "import pcbnew"
JAVA=${JAVA:-java}
: "${FREEROUTING_JAR:?set FREEROUTING_JAR to freerouting-2.6.0-executable.jar (Maven Central: app.freerouting:freerouting)}"
python3 gen_lib.py; python3 gen_sch.py; python3 write_pro.py
kicad-cli sch export netlist -o "$OUT/netlist.xml" --format kicadxml "$OUT/tapestry-carrier.kicad_sch" >/dev/null
python3 parity.py "$OUT/netlist.xml"
$PY build_pcb.py
$PY export_dsn.py "$OUT/tapestry-carrier.kicad_pcb" "$OUT/raw.dsn"
python3 dsn_fix.py "$OUT/raw.dsn" /tmp/carrier.dsn
$JAVA -jar "$FREEROUTING_JAR" -de /tmp/carrier.dsn -do /tmp/carrier.ses -mp 40 --gui.enabled=false
$PY finish_pcb.py
$PY drc.py "$OUT/tapestry-carrier.kicad_pcb" "$OUT/drc.rpt"; grep '^\*\*' "$OUT/drc.rpt"
OUTDIR="$OUT" bash export.sh
python3 make_bom.py
