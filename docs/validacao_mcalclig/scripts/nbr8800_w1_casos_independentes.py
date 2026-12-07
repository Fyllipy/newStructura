#!/usr/bin/env python3
"""Rodada W1: calculo INDEPENDENTE pela NBR 8800:2024 dos casos em que o produto ficou contra a seguranca no V3.

Escrito a partir do TEXTO da norma (normas/NBR 8800 2024), sem ler o codigo do produto. Dados de entrada: so o que o exemplo publicado imprime
(JRC 2015 item 2.1.8; SCI P398 exemplo D.1, folhas 2, 5, 6, 10 e 11; CBFEM, cap. 5.6). Tudo em N e mm; saida em kN.

Itens da NBR 8800:2024 usados
  5.2.4.1-a   largura de furo na area liquida = dimensao maxima do furo (Tabela 14) + 2,0 mm
  Tabela 14   furo-padrao para M20 = 22 mm
  5.2.5-c     Ct = 1 - ec/lc (barra aberta ligada por parafusos)            (o texto NAO limita Ct a 0,9)
  6.3.3.2     Fv,Rd = 0,45 Ab fub / ga2 por plano (rosca no plano de corte, parafuso alta resistencia ou comum)
  6.3.3.3-a   Fc,Rd = 1,2 lf t fu / ga2 <= 2,4 db t fu / ga2   (deformacao no furo em servico e limitacao de projeto)
              Fc,Rd = 1,5 lf t fu / ga2 <= 3,0 db t fu / ga2   (nao e limitacao)         lf = distancia entre a borda do furo e a borda do furo vizinho ou a borda livre
  6.5.5       Rd = min( 0,60 Agv fy / ga1 ; 0,60 Anv fu / ga2 )
  6.5.6       Rr,d = min( (0,60 fu Anv + Cts fu Ant) ; (0,60 fy Agv + Cts fu Ant) ) / ga2     Cts = 1,0 (tensao uniforme, Fig. 16-b) ou 0,5 (Fig. 16-c)
  Tabela 3    combinacoes normais: ga1 = 1,10; ga2 = 1,35
"""

GA1, GA2 = 1.10, 1.35


def hole_net(dh):          # 5.2.4.1-a
    return dh + 2.0


def fv_rd(db, fub):        # 6.3.3.2 (a), rosca no plano
    return 0.45 * (3.141592653589793 * db * db / 4.0) * fub / GA2


def fc_rd(db, t, fu, lf, service_limit=True):   # 6.3.3.3-a
    k1, k2 = (1.2, 2.4) if service_limit else (1.5, 3.0)
    return min(k1 * lf * t * fu, k2 * db * t * fu) / GA2


def block(t, fy, fu, shear_len, shear_holes, tension_len, tension_holes, dh, cts=1.0):   # 6.5.6
    h = hole_net(dh)
    agv = t * shear_len
    anv = t * (shear_len - shear_holes * h)
    ant = t * (tension_len - tension_holes * h)
    a = (0.60 * fu * anv + cts * fu * ant) / GA2
    b = (0.60 * fy * agv + cts * fu * ant) / GA2
    return min(a, b), (agv, anv, ant, a, b)


def kn(x):
    return x / 1000.0


rows = []

# ---------------------------------------------------------------------------------------------------------------------------------
# Caso 1: JRC 2.1.8, contato do parafuso extremo na chapa de no (publicado 98,9 kN; EN: 2,5 ab k1 d t fu / gM2 = 2,5 x 0,606 x 20 x 8 x 510 / 1,25)
# Dados impressos: M20 6.8 (fub 600), furo d0 = 22, chapa t = 8 mm S355 fu = 510, e1 = 40, p1 = 70.
# ---------------------------------------------------------------------------------------------------------------------------------
db, dh, t, fu, e1, p1 = 20.0, 22.0, 8.0, 510.0, 40.0, 70.0
lf_end = e1 - dh / 2.0
lf_in = p1 - dh
r_end_1 = kn(fc_rd(db, t, fu, lf_end, True))
r_end_2 = kn(fc_rd(db, t, fu, lf_end, False))
r_in_1 = kn(fc_rd(db, t, fu, lf_in, True))
print("== Caso 1: JRC 2.1.8, contato")
print(f"  lf extremo = {lf_end:.1f} mm; lf interno = {lf_in:.1f} mm")
print(f"  6.3.3.3-a (1,2/2,4): extremo {r_end_1:.2f} kN; interno {r_in_1:.2f} kN")
print(f"  6.3.3.3-a (1,5/3,0): extremo {r_end_2:.2f} kN")
print(f"  cisalhamento do parafuso (2 planos, 6.3.3.2): {2 * kn(fv_rd(db, 600.0)):.2f} kN (publicado EN 141,1)")
rows.append(("JRC 2.1.8 contato, parafuso extremo", 98.9, r_end_1))
rows.append(("JRC 2.1.8 cisalhamento do parafuso (2 planos)", 141.1, 2 * kn(fv_rd(db, 600.0))))

