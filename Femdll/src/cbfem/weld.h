#pragma once

#include "analysis.h"
#include "fem_types.h"

/// Solda como interface elastoplastica (D4) entre dois nos, representando um trecho de cordao.
/// Tensoes na secao da garganta: normal (sigma), transversal (tau_t) e longitudinal (tau_l).
/// Superficie de escoamento: sqrt(sigma^2 + b (tau_t^2 + tau_l^2)) <= Y.
///  - modo produto (NBR 8800:2024, Tabela 9, filete): b = 1 e Y = 0,6 fw / gamma_w2 (resultante vetorial na garganta);
///    o acrescimo direcional de 6.2.5.2 NAO e aplicado (ali vale so para acoes no plano do grupo).
///  - modo comparacao (EN 1993-1-8, metodo direcional): b = 3 e Y = fu / (beta_w gamma_M2).
/// O metal-base e as rupturas nao capturadas continuam verificados analiticamente (D7).
namespace cbfem {

struct WeldLaw {
    double throat {0.0};             ///< garganta efetiva a
    double normalStiffness {0.0};    ///< por unidade de area: tensao / deslocamento relativo
    double shearStiffness {0.0};
    double limit {0.0};              ///< Y
    double shearFactor {1.0};        ///< b
    double hardening {0.0};          ///< dY / d(deformacao plastica equivalente)
    double strainLimit {0.05};       ///< deformacao plastica equivalente limite (D6, PROVISORIO)
    double normalLimit {0.0};        ///< > 0: |sigma| <= este valor, alem da superficie (EN 1993-1-8, 4.5.3.2); 0 = sem
    bool bothThroatSides {false};    ///< avalia as duas inclinacoes de +-45 graus da garganta e usa a desfavoravel (EN 1993-1-8, 4.5.3.2)
};

/// Rigidez PROVISORIA da interface: o cordao deforma-se numa altura igual a garganta (E/a normal e G/a em cisalhamento).
WeldLaw weldLaw(double throat, double youngs, double poisson, double limit, double shearFactor);

class WeldElement : public Element {
public:
    /// `offsetA`/`offsetB`: do no ate o ponto do cordao (bracos rigidos). `normal` da garganta e direcao `longitudinal` do cordao.
    /// `length`: comprimento de cordao representado. `nodeA` < 0: apoio rigido (offsetA ignorado).
    WeldElement(int nodeA, int nodeB, const fem::Vec3 &offsetA, const fem::Vec3 &offsetB, const fem::Vec3 &normal, const fem::Vec3 &longitudinal,
                double length, const WeldLaw &law);
    /// Tira do no A a parcela da rotacao em torno de `axis` (rotacao no plano da casca, que e artificial: dof de perfuracao).
    /// Necessario quando o braco ate o no da base tem parcela no plano (solda oblíqua, ligacao ao no mais proximo).
    void ignoreRotationAbout(const fem::Vec3 &axis);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;
    void commit() override;

    Eigen::Vector3d stress() const { return m_stress; }   ///< (sigma, tau_t, tau_l) da ultima avaliacao
    double area() const { return m_area; }                ///< area tributaria a * L do trecho de cordao
    const WeldLaw &law() const { return m_law; }
    double limit() const { return m_law.limit; }          ///< resistencia Y da garganta (MPa)
    double equivalentPlasticStrain() const { return m_equivalent; }   ///< do estado confirmado

private:
    bool m_ground;
    WeldLaw m_law;
    double m_area;
    Eigen::MatrixXd m_b;   // deslocamento relativo no sistema da garganta, a partir dos dofs
    Eigen::Vector3d m_plastic {Eigen::Vector3d::Zero()}, m_trialPlastic {Eigen::Vector3d::Zero()}, m_stress {Eigen::Vector3d::Zero()};
    double m_equivalent {0.0}, m_trialEquivalent {0.0};
};

} // namespace cbfem
