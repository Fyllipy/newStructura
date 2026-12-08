#pragma once

#include "design/Connections.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

/// Utilitarios internos dos modulos de ligacao (formatacao do memorial e verificacoes comuns).
namespace Structura::Design::Connections::detail {

constexpr double kPi = 3.14159265358979323846;
constexpr double kSteelDensity = 7850.0;   // kg/m3
constexpr double kModulusE = 200000.0;     // MPa

template <class... Args>
inline std::string fmtn(const char *format, Args... args)
{
    char buffer[512];
    std::snprintf(buffer, sizeof buffer, format, args...);
    return buffer;
}

/// Verificacao do tipo demanda/resistencia em kN (entradas em N).
inline Check ratioN(const std::string &name, const std::string &clause, double demandN, double resistanceN)
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = demandN / 1000.0;
    c.resistance = resistanceN / 1000.0;
    c.unit = "kN";
    return c;
}

/// Verificacao do tipo demanda/resistencia em kN.m (entradas em N.mm).
inline Check ratioNmm(const std::string &name, const std::string &clause, double demandNmm, double resistanceNmm)
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = demandNmm / 1e6;
    c.resistance = resistanceNmm / 1e6;
    c.unit = "kN*m";
    return c;
}

inline Check ratioMPa(const std::string &name, const std::string &clause, double demandMPa, double resistanceMPa)
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = demandMPa;
    c.resistance = resistanceMPa;
    c.unit = "MPa";
    return c;
}

/// Regra de valor minimo: `adopted` >= `minimum` (mm).
inline Check minimumRule(const std::string &name, const std::string &clause, double adopted, double minimum, const char *unit = "mm")
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = adopted;
    c.resistance = minimum;
    c.unit = unit;
    c.minimumRule = true;
    return c;
}

/// Faixa de validade com limite superior: valor <= limite (razao 0 enquanto atendida).
inline Check rangeMax(const std::string &name, const std::string &clause, double value, double limit, const char *unit = "-")
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = value;
    c.resistance = limit;
    c.unit = unit;
    c.rangeRule = true;
    return c;
}

/// Faixa de validade com limite inferior: valor >= limite (razao 0 enquanto atendida).
inline Check rangeMin(const std::string &name, const std::string &clause, double value, double limit, const char *unit = "-")
{
    Check c = rangeMax(name, clause, value, limit, unit);
    c.rangeLower = true;
    return c;
}

/// Adimensional (interacao): demand <= 1.
inline Check dimensionless(const std::string &name, const std::string &clause, double value)
{
    Check c;
    c.name = name;
    c.clause = clause;
    c.demand = value;
    c.resistance = 1.0;
    c.unit = "-";
    return c;
}

/// NBR 8800:2024, 6.5.6: a resistencia ao colapso por rasgamento e a soma das resistencias ao cisalhamento de "uma ou mais linhas de falha" e a tracao em um segmento
/// perpendicular: Rr,d = min[(0,60 fu Anv + Cts fu Ant) ; (0,60 fy Agv + Cts fu Ant)] / ga2. Cts = 1,0 quando a tensao de tracao na area liquida e uniforme (Figura 16-b:
/// o plano de tracao cruza uma unica linha de parafusos) e 0,5 quando e nao uniforme (Figura 16-c: mais de uma linha). O modelo so conhece o numero de linhas que o plano de
/// tracao cruza; quando cruza mais de uma, adota-se o valor conservador 0,5 e a ficha diz isso.
struct BlockShearResult {
    double rd {0.0};
    double agv {0.0}, anv {0.0}, ant {0.0};
    double cts {1.0};
    std::string path;                    ///< caminho que governa
    std::vector<std::string> pathLines;  ///< todos os caminhos verificados (para a ficha)
};

