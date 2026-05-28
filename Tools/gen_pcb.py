"""
Smart Reef Tank PCB Generator v3.1
Corrected pin orders for all modules per user specs
99mm x 99mm, double-sided, all through-hole
"""
import json, os, math

# Board
BOARD_W = 99.0
BOARD_H = 99.0

def mm2u(mm):
    return round(mm * 39.3701 * 100)

def pad(x, y, net, num, r=1.3, hole=0.9):
    sz = mm2u(r); hz = mm2u(hole)
    return {"type":"PAD","shape":"ELLIPSE",
            "head":{"x":mm2u(x),"y":mm2u(y),"r":sz,"holeR":hz},
            "net":net,"number":num,"layer":"topLayer","plated":True}

def txt(x, y, s, sz=1.1):
    return {"type":"TEXT","layer":"topSilkscreen",
            "head":{"x":mm2u(x),"y":mm2u(y)},"text":s,"fontSize":mm2u(sz)}

def trace(net, pts, w=0.4):
    return {"type":"TRACK","layer":"topLayer","net":net,
            "head":{"x":mm2u(0),"y":mm2u(0)},"width":mm2u(w),
            "points":[[mm2u(p[0]),mm2u(p[1])] for p in pts]}

def via(x, y, net, r=1.0, hole=0.5):
    return {"type":"VIA","shape":"ELLIPSE",
            "head":{"x":mm2u(x),"y":mm2u(y),"r":mm2u(r),"holeR":mm2u(hole)},
            "net":net,"layer":"topLayer"}

# ============================================================
# Module connectors with CORRECTED pin orders
# Each: (name, x, y, label, [pins], pitch_mm, dual_col)
# ============================================================
modules = []

# 1. ST7789 LCD: GND VCC SCL SDA RESET AO CS BL
modules.append(("LCD", 5, 5, "ST7789 LCD (8P)", [
    ("GND","GND"),("VCC","3.3V"),("SCL","PA5"),("SDA","PA7"),
    ("RST","PB0"),("DC","PB1"),("CS","PA4"),("BL","3.3V")
], 2.54, False))

# 2. ESP8266: 2 columns, L:3V3 RST EN TX, R:RX IO0 IO2 GND
modules.append(("ESP", 68, 5, "ESP8266-01S (2x4P)", [
    ("3V3","3.3V"),("RST","3.3V"),("EN","3.3V"),("TX","PA2"),
    ("RX","PA3"),("IO0",""),("IO2",""),("GND","GND")
], 2.54, True))

# 3. PH4502C: TO, DO, PO, GND, G-, 5V
modules.append(("PH", 5, 28, "PH4502C pH (6P)", [
    ("TO",""),("DO",""),("PO","PA1"),("GND","GND"),("G-","GND"),("5V","5V")
], 2.54, False))

# 4. DS18B20: VCC DQ GND
modules.append(("D18B", 5, 48, "DS18B20 (3P+R1)", [
    ("VCC","3.3V"),("DQ","PG11"),("GND","GND")
], 2.54, False))

# 5. Float switch
modules.append(("FLT", 5, 60, "\u6d6e\u7403\u6c34\u4f4d (2P)", [
    ("SIG","PB8"),("GND","GND")
], 2.54, False))

# 6. DS3231: 32K, SQW, SCL, SDA, VCC, GND
modules.append(("RTC", 5, 72, "DS3231 RTC (6P)", [
    ("32K",""),("SQW",""),("SCL","PB10"),("SDA","PB11"),("VCC","3.3V"),("GND","GND")
], 2.54, False))

# 7. Relay x3: each VCC, GND, IN
modules.append(("RLY", 68, 45, "\u7ee7\u7535\u5668x3 (9P)", [
    ("VCC1","5V"),("GND1","GND"),("IN1","PC0"),
    ("VCC2","5V"),("GND2","GND"),("IN2","PC1"),
    ("VCC3","5V"),("GND3","GND"),("IN3","PC2"),
], 2.54, False))

# 8. Buzzer
modules.append(("BUZ", 72, 85, "\u8702\u9e23\u5668 (2P)", [
    ("+","PD0"),("-","GND")
], 2.54, False))

# Buttons on PCB (PE0~PE3) + 10K pullups
buttons_x = 40
buttons_y = 85

# ============================================================
# STM32 Mini Board headers
# The board has female headers matching the mini board's male pins
# We expose labeled pin headers by functional group
# ============================================================
stm_headers_x = 40
stm_headers_y = 10
stm_w = 30
stm_h = 65

stm_pins = [
    # Left column: power + control
    (stm_headers_x, stm_headers_y + 2,  [
        ("3.3V","3.3V"),("GND","GND"),("5V","5V"),("NRST",""),
        ("PB10","PB10"),("PB11","PB11"),("PA2","PA2"),("PA3","PA3"),
        ("PC0","PC0"),("PC1","PC1"),("PC2","PC2"),
    ]),
    # Middle column: LCD + sensors
    (stm_headers_x + 12.7, stm_headers_y + 2, [
        ("PA4","PA4"),("PA5","PA5"),("PA7","PA7"),("PB0","PB0"),
        ("PB1","PB1"),("PA1","PA1"),("PB8","PB8"),("PG11","PG11"),
        ("PD0","PD0"),("PE0","PE0"),("PE1","PE1"),
    ]),
    # Right column: buttons
    (stm_headers_x + 25.4, stm_headers_y + 2, [
        ("PE2","PE2"),("PE3","PE3"),("PA13",""),("PA14",""),
        ("BOOT0",""),("GND","GND"),("3.3V","3.3V"),("5V","5V"),
    ]),
]

