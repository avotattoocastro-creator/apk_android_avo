"""AVO BACK V5 CASCO PROTOTIPO A · CARCASA «CAJA» (27/12/2026, boceto del usuario).

Dos piezas + junta:
- SUPERIOR (SUP): caja con techo abombado (aristas superiores redondeadas) que contiene todo; 4 orejas en las esquinas
  con INSERTOS M3 de calor; franja de pared fina a la altura de los LED; hueco ajustado para el USB-C; bulto para el SMA
  de la URTK1.2; rebaje interior del electrodo táctil.
- INFERIOR (INF): tapa plana con 4 tornillos M3 avellanados y 4 columnas que sostienen la PCB principal por sus taladros.
- JUNTA de TPU 85A de 1,0 mm entre las dos.
Montaje medido por el usuario (27/12): batería 654060 (60 × 40 × 6,5) abajo · PCB principal 60 × 60 (componentes hacia
abajo) · URTK1.2 · PCB vacía como plano de masa · antena arriba. Altura total del conjunto 31,0 mm. Sin pogo.
Medidas de las fotos con calibre (27/12): placa vacía ↔ PCB principal 8,5; antena cerámica ≈ 28 × 28 × 6,7 (con su
placa). Versión COMPACTA: la batería va pegada bajo los componentes de la PCB (0,5 mm de holgura), no colgando de los
cables como en el montaje suelto. Base con PARED INTERIOR de 3 mm que entra en la superior (laberinto contra el agua).
Se genera desde avo_casco_v5p.py (mismo workflow), en out/caja/.
"""
import json
import math
import os

import cadquery as cq

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out", "caja")
os.makedirs(OUT, exist_ok=True)
MEC = json.load(open(os.path.join(HERE, "..", "PCB", "pcb_mecanica.json")))

# ---------------------------------------------------------------- medidas
PCB = 60.0                 # lado de la PCB principal y de la placa vacía (medido)
PCB_T = 1.6
CL = 0.3                   # holgura PCB ↔ pared
IN_X = 64.6                # interior en X: la batería (60) cabe dentro de la pared interior de la base
IN_Y = PCB + 2 * CL        # interior en Y 60,6: el USB-C queda pegado a la pared (entrada ajustada)
R_IN = 6.0                 # radio vertical interior (bordes redondeados; la PCB de r 3 sigue cabiendo)
WALL = 2.0
OUT_X = IN_X + 2 * WALL    # 68,6
OUT_Y = IN_Y + 2 * WALL    # 64,6
R_OUT = R_IN + WALL
BAT = dict(x=60.0, y=40.0, t=6.5)                      # 654060 (medida)
STACK_H = 31.0                                         # batería → techo de la antena (medida)
Z_PCB_F = BAT["t"] + 0.5 + MEC["altura_max_cara_F"]    # cara de componentes de la PCB principal: 10,2
Z_PCB_TOP = Z_PCB_F + PCB_T                            # 11,6
Z_BARE_TOP = Z_PCB_TOP + 8.5                           # medido: placa vacía ↔ PCB principal 8,5 → 20,3
ANT = dict(side=28.0, top=Z_BARE_TOP + 6.7)            # antena medida ≈ 28 × 28 × 6,7 → 27,0
GASKET = 1.0
CEIL = ANT["top"] + 0.6       # techo interior plano (centro) sobre el suelo de la tapa
TOP_T = 1.8
R_TOP_IN = 9.0             # redondeo interior del techo
R_TOP_OUT = R_TOP_IN + TOP_T
HOLES = [(-x, y) for x, y in MEC["taladros"]]          # vista desde arriba (x = −X de la PCB)
EAR_X = IN_X / 2 + 3.6     # centro de las orejas de los tornillos (±)
EAR_Y = IN_Y / 2 + 3.6
LIP = dict(h=3.0, t=1.6, cl=0.25)                      # pared interior de la base (boceto 27/12)
EAR_D = 9.4
INSERT = dict(d=4.0, h=6.0)                            # inserto M3 × 5,7 de calor
M3 = dict(hole=3.4, csk_d=6.6)
INF_T = 3.0
# USB-C de la PCB principal (J16, cara F, canto +Y): centro x = −4,2 en la vista de arriba; hueco ajustado al casquillo
USB = dict(x=-4.2, w=9.4, h=3.6, zc=Z_PCB_F - 1.6)
# SMA de la URTK1.2 (canto +Y, entre las dos PCB): bulto hacia fuera. (E) posición y largo: confirmar
SMA = dict(on=True, x=0.0, w=16.0, z0=Z_PCB_TOP + 0.2, z1=Z_BARE_TOP - PCB_T - 0.2, depth=6.0)
LED_BAND = dict(z0=Z_PCB_F - 3.0, z1=Z_PCB_F + 1.0, keep=1.2)   # pared de 1,2 mm a la altura de los LED
TOUCH = dict(y=17.0, w=10.4, z0=7.0, z1=17.4, depth=0.6)         # bolsillo para la placa de cobre 10 × 10 (pared +X, junto a J7); bajo la curva del techo; ahí la pared se deja de 2,0 → quedan 1,4 mm de PETG