# ---------------------------------------------------------------------------------------------------------------------------------
# Caso 2: P398 D.1, talas de alma em cisalhamento (publicado 850 kN = hwp t fy / (1,27 raiz(3) gM0) x 2 placas; liquida 1180; bloco 1040)
# Dados impressos: 2 talas 340 x 10 mm S275 (fy 275, fu 410), 3 furos M20 (d0 = 22) em uma coluna de 3 parafusos com p = 120, e1 = 50, e2 = 50, p2 = 85.
# ---------------------------------------------------------------------------------------------------------------------------------
t, h, fy, fu, n, dh = 10.0, 340.0, 275.0, 410.0, 3, 22.0
agv = 2 * t * h
anv = 2 * t * (h - n * hole_net(dh))
y = kn(0.60 * agv * fy / GA1)
r = kn(0.60 * anv * fu / GA2)
print("== Caso 2a: P398 D.1, cisalhamento das talas de alma (6.5.5)")
print(f"  Agv = {agv:.0f} mm2; Anv = {anv:.0f} mm2 (furo liquido {hole_net(dh):.0f} mm)")
print(f"  escoamento 0,60 Agv fy/ga1 = {y:.2f} kN; ruptura 0,60 Anv fu/ga2 = {r:.2f} kN; Rd = {min(y, r):.2f} kN")
# decomposicao contra a EN (valores impressos: bruta 850 com o fator 1,27 e gM0 = 1,0; liquida 1180 com gM2 = 1,1)
en_gross = kn(agv * fy / (1.27 * 3 ** 0.5 * 1.0))
en_net = kn(2 * t * (h - n * dh) * fu / (3 ** 0.5 * 1.1))
print(f"  EN: bruta {en_gross:.1f} kN (com 1,27), liquida {en_net:.1f} kN (gM2 1,1, furo 22)")
print(f"  razao NBR-liquida / EN-liquida = {r / en_net:.3f} = (0,60/0,5774 = {0.6 / (1 / 3 ** 0.5):.3f}) x (1,1/1,35 = {1.1 / 1.35:.3f}) x (Anv {anv:.0f}/{2 * t * (h - n * dh):.0f} = {anv / (2 * t * (h - n * dh)):.3f})")
print(f"  razao NBR-bruta / EN-bruta(com 1,27) = {y / en_gross:.3f}")
rows.append(("P398 D.1 cisalhamento das talas de alma", 850.0, min(y, r)))

