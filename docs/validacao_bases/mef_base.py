#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Fase 10 - modelo MEF de base de pilar (CalculiX 2.21), usado como referencia independente da rigidez inicial Sj,ini.
So biblioteca padrao. Nao usa nenhum resultado do Structura como referencia.

Uso: python mef_base.py <pasta de trabalho> [caso ...]      (sem caso: todos)

Modelo (unidades N, mm, MPa):
  - meio modelo (simetria no plano y = 0; N/2 e M/2);
  - pilar I, placa de base e bloco de concreto em solidos C3D8I elasticos lineares (aco E = 210000, nu = 0,3; concreto Ec, nu = 0,2);
  - base do bloco engastada; graute considerado parte da fundacao (mesmo Ec);
  - contato unilateral sem atrito entre a face inferior da placa e o topo do bloco;
  - chumbadores: mola nao linear SO DE TRACAO, k = E As / Lb, entre a area da arruela no topo da placa e um ponto fixo; sem protensao;
  - furos da placa nao modelados; solda de filete entre pilar e placa como degrau retangular perna x perna (limite superior da rigidez do cordao); arruela imposta como media dos deslocamentos verticais dos nos sob ela;
  - momento e forca normal PROPORCIONAIS no topo de um trecho de pilar (corpo rigido na secao extrema);
  - rotacao da base = inclinacao (minimos quadrados) dos nos da secao do pilar a uma altura h acima da placa, menos a rotacao elastica do trecho M h / (E I).
