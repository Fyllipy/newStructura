#pragma once

#include "analysis.h"
#include "elements.h"
#include "mesher.h"
#include "reference.h"
#include "rigidity.h"
#include "weld.h"

#include <functional>
#include <memory>

/// JointModel -> malha -> motor nao linear -> capacidade pelo criterio. Nao conhece tipologia.
namespace cbfem {

struct JointCurvePoint {
    std::string caseId;          ///< caso de carga a que o passo pertence
    double loadFactor {0.0};     ///< forca resistida / forca do caso
    double displacement {0.0};   ///< da garra, na direcao da forca
    double rotation {0.0};       ///< rad, do no mestre em torno do eixo do momento (so com momento aplicado)
    bool hasRotation {false};
};

struct JointBoltResult {
    std::string group;
    int position {0};
    double force {0.0};          ///< tracao no parafuso INTEIRO
    double ratio {0.0};          ///< deformacao / ultima (>= 1: atingido)
    double shear {0.0};          ///< cisalhamento no parafuso INTEIRO (so parafuso entre duas chapas)
    double bearing {0.0};        ///< maior Fv,Sd / Fc,Rd das duas paredes de furo (NBR 8800 6.3.3.3 ou EN 1993-1-8 Tab. 3.4)
    double punching {0.0};       ///< maior Ft,Ed / Bp,Rd (EN 1993-1-8 Tab. 3.4, puncao da cabeca/porca na chapa)
    double slipRatio {0.0};      ///< Fv,Ed / Fs,Rd (parafuso protendido por atrito, quando frictionCoeff informado)
};

struct JointWeldResult {
    std::string id;
    double maxEquivalentPlasticStrain {0.0};
    double maxEquivalentStress {0.0};   ///< tensao equivalente correspondente a razao plastica do cordao (MPa; EN 1993-1-1, 6.2.9.1 e EN 1993-1-8, 4.5.3.2)
    double stressRatio {0.0};           ///< razao plastica do cordao sob forca e momento combinados (EN 1993-1-1, 6.2.9.1 e EN 1993-1-8, 4.5.3.2)
};

struct JointPlateResult {
    std::string id;
    double maxEquivalentStress {0.0};   ///< tensao equivalente de von Mises maxima na chapa (MPa)
    double maxPlasticStrain {0.0};      ///< deformacao plastica equivalente maxima na chapa
    double stressRatio {0.0};           ///< max(sigma_vm / (fy / gama_chapa))
    double strainRatio {0.0};           ///< maxPlasticStrain / strainLimit
};

enum class JointStatus { Ok, Unverifiable, Failed };

/// Resultado de um caso de carga. O JointResult repete, no topo, o do caso de maior aproveitamento.
struct JointCaseResult {
    std::string id;
    JointStatus status {JointStatus::Failed};
    std::string failure;
    double loadFactorAtLimit {0.0};
    double utilization {0.0};
    std::string governingComponent;
    double maxPlateStrain {0.0};
    double maxPlateStress {0.0};         ///< tensao equivalente de von Mises maxima nas chapas (MPa)
    double plateStressRatio {0.0};       ///< max(sigma_vm / (fy / gama_chapa)) nas chapas
    double maxConcreteStress {0.0};      ///< tensao media de compressao no bloco de concreto (MPa), quando bearingStrength informado
    double maxConcretePeakStress {0.0};  ///< pico local de compressao no bloco de concreto dentro de A_eff (MPa)
    double concreteBearingRatio {0.0};   ///< maxConcreteStress / fjd
    double equilibriumError {0.0};
    double momentEquilibriumError {0.0};
    fem::Vec3 supportForce {fem::Vec3::Zero()}, supportMoment {fem::Vec3::Zero()};
    double alphaCr {0.0};   ///< fator critico da flambagem linear sobre as cargas; 0 = nao calculado ou sem compressao
    std::vector<JointCurvePoint> curve;
    std::vector<JointBoltResult> bolts;
    std::vector<JointPlateResult> plateResults;
    RigidityResult rigidity;   ///< curva momento-rotacao, quando o caso tem momento
};

/// Variante numerica efetivamente usada (padrao ou escolhida): vai para o result.json
struct JointVariant {
    std::string thicknessRule, strainMeasure;
    double strainLimit {0.0};
    bool weldRotationSpring {true};
    std::vector<std::pair<std::string, double>> elementSizes;   ///< so chapas com tamanho proprio
};

struct JointResult {
    JointStatus status {JointStatus::Failed};
    std::vector<Issue> issues;            ///< motivo quando Unverifiable
    std::string failure;                  ///< motivo quando Failed
    double alphaCr {0.0};                 ///< flambagem linear do caso governante; 0 = nao calculado ou sem compressao
    /// Adendo 10, 1.2: falso SOMENTE se o modelo veio de gerador, esta no dominio de um caso de referencia e o veredito desse caso e VALIDADO.
    bool indicative {true};
    ReferenceAssessment reference;        ///< caso de referencia mais proximo, dominio e motivo
    double loadFactorAtLimit {0.0};
    double utilization {0.0};             ///< 1 / loadFactorAtLimit; so com status Ok
    std::string governingComponent;       ///< "plate:<id>", "bolt:<grupo>#<n>", "weld:<id>"
    double maxPlateStrain {0.0};
    double maxPlateStress {0.0};          ///< tensao equivalente de von Mises maxima nas chapas (MPa)
    double plateStressRatio {0.0};        ///< max(sigma_vm / (fy / gama_chapa)) nas chapas
    double maxConcreteStress {0.0};       ///< tensao media de compressao no bloco de concreto (MPa), quando bearingStrength informado
    double maxConcretePeakStress {0.0};   ///< pico local de compressao no bloco de concreto dentro de A_eff (MPa)
    double concreteBearingRatio {0.0};    ///< maxConcreteStress / fjd
    double initialStiffness {0.0};        ///< forca / deslocamento do primeiro passo
    double equilibriumError {0.0};        ///< |soma das reacoes| / |forca aplicada| na direcao da carga
    /// |soma dos momentos externos| / (|F| vao + |M|), so com esforcos combinados; -1 = nao calculado. O parafuso entre planos afastados
    /// transmite cortante sem o binario correspondente, e isso aparece aqui.
    double momentEquilibriumError {0.0};
    /// Resultante e momento (na origem) das reacoes dos apoios e do chao, so com esforcos combinados.
    fem::Vec3 supportForce {fem::Vec3::Zero()}, supportMoment {fem::Vec3::Zero()};
    std::vector<JointCurvePoint> curve;
    std::vector<JointBoltResult> bolts;
    std::vector<JointWeldResult> welds;
    std::vector<JointPlateResult> plateResults;
    std::vector<std::string> assumptions, warnings;
    std::size_t elements {0}, dofs {0};
    AnalysisResult solver;
    std::vector<JointCaseResult> cases;   ///< um por caso de carga, na ordem do modelo
    std::string governingCase;            ///< id do caso de maior aproveitamento
    JointVariant numerics;
    RigidityResult rigidity;              ///< do caso que governa; cada caso tem a sua em `cases`
};

/// Modelo de calculo montado: usado tambem pela exportacao de campos.
struct JointFe {
    MeshResult mesh;
    AnalysisModel analysis;
    std::vector<ShellElement *> shells;      ///< na ordem de mesh.quads
    std::vector<ContactElement *> contacts;
    std::vector<int> contactIndex;           ///< a qual Contact do modelo pertence cada elemento
    std::vector<int> contactNode;
    Eigen::VectorXd bucklingMode;   ///< primeiro modo de flambagem linear (vazio = nao calculado)
    std::vector<double> contactArea;
    struct Bolt {
        BoltElement *element;
        std::string group;
        int position;
        double share;                         ///< 1, 0,5 (simetria) ou 0,25
        int headNode;
        fem::Vec3 tail;                       ///< ponta da linha na visualizacao
        /// Parede de furo conferida a pressao de contato: chapa, centro e raio do furo (u, v) e `sign` do deslizamento nela.
        struct Wall {
            std::size_t plate;
            double u, v, radius, sign;
        };
        std::vector<Wall> walls {};
    };
    std::vector<Bolt> bolts;
    std::vector<WeldElement *> welds;
    std::vector<int> weldIndex;              ///< a qual Weld do modelo pertence cada elemento
    std::vector<std::pair<int, int>> weldNodes;
    std::vector<int> loadedDofs;             ///< dofs da garra, na direcao da forca
    double loadSign {1.0};
    double reference {0.0};                  ///< |forca| do caso
};

/// Chamado a cada passo convergido, com o estado confirmado; devolver false cancela.
using JointStepCallback = std::function<bool(const JointFe &, const JointCurvePoint &, const Eigen::VectorXd &u, int step)>;

JointResult analyzeJoint(const JointModel &model, const JointStepCallback &onStep = {});

} // namespace cbfem
