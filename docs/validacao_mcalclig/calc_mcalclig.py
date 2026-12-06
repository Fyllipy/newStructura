#!/usr/bin/env python3
"""Calculo INDEPENDENTE pelas formulacoes documentadas do mCalcLIG 6.0 (fora do produto).

Entrada : CASOS_A_RODAR.csv e VERIFICACOES_A_PREENCHER.csv (gerados pelo Structura).
Saida   : <pasta_saida>/CASOS_A_RODAR.csv (copia) e VERIFICACOES_A_PREENCHER.csv com as colunas mcalclig_* preenchidas.

Fonte unica das formulas: docs/MCALCLIG_PLACAS_DE_BASE_E_CHUMBADORES.md e docs/MCALCLIG_FORMULACOES_TODAS_LIGACOES.md.
ESTE SCRIPT NAO EXECUTA O mCalcLIG: aplica as formulas escritas nesses dois documentos. Nenhum codigo do Structura e usado nos calculos;
o Structura so fornece os casos e os numeros dele. Onde o documento nao define uma variavel, a hipotese esta escrita na coluna de observacao.

Uso: python calc_mcalclig.py <pasta_com_os_csv> <pasta_de_saida>
"""
import csv
import math
import re
import shutil
import sys
from pathlib import Path

ES = 205000.0       # MPa (doc, 1.1)
GA1, GA2, GC = 1.10, 1.35, 1.40


# ----------------------------------------------------------------------------------------------------------------- leitura
def read(path):
    with open(path, encoding='utf-8-sig', newline='') as f:
        return list(csv.reader(f, delimiter=';'))


def parse_values(text):
    out = {}
    for part in text.split('|'):
        if '=' in part:
            k, v = part.split('=', 1)
            try:
                out[k] = float(v)
            except ValueError:
                pass
    return out


def parse_geometry(note):
    """geometria derivada gravada pelo gerador (mm): H, B, a, b, s, Hc, Bc"""
    m = re.search(r'H=([\d.]+) x B=([\d.]+)[;,] chumbador a borda a=([\d.]+).*?face externa da mesa b=([\d.]+), espacamento entre chumbadores s=([\d.]+)[;,] bloco de concreto Hc=([\d.]+) x Bc=([\d.]+)', note)
    if not m:
        return None
    H, B, a, b, s, Hc, Bc = map(float, m.groups())
    return dict(H=H, B=B, a=a, b=b, s=s, Hc=Hc, Bc=Bc)


class Case:
    def __init__(self, row):
        self.id = row[0]
        self.type = int(row[1])
        self.grade = row[7]
        self.d, self.bf, self.tw, self.tf, self.fy, self.fu = (float(x) for x in row[8:14])
        self.V, self.N, self.M = float(row[14]), float(row[15]), float(row[16])   # kN, kN (tracao +), kN.m
        self.v = parse_values(row[17])
        self.geo = parse_geometry(row[19]) if len(row) > 19 else None


# ----------------------------------------------------------------------------------------------------------------- ancoragem (2.1)
def anchorage_lb(c):
    phi = c.v['anchorD']
    fyd = c.v['anchorFy'] / 1.15
    fctm = 0.3 * c.v['fck'] ** (2.0 / 3.0)
    fctd = 0.7 * fctm / GC
    eta1 = 1.0 if c.v.get('anchorSurface', 1) != 2 else 2.25
    eta2 = 1.0 if c.v.get('anchorBond', 1) == 1 else 0.7
    eta3 = 1.0 if phi <= 32.0 else (132.0 - phi) / 100.0
    fbd = eta1 * eta2 * eta3 * fctd
    return phi / 4.0 * fyd / fbd


# ----------------------------------------------------------------------------------------------------------------- bases
def sigma_rd_plate(c, method):
    g = c.geo
    A1, A2 = g['H'] * g['B'], g['Hc'] * g['Bc']
    fck = c.v['fck']
    if method == 'rigid':      # modulo 1 e 2 (doc 3.2 etapa 3; 4.2 etapa 1)
        return min(0.70 * fck / (GC * GC) * math.sqrt(A2 / A1), fck)
    # engastada I/H (doc 5.3 item 1): sem A2/A1
    return min(0.70 * fck * math.sqrt(2.0) / 1.35, 0.98 * fck)


