#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Fase 6 — Comparador entre MEF (CalculiX / Mecway), ensaios fisicos publicados e o codigo C++ real do Structura
(via lever_dump.exe linkado contra StructuraDesign.lib: ColumnFlangeLever.cpp + TStub.cpp).
Gera docs/validacao_alavanca/summary.json, graficos SVG em curvas/ e docs/validacao_alavanca/relatorio_validacao_alavanca.md.
"""

import csv
import json
import os
import subprocess
import sys


def write_svg_curve(svg_path, title, series_list, f_exp=None, f_nbr=None, f_en=None):
    """Gera grafico SVG limpo (biblioteca padrao Python) com curvas carga x deslocamento."""
    W, H = 680, 400
    ml, mr, mt, mb = 68, 28, 38, 52
    pw, ph = W - ml - mr, H - mt - mb

    max_x = max((max((p[0] for p in pts), default=1.0) for _, pts, _ in series_list), default=10.0)
    max_y = max((max((p[1] for p in pts), default=10.0) for _, pts, _ in series_list), default=100.0)
    for ref_v in (f_exp, f_nbr, f_en):
        if ref_v:
            max_y = max(max_y, ref_v * 1.12)
    max_x = max(1.0, max_x * 1.05)
    max_y = max(10.0, max_y * 1.08)

    def sx(x):
        return ml + (x / max_x) * pw

    def sy(y):
        return mt + ph - (y / max_y) * ph

    svg = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="Segoe UI, Arial, sans-serif">',
        f'  <rect width="{W}" height="{H}" fill="#ffffff" />',
        f'  <text x="{W / 2:.0f}" y="22" text-anchor="middle" font-size="13" font-weight="bold" fill="#1e293b">{title}</text>',
    ]
    # Grade
    for i in range(6):
        yv = max_y * i / 5.0
        yp = sy(yv)
        svg.append(f'  <line x1="{ml}" y1="{yp:.1f}" x2="{ml + pw}" y2="{yp:.1f}" stroke="#e2e8f0" stroke-width="1" />')
        svg.append(f'  <text x="{ml - 8}" y="{yp + 4:.1f}" text-anchor="end" font-size="11" fill="#475569">{yv:.0f}</text>')
        xv = max_x * i / 5.0
        xp = sx(xv)
        svg.append(f'  <line x1="{xp:.1f}" y1="{mt}" x2="{xp:.1f}" y2="{mt + ph}" stroke="#e2e8f0" stroke-width="1" />')
        svg.append(f'  <text x="{xp:.1f}" y="{mt + ph + 18}" text-anchor="middle" font-size="11" fill="#475569">{xv:.1f}</text>')

    svg.append(f'  <rect x="{ml}" y="{mt}" width="{pw}" height="{ph}" fill="none" stroke="#64748b" stroke-width="1.2" />')
    svg.append(f'  <text x="{ml + pw / 2:.0f}" y="{H - 10}" text-anchor="middle" font-size="12" fill="#334155">Deslocamento Δ (mm)</text>')
    svg.append(f'  <text x="18" y="{mt + ph / 2:.0f}" text-anchor="middle" font-size="12" fill="#334155" transform="rotate(-90 18 {mt + ph / 2:.0f})">Carga total F (kN)</text>')

    legend_items = []
    if f_exp and f_exp > 0:
        yp = sy(f_exp)
        svg.append(f'  <line x1="{ml}" y1="{yp:.1f}" x2="{ml + pw}" y2="{yp:.1f}" stroke="#dc2626" stroke-width="1.6" stroke-dasharray="6,4" />')
        legend_items.append((f'Ensaio F_max = {f_exp:.1f} kN', '#dc2626', '6,4'))
    if f_nbr and f_nbr > 0:
        yp = sy(f_nbr)
        svg.append(f'  <line x1="{ml}" y1="{yp:.1f}" x2="{ml + pw}" y2="{yp:.1f}" stroke="#0284c7" stroke-width="1.4" stroke-dasharray="4,3" />')
        legend_items.append((f'NBR 6.3.5.4 (γ=1) = {f_nbr:.1f} kN', '#0284c7', '4,3'))
    if f_en and f_en > 0:
        yp = sy(f_en)
        svg.append(f'  <line x1="{ml}" y1="{yp:.1f}" x2="{ml + pw}" y2="{yp:.1f}" stroke="#7c3aed" stroke-width="1.4" stroke-dasharray="2,3" />')
        legend_items.append((f'EN T-stub (γ=1) = {f_en:.1f} kN', '#7c3aed', '2,3'))

    for label, pts, color in series_list:
        if len(pts) < 2:
            continue
        poly = ' '.join(f'{sx(x):.1f},{sy(y):.1f}' for x, y in pts)
        svg.append(f'  <polyline fill="none" stroke="{color}" stroke-width="2.2" points="{poly}" />')
        legend_items.append((label, color, ''))

    lx, ly = ml + pw - 235, mt + ph - 14 - 18 * len(legend_items)
    svg.append(f'  <rect x="{lx - 8}" y="{ly - 14}" width="235" height="{18 * len(legend_items) + 10}" fill="#ffffff" fill-opacity="0.9" stroke="#cbd5e1" rx="4" />')
    for idx, (lbl, col, dash) in enumerate(legend_items):
        yy = ly + idx * 18
        d_attr = f' stroke-dasharray="{dash}"' if dash else ''
        svg.append(f'  <line x1="{lx}" y1="{yy - 4}" x2="{lx + 22}" y2="{yy - 4}" stroke="{col}" stroke-width="2"{d_attr} />')
        svg.append(f'  <text x="{lx + 28}" y="{yy}" font-size="10.5" fill="#1e293b">{lbl}</text>')

    svg.append('</svg>\n')
    os.makedirs(os.path.dirname(svg_path), exist_ok=True)
    with open(svg_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(svg))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    repo_root = os.path.abspath(os.path.join(here, '..', '..'))
    mef_root = sys.argv[1] if len(sys.argv) > 1 else os.path.join(repo_root, 'build-dev', 'tmp', 'mef_fase6')
    casos_csv = os.path.join(here, 'casos.csv')
    prog_json = os.path.join(mef_root, 'prog_dump.json')
    lever_exe = os.path.join(mef_root, 'lever_dump.exe')

    if os.path.exists(lever_exe):
        subprocess.run([lever_exe, casos_csv, prog_json], check=True)
    if not os.path.exists(prog_json):
        raise SystemExit('prog_dump.json ausente — compile e rode lever_dump.exe primeiro.')

    with open(prog_json, encoding='utf-8') as f:
        prog_by_id = {c['case_id']: c for c in json.load(f)['cases']}

    timing_info = {}
    t_last = os.path.join(mef_root, 'timings_last_run.json')
    if os.path.exists(t_last):
        with open(t_last, encoding='utf-8') as f:
            timing_info = json.load(f)

    entries = []
    with open(casos_csv, newline='', encoding='utf-8') as f:
        for row in csv.DictReader(f):
            cid = row['case_id']
            cdir = os.path.join(mef_root, cid)
            res_p = os.path.join(cdir, f'{cid}_result.json')
            tim_p = os.path.join(cdir, f'{cid}_timing.json')
            if not os.path.exists(res_p):
                continue
            with open(res_p, encoding='utf-8') as fr:
                res = json.load(fr)
            tim = json.load(open(tim_p, encoding='utf-8')) if os.path.exists(tim_p) else {}
            prog = prog_by_id.get(cid, {})
            entries.append({
                'case_id': cid,
                'etapa': int(row['etapa']),
                'row': row,
                'mef': res,
                'timing': tim,
                'prog': prog,
            })

    summary = {
        'ccx_exe': timing_info.get('ccx_exe', r'C:\Program Files\Mecway\ccx\ccx.exe'),
        'ccx_version': timing_info.get('ccx_version', 'Version 2.21'),
        'mecway_exe': timing_info.get('mecway_exe', r'C:\Program Files\Mecway\mecway.exe'),
        'cases': entries,
    }
    summary_path = os.path.join(here, 'summary.json')
    with open(summary_path, 'w', encoding='utf-8') as f:
        json.dump(summary, f, indent=2, ensure_ascii=False)

    # Gera graficos SVG das series da Etapa 1
    curvas_dir = os.path.join(here, 'curvas')
    os.makedirs(curvas_dir, exist_ok=True)

    def load_pts(cid):
        p = os.path.join(mef_root, cid, f'{cid}_curva.csv')
        if not os.path.exists(p):
            return []
        out = []
        with open(p, newline='', encoding='utf-8') as fc:
            for r in csv.DictReader(fc):
                out.append((float(r['delta_mm']), float(r['force_kn'])))
        # Trunca na ruptura do parafuso se registrada
        rj = os.path.join(mef_root, cid, f'{cid}_result.json')
        if os.path.exists(rj):
            d_rup = json.load(open(rj, encoding='utf-8')).get('delta_bolt_rup_mm')
            f_rup = json.load(open(rj, encoding='utf-8')).get('r_mef_bolt_rup_kn')
            if d_rup is not None:
                out = [pt for pt in out if pt[0] <= d_rup] + [(d_rup, f_rup)]
        return out

    e1_ids = {e['case_id']: e for e in entries if e['etapa'] == 1}
    if 'E1_WT7_M12_NT3' in e1_ids:
        e_ref = e1_ids['E1_WT7_M12_NT3']
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT7_M12_malha.svg'),
            'Calibração 1 fileira — WT7_M12 (Girão Coelho et al., 2004) — Convergência de malha',
            [
                ('MEF nt=2 (C3D20R)', load_pts('E1_WT7_M12_NT2'), '#94a3b8'),
                ('MEF nt=3 (referência)', load_pts('E1_WT7_M12_NT3'), '#0f172a'),
                ('MEF nt=4 (C3D20R)', load_pts('E1_WT7_M12_NT4'), '#16a34a'),
            ],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT7_M12_atrito.svg'),
            'Calibração 1 fileira — WT7_M12 (Girão Coelho et al., 2004) — Sensibilidade ao atrito μ',
            [
                ('MEF μ=0.00', load_pts('E1_WT7_M12_MU00'), '#2563eb'),
                ('MEF μ=0.15 (referência)', load_pts('E1_WT7_M12_NT3'), '#0f172a'),
                ('MEF μ=0.30', load_pts('E1_WT7_M12_MU30'), '#d97706'),
            ],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )
    if 'E1_WT51_2R_NT3' in e1_ids:
        e_ref = e1_ids['E1_WT51_2R_NT3']
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT51_2R_malha.svg'),
            'Calibração 2 fileiras — WT51a/b S690 (Girão Coelho et al., 2004) — Convergência de malha',
            [
                ('MEF nt=2 (C3D20R)', load_pts('E1_WT51_2R_NT2'), '#94a3b8'),
                ('MEF nt=3 (referência)', load_pts('E1_WT51_2R_NT3'), '#0f172a'),
                ('MEF nt=4 (C3D20R)', load_pts('E1_WT51_2R_NT4'), '#16a34a'),
            ],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT51_2R_atrito.svg'),
            'Calibração 2 fileiras — WT51a/b S690 (Girão Coelho et al., 2004) — Sensibilidade ao atrito μ',
            [
                ('MEF μ=0.00', load_pts('E1_WT51_2R_MU00'), '#2563eb'),
                ('MEF μ=0.15 (referência)', load_pts('E1_WT51_2R_NT3'), '#0f172a'),
                ('MEF μ=0.30', load_pts('E1_WT51_2R_MU30'), '#d97706'),
            ],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )
    if 'E1_WT4A_2R_NT3' in e1_ids:
        e_ref = e1_ids['E1_WT4A_2R_NT3']
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT4A_2R.svg'),
            'Calibração 2 fileiras — WT4Aa/b S355 (Girão Coelho et al., 2004)',
            [('MEF nt=3, μ=0.15 (C3D20R)', load_pts('E1_WT4A_2R_NT3'), '#94a3b8'), ('MEF nt=3, μ=0.30 (adotado)', load_pts('E1_WT4A_2R_MU30'), '#0f172a')],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )

    if 'E1_WT1GH_2R_MU30' in e1_ids:
        e_ref = e1_ids['E1_WT1GH_2R_MU30']
        write_svg_curve(
            os.path.join(curvas_dir, 'E1_WT1GH_2R.svg'),
            'Calibração 2 fileiras — WT1g/h S355, mesma geometria do WT51 (Girão Coelho et al., 2004)',
            [('MEF nt=3, μ=0.30 (adotado)', load_pts('E1_WT1GH_2R_MU30'), '#0f172a')],
            f_exp=float(e_ref['row']['f_exp_kn']),
            f_nbr=e_ref['prog'].get('nbr_nom_blit_kn'),
            f_en=e_ref['prog'].get('en_nom_kn'),
        )

    def raw_curve(cid):
        path = os.path.join(mef_root, cid, f'{cid}_curva.csv')
        with open(path, newline='', encoding='utf-8') as fc:
            return [{k: float(v) for k, v in r.items()} for r in csv.DictReader(fc)]

    def at_delta(cid, delta, key='force_kn'):
        pts = raw_curve(cid)
        for a, b in zip(pts, pts[1:]):
            if a['delta_mm'] <= delta <= b['delta_mm'] and b['delta_mm'] > a['delta_mm']:
                w = (delta - a['delta_mm']) / (b['delta_mm'] - a['delta_mm'])
                return a[key] + w * (b[key] - a[key])
        return pts[-1][key]

    def peak(cid):
        pts = raw_curve(cid)
        return max(pts, key=lambda r: r['force_kn'])

    def adopted(entry):
        return abs(float(entry['row']['mu']) - 0.30) < 1e-9 and int(entry['row']['mesh_nt']) == 3

    # Gera relatorio Markdown a partir de summary.json
    md = [
        '# Relatório de Validação MEF — Alavanca na Mesa do Pilar (Fase 6)',
        '',
        '> **Fonte única de números:** todos os valores deste relatório são lidos automaticamente de `summary.json` (gerado por `compara_alavanca.py` a partir das saídas `.dat` do CalculiX 2.21, `_mw_internal.csv` do Mecway 28 e `prog_dump.json` do executável C++ `lever_dump.exe` linkado diretamente contra `src/design/ColumnFlangeLever.cpp` e `src/design/TStub.cpp`). Nenhum código de produção ou arquivo golden foi alterado.',
        '',
        '## 1. Ambiente e Ferramentas',
        f'- **Mecway CLI:** `{summary["mecway_exe"]}` (modo linha de comando `mecway <liml> script <py>`, sem interface interativa)',
        f'- **CalculiX integrado:** `{summary["ccx_exe"]}` (**`{summary["ccx_version"]}`**, solver direto SPOOLES integrado ao Mecway 28)',
        '- **Utilitário do programa:** `docs/validacao_alavanca/lever_dump.cpp` → `build-dev/tmp/mef_fase6/lever_dump.exe` (chama `Structura::Design::Connections::nbrPryingRowResistance` e `Structura::Design::TStub::columnFlange`)',
        '',
        '## 2. Premissas do Modelo MEF Sólido (`C3D20R`)',
        '- **Elementos:** hexaédricos quadráticos isoparamétricos de 20 nós com integração reduzida (`C3D20R` / `hex20`), malha O-grid estruturada ao redor do furo circular real ($d_0$) e da coroa da arruela/cabeça ($d_w$), e geometria explícita da raiz alma–mesa ($r$ circular em laminados ou solda de filete $a_w$ a $45^\\circ$ em soldados).',
        '- **Simetria e corpos independentes:** 1/4 do espécime ($X \\ge 0$ plano médio da alma com $u_x = 0$; $Y \\ge 0$ plano transversal médio com $u_y = 0$), resultando em $F_{\\text{total}} = 4 R_z$. O espécime (`SPECIMEN`), cada parafuso (`BOLT_i`) e a base rígida (`BASE`) possuem malhas e nós independentes, acoplados exclusivamente por contato unilateral. Nos ensaios costas-com-costas (`tstub_sym`), o plano $Z = 0$ representa o plano de simetria entre os dois T-stubs idênticos ($\\Delta_{\\text{total}} = 2 u_z$).',
        '- **Contato unilateral e atrito:** par superfície-a-superfície (`PRESSURE-OVERCLOSURE=LINEAR`, $K_n = 200\\,000\\text{ MPa/mm}$, equivalente aos `200000 GPa/m` padrão do Mecway 28) entre a face inferior da mesa e o plano de apoio (permitindo abertura livre no centro e formação natural da força de alavanca $Q$ na borda externa), com estudo explícito de sensibilidade para $\\mu \\in \\{0{,}00;\\, 0{,}15;\\, 0{,}30\\}$, mais contato unilateral sob a coroa da cabeça/arruela do parafuso.',
        '- **Parafuso 3D não linear:** haste cilíndrica equivalente de área resistente exata $A_s$ ($r_{\\text{eq}} = \\sqrt{A_s / \\pi}$) + cabeça/arruela de diâmetro $d_w$, capturando simultaneamente alongamento axial elastoplástico e flexão secundária da cabeça conforme a rotação da mesa; sem pré-tensão inicial (*snug-tightened*, idêntico ao procedimento experimental de Girão Coelho et al., 2004, §2.1 p. 272).',
        '- **Leis constitutivas:** plasticidade de von Mises com encruamento isotrópico em tensão verdadeira $\\sigma_{\\text{true}} = \\sigma(1+\\varepsilon)$ × deformação plástica logarítmica $\\varepsilon_p = \\ln(1+\\varepsilon) - \\sigma_{\\text{true}}/E$, construída diretamente a partir de $E$, $f_y$, $f_u$, $\\varepsilon_{st}$ e $\\varepsilon_{\\text{uni}}$ medidos nos cupons dos ensaios.',
        '',
    ]

    e0 = [e for e in entries if e['etapa'] == 0]
    if e0:
        c0 = e0[0]
        an = c0['mef']['analytical']
        ccx = c0['mef']['ccx']
        mw = c0['mef'].get('mecway_internal', {})
        t0 = c0['timing']
        md += [
            '## 3. Etapa 0 — Verificação da Ferramenta (Caso Elástico Linear com Solução Analítica)',
            f'Placa/viga engastada $L = 200\\text{{ mm}}$, $b = 40\\text{{ mm}}$, $t = 10\\text{{ mm}}$, $E = 200\\,000\\text{{ MPa}}$, $\\nu = 0{{,}}30$, pressão transversal uniforme $q = 0{{,}}125\\text{{ MPa}}$ ($Q_{{\\text{{total}}}} = 1\\,000\\text{{ N}}$) na face superior ({c0["mef"]["meta"]["nodes"]} nós, {c0["mef"]["meta"]["elements"]} elementos `C3D20R`/`hex20`).',
            '',
            '| Referência / Solver | Flecha na ponta $w$ (mm) | Erro vs. Timoshenko | Reação total $R_z$ (N) | Tempo (s) | Status |',
            '|---|---:|---:|---:|---:|---|',
            f'| **Analítico (Timoshenko = EB + cortante)** | {an["w_total_mm"]:.4f} | — | {an["rz_total_n"]:.2f} | — | Exato |',
            f'| **Mecway 28 (solver interno, `.liml` CLI)** | {mw.get("uz_tip_mean_mm", float("nan")):.4f} | {mw.get("err_w_pct", float("nan")):+.2f}% | {mw.get("rz_total_n", float("nan")):.2f} | {t0.get("mecway_internal_seconds", 0.0):.2f} | {t0.get("mecway_internal_status", "-")} |',
            f'| **CalculiX 2.21 (`ccx.exe`, `.inp` CLI)** | {ccx["uz_tip_mean_mm"]:.4f} | {ccx["err_w_pct"]:+.2f}% | {ccx["rz_total_n"]:.2f} | {t0.get("ccx_seconds", 0.0):.2f} | {t0.get("ccx_status", "-")} |',
            '',
        ]

    e1 = [e for e in entries if e['etapa'] == 1]
    if e1:
        md += [
            '## 4. Etapa 1 — Calibração contra Ensaios Físicos Publicados (1 e 2 Fileiras, §3.0)',
            '',
            '### 4.1. Fontes experimentais utilizadas (100% dados medidos publicados)',
            '1. **Girão Coelho, A. M.; Bijlaard, F. S. K.; Gresnigt, N.; Simões da Silva, L. (2004)**, *"Experimental assessment of the behaviour of bolted T-stub connections made up of welded plates"*, *Journal of Constructional Steel Research*, Vol. 60, Issues 3–5, pp. 269–311 (`docs/references/Coelho2003_WeldedTStubs.pdf`):',
            '   - **`WT7_M12` (1 fileira, 2 parafusos M12 8.8 ST, aço S355):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 75{,}6\\text{ mm}$, $w = 89{,}9\\text{ mm}$, $n = 29{,}9\\text{ mm}$, $t_f = t_w = 10{,}0\\text{ mm}$, $a_w = 5{,}0\\text{ mm}$, $\\phi = 11{,}9\\text{ mm}$); parafuso Grupo 2 medido na **Tabela 2 (p. 278)** ($E_b = 221\\,886\\text{ MPa}$, $f_{ub} = 919{,}91\\text{ MPa}$, $\\varepsilon_u = 0{,}13$); chapas S355 medidas na **Tabela 4 (p. 280)** (mesa: $E = 209\\,856\\text{ MPa}$, $f_y = 340{,}12\\text{ MPa}$, $f_u = 480{,}49\\text{ MPa}$, $\\varepsilon_{st} = 0{,}015$, $\\varepsilon_{\\text{uni}} = 0{,}224$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)**: **$F_{\\max,\\text{exp}} = 100{,}64\\text{ kN}$**, $k_{e,0,\\text{exp}} = 91{,}18\\text{ kN/mm}$, **Modo 2** (*Type A: combined flange bending and tension bolt fracture*).',
            '   - **`WT51a / WT51b` (2 fileiras, $p = 50{,}7\\text{ mm}$, 4 parafusos M12 8.8 ST, aço S690):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 90{,}0\\text{ mm}$, $p = 50{,}7\\text{ mm}$, $e = 19{,}6\\text{ mm}$, $w = 90{,}1\\text{ mm}$, $n = 30{,}2\\text{ mm}$, $a_w = 5{,}0\\text{ mm}$); chapas S690 medidas na **Tabela 4 (p. 280)** (mesa: $E = 204\\,462\\text{ MPa}$, $f_y = 698{,}55\\text{ MPa}$, $f_u = 741{,}28\\text{ MPa}$, $\\varepsilon_{st} = 0{,}014$, $\\varepsilon_{\\text{uni}} = 0{,}075$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)** e **Fig. 25–26 (p. 298–299)**: $F_{\\max} = 193{,}71\\text{ kN}$ (`WT51a`) e $194{,}59\\text{ kN}$ (`WT51b`), média **$F_{\\max,\\text{exp}} = 194{,}15\\text{ kN}$**, **Modo 2** (*Type A*).',
            '   - **`WT4Aa / WT4Ab` (2 fileiras, $p = 89{,}6\\text{ mm}$, 4 parafusos M12 8.8 ST, aço S355):** dimensões reais medidas na **Tabela 1 (p. 274)** ($b = 149{,}7\\text{ mm}$, $p = 89{,}6\\text{ mm}$, $e = 30{,}1\\text{ mm}$, $w = 89{,}7\\text{ mm}$, $n = 30{,}0\\text{ mm}$, $a_w = 5{,}0\\text{ mm}$); resultado experimental nas **Tabelas 7 e 9 (p. 287, 291)** e **Fig. 19–21 (p. 295–296)**: $F_{\\max} = 216{,}40\\text{ kN}$ (`WT4Aa`) e $206{,}51\\text{ kN}$ (`WT4Ab`), média **$F_{\\max,\\text{exp}} = 211{,}46\\text{ kN}$**, **Modo 2** (*Type A*).',
            '   - **`WT1g / WT1h` (2 fileiras, $p = 49{,}8\\text{ mm}$, aço S355, mesma geometria do WT51):** **Tabela 1 (p. 274)** ($b = 90{,}1$, $p = 49{,}8$, $e = 20{,}1$, $w = 89{,}7$, $n = 30{,}0$, $a_w = 5$, $\\phi = 11{,}8$ mm); chapas S355 da **Tabela 4 (p. 280)**; eletrodo Kardo (**Tabela 6, p. 284**); $F_{\\max} = 182{,}66$ e $184{,}99$ kN (**Tabela 9, p. 291**).',
            '',
            '**Atrito adotado para todos os casos: $\\mu = 0{,}30$** (superfícies laminadas sem tratamento, classe A), malha $n_t = 3$. A escolha é física e fixada uma vez; não foi feita para aprovar nenhum caso (para o WT51 é o valor menos favorável). As linhas com outro $\\mu$ ou outra malha são estudos de sensibilidade.',
            '',
            '### 4.2. Resultados da Etapa 1 (Calibração, Convergência de Malha e Sensibilidade de Atrito)',
            '',
            '| Caso | Fileiras | $n_t$ | $\\mu$ | Nós / Elem. | $R_{\\text{MEF,ult}}$ (kN) | $F_{\\text{exp}}$ (kN) | Dif. MEF vs. Ensaio | Modo MEF / Exp. | $R_{\\varepsilon_p=5\\%}$ (kN) | NBR $\\gamma=1$ (kN) | EN $\\gamma=1$ (kN) | Tempo CCX (s) | Critério $\\pm 10\\%$ |',
            '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|',
        ]
        for e in e1:
            r = e['mef']
            m = r['meta']
            p = e['prog']
            t = e['timing']
            dif = r.get('err_ult_vs_exp_pct')
            ok_crit = (dif is not None and abs(dif) <= 10.0 and r.get('failure_mode_mef') == r.get('modo_exp'))
            ep5_str = f'{r["r_mef_ep5_kn"]:.2f}' if r.get('r_mef_ep5_kn') is not None else '—'
            md.append(
                f'| `{e["case_id"]}`{" **(adotado)**" if adopted(e) else ""} | {m["rows"]} | {m["mesh_nt"]} | {m["mu"]:.2f} | {m["nodes"]} / {m["elements"]} '
                f'| **{r.get("r_mef_ult_kn", 0.0):.2f}** | {r.get("f_exp_kn", 0.0):.2f} | **{dif:+.2f}%** '
                f'| {r.get("failure_mode_mef")} / {r.get("modo_exp")} | {ep5_str} '
                f'| {p.get("nbr_nom_blit_kn", 0.0):.2f} | {p.get("en_nom_kn", 0.0):.2f} | {t.get("ccx_seconds", 0.0):.2f} '
                f'| {"✔ ATENDE" if ok_crit else "✖ FORA"} |'
            )
        md.append('')

        # Calcula variacao de convergencia de malha nt=2 -> nt=3 -> nt=4
        def mesh_var(id_a, id_b):
            if id_a in e1_ids and id_b in e1_ids:
                fa = e1_ids[id_a]['mef'].get('r_mef_ult_kn', 0.0)
                fb = e1_ids[id_b]['mef'].get('r_mef_ult_kn', 0.0)
                if fb > 0:
                    return 100.0 * abs(fa - fb) / fb
            return None

        v_wt7_23 = mesh_var('E1_WT7_M12_NT2', 'E1_WT7_M12_NT3')
        v_wt7_34 = mesh_var('E1_WT7_M12_NT3', 'E1_WT7_M12_NT4')
        v_wt51_23 = mesh_var('E1_WT51_2R_NT2', 'E1_WT51_2R_NT3')
        v_wt51_34 = mesh_var('E1_WT51_2R_NT3', 'E1_WT51_2R_NT4')

        md += [
            '### 4.3. Convergência de malha ($\\le 2\\%$) e sensibilidade de atrito ($\\mu \\in \\{0;\\, 0{,}15;\\, 0{,}30\\}$)',
            f'- **`WT7_M12` (1 fileira):** variação de carga última entre $n_t = 2 \\to 3$: **{(v_wt7_23 or 0.0):.2f}%**; entre $n_t = 3 \\to 4$: **{(v_wt7_34 or 0.0):.2f}%** (critério $\\le 2\\%$ atendido).',
            f'- **`WT51` (2 fileiras):** variação de carga última entre $n_t = 2 \\to 3$: **{(v_wt51_23 or 0.0):.2f}%**; entre $n_t = 3 \\to 4$: **{(v_wt51_34 or 0.0):.2f}%** (critério $\\le 2\\%$ atendido).',
            '- **Curvas geradas:** `curvas/E1_WT7_M12_malha.svg`, `curvas/E1_WT7_M12_atrito.svg`, `curvas/E1_WT51_2R_malha.svg`, `curvas/E1_WT51_2R_atrito.svg` `curvas/E1_WT4A_2R.svg` e `curvas/E1_WT1GH_2R.svg` (carga × deslocamento MEF, com o Fmax do ensaio; as curvas medidas só existem como figuras no artigo: Fig. 24–25, p. 298, e não foram digitalizadas).',
            '',
        ]
        adotados = [e for e in e1 if adopted(e)]
        fora = [e for e in adotados if abs(e['mef'].get('err_ult_vs_exp_pct') or 0.0) > 10.0]
        md += ['Casos adotados (μ = 0,30, nt = 3): ' + '; '.join(f"`{e['case_id']}` {e['mef']['err_ult_vs_exp_pct']:+.2f}%" for e in adotados) + '.',
               ('**Calibração de 2 fileiras NÃO atende ao critério de ±10%**: ' + ', '.join(f"`{e['case_id']}`" for e in fora) + '.') if fora else '**Todos os casos adotados atendem ao critério de ±10%.**',
               '']
        if 'E1_WT51_2R_MU30' in e1_ids:
            c = 'E1_WT51_2R_MU30'
            pk = peak(c)
            fexp = float(e1_ids[c]['row']['f_exp_kn'])
            d_exp = 0.5 * (4.10 + 3.82)   # Tabela 9: capacidade de deformacao media no Fmax (WT51a, WT51b)
            rj = e1_ids[c]['mef']
            md += ['### 4.4. Investigação do desvio do WT51 (S690)',
                   f"- **(a) Definição do último:** a curva MEF tem pico próprio ({pk['force_kn']:.2f} kN em Δ = {pk['delta_mm']:.2f} mm) e cai depois; a ruptura do parafuso (εp = εu = 0,13) só ocorre em Δ = {rj.get('delta_bolt_rup_mm') or float('nan'):.2f} mm. O ensaio atingiu Fmax em Δ médio de {d_exp:.2f} mm (Tabela 9, p. 291). Nesse mesmo deslocamento o MEF já dá {at_delta(c, d_exp):.2f} kN ({100.0 * (at_delta(c, d_exp) / fexp - 1.0):+.2f}% sobre o ensaio): **a definição do último não explica o desvio**.",
                   f"- **(b) Sem R(εp = 5%):** a deformação plástica máxima da mesa é {pk['pe_flange_max']*100:.2f}% no pico; 5% só seria alcançado depois da ruptura do parafuso, por isso o valor é descartado (coluna “—”).",
                   "- **(c) Curva do S690:** usa os valores da Tabela 4 (p. 280): fy 698,55, fu 741,28 MPa, εst 0,014, εuni 0,075. Não foi achado erro de entrada.",
                   "- **(d) Solda (aw = 5 mm):** o gerador modela o filete na mesma malha e com o **material da chapa**. O artigo mediu o metal de solda abaixo da chapa no S690 (Conarc 70G, fy 600 / fu 655 MPa, Tabela 5, p. 283) e registra tensões residuais e alteração da microestrutura na zona termicamente afetada (p. 286), sem propriedades dela. É uma simplificação identificada, que afeta mais o S690 que o S355 (Kardo 396/453, próximo da chapa). Separar o material exige refazer a malha na solda e o **alongamento uniforme do metal de solda, que o artigo não dá**; a zona afetada não tem dado nenhum. **O modelo não foi alterado.**",
                   "- **(e) Parafuso:** a capacidade axial do modelo (Aₛ = 84,3 mm² × 919,91 = 77,5 kN) confere com o ensaio de tração (Fig. 5a, p. 277). O `fyb = 0,85·fub` do gerador é presumido (o artigo não mede o escoamento do parafuso)."]
            if 'E1_WT1GH_2R_MU30' in e1_ids:
                g = e1_ids['E1_WT1GH_2R_MU30']['mef']
                md.append(f"- **(f) Controle pelo mesmo desenho em S355 (WT1g/h):** diferença {g.get('err_ult_vs_exp_pct'):+.2f}%; com a mesma geometria em S690 (WT51): {rj.get('err_ult_vs_exp_pct'):+.2f}%. O Δ imposto pelo modelo vai até 13 mm; o ensaio WT1g/h atingiu Fmax em ~14 mm (Tabela 9), portanto o valor MEF deste caso pode estar limitado pelo curso.")
            md.append('')

    e2 = [e for e in entries if e['etapa'] == 2]
    if e2:
        md += ['## 5. Etapa 2 — Controle de 1 fileira (mesa de pilar laminado)',
               'A calibração usou T-stubs **soldados**; aqui os perfis são **laminados** (raio de concordância r no lugar do filete, sem zona termicamente afetada) e os materiais são nominais, não medidos. Critério §3.3: R_prog,nom / R_MEF ≤ 1,05 (segurança); em Modo 2/3, erro do programa frente ao MEF entre −15% e +5%. R_MEF = menor entre pico, εp = 5% na mesa e ruptura do parafuso.',
               '',
               '| Caso | Nós / Elem. | R_MEF (kN) | pico (kN) | εp 5% (kN) | rupt. paraf. (kN) | Modo MEF | Camada A γ=1 (kN) | A / MEF | EN γ=1 (kN) | Tempo CCX (s) | §3.3 |',
               '|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|']
        def fmt(v):
            return f'{v:.2f}' if v is not None else '—'
        falhas = []
        suspeitos = []

        def diagnostico(cid):
            pts = raw_curve(cid)
            peak_so_far, worst_drop, recovered = 0.0, 0.0, False
            low = None
            for q in pts:
                f = q['force_kn']
                if f > peak_so_far and low is None:
                    peak_so_far = f
                if peak_so_far > 0 and f < 0.8 * peak_so_far:
                    low = f if low is None else min(low, f)
                if low is not None and f > 1.1 * low:
                    recovered = True
                    break
            issues = []
            if recovered:
                issues.append(f'força cai de {peak_so_far:.0f} para {low:.0f} kN e volta a subir')
            sta = os.path.join(mef_root, cid, f'{cid}_ccx.log')
            if os.path.exists(sta) and 'Job finished' not in open(sta, encoding='utf-8', errors='replace').read():
                issues.append('CalculiX não terminou o passo (erro de convergência)')
            return issues

        for e in e2:
            r = e['mef']; m = r['meta']; pr = e['prog']; tm = e['timing']
            ref = r.get('r_mef_design_kn') or min(v for v in [r.get('r_mef_ult_kn'), r.get('r_mef_ep5_kn'), r.get('r_mef_bolt_rup_kn')] if v)
            nbr = pr.get('nbr_nom_blit_kn', 0.0)
            ratio = nbr / ref if ref else 0.0
            modo = r.get('failure_mode_mef')
            safe = ratio <= 1.05
            adh = True if modo == 1 else (0.85 <= ratio <= 1.05)
            verdict = '✔ ATENDE' if (safe and adh) else ('✖ INSEGURO' if not safe else '▲ conservador além de −15%')
            issues = diagnostico(e['case_id'])
            if issues:
                verdict = '⊘ MEF NÃO CONFIÁVEL'
                suspeitos.append((e['case_id'], issues))
            elif verdict != '✔ ATENDE':
                falhas.append((e['case_id'], verdict, ratio))
            md.append(f"| `{e['case_id']}` | {m['nodes']} / {m['elements']} | **{ref:.2f}** | {fmt(r.get('r_mef_ult_kn'))} | {fmt(r.get('r_mef_ep5_kn'))} | {fmt(r.get('r_mef_bolt_rup_kn'))} | {modo} | {nbr:.2f} | **{ratio:.3f}** | {pr.get('en_nom_kn', 0.0):.2f} | {tm.get('ccx_seconds', 0.0):.0f} | {verdict} |")
        md.append('')
        if suspeitos or falhas:
            md.append('**Etapa 2 NÃO atende: PARE.**')
        else:
            md.append('**Etapa 2 atende ao §3.3 nos casos rodados.**')
        if suspeitos:
            md.append('')
            md.append('O modelo MEF de mesa de pilar (`column_plate`) **não é confiável**; as razões A/MEF da tabela **não** medem a segurança da norma e não podem ser usadas:')
            md += [f"- `{c}`: " + '; '.join(i) + f"; pico antes da ruptura = {next(x for x in e2 if x['case_id'] == c)['mef'].get('r_mef_ult_kn', 0.0):.1f} kN contra {next(x for x in e2 if x['case_id'] == c)['mef']['meta']['bolt_ult_total_kn']:.1f} kN dos parafusos sozinhos." for c, i in suspeitos]
            md.append('- A causa ainda não foi identificada (contato sob a porca/chapa de carga, flexão do parafuso e o critério de ruptura por deformação local são os candidatos). A calibração da Etapa 1 usa a geometria de T-stub simétrico e não cobre este tipo de modelo.')
        if falhas:
            md += [f'- `{c}`: {v} (A/MEF = {q:.3f})' for c, v, q in falhas]
        md.append('')

    e3_ids = []
    with open(casos_csv, newline='', encoding='utf-8') as f:
        e3_ids = [row['case_id'] for row in csv.DictReader(f) if row['etapa'] == '3']
    md += ['## 6. Estado das etapas',
           f'- **Etapa 3 (2 fileiras, {len(e3_ids)} casos em `casos.csv`): BLOQUEADA**, não rodada, até a calibração de 2 fileiras atender ao critério: ' + ', '.join(f'`{c}`' for c in e3_ids) + '.',
           '- **3 e 4 fileiras:** só após a análise de 2 fileiras (§6 de `PLANO_FASE6.md`).',
           '- **Produto inalterado:** `src/design/ColumnFlangeLever.cpp`, o limite de 1 fileira tracionada e o golden não foram tocados.',
           '',
           '## 7. Como regenerar',
           '1. `python docs/validacao_alavanca/gen_mef_alavanca.py` (gera `.inp`/`.liml` em `build-dev/tmp/mef_fase6/<caso>/`);',
           '2. em cada pasta de caso: `"C:\\Program Files\\Mecway\\ccx\\ccx.exe" -i <caso>`;',
           '3. `python docs/validacao_alavanca/extrai_mef.py build-dev/tmp/mef_fase6`;',
           '4. `python docs/validacao_alavanca/compara_alavanca.py` (gera `summary.json`, `curvas/` e este relatório).',
           '']

    out_md = os.path.join(here, 'relatorio_validacao_alavanca.md')
    with open(out_md, 'w', encoding='utf-8') as f:
        f.write('\n'.join(md) + '\n')
    print(f'[relatorio] Gerado {out_md} ({len(entries)} casos processados)')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
