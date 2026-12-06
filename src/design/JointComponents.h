#pragma once

// MODELO FISICO DA LIGACAO pelo metodo dos componentes (EN 1993-1-8:2005, 6.2 resistencia e 6.3 rigidez).
//
// O mesmo conjunto de dados (geometria, acos, parafusos) alimenta, em uma unica passada: a rigidez de cada componente (ki), a resistencia de
// cada componente (F,Rd), a distribuicao de forcas por fileira (6.2.7.2), o momento resistente Mj,Rd, a rigidez inicial Sj,ini e a curva
// momento-rotacao (6.3.1). Nada aqui depende de interface nem do solver global.
//
// O MODELO ESTRUTURAL EQUIVALENTE (liberacao, mola rotacional, rotula bilinear) e DERIVADO do modelo fisico por `deriveEquivalent`: a idealizacao
// nunca altera o modelo fisico nem os resultados mecanicos.
//
// Implementado: (1) mesas da viga soldadas ao pilar (6.2.7.1, Fig. 6.1); (2) chapa de extremidade parafusada com fileiras tracionadas (6.2.7.2).
// Unidades: N, mm, MPa. Os coeficientes ki tem unidade de comprimento (mm).
// Validado contra exemplos publicados (ver docs/AUDITORIA_LIGACOES.md e TestJointClassification).

#include "design/JointClassification.h"

#include <string>
#include <vector>

namespace Structura::Design::JointComponents {

constexpr double kPsiWeldedAndEndPlate = 2.7;   ///< EN 1993-1-8, Tabela 6.8 (soldada e chapa de extremidade parafusada)

/// Fileira de parafusos tracionada (2 parafusos), ja com os comprimentos efetivos dos T-stubs da mesa do pilar e da chapa de extremidade.
struct BoltRow {
    int row {1};                   ///< 1 = fileira mais afastada do centro de compressao
    double h {0.0};                ///< do centro de compressao ao eixo da fileira (mm)
    // mesa do pilar (T-stub, Tabela 6.4/6.5)
    double mColumn {0.0};
    double eColumn {0.0};
    double leffColumnCircular {0.0};
    double leffColumnNonCircular {0.0};
    // chapa de extremidade (T-stub, Tabela 6.6)
    double mPlate {0.0};
    double ePlate {0.0};
    double leffPlateCircular {0.0};
    double leffPlateNonCircular {0.0};
    [[nodiscard]] double leffColumn() const;   ///< menor dos comprimentos efetivos da fileira isolada (rigidez: k3 e k4)
    [[nodiscard]] double leffPlate() const;    ///< idem para a chapa (k5)
};

struct ModelInput {
    enum Kind { WeldedFlanges = 0, ExtendedEndPlate = 1 };
    int kind {WeldedFlanges};
    double youngModulus {210000.0};   ///< MPa

    // viga (perfil I/H)
    double beamDepth {300.0};
    double beamBf {150.0};
    double beamTf {10.7};
    double beamTw {7.1};
    double beamFy {250.0};
    double beamPlasticModulus {0.0};  ///< Wpl (mm3); 0 = aproximacao sem raios de concordancia

    // pilar (perfil I/H laminado)
    double colDepth {260.0};
    double colBf {146.0};
    double colTf {12.7};
    double colTw {7.6};
    double colRadius {10.0};
    double colFy {250.0};
    double colArea {0.0};             ///< A do pilar (mm2); 0 = calculada das dimensoes (com raios de concordancia)

    // mesas soldadas ao pilar / solda mesa-chapa
    double flangeThroat {0.0};        ///< garganta ap do filete da mesa (mm); 0 = solda de penetracao total (conservador)

    // chapa de extremidade
    double plateWidth {160.0};
    double plateThickness {19.0};
    double plateFy {250.0};
    double weldLeg {8.0};             ///< perna do filete mesa-chapa (mm): m da chapa desconta 0,8 x perna
    double gauge {90.0};              ///< w: entre as colunas de parafusos (mm)
    int tensionRows {2};              ///< fileiras (de 2 parafusos) na extensao tracionada da chapa
    double firstRow {40.0};           ///< face externa da mesa da viga ao eixo da 1a fileira (mm)
    double pitch {70.0};              ///< entre fileiras (mm)
    double edgeVertical {35.0};       ///< ultima fileira a borda da chapa (mm)
    double plateBelowFlange {200.0};  ///< comprimento da chapa abaixo da mesa comprimida (mm): limita a dispersao sp (6.2.6.2)
    /// INCREMENTO 5: EMENDA DE VIGA com duas chapas de extremidade parafusadas (EN 1993-1-8, 6.2.7.2(10): resistencia pelo mesmo metodo "omitindo os itens relativos ao pilar";
    /// Tabela 6.10 e 6.3.3.1(5): keq baseado em k5 de CADA chapa e em k10). Exige kind = ExtendedEndPlate; os dados do pilar e beta sao IGNORADOS (nao ha pilar) e as duas
    /// chapas sao iguais (mesma espessura e aco). Falso (padrao) = ligacao viga-pilar, comportamento anterior inalterado.
    bool beamSplice {false};
    std::vector<BoltRow> rows;        ///< se nao vazio, substitui as fileiras derivadas da geometria acima (validacao e tipologias futuras)