inline BlockShearResult blockShearRd(double t, double fy, double fu, double shearLength, double shearHoles, double tensionLength, double tensionHoles, double holeWidth,
                                     double ga2, double cts)
{
    BlockShearResult r;
    r.cts = cts;
    r.agv = t * shearLength;
    r.anv = t * std::max(0.0, shearLength - shearHoles * holeWidth);
    r.ant = t * std::max(0.0, tensionLength - tensionHoles * holeWidth);
    const double a = (0.6 * fu * r.anv + cts * fu * r.ant) / ga2;
    const double b = (0.6 * fy * r.agv + cts * fu * r.ant) / ga2;
    r.rd = std::min(a, b);
    // comprimento LIQUIDO <= 0 (os furos consomem o plano): geometria impossivel => resistencia indefinida (NAO VERIFICAVEL). Comprimento de tracao 0 SEM furos e legitimo.
    if (shearLength - shearHoles * holeWidth <= 0.0 || (tensionHoles > 0.0 && tensionLength - tensionHoles * holeWidth <= 0.0)) {
        r.rd = kInvalidResistance;
    }
    return r;
}

/// Caminho de uma linha de parafusos (plano de tracao cruza uma linha: Cts = 1,0).
inline BlockShearResult blockShearSingleLine(double t, double fy, double fu, double shearLength, double shearHoles, double tensionLength, double holeWidth, double ga2)
{
    BlockShearResult r = blockShearRd(t, fy, fu, shearLength, shearHoles, tensionLength, 0.5, holeWidth, ga2, 1.0);
    r.path = "uma linha de parafusos";
    return r;
}

/// Todos os caminhos de um grupo de `columns` linhas paralelas ao plano de cisalhamento (cada linha com `shearHoles` furos no plano): o bloco que envolve as k linhas mais
/// proximas da borda livre, k = 1..columns (tracao = borda + (k - 1) bitola; k - 0,5 furos). Adota o MENOR; Cts = 1,0 para k = 1 e 0,5 para k > 1.
inline BlockShearResult blockShearColumns(double t, double fy, double fu, double shearLength, double shearHoles, double edge, double gauge, int columns, double holeWidth, double ga2,
                                          double shearPlanes = 1.0)
{
    BlockShearResult best;
    best.rd = kInvalidResistance;
    bool any = false;
    const int n = std::max(1, columns);
    for (int k = 1; k <= n; ++k) {
        BlockShearResult c = blockShearRd(t, fy, fu, shearPlanes * shearLength, shearPlanes * shearHoles, edge + (k - 1) * gauge, k - 0.5, holeWidth, ga2, k == 1 ? 1.0 : 0.5);
        c.path = k == 1 ? "uma linha de parafusos (a mais proxima da borda)" : std::to_string(k) + " linhas de parafusos (as mais proximas da borda)";
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s: Cts = %.1f, Rr,Rd = %.2f kN", c.path.c_str(), c.cts, c.rd / 1000.0);
        best.pathLines.push_back(c.rd < 0.0 ? c.path + ": geometria impossivel" : std::string(buf));
        if (c.rd >= 0.0 && (!any || c.rd < best.rd)) {
            const auto lines = best.pathLines;
            best = c;
            best.pathLines = lines;
            any = true;
        }
    }
    if (!any) {
        best.rd = kInvalidResistance;
    }
    return best;
}