def solve_cubic_k(sign, rho, n, mu):
    """k^3 + sign*3 rho k^2 + 6 n mu (1 + sign*rho) k - 6 n mu (1 + sign*rho) = 0, raiz real em (0,1)"""
    c2 = sign * 3.0 * rho
    c1 = 6.0 * n * mu * (1.0 + sign * rho)
    f = lambda k: k ** 3 + c2 * k ** 2 + c1 * k - c1
    lo, hi = 0.0, 1.0
    if f(lo) * f(hi) > 0:
        return None
    for _ in range(200):
        mid = 0.5 * (lo + hi)
        (lo, hi) = (mid, hi) if f(lo) * f(mid) > 0 else (lo, mid)
    return 0.5 * (lo + hi)


def elastic_state(c):
    """Teoria elastica / razao modular (doc 4.2 etapa 2 e 5.3). Retorna dict com fc1, fc0, To, LN, regime."""
    g = c.geo
    H, B, a, b = g['H'], g['B'], g['a'], g['b']
    N = abs(c.N) * 1e3
    M = abs(c.M) * 1e6
    nch = c.v['anchors']
    fck_kgf = c.v['fck'] * 10.0
    Ec = 1560.0 * math.sqrt(fck_kgf / 100.0) * 100.0
    n = 2050000.0 / Ec
    m = H - a
    As = nch / 2.0 * math.pi * c.v['anchorD'] ** 2 / 4.0
    mu = As / (B * m)
    x0 = a + b + c.tf / 2.0
    out = dict(n=n, m=m, mu=mu, x0=x0, To=0.0, LN=None, fc1=0.0, fc0=0.0)
    if c.N <= 0:   # compressao
        rho = (M / N - H / 2.0) / m if N > 0 else 1e9
        if abs(rho - 1.0) < 1e-12:
            rho = 1.00001
        out['rho'] = rho
        if rho <= -1.0 / 3.0:
            Ap, Wp = B * H, B * H ** 2 / 6.0
            out.update(regime='totalmente comprimida', fc1=N / Ap + M / Wp, fc0=N / Ap + M / Wp * (1 - 2 * x0 / H), full=True)
        else:
            k = solve_cubic_k(+1, rho, n, mu)
            LN = k * m
            fc1 = 6 * N * (rho + 1) / (LN * B * (3 - k))
            T = N * (3 * rho + k) / (3 - k)
            out.update(regime='parcialmente comprimida', k=k, LN=LN, fc1=fc1, fc0=fc1 * (1 - x0 / LN), To=max(T, 0.0) / (nch / 2.0), full=False)
    else:          # tracao
        Z = (M / N if N > 0 else 0.0) - H / 2.0 + b
        if Z > 0:
            rho = (M / N + H / 2.0) / m
            k = solve_cubic_k(-1, rho, n, mu)
            LN = k * m
            fc1 = 6 * N * (rho - 1) / (LN * B * (3 - k))
            T = N * (3 * rho - k) / (3 - k)
            out.update(regime='tracao com compressao no concreto', k=k, LN=LN, fc1=fc1, fc0=fc1 * (1 - x0 / LN), To=T / (nch / 2.0), full=False)
        else:
            T = N / 2.0 + M / (H - 2 * a)
            out.update(regime='tracao sem compressao no concreto', To=T / (nch / 2.0), full=False, none_comp=True)
    return out


def logistic(a, num_hi, c1, e1, num_lo, c2, e2):
    return num_hi / (1 + c1 * math.exp(-e1 * a))


