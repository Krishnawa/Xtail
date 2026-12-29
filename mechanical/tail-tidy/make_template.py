"""Xpulse PVC tail tidy, WIDE TIP version: flat cutting template (all sizes in mm).

Change a size below and run:  python3 make_template.py
Needs: pip install reportlab ezdxf
Axes: x = across the bike (0 = centre line), y = along it (0 = front edge, + = to the tip).
"""
import math
import ezdxf
from reportlab.lib.units import mm
from reportlab.pdfgen import canvas

# ---- MEASURED ----
HOLE_SPACING = 105.0      # the two middle holes just behind the seat cut-out, centre to centre

ARM_HOLE_BACK = 35.0      # side holes moved this far towards the tail; the outline stays the same

# ---- ESTIMATED from the photo: check on the bike ----
HOLE_FROM_EDGE = 25.0     # front edge to hole centres
HOLE_DIA = 6.5            # clearance for an M6 bolt
CUTOUT_WIDTH = 170.0      # gap between the arms, where the seat sits
BODY_WIDTH = 260.0        # widest part of the body, before any bending
BODY_LENGTH = 345.0       # front edge to tip
TIP_WIDTH = 146.0         # width where the blunt tip starts (the slim version has 116)
ARM_LENGTH = 165.0        # front edge to end of arm
ARM_HOLE_SPACING = 236.0  # left arm hole to right arm hole, measured flat
ARM_END_RADIUS = 15.0
BEND_FRONT, BEND_REAR = 72.0, 45.0   # bend line distance from centre, front and rear

DRAFT = "WIDE TIP, side holes 35 mm back"


def fillet(a, b, c, r, n=14):
    """Points rounding corner b, between a and c, with radius r."""
    def unit(p, q):
        d = math.dist(p, q)
        return (q[0] - p[0]) / d, (q[1] - p[1]) / d
    u, v = unit(b, a), unit(b, c)
    half = math.acos(max(-1, min(1, u[0] * v[0] + u[1] * v[1]))) / 2
    t = r / math.tan(half)
    p, q = [(b[0] + t * w[0], b[1] + t * w[1]) for w in (u, v)]
    w = (u[0] + v[0], u[1] + v[1])
    k = r / math.sin(half) / math.hypot(*w)
    o = (b[0] + w[0] * k, b[1] + w[1] * k)
    a0 = math.atan2(p[1] - o[1], p[0] - o[0])
    da = math.atan2(q[1] - o[1], q[0] - o[0]) - a0
    da = (da + math.pi) % (2 * math.pi) - math.pi
    return [(o[0] + r * math.cos(a0 + da * i / n), o[1] + r * math.sin(a0 + da * i / n))
            for i in range(n + 1)]


def tangent(p, c, r, side):
    """Point where the line from p touches the circle (c, r)."""
    d = math.dist(p, c)
    a = math.atan2(p[1] - c[1], p[0] - c[0]) + side * math.acos(r / d)
    return c[0] + r * math.cos(a), c[1] + r * math.sin(a)


def half_outline():
    inner, outer = (CUTOUT_WIDTH / 2, 0), (BODY_WIDTH / 2, 0)
    c = (ARM_HOLE_SPACING / 2, ARM_END_RADIUS - ARM_LENGTH)
    t1, t2 = tangent(inner, c, ARM_END_RADIUS, 1), tangent(outer, c, ARM_END_RADIUS, -1)
    pts = [(0, 0)] + fillet((0, 0), inner, t1, 12)
    a1, a2 = [math.atan2(t[1] - c[1], t[0] - c[0]) for t in (t1, t2)]
    if a2 < a1:
        a2 += 2 * math.pi
    pts += [(c[0] + ARM_END_RADIUS * math.cos(a1 + (a2 - a1) * i / 32),
             c[1] + ARM_END_RADIUS * math.sin(a1 + (a2 - a1) * i / 32)) for i in range(33)]
    # gently bowed side, then the blunt tip
    corner, tip = (TIP_WIDTH / 2, BODY_LENGTH - 27), (0, BODY_LENGTH)
    mid = ((outer[0] + corner[0]) / 2 + 9, corner[1] / 2)
    side = [((1-s)**2 * outer[0] + 2*s*(1-s) * mid[0] + s*s * corner[0],
             (1-s)**2 * outer[1] + 2*s*(1-s) * mid[1] + s*s * corner[1])
            for s in (i / 40 for i in range(41))]
    rounded = fillet(side[-6], corner, tip, 22)
    pts += [p for p in side if p[1] < rounded[0][1]] + rounded
    nose = fillet((TIP_WIDTH / 2, BODY_LENGTH - 27), tip, (-TIP_WIDTH / 2, BODY_LENGTH - 27), 60)
    return pts + nose[:8]


