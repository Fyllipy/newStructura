#!/usr/bin/env python3
"""Rodada Y1: colapso por rasgamento (NBR 8800:2024, 6.5.6 e Figura 16) calculado de forma INDEPENDENTE, caso a caso, contra o produto.

Escrito a partir do texto e das figuras da norma (paginas impressas 95 e 96), sem usar nenhuma funcao do produto. Entradas: a geometria de cada ligacao do golden
(valores padrao das tipologias). O valor do PRODUTO e lido de src/tests/golden/numerics.txt. Rodar na raiz do repositorio. N e mm; saida em kN.

  5.2.4.1-a  largura do furo na area liquida = dimensao do furo + 2,0 mm (M20: 22 + 2 = 24 mm)
  6.5.6      Fr,Rd = (0,60 fu Anv + Cts fu Ant)/ga2 <= (0,60 fy Agv + Cts fu Ant)/ga2
  Cts        coluna "indep." usa a regra ADOTADA pelo produto (1,0 se o plano de tracao cruza uma linha; 0,5 se cruza mais de uma).
             Coluna "16-b" = leitura alternativa da Figura 16-b (desenho da direita: chapa de no com DUAS linhas, tracao uniforme entre elas, Cts = 1,0),
             so difere nos blocos centrais sob tracao. Decisao pendente do dono.
"""
import re
import sys

GA2 = 1.35
HOLE = 24.0


def rd(t, fy, fu, lv, nv, lt, nt, cts, planes=1):
    agv = t * planes * lv
    anv = t * planes * (lv - nv * HOLE)
    ant = t * (lt - nt * HOLE) if nt > 0 else t * lt
    return min(0.60 * fu * anv + cts * fu * ant, 0.60 * fy * agv + cts * fu * ant) / GA2 / 1000.0


def column(t, fy, fu, lv, rows, edge, copies=1.0):
    """Uma linha de parafusos ate a borda livre (Figura 16-a, 1o e 2o desenhos; 16-b: Cts = 1,0)."""
    return copies * rd(t, fy, fu, lv, rows - 0.5, edge, 0.5, 1.0)


def columns(t, fy, fu, lv, rows, edge, gauge, lines):
    """Blocos que envolvem as k linhas mais proximas de UMA borda livre (k = 2: Figura 16-c, Cts = 0,5)."""
    return min(rd(t, fy, fu, lv, rows - 0.5, edge + (k - 1) * gauge, k - 0.5, 1.0 if k == 1 else 0.5) for k in range(1, lines + 1))


def central(t, fy, fu, lv, rows, gauge, cts):
    """Bloco central entre duas linhas, dois planos de cisalhamento (Figura 16-a, 4o desenho)."""
    return rd(t, fy, fu, lv, rows - 0.5, gauge, 1.0, cts, planes=2)


def strips(t, fy, fu, lv, rows, edge):
    """As duas faixas de borda rasgando juntas (Figura 16-a, 3o desenho): cada plano de tracao cruza uma linha, Cts = 1,0."""
    return 2.0 * column(t, fy, fu, lv, rows, edge)


def two_lines(t, fy, fu, lv, rows, gauge, edge, cts_central):
    return min(central(t, fy, fu, lv, rows, gauge, cts_central), strips(t, fy, fu, lv, rows, edge))


def one_line_gusset(t, fy, fu, lv, rows, edge):
    """Uma so linha: os dois lados da linha sem tracao, ou o bloco da linha ate a borda mais proxima (todos os parafusos dentro)."""
    two_planes = rd(t, fy, fu, lv, rows - 0.5, 0.0, 0.0, 1.0, planes=2)
    return min(two_planes, column(t, fy, fu, lv, rows, edge))


def golden(tipo, name):
    section = None
    for line in open("src/tests/golden/numerics.txt", encoding="utf-8"):
        if line.startswith("### "):
            section = line
        elif line.startswith("chk " + name + " | ") and section and re.search(r"tipo %s campos" % tipo, section):
            return float(line.split("|")[2].split()[1])
    sys.exit("nao achei no golden: tipo %s %s" % (tipo, name))


