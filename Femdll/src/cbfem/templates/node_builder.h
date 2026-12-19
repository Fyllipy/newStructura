#pragma once

#include "cbfem/joint_model.h"

#include <string>
#include <vector>

/// Motor parametrico de montagem de nos inteiros (L3-L6) com multiplos membros (perfis I/H, tubulares RHS/SHS,
/// perfis U e chapas) e operacoes de fabricacao (cortes/recortes, enrijecedores, talas de alma, chapas de topo,
/// emendas e gussets) sobre o JointModel generico.
namespace cbfem::templates {

enum class ProfileKind { I, Box, Channel, Flat };

struct SectionSpec {
    ProfileKind kind {ProfileKind::I};
    double depth {200.0};            ///< altura total h (ou largura da chapa em Flat)
    double flangeWidth {100.0};      ///< largura da mesa b
    double flangeThickness {10.0};   ///< espessura tf (ou espessura da chapa em Flat)
    double webThickness {6.0};       ///< espessura tw
    bool welded {false};             ///< falso = laminado (junta continua Tied); verdadeiro = soldado (DoubleFillet)
    double webFlangeThroat {5.0};    ///< garganta a (usada se welded == true)
    double webFlangeStrength {485.0};
};

struct MemberSpec {
    std::string id;
    std::string material;
    SectionSpec section;
    fem::Vec3 origin {fem::Vec3::Zero()};   ///< centro da secao na extremidade inicial (x = 0)
    fem::Vec3 axisX {fem::Vec3::UnitX()};   ///< eixo longitudinal do membro (de 0 ate length)
    fem::Vec3 axisZ {fem::Vec3::UnitZ()};   ///< eixo de altura da alma (no plano da alma)
    double length {300.0};
    bool bearing {false};                   ///< verdadeiro = membro de apoio (engastado nas extremidades)
    bool fixBothEnds {false};               ///< para bearing continuo: prende inicio (U0) e fim (U1)
    bool fixFarEndOnly {false};             ///< para bearing terminado no no: prende so fim (U1, longe do no), deixando U0 livre
    fem::Vec3 endForce {fem::Vec3::Zero()}; ///< esforco na extremidade livre (U1), coordenadas globais (N)
    fem::Vec3 endMoment {fem::Vec3::Zero()};///< momento na extremidade livre (U1), coordenadas globais (N mm)
    Real elementSize;
};

struct BoltSpec {
    double diameter {16.0};
    double holeDiameter {18.0};
    double effectiveArea {157.0};
    double shearArea {157.0};
    double shearFactor {0.45};       ///< 0,45 ou 0,56 (NBR 8800, 6.3.3.2); 0,6 (EN)
    double fub {800.0};
    double c1 {0.030};
    double c2 {9.5};
    Real shearStiffness;
    Real preload;
    Real frictionCoeff;
};

/// Tala de alma parafusada (L5): chapa soldada a mesa/alma do apoio e parafusada a alma da viga.
struct FinPlateOp {
    std::string id;
    std::string supportMember;       ///< membro de apoio (ex.: pilar)
    std::string supportPlate;        ///< chapa do apoio onde a tala e soldada (vazio = mesa +Z ou alma)
    std::string beamMember;          ///< membro apoiado (viga)
    std::string material;
    double thickness {10.0};
    double length {140.0};           ///< comprimento ao longo da viga
    double height {150.0};           ///< altura vertical da tala
    double weldThroat {6.0};
    double weldStrength {485.0};
    WeldType weldType {WeldType::DoubleFillet};
    int rows {2};                    ///< linhas verticais de parafusos
    int cols {1};                    ///< colunas horizontais de parafusos
    double edgeEnd {35.0};           ///< distancia da borda livre da tala ao primeiro parafuso
    double edgeVert {35.0};          ///< distancia da borda superior/inferior ao primeiro parafuso
    double pitchHoriz {50.0};
    double pitchVert {60.0};
    BoltSpec bolt;
};

/// Enrijecedor transversal no membro de apoio (com chanfro opcional nos cantos da alma).
struct StiffenerOp {
    std::string id;
    std::string member;
    std::string material;
    double positionX {150.0};        ///< posicao ao longo do eixo longitudinal do membro
    double thickness {10.0};
    double chamfer {0.0};            ///< chanfro nos cantos junto a alma (mm)
    double weldThroat {5.0};
    double weldStrength {485.0};
    WeldType weldType {WeldType::DoubleFillet};
    bool bothSides {true};           ///< verdadeiro = ambos os lados da alma (+Y e -Y)
};

/// Chapa de topo soldada a extremidade da viga e parafusada a mesa do pilar (com contato unilateral).
struct EndPlateOp {
    std::string id;
    std::string supportMember;
    std::string supportPlate;        ///< chapa do apoio (vazio = mesa frontal)
    std::string beamMember;
    std::string material;
    double thickness {16.0};
    double width {160.0};
    double height {260.0};
    double weldThroat {6.0};
    double weldStrength {485.0};
    WeldType flangeWeldType {WeldType::DoubleFillet};
    WeldType webWeldType {WeldType::DoubleFillet};
    double boltGauge {90.0};         ///< distancia horizontal entre colunas de parafusos
    std::vector<double> boltRowsV;   ///< posicoes verticais (v na chapa de topo) das linhas de parafusos
    BoltSpec bolt;
};

/// Emenda parafusada por tala de cobertura entre duas chapas alinhadas de membros colineares.
struct SpliceOp {
    std::string id;
    std::string plateA;
    std::string plateB;
    std::string material;
    double coverThickness {10.0};
    double coverLength {200.0};      ///< comprimento total (metade em cada chapa)
    double coverWidth {120.0};
    int boltsPerSide {2};
    double boltSpacing {50.0};
    double edgeDist {35.0};
    BoltSpec bolt;
};

/// Chapa gusset poligonal (com chanfro opcional) soldada ao apoio e ligada a diagonal.
struct GussetOp {
    std::string id;
    std::string supportMember;       ///< opcional: membro de apoio para escolha da chapa do lado da barra
    std::string supportPlate;        ///< chapa do apoio (vazio com supportMember = escolha automatica por lado)
    std::string beamMember;          ///< opcional: barra ligada (define direcao e lado da chapa de apoio)
    std::string material;
    fem::Vec3 origin {fem::Vec3::Zero()};
    fem::Vec3 axisU {fem::Vec3::UnitX()};
    fem::Vec3 axisV {fem::Vec3::UnitZ()};
    double width {150.0};
    double height {150.0};
    double thickness {10.0};
    double topChamferU {0.0};        ///< chanfro no canto (width, height) em u
    double topChamferV {0.0};        ///< chanfro no canto (width, height) em v
    double weldThroat {6.0};
    double weldStrength {485.0};
    WeldType weldType {WeldType::DoubleFillet};
    std::string diagonalWebPlate;    ///< opcional: chapa da diagonal parafusada ao gusset
    std::vector<std::pair<double, double>> boltPositions;
    BoltSpec bolt;
};

/// Placa de base soldada a extremidade do pilar, com chumbadores e contato unilateral sobre bloco de concreto.
struct BasePlateOp {
    std::string id;
    std::string columnMember;
    std::string material;
    double width {300.0};                  ///< largura ao longo da mesa (ey)
    double height {300.0};                 ///< comprimento ao longo da altura da secao (ez)
    double thickness {20.0};
    double weldThroat {6.0};
    double weldStrength {485.0};
    WeldType weldType {WeldType::DoubleFillet};
    double anchorLength {240.0};           ///< comprimento efetivo de alongamento do chumbador (mm)
    double concreteBearingStrength {15.0}; ///< fjd do bloco de concreto (MPa)
    std::vector<std::pair<double, double>> anchorPositions;   ///< (u, v) na placa de base
    BoltSpec anchor;
};

/// Montador incremental de no inteiro sobre JointModel.
class NodeBuilder {
public:
    explicit NodeBuilder(const Criterion &criterion, const MeshSettings &mesh);

