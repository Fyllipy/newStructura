#pragma once

#include <Eigen/Dense>

/// Material elastoplastico em estado plano de tensao: von Mises com encruamento isotropico linear, retorno implicito e tangente consistente.
/// Unidades coerentes do chamador. Vetores: (xx, yy, xy), com a distorcao em deformacao de engenharia (gamma_xy).
namespace cbfem {

struct J2Material {
    double E {0.0};
    double nu {0.0};
    double yield {0.0};       ///< tensao de escoamento
    double hardening {0.0};   ///< modulo plastico H = d(sigma_y)/d(eps_p equivalente); 0 = elastoplastico perfeito
};

/// Estado convergido em um ponto de integracao.
struct J2State {
    Eigen::Vector3d plasticStrain {Eigen::Vector3d::Zero()};
    double equivalentPlasticStrain {0.0};
};

struct J2Response {
    Eigen::Vector3d stress {Eigen::Vector3d::Zero()};
    Eigen::Matrix3d tangent {Eigen::Matrix3d::Zero()};   ///< d(tensao)/d(deformacao total), consistente com o retorno
    J2State state;                                        ///< estado ao fim do incremento
    bool plastic {false};
    bool converged {true};
    int iterations {0};
};

Eigen::Matrix3d planeStressElasticity(const J2Material &material);

/// Tensao e tangente para a deformacao TOTAL `strain`, partindo do estado convergido `committed` (que nao e alterado).
J2Response integrateJ2(const J2Material &material, const J2State &committed, const Eigen::Vector3d &strain);

double vonMisesPlaneStress(const Eigen::Vector3d &stress);

} // namespace cbfem