Com elasticidade linear, contato sem atrito e carga proporcional, a resposta e proporcional a carga: Sj = M / theta independe do nivel aplicado.
"""

import json
import math
import os
import subprocess
import sys

CCX_EXE = r"C:\Program Files\Mecway\ccx\ccx.exe"
ES = 210000.0


def short_path(path):
    import ctypes
    path = os.path.abspath(path)
    buf = ctypes.create_unicode_buffer(1024)
    n = ctypes.windll.kernel32.GetShortPathNameW(path, buf, 1024)
    return buf.value if n else path


def grid(breaks, size):
    """Linhas de malha que passam por todos os pontos de `breaks`, com celulas de no maximo `size`."""
    pts = sorted(set(round(b, 6) for b in breaks))
    out = [pts[0]]
    for a, b in zip(pts, pts[1:]):
        n = max(1, int(math.ceil((b - a) / size - 1e-9)))
        out += [a + (b - a) * i / n for i in range(1, n + 1)]
    return out


def build(case, fine=1.0):
    d, bf, tw, tf = case["d"], case["bf"], case["tw"], case["tf"]
    lx, ly, tp = case["lx"], case["ly"], case["tp"]
    bn, bb, bh = case["blockN"], case["blockB"], case["blockH"]
    xa, ya = case["xa"], case["ya"]
    asb, lb, ec = case["As"], case["Lb"], case["Ec"]
    washer = case["washer"]
    size = case.get("mesh", 12.0) * fine
    zm = d                      # secao de medida da rotacao
    hc = 2.0 * d                # trecho de pilar

    xin = [-lx / 2, lx / 2, -d / 2, d / 2, -d / 2 + tf, d / 2 - tf, 0.0, -xa, xa, -xa - washer / 2, -xa + washer / 2, xa - washer / 2, xa + washer / 2]
    xin = [x for x in xin if -lx / 2 - 1e-9 <= x <= lx / 2 + 1e-9]
    yin = [0.0, ly / 2, bf / 2, tw / 2, ya, ya - washer / 2, ya + washer / 2]
    w = case.get("weld", 0.0)
    if w:
        xin += [-d / 2 - w, d / 2 + w, -d / 2 + tf + w, d / 2 - tf - w, -d / 2 + tf - w, d / 2 - tf + w]
        xin = [x for x in xin if -lx / 2 - 1e-9 <= x <= lx / 2 + 1e-9]
        yin += [bf / 2 + w, tw / 2 + w]
    yin = [y for y in yin if -1e-9 <= y <= ly / 2 + 1e-9]
    xp = grid(xin, size)
    yp = grid(yin, size)

    def outer(inner, lo, hi):
        pts = list(inner)
        for end, sign in ((lo, -1), (hi, 1)):
            if end is None:
                continue
            x = inner[0] if sign < 0 else inner[-1]
            step = size
            while sign * (end - x) > 1e-6:
                step *= 1.5
                x = x + sign * step
                if sign * (end - x) < 0.5 * step:
                    x = end
                pts.append(x)
        return sorted(pts)

    xc = outer(xp, -bn / 2, bn / 2)
    yc = outer(yp, None, bb / 2)

    zc = [-bh]
    z = 0.0
    step = size
    low = []
    while z - step > -bh + 0.5 * step:
        z -= step
        low.append(z)
        step *= 1.45
    zc = sorted(zc + low + [0.0])
    zp = [tp * i / 4.0 for i in range(5)]
    zcol = [tp] + [tp + v for v in grid([0.0, zm, hc] + ([w] if w else []), max(size, 20.0))[1:]]

    nodes = []
    elements = {"CONC": [], "PLATE": [], "COLUMN": []}

    def block(name, xs, ys, zs, keep, ids):
        def node(i, j, k):
            key = (round(xs[i], 6), round(ys[j], 6), round(zs[k], 6))
            if key not in ids:
                nodes.append(key)
                ids[key] = len(nodes)
            return ids[key]
        faces = {}
        for k in range(len(zs) - 1):
            for j in range(len(ys) - 1):
                for i in range(len(xs) - 1):
                    xm, ym = (xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2
                    if not keep(xm, ym):
                        continue
                    conn = [node(i, j, k), node(i + 1, j, k), node(i + 1, j + 1, k), node(i, j + 1, k),
                            node(i, j, k + 1), node(i + 1, j, k + 1), node(i + 1, j + 1, k + 1), node(i, j + 1, k + 1)]
                    elements[name].append(conn)
                    faces[(i, j, k)] = len(elements[name]) - 1
        return faces

    conc_ids, steel_ids = {}, {}
    conc_faces = block("CONC", xc, yc, zc, lambda x, y: True, conc_ids)
    plate_faces = block("PLATE", xp, yp, zp, lambda x, y: True, steel_ids)

    flange_only = case.get("section") == "flange"      # so a mesa do lado x > 0 (T-stub comprimido ou tracionado isolado)
    weld = case.get("weld", 0.0)                       # perna da solda (a mesma que o programa usa em m = a1 - 0,8 perna)

    def in_section(x, y, extra=0.0):
        flange = d / 2 - tf - extra <= (x if flange_only else abs(x)) <= d / 2 + extra and y <= bf / 2 + extra
        web = not flange_only and abs(x) <= d / 2 - tf and y <= tw / 2 + extra
        return flange or web

    block("COLUMN", xp, yp, zcol, in_section, steel_ids)
    if weld:
        zw = [tp, zcol[1]]
        have = set()
        for j in range(len(yp) - 1):
            for i in range(len(xp) - 1):
                xm, ym = (xp[i] + xp[i + 1]) / 2, (yp[j] + yp[j + 1]) / 2
                if in_section(xm, ym):
                    have.add((i, j))
        block("COLUMN", xp, yp, zw, lambda x, y: in_section(x, y, weld) and not in_section(x, y), steel_ids)

    return {"nodes": nodes, "elements": elements, "conc_ids": conc_ids, "steel_ids": steel_ids,
            "conc_faces": conc_faces, "plate_faces": plate_faces, "xp": xp, "yp": yp, "zc": zc,
            "zm": zm, "top": tp + hc, "washer": washer}


def write_inp(case, mesh, path):
    d, tp = case["d"], case["tp"]
    xa, ya, washer = case["xa"], case["ya"], case["washer"]
    k = ES * case["As"] / case["Lb"]
    nodes = list(mesh["nodes"])
    steel, conc = mesh["steel_ids"], mesh["conc_ids"]
    out = ["*HEADING", "base de pilar - " + case["id"]]

    refs = []          # (no de referencia da arruela, no fixo, nos sob a arruela)
    for sign in (-1, 1):
        under = [n for (x, y, z), n in steel.items()
                 if abs(z - tp) < 1e-6 and abs(x - sign * xa) <= washer / 2 + 1e-6 and abs(y - ya) <= washer / 2 + 1e-6]
        nodes.append((sign * xa, ya, tp))
        ref = len(nodes)
        nodes.append((sign * xa, ya, tp - case["Lb"]))
        ground = len(nodes)
        refs.append((ref, ground, under))

    top = [n for (x, y, z), n in steel.items() if abs(z - mesh["top"]) < 1e-6]
    xref = case["d"] / 2 - case["tf"] / 2 if case.get("section") == "flange" else 0.0
    nodes.append((xref, 0.0, mesh["top"]))
    refn = len(nodes)
    nodes.append((xref, 0.0, mesh["top"] + 1.0))
    rotn = len(nodes)

    out.append("*NODE, NSET=NALL")
    out += ["%d, %.6f, %.6f, %.6f" % (i + 1, *p) for i, p in enumerate(nodes)]
    eid = 0
    first = {}
    for name, conns in mesh["elements"].items():
        out.append("*ELEMENT, TYPE=C3D8I, ELSET=E" + name)
        first[name] = eid + 1
        for conn in conns:
            eid += 1
            out.append("%d, %s" % (eid, ", ".join(map(str, conn))))
    for i, (ref, ground, _) in enumerate(refs):
        out.append("*ELEMENT, TYPE=SPRINGA, ELSET=EANCH%d" % (i + 1))
        eid += 1
        out.append("%d, %d, %d" % (eid, ref, ground))

    def nset(name, ids):
        out.append("*NSET, NSET=" + name)
        ids = sorted(ids)
        for i in range(0, len(ids), 8):
            out.append(", ".join(map(str, ids[i:i + 8])))

    bottom = mesh["zc"][0]
    nset("NFIX", [n for (x, y, z), n in conc.items() if abs(z - bottom) < 1e-6])
    rigid = set(top)    # os nos do corpo rigido nao podem receber apoio direto (a referencia ja esta em y = 0)
    nset("NSYM", [n for (x, y, z), n in list(conc.items()) + list(steel.items()) if abs(y) < 1e-6 and not (n in rigid and abs(z - mesh["top"]) < 1e-6)])
    nset("NTOP", top)
    zsec = tp + mesh["zm"]
    section = [n for (x, y, z), n in steel.items() if abs(z - zsec) < 1e-6]
    nset("NSEC", section)
    center = [n for (x, y, z), n in steel.items() if abs(x) < 1e-6 and abs(y) < 1e-6 and abs(z) < 1e-6]
    nset("NCENTER", center)
    nset("NREF", [r[0] for r in refs])
    nset("NGROUND", [r[1] for r in refs])

    # superficies de contato: topo do bloco (face S2 dos elementos da camada superior) e fundo da placa (face S1)
    last_k = len(mesh["zc"]) - 2
    out.append("*SURFACE, NAME=SCONC, TYPE=ELEMENT")
    out += ["%d, S2" % (first["CONC"] + e) for (i, j, k_), e in mesh["conc_faces"].items() if k_ == last_k]
    out.append("*SURFACE, NAME=SPLATE, TYPE=ELEMENT")
    out += ["%d, S1" % (first["PLATE"] + e) for (i, j, k_), e in mesh["plate_faces"].items() if k_ == 0]

    out += ["*MATERIAL, NAME=ACO", "*ELASTIC", "%.1f, 0.3" % ES,
            "*MATERIAL, NAME=CONCRETO", "*ELASTIC", "%.1f, 0.2" % case["Ec"],
            "*SOLID SECTION, ELSET=EPLATE, MATERIAL=ACO",
            "*SOLID SECTION, ELSET=ECOLUMN, MATERIAL=ACO",
            "*SOLID SECTION, ELSET=ECONC, MATERIAL=CONCRETO"]
    for i in range(len(refs)):
        # mola so de tracao: forca nula no encurtamento, k na tracao (meio modelo: um chumbador por lado)
        out += ["*SPRING, ELSET=EANCH%d, NONLINEAR" % (i + 1), ""]
        f0 = case.get("preload", 0.0)                  # protensao por chumbador (N); 0 = sem protensao
        if f0:
            out += ["0.0, %.9f" % (-f0 / k - 10.0), "0.0, %.9f" % (-f0 / k), "%.3f, 0.0" % f0, "%.3f, 10.0" % (f0 + 10.0 * k)]
        else:
            out += ["0.0, -10.0", "0.0, 0.0", "%.3f, 10.0" % (10.0 * k)]
    out += ["*SURFACE INTERACTION, NAME=INT", "*SURFACE BEHAVIOR, PRESSURE-OVERCLOSURE=LINEAR", "%.1f" % case.get("penalty", 30000.0),
            "*CONTACT PAIR, INTERACTION=INT, TYPE=SURFACE TO SURFACE", "SPLATE, SCONC"]

    for ref, ground, under in refs:
        out.append("*EQUATION")
        terms = [(ref, -1.0)] + [(n, 1.0 / len(under)) for n in under]
        out.append(str(len(terms)))
        for i in range(0, len(terms), 4):
            out.append(", ".join("%d, 3, %.10f" % t for t in terms[i:i + 4]))

    out += ["*RIGID BODY, NSET=NTOP, REF NODE=%d, ROT NODE=%d" % (refn, rotn)]
    out += ["*BOUNDARY", "NFIX, 1, 3", "NSYM, 2, 2", "NGROUND, 1, 3", "NREF, 1, 2", "NCENTER, 1, 1",
            "%d, 2, 2" % refn, "%d, 1, 1" % rotn, "%d, 3, 3" % rotn]
    if case.get("fixrot"):
        out.append("%d, 2, 2" % rotn)                  # sem rotacao no topo (so deslocamento vertical)
    n_half, m_half = case["N"] / 2.0, case["M"] / 2.0
    base_nodes = [n for (x, y, z), n in steel.items() if abs(z - tp) < 1e-6 and y <= case["bf"] / 2 + 1e-6
                  and case["d"] / 2 - case["tf"] - 1e-6 <= abs(x) <= case["d"] / 2 + 1e-6]
    if case.get("detail"):
        nset("NFLG", base_nodes)
        top_layer = [first["CONC"] + e for (i, j, k_), e in mesh["conc_faces"].items() if k_ == last_k]
        out.append("*ELSET, ELSET=ETOP")
        for i in range(0, len(top_layer), 8):
            out.append(", ".join(map(str, top_layer[i:i + 8])))
    out += ["*STEP, NLGEOM, INC=200", "*STATIC", "0.5, 1.0, 1e-6, 1.0", "*CLOAD", "%d, 3, %.3f" % (refn, n_half)]
    if not case.get("fixrot"):
        out.append("%d, 2, %.3f" % (rotn, m_half))
    if case.get("detail"):
        out += ["*NODE PRINT, NSET=NFLG, FREQUENCY=1000", "U", "*EL PRINT, ELSET=ETOP, FREQUENCY=1000", "S"]
    out += [
            "*NODE PRINT, NSET=NSEC, FREQUENCY=1000", "U",
            "*NODE PRINT, NSET=NREF, FREQUENCY=1000", "U",
            "*NODE PRINT, NSET=NFIX, TOTALS=ONLY, FREQUENCY=1000", "RF",
            "*END STEP"]
    with open(path, "w", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    return {"nodes": len(nodes), "elements": eid, "section": section, "refs": [r[0] for r in refs], "flange": base_nodes}


def read_dat(path):
    """Ultimo bloco de cada saida: deslocamentos por no e reacao total."""
    blocks = {}
    current = None
    total_rf = None
    with open(path) as f:
        lines = f.readlines()
    for i, line in enumerate(lines):
        low = line.strip().lower()
        if low.startswith("displacements"):
            current = low.split("set")[1].split("and")[0].strip()
            blocks[current] = {}
            continue
        if low.startswith("total force"):
            for follow in lines[i + 1:i + 4]:
                parts = follow.split()
                if len(parts) == 3:
                    total_rf = [float(v) for v in parts]
                    break
            current = None
            continue
        parts = line.split()
        if current and len(parts) == 4:
            try:
                blocks[current][int(parts[0])] = [float(v) for v in parts[1:]]
            except ValueError:
                current = None
    return blocks, total_rf


def run(case, root, fine=1.0, tag=""):
    mesh = build(case, fine)
    name = case["id"] + tag
    folder = os.path.join(root, name)
    os.makedirs(folder, exist_ok=True)
    info = write_inp(case, mesh, os.path.join(folder, name + ".inp"))
    env = dict(os.environ, OMP_NUM_THREADS="8")
    proc = subprocess.run([CCX_EXE, "-i", name], cwd=short_path(folder), env=env, capture_output=True, text=True,
                          timeout=1800, creationflags=0x08000000)
    with open(os.path.join(folder, name + "_ccx.log"), "w", encoding="utf-8") as f:
        f.write(proc.stdout + "\n" + proc.stderr)
    if proc.returncode != 0 or "Job finished" not in proc.stdout:
        return {"id": name, "ok": False, "log": proc.stdout[-1500:]}
    blocks, rf = read_dat(os.path.join(folder, name + ".dat"))
    section = blocks["nsec"]
    coords = {i + 1: p for i, p in enumerate(mesh["nodes"])}
    xs = [coords[n][0] for n in section]
    ws = [section[n][2] for n in section]
    mx, mw = sum(xs) / len(xs), sum(ws) / len(ws)
    slope = sum((x - mx) * (w - mw) for x, w in zip(xs, ws)) / sum((x - mx) ** 2 for x in xs)
    d, bf, tw, tf = case["d"], case["bf"], case["tw"], case["tf"]
    inertia = (bf * d ** 3 - (bf - tw) * (d - 2 * tf) ** 3) / 12.0
    # M positivo em torno de +y: w = -theta x
    theta_total = -slope
    theta_column = case["M"] * mesh["zm"] / (ES * inertia)
    theta = theta_total - theta_column
    anchors = [blocks["nref"][n][2] for n in info["refs"]]
    k = ES * case["As"] / case["Lb"]
    return {"id": name, "ok": True, "nodes": info["nodes"], "elements": info["elements"],
            "theta_total": theta_total, "theta_column": theta_column, "theta": theta,
            "Sj_kNm_rad": case["M"] / theta / 1e6,
            "anchor_force_kN": [2 * k * max(0.0, u) / 1000.0 for u in anchors],
            "axial_check_kN": None if rf is None else (2 * rf[2] / 1000.0)}


def lb_en(db, grout, tp, washer, nut):
    """EN 1993-1-8, Tabela 6.11: comprimento de alongamento do chumbador."""
    return 8.0 * db + grout + tp + washer + 0.5 * nut


def program_geometry(cid, d, bf, tw, tf, db, a1, a2, en, a3, block_min, tp, grout, washer_t, nut, ec, n_kn, m_knm, mesh=15.0):
    """Geometria de base que o programa monta (Tabela 18 da NBR 8800): 4 chumbadores a a1 das bordas e a a1 da face das mesas."""
    lx = d + 4 * a1
    ly = a2 + 2 * a1
    bn = max(block_min, lx + 2 * en, lx + 2 * (a3 - a1))
    bb = max(ly + 2 * en, ly + 2 * (a3 - a1))
    return {"id": cid, "d": d, "bf": bf, "tw": tw, "tf": tf, "lx": lx, "ly": ly, "tp": tp,
            "blockN": bn, "blockB": bb, "blockH": 800.0, "xa": lx / 2 - a1, "ya": a2 / 2,
            "db": db, "As": 0.75 * math.pi * db * db / 4.0, "Lb": lb_en(db, grout, tp, washer_t, nut),
            "Ec": ec, "washer": 2.0 * db, "N": n_kn * 1e3, "M": m_knm * 1e6, "mesh": mesh,
            "grout": grout, "washerT": washer_t, "nutH": nut}


# JRC 2015, exemplo 2.3.7 (F. Wald): HE 200 B, placa 420 x 420 x 30, bloco 1600 x 1600 x 1000, 4 M22, N = 500 kN, e = 220,4 mm
JRC = {"id": "JRC237", "d": 200.0, "bf": 200.0, "tw": 9.0, "tf": 15.0, "lx": 420.0, "ly": 420.0, "tp": 30.0,
       "blockN": 1600.0, "blockB": 1600.0, "blockH": 1000.0, "xa": 160.0, "ya": 120.0, "db": 22.0, "As": 303.0, "Lb": 219.5,
       "Ec": 31000.0, "washer": 44.0, "N": -500e3, "M": 110.2e6, "mesh": 12.0,
       "weld": 8.5}                       # garganta 6 mm do exemplo (m = 53,2 mm)
JRC_SJ_PUBLISHED = 37902.0

# casos do portao, na geometria que o programa monta; solda de 6 mm de perna, como na conta do programa
CASES = {
    "JRC237": dict(JRC, mesh=15.0),
    # (a) compressao com momento, sem tracao nos chumbadores
    "A_COMP": program_geometry("A_COMP", 310, 165, 5.8, 9.7, 25, 50, 100, 50, 160, 465, 25.0, 50, 8.0, 25, 30000, -500, 30),
    # (b) tracao nos chumbadores com alavanca (placa fina)
    "B_PRY": program_geometry("B_PRY", 258, 146, 6.1, 9.1, 32, 65, 130, 60, 190, 525, 12.5, 50, 9.5, 32, 30000, -50, 40),
    # (c) outra geometria: placa espessa, sem alavanca
    "C_THICK": program_geometry("C_THICK", 200, 200, 9.0, 15.0, 32, 65, 130, 60, 190, 525, 37.5, 30, 9.5, 32, 27000, -300, 80),
    # (d) definido antes de qualquer conta, para o dominio sem tracao (e = M/N = 67 mm < braco comprimido de 118 mm)
    "D_COMP": program_geometry("D_COMP", 250, 170, 7.0, 12.0, 25, 50, 100, 50, 160, 600, 31.5, 30, 8.0, 25, 26000, -900, 60),
}
for _name in ("A_COMP", "B_PRY", "C_THICK", "D_COMP"):
    CASES[_name]["weld"] = 6.0


def main():
    root = sys.argv[1]
    wanted = sys.argv[2:] or list(CASES)
    results = []
    for name in wanted:
        fine = 1.0
        tag = ""
        if name.endswith("@fina"):
            name, fine, tag = name[:-5], 0.7, "_fina"
        result = run(CASES[name], root, fine, tag)
        with open(os.path.join(root, "resultado_%s.json" % result["id"]), "w", encoding="utf-8") as f:
            json.dump(dict(result, case=CASES[name]), f, indent=1, ensure_ascii=False)
        result["case"] = CASES[name]
        results.append(result)
        if result["ok"]:
            print("%-14s nos=%6d Sj=%9.0f kNm/rad  theta=%.4e  chumbadores=%s kN  N(reacao)=%s" % (
                result["id"], result["nodes"], result["Sj_kNm_rad"], result["theta"],
                ["%.1f" % v for v in result["anchor_force_kN"]], result["axial_check_kN"]))
        else:
            print(result["id"], "FALHOU", result["log"])
        sys.stdout.flush()


if __name__ == "__main__":
    main()