    void addMaterial(const JointMaterial &mat);
    void addMember(const MemberSpec &spec);

    /// Operacoes de fabricacao
    void addCope(const std::string &memberId, bool topFlange, double cutLength, double cutDepth);
    void addPlateChamfer(const std::string &plateId, std::size_t vertexIndex, double cutA, double cutB);
    void addStiffener(const StiffenerOp &op);
    void addFinPlate(const FinPlateOp &op);
    void addEndPlate(const EndPlateOp &op);
    void addSplice(const SpliceOp &op);
    void addGusset(const GussetOp &op);
    void addBasePlate(const BasePlateOp &op);

    /// Retorna o JointModel montado e preenche `issues` com eventuais pendencias de validacao.
    JointModel build(std::vector<Issue> &issues) const;
    const JointModel &model() const { return m_model; }

private:
    struct MemberInfo {
        MemberSpec spec;
        fem::Vec3 axisY;   // axisZ x axisX
        std::string webId, topFlangeId, bottomFlangeId, leftWebId, rightWebId;
        std::vector<std::string> allPlates;
    };

    const MemberInfo *findMember(const std::string &id) const;
    Plate *findPlate(const std::string &id);
    const Plate *findPlate(const std::string &id) const;
    Plate *resolveSupportPlate(const MemberInfo &sup, const fem::Vec3 &beamDir, const std::string &explicitId,
                               const std::string &opId, const std::string &beamId);

    JointModel m_model;
    std::vector<MemberInfo> m_members;
    std::vector<Issue> m_issues;
    std::vector<std::string> m_loadCaseId {"node"};
};

} // namespace cbfem::templates
