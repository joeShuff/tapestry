"""Single source of truth for the Tapestry carrier test board (rev A-test).
Every part: ref, symbol, value, footprint, pin->net map, board placement (mm, board-local, y down), rotation, extra fields."""

FP_R   = "Resistor_SMD:R_0805_2012Metric_Pad1.20x1.40mm_HandSolder"
FP_C   = "Capacitor_SMD:C_0805_2012Metric_Pad1.18x1.45mm_HandSolder"
FP_C12 = "Capacitor_SMD:C_1206_3216Metric_Pad1.33x1.80mm_HandSolder"

def P(ref, lib, value, fp, pins, at, rot=0, mpn="", mfr="", desc="", grp="misc", dnp=False, typ="SMD"):
    return dict(ref=ref, lib=lib, value=value, fp=fp, pins=pins, at=at, rot=rot,
                mpn=mpn, mfr=mfr, desc=desc, dnp=dnp, grp=grp, typ=typ)

# DevKitC-1 pin map (Espressif DevKitC-1 v1.1). J1 pins 1-22 -> pads 1-22, J3 pins 1-22 -> pads 23-44.
J1_NAMES = ["3V3","3V3","RST","GPIO4","GPIO5","GPIO6","GPIO7","GPIO15","GPIO16","GPIO17","GPIO18",
            "GPIO8","GPIO3","GPIO46","GPIO9","GPIO10","GPIO11","GPIO12","GPIO13","GPIO14","5V","GND"]
J3_NAMES = ["GND","TX/GPIO43","RX/GPIO44","GPIO1","GPIO2","GPIO42","GPIO41","GPIO40","GPIO39","GPIO38",
            "GPIO37","GPIO36","GPIO35","GPIO0","GPIO45","GPIO48","GPIO47","GPIO21","GPIO20","GPIO19","GND","GND"]

def u1pin(name, side="J1"):
    names = J1_NAMES if side=="J1" else J3_NAMES
    i = names.index(name)
    return str(i+1 if side=="J1" else i+23)

U1_NETS = {
  "1":"+3V3_DEV","2":"+3V3_DEV",
  u1pin("GPIO4"):"SD_CS", u1pin("GPIO5"):"SD_MOSI", u1pin("GPIO6"):"SD_SCK", u1pin("GPIO7"):"SD_MISO",
  u1pin("GPIO15"):"BCLK_MCU", u1pin("GPIO16"):"LRC_MCU", u1pin("GPIO17"):"DIN_MCU",
  u1pin("GPIO18"):"AMP_MUTE",
  u1pin("GPIO8"):"GPIO8", u1pin("GPIO9"):"GPIO9", u1pin("GPIO14"):"GPIO14",
  u1pin("GPIO10"):"I2C1_SDA", u1pin("GPIO11"):"I2C1_SCL",
  u1pin("GPIO12"):"I2C2_SDA", u1pin("GPIO13"):"I2C2_SCL",
  "21":"+5V_DEV","22":"GND","23":"GND","43":"GND","44":"GND",
  u1pin("GPIO1","J3"):"GPIO1", u1pin("GPIO2","J3"):"BTN_PWR", u1pin("GPIO42","J3"):"BTN_PLAY",
  u1pin("GPIO41","J3"):"BTN_BACK", u1pin("GPIO40","J3"):"BTN_FWD", u1pin("GPIO39","J3"):"BTN_VOLDN",
  u1pin("GPIO38","J3"):"BTN_VOLUP", u1pin("GPIO47","J3"):"NFC2_PWR_OFF", u1pin("GPIO21","J3"):"NFC1_PWR_OFF",
}

