#pragma once

#include <Eigen/Dense>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/// Motor nao linear incremental do cbfem (Newton-Raphson). Nao conhece tipologia nem tipo de elemento.
/// Graus de liberdade: 6 por no (tres translacoes e tres rotacoes), dof = 6 * no + direcao.
namespace cbfem {

struct ElementEvaluation {
    Eigen::VectorXd force;                 ///< forcas internas, na ordem de Element::dofs
    Eigen::MatrixXd tangent;
    bool converged {true};
    double strainIncrementRatio {0.0};     ///< maior incremento de deformacao num ponto que escoa / deformacao de escoamento
    double limitRatio {0.0};               ///< criterio de capacidade do elemento (> 1 = excedido)
};

/// Situacao do carregamento na avaliacao. Na fase de protensao (`preloading`), `preload` vai de 0 a 1; depois fica em 1.
struct Stage {
    double preload {1.0};
    bool preloading {false};
};

class Element {
public:
    virtual ~Element() = default;
    /// Resposta para os deslocamentos totais `u` dos seus dofs, a partir do ultimo estado confirmado.
    virtual void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) = 0;
    virtual bool requiresPreloadPhase() const { return false; }
    virtual void commit() {}               ///< adota o estado da ultima avaliacao (passo global convergido)
    virtual bool symmetricTangent() const { return true; }
    /// Rigidez geometrica da ultima avaliacao, nos mesmos dofs (flambagem linear). false: o elemento nao tem.
    virtual bool geometricStiffness(Eigen::MatrixXd &) const { return false; }

    std::vector<int> dofs;
};

/// Restricao linear u_dep = soma peso * u_indep, condensada no sistema (sem penalidade). Adendo 14, S1a.
struct LinearConstraint {
    int dependent {-1};
    std::vector<std::pair<int, double>> terms;   ///< (dof independente, peso)
};

struct AnalysisModel {
    int nodeCount {0};
    std::vector<std::unique_ptr<Element>> elements;
    std::vector<std::pair<int, double>> prescribed;   ///< (dof, valor no fator 1)
    Eigen::VectorXd load;                             ///< carga externa no fator 1 (vazio = nula)
    std::vector<LinearConstraint> constraints;        ///< um dof e dependente em no maximo uma; termos sao independentes
};

enum class LinearSolver {
    Auto,   ///< LDLT se todas as tangentes forem simetricas; senao LU
    Ldlt,   ///< SimplicialLDLT (D5), com a tangente simetrizada
    Lu,     ///< SparseLU
};

enum class Control { Load, Displacement };

struct SolverSettings {
    double initialIncrement {0.05};
    double maximumIncrement {0.1};
    double minimumIncrement {1e-5};
    /// Opcional: visto o passo convergido e ainda nao confirmado, pede para refaze-lo com metade do incremento (localizar um limite).
    std::function<bool(double factor, double control, const Eigen::VectorXd &internal)> refine;
    /// Fracao final do carregamento (1 = a carga ou o deslocamento informados). Acima de 1 so serve a quem para pela retrochamada.
    double extent {1.0};
    int maximumSteps {10000};              ///< guarda contra avanco desprezivel
    int maximumIterations {25};
    // tres criterios de convergencia, todos exigidos
    /// |residuo| / maior entre |carga|, |forcas internas| e 1/1000 da soma dos modulos das forcas dos elementos
    /// (a ultima so governa em estados autoequilibrados, como a protensao)
    double residualTolerance {1e-6};
    double displacementTolerance {1e-6};   ///< |correcao| / |incremento de deslocamento do passo|
    double energyTolerance {1e-8};         ///< |correcao . residuo| / valor da primeira iteracao do passo
    double characteristicLength {100.0};   ///< converte momentos e rotacoes para a norma
    /// Limite do incremento de deformacao por ponto que escoa, em deformacoes de escoamento. PROVISORIO (ver relatorio G1b).
    double maximumStrainIncrementRatio {1.0};
    LinearSolver linearSolver {LinearSolver::Auto};
    int preloadIncrements {0};             ///< > 0: fase inicial aplicando a protensao antes das cargas
    /// Avalia os elementos em paralelo (so MSVC; em outros compiladores e serial). A soma e sempre na ordem dos elementos,
    /// e o resultado e o mesmo bit a bit. Cada Element::evaluate so pode escrever nos proprios membros.
    bool parallelElements {true};
    /// > 0: o residuo e comparado com pelo menos esta fracao da carga de referencia (fator 1). Dentro da folga de um furo as forcas sao
    /// quase nulas e o arredondamento do elo rigido fica acima da tolerancia relativa.
    double loadFloor {0.0};
    /// > 0: com o residuo abaixo desta fracao da tolerancia, o passo vale sem os criterios de correcao e energia. No patamar plastico a rigidez e
    /// quase nula e o arredondamento vira correcao de deslocamento maior que a tolerancia.
    double residualAlone {0.0};
    Control control {Control::Load};
    std::vector<std::pair<int, double>> controlDofs;   ///< controle de deslocamento: soma peso * u
    double controlTarget {0.0};                        ///< valor final da soma
};

struct StepRecord {
    double factor {0.0};     ///< fator das cargas e dos deslocamentos impostos
    double preload {1.0};
    double control {0.0};    ///< valor controlado (controle de deslocamento)
    int iterations {0};
    double strainIncrementRatio {0.0};
    double limitRatio {0.0};
};

enum class AnalysisStatus {
    Completed,
    StoppedByCallback,       ///< o chamador mandou parar (criterio atingido)
    StoppedNoConvergence,    ///< NAO e resistencia: a analise nao chegou ao fim
    InvalidInput,
};

struct AnalysisResult {
    AnalysisStatus status {AnalysisStatus::InvalidInput};
    std::string message;
    Eigen::VectorXd u;          ///< ultimo estado convergido
    Eigen::VectorXd internal;          ///< ja condensadas: a forca dos dependentes esta nos independentes
    Eigen::VectorXd constraintForce;   ///< forca de vinculo em cada dof dependente (zero nos demais)
    std::vector<StepRecord> steps;
    double factor {0.0};
    int cutbacks {0};
    int iterations {0};
    int assemblies {0};
    double assemblySeconds {0.0};
    double solveSeconds {0.0};
    std::size_t matrixNonZeros {0};
    long long elementEvaluations {0};
    long long elementFailures {0};   ///< avaliacoes em que um elemento nao convergiu (iteracao interna)
    bool usedLu {false};
};

/// Chamado a cada passo convergido; devolver false encerra a analise.
using StepCallback = std::function<bool(const StepRecord &, const Eigen::VectorXd &u, const Eigen::VectorXd &internal)>;

AnalysisResult analyze(AnalysisModel &model, const SolverSettings &settings, const StepCallback &onStep = {});

} // namespace cbfem