# ---------------------------------------------------------------------------------------------------------------------------------
# Caso 2b: P398 D.1, bloco de cisalhamento das talas de alma (publicado 1040 kN, uma coluna de parafusos; EN: fu Ant/gM2 + fy Anv/(raiz 3 gM0))
# ---------------------------------------------------------------------------------------------------------------------------------
shear_len = h - 50.0          # 290 mm: e1 = 50 ate a ultima linha do grupo, como o P398 (Anv = t (h - e1 - (n1 - 0,5) d0))
print("== Caso 2b: P398 D.1, bloco de cisalhamento das talas de alma (6.5.6)")
# (i) bloco do P398: uma linha de parafusos (a coluna externa), tracao e2 = 50 ate a borda, 0,5 furo
rd1, d1 = block(2 * t, fy, fu, shear_len, n - 0.5, 50.0, 0.5, dh)
print(f"  (i) uma coluna (caminho impresso no P398): Agv={d1[0]:.0f} Anv={d1[1]:.0f} Ant={d1[2]:.0f}; (0,6 fu Anv+fu Ant)/ga2={kn(d1[3]):.2f}; (0,6 fy Agv+fu Ant)/ga2={kn(d1[4]):.2f}; Rr,d={kn(rd1):.2f} kN (Cts=1)")
rd1h, _ = block(2 * t, fy, fu, shear_len, n - 0.5, 50.0, 0.5, dh, cts=0.5)
print(f"      com Cts = 0,5: {kn(rd1h):.2f} kN")
# (ii) bloco das duas colunas: cisalhamento na coluna interna, tracao 85 + 50 = 135 mm com 1,5 furo
rd2, d2 = block(2 * t, fy, fu, shear_len, n - 0.5, 85.0 + 50.0, 1.5, dh)
rd2h, d2h = block(2 * t, fy, fu, shear_len, n - 0.5, 85.0 + 50.0, 1.5, dh, cts=0.5)   # X1: o plano de tracao cruza duas linhas: Cts = 0,5 (Figura 16-c)
print(f"  (ii) duas colunas com Cts = 0,5 (6.5.6, Fig. 16-c, adotado pelo produto): Rr,d = {kn(rd2h):.2f} kN")
print(f"  X1: Rd adotado = min(i, ii) = {kn(min(rd1, rd2h)):.2f} kN")
print(f"  (ii) duas colunas (envolvente): Agv={d2[0]:.0f} Anv={d2[1]:.0f} Ant={d2[2]:.0f}; (0,6 fu Anv+fu Ant)/ga2={kn(d2[3]):.2f}; (0,6 fy Agv+fu Ant)/ga2={kn(d2[4]):.2f}; Rr,d={kn(rd2):.2f} kN (Cts=1)")
en_block = kn(2 * (fu * (t * (50.0 - dh / 2)) / 1.1 + fy * (t * (h - 50.0 - (n - 0.5) * dh)) / (3 ** 0.5 * 1.0)))
print(f"  EN (P398, uma coluna): {en_block:.1f} kN  | NBR (i) / EN = {kn(rd1) / en_block:.3f}")
rows.append(("P398 D.1 bloco das talas de alma (uma coluna)", 1040.0, kn(rd1)))
rows.append(("P398 D.1 bloco das talas de alma (duas colunas, Cts = 1,0 - antigo)", 1040.0, kn(rd2)))
rows.append(("P398 D.1 bloco das talas de alma (duas colunas, Cts = 0,5)", 1040.0, kn(rd2h)))
rows.append(("P398 D.1 bloco adotado = menor dos caminhos (X1)", 1040.0, kn(min(rd1, rd2h))))

# ---------------------------------------------------------------------------------------------------------------------------------
# Caso 3: CBFEM 5.6, exemplo de referencia (publicado N_Rd = 527 kN, todos os gama = 1, critico = deformacao plastica da chapa de no)
# Dados impressos (texto e Fig. 5.6.8): aco S235 (fy = 235 MPa pela designacao; fu NAO e impresso: so o escoamento e calculado, sem ruptura),
# chapa P8 450 x 410 x 8, 7 M20 10.9, furo 22, e1 = 45, p1 = 70, p2 = 60; padrao: 3 colunas (x = 0, 70, 140), linhas y = -60, 0, +60;
# colunas 1 e 2 sem o furo central; 7 parafusos. Perfis 2 UPE 200: propriedades NAO impressas -> nada que dependa delas e calculado.
# ---------------------------------------------------------------------------------------------------------------------------------
fy, t = 235.0, 8.0
L = 140.0                                  # primeira a ultima coluna
lw = 120.0 + 2.0 * L * 0.5773502691896257  # largura de Whitmore (30 graus)
lw = min(lw, 410.0)
agw = lw * t
y = kn(agw * fy / GA1)
print("== Caso 3: CBFEM 5.6 (secao de Whitmore da chapa de no)")
print(f"  lw = {lw:.1f} mm; Agw = {agw:.0f} mm2")
print(f"  escoamento Agw fy/ga1 = {y:.2f} kN (x ga1 = {y * GA1:.1f} kN, gama = 1); ruptura nao calculada (fu nao impresso)")
print("  o padrao de 7 parafusos (3 x 3 menos 2) NAO e representavel no produto (so linhas x colunas uniformes): caso nao executado no produto")
rows.append(("CBFEM 5.6 Whitmore, escoamento x ga1 (gama = 1)", 527.0, y * GA1))

print()
print(f"{'caso':58s} {'publicado':>10s} {'NBR indep.':>11s} {'NBR/publ.':>10s}")
for name, pub, nbr in rows:
    print(f"{name:58s} {pub:10.1f} {nbr:11.2f} {100.0 * (nbr / pub - 1.0):+9.1f}%")
