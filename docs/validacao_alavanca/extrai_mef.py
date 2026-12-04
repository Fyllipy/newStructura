#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Fase 6 — Extrator de resultados MEF (CalculiX .dat / .sta e Mecway interno _mw_internal.csv).
Aplica os criterios objetivos de carga ultima do §3.3:
  - eps_p = 5 % na mesa (EN 1993-1-5 Anexo C)
  - ruptura do parafuso (eps_p_bolt >= eu_bolt)
  - plato / pico da curva carga-deslocamento
e classifica o modo de ruina (Modo 1, 2 ou 3) a partir dos campos plasticos reais.
"""

import csv
import json
import math
import os
import re
import sys


def parse_ccx_cantilever_dat(dat_path, meta):
    """Extrai deslocamento na ponta, reacao no engaste e tensao maxima sigma_xx para o caso elastico da Etapa 0."""
    if not os.path.exists(dat_path):
        return {'ok': False, 'error': 'arquivo .dat ausente'}

    uz_vals = []
    rz_total = 0.0
    sxx_max = 0.0
    mode = None

    with open(dat_path, encoding='utf-8', errors='replace') as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue
            low = line.lower()
            if low.startswith('displacements'):
                mode = 'U'
                continue
            if low.startswith('total force'):
                mode = 'RF_TOT'
                continue
            if low.startswith('stresses'):
                mode = 'S'
                continue
            parts = line.split()
            if mode == 'U' and len(parts) >= 4 and parts[0].isdigit():
                uz_vals.append(float(parts[3]))
            elif mode == 'RF_TOT' and len(parts) >= 3:
                try:
                    rz_total = float(parts[2])
                    mode = None
                except ValueError:
                    pass
            elif mode == 'S' and len(parts) >= 5 and parts[0].isdigit() and parts[1].isdigit():
                sxx = abs(float(parts[2]))
                if sxx > sxx_max:
                    sxx_max = sxx

    uz_mean = -sum(uz_vals) / len(uz_vals) if uz_vals else float('nan')
    an = meta['analytical']
    res = {
        'ok': bool(uz_vals),
        'ccx': {
            'uz_tip_mean_mm': uz_mean,
            'rz_total_n': rz_total,
            'sxx_max_mpa': sxx_max,
            'err_w_pct': 100.0 * (uz_mean / an['w_total_mm'] - 1.0) if uz_vals else float('nan'),
            'err_rz_pct': 100.0 * (rz_total / an['rz_total_n'] - 1.0) if uz_vals else float('nan'),
        },
        'analytical': an,
    }

    mw_csv = os.path.join(os.path.dirname(dat_path), f"{meta['case_id']}_mw_internal.csv")
    if os.path.exists(mw_csv):
        with open(mw_csv, newline='', encoding='utf-8') as f:
            rows = list(csv.DictReader(f))
            if rows:
                r0 = rows[0]
                w_mw = float(r0['uz_tip_mean_mm'])
                rz_mw = float(r0['rz_total_n'])
                sxx_mw = float(r0['sxx_max_mpa'])
                res['mecway_internal'] = {
                    'uz_tip_mean_mm': w_mw,
                    'rz_total_n': rz_mw,
                    'sxx_max_mpa': sxx_mw,
                    'err_w_pct': 100.0 * (w_mw / an['w_total_mm'] - 1.0),
                    'err_rz_pct': 100.0 * (rz_mw / an['rz_total_n'] - 1.0),
                }
    return res


def eq_plastic_strain(exx, eyy, ezz, exy, exz, eyz):
    """Deformacao plastica equivalente de von Mises a partir do tensor PE do CalculiX.
    Nota: no .dat do CalculiX, os termos de cisalhamento de PE (exy, exz, eyz) sao componentes tensoriais ( metade de gamma )!
    Logo eps_eq = sqrt( 2/3 * (exx^2 + eyy^2 + ezz^2 + 2*(exy^2 + exz^2 + eyz^2)) ).
    """
    val = (2.0 / 3.0) * (exx * exx + eyy * eyy + ezz * ezz + 2.0 * (exy * exy + exz * exz + eyz * eyz))
    return math.sqrt(max(0.0, val))


def parse_ccx_nonlinear_dat(dat_path, meta):
    """Extrai curva carga x deslocamento e evolucao de deformacoes plasticas da mesa e do parafuso."""
    if not os.path.exists(dat_path):
        return {'ok': False, 'error': 'arquivo .dat ausente'}

    steps = {}   # time_float -> {'rf_z': float, 'pe_flange': float, 'pe_bolt': float, 'szz_bolt': float}
    cur_time = None
    cur_section = None
    cur_set = None

    time_re = re.compile(r'for set\s+(\S+)\s+and time\s+([0-9.Ee+-]+)', re.IGNORECASE)

    with open(dat_path, encoding='utf-8', errors='replace') as f:
        for raw in f:
            line = raw.strip()
            if not line:
                continue
            m = time_re.search(line)
            if m:
                cur_set = m.group(1).upper()
                cur_time = round(float(m.group(2)), 7)
                steps.setdefault(cur_time, {'rf_z': 0.0, 'pe_flange': 0.0, 'pe_bolt': 0.0, 'szz_bolt': 0.0})
                low = line.lower()
                if low.startswith('total force'):
                    cur_section = 'RF_TOT'
                elif low.startswith('displacements'):
                    cur_section = 'U'
                elif 'plastic strain' in low:
                    cur_section = 'PE'
                elif low.startswith('stresses'):
                    cur_section = 'S'
                else:
                    cur_section = None
                continue

            if cur_time is None or cur_section is None:
                continue

            parts = line.split()
            rec = steps[cur_time]
            if cur_section == 'RF_TOT' and len(parts) >= 3:
                try:
                    rec['rf_z'] = abs(float(parts[2]))
                    cur_section = None
                except ValueError:
                    pass
            elif cur_section == 'PE' and len(parts) >= 3 and parts[0].isdigit() and parts[1].isdigit():
                if len(parts) >= 8:
                    vals = [float(x) for x in parts[2:8]]
                    ep = eq_plastic_strain(*vals)
                else:
                    ep = float(parts[2])
                if 'FLANGE' in cur_set:
                    if ep > rec['pe_flange']:
                        rec['pe_flange'] = ep
                elif 'BOLT' in cur_set:
                    if ep > rec['pe_bolt']:
                        rec['pe_bolt'] = ep
            elif cur_section == 'S' and len(parts) >= 8 and parts[0].isdigit() and parts[1].isdigit():
                if 'BOLT' in cur_set:
                    szz = float(parts[4])
                    if szz > rec['szz_bolt']:
                        rec['szz_bolt'] = szz

    if not steps:
        return {'ok': False, 'error': 'nenhum incremento encontrado no .dat'}

    disp_max = float(meta['disp_max_mm'])
    d_mult = float(meta['disp_multiplier_to_full_gap'])
    f_mult = float(meta['force_multiplier_to_full_specimen'])
    eu_bolt = float(meta['eu_bolt'])

    curve = [(0.0, 0.0, 0.0, 0.0, 0.0)]
    for t in sorted(steps):
        st = steps[t]
        delta_mm = t * disp_max * d_mult
        force_kn = st['rf_z'] * f_mult / 1000.0
        curve.append((delta_mm, force_kn, st['pe_flange'], st['pe_bolt'], st['szz_bolt']))

    # Grava CSV da curva
    curve_csv = os.path.join(os.path.dirname(dat_path), f"{meta['case_id']}_curva.csv")
    with open(curve_csv, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f)
        w.writerow(['delta_mm', 'force_kn', 'pe_flange_max', 'pe_bolt_max', 'szz_bolt_max_mpa'])
        for pt in curve:
            w.writerow([f'{pt[0]:.5f}', f'{pt[1]:.4f}', f'{pt[2]:.6f}', f'{pt[3]:.6f}', f'{pt[4]:.2f}'])

    # Interpolar linearmente carga quando um indicador cruza um limiar
    def interp_at_threshold(idx_metric, threshold):
        for i in range(1, len(curve)):
            v0, v1 = curve[i - 1][idx_metric], curve[i][idx_metric]
            if v1 >= threshold and v1 > v0:
                alpha = max(0.0, min(1.0, (threshold - v0) / (v1 - v0)))
                d = curve[i - 1][0] + alpha * (curve[i][0] - curve[i - 1][0])
                f_val = curve[i - 1][1] + alpha * (curve[i][1] - curve[i - 1][1])
                return f_val, d, i, alpha
        return None, None, None, None

    # 1) Ruptura fisica do parafuso (pe_bolt == eu_bolt)
    f_bolt_rup, d_bolt_rup, idx_rup, alpha_rup = interp_at_threshold(3, eu_bolt)
    # Curva efetiva truncada na ruptura do parafuso (se o parafuso rompeu, o especime colapsou ali!)
    eff_curve = curve[:]
    if idx_rup is not None:
        pe_f_at_rup = curve[idx_rup - 1][2] + alpha_rup * (curve[idx_rup][2] - curve[idx_rup - 1][2])
        szz_at_rup = curve[idx_rup - 1][4] + alpha_rup * (curve[idx_rup][4] - curve[idx_rup - 1][4])
        eff_curve = curve[:idx_rup] + [(d_bolt_rup, f_bolt_rup, pe_f_at_rup, eu_bolt, szz_at_rup)]

    # 2) Criterio EN 1993-1-5 Anexo C: deformacao plastica principal/equivalente de 5% na mesa
    f_ep5, d_ep5, _, _ = interp_at_threshold(2, 0.05)
    if f_bolt_rup is not None and d_ep5 is not None and d_ep5 > d_bolt_rup:
        f_ep5, d_ep5 = None, None   # parafuso rompeu antes de 5% na mesa

    # 3) Pico / plato na curva efetiva (ate ruptura do parafuso)
    peak_pt = max(eff_curve, key=lambda p: p[1])
    d_peak, f_peak, pe_f_ult, pe_b_ult, szz_b_ult = peak_pt

    # Rigidez inicial elastica ke,0 no trecho elastico inicial (pe_flange < 2e-4 e pe_bolt < 2e-4)
    ke0 = 0.0
    for d, f_val, pef, peb, _ in eff_curve[1:]:
        if d > 1e-4 and pef < 2e-4 and peb < 2e-4:
            ke0 = f_val / d
        elif ke0 > 0.0:
            break
    if ke0 == 0.0 and len(eff_curve) > 1 and eff_curve[1][0] > 1e-5:
        ke0 = eff_curve[1][1] / eff_curve[1][0]

    # Carga ultima do ensaio virtual (calibracao contra Fmax experimental): carga maxima antes da ruptura do parafuso
    r_mef_ult = f_peak
    # Carga de referencia conservadora (§3.3: menor entre 5% de deformacao plastica na mesa, ruptura do parafuso e plato)
    cands_design = [f_peak]
    if f_ep5 is not None:
        cands_design.append(f_ep5)
    if f_bolt_rup is not None:
        cands_design.append(f_bolt_rup)
    r_mef_design = min(cands_design)

    # Classificacao objetiva do modo de ruina no estado ultimo:
    # - Modo 3: parafuso rompe / plastifica intensamente com plastificacao minima na mesa (pe_flange < 0.004)
    # - Modo 2: plastificacao significativa da mesa (pe_flange >= 0.004) + ruptura/plastificacao intensa do parafuso (pe_bolt >= 0.35 * eu_bolt ou f_bolt_rup atingido)
    # - Modo 1: mecanismo plastico da mesa (pe_flange >= 0.05) com parafuso longe da ruptura (pe_bolt < 0.35 * eu_bolt)
    bolt_governed = (f_bolt_rup is not None) or (pe_b_ult >= 0.35 * eu_bolt) or (szz_b_ult >= 0.95 * float(meta['fub_mpa']))
    if bolt_governed and pe_f_ult < 0.004:
        failure_mode = 3
    elif bolt_governed and pe_f_ult >= 0.004:
        failure_mode = 2
    else:
        failure_mode = 1

    f_exp = float(meta.get('f_exp_kn', 0.0))
    err_ult_vs_exp_pct = 100.0 * (r_mef_ult / f_exp - 1.0) if f_exp > 0.0 else None

    return {
        'ok': True,
        'increments': len(curve) - 1,
        'ke0_mef_knmm': ke0,
        'r_mef_ult_kn': r_mef_ult,
        'delta_ult_mm': d_peak,
        'r_mef_ep5_kn': f_ep5,
        'delta_ep5_mm': d_ep5,
        'r_mef_bolt_rup_kn': f_bolt_rup,
        'delta_bolt_rup_mm': d_bolt_rup,
        'r_mef_design_kn': r_mef_design,
        'pe_flange_ult': pe_f_ult,
        'pe_bolt_ult': pe_b_ult,
        'szz_bolt_ult_mpa': szz_b_ult,
        'failure_mode_mef': failure_mode,
        'f_exp_kn': f_exp,
        'modo_exp': meta.get('modo_exp', 0),
        'err_ult_vs_exp_pct': err_ult_vs_exp_pct,
    }


def extract_case(case_dir):
    case_id = os.path.basename(case_dir.rstrip('/\\'))
    meta_path = os.path.join(case_dir, f'{case_id}_meta.json')
    if not os.path.exists(meta_path):
        return None
    with open(meta_path, encoding='utf-8') as f:
        meta = json.load(f)
    dat_path = os.path.join(case_dir, f'{case_id}.dat')
    if meta['specimen_type'] == 'cantilever':
        res = parse_ccx_cantilever_dat(dat_path, meta)
    else:
        res = parse_ccx_nonlinear_dat(dat_path, meta)
    res['case_id'] = case_id
    res['etapa'] = meta['etapa']
    res['meta'] = meta
    out_json = os.path.join(case_dir, f'{case_id}_result.json')
    with open(out_json, 'w', encoding='utf-8') as f:
        json.dump(res, f, indent=2)
    return res


def main():
    root = sys.argv[1]
    etapa_filter = int(sys.argv[2]) if len(sys.argv) > 2 else None
    for d in sorted(os.listdir(root)):
        cdir = os.path.join(root, d)
        if not os.path.isdir(cdir):
            continue
        meta_p = os.path.join(cdir, f'{d}_meta.json')
        if not os.path.exists(meta_p):
            continue
        with open(meta_p, encoding='utf-8') as f:
            m = json.load(f)
        if etapa_filter is not None and int(m['etapa']) != etapa_filter:
            continue
        r = extract_case(cdir)
        if r and r.get('ok'):
            if m['specimen_type'] == 'cantilever':
                ccx = r['ccx']
                mw = r.get('mecway_internal', {})
                print(f"[extrai] {d}: CCX w={ccx['uz_tip_mean_mm']:.4f}mm ({ccx['err_w_pct']:+.2f}%), "
                      f"MW w={mw.get('uz_tip_mean_mm', float('nan')):.4f}mm ({mw.get('err_w_pct', float('nan')):+.2f}%)")
            else:
                print(f"[extrai] {d}: R_MEF_ult={r['r_mef_ult_kn']:.2f} kN (exp={r['f_exp_kn']:.2f} kN, "
                      f"dif={r['err_ult_vs_exp_pct'] or 0.0:+.2f}%), R_ep5={r['r_mef_ep5_kn'] or 0.0:.2f} kN, "
                      f"modo={r['failure_mode_mef']} (exp={r['modo_exp']}), ke0={r['ke0_mef_knmm']:.1f} kN/mm")
        else:
            print(f"[extrai] {d}: FALHOU ({r.get('error') if r else 'sem meta'})")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
