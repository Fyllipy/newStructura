#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Decomposicao por componente dos casos MEF de base (mesmo modelo de mef_base.py), para achar de onde vem o erro.

Uso: python mef_componentes.py <pasta de trabalho> [variante ...]      (sem variante: todas)

Variantes (X = B ou C):
  X_T1   tracao pura, fundacao rigida e chumbadores rigidos -> so a placa (compara com k15)
  X_T2   tracao pura, fundacao rigida e chumbadores reais   -> placa + chumbador (compara com k15 e k16 em serie)
  X_T3   tracao pura, concreto real e chumbadores reais     -> idem, com o apoio deformavel das pontas
  X_C1   so uma mesa, comprimida sobre o concreto real      -> compara com k13
  X_F    caso completo, com tensoes no topo do concreto (resultante e centro de compressao)
  B_SW   caso completo sem solda                 B_P  com protensao de 50 kN por chumbador
  B_L    com Lb pela metade                     B_E  com Ec dobrado
"""

import json
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

sys.dont_write_bytecode = True
import mef_base as m

TENSION = 200e3      # N, no caso inteiro
COMPRESSION = -200e3


def variants():
    out = {}
    for tag, key in (("B", "B_PRY"), ("C", "C_THICK")):
        base = dict(m.CASES[key], detail=True)
        pull = dict(base, N=TENSION, M=0.0, fixrot=True)
        out[tag + "_T1"] = dict(pull, Ec=1.0e7, As=base["As"] * 1000.0)
        out[tag + "_T2"] = dict(pull, Ec=1.0e7)
        out[tag + "_T3"] = dict(pull)
        out[tag + "_C1"] = dict(base, N=COMPRESSION / 2.0, M=0.0, fixrot=True, section="flange")
        out[tag + "_F"] = dict(base)
    b = dict(m.CASES["B_PRY"], detail=True)
    out["B_SW"] = dict(b, weld=0.0)
    out["B_P"] = dict(b, preload=50.0e3)
    out["B_L"] = dict(b, Lb=b["Lb"] / 2.0)
    out["B_E"] = dict(b, Ec=b["Ec"] * 2.0)
    for name, case in out.items():
        case["id"] = name
    return out


def concrete_top(path, mesh):
    """Resultante de compressao no topo do bloco a partir de szz medio por elemento (kN, mm), no caso inteiro."""
    stress, reading = {}, False
    with open(path) as f:
        for line in f:
            low = line.strip().lower()
            if low.startswith("stresses"):
                reading = True
                continue
            if low.startswith(("displacements", "total force", "forces")):
                reading = False
                continue
            parts = line.split()
            if reading and len(parts) >= 8:
                stress.setdefault(int(parts[0]), []).append(float(parts[4]))
    last_k = len(mesh["zc"]) - 2
    xs, ys = sorted(set(p[0] for p in mesh["nodes"])), sorted(set(p[1] for p in mesh["nodes"]))
    columns = []
    nodes = mesh["nodes"]
    for (i, j, k), e in mesh["conc_faces"].items():
        if k != last_k:
            continue
        conn = mesh["elements"]["CONC"][e]
        px = [nodes[n - 1][0] for n in conn]
        py = [nodes[n - 1][1] for n in conn]
        eid = e + 1      # CONC e o primeiro conjunto de elementos
        if eid not in stress:
            continue
        szz = sum(stress[eid]) / len(stress[eid])
        force = -szz * (max(px) - min(px)) * (max(py) - min(py)) * 2.0 / 1000.0      # compressao positiva, 2 metades
        columns.append(((max(px) + min(px)) / 2.0, force))
    return columns


def run(case, root):
    name = case["id"]
    folder = os.path.join(root, name)
    os.makedirs(folder, exist_ok=True)
    mesh = m.build(case)
    info = m.write_inp(case, mesh, os.path.join(folder, name + ".inp"))
    proc = subprocess.run([m.CCX_EXE, "-i", name], cwd=m.short_path(folder), env=dict(os.environ, OMP_NUM_THREADS="1"),
                          capture_output=True, text=True, timeout=3600, creationflags=0x08000000)
    with open(os.path.join(folder, name + "_ccx.log"), "w", encoding="utf-8") as f:
        f.write(proc.stdout + "\n" + proc.stderr)
    if proc.returncode != 0 or "Job finished" not in proc.stdout:
        return {"id": name, "ok": False, "log": proc.stdout[-1500:]}
    blocks, _ = m.read_dat(os.path.join(folder, name + ".dat"))
    coords = {i + 1: p for i, p in enumerate(mesh["nodes"])}
    flange = [n for n in info["flange"] if case.get("section") != "flange" or coords[n][0] > 0]
    uz = sum(blocks["nflg"][n][2] for n in flange) / len(flange)
    k = m.ES * case["As"] / case["Lb"]
    anchors = [blocks["nref"][n][2] for n in info["refs"]]
    f0 = case.get("preload", 0.0)
    forces = [2.0 * max(0.0, f0 + k * u) / 1000.0 for u in anchors]
    out = {"id": name, "ok": True, "uz_flange": uz, "anchor_force_kN": forces, "N_kN": case["N"] / 1000.0, "M_kNm": case["M"] / 1e6}
    if case["M"]:
        section = blocks["nsec"]
        xs = [coords[n][0] for n in section]
        ws = [section[n][2] for n in section]
        mx, mw = sum(xs) / len(xs), sum(ws) / len(ws)
        slope = sum((x - mx) * (w - mw) for x, w in zip(xs, ws)) / sum((x - mx) ** 2 for x in xs)
        d, bf, tw, tf = case["d"], case["bf"], case["tw"], case["tf"]
        inertia = (bf * d ** 3 - (bf - tw) * (d - 2 * tf) ** 3) / 12.0
        theta = -slope - case["M"] * mesh["zm"] / (m.ES * inertia)
        out["Sj_kNm_rad"] = case["M"] / theta / 1e6
    cols = concrete_top(os.path.join(folder, name + ".dat"), mesh)
    d = case["d"]
    zones = {"fora_da_mesa_tracionada": lambda x: x < -d / 2, "entre_as_mesas": lambda x: -d / 2 <= x <= d / 2,
             "fora_da_mesa_comprimida": lambda x: x > d / 2}
    out["contato_kN"] = {z: sum(f for x, f in cols if test(x)) for z, test in zones.items()}
    total = sum(f for _, f in cols)
    out["contato_total_kN"] = total
    out["contato_centro_x_mm"] = sum(x * f for x, f in cols) / total if abs(total) > 1e-6 else 0.0
    return out


def main():
    root = sys.argv[1]
    all_variants = variants()
    wanted = sys.argv[2:] or list(all_variants)

    def one(name):
        result = run(all_variants[name], root)
        with open(os.path.join(root, "comp_%s.json" % name), "w", encoding="utf-8") as f:
            json.dump(result, f, indent=1, ensure_ascii=False)
        print(json.dumps(result, ensure_ascii=False), flush=True)

    with ThreadPoolExecutor(max_workers=10) as pool:
        list(pool.map(one, wanted))


if __name__ == "__main__":
    main()