PARTS = [
 # ---------------- power input ----------------
 P("J1","Connector:USB_C_Receptacle_PowerOnly_6P","USB-C power in","Connector_USB:USB_C_Receptacle_GCT_USB4125-xx-x_6P_TopMnt_Horizontal",
   {"A9":"VBUS","B9":"VBUS","A12":"GND","B12":"GND","A5":"CC1","B5":"CC2","S1":"GND"}, (3.4,16), 270,
   "USB4125-GF-A","GCT","USB-C receptacle, power only, 6 pin","power"),
 P("R4","Device:R","5.1k",FP_R,{"1":"CC1","2":"GND"},(10.5,13),90,"RC0805FR-075K1L","Yageo","CC1 pull-down, 1%","power"),
 P("R5","Device:R","5.1k",FP_R,{"1":"CC2","2":"GND"},(10.5,19),90,"RC0805FR-075K1L","Yageo","CC2 pull-down, 1%","power"),
 P("F1","Device:Polyfuse","2A hold","Fuse:Fuse_1812_4532Metric_Pad1.30x3.40mm_HandSolder",{"1":"VBUS","2":"VBUS_F"},(16,9),0,
   "MF-MSMF200-2","Bourns","PTC resettable fuse 2 A hold, 1812","power"),
 P("D1","Diode:SMAJ5.0A","SMAJ5.0A","Diode_SMD:D_SMA_Handsoldering",{"1":"VBUS_F","2":"GND"},(18,15),0,
   "SMAJ5.0A","Littelfuse","TVS 5 V unidirectional, SMA","power"),
 P("C1","Device:C_Polarized","100uF 16V","Capacitor_THT:CP_Radial_D6.3mm_P2.50mm",{"1":"VBUS_F","2":"GND"},(24.5,9),0,
   "UVR1C101MED","Nichicon","Electrolytic 100 uF 16 V, 6.3 mm, 2.5 mm pitch","power",typ="THT"),
 P("C2","Device:C","10uF",FP_C,{"1":"VBUS_F","2":"GND"},(25.5,14.5),0,"CL21A106KOQNNNE","Samsung","10 uF 16 V X5R 0805","power"),
 P("JP1","Jumper:SolderJumper_2_Bridged","PWR_PATH","Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm",
   {"1":"VBUS_F","2":"+5V_SYS"},(31,9),0,"","","Power-path jumper, closed by default (cut for battery module)","power"),
 P("J2","Connector_Generic:Conn_01x03","BATT_PATH","Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
   {"1":"VBUS_F","2":"+5V_SYS","3":"GND"},(36,4),90,"","","1x3 pin header 2.54 mm (fit later, for battery module)","power",dnp=True,typ="THT"),
 # ---------------- 3.3 V regulator ----------------
 P("U3","Regulator_Linear:AMS1117-3.3","AMS1117-3.3","Package_TO_SOT_SMD:SOT-223-3_TabPin2",{"1":"GND","2":"+3V3","3":"+5V_SYS"},(54,10),0,
   "AMS1117-3.3","Advanced Monolithic Systems","3.3 V 1 A LDO, SOT-223","reg"),
 P("C10","Device:C","10uF",FP_C,{"1":"+5V_SYS","2":"GND"},(46,13),90,"CL21A106KOQNNNE","Samsung","10 uF 16 V X5R 0805","reg"),
 P("C11","Device:C","22uF",FP_C12,{"1":"+3V3","2":"GND"},(61,15),90,"CL31A226KAHNNNE","Samsung","22 uF 25 V X5R 1206","reg"),
 P("C12","Device:C","100nF",FP_C,{"1":"+3V3","2":"GND"},(58,17),90,"CL21B104KBCNNNC","Samsung","100 nF 50 V X7R 0805","reg"),
 P("JP2","Jumper:SolderJumper_2_Open","3V3_LINK","Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
   {"1":"+3V3","2":"+3V3_DEV"},(59,40),0,"","","Open by default. Bridge to run the DevKit from the carrier's 3.3 V if its 5V pin is dead","reg"),
 # ---------------- DevKit branch ----------------
 P("FB1","Device:FerriteBead_Small","600R@100MHz","Inductor_SMD:L_0805_2012Metric_Pad1.15x1.40mm_HandSolder",{"1":"+5V_SYS","2":"+5V_FB"},(4,25),90,
   "BLM21PG601SN1D","Murata","Ferrite bead 600 R @ 100 MHz 0805 (or 0 R link)","dev"),
 P("D2","Device:D_Schottky","SS34","Diode_SMD:D_SMA_Handsoldering",{"1":"+5V_DEV","2":"+5V_FB"},(4,33),270,
   "SS34","onsemi","Schottky 40 V 3 A, SMA (stops back-feed into the DevKit USB)","dev"),
 P("C5","Device:C","22uF",FP_C12,{"1":"+5V_DEV","2":"GND"},(8.5,39),0,"CL31A226KAHNNNE","Samsung","22 uF 25 V X5R 1206","dev"),
 P("C14","Device:C","100nF",FP_C,{"1":"+5V_DEV","2":"GND"},(13.5,41),0,"CL21B104KBCNNNC","Samsung","100 nF 50 V X7R 0805","dev"),
 # ---------------- DevKit ----------------
 P("U1","tapestry:ESP32-S3-DevKitC-1","ESP32-S3-DevKitC-1 N16R8","tapestry:ESP32-S3-DevKitC-1_Socket_DualRow",U1_NETS,(61.34,44),0,
   "","","Plug-in module on 2x 1x22 female headers (buy 2x PinSocket 1x22 2.54 mm)","mcu",typ="THT"),
 # ---------------- audio ----------------
 P("U2","Connector_Generic:Conn_01x07","MAX98357A breakout","tapestry:MAX98357A_Breakout_Socket",
   {"1":"I2S_LRC","2":"I2S_BCLK","3":"I2S_DIN","4":"AMP_GAIN","5":"AMP_SD","6":"GND","7":"+5V_SYS"},(34,36),0,
   "","","Adafruit 3006 or clone on a 1x7 female header (check clone pin order)","audio",typ="THT"),
 P("R1","Device:R","33R",FP_R,{"1":"BCLK_MCU","2":"I2S_BCLK"},(38.5,40),90,"RC0805FR-0733RL","Yageo","I2S series damping","audio"),
 P("R2","Device:R","33R",FP_R,{"1":"LRC_MCU","2":"I2S_LRC"},(41.5,40),90,"RC0805FR-0733RL","Yageo","I2S series damping","audio"),
 P("R3","Device:R","33R",FP_R,{"1":"DIN_MCU","2":"I2S_DIN"},(44.5,40),90,"RC0805FR-0733RL","Yageo","I2S series damping","audio"),
 P("C3","Device:C_Polarized","470uF 10V","Capacitor_THT:CP_Radial_D8.0mm_P3.50mm",{"1":"+5V_SYS","2":"GND"},(54,24),0,
   "UVR1A471MPD","Nichicon","Electrolytic 470 uF 10 V, 8 mm, 3.5 mm pitch (amp bulk)","audio",typ="THT"),
 P("C4","Device:C","10uF",FP_C,{"1":"+5V_SYS","2":"GND"},(53,33),90,"CL21A106KOQNNNE","Samsung","10 uF 16 V X5R 0805","audio"),
 P("C13","Device:C","100nF",FP_C,{"1":"+5V_SYS","2":"GND"},(56,33),90,"CL21B104KBCNNNC","Samsung","100 nF 50 V X7R 0805","audio"),
 P("JP3","Jumper:SolderJumper_3_Open","GAIN","Jumper:SolderJumper-3_P1.3mm_Open_RoundedPad1.0x1.5mm_NumberLabels",
   {"1":"GND","2":"AMP_GAIN","3":"+5V_SYS"},(42,30),0,"","","Amp gain: open 9 dB, 1-2 12 dB, 2-3 15 dB","audio"),
 P("Q1","Transistor_FET:2N7002","2N7002","Package_TO_SOT_SMD:SOT-23",{"1":"AMP_MUTE_G","2":"GND","3":"AMP_SD"},(47,25),0,
   "2N7002LT1G","onsemi","Amp mute FET. Fit only once firmware drives GPIO18 low to unmute","audio",dnp=True),
 P("R6","Device:R","100R",FP_R,{"1":"AMP_MUTE","2":"AMP_MUTE_G"},(38,25),0,"RC0805FR-07100RL","Yageo","Mute gate resistor","audio",dnp=True),
 P("R7","Device:R","100k",FP_R,{"1":"+3V3","2":"AMP_MUTE"},(38,21),0,"RC0805FR-07100KL","Yageo","Mute default-on pull-up","audio",dnp=True),
 # ---------------- NFC ----------------
 P("J6","Connector_Generic:Conn_01x04","NFC FIGURE","Connector_JST:JST_PH_B4B-PH-K_1x04_P2.00mm_Vertical",
   {"1":"GND","2":"NFC2_VCC","3":"I2C2_SDA","4":"I2C2_SCL"},(12,31),0,"B4B-PH-K-S","JST","JST-PH 4 pin vertical, PN532 figure reader (GND VCC SDA SCL)","nfc",typ="THT"),
 P("J4","Connector_Generic:Conn_01x04","NFC CARD","Connector_JST:JST_PH_B4B-PH-K_1x04_P2.00mm_Vertical",
   {"1":"GND","2":"NFC1_VCC","3":"I2C1_SDA","4":"I2C1_SCL"},(23,31),0,"B4B-PH-K-S","JST","JST-PH 4 pin vertical, PN532 card reader (GND VCC SDA SCL)","nfc",typ="THT"),
 P("C6","Device:C","10uF",FP_C,{"1":"NFC2_VCC","2":"GND"},(12,26),0,"CL21A106KOQNNNE","Samsung","10 uF 16 V X5R 0805","nfc"),
 P("C7","Device:C","100nF",FP_C,{"1":"NFC2_VCC","2":"GND"},(16.5,26),0,"CL21B104KBCNNNC","Samsung","100 nF 50 V X7R 0805","nfc"),
 P("C8","Device:C","10uF",FP_C,{"1":"NFC1_VCC","2":"GND"},(23,26),0,"CL21A106KOQNNNE","Samsung","10 uF 16 V X5R 0805","nfc"),
 P("C9","Device:C","100nF",FP_C,{"1":"NFC1_VCC","2":"GND"},(27.5,26),0,"CL21B104KBCNNNC","Samsung","100 nF 50 V X7R 0805","nfc"),
 P("R8","Device:R","4.7k",FP_R,{"1":"+3V3","2":"I2C2_SDA"},(17,37),90,"RC0805FR-074K7L","Yageo","I2C pull-up (module has its own)","nfc",dnp=True),
 P("R9","Device:R","4.7k",FP_R,{"1":"+3V3","2":"I2C2_SCL"},(20,37),90,"RC0805FR-074K7L","Yageo","I2C pull-up (module has its own)","nfc",dnp=True),
 P("R10","Device:R","4.7k",FP_R,{"1":"+3V3","2":"I2C1_SDA"},(26,37),90,"RC0805FR-074K7L","Yageo","I2C pull-up (module has its own)","nfc",dnp=True),
 P("R11","Device:R","4.7k",FP_R,{"1":"+3V3","2":"I2C1_SCL"},(29,37),90,"RC0805FR-074K7L","Yageo","I2C pull-up (module has its own)","nfc",dnp=True),
 P("Q2","Transistor_FET:AO3401A","AO3401A","Package_TO_SOT_SMD:SOT-23",{"1":"NFC1_PWR_OFF","2":"+3V3","3":"NFC1_VCC"},(25.5,20),0,
   "AO3401A","Alpha & Omega","P-FET high-side switch, card reader power (GPIO21 high = reader off)","nfc"),
 P("R12","Device:R","10k",FP_R,{"1":"NFC1_PWR_OFF","2":"GND"},(29.5,20),90,"RC0805FR-0710KL","Yageo","Keeps card reader powered by default","nfc"),
 P("Q3","Transistor_FET:AO3401A","AO3401A","Package_TO_SOT_SMD:SOT-23",{"1":"NFC2_PWR_OFF","2":"+3V3","3":"NFC2_VCC"},(15.5,20.5),0,
   "AO3401A","Alpha & Omega","P-FET high-side switch, figure reader power (GPIO47 high = reader off)","nfc"),
 P("R13","Device:R","10k",FP_R,{"1":"NFC2_PWR_OFF","2":"GND"},(19.5,20.5),90,"RC0805FR-0710KL","Yageo","Keeps figure reader powered by default","nfc"),
 # ---------------- SD card module ----------------
 P("J5","Connector_Generic:Conn_01x06","SD MODULE","Connector_PinSocket_2.54mm:PinSocket_1x06_P2.54mm_Vertical",
   {"1":"GND","2":"+5V_SYS","3":"SD_MISO","4":"SD_MOSI","5":"SD_SCK","6":"SD_CS"},(69,4),90,
   "","","1x6 female header 2.54 mm for the microSD breakout (GND VCC MISO MOSI SCK CS)","sd",typ="THT"),
 # ---------------- spare GPIO ----------------
 P("J7","Connector_Generic:Conn_01x06","SPARE GPIO","Connector_PinHeader_2.54mm:PinHeader_1x06_P2.54mm_Vertical",
   {"1":"+3V3","2":"GND","3":"GPIO8","4":"GPIO9","5":"GPIO14","6":"GPIO1"},(22,75),90,
   "","","1x6 male header 2.54 mm, spare GPIO for bench tests","spare",typ="THT"),
]
BTN = [("SW1","BTN_PWR","POWER",90.5,62),("SW2","BTN_VOLDN","VOL-",21,86),("SW3","BTN_BACK","BACK",37.5,86),
       ("SW4","BTN_PLAY","PLAY",54,86),("SW5","BTN_FWD","FWD",70.5,86),("SW6","BTN_VOLUP","VOL+",87,86)]