Z_SUP0 = GASKET                                         # la carcasa superior apoya sobre la junta


def rbox(w, d, h, r, z0=0.0, x=0.0, y=0.0):
    return cq.Workplane("XY").box(w, d, h, centered=(True, True, False)).edges("|Z").fillet(r).translate((x, y, z0))


def domed(w, d, h, r_v, r_top, z0):
    """Caja con esquinas verticales r_v y aristas superiores redondeadas r_top (intersección de dos perfiles)."""
    b = rbox(w, d, h, r_v, z0)
    big = max(w, d) + 20
    px = (cq.Workplane("XZ").center(0, z0 + h / 2).rect(w, h).extrude(big / 2, both=True)
          .edges("|Y and >Z").fillet(r_top))
    py = (cq.Workplane("YZ").center(0, z0 + h / 2).rect(d, h).extrude(big / 2, both=True)
          .edges("|X and >Z").fillet(r_top))
    return b.intersect(px).intersect(py)


def cyl(x, y, z0, d, h):
    return cq.Workplane("XY").circle(d / 2).extrude(h).translate((x, y, z0))


def box(cx, cy, z0, w, d, h):
    return cq.Workplane("XY").box(w, d, h, centered=(True, True, False)).translate((cx, cy, z0))


def superior():
    h_out = CEIL + TOP_T - Z_SUP0
    s = domed(OUT_X, OUT_Y, h_out, R_OUT, R_TOP_OUT, Z_SUP0)
    corners = [(sx * EAR_X, sy * EAR_Y) for sx in (-1, 1) for sy in (-1, 1)]
    ear_h = Z_BARE_TOP - Z_SUP0
    for (x, y) in corners:   # orejas de los insertos
        s = s.union(cyl(x, y, Z_SUP0, EAR_D, ear_h).edges(">Z").fillet(1.5))
        s = s.union(box(x * 0.96, y * 0.96, Z_SUP0, 6, 6, ear_h))   # unión con la pared
    if SMA["on"]:
        s = s.union(box(SMA["x"], IN_Y / 2 + SMA["depth"] / 2, SMA["z0"] - WALL,
                        SMA["w"] + 2 * WALL, SMA["depth"] + WALL, (SMA["z1"] - SMA["z0"]) + 2 * WALL))
    # interior
    cav = domed(IN_X, IN_Y, CEIL - Z_SUP0 + 0.01, R_IN, R_TOP_IN, Z_SUP0 - 0.01)
    s = s.cut(cav)
    if SMA["on"]:
        s = s.cut(box(SMA["x"], IN_Y / 2 + SMA["depth"] / 2 - 0.5, SMA["z0"], SMA["w"], SMA["depth"] + 1, SMA["z1"] - SMA["z0"]))
    # franja fina de los LED (por dentro), menos donde están las orejas y el USB
    band = rbox(OUT_X - 2 * LED_BAND["keep"], OUT_Y - 2 * LED_BAND["keep"], LED_BAND["z1"] - LED_BAND["z0"],
                R_OUT - LED_BAND["keep"], LED_BAND["z0"])
    s = s.cut(band)
    # junto al táctil la pared vuelve a 2,0 mm (si no, el bolsillo dejaría solo 0,6 mm)
    s = s.union(box(IN_X / 2 + WALL / 2, TOUCH["y"], LED_BAND["z0"], WALL, TOUCH["w"] + 4, LED_BAND["z1"] - LED_BAND["z0"]))
    # USB-C: ranura ajustada con extremos redondos
    usb = (cq.Workplane("XZ").center(USB["x"], USB["zc"]).slot2D(USB["w"], USB["h"]).extrude(-(WALL + 2))
           .translate((0, IN_Y / 2 - 0.5, 0)))
    s = s.cut(usb)
    # electrodo táctil: rebaje interior en la pared +X
    s = s.cut(box(IN_X / 2 + TOUCH["depth"] / 2, TOUCH["y"], TOUCH["z0"] + Z_SUP0, TOUCH["depth"] + 0.02, TOUCH["w"],
                  TOUCH["z1"] - TOUCH["z0"]))
    for (x, y) in corners:   # insertos M3 desde abajo
        s = s.cut(cyl(x, y, Z_SUP0 - 0.01, INSERT["d"], INSERT["h"]))
    # topes del techo sobre las esquinas de la placa vacía (1,0 mm de aire: pegar 1 mm de TPU o espuma)
    for (x, y) in HOLES:
        peg = cyl(x * 0.98, y * 0.98, Z_BARE_TOP + 1.0, 5.0, CEIL + 2 - (Z_BARE_TOP + 1.0))
        s = s.union(peg.intersect(domed(IN_X, IN_Y, CEIL - Z_SUP0 + 0.02, R_IN, R_TOP_IN, Z_SUP0 - 0.01)))
    return s


