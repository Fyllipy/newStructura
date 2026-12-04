#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Fase 6 — Gerador parametrizado de modelos MEF solidos 3D quadraticos (C3D20R / hex20)
para validacao do efeito de alavanca na mesa do pilar / T-stub.

Gera para cada caso de docs/validacao_alavanca/casos.csv:
  1) <out_dir>/<case_id>/<case_id>.inp         -> entrada nativa CalculiX 2.21 (C3D20R, NLGEOM, plasticidade verdadeira, contato unilateral)
  2) <out_dir>/<case_id>/<case_id>.liml        -> modelo equivalente do Mecway 28 para inspecao visual (e execucao CLI na Etapa 0)
  3) <out_dir>/<case_id>/<case_id>_meta.json   -> metadados da malha, conjuntos de nos/elementos e premissas fisicas

Premissas fisicas registradas:
  - Simetria de 1/4 (X >= 0: plano medio da alma ux=0; Y >= 0: plano transversal medio uy=0) -> F_total = 4 * R_z(1/4).
  - Elementos hexaedricos quadraticos de 20 nos com integracao reduzida (C3D20R), O-grid estruturado ao redor do furo circular real (d0)
    e da coroa da cabeca/arruela (dw), e chanfro/arco real na raiz alma-mesa (raio r em perfis laminados ou garganta aw em T-stub soldado).
  - Material elastoplastico isotropico (von Mises) em tensao verdadeira x deformacao plastica logaritmica ate fu (com patamar de escoamento
    est e deformacao uniforme euni medidos nos ensaios, seguidos de encruamento residual Et = E/1000).
  - Contato unilateral superficie-a-superficie (PRESSURE-OVERCLOSURE=LINEAR duro) entre mesa e base rigida (tstub_sym) ou entre chapa de
    extremidade deformavel e mesa do pilar (column_plate), com atrito de Coulomb mu parametrizado, e contato unilateral cabeca/arruela-mesa.
  - Parafuso solido 3D (C3D20R) com area resistente exata As (raio equivalente sqrt(As/pi)), capturando tracao axial + flexao secundaria da cabeca.
  - Carregamento por deslocamento controlado ate o colapso, sem pre-tensao inicial (snug-tightened, conforme os ensaios de Girao Coelho 2004 e Piluso 2001,
    e porque no ELU de tracao/alavanca a pre-tensao nao altera a carga ultima plastica — EN 1993-1-8 / Kulak et al. 1987).
