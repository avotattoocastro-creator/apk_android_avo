"""AVO BACK V5 CASCO PROTOTIPO A · VARIANTE SR2636 (SinoGNSS K801S) — 22/12/2026, petición del usuario.

Apilado nuevo (de abajo arriba): suelo · batería · PLACA-CUÑA del anillo (1,0) · SR2636 (26 × 36 × 4,3, centrado) · 0,3 ·
componentes de la cara F (≤ 3,2: el WROOM queda encima del SR en cualquier posición) · PCB 60 × 60 · antena encima de la
PCB, que hace de plano de masa (sin URTK1.2 ni placa de masa).
El ANILLO DE LUZ es ahora una sola pieza con: el aro translúcido (igual que antes, centrado en los LED), 4 patas pegadas
por dentro de la pared de la base y una placa-cuña sobre la batería con un marco que centra el SR2636. La placa tiene
muescas abiertas al borde para los hilos del pogo, de la batería y del táctil, y huecos para las columnas de los tornillos.
Esta pasada: BASE y ANILLO. La TAPA es PROVISIONAL (antena de referencia 35 × 35 × 12,4 sobre la PCB) hasta elegir la
antena L1/L5. Todas las medidas del SR2636 salen de su hoja de datos (E): medir la placa real antes de imprimir.
Se genera desde avo_casco_v5p.py (mismo workflow), en out/sr/.
"""
import json
import math
import os

import cadquery as cq

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out", "sr")
os.makedirs(OUT, exist_ok=True)
MEC = json.load(open(os.path.join(HERE, "..", "PCB", "pcb_mecanica.json"), encoding="utf-8"))

# ---------------------------------------------------------------- parámetros
PCB = dict(side=MEC["placa"]["lado"], r=MEC["placa"]["radio_esquina"], t=MEC["placa"]["espesor"])
CL = 0.3                                   # holgura PCB ↔ pared
WALL = 2.4
IN = PCB["side"] + 2 * CL                  # interior 51,6
OUTS = IN + 2 * WALL                       # exterior 56,4
R_OUT = PCB["r"] + CL + WALL
FLOOR = 1.4
BAT = dict(x=50.0, y=37.0, t=8.5)          # (E) celda 1S ≥ 2000 mAh: envolvente máxima
Z_BAT0 = FLOOR
SR = dict(x=26.0, y=36.0, h=4.3, cl=0.3)   # (E) SR2636SN, hoja de datos: 26 × 36 × 4,3 (con el USB-C)
PLATE = dict(t=1.0, gap=0.2, fence_t=1.2, fence_h=2.0, fence_open=16.0, tab_w=8.0, tab_t=1.2, tab_gap=0.2)
Z_PL0 = Z_BAT0 + BAT["t"] + PLATE["gap"]   # placa-cuña sobre la batería
Z_PL1 = Z_PL0 + PLATE["t"]
Z_SR0, Z_SR1 = Z_PL1, Z_PL1 + SR["h"]
Z_F = Z_SR1 + 0.3 + MEC["altura_max_cara_F"]   # cara F de la PCB (hacia abajo): el WROOM (3,2) queda sobre el SR
Z_PCB_TOP = Z_F + PCB["t"]                 # cara B (masa) = junta anillo/tapa
Z_LED = Z_F - 1.0                          # centro de la luz de los SK6812SIDE-A (2,0 de alto, colgando de la cara F)
RING_H = 3.0                               # anillo de luz de 3,0 mm centrado en los LED (petición del usuario: más bajo)
Z_RING0 = Z_LED - RING_H / 2               # unión base/anillo (pegada)
Z_RING1 = Z_LED + RING_H / 2               # unión anillo/tapa (pegada); la tapa baja por fuera del canto de la PCB
GLUE = 0.05                                # holgura para el pegamento en cada unión
ANT = dict(side=35.0, h=12.4)              # PROVISIONAL: envolvente de referencia hasta elegir la antena L1/L5
ANT_C = (0.0, 0.0)
Z_ANT0 = Z_PCB_TOP                         # la antena apoya en la cara B: la PCB es su plano de masa
Z_CEIL = Z_ANT0 + ANT["h"] + 0.3
TOP_T = 1.2
H = Z_CEIL + TOP_T
SCREWS = [(-x, y) for x, y in MEC["taladros"]]
SCREW = dict(hole=2.8, cb_d=5.0, cb_h=2.6, boss=6.6, post=6.0, insert_d=3.6, insert_h=4.6)
GASKET = dict(c=WALL / 2, w_groove=1.0, depth=0.8, w=0.9, h_free=1.1)
POGO = dict(n=5, pitch=2.3, f_l=21.7, f_w=6.25, f_t=3.5, face_l=20.1, face_w=4.65, face_h=1.7, clear=0.2,
            y=+(IN / 2 - 6.25 / 2 - 0.2 + 0.05), cup_wall=0.6, cup_z=5.5)    # (E) hasta tener el STEP real
