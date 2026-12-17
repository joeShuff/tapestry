import json, os, design
OUT=os.environ.get('OUT','out')
def nc(name,w,cl,vd,vdr):
    return {"name":name,"clearance":cl,"track_width":w,"via_diameter":vd,"via_drill":vdr,"bus_width":12,"line_style":0,
            "microvia_diameter":0.3,"microvia_drill":0.1,"diff_pair_gap":0.25,"diff_pair_via_gap":0.25,"diff_pair_width":0.2,
            "pcb_color":"rgba(0, 0, 0, 0.000)","schematic_color":"rgba(0, 0, 0, 0.000)","wire_width":6}
classes=[nc("Default",0.25,0.2,0.6,0.3)]
pats=[]
for n,c in design.NETCLASSES.items():
    classes.append(nc(n,c['width'],c['clearance'],c['via_d'],c['via_drill']))
    pats+= [{"netclass":n,"pattern":net} for net in c['nets']]
classes.append(nc("Ground",0.5,0.2,0.6,0.3)); pats.append({"netclass":"Ground","pattern":"GND"})
pro={"board":{"design_settings":{"defaults":{"board_outline_line_width":0.1,"copper_line_width":0.2,"copper_text_size_h":1.5,"copper_text_size_v":1.5,"copper_text_thickness":0.3,"other_line_width":0.15,"silk_line_width":0.15,"silk_text_size_h":1.0,"silk_text_size_v":1.0,"silk_text_thickness":0.15},
      "rules":{"min_clearance":0.2,"min_track_width":0.2,"min_via_diameter":0.6,"min_through_hole_diameter":0.3,"min_via_annular_width":0.13,"min_copper_edge_clearance":0.4,"min_hole_clearance":0.25,"min_hole_to_hole":0.25,"min_silk_clearance":0.0,"min_text_height":0.6,"min_text_thickness":0.08,"solder_mask_to_copper_clearance":0.0},
      "rule_severities":{"silk_overlap":"ignore","silk_over_copper":"warning","silk_edge_clearance":"warning","lib_footprint_issues":"ignore","lib_footprint_mismatch":"ignore","text_height":"warning","text_thickness":"warning"},
      "track_widths":[0.0,0.25,0.5,1.0],"via_dimensions":[{"diameter":0.0,"drill":0.0},{"diameter":0.6,"drill":0.3},{"diameter":0.9,"drill":0.45}]}},
     "meta":{"filename":"tapestry-carrier.kicad_pro","version":1},
     "net_settings":{"classes":classes,"meta":{"version":3},"net_colors":None,"netclass_assignments":None,"netclass_patterns":pats},
     "pcbnew":{"last_paths":{"gencad":"","idf":"","netlist":"","specctra_dsn":"","step":"","vrml":""},"page_layout_descr_file":""},
     "schematic":{"legacy_lib_dir":"","legacy_lib_list":[]},
     "sheets":[["",""]],"text_variables":{}}
json.dump(pro,open(f'{OUT}/tapestry-carrier.kicad_pro','w'),indent=2)