for ref,net,label,cx,cy in BTN:
    PARTS.append(P(ref,"Switch:SW_Push",label,"Button_Switch_THT:SW_PUSH-12mm",{"1":net,"2":"GND"},(cx-6.25,cy-2.5),0,
       "B3F-4055","Omron","12 mm tactile switch, THT (add a 12 mm key cap)","btn",typ="THT"))
for i,(x,y) in enumerate([(4,4),(96,4),(4,96),(96,96)]):
    PARTS.append(P(f"H{i+1}","Mechanical:MountingHole","M3","MountingHole:MountingHole_3.2mm_M3",{},(x,y),0,"","","M3 mounting hole","spare",typ="NONE"))

BOARD_W, BOARD_H = 100.0, 100.0
KEEPOUT = (63.0, 26.0, 82.0, 72.0)   # antenna keep-out, both copper layers
NETCLASSES = {
  "Power": dict(nets=["VBUS_F","+5V_SYS","+5V_FB","+5V_DEV"], width=1.0, clearance=0.25, via_d=0.9, via_drill=0.45),
  "USB":   dict(nets=["VBUS"], width=0.6, clearance=0.2, via_d=0.9, via_drill=0.45),
  "Rail3V3": dict(nets=["+3V3","+3V3_DEV"], width=0.5, clearance=0.2, via_d=0.8, via_drill=0.4),
}

