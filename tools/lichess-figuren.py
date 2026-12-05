#!/usr/bin/env python3
"""Wandelt ein Figurenset von lichess in eine Datei tcl/pieces/<name>.tcl.

Aufruf:
    python3 -I tools/lichess-figuren.py <verzeichnis> <setname> <ausgabe.tcl>

<verzeichnis> enthaelt die zwoelf Dateien wK.svg ... bP.svg aus
public/piece/<set>/ des lichess-Repositorys (lichess-org/lila). Laden ist
nicht Aufgabe dieses Skripts; Kopf und Lizenz der Ausgabe kommen aus der
Tabelle SETS unten.

Scidcs SVG-Leser (src/tk/svg) ist klein. Das Skript bringt die Dateien
deshalb in eine Form, die er sicher versteht:

- Namensraeume weg, xlink:href bleibt woertlich (so sucht der Leser).
- style-Angaben nur mit den Eigenschaften, die der Leser kennt.
- viewBox wird zu einer Verschiebung der Zeichnung; zwei unsichtbare
  Eckpunkte (ein Pfad nur aus Moveto-Befehlen) spannen die Flaeche auf.
  Der Renderer nimmt naemlich die Ausdehnung aller Pfade als Bildflaeche
  (tk_image.cpp: Breite = max + min). Ohne die Eckpunkte wuerde jede Figur
  fuer sich zentriert und auf ihre eigene Groesse gezogen - ein Bauer stuende
  dann so hoch wie ein Koenig. Ein Moveto allein zeichnet auch im
  Umriss-Modus nichts, ein unsichtbares Rechteck dagegen schon.
- Die Silhouette (<figur>,mask) ist dieselbe Zeichnung, durchweg schwarz.
"""

import sys
import os
import re
import math
import xml.etree.ElementTree as ET

# Name in Scidc, Verzeichnis bei lichess, Urheber, Lizenz, Quelle der Lizenz
SETS = {
    "letter":    ("Letter",    "usolando", "AGPLv3+",
                  "https://www.gnu.org/licenses/agpl-3.0.txt"),
    "pixel":     ("Pixel",     "therealqtpi", "AGPLv3+",
                  "https://www.gnu.org/licenses/agpl-3.0.txt"),
    "mpchess":   ("MPChess",   "Maxime Chupin (https://github.com/chupinmaxime)", "GPLv3+",
                  "https://www.gnu.org/licenses/gpl-3.0.txt"),
    "totoy":     ("Totoy",     "Kosal Sen", "CC BY 4.0",
                  "https://creativecommons.org/licenses/by/4.0/"),
    "firi":      ("Firi",      "James Faure (https://github.com/jfaure/Firi-pieceset)", "CC BY 4.0",
                  "https://creativecommons.org/licenses/by/4.0/"),
    "chessnut":  ("Chessnut",  "Alexis Luengas (https://github.com/LexLuengas/chessnut-pieces)",
                  "Apache License 2.0",
                  "https://www.apache.org/licenses/LICENSE-2.0"),
    "pirouetti": ("Pirouetti", "pirouetti (https://lichess.org/@/pirouetti)", "AGPLv3+",
                  "https://www.gnu.org/licenses/agpl-3.0.txt"),
}

PIECES = [(c + p, c + p.upper()) for c in "wb" for p in "kqrbnp"]

XLINK = "{http://www.w3.org/1999/xlink}"

# Was der Leser auswertet (svg_parser.cpp, parse_attr / parse_style).
PRESENTATION = {
    "fill", "fill-opacity", "fill-rule",
    "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin",
    "stroke-miterlimit", "stroke-opacity",
    "stop-color", "stop-opacity",
}

# Geometrie und Verweise je Element.
GEOMETRY = {
    "path": {"d"},
    "rect": {"x", "y", "width", "height"},
    "circle": {"cx", "cy", "r"},
    "ellipse": {"cx", "cy", "rx", "ry"},
    "line": {"x1", "y1", "x2", "y2"},
    "polyline": {"points"},
    "polygon": {"points"},
    "linearGradient": {"id", "x1", "y1", "x2", "y2", "gradientUnits",
                       "gradientTransform", "xlink:href"},
    "stop": {"offset"},
    "g": set(),
    "defs": set(),
}

SHAPES = {"path", "rect", "circle", "ellipse", "line", "polyline", "polygon"}