def inferior():
    p = rbox(OUT_X, OUT_Y, INF_T, R_OUT, -INF_T)
    try:
        p = p.faces("<Z").edges().fillet(1.2)   # canto de abajo redondeado
    except Exception:  # noqa: BLE001
        pass
    corners = [(sx * EAR_X, sy * EAR_Y) for sx in (-1, 1) for sy in (-1, 1)]
    for (x, y) in corners:
        p = p.union(cyl(x, y, -INF_T, EAR_D, INF_T)).union(box(x * 0.96, y * 0.96, -INF_T, 6, 6, INF_T))
        p = p.cut(cyl(x, y, -INF_T - 0.01, M3["hole"], INF_T + 0.02))
        p = p.cut(cq.Workplane("XY").circle(M3["csk_d"] / 2).workplane(offset=(M3["csk_d"] - M3["hole"]) / 2)
                  .circle(M3["hole"] / 2).loft().translate((x, y, -INF_T - 0.01)))
    # pared interior de 3 mm que entra en la superior (contra la entrada de agua)
    lo_x, lo_y = IN_X - 2 * LIP["cl"], IN_Y - 2 * LIP["cl"]
    lip = rbox(lo_x, lo_y, LIP["h"], R_IN - LIP["cl"], 0).cut(
        rbox(lo_x - 2 * LIP["t"], lo_y - 2 * LIP["t"], LIP["h"] + 0.02, max(R_IN - LIP["cl"] - LIP["t"], 0.6), -0.01))
    p = p.union(lip)
    for (x, y) in HOLES:   # columnas bajo la PCB principal, con espiga en su taladro de 2,8
        p = p.union(cyl(x, y, 0, 5.6, Z_PCB_F)).union(cyl(x, y, Z_PCB_F, 2.4, PCB_T - 0.2))
    # en X la batería (60) ya queda sujeta por las paredes (interior 60,6); topes solo en Y
    for sy in (-1, 1):
        p = p.union(box(0, sy * (BAT["y"] / 2 + 0.3 + 0.6), 0, 20, 1.2, 2.0))
    return p


