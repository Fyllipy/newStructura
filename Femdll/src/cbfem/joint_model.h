#pragma once

#include "fem_types.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

/// Modelo generico de ligacao (ARQUITETURA.md, secao 2). Unidades: N, mm, MPa. Nada aqui conhece tipologia.
/// Dado obrigatorio e std::optional ou texto: ausente vira FALTA INFORMAR, nunca valor padrao silencioso.
namespace cbfem {

struct Issue {
    enum class Kind { Missing, Invalid, MethodLimit };
    Kind kind {Kind::Invalid};
    std::string path;      ///< ex.: "boltGroups[0].fub"
    std::string message;
};

const char *issueKindName(Issue::Kind kind);   ///< "missing", "invalid", "methodLimit"

using Real = std::optional<double>;

struct JointMaterial {
    std::string id;
    Real fy, fu, E, nu;
    Real hardeningRatio;   ///< H / E; ausente = premissa declarada E/1000 (PROVISORIA)
};

struct JointHole {
    double u {0.0}, v {0.0};   ///< no sistema da chapa
    double diameter {0.0};
};

/// Recorte retangular alinhado aos eixos da chapa, no sistema da chapa: [u0, u1] x [v0, v1] (canto, entalhe de borda ou janela interna).
struct JointCutout {
    double u0 {0.0}, v0 {0.0}, u1 {0.0}, v1 {0.0};
};

/// Chapa [0, width] x [0, height] no plano (origin, axisU, axisV). Normal = axisU x axisV.
/// `outline` vazio = retangulo; preenchido = poligono simples (ortogonal, inclinado, chanfrado ou curva discretizada).
struct Plate {
    std::string id, material;
    fem::Vec3 origin {fem::Vec3::Zero()};
    fem::Vec3 axisU {fem::Vec3::UnitX()}, axisV {fem::Vec3::UnitY()};
    Real width, height, thickness;
    std::vector<JointHole> holes;
    std::vector<JointCutout> cutouts;                           ///< recortes retangulares [u0, u1] x [v0, v1]
    std::vector<std::array<double, 2>> outline;                 ///< poligono simples (u, v) dentro de [0, width] x [0, height]; vazio = retangulo
    Real elementSize;                                           ///< ausente = tamanho global da malha (mesh); com valor, vale so nesta chapa
    std::vector<std::vector<std::array<double, 2>>> polygonCutouts;   ///< recortes internos poligonais/curvos arbitrarios
};

/// Recortes retangulares efetivos (M1): os declarados mais os que um contorno ortogonal tira do retangulo envolvente.
std::vector<JointCutout> plateCutouts(const Plate &plate);
/// Verdadeiro se a chapa exige malhador nao estruturado (aresta inclinada, triangulo, contorno curvo ou recorte poligonal).
bool plateHasFreeGeometry(const Plate &plate);
/// Discretiza um arco circular (angulo em radianos) em vertices (u, v) para contornos curvos ou chanfros arredondados.
std::vector<std::array<double, 2>> discretizeArc(double cx, double cy, double radius, double startRad, double endRad, int segments);
/// Aplica chanfro reto no vertice `vertexIndex` do poligono com recuos `cutA` (aresta anterior) e `cutB` (aresta seguinte).
std::vector<std::array<double, 2>> chamferPolygon(const std::vector<std::array<double, 2>> &poly, std::size_t vertexIndex, double cutA, double cutB);

struct Member {
    std::string id;
    std::vector<std::string> plates;
};

/// Parafusos de um mesmo tipo, nos furos da chapa `plate`. A outra ponta e `otherPlate` ou, vazio, o plano rigido
/// (simetria). Parafuso sobre borda com apoio de simetria conta a metade, por borda.
struct BoltGroup {
    bool anchor {false};      ///< chumbador de uma so chapa: alonga o comprimento INTEIRO (k = E As / L), e nao meio (Adendo 13, R3)
    std::string id, plate, otherPlate;
    std::vector<std::pair<double, double>> positions;   ///< (u, v) na chapa `plate`
    Real diameter, effectiveArea, fub;
    Real gripLength;                ///< Lb de UMA ponta a outra do parafuso inteiro
    Real c1, c2;                    ///< diagrama do livro CBFEM (D8)
    Real headCouplingDiameter;      ///< ausente = so os nos do bordo do furo (premissa declarada)
    Real preload;                   ///< ausente = sem protensao
    /// So com `otherPlate` (parafuso entre duas chapas malhadas): Fv,Rd = shearFactor * shearArea * fub / gama; Kv = rigidez ao
    /// cisalhamento por parafuso (dado de entrada, o livro nao fixa). A folga vem dos furos: (d0A - d) / 2 + (d0B - d) / 2.
    Real shearArea, shearFactor, shearStiffness;
    /// Parafuso protendido por atrito (EN 1993-1-8, 3.9 / NBR 8800, 6.3.4): coeficiente de atrito mu e fator de furo ks (ausente = 1,0).
    Real frictionCoeff, slipFactor;
};

enum class Edge { U0, U1, V0, V1, All };

enum class WeldType { SingleFillet, DoubleFillet, Butt, Tied };   ///< filete simples, filete duplo, penetracao total (topo) ou junta continua (L3)

/// Ligacao continua ou solda entre a face/borda da chapa `base` e uma borda ou segmento da chapa `attached`.
struct Weld {
    std::string id, base, attached;
    Real lineV;               ///< posicao, em v da chapa `base`, do cordao (ausente = deduzida da geometria da borda ligada)
    Real throat;              ///< garganta efetiva a (para Butt/Tied, ausente = espessura da chapa ligada)
    Real weldStrength;        ///< fw do metal da solda (ausente para Tied; em Butt usa metal-base se ausente)
    WeldType type {WeldType::SingleFillet};
    Edge attachedEdge {Edge::V0};                                  ///< borda da chapa `attached` ligada a `base` (padrao V0)
    std::optional<std::array<double, 4>> attachedSegment;          ///< segmento arbitrario (u0, v0, u1, v1) na chapa `attached` (arestas inclinadas)
};

/// Contato so-compressao, sem atrito. `plateB` vazio = plano rigido paralelo a `plateA`, do lado -normal.
struct Contact {
    std::string id, plateA, plateB;
    Real initialGap;           ///< ausente = encostado (premissa declarada)
    Real penaltyFactor;        ///< multiplica E A / t; ausente = 1 (premissa declarada)
    Real bearingStrength;      ///< fjd (MPa) do bloco de concreto quando plateB vazio; ausente = nao verifica esmagamento do concreto
};

struct Support {
    std::string id, plate;
    Edge edge {Edge::All};
    bool fixed[6] {};          ///< translacoes e rotacoes GLOBAIS
};

/// Garra rigida numa borda: todos os nos se movem juntos na direcao global da forca (so um eixo).
/// Momentos e forcas inclinadas: LIMITE DO METODO nesta fase.
struct Load {
    std::string id, plate;
    Edge edge {Edge::V1};
    fem::Vec3 force {fem::Vec3::Zero()};
    fem::Vec3 moment {fem::Vec3::Zero()};
    /// Ponto (globais) onde atua a resultante; o momento e tomado em torno dele. Ausente = centro dos nos da borda carregada.
    std::optional<fem::Vec3> point;
    /// Outras chapas cuja mesma borda recebe a MESMA resultante (secao de um membro feito de varias chapas).
    std::vector<std::string> otherPlates;
};

struct LoadCase {
    std::string id;
    std::vector<Load> loads;
};

/// PointPeak = (a), provisoria (D6). NonlocalMean = (b), media nao local com raio t/2. ElementMean = (c), media por elemento. (b) e (c) sao estudo.
enum class StrainMeasureKind { PointPeak, NonlocalMean, ElementMean };
/// PROVISORIO (Adendo 8, 2.2): a medida (b), media nao local de raio t/2, define o criterio de 5 % (a unica independente da malha; vies contra o
/// calculo manual em docs/cbfem/CASOS_REFERENCIA.md). Configuravel; reverter e trocar esta constante (ou informar a medida (a) na entrada).
constexpr StrainMeasureKind kDefaultStrainMeasure = StrainMeasureKind::NonlocalMean;
enum class ThicknessIntegration { Lobatto5, Lobatto9, Simpson5, Simpson9 };
/// Ausente no modelo = Simpson 5 (13/12/2026): integra exatamente |z| (M/Mpl = 1 na secao plastificada) pelo mesmo custo de Lobatto 5.
inline constexpr ThicknessIntegration kDefaultThicknessIntegration = ThicknessIntegration::Simpson5;

struct NumericVariants {
    std::optional<ThicknessIntegration> thickness;
    /// PROVISORIO (Adendo 8, 1.3): mola de rotacao minuscula em torno da linha de TODAS as soldas (estabiliza a rotula do cordao).
    /// Falso volta ao comportamento anterior, em que so as soldas obliquas a tinham.
    bool weldRotationSpring {true};
    /// Adendo 13 R2 / 14 S1c (opcao): o lado da base da solda se liga a varios nos por interpolacao (RBE3) ao longo do trecho tributario.
    bool weldDistributed {false};
    bool loadEdgeCondensed {false};   ///< borda carregada presa ao no mestre por condensacao exata em vez de penalidade
    /// Adendo 15, P2: opcoes do CHUMBADOR (grupos `anchor`), desligadas por padrao; ver docs/cbfem/PROVENIENCIA_PARAMETROS.md.
    bool anchorGrossArea {false};        ///< rigidez axial com a area bruta do fuste (alinhado ao IDEA, decisao do dono, 12/12/2026, id P2a)
    Real anchorEn1992Yield;              ///< fy do chumbador: Ft,Rd = k fu As / max(1,4; 1,2 fu/fy) (EN 1992-4); ausente = norma do modo
    Real anchorCutThreadFactor;          ///< k de rosca cortada com a opcao acima; ausente = 0,85 (EN 1993-1-8, 3.6.1(3))
    /// Modo EPS (analise de tensao/deformacao na carga de calculo, fator = 1,0) em vez de busca de capacidade (DR).
    bool stopAtUnitLoad {false};
    /// Inclui a parcela de esmagamento k12 em serie com k11 na rigidez de cisalhamento do parafuso (EN 1993-1-8, Tab. 6.11).
    bool boltBearingStiffness {false};
};
enum class DesignMode { Product, Comparison };   ///< NBR 8800 ou EN, sem misturar

struct Criterion {
    std::optional<StrainMeasureKind> strainMeasure;
    Real strainLimit;
    bool provisional {true};
    Real gammaPlate;           ///< produto: gama a1; comparacao: gama M0
    Real gammaConnector;       ///< parafuso. produto: gama a2; comparacao: gama M2
    Real gammaWeld;            ///< produto: gama w2; comparacao: gama M2
    std::optional<DesignMode> mode;
    Real betaWeld;             ///< so no modo comparacao
};

/// Regra de malha validada para esta geometria. Sem ela o resultado e INDICATIVO.
struct MeshRule {
    Real maximumElementSize;
    std::string declaredBias;   ///< texto que acompanha toda saida
    bool provisional {true};
};

struct MeshSettings {
    Real elementSize;
    Real secondaryElementSize;   ///< chapas sem furo; ausente = igual a elementSize
    int holeDivisions {0};       ///< 0 = FALTA INFORMAR
    int radialDivisions {0};
};

struct JointModel {
    std::vector<JointMaterial> materials;
    std::vector<Plate> plates;
    std::vector<Member> members;
    std::vector<BoltGroup> boltGroups;
    std::vector<Weld> welds;
    std::vector<Contact> contacts;
    std::vector<Support> supports;
    std::vector<LoadCase> loadCases;   ///< cada caso e resolvido sozinho; vale o de maior aproveitamento
    Criterion criterion;
    NumericVariants numerics;
    MeshSettings mesh;
    MeshRule meshRule;
    std::vector<std::string> assumptions;   ///< premissas de quem montou o modelo; seguem para a saida
    /// Adendo 10, 1.2: id do template que gerou o modelo ("tstub", "endplate", "splice", "gusset", "doubleangle") ou "custom".
    std::string typology {"custom"};
    /// "project" | "node" | "new", com os ids do Structura quando houver. So rastro: nunca entra no calculo.
    std::string origin {"new"};
    std::vector<std::string> originIds;
    /// Impressao digital (reference.h) do modelo no momento em que o gerador o entregou; vazia = nao veio de gerador.
    std::string generatorSignature;

    const JointMaterial *material(const std::string &id) const;
    const Plate *plate(const std::string &id) const;
};

/// Todos os problemas de uma vez; vazio = modelo aceito.
std::vector<Issue> validateJointModel(const JointModel &model);

} // namespace cbfem
