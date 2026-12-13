#pragma once

#include "analysis.h"

#include <string>
#include <vector>

/// Flambagem linear (Adendo 14, S2): (K + lambda Kg) phi = 0, com Kg das tensoes de membrana das cascas no estado de
/// referencia. Condensa as restricoes exatamente, sem penalidade. Iteracao por subespaco com K^-1 (sem biblioteca externa).
namespace cbfem {

struct BucklingResult {
    bool ok {false};
    std::string message;
    std::vector<double> factors;            ///< multiplicadores das cargas do modelo, crescentes, so os positivos
    std::vector<Eigen::VectorXd> modes;     ///< 6 por no, maior translacao = 1; na ordem de `factors`
};

/// `referenceFactor` e o fator das cargas e deslocamentos impostos no estado de referencia (deve ficar elastico).
/// Os elementos sao avaliados sem `commit`: o historico deles nao muda.
BucklingResult linearBuckling(AnalysisModel &model, int count, double referenceFactor = 1.0);

} // namespace cbfem