/// Elemento com bordas livres dos dois lados do grupo (mesa, alma de T, chapa de no): `lines` linhas de parafusos, `edge` = linha extrema ate a borda livre. Caminhos, todos
/// comparados com a forca TOTAL porque envolvem todos os parafusos; adota-se o menor:
///   - duas faces: bloco central (dois planos de cisalhamento e tracao entre as linhas externas). Com tracao entre linhas, Cts = 0,5 (ver MAPA_LIBERACAO, rodada Y:
///     a Figura 16-b admite outra leitura, decisao do dono); sem tracao (uma linha), Cts nao atua;
///   - 2 linhas: as duas faixas de borda rasgando juntas (Figura 16-a, terceiro desenho), cada plano de tracao com uma linha, Cts = 1,0;
///   - 1 linha: o bloco entre a linha e a borda mais proxima (Figura 16-a), Cts = 1,0.
/// Com mais de 2 linhas as faixas de borda conteriam so parte dos parafusos e nao sao verificadas.
inline BlockShearResult blockShearTwoSided(double t, double fy, double fu, double shearLength, double shearHoles, double betweenLines, double betweenHoles, double holeWidth,
                                           double ga2, double edge, int lines)
{
    BlockShearResult best = blockShearRd(t, fy, fu, 2.0 * shearLength, 2.0 * shearHoles, betweenLines, betweenHoles, holeWidth, ga2, betweenHoles > 0.0 ? 0.5 : 1.0);
    best.path = "duas faces (cisalhamento nas duas linhas externas, tracao entre elas)";
    auto line = [](const BlockShearResult &r) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%s: Cts = %.1f, Rr,Rd = %.2f kN", r.path.c_str(), r.cts, r.rd / 1000.0);
        return r.rd < 0.0 ? r.path + ": geometria impossivel" : std::string(buf);
    };
    std::vector<std::string> checked {line(best)};
    if (edge > 0.0 && (lines == 1 || lines == 2)) {
        BlockShearResult other = lines == 2
            ? blockShearRd(t, fy, fu, 2.0 * shearLength, 2.0 * shearHoles, 2.0 * edge, 1.0, holeWidth, ga2, 1.0)
            : blockShearRd(t, fy, fu, shearLength, shearHoles, edge, 0.5, holeWidth, ga2, 1.0);
        other.path = lines == 2 ? "duas faixas de borda (cada linha ate a borda livre, rasgando juntas)" : "uma linha de parafusos ate a borda mais proxima";
        checked.push_back(line(other));
        if (best.rd >= 0.0 && other.rd >= 0.0 && other.rd < best.rd) {
            best = other;
        }
    }
    best.pathLines = checked;
    return best;
}

/// Linhas da ficha: caminho que governa, todos os caminhos e o Cts adotado com o motivo.
inline void describeBlockShear(std::vector<std::string> &lines, const BlockShearResult &r)
{
    char buf[260];
    std::snprintf(buf, sizeof buf, "Caminho que governa: %s", r.path.c_str());
    lines.push_back(buf);
    for (const auto &l : r.pathLines) {
        lines.push_back("  caminho verificado - " + l);
    }
    std::snprintf(buf, sizeof buf, "Cts adotado = %.1f (%s)", r.cts,
                  r.cts >= 1.0 ? "o plano de tracao cruza uma unica linha de parafusos: tensao uniforme, NBR 8800:2024, 6.5.6, Figura 16-b"
                               : "o plano de tracao cruza mais de uma linha de parafusos: tensao nao uniforme, valor conservador, NBR 8800:2024, 6.5.6, Figura 16-c");
    lines.push_back(buf);
}

/// Resistencia que depende de uma area LIQUIDA: area liquida <= 0 (os furos consomem a secao; inclui o zero exato, que daria resistencia 0 e passaria com demanda 0)
/// e geometria impossivel => resistencia indefinida (NAO VERIFICAVEL), nunca zero nem reprovacao.
inline double netAreaRd(double netArea, double rd)
{
    return netArea <= 0.0 ? kInvalidResistance : rd;
}

/// Coeficiente de reducao por flambagem (8800:2024, 5.3.3) para o indice de esbeltez reduzido lambda0.
inline double chiCompression(double lambda0)
{
    return lambda0 <= 1.5 ? std::pow(0.658, lambda0 * lambda0) : 0.877 / (lambda0 * lambda0);
}

inline double plateMass(double lengthMm, double widthMm, double thicknessMm)
{
    return lengthMm * widthMm * thicknessMm * 1e-9 * kSteelDensity;
}

/// Acrescenta as verificacoes de `from` cujo nome comeca por `prefix` (ou todas se vazio), com sufixo no nome.
inline void appendChecks(std::vector<Check> &to, const std::vector<Check> &from, const std::string &prefix, const std::string &suffix)
{
    for (Check c : from) {
        if (prefix.empty() || c.name.rfind(prefix, 0) == 0) {
            c.name += suffix;
            to.push_back(std::move(c));
        }
    }
}

} // namespace Structura::Design::Connections::detail