def plate_four_sectors(c, st, extended=True):
    """doc 4.2 etapa 3-A (perfis I/H, placa estendida): tp,min em mm."""
    g = c.geo
    B, a, b = g['B'], g['a'], g['b']
    bf, tw, tf, d = c.bf, c.tw, c.tf, c.d
    z = (B - bf) / 2.0
    hw = d - 2 * tf
    fc1, fc0 = st['fc1'], abs(st['fc0'])
    a1 = (a + b) / z
    beta1 = 0.38 / (1 + 31.21 * math.exp(-5.43 * a1)) if a1 <= 1 else 0.40 / (1 + 38.90 * math.exp(-5.60 * a1))
    M01 = beta1 * fc1 * z ** 2
    a2 = (a + b) / bf
    beta2 = 0.093 / (1 + 36.60 * math.exp(-10.22 * a2)) if a2 <= 1 else 0.091 / (1 - 0.25 * math.exp(-2.06 * a2))
    M02 = beta2 * fc1 * bf ** 2
    a3 = (bf - tw) / (2 * hw)
    partial = st['LN'] is not None and st['LN'] <= g['H']
    if not partial:
        if a3 <= 1:
            beta3 = max(0.06 / (1 + 35.87 * math.exp(-5.14 * a3)), 0.05 / (1 + 24.06 * math.exp(-5.73 * a3)))
        else:
            beta3 = max(0.07 / (1 + 15.15 * math.exp(-3.37 * a3)), 0.05 / (1 + 23.34 * math.exp(-5.42 * a3)))
    else:
        beta3 = 0.04 / (1 + 22.40 * math.exp(-5.48 * a3)) if a3 <= 1 else 0.05 / (1 + 7.27 * math.exp(-3.15 * a3))
    M03 = beta3 * fc0 * hw ** 2
    a4 = a3
    beta4 = 0.08 / (1 + 39.46 * math.exp(-6.23 * a4)) if a4 <= 1 else 0.10 / (1 + 18.80 * math.exp(-3.36 * a4))
    M04 = beta4 * fc0 * hw ** 2
    Mo = max(M01, M02, M03, M04)
    fy = c.v['plateFy']
    tp1 = 0.0 if st.get('none_comp') else math.sqrt(16 * Mo / (3 * fy))
    tp2 = 0.0
    if st['To'] > 0:
        Mp = st['To'] * (b + tf / 2.0)
        L = min(2 * b + c.v['anchorD'], g['a'] + b + c.v['anchorD'] / 2.0, g['a'] + g['s'] / 2.0, b + c.v['anchorD'] / 2.0 + g['s'] / 2.0, g['s'])
        tp2 = math.sqrt(16 * Mp / (3 * L * fy))
    return max(tp1, tp2)


def plate_engastada(c, st):
    """doc 5.3 (perfis I/H): tp,min em mm."""
    g = c.geo
    H, a, b, tf = g['H'], g['a'], g['b'], c.tf
    fy = c.v['plateFy']
    tp1 = 0.0
    if st.get('full'):
        l1 = b + a + tf / 2.0
        N, M = abs(c.N) * 1e3, abs(c.M) * 1e6
        Ap, Wp = g['B'] * H, g['B'] * H ** 2 / 6.0
        fc1 = N / Ap + M / Wp
        fc2 = N / Ap + M / Wp * (1 - 2 * l1 / H)
        Mo = (fc2 + 2 * fc1) * l1 ** 2 / 6.0
        tp1 = math.sqrt(16 * Mo / (3 * fy))
    elif st['LN'] is not None:
        l1 = b + a + tf / 2.0
        fc1 = st['fc1']
        fc2 = fc1 * (1 - l1 / st['LN'])
        Mo = (fc2 + 2 * fc1) * l1 ** 2 / 6.0
        tp1 = math.sqrt(16 * Mo / (3 * fy))
    tp2 = 0.0
    if st['To'] > 0:
        Mp = st['To'] * (b + tf / 2.0)
        L = min(2 * b + c.v['anchorD'], g['a'] + b + c.v['anchorD'] / 2.0, g['a'] + g['s'] / 2.0, b + c.v['anchorD'] / 2.0 + g['s'] / 2.0, g['s'])
        tp2 = math.sqrt(16 * Mp / (3 * L * fy))
    return max(tp1, tp2)