BAT_CON = dict(l=14.0, w=6.2, h=4.6, x=-13.5, y=-(IN / 2 - 6.2 / 2 - 1.2), z0=2.8)   # (E) PH 2.0 macho + hembra
MAG = dict(d=6.0, t=2.0, skin=0.3, pos=[(-16.0, -25.0), (16.0, -25.0), (-16.0, 25.0), (16.0, 25.0)])   # PROTO A: +2,5 y ±16 (copa del pogo en +Y)
U8 = next(e for e in MEC["envolventes"] if e[0] == "U8")
HALL_XY = (-(U8[1] + U8[3]) / 2, (U8[2] + U8[4]) / 2)
CHAMF = 1.2                                # chaflán inferior de la cápsula = alojamiento de la base del casco
J7 = MEC["hilos"]["J7"]["pos"]           # hilo del electrodo táctil en la PCB (REV B)
TOUCH = dict(x=-J7[0], y=J7[1], len=9.0, wall=1.4, z0=FLOOR + 2.6, dot_d=5.0, dot_h=0.3)
HB = dict(t=3.5, ring=9.5, rim=1.8, recess=1.2, helmet_r=110.0, sag=8.0, hall_mag=(8.0, 3.0))


def rrect(lx, ly, r, h, z0=0.0):
    return cq.Workplane("XY").workplane(offset=z0).rect(lx, ly).extrude(h).edges("|Z").fillet(r)


def box(cx, cy, z0, lx, ly, h):
    return cq.Workplane("XY").box(lx, ly, h, centered=(True, True, False)).translate((cx, cy, z0))


def cyl(cx, cy, z0, d, h):
    return cq.Workplane("XY").circle(d / 2).extrude(h).translate((cx, cy, z0))


def shell_ring(off_out, off_in, h, z0):
    return rrect(OUTS - 2 * off_out, OUTS - 2 * off_out, R_OUT - off_out, h, z0).cut(
        rrect(OUTS - 2 * off_in, OUTS - 2 * off_in, max(R_OUT - off_in, 0.3), h + 2, z0 - 1))