# Bewusst fallengelassen, weil sie das Bild nicht (merklich) aendern.
IGNORED = {"id", "opacity", "clip-rule", "shape-rendering", "image-rendering",
           "text-rendering", "space", "data-name"}


def local(name):
    return name.split("}", 1)[1] if name.startswith("{") else name


def number(text):
    text = f"{text:.6f}".rstrip("0").rstrip(".")
    return "0" if text in ("-0", "") else text


NUMBER = re.compile(r"[-+]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][-+]?[0-9]+)?")
ARGS = {"m": 2, "l": 2, "h": 1, "v": 1, "c": 6, "s": 4, "q": 4, "t": 2, "a": 7, "z": 0}


def tokenize_path(d):
    """(Befehl, [Zahlen]) je Segment; wiederholte Koordinaten einzeln."""
    i = 0
    n = len(d)
    cmd = None

    def skip(i):
        while i < n and (d[i].isspace() or d[i] == ","):
            i += 1
        return i

    while True:
        i = skip(i)
        if i >= n:
            return
        if d[i].isalpha():
            cmd = d[i]
            i += 1
            if cmd.lower() == "z":
                yield cmd, []
                continue
        elif cmd is None:
            raise ValueError("Pfad beginnt ohne Befehl: " + d[:40])
        args = []
        for k in range(ARGS[cmd.lower()]):
            i = skip(i)
            if cmd.lower() == "a" and k in (3, 4):
                if i >= n or d[i] not in "01":
                    raise ValueError("Bogenschalter erwartet: " + d[i:i + 20])
                args.append(float(d[i]))
                i += 1
                continue
            m = NUMBER.match(d, i)
            if not m:
                raise ValueError(f"Zahl erwartet bei {d[i:i + 20]!r}")
            args.append(float(m.group()))
            i = m.end()
        yield cmd, args
        if cmd == "M":
            cmd = "L"
        elif cmd == "m":
            cmd = "l"


