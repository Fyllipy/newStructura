# Segundo caminho (independente do C++) para a Tabela 2 da ABNT NBR 16239:2013, escrito a partir do texto da pagina renderizada (PDF p. 36, impressa p. 26).
# Ressalva: o codigo e este script saem da MESMA leitura da pagina; a independencia e de implementacao, nao de fonte.
# Uso: python nbr16239_tabela2_independente.py caminho/do/nbr.csv   (CSV gerado por STRUCTURA_NBR16239_EVIDENCE do TestTubularNbr16239)
import csv, math, sys

GA1 = 1.10
D0 = 219.1
FY0 = 355.0

def nbr(kind, t0, d1, t1, th, g):
    beta = d1 / D0
    gam = D0 / (2 * t0)
    s = math.sin(math.radians(th))
    kp = 1.0
    if kind == "T/Y":
        a = gam ** 0.2 * kp * FY0 * t0 ** 2 / s * (3.08 + 15.62 * beta ** 2) / GA1
    elif kind == "X":
        a = kp * FY0 * t0 ** 2 / s * 5.72 / (1 - 0.81 * beta) / GA1
    else:
        kg = gam ** 0.2 * (1 + 0.024 * gam ** 1.2 / (1 + math.exp(0.5 * g / t0 - 1.33)))
        a = kg * kp * FY0 * t0 ** 2 / s * (1.98 + 11.22 * d1 / D0) / GA1
    d = None
    if d1 <= D0 - 2 * t0:
        d = 0.66 * FY0 * t0 * math.pi * d1 * (1 + s) / (2 * s * s) / GA1
    return (min(a, d) if d else a) / 1e3

worst = 0.0
n = 0
for r in csv.DictReader(open(sys.argv[1], encoding="utf8"), delimiter=";"):
    if r["dentro_6.2.1"] != "dentro":
        continue
    v = nbr(r["tipo"], float(r["t0"]), float(r["d1"]), float(r["t1"]), float(r["theta"]), float(r["g"]))
    ref = float(r["NBR_projeto_kN"])
    dif = abs(v - ref) / ref * 100
    worst = max(worst, dif)
    n += 1
print("casos comparados:", n, "| maior diferenca script x codigo: %.3f %%" % worst)
