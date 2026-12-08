#pragma once

#include "plane_stress_j2.h"
#include "shell_q4.h"

#include <array>
#include <vector>

/// Casca quadrilatera de 4 nos elastoplastica, derivada da casca elastica do fem_core (que nao e alterada):
/// membrana com modos incompativeis (agora variaveis internas do elemento, com condensacao consistente), flexao de Mindlin,
/// cisalhamento transversal MITC4 e rotacao no plano (ambos elasticos), integracao na espessura por Gauss-Lobatto.
/// Pequenos deslocamentos. Graus de liberdade locais: (u v w tx ty tz) por no, no sistema de fem::shellFrame.
namespace cbfem {

/// Pontos em [-1, 1] e pesos da quadratura de Gauss-Lobatto com `n` = 3, 5, 7 ou 9 pontos. Devolve false para outro `n`.
bool lobattoRule(int n, std::vector<double> &points, std::vector<double> &weights);

struct ShellEpSection {
    J2Material material;
    double thickness {0.0};
    double shearCorrection {5.0 / 6.0};
    int layers {5};
};

/// Historico convergido de um elemento: 4 pontos de Gauss x camadas, mais os 4 modos incompativeis.
struct ShellEpState {
    std::vector<J2State> points;
    Eigen::Vector4d alpha {Eigen::Vector4d::Zero()};
};

struct ShellEpResponse {
    fem::Vec24 force {fem::Vec24::Zero()};   ///< forcas internas locais
    fem::Mat24 tangent {fem::Mat24::Zero()}; ///< tangente consistente condensada
    ShellEpState state;                      ///< historico ao fim do incremento (adotar so se o passo global convergir)
    bool converged {true};
    int localIterations {0};
    int plasticPoints {0};
    double maxEquivalentPlasticStrain {0.0};     ///< maximo entre pontos e camadas (criterio provisorio (a))
    double maxPrincipalMembraneStrain {0.0};     ///< maior |deformacao principal| na superficie media (medida (b))
};

ShellEpState shellEpInitialState(const ShellEpSection &section);

/// Resposta para os deslocamentos locais totais `u`, partindo do historico `committed` (nao alterado).
ShellEpResponse shellEpEvaluate(const fem::ShellFrame &frame, const ShellEpSection &section, const ShellEpState &committed, const fem::Vec24 &u);

} // namespace cbfem