KM_TABLE = [(0.0, 0.0), (0.25, 0.332), (0.50, 0.370), (0.75, 0.428), (1.00, 0.509)]


def km(x):
    x = max(0.0, min(1.0, x))
    for (x0, y0), (x1, y1) in zip(KM_TABLE, KM_TABLE[1:]):
        if x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return KM_TABLE[-1][1]


def base_flex(c):
    """modulo 1 (doc 3.2 e 3.3). Retorna dict de resultados."""
    g = c.geo
    H, B = g['H'], g['B']
    fy = c.v['plateFy']
    r = {}
    r['sigRd'] = sigma_rd_plate(c, 'rigid')
    if c.N <= 0:
        fc = abs(c.N) * 1e3 / (H * B)
        mm = (H - 0.95 * c.d) / 2.0
        nn = (B - 0.80 * c.bf) / 2.0
        n0 = math.sqrt(c.d * c.bf) / 4.0
        z = max(mm, nn, n0)
        r['fc'] = fc
        r['tp'] = 1.49 * z * math.sqrt(fc / fy)
    else:
        To = c.N * 1e3 / c.v['anchors']      # hipotese: n do caso (o modulo 1 do mCalcLIG fixa n = 2)
        a_ = c.d - 2 * c.tf
        c_ = g['s'] / 2.0 - c.tw / 2.0       # alma ao centro do furo do chumbador (hipotese: chumbadores a s/2 do eixo da alma)
        Md = To * km(c_ / a_)
        # Mn/gamma = min(Zp, 1,25 W) fy/1,10 por mm de largura, com tp^2: Md <= min(1/4, 1,25/6) tp^2 fy / 1,10
        r['tp'] = math.sqrt(Md * GA1 / (min(0.25, 1.25 / 6.0) * fy))
        r['To_each'] = To
    return r


def anchor_dmin(c, To_n):
    fu = c.v['anchorFub']
    return math.sqrt(4.0 * To_n / (0.75 * math.pi * fu / GA2))


# ----------------------------------------------------------------------------------------------------------------- nervuras (doc 4.2 etapa 4)
def ribs(c, st):
    g = c.geo
    B = g['B']
    x0 = st['x0']
    Hen, ten = c.v['ribH'], c.v['ribT']
    bw = c.v['ribW']
    fc1, fc0 = st['fc1'], st['fc0']
    Len = x0
    R = (fc1 + fc0) / 2.0 * x0 * B / 2.0
    y = (2 * fc1 + fc0) / (3 * (fc1 + fc0)) * x0
    Men2 = R * y
    Wen = ten * Hen ** 2 / 6.0
    fv_rd_force = 0.60 * c.v['plateFy'] * ten * Hen / (1.5 * GA1)   # fv = 1,5 R/(t H) <= 0,6 fy/1,10  =>  R <= 0,6 fy t H /(1,5 1,10)
    Aw = 2 * Hen * bw / math.sqrt(2)
    Ww = Hen ** 2 / 3.0 * bw / math.sqrt(2)
    fr = math.sqrt((R / Aw) ** 2 + (Men2 / Ww) ** 2)
    f_rd = min(0.60 * c.v['plateFy'] * math.sqrt(2) / GA1, 0.60 * c.v['weldFw'] / GA2)
    return dict(R=R, y=y, Men2=Men2, Wen=Wen, VRd=fv_rd_force, MRd=Wen * c.v['plateFy'] / GA1, fr=fr, fRd=f_rd)


# ----------------------------------------------------------------------------------------------------------------- parafusos (doc 2.3 / modulos 4-22)
BOLT_FUB = {'ASTM A325 / F1852': 830.0, 'ASTM A307': 415.0, 'ISO 4.6': 400.0, 'ISO 8.8': 800.0, 'ASTM A490 / F2280': 1040.0, 'ISO 10.9': 1000.0}
HIGH_STRENGTH = ('A325', 'A490', '8.8', '10.9')


