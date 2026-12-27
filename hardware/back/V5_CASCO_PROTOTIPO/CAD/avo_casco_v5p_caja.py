"""AVO BACK V5 CASCO PROTOTIPO A · CARCASA «CAJA» (27/12/2026, boceto del usuario).

Dos piezas + junta + 4 separadores:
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
SMA_IN = 4.0               # el SMA de la URTK1.2 va POR DENTRO: el interior crece 4 mm solo por el lado +Y
IN_Y = PCB + 2 * CL + SMA_IN  # 64,6
CY = SMA_IN / 2            # centro de la carcasa desplazado +2 mm en Y respecto a la PCB
R_IN = 6.5                 # radio vertical interior (bordes redondeados; la PCB de r 3 sigue cabiendo)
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
R_TOP_IN = 6.0             # canto superior: arco tangente a la pared hasta 45° + chaflán de 45° (imprime boca abajo sin soportes)
R_TOP_OUT = R_TOP_IN + TOP_T
HOLES = [(-x, y) for x, y in MEC["taladros"]]          # vista desde arriba (x = −X de la PCB)
# anclaje INTERIOR (27/12): 4 tornillos M3 × 28 avellanados desde la base, por los taladros de las dos PCB
# base (columna) → PCB principal → separador → placa vacía → torreta del techo con inserto M3
BOSS_D = 7.4
COL_D = 6.0
SPACER_D = 6.0
LIP = dict(h=3.0, t=1.6, cl=0.25)                      # pared interior de la base (boceto 27/12)
INSERT = dict(d=4.0, h=6.0)                            # inserto M3 × 5,7 de calor
M3 = dict(hole=3.4, csk_d=6.6)
INF_T = 3.0
# USB-C de la PCB principal (J16, cara F, canto +Y): centro x = −4,2 en la vista de arriba; hueco ajustado al casquillo
USB = dict(x=-4.2, w=12.6, h=6.6, zc=Z_PCB_F - 1.6)   # boca para la clavija del cable (el conector queda 4,3 mm dentro)
# túnel SELLADO hasta el puerto (27/12): boca → cuello ajustado al casquillo → junta TPU 0,5 contra la cara del conector
USB_FACE_Y = 30.0                                       # cara del USB-C (canto de la PCB)
USB_SEAL = dict(t=0.5, neck=0.5, neck_w=9.4, neck_h=3.7, in_w=8.6, in_h=2.9, wall=1.2)
# SMA de la URTK1.2 (canto +Y, entre las dos PCB): bulto hacia fuera. (E) posición y largo: confirmar
SMA = dict(on=False, x=0.0, w=16.0, z0=Z_PCB_TOP + 0.2, z1=Z_BARE_TOP - PCB_T - 0.2, depth=6.0)
LED_BAND = dict(z0=Z_PCB_F - 3.0, z1=Z_PCB_F + 1.0, keep=1.2)   # pared de 1,2 mm a la altura de los LED
TOUCH = dict(y=17.0, w=10.4, z0=7.0, z1=17.4, depth=0.6)         # bolsillo para la placa de cobre 10 × 10 (pared +X, junto a J7); bajo la curva del techo; ahí la pared se deja de 2,0 → quedan 1,4 mm de PETG

Z_SUP0 = GASKET                                         # la carcasa superior apoya sobre la junta


def rbox(w, d, h, r, z0=0.0, x=0.0, y=0.0):
    return cq.Workplane("XY").box(w, d, h, centered=(True, True, False)).edges("|Z").fillet(r).translate((x, y, z0))


TOP_CH = 4.0               # largo vertical del chaflán de 45° del canto superior


def _perfil(wp, w, h, r, z0, big):
    """Perfil del canto: pared vertical → arco de radio r hasta 45° → chaflán de 45° → techo plano.
    Así ninguna cara exterior baja de 45° al imprimir la superior con el techo sobre la cama."""
    zt = z0 + h
    c45 = math.cos(math.radians(45))
    pz = zt - TOP_CH
    zc = pz - r * c45
    px_ = w / 2 - r * (1 - c45)
    xt = px_ - TOP_CH
    cx = w / 2 - r
    m = (cx + r * math.cos(math.radians(22.5)), zc + r * math.sin(math.radians(22.5)))
    pts = (wp.moveTo(-w / 2, z0).lineTo(w / 2, z0).lineTo(w / 2, zc)
           .threePointArc(m, (px_, pz)).lineTo(xt, zt).lineTo(-xt, zt).lineTo(-px_, pz)
           .threePointArc((-m[0], m[1]), (-w / 2, zc)).close())
    return pts.extrude(big / 2, both=True)


def domed(w, d, h, r_v, r_top, z0):
    """Caja con esquinas verticales r_v y canto superior «45°» (arco r_top + chaflán), intersección de dos perfiles."""
    b = rbox(w, d, h, r_v, z0)
    big = max(w, d) + 20
    px = _perfil(cq.Workplane("XZ"), w, h, r_top, z0, big)
    py = _perfil(cq.Workplane("YZ"), d, h, r_top, z0, big)
    return b.intersect(px).intersect(py).translate((0, CY, 0))


def slot_y(w, h, y0, y1, x=None, zc=None):
    """Ranura de extremos redondos (w × h en XZ) extruida en Y de y0 a y1, centrada en el USB."""
    x = USB["x"] if x is None else x
    zc = USB["zc"] if zc is None else zc
    return cq.Workplane("XZ").center(x, zc).slot2D(w, h).extrude(-(y1 - y0)).translate((0, y0, 0))


def cyl(x, y, z0, d, h):
    return cq.Workplane("XY").circle(d / 2).extrude(h).translate((x, y, z0))


def box(cx, cy, z0, w, d, h):
    return cq.Workplane("XY").box(w, d, h, centered=(True, True, False)).translate((cx, cy, z0))


def superior():
    h_out = CEIL + TOP_T - Z_SUP0
    s = domed(OUT_X, OUT_Y, h_out, R_OUT, R_TOP_OUT, Z_SUP0)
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
                R_OUT - LED_BAND["keep"], LED_BAND["z0"], 0, CY)
    s = s.cut(band)
    # junto al táctil la pared vuelve a 2,0 mm (si no, el bolsillo dejaría solo 0,6 mm)
    s = s.union(box(IN_X / 2 + WALL / 2, TOUCH["y"], LED_BAND["z0"], WALL, TOUCH["w"] + 4, LED_BAND["z1"] - LED_BAND["z0"]))
    # USB-C: túnel cerrado desde la pared hasta el puerto (sin paso de agua al interior)
    y_wall = CY + IN_Y / 2
    y_neck = USB_FACE_Y + USB_SEAL["t"]                 # el cuello aprieta la junta contra la cara del conector
    y_mouth = y_neck + USB_SEAL["neck"]
    sw = USB_SEAL["wall"]
    # funda del túnel desde el cuello hasta la pared (el cuello es la placa frontal con el hueco ajustado)
    s = s.union(slot_y(USB["w"] + 2 * sw, USB["h"] + 2 * sw, y_neck, y_wall + 0.5))
    # rampa a 45° sobre el túnel: boca abajo no queda en voladizo
    z_t = USB["zc"] + USB["h"] / 2 + sw
    run = (y_wall + 0.5) - y_mouth
    run = (y_wall + 0.5) - y_neck
    ramp = (cq.Workplane("YZ").polyline([(y_neck, z_t - 0.01), (y_wall + 0.5, z_t - 0.01), (y_wall + 0.5, z_t + run)])
            .close().extrude((USB["w"] + 2 * sw) / 2, both=True).translate((USB["x"], 0, 0)))
    s = s.union(ramp)
    s = s.cut(slot_y(USB["w"], USB["h"], y_mouth, y_wall + WALL + 1))
    s = s.cut(slot_y(USB_SEAL["neck_w"], USB_SEAL["neck_h"], y_neck - 0.01, y_mouth + 0.02))
    # electrodo táctil: rebaje interior en la pared +X
    s = s.cut(box(IN_X / 2 + TOUCH["depth"] / 2, TOUCH["y"], TOUCH["z0"] + Z_SUP0, TOUCH["depth"] + 0.02, TOUCH["w"],
                  TOUCH["z1"] - TOUCH["z0"]))
    # torretas interiores sobre los taladros de la PCB (apoyan en la placa vacía) con inserto M3 desde abajo
    outer = domed(OUT_X, OUT_Y, CEIL + TOP_T - Z_SUP0, R_OUT, R_TOP_OUT, Z_SUP0)
    for (x, y) in HOLES:
        s = s.union(cyl(x, y, Z_BARE_TOP, BOSS_D, CEIL + TOP_T - Z_BARE_TOP + 1).intersect(outer))
        s = s.cut(cyl(x, y, Z_BARE_TOP - 0.01, INSERT["d"], INSERT["h"]))
    return s


def inferior():
    p = rbox(OUT_X, OUT_Y, INF_T, R_OUT, -INF_T, 0, CY)
    try:
        p = p.faces("<Z").edges().fillet(1.2)   # canto de abajo redondeado
    except Exception:  # noqa: BLE001
        pass
    # pared interior de 3 mm que entra en la superior (contra la entrada de agua)
    lo_x, lo_y = IN_X - 2 * LIP["cl"], IN_Y - 2 * LIP["cl"]
    lip = rbox(lo_x, lo_y, LIP["h"], R_IN - LIP["cl"], 0, 0, CY).cut(
        rbox(lo_x - 2 * LIP["t"], lo_y - 2 * LIP["t"], LIP["h"] + 0.02, max(R_IN - LIP["cl"] - LIP["t"], 0.6), -0.01, 0, CY))
    p = p.union(lip)
    for (x, y) in HOLES:   # columnas bajo la PCB principal; el tornillo M3 pasa por dentro desde abajo
        p = p.union(cyl(x, y, 0, COL_D, Z_PCB_F))
        p = p.cut(cyl(x, y, -INF_T - 0.01, M3["hole"], INF_T + Z_PCB_F + 0.02))
        p = p.cut(cq.Workplane("XY").circle(M3["csk_d"] / 2).workplane(offset=(M3["csk_d"] - M3["hole"]) / 2)
                  .circle(M3["hole"] / 2).loft().translate((x, y, -INF_T - 0.01)))
    # en X la batería (60) ya queda sujeta por las paredes (interior 60,6); topes solo en Y
    for sy in (-1, 1):
        p = p.union(box(0, sy * (BAT["y"] / 2 + 0.3 + 0.6), 0, 20, 1.2, 2.0))
    return p


def junta():
    g = rbox(OUT_X, OUT_Y, GASKET, R_OUT, 0, 0, CY)
    return g.cut(rbox(IN_X, IN_Y, GASKET + 0.02, R_IN, -0.01, 0, CY))   # anillo bajo las paredes


def junta_usb():
    """Marco de TPU 85A entre el cuello del túnel y la cara del USB-C; su hueco deja pasar la clavija (8,25 × 2,4)."""
    sw = USB_SEAL["wall"]
    return (slot_y(USB_SEAL["neck_w"] + 2 * sw, USB_SEAL["neck_h"] + 2 * sw, USB_FACE_Y, USB_FACE_Y + USB_SEAL["t"])
            .cut(slot_y(USB_SEAL["in_w"], USB_SEAL["in_h"], USB_FACE_Y - 0.01, USB_FACE_Y + USB_SEAL["t"] + 0.01)))


def tapon_usb():
    """Tapón de TPU 85A para la boca del USB (enrasado, 0,1 mm de apriete): estanqueidad real cuando no se carga."""
    y_out = CY + IN_Y / 2 + WALL
    t = slot_y(USB["w"] + 0.1, USB["h"] + 0.1, y_out - 3.0, y_out)
    return t.cut(slot_y(4.0, 1.6, y_out - 0.8, y_out + 0.01, zc=USB["zc"] - 1.6))   # muesca para sacarlo con la uña


def separador():
    """Separador entre la PCB principal y la placa vacía (imprimir 4): el tornillo pasa por dentro."""
    h = Z_BARE_TOP - PCB_T - Z_PCB_TOP
    return cyl(0, 0, 0, SPACER_D, h).cut(cyl(0, 0, -0.01, M3["hole"], h + 0.02))


def refs():
    r = {}
    r["bateria"] = box(0, 0, 0.02, BAT["x"], BAT["y"], BAT["t"] - 0.02)
    r["pcb"] = rbox(PCB, PCB, PCB_T, 3.0, Z_PCB_F)
    r["placa_vacia"] = rbox(PCB, PCB, PCB_T, 3.0, Z_BARE_TOP - PCB_T)
    r["antena"] = box(0, 0, Z_BARE_TOP + 0.02, ANT["side"], ANT["side"], ANT["top"] - Z_BARE_TOP - 0.04)
    r["usb_c"] = box(USB["x"], 30.0 - 3.6, Z_PCB_F - 3.2, 8.9, 7.2, 3.2)
    return r


def main():
    parts = {"AVO_CASCO_V5P_CAJA_superior": superior(), "AVO_CASCO_V5P_CAJA_inferior": inferior(),
             "AVO_CASCO_V5P_CAJA_junta_TPU": junta(), "AVO_CASCO_V5P_CAJA_separador_x4": separador(),
             "AVO_CASCO_V5P_CAJA_junta_USB_TPU": junta_usb(), "AVO_CASCO_V5P_CAJA_tapon_USB_TPU": tapon_usb()}
    rf = refs()
    rep = {"piezas": {}, "interferencias": {}, "medidas": {}}
    for n, p in parts.items():
        v = p.val()
        bb = v.BoundingBox()
        if len(p.solids().vals()) > 1:
            for so in p.solids().vals():
                b2 = so.BoundingBox()
                print("SOLIDO", n, round(so.Volume(), 2), [round(v, 2) for v in (b2.xmin, b2.xmax, b2.ymin, b2.ymax, b2.zmin, b2.zmax)])
        rep["piezas"][n] = dict(solidos=len(p.solids().vals()), volumen_cm3=round(v.Volume() / 1000, 2),
                                peso_petg_g=round(v.Volume() / 1000 * 1.27, 1),
                                caja_mm=[round(bb.xlen, 2), round(bb.ylen, 2), round(bb.zlen, 2)])
        cq.exporters.export(p, os.path.join(OUT, n + ".stl"), tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(p, os.path.join(OUT, n + ".step"))
    for n, p in rf.items():
        cq.exporters.export(p, os.path.join(OUT, "ref_" + n + ".stl"))
    for pn, p in parts.items():
        if "separador" in pn or "USB" in pn:
            continue   # pieza suelta (no está colocada en el conjunto)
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
    rep["medidas"] = dict(exterior_mm=[OUT_X, OUT_Y],
                          cuerpo_mm=[OUT_X, OUT_Y], altura_total_mm=round(INF_T + CEIL + TOP_T, 2),
                          z_cara_F_pcb=Z_PCB_F, z_placa_vacia_arriba=Z_BARE_TOP, z_antena_arriba=ANT["top"], techo_interior=CEIL,
                          usb_c=USB, sma=SMA, insertos="M3 × 5,7 de calor (agujero 4,0 × 6,0)",
                          tornillos="4 × M3 × 28 avellanados, interiores por los taladros de la PCB",
                          separador_mm=round(Z_BARE_TOP - PCB_T - Z_PCB_TOP, 2))
    json.dump(rep, open(os.path.join(OUT, "informe.json"), "w"), indent=1, ensure_ascii=False)
    print(json.dumps(rep, ensure_ascii=False))


if __name__ == "__main__":
    main()