# JLCPCB / LCSC part numbers (checked against the jlcsearch index 2026-12-11).
# Basic parts carry no feeder fee at JLCPCB; extended parts are marked.
LCSC = {  # old MPN -> (MPN, manufacturer, LCSC #, basic?)
  "CL21B104KBCNNNC": ("CC0805KRX7R9BB104","Yageo","C49678",True),
  "CL21A106KOQNNNE": ("GRM21BR61H106KE43L","Murata","C440198",True),
  "CL31A226KAHNNNE": ("CL31A226KAHNNNE","Samsung","C12891",True),
  "RC0805FR-075K1L": ("0805W8F5101T5E","UNI-ROYAL","C27834",True),
  "RC0805FR-0733RL": ("0805W8F330JT5E","UNI-ROYAL","C17634",True),
  "RC0805FR-0710KL": ("0805W8F1002T5E","UNI-ROYAL","C17414",True),
  "RC0805FR-074K7L": ("0805W8F4701T5E","UNI-ROYAL","C17673",True),
  "RC0805FR-07100KL":("0805W8F1003T5E","UNI-ROYAL","C149504",True),
  "RC0805FR-07100RL":("0805W8F1000T5E","UNI-ROYAL","C17408",True),
  "AMS1117-3.3":     ("AMS1117-3.3","Advanced Monolithic Systems","C6186",True),
  "SS34":            ("SS34","MDD","C8678",True),
  "AO3401A":         ("AO3401A","Alpha & Omega","C15127",True),
  "2N7002LT1G":      ("2N7002","Jiangsu Changjing","C8545",True),
  "SMAJ5.0A":        ("SMAJ5.0A","Littelfuse","C908757",False),
  "MF-MSMF200-2":    ("MF-MSMF200-2","Bourns","C210837",False),
  "BLM21PG601SN1D":  ("BLM21PG221SN1D","Murata","C85840",False),
  "USB4125-GF-A":    ("USB4125-GF-A","GCT","C3151650",False),
}
for _p in PARTS:
    _p['lcsc']=''; _p['basic']=None
    if _p['mpn'] in LCSC:
        _p['mpn'],_p['mfr'],_p['lcsc'],_p['basic']=LCSC[_p['mpn']]
    if _p['ref']=='FB1':
        _p['value']='220R@100MHz 2A'; _p['desc']='Ferrite bead 220 R @ 100 MHz, 2 A, 0805 (or 0 R link)'