def bolt_shear_rd(c):
    db = c.v['db']
    ab = math.pi * db ** 2 / 4.0
    fub = BOLT_FUB[c.grade]
    thread_in = c.v.get('thread', 1.0) == 1.0
    coef = 0.4 if (thread_in or not any(h in c.grade for h in HIGH_STRENGTH)) else 0.5   # doc: 0,40 / 0,50
    return coef * ab * fub / GA2 / 1e3


def bolt_tension_rd(c):
    db = c.v['db']
    return 0.75 * math.pi * db ** 2 / 4.0 * BOLT_FUB[c.grade] / GA2 / 1e3


# ----------------------------------------------------------------------------------------------------------------- preenchimento
def ratio_convention(sol, res, ratio):
    """infere se o Structura usa sol/res ou res/sol"""
    if res and abs(sol / res - ratio) < 1e-3 * max(1, abs(ratio)):
        return 'sol/res'
    if sol and abs(res / sol - ratio) < 1e-3 * max(1, abs(ratio)):
        return 'res/sol'
    return None


def fill(cases, rows):
    out = []
    cache = {}
    for r in rows:
        r = r + [''] * (11 - len(r))
        c = cases.get(r[0])
        name = r[1]
        try:
            sol_s, res_s, rat_s = float(r[4]), float(r[5]), float(r[6])
        except ValueError:
            out.append(r)
            continue
        res = _one(c, name, sol_s, res_s, rat_s, cache)
        if res:
            sol, rs, rat, obs = res
            r[7], r[8], r[9], r[10] = fmt(sol), fmt(rs), fmt(rat), obs.replace(';', ',')
        out.append(r)
    return out


def fmt(x):
    return '' if x is None else repr(round(x, 10))