def arc_to_cubics(x1, y1, rx, ry, phi, large, sweep, x2, y2):
    """SVG-Bogen als kubische Beziers (SVG 1.1, Anhang F.6)."""
    if (x1, y1) == (x2, y2):
        return []
    rx, ry = abs(rx), abs(ry)
    if rx == 0 or ry == 0:
        return [(x1, y1, x2, y2, x2, y2)]
    phi = math.radians(phi)
    cos, sin = math.cos(phi), math.sin(phi)
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p = cos * dx + sin * dy
    y1p = -sin * dx + cos * dy
    lam = (x1p / rx) ** 2 + (y1p / ry) ** 2
    if lam > 1:
        rx *= math.sqrt(lam)
        ry *= math.sqrt(lam)
    num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p
    den = rx * rx * y1p * y1p + ry * ry * x1p * x1p
    coef = math.sqrt(max(0.0, num / den)) if den else 0.0
    if large == sweep:
        coef = -coef
    cxp = coef * rx * y1p / ry
    cyp = -coef * ry * x1p / rx
    cx = cos * cxp - sin * cyp + (x1 + x2) / 2
    cy = sin * cxp + cos * cyp + (y1 + y2) / 2

    def angle(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a

    t1 = angle(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dt = angle((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not sweep and dt > 0:
        dt -= 2 * math.pi
    elif sweep and dt < 0:
        dt += 2 * math.pi

    segments = max(1, math.ceil(abs(dt) / (math.pi / 2) - 1e-9))
    delta = dt / segments
    k = 4 / 3 * math.tan(delta / 4)
    result = []

    def point(t):
        x = rx * math.cos(t)
        y = ry * math.sin(t)
        return cos * x - sin * y + cx, sin * x + cos * y + cy

    def deriv(t):
        x = -rx * math.sin(t)
        y = ry * math.cos(t)
        return cos * x - sin * y, sin * x + cos * y

    t = t1
    for _ in range(segments):
        p0 = point(t)
        p3 = point(t + delta)
        d0 = deriv(t)
        d3 = deriv(t + delta)
        result.append((p0[0] + k * d0[0], p0[1] + k * d0[1],
                       p3[0] - k * d3[0], p3[1] - k * d3[1],
                       p3[0], p3[1]))
        t += delta
    result[-1] = result[-1][:4] + (x2, y2)
    return result


def normalize_path(d):
    """Pfaddaten absolut und nur mit M, L, C, Q, Z.

    Minimierte SVGs schreiben "1.025-.512" ohne Trenner, Bogenschalter
    zusammen ("0 01.5.5") und relative Befehle direkt nach einem Schluss
    ("zm10 ..."). Der Leser von Scidc versteht das Erste nicht und rechnet
    das Letzte falsch um (agg::path_storage::rel_to_abs nach einem Schluss).
    Kurzformen (H, V, S, T) und Boegen werden deshalb hier aufgeloest.
    """
    out = []
    x = y = 0.0
    sx = sy = 0.0
    last_c = last_q = None

    def fmt(*values):
        return " ".join(number(v) for v in values)

    for cmd, a in tokenize_path(d):
        rel = cmd.islower()
        c = cmd.upper()
        ox, oy = (x, y) if rel else (0.0, 0.0)
        ctrl_c = ctrl_q = None

        if c == "Z":
            out.append("Z")
            x, y = sx, sy
        elif c == "M":
            x, y = a[0] + ox, a[1] + oy
            sx, sy = x, y
            out.append("M " + fmt(x, y))
        elif c == "L":
            x, y = a[0] + ox, a[1] + oy
            out.append("L " + fmt(x, y))
        elif c == "H":
            x = a[0] + (x if rel else 0.0)
            out.append("L " + fmt(x, y))
        elif c == "V":
            y = a[0] + (y if rel else 0.0)
            out.append("L " + fmt(x, y))
        elif c in "CS":
            if c == "C":
                x1, y1 = a[0] + ox, a[1] + oy
                rest = a[2:]
            else:
                x1, y1 = (2 * x - last_c[0], 2 * y - last_c[1]) if last_c else (x, y)
                rest = a
            x2, y2 = rest[0] + ox, rest[1] + oy
            x, y = rest[2] + ox, rest[3] + oy
            out.append("C " + fmt(x1, y1, x2, y2, x, y))
            ctrl_c = (x2, y2)
        elif c in "QT":
            if c == "Q":
                x1, y1 = a[0] + ox, a[1] + oy
                rest = a[2:]
            else:
                x1, y1 = (2 * x - last_q[0], 2 * y - last_q[1]) if last_q else (x, y)
                rest = a
            x, y = rest[0] + ox, rest[1] + oy
            out.append("Q " + fmt(x1, y1, x, y))
            ctrl_q = (x1, y1)
        elif c == "A":
            ex, ey = a[5] + ox, a[6] + oy
            for seg in arc_to_cubics(x, y, a[0], a[1], a[2], a[3], a[4], ex, ey):
                out.append("C " + fmt(*seg))
            x, y = ex, ey

        last_c, last_q = ctrl_c, ctrl_q

    return " ".join(out)


def normalize_color(value):
    """#rgb und #rrggbbaa kennt der Leser nicht sicher; #rrggbb immer."""
    v = value.strip()
    if re.fullmatch(r"#[0-9a-fA-F]{3}", v):
        return "#" + "".join(ch * 2 for ch in v[1:]).lower()
    if re.fullmatch(r"#[0-9a-fA-F]{8}", v):
        return v[:7].lower()
    return v


def normalize_transform(value):
    parts = re.findall(r"([a-zA-Z]+)\s*\(([^)]*)\)", value)
    return " ".join(f"{name}({','.join(number(float(n)) for n in NUMBER.findall(args))})"
                    for name, args in parts)


def pixel_runs(d):
    """Waagrechte 1-Einheiten-Striche (Pixelgrafik) als gefuellte Rechtecke.

    Gibt None zurueck, wenn der Pfad nicht nur aus solchen Strichen besteht.
    Kantengeglaettet gezeichnete Striche hinterlassen an jedem Ende einen
    halbdurchsichtigen Saum; eine einzige Flaeche je Farbe hat keine Naehte.
    """
    parts = re.findall(r"M (\S+) (\S+) L (\S+) (\S+)", d)
    if not parts or len(" ".join("M %s %s L %s %s" % q for q in parts)) != len(d):
        return None
    # Stossen zwei Rechtecke nur aneinander, zeigt Scidcs Rasterung dazwischen
    # eine helle Naht; eine kleine Ueberlappung (mit "nonzero") vermeidet sie.
    e = 0.04
    out = []
    for x1, y1, x2, y2 in parts:
        if y1 != y2:
            return None
        y = float(y1)
        a, b = sorted((float(x1), float(x2)))
        out.append(f"M {number(a - e)} {number(y - 0.5 - e)} L {number(b + e)} {number(y - 0.5 - e)} "
                   f"L {number(b + e)} {number(y + 0.5 + e)} L {number(a - e)} {number(y + 0.5 + e)} Z")
    return " ".join(out)


def parse_style(text):
    result = {}
    for item in text.split(";"):
        if ":" in item:
            key, value = item.split(":", 1)
            result[key.strip()] = value.strip()
    return result


def clean(elem, mask, unknown, pixel=False):
    """Liefert (tag, attribute, kinder) oder None, wenn das Element entfaellt."""
    tag = local(elem.tag)

    if tag not in GEOMETRY:
        unknown.add("Element " + tag)
        return None
    if mask and tag in ("defs", "linearGradient", "stop"):
        return None

    attrs = {}
    style = {}

    for key, value in elem.attrib.items():
        if key.startswith(XLINK):
            name = "xlink:" + local(key)
        else:
            name = local(key)

        if name == "style":
            for k, v in parse_style(value).items():
                if k in PRESENTATION:
                    style[k] = v
                elif k not in ("color-scheme", "font-variation-settings") and not (
                        k == "stroke-dasharray" and v == "none"):
                    unknown.add("style " + k)
        elif name in PRESENTATION:
            style[name] = value
        elif name == "d":
            attrs[name] = normalize_path(value)
        elif name in ("transform", "gradientTransform"):
            attrs[name] = normalize_transform(value)
        elif name in GEOMETRY[tag]:
            attrs[name] = value
        elif name in IGNORED or name.startswith("xmlns"):
            pass
        else:
            unknown.add(f"Attribut {name} an {tag}")

    if mask:
        for key in ("fill", "stroke"):
            if key in style and style[key] != "none":
                style[key] = "black"
        for key in ("fill-opacity", "stroke-opacity"):
            style.pop(key, None)

    for key in ("fill", "stroke", "stop-color"):
        if key in style:
            style[key] = normalize_color(style[key])

    if (pixel and tag == "path" and "stroke" in style and "fill" not in style
            and style.get("stroke-width", "1") == "1"):
        runs = pixel_runs(attrs.get("d", ""))
        if runs is not None:
            attrs["d"] = runs
            style = {"fill": style["stroke"], "fill-rule": "nonzero"}

    if style:
        attrs["style"] = ";".join(f"{k}:{v}" for k, v in style.items())

    children = []
    for child in elem:
        item = clean(child, mask, unknown, pixel)
        if item is not None:
            children.append(item)

    if tag in ("g", "defs") and not children:
        return None

    return tag, attrs, children


def write(item, indent, out):
    tag, attrs, children = item
    head = " ".join([tag] + [f'{k}="{v}"' for k, v in attrs.items()])
    if children:
        out.append(f"{indent}<{head}>")
        for child in children:
            write(child, indent + "  ", out)
        out.append(f"{indent}</{tag}>")
    else:
        out.append(f"{indent}<{head}/>")


def parse_matrix(text):
    """Transformationsliste als Matrix (a, b, c, d, e, f)."""
    m = (1.0, 0.0, 0.0, 1.0, 0.0, 0.0)
    for name, args in re.findall(r"([a-zA-Z]+)\s*\(([^)]*)\)", text or ""):
        v = [float(x) for x in NUMBER.findall(args)]
        if name == "matrix":
            t = tuple(v)
        elif name == "translate":
            t = (1, 0, 0, 1, v[0], v[1] if len(v) > 1 else 0)
        elif name == "scale":
            t = (v[0], 0, 0, v[1] if len(v) > 1 else v[0], 0, 0)
        elif name == "rotate":
            a = math.radians(v[0])
            r = (math.cos(a), math.sin(a), -math.sin(a), math.cos(a), 0, 0)
            if len(v) == 3:
                r = multiply(multiply((1, 0, 0, 1, v[1], v[2]), r), (1, 0, 0, 1, -v[1], -v[2]))
            t = r
        elif name == "skewX":
            t = (1, 0, math.tan(math.radians(v[0])), 1, 0, 0)
        elif name == "skewY":
            t = (1, math.tan(math.radians(v[0])), 0, 1, 0, 0)
        else:
            raise ValueError("Transformation " + name)
        m = multiply(m, t)
    return m


def multiply(m, n):
    """m nach n: erst n, dann m anwenden (wie die SVG-Liste "m n")."""
    a, b, c, d, e, f = m
    A, B, C, D, E, F = n
    return (a * A + c * B, b * A + d * B,
            a * C + c * D, b * C + d * D,
            a * E + c * F + e, b * E + d * F + f)


def shape_path(tag, attrs):
    """Grundform als Pfad (absolut, nur M L C Z)."""
    g = lambda k: float(attrs.get(k, 0) or 0)
    if tag == "path":
        return attrs.get("d", "")
    if tag == "rect":
        x, y, w, h = g("x"), g("y"), g("width"), g("height")
        return f"M {x} {y} L {x + w} {y} L {x + w} {y + h} L {x} {y + h} Z"
    if tag in ("circle", "ellipse"):
        cx, cy = g("cx"), g("cy")
        rx = ry = g("r")
        if tag == "ellipse":
            rx, ry = g("rx"), g("ry")
        if rx <= 0 or ry <= 0:
            return ""
        kx, ky = 0.5522847498307936 * rx, 0.5522847498307936 * ry
        return (f"M {cx + rx} {cy} C {cx + rx} {cy + ky} {cx + kx} {cy + ry} {cx} {cy + ry} "
                f"C {cx - kx} {cy + ry} {cx - rx} {cy + ky} {cx - rx} {cy} "
                f"C {cx - rx} {cy - ky} {cx - kx} {cy - ry} {cx} {cy - ry} "
                f"C {cx + kx} {cy - ry} {cx + rx} {cy - ky} {cx + rx} {cy} Z")
    if tag == "line":
        return f"M {g('x1')} {g('y1')} L {g('x2')} {g('y2')}"
    if tag in ("polyline", "polygon"):
        v = [float(x) for x in NUMBER.findall(attrs.get("points", ""))]
        pts = list(zip(v[0::2], v[1::2]))
        if not pts:
            return ""
        d = "M %s %s " % pts[0] + " ".join("L %s %s" % q for q in pts[1:])
        return d + (" Z" if tag == "polygon" else "")
    return ""


def transform_path(d, m):
    a, b, c, dd, e, f = m
    out = []
    for cmd, args in tokenize_path(d):
        pts = []
        for x, y in zip(args[0::2], args[1::2]):
            pts += [a * x + c * y + e, b * x + dd * y + f]
        out.append(cmd + (" " + " ".join(number(v) for v in pts) if pts else ""))
    return " ".join(out)


def flatten(item, matrix, inherited, out):
    """Silhouette ohne Gruppen und Transformationen.

    Scidc zeichnet die Silhouette im Umriss-Modus: jeder Pfad wird mit der
    Konturbreite des Sets nachgezogen (renderer::get_stroke_width), und das
    vor der Transformation. Ein scale(3.4) am Pfad machte die Kontur also
    dreieinhalbmal so breit - bei Firi wurde daraus ein schwarzes Feld.
    """
    tag, attrs, children = item
    style = dict(inherited)
    style.update(parse_style(attrs.get("style", "")))
    m = multiply(matrix, parse_matrix(attrs.get("transform")))

    if tag in ("g", "svg"):
        for child in children:
            flatten(child, m, style, out)
        return

    d = shape_path(tag, attrs)
    if not d:
        return
    d = transform_path(normalize_path(d), m)
    if style.get("fill") == "none" and style.get("stroke", "none") == "none":
        return
    keep = {k: v for k, v in style.items()
            if k in ("fill", "fill-rule", "stroke", "stroke-linecap", "stroke-linejoin")}
    if "stroke-width" in style:
        scale = math.sqrt(abs(m[0] * m[3] - m[1] * m[2]))
        keep["stroke-width"] = number(float(style["stroke-width"]) * scale)
    out.append(("path", {"d": d, "style": ";".join(f"{k}:{v}" for k, v in keep.items())}, []))


def convert(path, mask, unknown, size=None):
    root = ET.parse(path).getroot()

    if "viewBox" in root.attrib:
        vx, vy, vw, vh = (float(v) for v in re.split(r"[\s,]+", root.attrib["viewBox"].strip()))
    else:
        vx = vy = 0.0
        vw = float(re.match(r"[0-9.]+", root.attrib["width"]).group())
        vh = float(re.match(r"[0-9.]+", root.attrib["height"]).group())

    # Fuellung erbt im SVG vom Wurzelelement; der Leser kennt dort nichts.
    rootstyle = {}
    for key, value in root.attrib.items():
        name = local(key)
        if name in PRESENTATION:
            rootstyle[name] = value
        elif name == "style":
            rootstyle.update({k: v for k, v in parse_style(value).items() if k in PRESENTATION})
    if mask:
        rootstyle = {k: ("black" if k in ("fill", "stroke") and v != "none" else v)
                     for k, v in rootstyle.items()
                     if k not in ("fill-opacity", "stroke-opacity")}

    pixel = root.attrib.get("shape-rendering") == "crispEdges"
    children = []
    for child in root:
        item = clean(child, mask, unknown, pixel)
        if item is not None:
            children.append(item)

    # Alle Figuren eines Sets auf dieselbe Flaeche (die der ersten): die
    # Konturbreite gilt je Set, und Firi etwa zeichnet die Figuren auf
    # Flaechen zwischen 100 und 378 Einheiten.
    if size is None:
        size = vw
    k = size / vw
    out = [f'<svg width="{number(size)}" height="{number(vh * k)}">']
    out.append(f'  <path d="M 0,0 M {number(size)},{number(vh * k)}" style="fill:none;stroke:none"/>')
    # Der Leser richtet alle Teilpfade gleich aus (svg_parser.cpp:
    # arrange_orientations), damit verschwinden Aussparungen, die bei der
    # Vorgabe "nonzero" ueber die Laufrichtung entstehen. "evenodd" haelt sie.
    rootstyle.setdefault("fill-rule", "evenodd")
    attrs = {}
    if k != 1:
        attrs["transform"] = f"matrix({number(k)},0,0,{number(k)},{number(-k * vx)},{number(-k * vy)})"
    elif vx or vy:
        attrs["transform"] = f"translate({number(-vx)},{number(-vy)})"
    if rootstyle:
        attrs["style"] = ";".join(f"{k}:{v}" for k, v in rootstyle.items())
    if mask:
        flat = []
        flatten(("g", attrs, children), (1.0, 0.0, 0.0, 1.0, 0.0, 0.0), {}, flat)
        for item in flat:
            write(item, "  ", out)
    else:
        write(("g", attrs, children), "  ", out)
    out.append("</svg>")
    text = "\n".join(out)

    if re.search(r"[{}\\\[\]$]", text):
        sys.exit(f"{path}: Zeichen, die in Tcl-Klammern stoeren")

    return text, size


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)

    directory, key, output = sys.argv[1:]
    name, author, licence, licence_url = SETS[key]
    var = "svg_" + name.replace("-", "_").replace(" ", "")
    unknown = set()

    pieces = {}
    masks = {}
    width = None
    for scidc, lichess in PIECES:
        path = os.path.join(directory, lichess + ".svg")
        pieces[scidc], width = convert(path, False, unknown, width)
        masks[scidc], _ = convert(path, True, unknown, width)

    if unknown:
        print(f"{key}: nicht uebernommen: " + ", ".join(sorted(unknown)), file=sys.stderr)

    # Kontur und Abtastung wie bei den vorhandenen SVG-Sets: die Kontur in
    # Einheiten der Zeichnung (Burnett: 3.5 bei 45).
    contour = number(round(width * 0.075, 3))

    out = []
    out.append("# " + "=" * 70)
    out.append(f'# Figurenset "{name}" aus lichess (lichess-org/lila, public/piece/{key})')
    out.append(f"# Urheber: {author}")
    out.append(f"# Lizenz:  {licence} <{licence_url}>")
    out.append("#")
    out.append("# Umgewandelt mit tools/lichess-figuren.py; die Zeichnungen sind")
    out.append("# inhaltlich unveraendert, nur in die Form gebracht, die Scidcs")
    out.append("# SVG-Leser versteht.")
    out.append("# " + "=" * 70)
    out.append("")
    out.append(f"lappend board_PieceSet {{ {name} svg {{contour {contour}}} {{sampling 150}} }}")
    for p, _ in PIECES:
        out.append("")
        out.append(f"set {var}({p}) {{\n{pieces[p]}}}")
    for p, _ in PIECES:
        out.append("")
        out.append(f"set {var}({p},mask) {{\n{masks[p]}}}")
    out.append("")
    out.append(f"set {var}(sample,24pt,200x34) {{\n%SAMPLE%\n}}")
    out.append("")
    out.append("# vi:set ts=3 sw=3:")

    with open(output, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
