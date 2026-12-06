#pragma once

#include "design/ShearConnections.h"

#include <vector>

namespace Structura::Design::Connections {

/// Disposicoes construtivas dos chumbadores (ABNT NBR 8800:2024, Tabela 18), aco ASTM A36.
struct AnchorDetail {
    double db {0.0};          ///< diametro (mm)
    const char *inches {""};
    double a1 {0.0};          ///< chumbador - borda da placa (mm)
    double a2 {0.0};          ///< entre chumbadores (mm)
    double a3 {0.0};
    double h1 {0.0};          ///< comprimento de ancoragem
    double h2 {0.0};
    double r1 {0.0};
    double r2 {0.0};
    double holeDiameter {0.0};
    double washerThickness {0.0};
    double washerSize {0.0};
    double en {0.0};          ///< distancia do chumbador a borda do bloco (mm)
    double fckMin {0.0};      ///< MPa
    double blockMin {0.0};    ///< Nb,min (mm)
};
const std::vector<AnchorDetail> &anchorTable();
const AnchorDetail &anchorFor(double db);   ///< linha da tabela de diametro mais proximo (>= db, ou o maior)

/// Base de pilar de perfil I/H em bloco de concreto com chumbadores externos as mesas (base tipo 1, ABNT NBR 8800:2024, 6.7).
struct BasePlateInput {
    // pilar
    double d {300.0};
    double bf {150.0};
    double tw {6.0};
    double tf {10.0};
    SteelProps column;
    // chumbadores
    double anchorDiameter {25.0};
    int anchors {4};               ///< 4 a 8
    double anchorFub {400.0};
    // placa
    double plateThickness {25.0};
    SteelProps plate;
    // concreto e argamassa
    double fck {25.0};             ///< MPa
    double gammaC {1.4};
    double blockN {0.0};           ///< mm; 0 = minimo da Tabela 18
    double blockB {0.0};
    double frictionCoefficient {0.45};
    // ancoragem dos chumbadores por aderencia (NBR 6118:2023, 9.4.2). Nada e presumido: 0 = nao informado => a verificacao e NAO VERIFICAVEL por dados ausentes
    double anchorEmbed {0.0};      ///< comprimento embutido disponivel (mm)
    int anchorHook {0};            ///< 0 = nao informado; 1 = reta (alpha = 1,0); 2 = gancho com cobrimento >= 3 phi no plano normal ao do gancho (alpha = 0,7)
    int anchorBond {0};            ///< 0 = nao informado; 1 = boa aderencia (eta2 = 1,0); 2 = ma aderencia (eta2 = 0,7) - 9.3.1
    int anchorSurface {0};         ///< 0 = nao informado; 1 = CA-25 (eta1 = 1,00); 2 = CA-50 (2,25); 3 = CA-60 (1,00) - Tabela 8.2
    double anchorFy {0.0};         ///< fyk do chumbador (MPa); fyd = fyk/1,15 (Tabela 12.1, combinacoes normais)
    // solda pilar-placa
    double weldLeg {6.0};
    double weldFw {485.0};
    // nervuras de enrijecimento (base rigida com chapa de enrijecimento / base engastada); 0 = sem
    int ribs {0};                  ///< numero de nervuras (ao longo da largura da placa)
    double ribThickness {12.5};
    double ribHeight {150.0};      ///< altura sobre a placa (mm)
    double ribLength {100.0};      ///< comprimento a partir da mesa do pilar (mm)
    double ribWeldLeg {6.0};
    // esforcos de calculo
    double axial {0.0};            ///< N (+ tracao, - compressao)
    double moment {0.0};           ///< N.mm (eixo de maior inercia)
    double shear {0.0};            ///< N
    double gammaA1 {1.10};
    double gammaA2 {1.35};
    double gammaW2 {1.35};
};

struct BasePlateGeometry {
    double lx {0.0};   ///< dimensao da placa na direcao do momento (mm)
    double ly {0.0};
    double a {0.0};    ///< eixo da placa - linha de chumbadores (mm)
    double m {0.0}, n {0.0}, n0 {0.0};
    double blockN {0.0}, blockB {0.0};
    double sigmaCRd {0.0};   ///< MPa (6.6.5)
    std::string caseName;    ///< C1, C2, C3, T1, T2 ou T3
};
BasePlateGeometry basePlateGeometry(const BasePlateInput &input);

/// Espessura minima da placa sob pressao uniforme (NBR 8800:2024, 6.7.2.2 a): tp,min = lmax raiz(2 sigma / fyd), fyd = fy / gammaA1. Mesma conta usada por checkBasePlate.
[[nodiscard]] double basePlateMinThicknessUniform(double lmax, double sigma, double fyd);
/// Tensao resistente do concreto sob a placa (NBR 8800:2024, 6.6.5 / 6.7): min(0,85 fck/gammaC raiz(A2/A1), 1,7 fck/gammaC). `sqrtA2OverA1` ja inclui o limite A2/A1 >= 1.
[[nodiscard]] double basePlateBearingStrength(double fck, double gammaC, double sqrtA2OverA1);

/// Placa retangular b x a (a = dimensao ao longo das bordas de comprimento b... ver abaixo) sob pressao uniforme q, com as bordas x = 0, x = b e y = 0
/// simplesmente apoiadas e a borda y = a livre (`farEdgeFree`) ou simplesmente apoiada: solucao de Levy da placa de Kirchhoff (nu = 0,3).
/// Devolve o maior momento fletor por unidade de largura, |M| / (q b^2), na placa inteira. Usada nas nervuras das bases de pilar: b = espacamento
/// das nervuras, a = comprimento das nervuras a partir da mesa do pilar (borda y = 0), borda y = a livre.
double plateMomentCoefficient(double aOverB, bool farEdgeFree, double nu = 0.3);

/// Ancoragem por aderencia do chumbador (NBR 6118:2023): fbd = eta1 eta2 eta3 fctd (9.3.2.1); lb = phi fyd/(4 fbd) >= 25 phi (9.4.2.4);
/// lb,nec = alpha lb As,calc/As,ef >= lb,min = max(0,3 lb ; 10 phi ; 100 mm) (9.4.2.5); fctd = 0,7 fct,m/gamac (8.2.5). `ftSd` = tracao de calculo por chumbador (N).
struct AnchorageBondResult {
    bool complete {false};          ///< todos os dados informados
    std::vector<std::string> missing;
    double fctd {0}, eta1 {0}, eta2 {0}, eta3 {0}, fbd {0}, fyd {0};
    double lb {0}, lbMin {0}, alpha {0}, asCalc {0}, asEf {0}, lbNec {0};   ///< mm e mm2
};
AnchorageBondResult anchorageByBond(const BasePlateInput &input, double ftSd);
Check anchorageBondCheck(const BasePlateInput &input, double ftSd);
extern const char *const kAnchorageBondCheckName;

std::vector<Check> checkBasePlate(const BasePlateInput &input);
std::vector<Part> partsBasePlate(const BasePlateInput &input);

struct BasePlateProposal {
    bool found {false};
    BasePlateInput input;
    double maxRatio {0.0};
};
BasePlateProposal proposeBasePlate(BasePlateInput base);

} // namespace Structura::Design::Connections