def _one(c, name, s_sol, s_res, s_rat, cache):
    t = c.type
    conv = ratio_convention(s_sol, s_res, s_rat) or 'sol/res'

    def pack(sol, res, obs, force_conv=None):
        k = force_conv or conv
        rat = (sol / res if res else None) if k == 'sol/res' else (res / sol if sol else None)
        return sol, res, rat, obs

    # ---- bases ---------------------------------------------------------------------------------------------------
    if t in (4, 172, 173) and c.geo:
        key = (c.id, 'base')
        if key not in cache:
            if t == 4:
                cache[key] = base_flex(c)
            else:
                st = elastic_state(c)
                cache[key] = dict(st=st, sigRd=sigma_rd_plate(c, 'rigid' if t == 172 else 'engastada'),
                                  tp=plate_four_sectors(c, st) if t == 172 else plate_engastada(c, st))
        b = cache[key]
        if name.startswith('Ancoragem dos chumbadores por ader'):
            lb = anchorage_lb(c)
            return pack(lb, c.v['anchorEmbed'], 'DIRETA (doc 2.1): lb = phi/4 fyd/fbd, sem o fator alpha, sem As,calc/As,ef e sem o minimo de 25 phi; compara com o comprimento embutido informado. Modulo: ancoragem NBR 6118 de qualquer base.')
        if name.startswith('Placa de base: espessura minima'):
            mod = {4: 'modulo 1 (flexivel, doc 3.2 etapa 4 / 3.3)', 172: 'modulo 2 (rigida, 4 setores, doc 4.2 etapa 3-A)', 173: 'modulo 3 metodo B (elastico, doc 5.3)'}[t]
            hyp = ' Hipotese: chumbadores a s/2 do eixo da alma; n do caso (o modulo 1 usa n=2).' if t == 4 and c.N > 0 else ''
            return pack(b['tp'], c.v['plateT'], 'DIRETA, ' + mod + '. Estado: ' + (b['st']['regime'] if t != 4 else 'compressao uniforme' if c.N <= 0 else 'tracao') + '.' + hyp)
        if name.startswith('Pressao de contato do concreto'):
            if t == 4:
                return pack(b['fc'], b['sigRd'], 'DIRETA (modulo 1, doc 3.2 etapa 3): fc = N/(H B) contra min(0,7 fck/1,96 raiz(A2/A1), fck); o momento do caso e ignorado pelo modulo 1.', 'sol/res')
            st = b['st']
            return pack(st['fc1'], b['sigRd'], 'DIRETA (doc 4.2 etapa 2 / 5.3): fc1 elastico (triangular/trapezoidal) contra sigma_c,Rd do modulo; Structura usa bloco plastico uniforme.', 'sol/res')
        if name.startswith('Chumbador: diametro minimo'):
            if t == 4:
                To = c.N * 1e3 / c.v['anchors']
            else:
                To = b['st']['To']
            return pack(anchor_dmin(c, To), c.v['anchorD'], 'DIRETA (doc 2.3): F_Rd,t = 0,75 Ab fub/1,35 >= To; db,min obtido invertendo F_Rd,t. To = ' + ('N/n do caso (modulo 1 fixa n=2)' if t == 4 else 'T/(n/2) do doc 4.2') + '.')
        if t == 172 and (name.startswith('Nervura:') or name.startswith('Solda nervura - placa')) and c.N <= 0:
            rb = ribs(c, b['st'])
            if name.startswith('Nervura: cisalhamento'):
                return pack(rb['R'] / 1e3, rb['VRd'] / 1e3, 'DIRETA (doc 4.2 etapa 4 item 5): R_en = (fc1+fc0)/2 x0 B/2 por enrijecedor; fv = 1,5 R/(t H) <= 0,6 fy/1,10 (fator 1,5 do documento).')
            if name.startswith('Nervura: flexao'):
                return pack(rb['Men2'] / 1e6, rb['MRd'] / 1e6, 'DIRETA (doc 4.2 etapa 4 item 4): M_en2 = R_en y_en; W = t H^2/6; fen2 <= fy/1,10.')
            if name.startswith('Solda nervura - placa'):
                return pack(rb['fr'], rb['fRd'], 'APROXIMADA (doc 4.2 etapa 4 item 6): fr = raiz((R/Aw)^2+(M/Ww)^2) <= min(0,6 fy raiz2/1,10; 0,6 fw/1,35); o documento nao separa solda na mesa e na placa.')
        return None
    # ---- parafusos -----------------------------------------------------------------------------------------------
    if t in (0, 1, 152, 3, 131, 136, 148, 7, 147, 135) and 'db' in c.v and c.grade in BOLT_FUB:
        if name.startswith('Cisalhamento do parafuso'):
            return pack(s_sol, bolt_shear_rd(c), 'DIRETA (doc 2.3 / modulos 6, 9, 16, 17): F_v,Rd = 0,40 (rosca no plano) ou 0,50 Ab fub/1,35 por plano; solicitante do Structura mantido (esta linha compara so a resistencia).')
        if name == 'Parafusos tracionados':
            return pack(s_sol, bolt_tension_rd(c), 'DIRETA (doc 2.3 / modulo 18): F_t,Rd = 0,75 Ab fub/1,35; solicitante do Structura mantido (a alavanca e tratada de modo diferente: ver tp,min).')
    return None


def main():
    src, dst = Path(sys.argv[1]), Path(sys.argv[2])
    dst.mkdir(parents=True, exist_ok=True)
    case_rows = read(src / 'CASOS_A_RODAR.csv')
    cases = {r[0]: Case(r) for r in case_rows[1:] if r}
    rows = read(src / 'VERIFICACOES_A_PREENCHER.csv')
    filled = fill(cases, rows[1:])
    shutil.copy(src / 'CASOS_A_RODAR.csv', dst / 'CASOS_A_RODAR.csv')
    with open(dst / 'VERIFICACOES_A_PREENCHER.csv', 'w', encoding='utf-8-sig', newline='') as f:
        w = csv.writer(f, delimiter=';', lineterminator='\n')
        w.writerow(rows[0])
        w.writerows(filled)
    n = sum(1 for r in filled if r[8])
    print(f'{len(filled)} verificacoes; {n} com resultado calculado pelas formulas do mCalcLIG')


if __name__ == '__main__':
    main()