# ---------------------------------------------------------------- base
def base():
    b = rrect(OUTS, OUTS, R_OUT, Z_RING0).faces("<Z").edges().chamfer(CHAMF)
    b = b.cut(rrect(IN, IN, PCB["r"] + CL, Z_PCB_TOP, z0=FLOOR))
    # columnas de los tornillos (apoyo de la PCB en la cara F)
    for (x, y) in SCREWS:
        zc = Z_F - MEC["altura_max_cara_F"] - 0.2   # REV B: el cambio de Ø se baja con la altura máxima (WROOM 3,2)
        b = b.union(cyl(x, y, 0, SCREW["boss"], zc + 0.1))
        b = b.union(cyl(x, y, zc, 5.6, Z_F - zc))   # bajo la PCB: Ø5,6 (la esquina del WROOM queda a 3,17 del taladro)
    # pogo: zona maciza hasta la base del reborde, alojamiento del reborde, copa de epoxi y paso de la cara
    py, cl = POGO["y"], POGO["clear"]
    fl, fw = POGO["f_l"] + 2 * cl, POGO["f_w"] + 2 * cl
    zf = POGO["face_h"]
    b = b.union(box(0, py, FLOOR - 0.1, fl + 2 * POGO["cup_wall"], fw + 2 * POGO["cup_wall"], POGO["cup_z"] - FLOOR + 0.1)
                .intersect(rrect(IN, IN, PCB["r"] + CL, 20, 0)))
    stad = lambda l, w, h, z0: rrect(l, w, w / 2 - 0.01, h, z0).translate((0, py, 0))
    b = b.cut(stad(fl, fw, POGO["cup_z"] + 1 - zf, zf))                                   # reborde + copa
    b = b.cut(stad(POGO["face_l"] + 2 * cl, POGO["face_w"] + 2 * cl, zf + 1.01, -1))      # cara a ras del fondo
    # táctil (REV B): rebaje interior de la pared hasta 1,4 mm frente a J7 (lámina de cobre) y punto en relieve fuera
    sx = 1 if TOUCH["x"] > 0 else -1
    d_cut = WALL - TOUCH["wall"]
    z1 = Z_RING0 - 1.5
    b = b.cut(box(sx * (IN / 2 + d_cut / 2 - 0.05), TOUCH["y"], TOUCH["z0"], d_cut + 0.1, TOUCH["len"], z1 - TOUCH["z0"]))
    # marca GRABADA (no en relieve: no puede agrandar la planta): anillo Ø5 de 0,6 de ancho y 0,3 de hondo
    ring_ = (cq.Workplane("YZ").circle(TOUCH["dot_d"] / 2).circle(TOUCH["dot_d"] / 2 - 0.6)
             .extrude(TOUCH["dot_h"] + 0.5))
    b = b.cut(ring_.translate((sx * (OUTS / 2 - TOUCH["dot_h"]) if sx > 0 else -(OUTS / 2 + 0.5), TOUCH["y"],
                               (TOUCH["z0"] + z1) / 2)))
    # cuna de la batería: topes bajos en las 4 esquinas de la celda
    for sx in (-1, 1):
        for sy in (-1, 1):
            x0, y0 = sx * (BAT["x"] / 2 + 0.25 + 0.4), sy * (BAT["y"] / 2 + 0.25 + 0.4)
            b = b.union(box(x0, sy * (BAT["y"] / 2 - 3), FLOOR - 0.1, 0.8, 6, 2.1).intersect(rrect(IN, IN, PCB["r"] + CL, 20, 0)))
            if sy < 0:      # PROTO A: el pogo pasa a +Y; allí hace de tope la pared de su copa
                b = b.union(box(sx * (BAT["x"] / 2 - 3), y0, FLOOR - 0.1, 6, 0.8, 2.1))
    # imanes de sujeción: recrecido interior y alojamiento desde dentro (0,3 de piel abajo)
    for (x, y) in MAG["pos"]:
        b = b.union(cyl(x, y, FLOOR - 0.1, MAG["d"] + 1.6, MAG["skin"] + MAG["t"] + 0.2 - FLOOR + 0.1))
        b = b.cut(cyl(x, y, MAG["skin"], MAG["d"] + 0.15, MAG["t"] + 0.2 + 5))
    # tornillos: avellanado (cabeza + junta tórica) y paso
    for (x, y) in SCREWS:
        b = b.cut(cyl(x, y, -1, SCREW["hole"], Z_PCB_TOP + 2)).cut(cyl(x, y, -1, SCREW["cb_d"], SCREW["cb_h"] + 1))
    # ranura de la junta en la cara superior de la pared
    return b


