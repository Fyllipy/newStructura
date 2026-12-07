# Segundo caminho INDEPENDENTE do codigo do produto: EN 1993-1-8:2005 Tabela 7.2 (PDF p. 111) para K/N com afastamento, escrito so a partir do texto.
# Entradas: CIDECT DG1 (2008), cap. 11.1. Uso: python en_chs_table72_independente.py
import math
d0, t0, fy0 = 219.1, 7.1, 355.0
d1, t1 = 139.7, 4.5
th = math.atan(2.4 / 3.0)
A1fy1 = math.pi * t1 * (d1 - t1) * 275.0
gam = d0 / (2 * t0)
def n1rd(n, g_over_t0):
    np_ = max(0.0, -n)                       # compressao
    kp = min(1.0, 1 - 0.3 * np_ * (1 + np_)) if np_ > 0 else 1.0
    kg = gam ** 0.2 * (1 + 0.024 * gam ** 1.2 / (1 + math.exp(0.5 * g_over_t0 - 1.33)))
    return kg * kp * fy0 * t0 ** 2 / math.sin(th) * (1.8 + 10.2 * d1 / d0), kg, kp
for name, n, g in [("J2", -0.52, 12.8), ("J3", -0.68, 12.8), ("J2mod", -0.59, 3.0), ("J2modK", -0.24, 3.0)]:
    r, kg, kp = n1rd(n, g)
    print(f"{name}: N1,Rd = {r:.0f} N; kg {kg:.4f}; kp {kp:.4f}; N1,Rd/(A1fy1) = {r / A1fy1:.4f}")
print(f"punch1 = {fy0 / math.sqrt(3) * t0 * math.pi * d1 * (1 + math.sin(th)) / (2 * math.sin(th) ** 2):.0f} N")