# (rotulo, tipo, nome no golden, indep. regra adotada, leitura 16-b)
W = (250.0, 400.0)    # chapas
B = (345.0, 450.0)    # perfil
CASES = [
    ("T-stub, alma do T", 143, "T: rasgamento da alma (bloco de cisalhamento)",
     two_lines(12.5, *W, 110.0, 2, 60.0, 52.5, 0.5), two_lines(12.5, *W, 110.0, 2, 60.0, 52.5, 1.0)),
    ("T-stub, mesa da viga", 143, "Mesa da viga: rasgamento nos parafusos do T",
     two_lines(9.7, *B, 110.0, 2, 60.0, 52.5, 0.5), two_lines(9.7, *B, 110.0, 2, 60.0, 52.5, 1.0)),
    ("Emenda, mesa", 136, "Mesa da viga: cisalhamento de bloco",
     two_lines(9.7, *B, 180.0, 3, 82.5, 41.25, 0.5), two_lines(9.7, *B, 180.0, 3, 82.5, 41.25, 1.0)),
    ("Emenda, talas de alma (2)", 136, "Talas de alma: cisalhamento de bloco", column(2 * 6.3, *W, 175.0, 3, 40.0), None),
    ("Emenda U, tala de alma (1)", 131, "Talas de alma: cisalhamento de bloco", column(6.3, *W, 175.0, 3, 40.0), None),
    ("Chapa simples, chapa", 0, "Chapa - rasgamento (cisalhamento de bloco)", column(9.5, *W, 175.0, 3, 35.0), None),
    ("Chapa simples, alma", 0, "Alma da viga - rasgamento", column(5.8, *B, 175.0, 3, 48.0), None),
    ("Cantoneiras, aba", 152, "Cantoneira - rasgamento (aba da alma)", column(9.5, *W, 175.0, 3, 50.0), None),
    ("Cantoneiras, alma", 152, "Alma da viga - rasgamento", column(5.8, *B, 175.0, 3, 35.0), None),
    ("Gusset, diagonal", 2, "Diagonal: cisalhamento de bloco", column(9.7, *B, 175.0, 3, 30.0), None),
    ("Gusset, chapa de no (1 linha)", 2, "Chapa: cisalhamento de bloco", one_line_gusset(9.5, *W, 175.0, 3, 40.0), None),
    ("Tala simples (alma do pilar)", 103, "Tala - rasgamento (cisalhamento de bloco)", column(9.5, *W, 175.0, 3, 35.0), None),
    ("Dupla tala, alma", 114, "Alma da viga - rasgamento", column(5.8, *B, 205.3, 3, 48.0), None),
    ("Dupla tala, cada tala", 114, "Tala (cada) - rasgamento", column(8.0, *W, 175.0, 3, 35.0), None),
    ("Chapa de extremidade flexivel", 108, "Chapa: rasgamento (bloco de cisalhamento) em cada coluna de parafusos", column(9.5, *W, 175.0, 3, 35.0), None),
    ("Emenda por chapas de topo (2 col.)", 135, "Chapa de extremidade - rasgamento", column(22.4, *W, 35.0, 1, 43.0, copies=2.0), None),
    ("Emenda com cobrejuntas, barra", 132, "Barra: rasgamento (cisalhamento de bloco)", column(9.7, *B, 155.0, 3, 82.5), None),
]

print(f"{'caso':36s} {'indep.':>9s} {'produto':>9s} {'prod/ind':>9s} {'ok(0,5%)':>9s} {'16-b':>9s}")
bad = 0
for label, tipo, name, ind, alt in CASES:
    prod = golden(tipo, name)
    ratio = prod / ind
    ok = abs(ratio - 1.0) <= 0.005
    bad += not ok
    print(f"{label:36s} {ind:9.2f} {prod:9.2f} {ratio:9.4f} {'sim' if ok else 'NAO':>9s} {'' if alt is None else f'{alt:9.2f}':>9s}")

print()
print("Vereditos (solicitante / resistencia):")
for label, demand, tipo, name in [("T-stub, alma do T", 429.6003996, 143, "T: rasgamento da alma (bloco de cisalhamento)"),
                                  ("T-stub, mesa da viga", 429.6003996, 143, "Mesa da viga: rasgamento nos parafusos do T"),
                                  ("Emenda, mesa", 419.198358784, 136, "Mesa da viga: cisalhamento de bloco")]:
    c = next(x for x in CASES if x[1] == tipo and x[2] == name)
    print(f"  {label:24s} regra adotada {demand / c[3]:.3f}   leitura 16-b {demand / c[4]:.3f}")

# Casos dos testes de unidade (caminhos que faltavam; Y1(c))
print()
print("Valores usados nos testes (kN):")
print(f"  gusset 1 linha (t 9,5; e 40):              {one_line_gusset(9.5, *W, 175.0, 3, 40.0):8.2f}")
print(f"  faixas de borda, mesa P398 D.1:            {two_lines(12.7, 275.0, 410.0, 220.0, 3, 120.0, 34.95, 0.5):8.2f}  (central {central(12.7, 275.0, 410.0, 220.0, 3, 120.0, 0.5):.2f})")
print(f"  faixas de borda, alma do T (b 150, g 100): {two_lines(12.5, *W, 110.0, 2, 100.0, 25.0, 0.5):8.2f}  (central {central(12.5, *W, 110.0, 2, 100.0, 0.5):.2f})")
print(f"  faixas de borda, mesa sob o T (bf 150):    {two_lines(9.7, *B, 110.0, 2, 100.0, 25.0, 0.5):8.2f}  (central {central(9.7, *B, 110.0, 2, 100.0, 0.5):.2f})")
print(f"  tala 2 colunas (e 100, g 60):              {columns(9.5, *W, 175.0, 3, 100.0, 60.0, 2):8.2f}  (1 coluna {column(9.5, *W, 175.0, 3, 100.0):.2f})")
print(f"  alma 2 colunas (lh 100, g 60):             {columns(5.8, *B, 205.3, 3, 100.0, 60.0, 2):8.2f}  (1 coluna {column(5.8, *B, 205.3, 3, 100.0):.2f})")
print()
print(f"casos fora de 0,5 %: {bad}")