# ---------------------------------------------------------------- anillo de luz (resina translúcida, dos mitades pegadas)
def ring():
    """Aro translúcido + 4 patas + placa-cuña sobre la batería + marco del SR2636, en una sola pieza."""
    r = shell_ring(0.0, WALL, RING_H - 2 * GLUE, Z_RING0 + GLUE)
    half = IN / 2
    # placa-cuña (holgura 0,3 con la pared)
    pl = rrect(IN - 0.6, IN - 0.6, PCB["r"] + CL - 0.3, PLATE["t"], Z_PL0)
    for (x, y) in SCREWS:                                   # columnas de los tornillos
        pl = pl.cut(cyl(x, y, Z_PL0 - 1, SCREW["boss"] + 1.0, PLATE["t"] + 2))
    for (x0, x1, y0, y1) in NOTCHES:                        # muescas abiertas al borde para los hilos
        pl = pl.cut(box((x0 + x1) / 2, (y0 + y1) / 2, Z_PL0 - 1, x1 - x0, y1 - y0, PLATE["t"] + 2))
    # marco del SR2636 (abierto en los dos extremos cortos: pines y USB-C)
    fx, fy = SR["x"] + 2 * SR["cl"], SR["y"] + 2 * SR["cl"]
    ft = PLATE["fence_t"]
    fr = box(0, 0, Z_PL1 - 0.01, fx + 2 * ft, fy + 2 * ft, PLATE["fence_h"] + 0.01).cut(
        box(0, 0, Z_PL1 - 1, fx, fy, PLATE["fence_h"] + 2))
    fr = fr.cut(box(0, 0, Z_PL1 - 1, PLATE["fence_open"], fy + 2 * ft + 2, PLATE["fence_h"] + 2))
    pl = pl.union(fr)
    # patas: por dentro de la pared de la base (0,2 de holgura), de la placa al aro; arriba se meten 0,4 en el aro
    for (cx, cy, ax) in TABS:
        t, g, w = PLATE["tab_t"], PLATE["tab_gap"], PLATE["tab_w"]
        z0, z1 = Z_PL0, Z_RING0 + GLUE + 0.4
        if ax == "x":    # pared ±X
            s = 1 if cx > 0 else -1
            leg = box(s * (half - g - t / 2), cy, z0, t, w, z1 - z0)
            lip = box(s * (half - g - t / 2 + 0.4), cy, Z_RING0 + GLUE, t + 0.8, w, 0.4)
        else:            # pared ±Y
            s = 1 if cy > 0 else -1
            leg = box(cx, s * (half - g - t / 2), z0, w, t, z1 - z0)
            lip = box(cx, s * (half - g - t / 2 + 0.4), Z_RING0 + GLUE, w, t + 0.8, 0.4)
        pl = pl.union(leg).union(lip)
    return r.union(pl)


# hilos que atraviesan la placa-cuña (CAD = vista desde arriba: x = −X_PCB): pogo P1–P5, batería J2/J6, táctil J7
NOTCHES = [(2.4, 10.4, 23.0, 31.0), (12.8, 20.6, -31.0, -24.2), (24.6, 31.0, 13.8, 20.2)]
# patas: centro en la pared y eje; lejos de J16 (3,3 de alto, x −8,7…0,3 en +Y) y de los LED (2,0)
TABS = [(0.0, -30.0, "y"), (18.5, 30.0, "y"), (30.0, -4.0, "x"), (-30.0, 4.0, "x")]