RIGHT = half_outline()
OUTLINE = RIGHT + [(-x, y) for x, y in reversed(RIGHT) if x > 1e-6]
MAIN_HOLES = [(s * HOLE_SPACING / 2, HOLE_FROM_EDGE) for s in (-1, 1)]
ARM_HOLES = [(s * ARM_HOLE_SPACING / 2, ARM_END_RADIUS - ARM_LENGTH + ARM_HOLE_BACK) for s in (-1, 1)]
BENDS = [((s * BEND_FRONT, 0), (s * BEND_REAR, BODY_LENGTH - 45)) for s in (-1, 1)]
XMAX = max(x for x, _ in OUTLINE)
RED, BLUE, GREY = (.8, .1, .1), (.1, .3, .75), (.45, .45, .45)


def draw_part(c, X, Y, k=1.0):
    """Draw the part. X and Y map part mm to page mm; k scales the hole sizes."""
    c.setStrokeColorRGB(0, 0, 0); c.setLineWidth(.9); c.setDash()
    p = c.beginPath()
    for i, (x, y) in enumerate(OUTLINE):
        (p.lineTo if i else p.moveTo)(X(x) * mm, Y(y) * mm)
    p.close(); c.drawPath(p)
    c.setLineWidth(.6); c.setStrokeColorRGB(*BLUE); c.setDash(8, 4)
    for a, b in BENDS:
        c.line(X(a[0]) * mm, Y(a[1]) * mm, X(b[0]) * mm, Y(b[1]) * mm)
    c.setStrokeColorRGB(*GREY); c.setLineWidth(.35); c.setDash([10, 3, 2, 3])
    c.line(X(0) * mm, Y(0) * mm, X(0) * mm, Y(BODY_LENGTH) * mm)
    c.setDash()
    for hs, col in ((MAIN_HOLES, RED), (ARM_HOLES, (0, 0, 0))):
        c.setStrokeColorRGB(*col); c.setLineWidth(.6)
        for x, y in hs:
            c.circle(X(x) * mm, Y(y) * mm, HOLE_DIA / 2 * k * mm)
            r = 8 * k
            c.line((X(x)-r)*mm, Y(y)*mm, (X(x)+r)*mm, Y(y)*mm)
            c.line(X(x)*mm, (Y(y)-r)*mm, X(x)*mm, (Y(y)+r)*mm)


def text(c, x, y, s, size=9, col=(0, 0, 0), bold=False, align="l"):
    font = "Helvetica-Bold" if bold else "Helvetica"
    if align == "c":   # clear the centre line behind the words
        w = c.stringWidth(s, font, size) + 4
        c.setFillColorRGB(1, 1, 1)
        c.rect(x * mm - w / 2, y * mm - size * .22, w, size, stroke=0, fill=1)
    c.setFillColorRGB(*col); c.setFont(font, size)
    {"l": c.drawString, "c": c.drawCentredString, "r": c.drawRightString}[align](x * mm, y * mm, s)


def scale_bar(c, x, y):
    c.setStrokeColorRGB(0, 0, 0); c.setLineWidth(.7); c.setDash()
    c.line(x * mm, y * mm, (x + 100) * mm, y * mm)
    for i in range(11):
        h = 4 if i % 5 == 0 else 2
        c.line((x + 10 * i) * mm, y * mm, (x + 10 * i) * mm, (y + h) * mm)
    text(c, x + 50, y - 4.5, "Must measure exactly 100 mm", 9, align="c")


def dim(c, x1, y1, x2, y2, label, col, side=1):
    """Dimension line, horizontal or vertical, in page mm."""
    c.setStrokeColorRGB(*col); c.setLineWidth(.5); c.setDash()
    c.line(x1 * mm, y1 * mm, x2 * mm, y2 * mm)
    vert = abs(x1 - x2) < 1e-6
    for x, y in ((x1, y1), (x2, y2)):
        if vert: c.line((x - 1.5) * mm, y * mm, (x + 1.5) * mm, y * mm)
        else: c.line(x * mm, (y - 1.5) * mm, x * mm, (y + 1.5) * mm)
    if vert:
        text(c, x1 + 2 * side, (y1 + y2) / 2 - 1, label, 9, col, align="l" if side > 0 else "r")
    else:
        text(c, (x1 + x2) / 2, y1 + 1.5, label, 9, col, True, "c")


