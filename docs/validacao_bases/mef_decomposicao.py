#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Compara, componente a componente, os resultados de mef_componentes.py com os coeficientes da EN 1993-1-8 que o programa usa.

Uso: python mef_decomposicao.py <pasta de trabalho>     (a mesma pasta usada em mef_componentes.py, com os casos B_* e C_*)
"""

import json
import os
import sys

sys.dont_write_bytecode = True
import mef_base as m
import mef_componentes as mc

# coeficientes do programa (mm) para as geometrias (b) e (c): k13, k15, k16
EN = {"B": (9.47, 0.989, 2.805), "C": (16.96, 13.36, 3.456)}


def main():
    root = sys.argv[1]
    variants = mc.variants()

    def load(name):
        with open(os.path.join(root, "comp_%s.json" % name), encoding="utf-8") as f:
            return json.load(f)

    for tag in "BC":
        case = variants[tag + "_T3"]
        k = m.ES * case["As"] / case["Lb"]
        k13, k15, k16 = EN[tag]
        for name in ("T2", "T3"):
            r = load(tag + "_" + name)
            force = 100e3                                    # N por mesa
            anchor = r["anchor_force_kN"][0] * 1e3
            washer = anchor / (2 * k)
            plate = r["uz_flange"] - washer
            print("%s_%s  k15 MEF %.3f x EN %.3f   k16 MEF %.3f x EN %.3f   chumbadores/forca na mesa %.2f"
                  % (tag, name, force / (m.ES * plate), k15, force / (m.ES * washer), k16, anchor / force))
        r = load(tag + "_C1")
        print("%s_C1  k13 MEF %.2f x EN %.2f" % (tag, 100e3 / (m.ES * -r["uz_flange"]), k13))

        full = variants[tag + "_F"]
        mesh = m.build(full)
        scratch = os.path.join(root, "decomposicao.inp")
        info = m.write_inp(full, mesh, scratch)
        os.remove(scratch)
        blocks, _ = m.read_dat(os.path.join(root, tag + "_F", tag + "_F.dat"))
        r = load(tag + "_F")
        coords = {i + 1: p for i, p in enumerate(mesh["nodes"])}
        side = {}
        for key, test in (("T", lambda x: x < 0), ("C", lambda x: x > 0)):
            nodes = [n for n in info["flange"] if test(coords[n][0])]
            side[key] = sum(blocks["nflg"][n][2] for n in nodes) / len(nodes)
        zt, zc = full["xa"], full["d"] / 2 - full["tf"] / 2
        normal, moment = -full["N"], full["M"]
        ft = (moment - normal * zc) / (zt + zc)
        fc = ft + normal
        anchor = r["anchor_force_kN"][0] * 1e3
        washer = anchor / (2 * m.ES * full["As"] / full["Lb"])
        mef = (washer, side["T"] - washer, -side["C"])       # chumbador, placa, compressao (mm)
        en = (ft / (m.ES * k16), ft / (m.ES * k15), fc / (m.ES * k13))
        z_en, z_mef = zt + zc, 2 * zc
        print("%s_F  deslocamentos (chumbador, placa, compressao) MEF %.3f %.3f %.3f   EN %.3f %.3f %.3f" % ((tag,) + mef + en))
        print("      forca nos chumbadores MEF %.1f kN x EN %.1f kN; contato fora da mesa tracionada %.1f kN"
              % (anchor / 1e3, ft / 1e3, r["contato_kN"]["fora_da_mesa_tracionada"]))
        steps = [sum(en) / z_en]
        mixed = list(en)
        for i in range(3):
            mixed[i] = mef[i]
            steps.append(sum(mixed) / z_en)
        steps.append(sum(mef) / z_mef)
        total = steps[-1] - steps[0]
        print("      rotacao EN %.3e -> MEF (mesas) %.3e; parcelas: chumbador %+.2e, placa %+.2e, compressao %+.2e, braco %.0f->%.0f mm %+.2e"
              % ((steps[0], steps[-1]) + tuple(steps[i + 1] - steps[i] for i in range(3)) + (z_en, z_mef, steps[4] - steps[3])))
        if abs(total) > 0.1 * steps[0]:
            print("      em %% da diferenca: " + ", ".join("%.0f" % (100 * (steps[i + 1] - steps[i]) / total) for i in range(4)))
        print("      Sj com os deslocamentos da EN no braco entre mesas: %.0f kN.m/rad (MEF %.0f)"
              % (moment / (sum(en) / z_mef) / 1e6, r["Sj_kNm_rad"]))

    base = load("B_F")["Sj_kNm_rad"]
    for name in ("B_SW", "B_P", "B_L", "B_E"):
        value = load(name)["Sj_kNm_rad"]
        print("%-5s Sj %.0f (%+.1f %% sobre B_F)" % (name, value, 100 * (value / base - 1)))


if __name__ == "__main__":
    main()