# ---------------------------------------------------------------- tapa
def lid():
    t = rrect(OUTS, OUTS, R_OUT, H - Z_RING1, Z_RING1).faces(">Z").edges().chamfer(1.0)
    t = t.cut(rrect(IN, IN, PCB["r"] + CL, Z_CEIL - Z_RING1, Z_RING1 - 0.01))
    for (x, y) in SCREWS:
        t = t.union(cyl(x, y, Z_PCB_TOP, SCREW["post"], Z_CEIL - Z_PCB_TOP + 0.01))
        t = t.cut(cyl(x, y, Z_PCB_TOP - 0.1, SCREW["insert_d"], SCREW["insert_h"] + 0.1))
    # 4 topes cortos que sujetan la antena contra la placa de masa (en sus esquinas, a 0,3 de su cara superior)
    a = ANT["side"] / 2
    for sx in (-1, 1):
        for sy in (-1, 1):
            t = t.union(cyl(ANT_C[0] + sx * (a - 2.0), ANT_C[1] + sy * (a - 2.0), Z_ANT0 + ANT["h"], 2.0,
                            Z_CEIL - Z_ANT0 - ANT["h"] + 0.01))
    return t


def gasket(top=False):
    c, w = GASKET["c"], GASKET["w"]
    if top:      # en la ranura de la tapa, apoyada en la cara superior del anillo
        return shell_ring(c - w / 2, c + w / 2, GASKET["h_free"], Z_PCB_TOP + GASKET["depth"] - GASKET["h_free"])
    return shell_ring(c - w / 2, c + w / 2, GASKET["h_free"], Z_RING0 - GASKET["depth"])


# ---------------------------------------------------------------- base del casco
def _hb_common(curved):
    o = OUTS + 2 * HB["rim"] + 0.4
    z0 = -(HB["t"] + (HB["sag"] if curved else 0.0))
    hb = rrect(o, o, R_OUT + HB["rim"], HB["recess"] - z0, z0)
    # alojamiento de la cápsula: su chaflán inferior de 45° (1,2) con 0,2 de holgura; se suelta con un golpe lateral
    pocket = rrect(OUTS + 0.4, OUTS + 0.4, R_OUT + 0.2, 3.0, 0).faces("<Z").edges().chamfer(CHAMF)
    hb = hb.cut(pocket)
    win = rrect(OUTS - 2 * HB["ring"], OUTS - 2 * HB["ring"], 3.0, 40, -20)          # ventana central: anillo
    d_h = HB["hall_mag"][0]
    win = win.cut(cyl(HALL_XY[0], HALL_XY[1], -30, d_h + 3.2, 60))                  # deja macizo alrededor del imán del Hall
    hb = hb.cut(win)
    if curved:   # la carcasa del casco (esfera de radio helmet_r) no puede quedar dentro de la base
        R = HB["helmet_r"]
        hb = hb.cut(cq.Workplane("XY").sphere(R).translate((0, 0, -HB["t"] - R)))
    for (x, y) in MAG["pos"]:   # imanes frente a los de la cápsula: alojamiento desde arriba, 0,3 bajo el fondo
        hb = hb.cut(cyl(x, y, -MAG["t"] - 0.3, MAG["d"] + 0.15, MAG["t"] + 0.31))
    d, t = HB["hall_mag"]       # imán del Hall bajo el DRV5032 (despierta la placa)
    hb = hb.cut(cyl(HALL_XY[0], HALL_XY[1], -t - 0.3, d + 0.15, t + 0.31))
    return hb


def helmet_base_safe():
    try:
        hb = _hb_common(True)
        if len(hb.solids().vals()) == 1:
            return hb, "cóncava R%.0f (sobre el casco)" % HB["helmet_r"]
    except Exception as e:  # noqa: BLE001
        print("base cóncava:", e)
    return _hb_common(False), "plana"