def tiles(c):
    """Three A4 landscape pages. The measured hole pair stays whole on one page."""
    W, H, M, STEP, START = 297, 210, 10, 180, -175
    n = 3
    if XMAX > (W - 2 * M) / 2 or START > -ARM_LENGTH or START + STEP * (n - 1) + 190 < BODY_LENGTH:
        raise SystemExit("Part no longer fits three A4 pages: adjust tiles().")
    for i in range(n):
        y0 = START + i * STEP
        X = lambda x: W / 2 + x
        Y = lambda y: M + y - y0
        c.setPageSize((W * mm, H * mm)); c.saveState()
        p = c.beginPath(); p.rect(M * mm, M * mm, (W - 2 * M) * mm, (H - 2 * M) * mm)
        c.clipPath(p, stroke=0); draw_part(c, X, Y); c.restoreState()
        # joins: the same line and crosses are printed on both neighbouring pages
        for j in range(1, n):
            for yy in (START + j * STEP, START + j * STEP + 10):
                if y0 - .01 <= yy <= y0 + 190.01:
                    c.setStrokeColorRGB(*GREY); c.setLineWidth(.3); c.setDash(2, 3)
                    c.line(M * mm, Y(yy) * mm, (W - M) * mm, Y(yy) * mm); c.setDash()
            yy = START + j * STEP + 5
            if y0 <= yy <= y0 + 190:
                for x in (-100, 0, 100):
                    c.line(X(x-3)*mm, Y(yy)*mm, X(x+3)*mm, Y(yy)*mm)
                    c.line(X(x)*mm, Y(yy-3)*mm, X(x)*mm, Y(yy+3)*mm)
        title = f"Sheet {i + 5}: " + ("arms and front edge", "body and measured holes", "tip")[i]
        if i < 2: text(c, X(0), Y((-61, 139)[i]), "WIDE TIP", 13, BLUE, True, "c")
        else: text(c, M + 5, Y(348), "WIDE TIP", 13, BLUE, True)
        if i == 0:
            text(c, X(0), Y(-70), title, 13, bold=True, align="c")
            text(c, X(0), Y(-78), "Seat goes in this gap. Sheet 6 joins above.", 10, align="c")
            text(c, X(0), Y(-86), f"Side holes moved {ARM_HOLE_BACK:g} mm back towards the tail. Ignore “old hole”.", 9, RED, True, "c")
            c.setStrokeColorRGB(*GREY); c.setLineWidth(.4); c.setDash(1.5, 1.5)
            for sx, hy in ARM_HOLES:                     # old position, for reference
                c.circle(X(sx) * mm, Y(hy - ARM_HOLE_BACK) * mm, HOLE_DIA / 2 * mm)
                text(c, X(sx), Y(hy - ARM_HOLE_BACK) - 7, "old hole", 7, GREY, align="c")
                c.setStrokeColorRGB(*GREY)
                dim(c, X(sx + 7), Y(hy - ARM_HOLE_BACK), X(sx + 7), Y(hy), f"{ARM_HOLE_BACK:g}", GREY, 1)
                c.setDash(1.5, 1.5)
            c.setDash()
            scale_bar(c, X(-50), Y(-110))
        elif i == 1:
            dim(c, X(-HOLE_SPACING/2), Y(42), X(HOLE_SPACING/2), Y(42), f"{HOLE_SPACING:g} mm measured, centre to centre", RED)
            text(c, X(0), Y(130), title, 13, bold=True, align="c")
            text(c, X(0), Y(122), "Sheet 5 joins below, sheet 7 above.", 10, align="c")
            text(c, X(0), Y(114), f"Holes drawn {HOLE_DIA:g} mm for M6. Check your bolt size.", 9, align="c")
            scale_bar(c, X(-50), Y(92))
        else:
            text(c, M + 5, Y(362), title, 13, bold=True)
            text(c, M + 5, Y(355), "Sheet 6 joins below.", 10)
            scale_bar(c, W - M - 107, Y(362))
        c.showPage()


def dxf(path):
    d = ezdxf.new("R2010", setup=True); d.units = ezdxf.units.MM
    for name, colour, lt in (("CUT", 7, "CONTINUOUS"), ("HOLES_MEASURED", 1, "CONTINUOUS"),
                             ("HOLES_ESTIMATED", 3, "CONTINUOUS"), ("BEND_UNCONFIRMED", 5, "DASHED")):
        d.layers.add(name, color=colour, linetype=lt)
    m = d.modelspace()
    m.add_lwpolyline(OUTLINE, close=True, dxfattribs={"layer": "CUT"})
    for hs, layer in ((MAIN_HOLES, "HOLES_MEASURED"), (ARM_HOLES, "HOLES_ESTIMATED")):
        for h in hs: m.add_circle(h, HOLE_DIA / 2, dxfattribs={"layer": layer})
    for a, b in BENDS: m.add_line(a, b, dxfattribs={"layer": "BEND_UNCONFIRMED"})
    d.saveas(path)


if __name__ == "__main__":
    c = canvas.Canvas("tail-tidy-template-A4.pdf")
    c.setTitle("Xpulse PVC tail tidy, A4 full-size template")
    tiles(c); c.save()
    dxf("tail-tidy-template.dxf")
    print(f"Part: {2 * XMAX:.0f} x {BODY_LENGTH + ARM_LENGTH:.0f} mm flat")
