"""Turn SolidCraft's face DXF of the steel plate's top face into the shop DXF (R12, layered).
Usage: python3 scripts/steel_dxf.py steel_top_face_raw.dxf out/steel_right.dxf [--mirror]
Layers as CONSTRAINTS.md: OUTLINE, THRU_3.4, CSK_6.4_UNDERSIDE, POCKET_10.5x0.8_UNDERSIDE. Viewed from the top face."""
import sys, math
FEET = [(98, -134), (99, -48), (215, -53), (215, -112)]   # = SteelFoot1-4, plan (x, y) where their axes meet the plate's top face
INSERTS = [(109, -130), (203, -119), (205, -49), (125, -50), (154, -125), (173, -44)]   # = BottomInsert1-6 / SteelHole1-6, same
# The plate lies on the tilted base bottom (BASE_TILT). SolidCraft's face DXF is the face flattened to true size:
# x unchanged, y stretched by 1/cos(tilt) about some origin. That map is fitted from the six holes and used for the feet.
HOLE_R, CSK_R, FOOT_R = 1.7, 3.2, 5.25

def entities(path):
    lines = [l.strip() for l in open(path)]
    pairs = list(zip(lines[0::2], lines[1::2]))
    i = next(k for k, p in enumerate(pairs) if p == ("2", "ENTITIES"))
    cur = None
    for code, val in pairs[i + 1:]:
        if code == "0":
            if cur: yield cur
            if val == "ENDSEC": return
            cur = {"type": val}
        elif cur is not None and code in ("10", "20", "11", "21", "40", "50", "51"):
            if cur["type"] == "SPLINE": cur.setdefault(code, []).append(float(val))
            else: cur[code] = float(val)

src, dst = sys.argv[1], sys.argv[2]
sx = -1 if "--mirror" in sys.argv else 1
out = ["0", "SECTION", "2", "ENTITIES"]
def ent(kind, layer, **codes):
    out.extend(["0", kind, "8", layer])
    for k, v in codes.items():
        out.extend([k.lstrip("_"), "%.4f" % v])
n = {"OUTLINE": 0, "THRU": 0}
holes = []
for e in entities(src):
    t = e["type"]
    if t == "LINE":
        ent("LINE", "OUTLINE", _10=sx*e["10"], _20=e["20"], _30=0, _11=sx*e["11"], _21=e["21"], _31=0); n["OUTLINE"] += 1
    elif t == "ARC":
        a1, a2 = e["50"], e["51"]
        if sx < 0: a1, a2 = (180 - a2) % 360, (180 - a1) % 360
        ent("ARC", "OUTLINE", _10=sx*e["10"], _20=e["20"], _30=0, _40=e["40"], _50=a1, _51=a2); n["OUTLINE"] += 1
    elif t == "SPLINE":   # cubic Bezier pieces of the drafted corners: R12 has no splines, so 8 lines each
        P = list(zip(e["10"], e["20"]))
        assert len(P) == 4, e
        def bez(u):
            w = ((1-u)**3, 3*u*(1-u)**2, 3*u*u*(1-u), u**3)
            return sum(a*p[0] for a, p in zip(w, P)), sum(a*p[1] for a, p in zip(w, P))
        pts = [bez(k / 8) for k in range(9)]
        for (x1, y1), (x2, y2) in zip(pts, pts[1:]):
            ent("LINE", "OUTLINE", _10=sx*x1, _20=y1, _30=0, _11=sx*x2, _21=y2, _31=0); n["OUTLINE"] += 1
    elif t == "CIRCLE":
        assert abs(e["40"] - HOLE_R) < 1e-3, e
        holes.append((e["10"], e["20"]))
    else:
        raise SystemExit("unexpected entity %s" % t)
for x, y in holes:
    ent("CIRCLE", "THRU_3.4", _10=sx*x, _20=y, _30=0, _40=HOLE_R)
    ent("CIRCLE", "CSK_6.4_UNDERSIDE", _10=sx*x, _20=y, _30=0, _40=CSK_R)
# fit the plan -> face map y' = a*y + b from the holes (matched by x), check it, then place the feet with it
plan = dict(INSERTS)
assert sorted(round(x, 3) for x, _ in holes) == sorted(plan), (holes, plan)
pairs = [(plan[round(x, 3)], y) for x, y in holes]
m = len(pairs); sy = sum(p for p, _ in pairs); sq = sum(q for _, q in pairs)
a = (m*sum(p*q for p, q in pairs) - sy*sq) / (m*sum(p*p for p, _ in pairs) - sy*sy); b = (sq - a*sy) / m
assert max(abs(a*p + b - q) for p, q in pairs) < 1e-3, pairs
print("face map: y' = %.6f*y + %.4f (1/cos tilt -> %.3f deg)" % (a, b, math.degrees(math.acos(1/a))))
for x, y in [(x, a*y + b) for x, y in FEET]:
    ent("CIRCLE", "POCKET_10.5x0.8_UNDERSIDE", _10=sx*x, _20=y, _30=0, _40=FOOT_R)
out.extend(["0", "ENDSEC", "0", "EOF"])
open(dst, "w").write("\n".join(out) + "\n")
print(dst, "outline", n["OUTLINE"], "holes", sorted((round(x, 3), round(y, 3)) for x, y in holes), "feet", len(FEET))