# ---------------------------------------------------------------- referencias
def refs():
    r = {}
    r["bateria"] = box(0, 0, Z_BAT0 + 0.02, BAT["x"], BAT["y"], BAT["t"] - 0.04)
    pcb = rrect(PCB["side"], PCB["side"], PCB["r"], PCB["t"], Z_F)
    for (x, y) in SCREWS:
        pcb = pcb.cut(cyl(x, y, Z_F - 1, 2.8, 4))
    r["pcb"] = pcb
    comp = None
    for ref, x0, y0, x1, y1, h in MEC["envolventes"]:
        if h <= 0:
            continue
        bx = box(-(x0 + x1) / 2, (y0 + y1) / 2, Z_F - h, x1 - x0, y1 - y0, h - 0.02)
        comp = bx if comp is None else comp.union(bx)
    r["componentes_cara_F"] = comp
    r["antena"] = box(ANT_C[0], ANT_C[1], Z_ANT0 + 0.02, ANT["side"], ANT["side"], ANT["h"] - 0.04)
    r["sr2636"] = box(0, 0, Z_SR0 + 0.02, SR["x"], SR["y"], SR["h"] - 0.04)   # (E) envolvente con el USB-C
    py = POGO["y"]
    r["pogo_placa"] = (rrect(POGO["face_l"], POGO["face_w"], POGO["face_w"] / 2 - 0.01, POGO["face_h"], 0.02)
                       .union(rrect(POGO["f_l"], POGO["f_w"], POGO["f_w"] / 2 - 0.01, POGO["f_t"] - POGO["face_h"], POGO["face_h"] + 0.02))
                       .translate((0, py, 0)))
    m = None
    for (x, y) in MAG["pos"]:
        c = cyl(x, y, MAG["skin"] + 0.02, MAG["d"], MAG["t"])
        m = c if m is None else m.union(c)
    r["imanes_capsula"] = m
    # 19/11/2026: empalme de la batería en línea (coleta JST PH 2.0 soldada a BAT+/BAT− y el conector de la celda),
    # tumbado en la franja libre del fondo entre la batería y la pared, junto al costado por donde salen sus hilos.
    # Envolvente del par acoplado + curva del hilo (E): 14 × 6,2 × 4,6, apoyado por encima de las bases de los imanes.
    r["empalme_bateria"] = box(BAT_CON["x"], BAT_CON["y"], BAT_CON["z0"], BAT_CON["l"], BAT_CON["w"], BAT_CON["h"])
    return r


