#pragma once

#include "analysis.h"
#include "fem_types.h"

#include <Eigen/Dense>

#include <array>
#include <vector>

/// Acoplamento por interpolacao (RBE3): o no de referencia segue a media ponderada dos nos da malha, sem enrijece-la.
/// Adendo 14, S1b. Vira restricoes lineares para a condensacao exata do motor (S1a).
namespace cbfem {

/// Os seis dofs do no `reference` em funcao dos dofs dos nos `nodes`, com pesos `weights` (normalizados para somar 1).
/// Translacao: media ponderada mais o giro vezes o braco ate `point`. Giro: ajuste de minimos quadrados dos
/// deslocamentos; na direcao em que os nos nao definem giro (colineares ou um so), media dos giros dos nos.
/// Vazio se os dados forem invalidos (tamanhos diferentes, sem nos ou soma dos pesos nula).
std::vector<LinearConstraint> rbe3Constraints(int reference, const fem::Vec3 &point, const std::vector<int> &nodes,
                                              const std::vector<fem::Vec3> &positions, const std::vector<double> &weights);

/// Pesos dos nos para um segmento contido numa malha plana de quadrilateros Q4, por integracao das funcoes de forma
/// (Gauss de 2 pontos em cada subtrecho). `local` sao as coordenadas no plano dos nos, `quads` os indices em `local`.
/// Somam 1. Vazio se algum ponto de integracao cair fora da malha.
std::vector<std::pair<int, double>> segmentWeights(const std::vector<Eigen::Vector2d> &local, const std::vector<std::array<int, 4>> &quads,
                                                   const Eigen::Vector2d &from, const Eigen::Vector2d &to, int subintervals = 8);

} // namespace cbfem
