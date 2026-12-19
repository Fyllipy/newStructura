#pragma once

#include "plane_stress_j2.h"
#include "shell_q4.h"

#include <array>
#include <vector>

/// Casca quadrilatera de 4 nos elastoplastica, derivada da casca elastica do fem_core (que nao e alterada):
/// membrana com modos incompativeis (agora variaveis internas do elemento, com condensacao consistente), flexao de Mindlin,
/// cisalhamento transversal MITC4 e rotacao no plano (ambos elasticos), integracao na espessura por regra selecionavel.
/// Pequenos deslocamentos. Graus de liberdade locais: (u v w tx ty tz) por no, no sistema de fem::shellFrame.
namespace cbfem {

/// Pontos em [-1, 1] e pesos da quadratura de Gauss-Lobatto com `n` = 3, 5, 7 ou 9 pontos. Devolve false para outro `n`.
bool lobattoRule(int n, std::vector<double> &points, std::vector<double> &weights);

/// Regra de integracao na espessura.
/// Padrao PROVISORIO (09/12/2026): Lobatto (D1), 5 pontos. No T-stub (malha de 4 mm) fica 4 a 6 % ABAIXO de Lobatto 9;
/// SimpsonHalves fica 1,5 a 2,3 % acima. Na flexao parcialmente plastica de uma secao, Lobatto 5 ainda excede o momento em 6,4 %.
enum class ThicknessRule {
    Lobatto,         ///< Gauss-Lobatto: 3, 5, 7 ou 9 pontos
    SimpsonHalves,   ///< Simpson composto em cada metade: 5 ou 9 pontos; integra exatamente |z| e z^2
    Midpoint,        ///< ponto medio composto: numero par de camadas (2 a 10); sem pontos na superficie
};

constexpr ThicknessRule kDefaultThicknessRule = ThicknessRule::Lobatto;   // PROVISORIO

/// Pontos em [-1, 1] e pesos (soma 2). Devolve false se a regra nao admite `n` pontos.
bool thicknessRule(ThicknessRule rule, int n, std::vector<double> &points, std::vector<double> &weights);

struct ShellEpSection {
    J2Material material;
    double thickness {0.0};
    double shearCorrection {5.0 / 6.0};
    int layers {5};
    ThicknessRule rule {kDefaultThicknessRule};
};

/// Historico convergido de um elemento: 4 pontos de Gauss x camadas, mais os 4 modos incompativeis.
struct ShellEpState {
    std::vector<J2State> points;
    Eigen::Vector4d alpha {Eigen::Vector4d::Zero()};
    std::vector<Eigen::Vector3d> strain;   ///< deformacao total por ponto, para limitar o incremento do passo
};

struct ShellEpResponse {
    fem::Vec24 force {fem::Vec24::Zero()};   ///< forcas internas locais
    fem::Mat24 tangent {fem::Mat24::Zero()}; ///< tangente consistente condensada
    ShellEpState state;                      ///< historico ao fim do incremento (adotar so se o passo global convergir)
    bool converged {true};
    bool outOfRange {false};   ///< recusado sem iterar: deslocamento nao finito ou deformacao acima de 100 %
    int localIterations {0};
    int plasticPoints {0};
    double maxEquivalentPlasticStrain {0.0};     ///< maximo entre pontos e camadas (criterio provisorio (a))
    double maxEquivalentStress {0.0};            ///< tensao equivalente de von Mises maxima (MPa)
    double maxPrincipalMembraneStrain {0.0};     ///< maior |deformacao principal| na superficie media (medida (b))
    /// maior |deformacao principal| do INCREMENTO, desde o historico convergido, entre os pontos que escoam neste passo
    double maxPlasticStrainIncrement {0.0};
};

ShellEpState shellEpInitialState(const ShellEpSection &section);

/// Rigidez geometrica local das tensoes de membrana (elasticas) do estado: N = D soma(peso (deformacao - plastica)) na espessura.
/// Gradientes dos tres deslocamentos (u, v, w).
fem::Mat24 shellEpGeometricStiffness(const fem::ShellFrame &frame, const ShellEpSection &section, const ShellEpState &state);

/// Geometria e rigidez elastica precomputadas (constantes durante toda a analise nao linear).
struct ShellEpCache {
    struct Gauss {
        double w {0.0};
        Eigen::Matrix<double, 3, 24> bm {Eigen::Matrix<double, 3, 24>::Zero()};
        Eigen::Matrix<double, 3, 24> bb {Eigen::Matrix<double, 3, 24>::Zero()};
        Eigen::Matrix<double, 3, 4> ba {Eigen::Matrix<double, 3, 4>::Zero()};
    };
    bool valid {false};
    double half {0.0};
    std::vector<double> zeta, weight;
    std::array<Gauss, 4> gauss {};
    fem::Mat24 elastic {fem::Mat24::Zero()};
};

ShellEpCache shellEpBuildCache(const fem::ShellFrame &frame, const ShellEpSection &section);

/// Resposta usando o cache precomputado (equivalente bit a bit a shellEpEvaluate, sem recomputar cinematicas).
ShellEpResponse shellEpEvaluateCached(const ShellEpCache &cache, const ShellEpSection &section, const ShellEpState &committed, const fem::Vec24 &u,
                                      std::vector<double> *localResidualHistory = nullptr);

/// Resposta para os deslocamentos locais totais `u`, partindo do historico `committed` (nao alterado).
ShellEpResponse shellEpEvaluate(const fem::ShellFrame &frame, const ShellEpSection &section, const ShellEpState &committed, const fem::Vec24 &u,
                                std::vector<double> *localResidualHistory = nullptr);

} // namespace cbfem