def main():
    parts = {"AVO_CASCO_V5P_SR_base": base(), "AVO_CASCO_V5P_SR_tapa_PROVISIONAL": lid(), "AVO_CASCO_V5P_SR_anillo_cuna": ring()}
    hb, kind = helmet_base_safe()
    parts["AVO_CASCO_V5P_SR_base_casco"] = hb
    rf = refs()
    rep = {"piezas": {}, "interferencias": {}, "medidas": {}}
    dens = {"junta": 1.20}
    for n, s in parts.items():
        nsol = len(s.solids().vals())
        if nsol != 1:
            print("AVISO %s: %d sólidos" % (n, nsol), [round(x.Volume(), 2) for x in s.solids().vals()])
        v = s.val().Volume() if nsol == 1 else sum(x.Volume() for x in s.solids().vals())
        bb = s.val().BoundingBox()
        d = 1.20 if "junta" in n else (1.15 if "resina" in n else 1.27)
        rep["piezas"][n] = dict(solidos=nsol, volumen_mm3=round(v, 1), peso_g=round(v * d / 1000, 1),
                                caja=[round(bb.xlen, 2), round(bb.ylen, 2), round(bb.zlen, 2)])
        cq.exporters.export(s, os.path.join(OUT, n + ".step"))
        cq.exporters.export(s, os.path.join(OUT, n + ".stl"), tolerance=0.02, angularTolerance=0.1)
    for n, s in rf.items():
        cq.exporters.export(s, os.path.join(OUT, "ref_" + n + ".stl"), tolerance=0.05)
    fixed = {k: v for k, v in parts.items() if "base_casco" not in k and "junta" not in k}
    for rn, r in rf.items():
        for pn, p in fixed.items():
            try:
                v = r.intersect(p).val().Volume()
            except Exception:  # noqa: BLE001
                v = 0.0
            if v > 0.01:
                rep["interferencias"]["%s × %s" % (rn, pn)] = round(v, 3)
    for a_, b_ in (("sr2636", "componentes_cara_F"), ("sr2636", "bateria"), ("sr2636", "pcb"),
                   ("empalme_bateria", "bateria"), ("empalme_bateria", "componentes_cara_F"),
                   ("empalme_bateria", "pcb")):
        try:
            v = rf[a_].intersect(rf[b_]).val().Volume()
        except Exception:  # noqa: BLE001
            v = 0.0
        if v > 0.01:
            rep["interferencias"]["%s × %s" % (a_, b_)] = round(v, 3)
    try:
        v = parts["AVO_CASCO_V5P_SR_anillo_cuna"].intersect(parts["AVO_CASCO_V5P_SR_base"]).val().Volume()
    except Exception:  # noqa: BLE001
        v = 0.0
    if v > 0.01:
        rep["interferencias"]["anillo_cuna × base"] = round(v, 3)
    rep["medidas"] = dict(capsula_mm=[round(OUTS, 2), round(OUTS, 2), round(H, 2)], interior_mm=round(IN, 2),
                          z_cara_F=round(Z_F, 2), z_junta=round(Z_PCB_TOP, 2), anillo_z=[round(Z_RING0, 2), round(Z_RING1, 2)], sellado="pegamento (tipo B-7000/T-7000) en las 2 uniones del anillo y entre sus mitades; sin juntas TPU", z_techo=round(Z_CEIL, 2),
                          bateria_max_mm=[BAT["x"], BAT["y"], BAT["t"]], base_casco=kind,
                          altura_total_sobre_casco_mm=round(H + HB["t"], 2),
                          tornillos="4 × M2,5 × 16 a ±%.1f (cabeza cilíndrica)" % abs(MEC["taladros"][0][0]) + " + junta tórica 2,5 × 1 + inserto M2,5 Ø3,5 × 4",
                          placa_cuna_z=[round(Z_PL0, 2), round(Z_PL1, 2)], sr2636_z=[round(Z_SR0, 2), round(Z_SR1, 2)],
                          tapa="PROVISIONAL (antena de referencia 35 × 35 × 12,4)",
                          antena_xy=[round(ANT_C[0], 2), round(ANT_C[1], 2)], antena_z=[round(Z_ANT0, 2), round(Z_ANT0 + ANT["h"], 2)],
                          hall_xy=[round(HALL_XY[0], 2), round(HALL_XY[1], 2)],
                          tactil=dict(xy=[round(TOUCH["x"], 2), round(TOUCH["y"], 2)], pared_mm=TOUCH["wall"],
                                      z=[round(TOUCH["z0"], 2), round(Z_RING0 - 1.5, 2)], largo_mm=TOUCH["len"]))
    asm = cq.Assembly(name="AVO_CASCO_V5P_SR")
    col = {"base": (0.12, 0.12, 0.14), "tapa": (0.85, 0.85, 0.88), "junta": (0.2, 0.2, 0.2), "base_casco": (0.8, 0.1, 0.1),
           "anillo": (0.75, 0.9, 1.0)}
    for n, s in parts.items():
        k = next((c for c in ("base_casco", "junta", "anillo", "tapa", "base") if c in n), "base")
        asm.add(s, name=n, color=cq.Color(*col[k], 1.0))
    rc = {"pcb": (0.1, 0.45, 0.2), "antena": (0.9, 0.7, 0.1), "bateria": (0.3, 0.5, 0.8), "sr2636": (0.1, 0.5, 0.15)}
    for n, s in rf.items():
        asm.add(s, name="ref_" + n, color=cq.Color(*rc.get(n, (0.8, 0.5, 0.2)), 1.0))
    asm.save(os.path.join(OUT, "AVO_CASCO_V5P_SR_CONJUNTO.step"))
    json.dump(rep, open(os.path.join(OUT, "informe.json"), "w"), ensure_ascii=False, indent=1)
    print(json.dumps(rep, ensure_ascii=False, indent=1))


if __name__ == "__main__":
    main()