    // parafusos
    double boltDiameter {20.0};
    double boltStressArea {245.0};    ///< As (mm2)
    double boltTensionResistance {0.0};   ///< Ft,Rd de UM parafuso (N); 0 = 0,9 fub As / 1,25 com fub = 800 MPa
    double washerThickness {4.0};     ///< mm, sob a cabeca e sob a porca
    double boltHeadHeight {0.0};      ///< 0 = 0,7 db
    double boltNutHeight {0.0};       ///< 0 = 0,8 db

    // no
    double beta {1.0};                ///< parametro de transformacao (EN 1993-1-8, 5.3(7)): 1 = viga de um lado; 0 = momentos iguais dos dois lados; 2 = opostos
    bool webStiffened {false};        ///< enrijecedores horizontais alinhados com as mesas da viga: k2, k3 e Fc,wc, Ft,wc deixam de limitar
    double doublerThickness {0.0};    ///< chapa de reforco da alma do painel (mm)
    double gammaYield {1.10};         ///< gamma_M0 / gamma_a1 (NBR 8800: 1,10)
    double columnAxialStressRatio {0.0};   ///< sigma_com,Ed / fy,wc do pilar: > 0,7 reduz Fc,wc (kwc, 6.2.6.2(2))
};

/// Um coeficiente de rigidez ki (mm) e a resistencia do componente, com a memoria do calculo.
struct Component {
    std::string name;
    std::string symbol;               ///< "k1", "k4", ...
    std::string clause;               ///< item da EN 1993-1-8
    int row {0};                      ///< 0 = componente do no; r >= 1 = fileira de parafusos
    double k {0.0};                   ///< mm
    bool infinite {false};            ///< nao contribui para a flexibilidade (rigido)
    double resistance {-1.0};         ///< F,Rd (N); < 0 = componente sem resistencia propria no modelo
    std::string failureMode;          ///< modo de ruptura governante (T-stub)
    std::vector<std::string> lines;
};

struct RowResult {
    int row {0};
    double h {0.0};
    double keff {0.0};                ///< 1 / soma(1/ki) da fileira (mm)
    double leffColumn {0.0};
    double leffPlate {0.0};
    double individual {-1.0};         ///< Ft,r,Rd como fileira isolada (N)
    std::string governingComponent;
    double effective {0.0};           ///< Ftr,Rd apos a distribuicao (N)
    std::string limitedBy;            ///< "" | componente que reduziu a fileira
    // F,Rd de cada componente da fileira isolada (N); < 0 = nao limita ou nao se aplica
    double ftColumnFlange {-1.0};     ///< Ft,fc,Rd (T-stub da mesa do pilar)
    double ftPlate {-1.0};            ///< Ft,ep,Rd (T-stub da chapa de extremidade)
    double ftColumnWeb {-1.0};        ///< Ft,wc,Rd
    double ftBeamWeb {-1.0};          ///< Ft,wb,Rd (sem coeficiente de rigidez proprio)
    double boltPair {-1.0};           ///< 2 Ft,Rd dos parafusos da fileira
};

struct Resistance {
    bool ok {false};
    std::string error;
    double panelShear {0.0};          ///< Vwp,Rd / beta (N)
    double columnWebCompression {0.0};   ///< Fc,wc,Rd (N)
    double beamFlangeCompression {0.0};  ///< Fc,fb,Rd (N)
    double cap {0.0};                 ///< menor dos tres, limite do somatorio das forcas de tracao (N)
    std::string capComponent;
    std::vector<RowResult> rows;   ///< resistencia por fileira (chapa de extremidade)
    double columnWebTension {-1.0};   ///< Ft,wc,Rd da ligacao soldada (N); < 0 = nao limita
    double momentResistance {0.0};    ///< Mj,Rd (N.mm)
    double momentResistanceKnm() const { return momentResistance * 1.0e-6; }
    std::vector<std::string> lines;
};

struct StiffnessResult {
    bool ok {false};
    std::string error;
    std::vector<Component> components;
    std::vector<RowResult> rows;
    double leverArm {0.0};            ///< z (mm)
    double kEquivalent {0.0};         ///< keq (mm)
    double initialStiffness {0.0};    ///< Sj,ini (N.mm/rad)
    [[nodiscard]] double initialStiffnessKnm() const { return initialStiffness * 1.0e-6; }   ///< kN.m/rad
    std::vector<std::string> lines;   ///< memoria completa
};

/// Rigidez inicial (EN 1993-1-8, 6.3): coeficientes ki, fileiras, keq, zeq e Sj,ini.
[[nodiscard]] StiffnessResult computeStiffness(const ModelInput &input);
/// Resistencia (EN 1993-1-8, 6.2): T-stubs, almas, painel, distribuicao por fileira (6.2.7.2) e Mj,Rd. Usa as MESMAS fileiras da rigidez.
[[nodiscard]] Resistance computeResistance(const ModelInput &input);
// ---------------------------------------------------------------------------------------------------------------- bases de pilar (so rigidez)
// Componentes da EN 1993-1-8:2005, Tabela 6.11, e montagem da Tabela 6.12 (6.3.4). Unidades: N, mm; rigidez em N.mm/rad. Metodo complementar: a resistencia
// das ligacoes segue a NBR 8800:2024. NENHUMA tipologia de base usa estas funcoes para mostrar rigidez ao usuario ate a validacao ser aceita.

/// k13, concreto (e graute) comprimido sob a placa: Ec raiz(beff leff) / (1,275 E).
[[nodiscard]] double k13ConcreteCompression(double concreteModulus, double beff, double leff, double steelModulus);
/// k15, placa de base em flexao na tracao (uma fileira): 0,85 leff tp^3/m^3 com alavanca, 0,425 sem.
[[nodiscard]] double k15BasePlateBending(double leff, double plateThickness, double m, bool prying);
/// k16, chumbadores tracionados (uma fileira): 1,6 As/Lb com alavanca, 2,0 sem.
[[nodiscard]] double k16AnchorTension(double stressArea, double elongationLength, bool prying);
/// Lb do chumbador: 8 d + graute + placa + arruela + metade da altura da porca.
[[nodiscard]] double anchorElongationLength(double diameter, double grout, double plateThickness, double washer, double nutHeight);
/// Ha efeito de alavanca se Lb <= 8,8 m^3 As / (leff tp^3).
[[nodiscard]] bool anchorPryingDevelops(double elongationLength, double m, double stressArea, double leff, double plateThickness);

struct BaseStiffnessInput {
    double steelModulus {210000.0};
    double kTensionLeft {0.0}, kTensionRight {0.0};           ///< 1/kT = 1/k15 + 1/k16 (mm)
    double kCompressionLeft {0.0}, kCompressionRight {0.0};   ///< kC = k13 (mm)
    double zTensionLeft {0.0}, zTensionRight {0.0};           ///< do eixo do pilar ate a linha de chumbadores (mm)
    double zCompressionLeft {0.0}, zCompressionRight {0.0};   ///< do eixo do pilar ate o centro da mesa (mm)
    double axial {0.0};      ///< N (+ TRACAO, como na EN)
    double moment {0.0};     ///< N.mm (+ horario: traciona o lado esquerdo)
    double mu {1.0};         ///< razao Sj,ini/Sj (6.3.1(6)); 1 = rigidez inicial
};
struct BaseStiffness {
    bool ok {false};
    double stiffness {0.0};       ///< Sj (N.mm/rad)
    double leverArm {0.0};        ///< z (mm)
    double eccentricity {0.0};    ///< e = M/N com o sinal da EN (mm); 0 quando N = 0
    double ek {0.0};              ///< excentricidade de rigidez ek (mm)
    char leftSide {'T'}, rightSide {'C'};   ///< T = tracionado, C = comprimido
};
[[nodiscard]] BaseStiffness baseRotationalStiffness(const BaseStiffnessInput &input);

/// m da fileira de chumbadores fora da mesa (Figura 6.10): distancia a face da mesa menos 0,8 vez a perna do filete.
[[nodiscard]] double baseAnchorRowM(double distanceToFlangeFace, double weldLeg);
/// leff da fileira fora da mesa (Tabela 6.6), dois chumbadores: `mx` acima, `ex` borda alem da fileira, `e` borda lateral, `w` entre chumbadores, `bp` largura da placa.
[[nodiscard]] double baseAnchorRowEffectiveLength(double mx, double ex, double e, double w, double bp);

/// Base sem tracao nos chumbadores (Tabela 6.12, os dois lados comprimidos): so o concreto comprimido (k13, Tabela 6.11) e o braco entre as mesas.
/// c = 1,25 tp (Tabela 6.11, nota 1); sem valor presumido: dado ausente devolve MissingData.
struct BaseCompressionInput {
    double columnDepth {0.0}, flangeWidth {0.0}, flangeThickness {0.0};   ///< pilar (mm)
    double plateThickness {0.0};
    double plateLength {0.0};        ///< dimensao da placa no plano do momento (mm)
    double plateWidth {0.0};         ///< dimensao da placa paralela as mesas (mm)
    double concreteModulus {0.0};    ///< Ec (MPa)
    double steelModulus {0.0};       ///< E (MPa)
    double axial {0.0};              ///< N (N), + TRACAO como na EN
    double moment {0.0};             ///< M (N.mm)
};
enum class BaseStatus { Ok, MissingData, AnchorTension };
struct BaseCompressionResult {
    BaseStatus status {BaseStatus::MissingData};
    double stiffness {0.0};          ///< Sj,ini (N.mm/rad); 0 fora do dominio ou sem dados
    double beff {0.0}, leff {0.0}, k13 {0.0}, leverArm {0.0}, eccentricity {0.0};
    std::vector<std::string> missing;
};
[[nodiscard]] BaseCompressionResult baseStiffnessWithoutAnchorTension(const BaseCompressionInput &input);

// ---------------------------------------------------------------------------------------------------------------- bases: resistencia (DESLIGADO)
// EN 1993-1-8:2005, 6.2.5 (T-stub), 6.2.6.9 (concreto sob a mesa), 6.2.8.3 e Tabela 6.7 (Mj,Rd). Nada aqui e chamado pelo produto: serve ao teste de validacao
// (TestMechanicalDirections) e fica pronto para uma eventual liberacao do dominio COM tracao nos chumbadores (decisao do usuario). Unidades: N, mm, MPa.

/// Modos do T-stub tracionado da placa de base (Tabela 6.2): 1 = plastificacao completa da placa, 12 = modo 1-2 sem alavanca, 2 = placa + chumbador, 3 = chumbador.
struct BaseTensionTStub {
    bool ok {false};
    double resistance {0.0};   ///< FT,Rd (N), uma linha de chumbadores
    int mode {0};
    bool prying {false};
    double n {0.0};            ///< min(e, 1,25 m)
};
/// `anchorTension` = Ft,Rd de UM chumbador; `stressArea` = As de UM chumbador. Com alavanca (Lb <= Lb* = 8,8 m^3 As nb / (Sleff,1 tp^3), EN Tabela 6.2 com AC2):
/// min(modo 1, modo 2, modo 3); sem alavanca: min(modo 1-2 = 2 Mpl/m, modo 3). Mpl = 0,25 leff tp^2 fy / gammaM0.
/// `rowsForPrying` = nb, OBRIGATORIO e sem valor padrao. A EN define nb como "numero de fileiras de parafusos (com 2 parafusos por fileira)": 2 chumbadores -> 1;
/// 4 -> 2; 3 chumbadores em linha -> 1,5 (leitura literal). A leitura nb = numero de chumbadores (3) reproduz o Oliveira, mas o texto da EN nao a confirma.
/// O chamador declara qual leitura usa; os testes registram as duas.
[[nodiscard]] BaseTensionTStub baseTensionTStubResistance(double leff, double plateThickness, double fy, double m, double edge, double anchorTension, int anchorsPerRow,
                                                          double elongationLength, double stressArea, double gammaM0, double rowsForPrying);
/// Concreto sob a mesa (6.2.6.9, equacao 6.5): c = tp raiz(fy / (3 fjd gammaM0)); beff = tf + 2c; leff = min(bf + 2c, largura da placa); FC,Rd = beff leff fjd.
struct BaseCompressionTStub {
    bool ok {false};
    double c {0.0}, beff {0.0}, leff {0.0}, resistance {0.0};
};
[[nodiscard]] BaseCompressionTStub baseCompressionTStubResistance(double fjd, double plateThickness, double fy, double flangeThickness, double flangeWidth, double plateWidth,
                                                                  double gammaM0);
/// Mj,Rd da Tabela 6.7, lado esquerdo tracionado e direito comprimido, z = zT,l + zC,r. Cobre N = 0 (e infinito: min(FT,l, FC,r) z) e os trechos e > zT,l ou e < -zC,r:
/// min( FT,l z / (zC,r/e + 1), -FC,r z / (zT,l/e - 1) ). Fora disso devolve ok = false (as outras linhas da tabela NAO foram implementadas).
struct BaseMomentResistance {
    bool ok {false};
    double moment {0.0};   ///< N.mm
    double leverArm {0.0};
};
[[nodiscard]] BaseMomentResistance baseMomentResistanceTensionCompression(double ftLeft, double fcRight, double zTensionLeft, double zCompressionRight, double axial, double moment);

/// Mj,Rd da Tabela 6.7 (esquerdo tracionado FT, direito comprimido FC) em funcao do ESFORCO AXIAL (+ tracao): Mj,Rd = min(FT z - N zC ; FC z + N zT), z = zT + zC.
/// Equivale a `baseMomentResistanceTensionCompression` resolvida para o momento com N dado. `tensionGoverns`: o ramo de FT e o menor. `compressionForce`: C no estado
/// resistente (FT - N se a tracao governa; FC se o concreto governa). ok = false fora do dominio (C <= 0, ou seja, sem compressao no lado direito).
struct BaseMomentAtAxial {
    bool ok {false};
    bool tensionGoverns {false};
    double moment {0.0};            ///< N.mm
    double compressionForce {0.0};  ///< N
    double tensionForce {0.0};      ///< N
};
[[nodiscard]] BaseMomentAtAxial baseMomentResistanceAtAxial(double ftLeft, double fcRight, double zTensionLeft, double zCompressionRight, double axial);

/// Modulo de elasticidade do concreto pela NBR 6118:2023, 8.2.8 (sem ensaio): Eci = alphaE 5600 raiz(fck) para fck <= 50 MPa e
/// Eci = 21,5e3 alphaE (fck/10 + 1,25)^(1/3) acima; Ecs = alphaI Eci, alphaI = 0,8 + 0,2 fck/80 <= 1,0. O Ecs (secante) e o que a norma manda usar na avaliacao do
/// comportamento de um elemento ou secao. alphaE nao e presumido: 1,2 basalto e diabasio; 1,0 granito e gnaisse; 0,9 calcario; 0,7 arenito.
struct ConcreteModulus {
    bool ok {false};
    double fck {0.0}, alphaE {0.0}, alphaI {0.0};
    double eci {0.0}, ecs {0.0};   ///< MPa
};
[[nodiscard]] ConcreteModulus concreteModulusNbr6118(double fckMPa, double alphaE);
/// alphaE do agregado: 1 = granito/gnaisse, 2 = basalto/diabasio, 3 = calcario, 4 = arenito; 0 (nao informado) ou fora da lista devolve 0 (nunca presumido).
[[nodiscard]] double aggregateAlphaE(int aggregate);
[[nodiscard]] const char *aggregateName(int aggregate);

/// Classificacao de base de pilar pela rigidez, EN 1993-1-8:2005, 5.2.2.5(2): "pode ser classificada como rigida" se (5.2a) lambda0 <= 0,5; (5.2b)
/// Sj,ini >= 7 (2 lambda0 - 1) E Ic/Lc para 0,5 < lambda0 < 3,93; (5.2c) Sj,ini >= 48 E Ic/Lc para lambda0 >= 3,93 - todas "em porticos em que o sistema de
/// contraventamento reduz o deslocamento horizontal em pelo menos 80 % e onde os efeitos da deformacao podem ser desprezados"; "caso contrario" (5.2d)
/// Sj,ini >= 30 E Ic/Lc. lambda0 e a esbeltez relativa do pilar com as duas extremidades articuladas (L/i dividido por pi raiz(E/fy)). A EN nao da limite de
/// rigidez para base "rotulada". bracing: 1 = contraventada (declaracao do no), 2 = nao contraventada, 0 = nao declarada.
struct ColumnBaseClassInput {
    double sjIni {0.0};            ///< N.mm/rad
    double columnLength {0.0};     ///< Lc (mm), do modelo
    double inertia {0.0};          ///< Ic (mm4), do modelo
    double area {0.0};             ///< Ac (mm2), do modelo (raio de giracao)
    double fy {0.0};               ///< MPa, do aco do pilar
    double steelModulus {0.0};     ///< MPa
    int bracing {0};
};
enum class ColumnBaseClass { Rigid, NotRigid, Undetermined };
struct ColumnBaseClassResult {
    ColumnBaseClass kind {ColumnBaseClass::Undetermined};
    double lambda0 {0.0};          ///< esbeltez relativa (so com contraventamento declarado)
    double required {0.0};         ///< limite de Sj,ini (N.mm/rad); 0 em (5.2a), onde nao ha exigencia de rigidez
    std::string clause;            ///< "5.2a", "5.2b", "5.2c" ou "5.2d"
    std::vector<std::string> missing;   ///< o que falta para concluir
};
[[nodiscard]] ColumnBaseClassResult classifyColumnBase(const ColumnBaseClassInput &input);

/// Preenche `Component::resistance` com o F,Rd que `computeResistance` calculou para cada componente (nao recalcula nada; infinito fica sem valor).
void assignComponentResistances(std::vector<Component> &components, const Resistance &resistance);
/// Fileiras derivadas da geometria da chapa (todas na extensao tracionada), a partir de `input`.
[[nodiscard]] std::vector<BoltRow> deriveExtensionRows(const ModelInput &input);

/// Metricas da curva momento-rotacao da EN (6.3.1) em kN.m e rad.
struct CurveMetrics {
    double initialStiffness {0.0};        ///< Sj,ini (kN.m/rad)
    double momentResistance {0.0};        ///< Mj,Rd (kN.m)
    double onsetOfNonlinearity {0.0};     ///< 2/3 Mj,Rd: inicio da perda de rigidez (kN.m)
    double rotationAtOnset {0.0};         ///< rad
    double rotationAtResistance {0.0};    ///< rad (fim do dominio de validade do modelo)
    double secantAtResistance {0.0};      ///< M/theta em Mj,Rd (kN.m/rad)
    double tangentAtResistance {0.0};     ///< dM/dtheta em Mj,Rd (kN.m/rad)
    double momentAtHalfStiffness {0.0};   ///< M em que a secante cai a Sj,ini/2 (kN.m)
    double rotationAtHalfStiffness {0.0}; ///< rad
};
[[nodiscard]] CurveMetrics curveMetrics(double sIniKnm, double mjRdKnm, double psi = kPsiWeldedAndEndPlate);
/// Rigidezes secante e tangente em um momento M (kN.m): secante = M/theta; tangente = dM/dtheta.
[[nodiscard]] double secantStiffnessAt(double m, double sIniKnm, double mjRdKnm, double psi = kPsiWeldedAndEndPlate);
[[nodiscard]] double tangentStiffnessAt(double m, double sIniKnm, double mjRdKnm, double psi = kPsiWeldedAndEndPlate);

/// Curva momento-rotacao da EN 1993-1-8 (6.3.1): theta = M/Sj,ini para M <= 2/3 Mj,Rd e theta = M/Sj,ini * (1,5 M/Mj,Rd)^psi acima,
/// ate Mj,Rd (capacidade de rotacao nao calculada). `sIniKnm` em kN.m/rad, `mjRdKnm` em kN.m.
[[nodiscard]] std::vector<Structura::Design::JointClass::CurvePoint> momentRotationCurve(double sIniKnm, double mjRdKnm, double psi = kPsiWeldedAndEndPlate, int points = 40);

/// MODELO ESTRUTURAL EQUIVALENTE derivado do modelo fisico (para o solver global). Nao altera o modelo fisico.
struct EquivalentModel {
    enum Kind { Pinned = 0, SemiRigidLinear = 1, Rigid = 2, SemiRigidBilinear = 3 };
    int kind {Rigid};
    double stiffness {0.0};       ///< kN.m/rad: mola linear (SemiRigidLinear) ou rigidez elastica da rotula (SemiRigidBilinear)
    double yieldMoment {0.0};     ///< kN.m: inicio da plastificacao da rotula bilinear (2/3 Mj,Rd)
    double hardeningRatio {0.0};  ///< rigidez pos-escoamento / elastica da rotula bilinear
    bool valid {false};
    std::string note;
};
/// Rotula bilinear equivalente a curva da EN: elastica Sj,ini ate 2/3 Mj,Rd e secante entre (theta23, 2/3 Mj,Rd) e (theta,Rd, Mj,Rd) depois.
[[nodiscard]] EquivalentModel deriveEquivalent(int kind, double sIniKnm, double mjRdKnm, double psi = kPsiWeldedAndEndPlate);

} // namespace Structura::Design::JointComponents