# ============================================================
# Generator
# ============================================================
def build():
    shapes = []
    gid = 0
    def add(s):
        nonlocal gid; gid += 1; s["gId"] = gid; shapes.append(s); return gid

    # Board setup
    add({"type":"画布属性","head":{"x":mm2u(BOARD_W/2),"y":mm2u(BOARD_H/2)},
         "color":"#0D1B2A","prefer":{"unit":"mm","gridSize":2.54,"gridType":"line","showGrid":1}})
    add({"type":"板框","layer":"BoardOutLine",
         "head":{"x":mm2u(0),"y":mm2u(0),"width":mm2u(BOARD_W),"height":mm2u(BOARD_H)}})

    # Mounting holes
    for (hx,hy) in [(4,4),(BOARD_W-4,4),(4,BOARD_H-4),(BOARD_W-4,BOARD_H-4)]:
        add(pad(hx, hy, "GND", "MH", r=2.5, hole=1.6))

    # ============================================================
    # STM32 Headers
    # ============================================================
    add({"type":"RECT","layer":"topSilkscreen",
         "head":{"x":mm2u(stm_headers_x-5),"y":mm2u(stm_headers_y-5),
                  "width":mm2u(stm_w+11),"height":mm2u(stm_h-2)}})
    add(txt(stm_headers_x+6, stm_headers_y-1, "STM32F103ZET6 最小系统板", 2.0))
    add({"type":"TEXT","layer":"topSilkscreen",
         "head":{"x":mm2u(stm_headers_x+10),"y":mm2u(stm_headers_y+1)},
         "text":"144P 2.54mm","fontSize":mm2u(1.3)})

    stm_nets = {}
    for col_x, col_y, pins in stm_pins:
        for i, (lbl, net) in enumerate(pins):
            py = col_y + i * 2.54
            num = lbl
            add(pad(col_x, py, net if net else "NC", num, r=1.1, hole=0.65))
            add(txt(col_x+3, py+0.3, lbl, 0.9))
            if net and net not in ("NC",""):
                stm_nets[net] = (col_x, py)

    # Common power/ground rows
    for i, lbl in enumerate(["GND","3.3V","5V","GND"]):
        add(pad(stm_headers_x + 38, stm_headers_y + 2 + i*2.54, lbl, lbl, r=1.1, hole=0.65))
        add(txt(stm_headers_x + 41, stm_headers_y + 2.3 + i*2.54, lbl, 0.9))
        stm_nets[lbl] = (stm_headers_x + 38, stm_headers_y + 2 + i*2.54)

    # ============================================================
    # Peripheral Modules
    # ============================================================
    all_pads = {}

    for mod in modules:
        name = mod[0]; mx = mod[1]; my = mod[2]; label = mod[3]; pins = mod[4]
        pitch = mod[5]
        dual = mod[6] if len(mod) > 6 else False

        # Module label
        add({"type":"RECT","layer":"topSilkscreen",
             "head":{"x":mm2u(mx-1),"y":mm2u(my-2),"width":mm2u(len(pins)*pitch+3),"height":mm2u(4)}})
        add(txt(mx+2, my-1, label, 1.3))

        if dual:
            # 2-column module (ESP8266)
            half = len(pins) // 2
            for i, (lbl, net) in enumerate(pins):
                col = 0 if i < half else 1
                row = i % half
                px = mx + 1.27 + col * pitch
                py = my + 4 + row * pitch
                num = lbl
                add(pad(px, py, net if net else "NC", num, r=1.1, hole=0.65))
                add(txt(px+2.5, py+0.3, lbl, 0.8))
                if net and net not in ("","NC"):
                    all_pads[net] = (px, py)
        else:
            for i, (lbl, net) in enumerate(pins):
                px = mx + 1.27
                py = my + 4 + i * pitch
                num = lbl
                add(pad(px, py, net if net else "NC", num, r=1.1, hole=0.65))
                add(txt(px+2.5, py+0.3, lbl, 0.8))
                if net and net not in ("","NC"):
                    all_pads[net] = (px, py)

    # ============================================================
    # On-board Buttons (PE0~PE3) + 10K pullup resistors
    # ============================================================
    btn_nets = ["PE0","PE1","PE2","PE3"]
    btn_labels = ["SET","UP","DN","BACK"]

    add({"type":"RECT","layer":"topSilkscreen",
         "head":{"x":mm2u(buttons_x-2),"y":mm2u(buttons_y-2),
                  "width":mm2u(28),"height":mm2u(10)}})
    add(txt(buttons_x+5, buttons_y-0.5, "4按键 + 10K上拉", 1.4))

    for i, (lbl, net) in enumerate(zip(btn_labels, btn_nets)):
        bx = buttons_x + 2 + i * 6.35
        by = buttons_y + 2.54

        # Button pad pair (tactile switch 6x6mm, 2.54mm between legs)
        # Pad 1: GND
        # Pad 2: net (to STM32 + pullup)
        add(pad(bx, by, "GND", f"BTN{i+1}A", r=1.0, hole=0.6))
        add(pad(bx+2.54, by, net, f"BTN{i+1}B", r=1.0, hole=0.6))

        # 10K pullup resistor: net ↔ 3.3V
        rx = bx + 5
        ry = by - 2.5
        add(pad(rx, ry, net, f"R{i+10}A", r=1.0, hole=0.6))
        add(pad(rx+6, ry, "3.3V", f"R{i+10}B", r=1.0, hole=0.6))
        add(txt(rx+1, ry-2, f"R{i+10} 10K", 0.8))

        # Label
        add(txt(bx+0.5, by+2.5, lbl, 1.2))

        # Trace: btn pad → STM32 pin
        if net in stm_nets:
            sx, sy = stm_nets[net]
            add(trace(net, [(bx+2.54, by), (sx-5, by), (sx-5, sy), (sx, sy)]))

    # ============================================================
    # DS18B20 4.7K pullup resistor
    # ============================================================
    rx = modules[3][1] + 14  # DS18B20 is module[3]
    ry = modules[3][2] + 3
    add(pad(rx, ry, "PG11", "R1A", r=1.0, hole=0.6))
    add(pad(rx+6, ry, "3.3V", "R1B", r=1.0, hole=0.6))
    add(txt(rx-1, ry-2, "R1 4.7K", 0.8))

    # Trace: DS18B20 DQ → R1
    dq_pad = all_pads.get("PG11")
    if dq_pad:
        add(trace("PG11", [dq_pad, (dq_pad[0]-3, dq_pad[1]), (dq_pad[0]-3, ry), (rx, ry)]))

    # ============================================================
    # Traces: module pads → STM32 headers
    # ============================================================
    for net, (mx, my) in all_pads.items():
        if net in ("GND","3.3V","5V","NC","") or not net in stm_nets:
            continue
        sx, sy = stm_nets[net]

        # Simple L-route from module to STM32 header
        route = [
            (mx, my),
            (mx, my + 2),        # down
            (sx - 4, my + 2),    # across to near STM32
            (sx - 4, sy),        # up to STM32 row
            (sx, sy),            # into STM32 pin
        ]
        add(trace(net, route))

    # ============================================================
    # Ground & power distribution
    # ============================================================
    # Add extra GND and 3.3V vias for distribution
    for i in range(4):
        add(via(10 + i*25, 92, "GND"))
        add(via(10 + i*25, 95, "GND"))
        add(via(10 + i*25, 8, "3.3V"))
        add(via(10 + i*25, 5, "5V"))

    # Title
    add({"type":"TEXT","layer":"topSilkscreen",
         "head":{"x":mm2u(BOARD_W/2-20),"y":mm2u(BOARD_H-3)},
         "text":"Smart Reef Tank | 智能海缸转接板 | 99x99mm v3.0","fontSize":mm2u(2.0)})

    # Bottom silkscreen notes
    add({"type":"TEXT","layer":"bottomSilkscreen",
         "head":{"x":mm2u(BOARD_W/2-15),"y":mm2u(BOARD_H-6)},
         "text":"ALL PADS 2.54mm pitch | female headers | 2026","fontSize":mm2u(1.2)})

    # ============================================================
    # Assemble
    # ============================================================
    return {
        "head":{"docType":"3","canvas":"CA","c_para":{},"xF":"mm","thumb":""},
        "canvas":"CA",
        "shape":shapes,
        "editorData":{
            "nets":["GND","3.3V","5V","NC"]+list(set(all_pads.keys()))+list(btn_nets),
            "layers":[
                {"name":"topLayer","index":0,"visible":True,"color":"#FF0000"},
                {"name":"bottomLayer","index":1,"visible":True,"color":"#0000FF"},
                {"name":"topSilkscreen","index":2,"visible":True,"color":"#FFCC00"},
                {"name":"bottomSilkscreen","index":3,"visible":True,"color":"#CCAA00"},
                {"name":"BoardOutLine","index":4,"visible":True,"color":"#00FF00"},
            ]
        }
    }

if __name__ == "__main__":
    pcb = build()
    outdir = r"D:\HUTAO\Project\2026\STM32\SmartReefTank\Project\SmartReefTank\Hardware\PCB"
    os.makedirs(outdir, exist_ok=True)
    outpath = os.path.join(outdir, "SmartReefTank_PCB.json")
    with open(outpath,"w",encoding="utf-8") as f:
        json.dump(pcb, f, ensure_ascii=False, indent=2)
    print(f"OK: {outpath}")
    print(f"Board: {BOARD_W}×{BOARD_H}mm | {len(pcb['shape'])} shapes | {len(modules)} modules")
    for m in modules:
        print(f"  {m[0]:6s} {m[3]}")