def junta():
    corners = [(sx * EAR_X, sy * EAR_Y) for sx in (-1, 1) for sy in (-1, 1)]
    g = rbox(OUT_X, OUT_Y, GASKET, R_OUT, 0)
    for (x, y) in corners:
        g = g.union(cyl(x, y, 0, EAR_D, GASKET)).union(box(x * 0.96, y * 0.96, 0, 6, 6, GASKET))
        g = g.cut(cyl(x, y, -0.01, M3["hole"], GASKET + 0.02))
    g = g.cut(rbox(IN_X, IN_Y, GASKET + 0.02, R_IN, -0.01))   # solo bajo las paredes
    for (x, y) in HOLES:   # las columnas de la tapa pasan por dentro: sin interferencia
        pass
    return g


def refs():
    r = {}
    r["bateria"] = box(0, 0, 0.02, BAT["x"], BAT["y"], BAT["t"] - 0.02)
    r["pcb"] = rbox(PCB, PCB, PCB_T, 3.0, Z_PCB_F)
    for (x, y) in HOLES:
        r["pcb"] = r["pcb"].cut(cyl(x, y, Z_PCB_F - 0.01, 2.8, PCB_T + 0.02))
    r["placa_vacia"] = rbox(PCB, PCB, PCB_T, 3.0, Z_BARE_TOP - PCB_T)
    r["antena"] = box(0, 0, Z_BARE_TOP + 0.02, ANT["side"], ANT["side"], ANT["top"] - Z_BARE_TOP - 0.04)
    r["usb_c"] = box(USB["x"], 30.0 - 3.6, Z_PCB_F - 3.2, 8.9, 7.2, 3.2)
    return r


def main():
    parts = {"AVO_CASCO_V5P_CAJA_superior": superior(), "AVO_CASCO_V5P_CAJA_inferior": inferior(),
             "AVO_CASCO_V5P_CAJA_junta_TPU": junta()}
    rf = refs()
    rep = {"piezas": {}, "interferencias": {}, "medidas": {}}
    for n, p in parts.items():
        v = p.val()
        bb = v.BoundingBox()
        rep["piezas"][n] = dict(solidos=len(p.solids().vals()), volumen_cm3=round(v.Volume() / 1000, 2),
                                peso_petg_g=round(v.Volume() / 1000 * 1.27, 1),
                                caja_mm=[round(bb.xlen, 2), round(bb.ylen, 2), round(bb.zlen, 2)])
        cq.exporters.export(p, os.path.join(OUT, n + ".stl"), tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(p, os.path.join(OUT, n + ".step"))
    for n, p in rf.items():
        cq.exporters.export(p, os.path.join(OUT, "ref_" + n + ".stl"))
    for pn, p in parts.items():
        for rn, r in rf.items():
            try:
                vol = p.intersect(r).val().Volume()
            except Exception:  # noqa: BLE001
                vol = 0.0
            if vol > 0.01:
                rep["interferencias"]["%s × %s" % (pn, rn)] = round(vol, 3)
    try:
        vol = parts["AVO_CASCO_V5P_CAJA_superior"].intersect(parts["AVO_CASCO_V5P_CAJA_inferior"]).val().Volume()
    except Exception:  # noqa: BLE001
        vol = 0.0
    if vol > 0.01:
        rep["interferencias"]["superior × inferior"] = round(vol, 3)
    rep["medidas"] = dict(exterior_mm=[round(2 * EAR_X + EAR_D, 1), round(2 * EAR_Y + EAR_D, 1)],
                          cuerpo_mm=[OUT_X, OUT_Y], altura_total_mm=round(INF_T + CEIL + TOP_T, 2),
                          z_cara_F_pcb=Z_PCB_F, z_placa_vacia_arriba=Z_BARE_TOP, z_antena_arriba=ANT["top"], techo_interior=CEIL,
                          usb_c=USB, sma=SMA, insertos="M3 × 5,7 de calor (agujero 4,0 × 6,0)",
                          tornillos="4 × M3 × 10 avellanados")
    json.dump(rep, open(os.path.join(OUT, "informe.json"), "w"), indent=1, ensure_ascii=False)
    print(json.dumps(rep, ensure_ascii=False))


if __name__ == "__main__":
    main()