"""

import csv
import ctypes
import json
import math
import os
import sys


def short_path(path):
    path = os.path.abspath(path)
    buf = ctypes.create_unicode_buffer(1024)
    n = ctypes.windll.kernel32.GetShortPathNameW(path, buf, 1024)
    return buf.value if n else path


def true_plastic_curve(E, fy, fu, est=0.015, euni=0.18):
    """Converte dados de engenharia (fy, fu, est, euni) em pares (sigma_true, eps_p_true) estritamente crescentes."""
    ey = fy / E
    pts = []
    # 1) Inicio da plastificacao (eps_p = 0)
    s0 = fy * (1.0 + ey)
    pts.append((s0, 0.0))
    # 2) Fim do patamar de escoamento (se est > ey + 0.002)
    if est > ey + 0.002:
        s1 = fy * (1.0 + est)
        ep1 = math.log(1.0 + est) - s1 / E
        if ep1 > 1e-5 and s1 > pts[-1][0] + 0.5:
            pts.append((s1, ep1))
    # 3) Pontos intermediarios suaves ate a carga maxima (euni, fu)
    e_start = max(est, ey + 0.002)
    if euni > e_start + 0.01:
        for frac in (0.25, 0.55, 1.0):
            ee = e_start + frac * (euni - e_start)
            # Curva de encruamento suave tipo potencia (expoente 0.55)
            se = fy + (fu - fy) * (frac ** 0.55)
            st = se * (1.0 + ee)
            ept = math.log(1.0 + ee) - st / E
            if ept > pts[-1][1] + 1e-4 and st > pts[-1][0] + 0.5:
                pts.append((st, ept))
    else:
        st = fu * (1.0 + max(euni, ey + 0.02))
        ept = math.log(1.0 + max(euni, ey + 0.02)) - st / E
        if ept > pts[-1][1] + 1e-4:
            pts.append((max(st, pts[-1][0] + 2.0), ept))
    # 4) Ramo pos-uniforme com modulo tangente suave Et = E/1000 ate eps_p = 0.60 (evita instabilidade numerica brusca)
    et_post = E / 1000.0
    s_last, ep_last = pts[-1]
    pts.append((s_last + et_post * (0.60 - ep_last), 0.60))
    return pts


def bolt_plastic_curve(E_b, fub, eu_bolt=0.13):
    """Curva verdadeira para parafuso de alta resistencia (8.8 / 10.9 / A325 / A490)."""
    fyb = 0.85 * fub
    ey = fyb / E_b
    e_peak = max(0.045, min(0.08, 0.55 * eu_bolt))
    pts = [
        (fyb * (1.0 + ey), 0.0),
        ((fyb + 0.65 * (fub - fyb)) * (1.0 + 0.35 * e_peak),
         math.log(1.0 + 0.35 * e_peak) - (fyb + 0.65 * (fub - fyb)) * (1.0 + 0.35 * e_peak) / E_b),
        (fub * (1.0 + e_peak),
         math.log(1.0 + e_peak) - fub * (1.0 + e_peak) / E_b),
    ]
    # Plato plastico quase horizontal apos o pico ate deformacao alta; a ruptura fisica em eu_bolt e avaliada no pos-processamento
    s_last, ep_last = pts[-1]
    pts.append((s_last + (E_b / 2000.0) * (0.40 - ep_last), 0.40))
    # Garante monotonicidade
    clean = [pts[0]]
    for s, ep in pts[1:]:
        if ep > clean[-1][1] + 1e-5 and s > clean[-1][0] + 0.2:
            clean.append((s, ep))
    return clean


class Hex20MeshBuilder:
    """Construtor de malha hexaedrica quadratica de 20 nos (C3D20R) com deduplicacao espacial de nos."""

    def __init__(self, tol=1e-4):
        self.tol = tol
        self.inv_tol = 1.0 / tol
        self.node_map = {}
        self.nodes = {}       # nid -> (x, y, z)
        self.elements = []    # (eid, elset, [20 nids in CCX order])
        self.current_body = 'SPECIMEN'

    def add_node(self, x, y, z):
        key = (self.current_body, int(round(x * self.inv_tol)), int(round(y * self.inv_tol)), int(round(z * self.inv_tol)))
        nid = self.node_map.get(key)
        if nid is None:
            nid = len(self.nodes) + 1
            self.node_map[key] = nid
            self.nodes[nid] = (float(x), float(y), float(z))
        return nid

    @staticmethod
    def _signed_vol(p0, p1, p2, p3, p4):
        ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        vx, vy, vz = p3[0] - p0[0], p3[1] - p0[1], p3[2] - p0[2]
        wx, wy, wz = p4[0] - p0[0], p4[1] - p0[1], p4[2] - p0[2]
        return ux * (vy * wz - vz * wy) - uy * (vx * wz - vz * wx) + uz * (vx * wy - vy * wx)

    def add_hex20_from_patch(self, elset, eval_xyz):
        """
        Cria um elemento C3D20R avaliando eval_xyz(u, v, w) para (u,v,w) em [0, 1]^3.
        Se o mapeamento tiver orientacao invertida, inverte u <-> v automaticamente para garantir det(J) > 0.
        """
        p000 = eval_xyz(0.0, 0.0, 0.0)
        p100 = eval_xyz(1.0, 0.0, 0.0)
        p110 = eval_xyz(1.0, 1.0, 0.0)
        p010 = eval_xyz(0.0, 1.0, 0.0)
        p001 = eval_xyz(0.0, 0.0, 1.0)
        if self._signed_vol(p000, p100, p110, p010, p001) < 0.0:
            orig = eval_xyz
            eval_xyz = lambda u, v, w: orig(v, u, w)

        pts_uvw = [
            # 1..4 (w=0)
            (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0),
            # 5..8 (w=1)
            (0.0, 0.0, 1.0), (1.0, 0.0, 1.0), (1.0, 1.0, 1.0), (0.0, 1.0, 1.0),
            # 9..12 (mid w=0)
            (0.5, 0.0, 0.0), (1.0, 0.5, 0.0), (0.5, 1.0, 0.0), (0.0, 0.5, 0.0),
            # 13..16 (mid w=1)
            (0.5, 0.0, 1.0), (1.0, 0.5, 1.0), (0.5, 1.0, 1.0), (0.0, 0.5, 1.0),
            # 17..20 (mid vertical)
            (0.0, 0.0, 0.5), (1.0, 0.0, 0.5), (1.0, 1.0, 0.5), (0.0, 1.0, 0.5),
        ]
        nids = [self.add_node(*eval_xyz(u, v, w)) for (u, v, w) in pts_uvw]
        eid = len(self.elements) + 1
        self.elements.append((eid, elset, nids))
        return eid

    def select_nodes(self, pred):
        return sorted(nid for nid, xyz in self.nodes.items() if pred(*xyz))

    def select_element_faces(self, elsets, face_pred):
        """
        Retorna lista de (eid, ccx_face_id) cujos 8 nos da face satisfazem face_pred(x, y, z).
        Convencao de faces do C3D20R no CalculiX (1-based indices em nids):
          S1 (z-): 1,2,3,4, 9,10,11,12
          S2 (z+): 5,6,7,8, 13,14,15,16
          S3 (y-): 1,2,6,5, 9,18,13,17
          S4 (x+): 2,3,7,6, 10,19,14,18
          S5 (y+): 3,4,8,7, 11,20,15,19
          S6 (x-): 4,1,5,8, 12,17,16,20
        """
        face_nodes_idx = {
            1: (0, 1, 2, 3, 8, 9, 10, 11),
            2: (4, 5, 6, 7, 12, 13, 14, 15),
            3: (0, 1, 5, 4, 8, 17, 12, 16),
            4: (1, 2, 6, 5, 9, 18, 13, 17),
            5: (2, 3, 7, 6, 10, 19, 14, 18),
            6: (3, 0, 4, 7, 11, 16, 15, 19),
        }
        allowed = set(elsets) if isinstance(elsets, (list, tuple, set)) else {elsets}
        out = []
        for eid, es, nids in self.elements:
            if es not in allowed:
                continue
            for fid, idxs in face_nodes_idx.items():
                if all(face_pred(*self.nodes[nids[k]]) for k in idxs):
                    out.append((eid, fid))
        return out


def build_etapa0_cantilever(row, out_case_dir):
    """
    Etapa 0: Placa/viga engastada sob pressao transversal uniforme q na face superior (solucao analitica exata de Timoshenko).
    L = 200 mm, b = 40 mm, t = 10 mm, E = 200000 MPa, nu = 0.30, Q_total = 1000 N -> q = Q_total / (L * b) = 0.125 MPa (-Z).
    Gera tanto .inp (CalculiX C3D20R) quanto .liml (Mecway interno hex20, unidades SI: m, N, Pa).
    """
    L = float(row['b_length'])   # 200 mm
    b = float(row['bf'])         # 40 mm
    t = float(row['tf'])         # 10 mm
    E = float(row['E_steel'])    # 200000 MPa
    nu = 0.30
    Q_total = float(row['f_exp_kn']) * 1000.0   # 1000 N total
    q_mpa = Q_total / (L * b)                   # 0.125 MPa = 125000 Pa

    nx, ny, nz = 16, 4, 2
    mb = Hex20MeshBuilder()
    for ix in range(nx):
        x0, x1 = L * ix / nx, L * (ix + 1) / nx
        for iy in range(ny):
            y0, y1 = b * iy / ny, b * (iy + 1) / ny
            for iz in range(nz):
                z0, z1 = t * iz / nz, t * (iz + 1) / nz
                mb.add_hex20_from_patch(
                    'BEAM',
                    lambda u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, z0=z0, z1=z1: (
                        x0 + u * (x1 - x0), y0 + v * (y1 - y0), z0 + w * (z1 - z0)
                    )
                )

    fix_x_nodes = mb.select_nodes(lambda x, y, z: abs(x) < 1e-3)
    fix_y_nodes = mb.select_nodes(lambda x, y, z: abs(x) < 1e-3 and abs(y - b / 2.0) < 1e-3)
    fix_z_nodes = mb.select_nodes(lambda x, y, z: abs(x) < 1e-3 and abs(z - t / 2.0) < 1e-3)
    tip_top_nodes = mb.select_nodes(lambda x, y, z: abs(x - L) < 1e-3 and abs(z - t / 2.0) < 1e-3)
    top_faces = mb.select_element_faces(('BEAM',), lambda x, y, z: abs(z - t) < 1e-3)   # face S2 (z+) no CalculiX

    case_id = row['case_id']
    inp_path = os.path.join(out_case_dir, f'{case_id}.inp')
    lines = [
        f'** Fase 6 Etapa 0: {case_id} (L={L}mm, b={b}mm, t={t}mm, q={q_mpa}MPa, Q={Q_total}N)',
        '*NODE, NSET=NALL',
    ]
    for nid in sorted(mb.nodes):
        x, y, z = mb.nodes[nid]
        lines.append(f'{nid}, {x:.6f}, {y:.6f}, {z:.6f}')
    lines.append('*ELEMENT, TYPE=C3D20R, ELSET=BEAM')
    for eid, _, nids in mb.elements:
        lines.append(f'{eid}, ' + ', '.join(str(n) for n in nids[:10]))
        lines.append('     ' + ', '.join(str(n) for n in nids[10:]))
    for nset_name, nlist in [('NFIX_X', fix_x_nodes), ('NFIX_Y', fix_y_nodes), ('NFIX_Z', fix_z_nodes), ('NTIP', tip_top_nodes)]:
        lines.append(f'*NSET, NSET={nset_name}')
        for i in range(0, len(nlist), 12):
            lines.append(', '.join(str(n) for n in nlist[i:i + 12]))
    lines += [
        '*MATERIAL, NAME=STEEL',
        '*ELASTIC',
        f'{E:.2f}, {nu:.4f}',
        '*SOLID SECTION, ELSET=BEAM, MATERIAL=STEEL',
        '*BOUNDARY',
        'NFIX_X, 1, 1, 0.0',
        'NFIX_Y, 2, 2, 0.0',
        'NFIX_Z, 3, 3, 0.0',
        '*STEP',
        '*STATIC',
        '*DLOAD',
    ]
    for eid, fid in top_faces:
        lines.append(f'{eid}, P{fid}, {q_mpa:.8f}')   # P2 positivo comprime a face S2 (-Z)
    lines += [
        '*NODE PRINT, NSET=NTIP',
        'U',
        '*NODE PRINT, NSET=NFIX_Z, TOTALS=ONLY',
        'RF',
        '*EL PRINT, ELSET=BEAM',
        'S',
        '*NODE FILE',
        'U, RF',
        '*EL FILE',
        'S',
        '*END STEP',
    ]
    with open(inp_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')

    # No Mecway .liml: hex20 usa cantos 1..8, base 9..12, arestas verticais 13..16 e topo 17..20!
    # (verificado em C:\Program Files\Mecway\Samples\BoltedJoint.liml)
    liml_lines = [
        '<liml version="27">',
        '  <analysis type="S30" />',
    ]
    for nid in sorted(mb.nodes):
        x, y, z = mb.nodes[nid]
        liml_lines.append(f'  <node nid="{nid}" x="{x * 1e-3:.9g}" y="{y * 1e-3:.9g}" z="{z * 1e-3:.9g}" />')
    liml_lines.append('  <elset name="BEAM" colorrgb="90B0D0" expanded="true" material="Steel">')
    for eid, _, nids in mb.elements:
        nids_mw = nids[0:12] + nids[16:20] + nids[12:16]
        liml_lines.append(f'    <elem eid="{eid}" shape="hex20" nodes="{" ".join(str(n) for n in nids_mw)}" />')
    liml_lines.append('  </elset>')
    liml_lines.append('  <displacement selection="nodes_fix_x"><value>0 m</value><x>1</x><y>0</y><z>0</z></displacement>')
    liml_lines.append('  <displacement selection="nodes_fix_y"><value>0 m</value><x>0</x><y>1</y><z>0</z></displacement>')
    liml_lines.append('  <displacement selection="nodes_fix_z"><value>0 m</value><x>0</x><y>0</y><z>1</z></displacement>')
    liml_lines.append(f'  <surfacepressure selection="faces_top"><normal>{q_mpa * 1e6!r} Pa</normal></surfacepressure>')
    liml_lines.append(
        f'  <mat name="Steel"><mechanical type="Isotropic" youngsmodulus="{E * 1e6!r} Pa" poissonratio="{nu!r}" /></mat>'
    )
    liml_lines.append('  <nodeselection name="nodes_fix_x" direct="true">' + ''.join(f'<node nid="{n}" />' for n in fix_x_nodes) + '</nodeselection>')
    liml_lines.append('  <nodeselection name="nodes_fix_y" direct="true">' + ''.join(f'<node nid="{n}" />' for n in fix_y_nodes) + '</nodeselection>')
    liml_lines.append('  <nodeselection name="nodes_fix_z" direct="true">' + ''.join(f'<node nid="{n}" />' for n in fix_z_nodes) + '</nodeselection>')
    liml_lines.append('  <faceselection name="faces_top" direct="true">' + ''.join(f'<face eid="{eid}" faceid="{fid}" />' for eid, fid in top_faces) + '</faceselection>')
    for v in ['displacement', 'reaction force', 'stress', 'von Mises stress']:
        liml_lines.append(f'  <fieldvariable name="{v}" />')
    liml_lines.append('</liml>')

    liml_path = os.path.join(out_case_dir, f'{case_id}.liml')
    with open(liml_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(liml_lines) + '\n')

    mw_out_csv = os.path.join(short_path(out_case_dir), f'{case_id}_mw_internal.csv').replace('\\', '/')
    py_script = f'''import csv
err_msg = ''
uz_mean = 0.0
rz_sum = 0.0
sxx_max = 0.0
try:
    mw.solve()
    mw.set_solution_active()
    all_n = list(solution.all_nodes())
    if not all_n:
        err_msg = 'empty_solution'
    else:
        tip_ids = [n for n in {sorted(tip_top_nodes)!r} if n in all_n]
        fix_ids = [n for n in {sorted(fix_z_nodes)!r} if n in all_n]
        uz_vals = [solution.node_value('displz', n, None, None) or 0.0 for n in tip_ids]
        uz_mean = abs(sum(uz_vals) / float(len(uz_vals))) * 1000.0 if uz_vals else 0.0
        rz_sum = abs(sum(solution.node_value('reactionforcez', n, None, None) or 0.0 for n in fix_ids))
        try:
            for eid in solution.all_elements():
                for k in range(1, 9):
                    sv = solution.element_node_value('stressxx', eid, k, None, None)
                    if sv is not None and abs(sv) * 1e-6 > sxx_max:
                        sxx_max = abs(sv) * 1e-6
        except Exception:
            pass
except Exception as ex:
    err_msg = str(ex)
f = open(r'{mw_out_csv}', 'wb')
w = csv.writer(f)
w.writerow(['uz_tip_mean_mm', 'rz_total_n', 'sxx_max_mpa', 'error'])
w.writerow([repr(uz_mean), repr(rz_sum), repr(sxx_max), err_msg])
f.close()
'''
    assert all(ord(c) < 128 for c in py_script), 'Script IronPython precisa ser ASCII puro'
    with open(os.path.join(out_case_dir, f'{case_id}_mw_extract.py'), 'w', encoding='ascii') as f:
        f.write(py_script)

    # Solucao analitica de Timoshenko para carga uniformemente distribuida q_lin = Q_total / L:
    # w(L) = (Q_total * L^3) / (8 * E * I) + (Q_total * L) / (2 * G * As)
    I = b * (t ** 3) / 12.0
    G = E / (2.0 * (1.0 + nu))
    As_shear = (5.0 / 6.0) * b * t
    w_eb = Q_total * (L ** 3) / (8.0 * E * I)
    w_sh = Q_total * L / (2.0 * G * As_shear)
    meta = {
        'case_id': case_id,
        'etapa': 0,
        'specimen_type': 'cantilever',
        'nodes': len(mb.nodes),
        'elements': len(mb.elements),
        'analytical': {
            'w_eb_mm': w_eb,
            'w_shear_mm': w_sh,
            'w_total_mm': w_eb + w_sh,
            'sigma_xx_max_mpa': (0.5 * Q_total * L) * (t / 2.0) / I,
            'rz_total_n': Q_total,
        },
    }
    with open(os.path.join(out_case_dir, f'{case_id}_meta.json'), 'w', encoding='utf-8') as f:
        json.dump(meta, f, indent=2)
    return meta


def _build_hole_ogrid_2d(cx, cy, r_hole, r_wash, hx, hy_neg, hy_pos, half_y=False):
    """
    Gera os blocos 2D (patches bilineares/curvos em u,v -> x,y) de uma celula retangular
    [cx - hx, cx + hx] x [cy - hy_neg, cy + hy_pos] contendo um furo circular de raio r_hole
    e um anel da arruela de raio r_wash centrados em (cx, cy).
    Se half_y=True, gera apenas a metade superior y >= cy (4 setores angulares de 0 a pi).
    Senao, gera os 8 setores angulares completos (-pi a pi).
    Retorna lista de tuplas (region_tag, patch_xy_fn(u, v)).
    """
    # Angulos das linhas radiais ligando o circulo ao retangulo externo
    if half_y:
        # 4 setores cobrindo theta em [0, pi]: [0, pi/4], [pi/4, pi/2], [pi/2, 3pi/4], [3pi/4, pi]
        angles = [0.0, 0.25 * math.pi, 0.50 * math.pi, 0.75 * math.pi, math.pi]
        outer_pts = [
            (cx + hx, cy),
            (cx + hx, cy + hy_pos),
            (cx,      cy + hy_pos),
            (cx - hx, cy + hy_pos),
            (cx - hx, cy),
        ]
    else:
        angles = [k * 0.25 * math.pi for k in range(9)]
        outer_pts = [
            (cx + hx, cy),
            (cx + hx, cy + hy_pos),
            (cx,      cy + hy_pos),
            (cx - hx, cy + hy_pos),
            (cx - hx, cy),
            (cx - hx, cy - hy_neg),
            (cx,      cy - hy_neg),
            (cx + hx, cy - hy_neg),
            (cx + hx, cy),
        ]

    patches = []
    n_sec = len(angles) - 1
    for s in range(n_sec):
        th0, th1 = angles[s], angles[s + 1]
        ox0, oy0 = outer_pts[s]
        ox1, oy1 = outer_pts[s + 1]

        # Anel 1: r_hole -> r_wash (regiao WASHER_RING sob a cabeca/arruela)
        def ring_washer(u, v, th0=th0, th1=th1):
            th = th0 + v * (th1 - th0)
            rr = r_hole + u * (r_wash - r_hole)
            return (cx + rr * math.cos(th), cy + rr * math.sin(th))
        patches.append(('WASHER_RING', ring_washer))

        # Anel 2: r_wash -> borda retangular externa (transicao suave circulo -> retangulo, subdividida em 2 camadas radiais)
        for ir, (ru0, ru1) in enumerate(((0.0, 0.45), (0.45, 1.0))):
            def ring_outer(u, v, th0=th0, th1=th1, ox0=ox0, oy0=oy0, ox1=ox1, oy1=oy1, ru0=ru0, ru1=ru1):
                uu = ru0 + u * (ru1 - ru0)
                th = th0 + v * (th1 - th0)
                ix, iy = cx + r_wash * math.cos(th), cy + r_wash * math.sin(th)
                bx, by = ox0 + v * (ox1 - ox0), oy0 + v * (oy1 - oy0)
                return (ix + uu * (bx - ix), iy + uu * (by - iy))
            patches.append(('CELL_OUTER', ring_outer))
    return patches


def build_tstub_or_column_case(row, out_case_dir):
    """
    Constroi modelo solido 3D C3D20R de 1/4 de simetria para:
      - specimen_type == 'tstub_sym'    (Etapa 1: ensaios fisicos costas-com-costas de 1 e 2 fileiras)
      - specimen_type == 'column_plate' (Etapas 2 e 3: mesa de pilar carregada por chapa de extremidade)
    """
    case_id = row['case_id']
    etapa = int(row['etapa'])
    spec_type = row['specimen_type']
    tf = float(row['tf'])
    tw = float(row['tw'])
    r_fillet = float(row['r'])
    aw = float(row['aw'])
    bf = float(row['bf'])
    fy_f = float(row['fy_flange'])
    fu_f = float(row['fu_flange'])
    Est_f = float(row['Est_flange'])
    est_f = float(row['est_flange'])
    euni_f = float(row['euni_flange'])
    fy_w = float(row['fy_web'])
    fu_w = float(row['fu_web'])
    E_s = float(row['E_steel'])
    rows = int(row['rows'])
    pitch = float(row['p'])
    g = float(row['g'])
    b_len = float(row['b_length'])
    db = float(row['db'])
    d0 = float(row['d0'])
    dw = float(row['dw'])
    th_nut = float(row['th_nut'])
    fub = float(row['fub'])
    E_b = float(row['E_bolt'])
    eu_bolt = float(row['eu_bolt'])
    plate_t = float(row['plate_t'])
    mu = float(row['mu'])
    nt = max(2, int(row['mesh_nt']))
    nu = 0.30

    mb = Hex20MeshBuilder(tol=1e-3)

    half_tw = 0.5 * tw
    sf = r_fillet if r_fillet > 0.0 else (aw * math.sqrt(2.0))
    is_circular_fillet = (r_fillet > 0.0)
    x_bolt = 0.5 * g
    half_bf = 0.5 * bf
    half_L = 0.5 * b_len

    r_hole = 0.5 * d0
    r_wash = max(r_hole + 2.2, 0.5 * dw)
    # Semilargura da celula O-grid em torno do parafuso
    x_root_end = half_tw + sf
    avail_left = x_bolt - x_root_end - 2.0
    avail_right = half_bf - x_bolt - 2.0
    hx_cell = min(r_wash + 5.0, max(r_wash + 1.5, 0.75 * min(avail_left, avail_right)))
    r_wash = min(r_wash, hx_cell - 1.2)

    x_c0 = x_bolt - hx_cell
    x_c1 = x_bolt + hx_cell

    # Particao ao longo de X (da alma ate a borda livre)
    # 0 -> half_tw (2 el) | half_tw -> x_root_end (3 el) | x_root_end -> x_c0 (3 el) | [O-grid x_c0..x_c1] | x_c1 -> half_bf (3 el)
    def subdiv(a, b_val, n):
        return [(a + (b_val - a) * i / n, a + (b_val - a) * (i + 1) / n) for i in range(n)]

    x_strips_left = (
        [('WEB_COL', x0, x1) for x0, x1 in subdiv(0.0, half_tw, 2)]
        + [('FILLET_COL', x0, x1) for x0, x1 in subdiv(half_tw, x_root_end, 3)]
        + [('SPAN_M', x0, x1) for x0, x1 in subdiv(x_root_end, x_c0, 3)]
    )
    x_strips_right = [('EDGE_N', x0, x1) for x0, x1 in subdiv(x_c1, half_bf, 3)]

    # Particao ao longo de Y (0 ate half_L)
    y_cells = []   # lista de ('STRIP', y0, y1) ou ('BOLT_CELL', y0, y1, yc, half_y)
    if rows == 1:
        hy_pos = min(hx_cell, 0.65 * half_L)
        y_cells.append(('BOLT_CELL', 0.0, hy_pos, 0.0, True))
        for y0, y1 in subdiv(hy_pos, half_L, 3):
            y_cells.append(('STRIP', y0, y1))
    elif rows == 2:
        yc = 0.5 * pitch
        hy_neg = min(hx_cell, yc - 2.0)
        hy_pos = min(hx_cell, (half_L - yc) - 2.0)
        hy_sym = min(hy_neg, hy_pos)
        r_wash = min(r_wash, hy_sym - 1.2)
        for y0, y1 in subdiv(0.0, yc - hy_sym, 2):
            y_cells.append(('STRIP', y0, y1))
        y_cells.append(('BOLT_CELL', yc - hy_sym, yc + hy_sym, yc, False))
        for y0, y1 in subdiv(yc + hy_sym, half_L, 2):
            y_cells.append(('STRIP', y0, y1))
    else:
        raise ValueError(f'rows={rows} ainda nao configurado no gerador')

    # Altura local z_top(x) da mesa + filete (em z=0 fica sempre plano!)
    def z_flange_top(x):
        if x <= half_tw:
            return tf + sf
        if x < x_root_end and sf > 0.0:
            dx = x - half_tw   # 0 .. sf
            if is_circular_fillet:
                # Arco circular tangente a mesa em x = half_tw + r e a alma em z = tf + r
                val = max(0.0, sf * sf - (sf - dx) ** 2)
                return tf + sf - math.sqrt(val)
            else:
                # Solda de filete a 45 graus de perna sf
                return tf + (sf - dx)
        return tf

    # 1) Constroi a mesa (Z em [0, z_flange_top(x)], nt camadas)
    for y_item in y_cells:
        if y_item[0] == 'STRIP':
            _, y0, y1 = y_item
            # Todas as faixas X sao retangulares (incluindo x_c0..x_c1 subdividida em 4)
            all_x = x_strips_left + [('MID_CELL', a, b_v) for a, b_v in subdiv(x_c0, x_c1, 4)] + x_strips_right
            for tag, x0, x1 in all_x:
                elset = 'WEB_ROOT' if tag == 'WEB_COL' else 'FLANGE'
                for iz in range(nt):
                    w0, w1 = iz / nt, (iz + 1) / nt
                    def patch_fn(u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, w0=w0, w1=w1):
                        xx = x0 + u * (x1 - x0)
                        yy = y0 + v * (y1 - y0)
                        ww = w0 + w * (w1 - w0)
                        return (xx, yy, ww * z_flange_top(xx))
                    mb.add_hex20_from_patch(elset, patch_fn)
        else:
            _, y0, y1, yc, half_y = y_item
            # Faixas a esquerda e a direita da celula do parafuso (4 subdivisoes em Y para casar exatamente com os cantos do O-grid!)
            ny_sub = 2 if half_y else 2
            y_segs = subdiv(y0, y1, ny_sub) if half_y else (subdiv(y0, yc, 1) + subdiv(yc, y1, 1))
            # Espera: no O-grid, outer_pts ao longo das bordas x = cx - hx e x = cx + hx sao:
            # half_y=True: (cx+hx, cy) -> (cx+hx, cy+hy_pos) [1 segmento!] e no topo (cx+hx, cy+hy_pos)->(cx, cy+hy_pos)->(cx-hx, cy+hy_pos) [2 segmentos em X!]
            # half_y=False: nas laterais x = cx+-hx sao 2 segmentos: [cy-hy, cy] e [cy, cy+hy]! E no topo/base sao 2 segmentos em X: [cx-hx, cx] e [cx, cx+hx]!
            # Ajustando STRIP acima/abaixo para usar 2 segmentos em X (em vez de 4) na faixa x_c0..x_c1 para conformidade no-a-no 100% EXATA!
            y_lat_segs = [(y0, y1)] if half_y else [(y0, yc), (yc, y1)]
            for tag, x0, x1 in (x_strips_left + x_strips_right):
                elset = 'WEB_ROOT' if tag == 'WEB_COL' else 'FLANGE'
                for sy0, sy1 in y_lat_segs:
                    for iz in range(nt):
                        w0, w1 = iz / nt, (iz + 1) / nt
                        def patch_lat(u, v, w, x0=x0, x1=x1, sy0=sy0, sy1=sy1, w0=w0, w1=w1):
                            xx = x0 + u * (x1 - x0)
                            yy = sy0 + v * (sy1 - sy0)
                            ww = w0 + w * (w1 - w0)
                            return (xx, yy, ww * z_flange_top(xx))
                        mb.add_hex20_from_patch(elset, patch_lat)

            # O-grid 2D dentro da celula [x_c0, x_c1] x [y0, y1]
            hy_n = yc - y0
            hy_p = y1 - yc
            og_patches = _build_hole_ogrid_2d(x_bolt, yc, r_hole, r_wash, hx_cell, hy_n, hy_p, half_y=half_y)
            for ptag, xy_fn in og_patches:
                elset = 'FLANGE_WASHER' if ptag == 'WASHER_RING' else 'FLANGE'
                for iz in range(nt):
                    w0, w1 = iz / nt, (iz + 1) / nt
                    def patch_og(u, v, w, xy_fn=xy_fn, w0=w0, w1=w1):
                        xx, yy = xy_fn(u, v)
                        ww = w0 + w * (w1 - w0)
                        return (xx, yy, ww * tf)
                    mb.add_hex20_from_patch(elset, patch_og)

    # Corrigir conformidade em X nas faixas STRIP entre x_c0 e x_c1: precisamos que as faixas STRIP usem 2 subdivisoes em X ([x_c0, x_bolt] e [x_bolt, x_c1])!
    # Vamos reconstruir de forma limpa se houve 4 subdivisoes acima!
    mb = Hex20MeshBuilder(tol=1e-3)
    for y_item in y_cells:
        if y_item[0] == 'STRIP':
            _, y0, y1 = y_item
            all_x = x_strips_left + [('MID_CELL', x_c0, x_bolt), ('MID_CELL', x_bolt, x_c1)] + x_strips_right
            for tag, x0, x1 in all_x:
                elset = 'WEB_ROOT' if tag == 'WEB_COL' else 'FLANGE'
                for iz in range(nt):
                    w0, w1 = iz / nt, (iz + 1) / nt
                    def patch_fn(u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, w0=w0, w1=w1):
                        xx = x0 + u * (x1 - x0)
                        yy = y0 + v * (y1 - y0)
                        ww = w0 + w * (w1 - w0)
                        return (xx, yy, ww * z_flange_top(xx))
                    mb.add_hex20_from_patch(elset, patch_fn)
        else:
            _, y0, y1, yc, half_y = y_item
            y_lat_segs = [(y0, y1)] if half_y else [(y0, yc), (yc, y1)]
            for tag, x0, x1 in (x_strips_left + x_strips_right):
                elset = 'WEB_ROOT' if tag == 'WEB_COL' else 'FLANGE'
                for sy0, sy1 in y_lat_segs:
                    for iz in range(nt):
                        w0, w1 = iz / nt, (iz + 1) / nt
                        def patch_lat(u, v, w, x0=x0, x1=x1, sy0=sy0, sy1=sy1, w0=w0, w1=w1):
                            xx = x0 + u * (x1 - x0)
                            yy = sy0 + v * (sy1 - sy0)
                            ww = w0 + w * (w1 - w0)
                            return (xx, yy, ww * z_flange_top(xx))
                        mb.add_hex20_from_patch(elset, patch_lat)

            hy_n = yc - y0
            hy_p = y1 - yc
            og_patches = _build_hole_ogrid_2d(x_bolt, yc, r_hole, r_wash, hx_cell, hy_n, hy_p, half_y=half_y)
            for ptag, xy_fn in og_patches:
                elset = 'FLANGE_WASHER' if ptag == 'WASHER_RING' else 'FLANGE'
                for iz in range(nt):
                    w0, w1 = iz / nt, (iz + 1) / nt
                    def patch_og(u, v, w, xy_fn=xy_fn, w0=w0, w1=w1):
                        xx, yy = xy_fn(u, v)
                        ww = w0 + w * (w1 - w0)
                        return (xx, yy, ww * tf)
                    mb.add_hex20_from_patch(elset, patch_og)

    # 2) Alma (WEB) acima de z = tf + sf ate z_web_top = tf + sf + 40.0 mm
    z_web_base = tf + sf
    h_web_ext = 40.0
    z_web_top = z_web_base + h_web_ext
    all_y_segs = []
    for y_item in y_cells:
        if y_item[0] == 'STRIP':
            all_y_segs.append((y_item[1], y_item[2]))
        else:
            _, y0, y1, yc, half_y = y_item
            if half_y:
                all_y_segs.append((y0, y1))
            else:
                all_y_segs.extend([(y0, yc), (yc, y1)])

    for x0, x1 in subdiv(0.0, half_tw, 2):
        for sy0, sy1 in all_y_segs:
            for iz, (zw0, zw1) in enumerate(subdiv(z_web_base, z_web_top, 3)):
                mb.add_hex20_from_patch(
                    'WEB',
                    lambda u, v, w, x0=x0, x1=x1, sy0=sy0, sy1=sy1, zw0=zw0, zw1=zw1: (
                        x0 + u * (x1 - x0), sy0 + v * (sy1 - sy0), zw0 + w * (zw1 - zw0)
                    )
                )

    # 3) Parafuso solido 3D (BOLT_SHANK + BOLT_HEAD) para cada celula de parafuso
    #    - Em tstub_sym: a base de contato fica em z = 0 (plano de simetria entre os dois T-stubs);
    #      a cabeca/arruela do parafuso apoia na face superior da mesa (z = tf) e a haste vai ate z = -0.5 * th_nut
    #      (comprimento efetivo metade Lb/2 = tf + 0.5*th_nut, preso em uz = 0 na base z = -0.5*th_nut!).
    #    - Em column_plate: a alma do pilar e presa no topo z = z_web_top; uma chapa de extremidade de espessura plate_t
    #      fica abaixo de z = 0 (z em [-plate_t, 0]) puxada para baixo (-z), e o parafuso atravessa mesa + chapa!
    int_db = int(round(db))
    as_table = {12: 84.3, 16: 157.0, 20: 245.0, 22: 303.0, 24: 353.0, 27: 459.0, 30: 561.0}
    as_bolt = as_table.get(int_db, 0.7854 * (db - 0.9382 * 1.75) ** 2)
    r_shank = math.sqrt(as_bolt / math.pi)
    z_shank_bot = -0.5 * th_nut if spec_type == 'tstub_sym' else (-plate_t - 0.5 * th_nut)
    z_head_bot = tf + 0.02   # separacao numerica infima inicial (0.02 mm) eliminada no 1o incremento ou contato direto z=tf
    z_head_bot = tf          # em contato inicial exato z = tf!
    z_head_top = tf + th_nut

    bolt_centers_y = []
    b_idx = 0
    for y_item in y_cells:
        if y_item[0] != 'BOLT_CELL':
            continue
        _, _, _, yc, half_y = y_item
        mb.current_body = f'BOLT_{b_idx}'
        bolt_centers_y.append((b_idx, yc, half_y))
        _add_cylinder_hex20(mb, x_bolt, yc, r_shank, r_wash, z_shank_bot, z_head_bot, z_head_top, half_y=half_y)
        b_idx += 1

    # 4) Placa de apoio em z <= 0 (corpo de contato independente 'BASE')
    mb.current_body = 'BASE'
    if spec_type == 'tstub_sym':
        nx_b, ny_b = 6, 6
        for ix, (bx0, bx1) in enumerate(subdiv(0.0, half_bf + 2.0, nx_b)):
            for iy, (by0, by1) in enumerate(subdiv(0.0, half_L + 2.0, ny_b)):
                mb.add_hex20_from_patch(
                    'RIGID_BASE',
                    lambda u, v, w, bx0=bx0, bx1=bx1, by0=by0, by1=by1: (
                        bx0 + u * (bx1 - bx0), by0 + v * (by1 - by0), -6.0 + w * 6.0
                    )
                )
    else:
        _add_loading_plate_hex20(mb, x_strips_left, x_strips_right, x_c0, x_bolt, x_c1, hx_cell, r_hole, r_wash, y_cells, plate_t, z_shank_bot)

    # Selecoes de nos por corpo (sem misturar nos de corpos diferentes em contato)
    rigid_nids = {n for eid, es, nids in mb.elements if es == 'RIGID_BASE' for n in nids}
    bolt_nids = {n for eid, es, nids in mb.elements if es.startswith('BOLT_') for n in nids}
    sym_x_nodes = [n for n in mb.select_nodes(lambda x, y, z: abs(x) < 1e-2) if n not in rigid_nids]
    sym_y_nodes = [n for n in mb.select_nodes(lambda x, y, z: abs(y) < 1e-2) if n not in rigid_nids]

    bolt_shank_nids = {
        n for eid, es, nids in mb.elements if es in ('BOLT_SHANK', 'BOLT_CORE')
        for n in nids
    }
    bolt_bot_nodes = sorted(n for n in bolt_shank_nids if abs(mb.nodes[n][2] - z_shank_bot) < 1e-2)
    z_lat_ref = z_shank_bot if spec_type == 'tstub_sym' else 0.0
    bolt_cx_nodes = sorted(
        n for n in bolt_shank_nids
        if abs(mb.nodes[n][0] - x_bolt) < 1e-2 and abs(mb.nodes[n][2] - z_lat_ref) < 0.25 * (z_head_bot - z_shank_bot) + 1e-2
        and (abs(mb.nodes[n][2] - z_shank_bot) < 1e-2 if spec_type == 'tstub_sym' else True)
    )
    bolt_cy_nodes = sorted(
        n for n in bolt_shank_nids
        if any(abs(mb.nodes[n][1] - yc) < 1e-2 for _, yc, _ in bolt_centers_y)
        and (abs(mb.nodes[n][2] - z_shank_bot) < 1e-2 if spec_type == 'tstub_sym' else True)
    )

    web_top_nodes = sorted({
        n for eid, es, nids in mb.elements if es == 'WEB'
        for n in nids if abs(mb.nodes[n][2] - z_web_top) < 1e-2
    })

    # Deslocamento maximo controlado (metade da abertura total do ensaio em tstub_sym)
    # Em WT7_M12 / WT4A / WT51 o pico ocorre entre Delta_total = 4 mm e 12 mm (Delta_half = 2 mm a 6 mm).
    # Impor u_z_max = 6.5 mm (Delta_total = 13.0 mm) cobre com folga o plato plastico e a ruptura do parafuso!
    disp_max = 6.5 if spec_type == 'tstub_sym' else 8.0

    # Faces de contato:
    # Par 1: face inferior da mesa (z = 0) contra topo da RIGID_BASE (ou topo da chapa z = 0 em column_plate)
    flange_bot_faces = mb.select_element_faces(('WEB_ROOT', 'FLANGE', 'FLANGE_WASHER'), lambda x, y, z: abs(z) < 1e-2)
    if spec_type == 'tstub_sym':
        base_top_faces = mb.select_element_faces(('RIGID_BASE',), lambda x, y, z: abs(z) < 1e-2)
    else:
        base_top_faces = mb.select_element_faces(('LOAD_PLATE', 'LOAD_PLATE_WASHER'), lambda x, y, z: abs(z) < 1e-2)

    # Par 2: coroa inferior da cabeca do parafuso (z = tf, r >= r_shank) contra anel da arruela na mesa (z = tf)
    bolt_head_bot_faces = mb.select_element_faces(('BOLT_HEAD_RING',), lambda x, y, z: abs(z - tf) < 1e-2)
    flange_washer_top_faces = mb.select_element_faces(('FLANGE_WASHER', 'FLANGE'), lambda x, y, z: abs(z - tf) < 1e-2 and x >= x_c0 - 0.1 and x <= x_c1 + 0.1)

    # Curvas plasticas verdadeiras
    flange_pl = true_plastic_curve(E_s, fy_f, fu_f, est=est_f, euni=euni_f)
    web_pl = true_plastic_curve(E_s, fy_w, fu_w, est=est_f, euni=max(0.15, euni_f))
    bolt_pl = bolt_plastic_curve(E_b, fub, eu_bolt=eu_bolt)

    # Escreve arquivo CalculiX .inp
    inp_path = os.path.join(out_case_dir, f'{case_id}.inp')
    out = [
        f'** Fase 6 MEF Alavanca: {case_id} (etapa={etapa}, tipo={spec_type}, rows={rows}, mu={mu}, nt={nt})',
        '*NODE, NSET=NALL',
    ]
    for nid in sorted(mb.nodes):
        x, y, z = mb.nodes[nid]
        out.append(f'{nid}, {x:.5f}, {y:.5f}, {z:.5f}')

    by_elset = {}
    for eid, es, nids in mb.elements:
        by_elset.setdefault(es, []).append((eid, nids))
    for es, items in by_elset.items():
        out.append(f'*ELEMENT, TYPE=C3D20R, ELSET={es}')
        for eid, nids in items:
            out.append(f'{eid}, ' + ', '.join(str(n) for n in nids[:10]))
            out.append('     ' + ', '.join(str(n) for n in nids[10:]))

    def write_nset(name, nlist):
        if not nlist:
            return
        out.append(f'*NSET, NSET={name}')
        for i in range(0, len(nlist), 12):
            out.append(', '.join(str(n) for n in nlist[i:i + 12]))

    def write_surface(name, flist):
        out.append(f'*SURFACE, NAME={name}, TYPE=ELEMENT')
        for eid, fid in flist:
            out.append(f'{eid}, S{fid}')

    write_nset('NSYMX', sym_x_nodes)
    write_nset('NSYMY', sym_y_nodes)
    write_nset('NWEBTOP', web_top_nodes)
    write_nset('NBOLTBOT', bolt_bot_nodes)
    write_nset('NBOLTCX', bolt_cx_nodes)
    write_nset('NBOLTCY', bolt_cy_nodes)
    if spec_type == 'tstub_sym':
        write_nset('NRIGID', sorted(rigid_nids))
    else:
        plate_pull_nodes = sorted({
            n for eid, es, nids in mb.elements if es == 'LOAD_PLATE'
            for n in nids if abs(mb.nodes[n][0]) < 1e-2 and abs(mb.nodes[n][2] + plate_t) < 1e-2
        })
        write_nset('NPULL', plate_pull_nodes)
        plate_bot_wash_faces = mb.select_element_faces(('LOAD_PLATE_WASHER', 'LOAD_PLATE'), lambda x, y, z: abs(z + plate_t) < 1e-2 and x >= x_c0 - 0.1 and x <= x_c1 + 0.1)
        bolt_nut_top_faces = mb.select_element_faces(('BOLT_NUT_RING',), lambda x, y, z: abs(z + plate_t) < 1e-2)

    out.append('*ELSET, ELSET=EFLANGE_ALL')
    out.append('FLANGE, FLANGE_WASHER, WEB_ROOT')
    out.append('*ELSET, ELSET=EBOLT_SHANK_ALL')
    out.append('BOLT_SHANK, BOLT_CORE')

    write_surface('S_FLANGE_BOT', flange_bot_faces)
    write_surface('S_BASE_TOP', base_top_faces)
    write_surface('S_HEAD_BOT', bolt_head_bot_faces)
    write_surface('S_WASHER_TOP', flange_washer_top_faces)
    if spec_type == 'column_plate':
        write_surface('S_NUT_TOP', bolt_nut_top_faces)
        write_surface('S_PLATE_WASHER_BOT', plate_bot_wash_faces)

    # Materiais
    out += ['*MATERIAL, NAME=MAT_FLANGE', '*ELASTIC', f'{E_s:.2f}, {nu:.4f}', '*PLASTIC']
    for s, ep in flange_pl:
        out.append(f'{s:.3f}, {ep:.6f}')

    out += ['*MATERIAL, NAME=MAT_WEB', '*ELASTIC', f'{E_s:.2f}, {nu:.4f}', '*PLASTIC']
    for s, ep in web_pl:
        out.append(f'{s:.3f}, {ep:.6f}')

    out += ['*MATERIAL, NAME=MAT_BOLT', '*ELASTIC', f'{E_b:.2f}, {nu:.4f}', '*PLASTIC']
    for s, ep in bolt_pl:
        out.append(f'{s:.3f}, {ep:.6f}')

    if spec_type == 'tstub_sym':
        out += ['*MATERIAL, NAME=MAT_RIGID', '*ELASTIC', f'{E_s * 50.0:.2f}, {nu:.4f}']
        out += ['*SOLID SECTION, ELSET=RIGID_BASE, MATERIAL=MAT_RIGID']
    else:
        # Chapa de carregamento muito resistente na matriz de coluna para isolar a mesa do pilar!
        out += ['*MATERIAL, NAME=MAT_LOADPLATE', '*ELASTIC', f'{E_s:.2f}, {nu:.4f}', '*PLASTIC', '900.0, 0.0', '1100.0, 0.25']
        out += ['*SOLID SECTION, ELSET=LOAD_PLATE, MATERIAL=MAT_LOADPLATE']
        out += ['*SOLID SECTION, ELSET=LOAD_PLATE_WASHER, MATERIAL=MAT_LOADPLATE']

    out += [
        '*SOLID SECTION, ELSET=FLANGE, MATERIAL=MAT_FLANGE',
        '*SOLID SECTION, ELSET=FLANGE_WASHER, MATERIAL=MAT_FLANGE',
        '*SOLID SECTION, ELSET=WEB_ROOT, MATERIAL=MAT_WEB',
        '*SOLID SECTION, ELSET=WEB, MATERIAL=MAT_WEB',
        '*SOLID SECTION, ELSET=BOLT_CORE, MATERIAL=MAT_BOLT',
        '*SOLID SECTION, ELSET=BOLT_SHANK, MATERIAL=MAT_BOLT',
        '*SOLID SECTION, ELSET=BOLT_HEAD_CORE, MATERIAL=MAT_BOLT',
        '*SOLID SECTION, ELSET=BOLT_HEAD_SHANK, MATERIAL=MAT_BOLT',
        '*SOLID SECTION, ELSET=BOLT_HEAD_RING, MATERIAL=MAT_BOLT',
    ]
    if spec_type == 'column_plate':
        out += [
            '*SOLID SECTION, ELSET=BOLT_NUT_RING, MATERIAL=MAT_BOLT',
        ]

    # Interacoes de contato unilateral (rigidez penalizada padrao Mecway 28: 200000 GPa/m = 200000 MPa/mm)
    out += [
        '*SURFACE INTERACTION, NAME=INT_PRYING',
        '*SURFACE BEHAVIOR, PRESSURE-OVERCLOSURE=LINEAR',
        '200000.0, 1.0',
    ]
    if mu > 1e-6:
        out += ['*FRICTION', f'{mu:.4f}, 100000.0']

    out += [
        '*SURFACE INTERACTION, NAME=INT_WASHER',
        '*SURFACE BEHAVIOR, PRESSURE-OVERCLOSURE=LINEAR',
        '200000.0, 1.0',
        '*FRICTION',
        '0.20, 100000.0',
        '*CONTACT PAIR, INTERACTION=INT_PRYING, TYPE=SURFACE TO SURFACE',
        'S_FLANGE_BOT, S_BASE_TOP',
        '*CONTACT PAIR, INTERACTION=INT_WASHER, TYPE=SURFACE TO SURFACE',
        'S_HEAD_BOT, S_WASHER_TOP',
    ]
    if spec_type == 'column_plate':
        out += [
            '*CONTACT PAIR, INTERACTION=INT_WASHER, TYPE=SURFACE TO SURFACE',
            'S_NUT_TOP, S_PLATE_WASHER_BOT',
        ]

    # Condicoes de contorno fixas
    out.append('*BOUNDARY')
    out.append('NSYMX, 1, 1, 0.0')
    out.append('NSYMY, 2, 2, 0.0')
    out.append('NBOLTCX, 1, 1, 0.0')
    out.append('NBOLTCY, 2, 2, 0.0')
    if spec_type == 'tstub_sym':
        out.append('NRIGID, 1, 3, 0.0')
        out.append('NBOLTBOT, 3, 3, 0.0')
    else:
        out.append('NWEBTOP, 1, 3, 0.0')

    # Step nao linear (NLGEOM + incremento automatico controlado)
    load_nset = 'NWEBTOP' if spec_type == 'tstub_sym' else 'NPULL'
    disp_val = disp_max if spec_type == 'tstub_sym' else -disp_max
    out += [
        '*STEP, NLGEOM, INC=400',
        '*STATIC',
        '0.01, 1.0, 1.0e-5, 0.04',
        '*BOUNDARY',
        f'{load_nset}, 3, 3, {disp_val:.5f}',
        f'*NODE PRINT, NSET={load_nset}, TOTALS=ONLY, FREQUENCY=1',
        'RF',
        f'*NODE PRINT, NSET={load_nset}, FREQUENCY=1',
        'U',
        '*EL PRINT, ELSET=EFLANGE_ALL, FREQUENCY=1',
        'PE',
        '*EL PRINT, ELSET=EBOLT_SHANK_ALL, FREQUENCY=1',
        'PE, S',
        '*NODE FILE, FREQUENCY=1',
        'U, RF',
        '*EL FILE, FREQUENCY=1',
        'S, PEEQ',
        '*END STEP',
    ]
    with open(inp_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(out) + '\n')

    # Gera tambem .liml equivalente para inspecao visual da malha/grupos no Mecway 28 pelo usuario
    liml_path = os.path.join(out_case_dir, f'{case_id}.liml')
    liml = ['<liml version="27">', '  <analysis type="N30" solver="ccx" />']
    for nid in sorted(mb.nodes):
        x, y, z = mb.nodes[nid]
        liml.append(f'  <node nid="{nid}" x="{x * 1e-3:.8g}" y="{y * 1e-3:.8g}" z="{z * 1e-3:.8g}" />')
    colors = {
        'FLANGE': '78A8D8', 'FLANGE_WASHER': '4E88C7', 'WEB_ROOT': '6898C8', 'WEB': '5888B8',
        'BOLT_CORE': 'D88848', 'BOLT_SHANK': 'E09850', 'BOLT_HEAD_CORE': 'C87838',
        'BOLT_HEAD_SHANK': 'C87838', 'BOLT_HEAD_RING': 'B86828', 'RIGID_BASE': 'B0B0B0',
        'LOAD_PLATE': '88C088', 'LOAD_PLATE_WASHER': '70B070',
    }
    for es, items in by_elset.items():
        col = colors.get(es, 'CCCCCC')
        liml.append(f'  <elset name="{es}" colorrgb="{col}" expanded="false" material="Steel">')
        for eid, nids in items:
            nids_mw = nids[0:12] + nids[16:20] + nids[12:16]
            liml.append(f'    <elem eid="{eid}" shape="hex20" nodes="{" ".join(str(n) for n in nids_mw)}" />')
        liml.append('  </elset>')
    liml.append(f'  <mat name="Steel"><mechanical type="Isotropic" youngsmodulus="{E_s * 1e6:.8g} Pa" poissonratio="{nu}" /></mat>')
    liml.append('</liml>')
    with open(liml_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(liml) + '\n')

    meta = {
        'case_id': case_id,
        'etapa': etapa,
        'specimen_type': spec_type,
        'rows': rows,
        'mu': mu,
        'mesh_nt': nt,
        'nodes': len(mb.nodes),
        'elements': len(mb.elements),
        'disp_max_mm': disp_max,
        'disp_multiplier_to_full_gap': 2.0 if spec_type == 'tstub_sym' else 1.0,
        'force_multiplier_to_full_specimen': 4.0,
        'eu_bolt': eu_bolt,
        'fub_mpa': fub,
        'as_bolt_mm2': as_bolt,
        'bolt_ult_single_kn': as_bolt * fub / 1e3,
        'bolt_ult_total_kn': (2 * rows) * as_bolt * fub / 1e3,
        'f_exp_kn': float(row['f_exp_kn']),
        'ke0_exp_knmm': float(row['ke0_exp_knmm']),
        'modo_exp': int(row['modo_exp']),
        'fonte': row['fonte'],
        'perfil': row['perfil'],
    }
    with open(os.path.join(out_case_dir, f'{case_id}_meta.json'), 'w', encoding='utf-8') as f:
        json.dump(meta, f, indent=2)
    return meta


def subdiv_pairs(a, b_val, n):
    return [(i, (a + (b_val - a) * i / n, a + (b_val - a) * (i + 1) / n)) for i in range(n)]


def _add_cylinder_hex20(mb, cx, cy, r_shank, r_wash, z_bot, z_mid, z_top, half_y=False):
    """
    Malha O-grid solida (100% hex20, sem cunhas) de um parafuso centrado em (cx, cy):
      - Haste (z_bot .. z_mid) com raio externo EXATO r_shank (quadrado interno [-c, c]^2 + 4/8 blocos radiais ate r_shank)
      - Cabeca/arruela (z_mid .. z_top) continuando o nucleo + haste + anel externo r_shank..r_wash (BOLT_HEAD_RING).
    """
    c = 0.48 * r_shank   # semilado do nucleo quadrado central (< r_shank / sqrt(2) = 0.707 r_shank)

    # Camadas verticais na haste (4 camadas) e na cabeca (2 camadas)
    nz_s = 4
    z_shank_segs = [(z_bot + (z_mid - z_bot) * i / nz_s, z_bot + (z_mid - z_bot) * (i + 1) / nz_s) for i in range(nz_s)]
    z_head_segs = [(z_mid, 0.5 * (z_mid + z_top)), (0.5 * (z_mid + z_top), z_top)]

    if half_y:
        # y >= cy: nucleo [cx-c, cx] x [cy, cy+c] e [cx, cx+c] x [cy, cy+c] (2 quadrados!)
        core_boxes = [(cx - c, cx, cy, cy + c), (cx, cx + c, cy, cy + c)]
        # 4 setores de 45 graus em [0, pi]
        sectors = [
            (0.0, 0.25 * math.pi, (cx + c, cy), (cx + c, cy + c)),
            (0.25 * math.pi, 0.50 * math.pi, (cx + c, cy + c), (cx, cy + c)),
            (0.50 * math.pi, 0.75 * math.pi, (cx, cy + c), (cx - c, cy + c)),
            (0.75 * math.pi, math.pi, (cx - c, cy + c), (cx - c, cy)),
        ]
    else:
        core_boxes = [
            (cx - c, cx, cy - c, cy), (cx, cx + c, cy - c, cy),
            (cx - c, cx, cy, cy + c), (cx, cx + c, cy, cy + c),
        ]
        sectors = [
            (0.0, 0.25 * math.pi, (cx + c, cy), (cx + c, cy + c)),
            (0.25 * math.pi, 0.50 * math.pi, (cx + c, cy + c), (cx, cy + c)),
            (0.50 * math.pi, 0.75 * math.pi, (cx, cy + c), (cx - c, cy + c)),
            (0.75 * math.pi, math.pi, (cx - c, cy + c), (cx - c, cy)),
            (math.pi, 1.25 * math.pi, (cx - c, cy), (cx - c, cy - c)),
            (1.25 * math.pi, 1.50 * math.pi, (cx - c, cy - c), (cx, cy - c)),
            (1.50 * math.pi, 1.75 * math.pi, (cx, cy - c), (cx + c, cy - c)),
            (1.75 * math.pi, 2.00 * math.pi, (cx + c, cy - c), (cx + c, cy)),
        ]

    for x0, x1, y0, y1 in core_boxes:
        for zb0, zb1 in z_shank_segs:
            mb.add_hex20_from_patch(
                'BOLT_CORE',
                lambda u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, zb0=zb0, zb1=zb1: (
                    x0 + u * (x1 - x0), y0 + v * (y1 - y0), zb0 + w * (zb1 - zb0)
                )
            )
        for zh0, zh1 in z_head_segs:
            mb.add_hex20_from_patch(
                'BOLT_HEAD_CORE',
                lambda u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, zh0=zh0, zh1=zh1: (
                    x0 + u * (x1 - x0), y0 + v * (y1 - y0), zh0 + w * (zh1 - zh0)
                )
            )

    for th0, th1, (ix0, iy0), (ix1, iy1) in sectors:
        for zb0, zb1 in z_shank_segs:
            def p_shank(u, v, w, th0=th0, th1=th1, ix0=ix0, iy0=iy0, ix1=ix1, iy1=iy1, zb0=zb0, zb1=zb1):
                th = th0 + v * (th1 - th0)
                bx, by = ix0 + v * (ix1 - ix0), iy0 + v * (iy1 - iy0)
                ox, oy = cx + r_shank * math.cos(th), cy + r_shank * math.sin(th)
                return (bx + u * (ox - bx), by + u * (oy - by), zb0 + w * (zb1 - zb0))
            mb.add_hex20_from_patch('BOLT_SHANK', p_shank)

        for zh0, zh1 in z_head_segs:
            def p_hshank(u, v, w, th0=th0, th1=th1, ix0=ix0, iy0=iy0, ix1=ix1, iy1=iy1, zh0=zh0, zh1=zh1):
                th = th0 + v * (th1 - th0)
                bx, by = ix0 + v * (ix1 - ix0), iy0 + v * (iy1 - iy0)
                ox, oy = cx + r_shank * math.cos(th), cy + r_shank * math.sin(th)
                return (bx + u * (ox - bx), by + u * (oy - by), zh0 + w * (zh1 - zh0))
            mb.add_hex20_from_patch('BOLT_HEAD_SHANK', p_hshank)

            def p_hring(u, v, w, th0=th0, th1=th1, zh0=zh0, zh1=zh1):
                th = th0 + v * (th1 - th0)
                rr = r_shank + u * (r_wash - r_shank)
                return (cx + rr * math.cos(th), cy + rr * math.sin(th), zh0 + w * (zh1 - zh0))
            mb.add_hex20_from_patch('BOLT_HEAD_RING', p_hring)


def _add_loading_plate_hex20(mb, x_strips_left, x_strips_right, x_c0, x_bolt, x_c1, hx_cell, r_hole, r_wash, y_cells, plate_t, z_shank_bot):
    """Adiciona a chapa de extremidade deformavel em z in [-plate_t, 0] + porca inferior do parafuso para casos column_plate."""
    nz_p = 2
    b_nut_idx = 0
    for y_item in y_cells:
        mb.current_body = 'BASE'
        if y_item[0] == 'STRIP':
            _, y0, y1 = y_item
            all_x = x_strips_left + [('MID_CELL', x_c0, x_bolt), ('MID_CELL', x_bolt, x_c1)] + x_strips_right
            for _, x0, x1 in all_x:
                for iz in range(nz_p):
                    z0, z1 = -plate_t + plate_t * iz / nz_p, -plate_t + plate_t * (iz + 1) / nz_p
                    mb.add_hex20_from_patch(
                        'LOAD_PLATE',
                        lambda u, v, w, x0=x0, x1=x1, y0=y0, y1=y1, z0=z0, z1=z1: (
                            x0 + u * (x1 - x0), y0 + v * (y1 - y0), z0 + w * (z1 - z0)
                        )
                    )
        else:
            _, y0, y1, yc, half_y = y_item
            y_lat_segs = [(y0, y1)] if half_y else [(y0, yc), (yc, y1)]
            for _, x0, x1 in (x_strips_left + x_strips_right):
                for sy0, sy1 in y_lat_segs:
                    for iz in range(nz_p):
                        z0, z1 = -plate_t + plate_t * iz / nz_p, -plate_t + plate_t * (iz + 1) / nz_p
                        mb.add_hex20_from_patch(
                            'LOAD_PLATE',
                            lambda u, v, w, x0=x0, x1=x1, sy0=sy0, sy1=sy1, z0=z0, z1=z1: (
                                x0 + u * (x1 - x0), sy0 + v * (sy1 - sy0), z0 + w * (z1 - z0)
                            )
                        )
            hy_n, hy_p = yc - y0, y1 - yc
            og_patches = _build_hole_ogrid_2d(x_bolt, yc, r_hole, r_wash, hx_cell, hy_n, hy_p, half_y=half_y)
            for ptag, xy_fn in og_patches:
                elset = 'LOAD_PLATE_WASHER' if ptag == 'WASHER_RING' else 'LOAD_PLATE'
                for iz in range(nz_p):
                    z0, z1 = -plate_t + plate_t * iz / nz_p, -plate_t + plate_t * (iz + 1) / nz_p
                    mb.add_hex20_from_patch(
                        elset,
                        lambda u, v, w, xy_fn=xy_fn, z0=z0, z1=z1: (*xy_fn(u, v), z0 + w * (z1 - z0))
                    )
            # Anel da porca em z in [z_shank_bot, -plate_t] (a haste ja desce ate z_shank_bot; adicionamos o anel externo r_shank..r_wash!)
            # Descobre r_shank a partir dos nos ja existentes de BOLT_SHANK em z = z_shank_bot
            shank_rs = [
                math.hypot(mb.nodes[n][0] - x_bolt, mb.nodes[n][1] - yc)
                for eid, es, nids in mb.elements if es == 'BOLT_SHANK'
                for n in nids if abs(mb.nodes[n][2] - z_shank_bot) < 1e-2
            ]
            r_shank = max(shank_rs) if shank_rs else (0.7 * r_hole)
            angles = [0.0, 0.25 * math.pi, 0.50 * math.pi, 0.75 * math.pi, math.pi] if half_y else [k * 0.25 * math.pi for k in range(9)]
            mb.current_body = f'BOLT_{b_nut_idx}'
            for s in range(len(angles) - 1):
                th0, th1 = angles[s], angles[s + 1]
                mb.add_hex20_from_patch(
                    'BOLT_NUT_RING',
                    lambda u, v, w, th0=th0, th1=th1: (
                        x_bolt + (r_shank + u * (r_wash - r_shank)) * math.cos(th0 + v * (th1 - th0)),
                        yc + (r_shank + u * (r_wash - r_shank)) * math.sin(th0 + v * (th1 - th0)),
                        z_shank_bot + w * (-plate_t - z_shank_bot)
                    )
                )
            mb.current_body = 'BASE'
            b_nut_idx += 1


def main():
    csv_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), 'casos.csv')
    out_root = sys.argv[2] if len(sys.argv) > 2 else os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', 'build-dev', 'tmp', 'mef_fase6'))
    etapa_filter = int(sys.argv[3]) if len(sys.argv) > 3 else None

    os.makedirs(out_root, exist_ok=True)
    generated = []
    with open(csv_path, newline='', encoding='utf-8') as f:
        for row in csv.DictReader(f):
            etapa = int(row['etapa'])
            if etapa_filter is not None and etapa != etapa_filter:
                continue
            case_id = row['case_id']
            case_dir = os.path.join(out_root, case_id)
            os.makedirs(case_dir, exist_ok=True)
            if row['specimen_type'] == 'cantilever':
                meta = build_etapa0_cantilever(row, case_dir)
            else:
                meta = build_tstub_or_column_case(row, case_dir)
            generated.append(meta)
            print(f"[gen] {case_id}: {meta['nodes']} nos, {meta['elements']} elementos C3D20R")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
