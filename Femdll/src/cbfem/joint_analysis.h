#pragma once

#include "analysis.h"
#include "elements.h"
#include "mesher.h"
#include "weld.h"

#include <functional>
#include <memory>

/// JointModel -> malha -> motor nao linear -> capacidade pelo criterio. Nao conhece tipologia.
namespace cbfem {

struct JointCurvePoint {
    double loadFactor {0.0};     ///< forca resistida / forca do caso
    double displacement {0.0};   ///< da garra, na direcao da forca
};

struct JointBoltResult {
    std::string group;
    int position {0};
    double force {0.0};          ///< tracao no parafuso INTEIRO
    double ratio {0.0};          ///< deformacao / ultima (>= 1: atingido)
};

struct JointWeldResult {
    std::string id;
    double maxEquivalentPlasticStrain {0.0};
};

enum class JointStatus { Ok, Unverifiable, Failed };

struct JointResult {
    JointStatus status {JointStatus::Failed};
    std::vector<Issue> issues;            ///< motivo quando Unverifiable
    std::string failure;                  ///< motivo quando Failed
    bool indicative {true};               ///< sem regra de malha validada, ou criterio provisorio
    double loadFactorAtLimit {0.0};
    double utilization {0.0};             ///< 1 / loadFactorAtLimit; so com status Ok
    std::string governingComponent;       ///< "plate:<id>", "bolt:<grupo>#<n>", "weld:<id>"
    double maxPlateStrain {0.0};
    double initialStiffness {0.0};        ///< forca / deslocamento do primeiro passo
    double equilibriumError {0.0};        ///< |soma das reacoes| / |forca aplicada| na direcao da carga
    std::vector<JointCurvePoint> curve;
    std::vector<JointBoltResult> bolts;
    std::vector<JointWeldResult> welds;
    std::vector<std::string> assumptions, warnings;
    std::size_t elements {0}, dofs {0};
    AnalysisResult solver;
};

/// Modelo de calculo montado: usado tambem pela exportacao de campos.
struct JointFe {
    MeshResult mesh;
    AnalysisModel analysis;
    std::vector<ShellElement *> shells;      ///< na ordem de mesh.quads
    std::vector<ContactElement *> contacts;
    std::vector<int> contactNode;
    std::vector<double> contactArea;
    struct Bolt {
        BoltElement *element;
        std::string group;
        int position;
        double share;                         ///< 1, 0,5 (simetria) ou 0,25
        int headNode;
        fem::Vec3 tail;                       ///< ponta da linha na visualizacao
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
