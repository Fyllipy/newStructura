#pragma once

#include "analysis.h"
#include "shell_ep.h"

#include <array>
#include <optional>

/// Elementos do motor: casca, contato no-no e parafuso. Unidades coerentes do chamador (N, mm, MPa).
namespace cbfem {

// ---------------------------------------------------------------- casca

class ShellElement : public Element {
public:
    ShellElement(const std::array<int, 4> &nodes, const std::array<fem::Vec3, 4> &coordinates, const ShellEpSection &section);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;
    void commit() override;
    bool geometricStiffness(Eigen::MatrixXd &out) const override;
    const ShellEpState &state() const { return m_committed; }
    const ShellEpSection &section() const { return m_section; }
    double maxEquivalentPlasticStrain() const { return m_maxPlastic; }       ///< do estado confirmado
    double maxEquivalentStress() const { return m_maxStress; }               ///< tensao de von Mises maxima (MPa), estado confirmado
    double maxPrincipalMembraneStrain() const { return m_maxMembrane; }      ///< do estado confirmado
    const std::array<int, 4> &nodes() const { return m_nodes; }

private:
    std::array<int, 4> m_nodes;
    fem::ShellFrame m_frame;
    fem::Mat24 m_transform;
    ShellEpSection m_section;
    ShellEpCache m_cache;
    ShellEpState m_committed, m_trial;
    double m_maxPlastic {0.0}, m_maxStress {0.0}, m_maxMembrane {0.0}, m_trialPlastic {0.0}, m_trialStress {0.0}, m_trialMembrane {0.0};
};

// ---------------------------------------------------------------- contato no-no (D3), sem atrito

/// Folga = folga inicial + normal . (u_b - u_a). Penalidade quando a folga <= 0. `nodeA` < 0: apoio rigido fixo.
class ContactElement : public Element {
public:
    ContactElement(int nodeA, int nodeB, const fem::Vec3 &normalFromAToB, double initialGap, double stiffness);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;
    double force() const { return m_force; }   ///< compressao (>= 0) da ultima avaliacao
    bool grounded() const { return m_ground; }

private:
    bool m_ground;
    fem::Vec3 m_normal;
    double m_gap, m_stiffness, m_force {0.0};
};

// ---------------------------------------------------------------- elo rigido (esforcos de extremidade)

/// Elo rigido por penalidade entre um no mestre M e um no escravo S: u_S = U_M + Theta_M x r e theta_S = Theta_M, com r = x_S - x_M
/// (pequenas rotacoes). Linear. A secao de uma borda carregada se move como corpo rigido junto do mestre, onde atua a resultante.
class RigidLinkElement : public Element {
public:
    RigidLinkElement(int master, int slave, const fem::Vec3 &arm, double translationStiffness, double rotationStiffness);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;

private:
    Eigen::MatrixXd m_k;
};

/// Mola de rotacao linear em torno de `axis` entre dois nos: estabilizacao numerica da articulacao que uma linha de solda deixa
/// na chapa soldada (rotacao em torno da propria linha). Rigidez minuscula; nao representa resistencia do cordao.
class RotationSpringElement : public Element {
public:
    RotationSpringElement(int nodeA, int nodeB, const fem::Vec3 &axis, double stiffness);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;

private:
    Eigen::MatrixXd m_k;
};

// ---------------------------------------------------------------- parafuso (D8: diagrama do livro CBFEM, cap. 3.5 a 3.7)

struct BoltLaw {
    double tensionStiffness {0.0};    ///< k = E As / Lb
    double tensionResistance {0.0};   ///< Ft,Rd, calculada pelo chamador (norma e gamas dele)
    double c1 {0.0};                  ///< rigidez plastica = c1 k
    double c2 {0.0};                  ///< alongamento ultimo = c2 vezes o de escoamento
    double shearStiffness {0.0};      ///< 0 = parafuso sem cisalhamento
    double shearResistance {0.0};     ///< Fv,Rd
    /// forca de protensao, aplicada como forca na fase de protensao; ao fim dela o alongamento e travado.
    /// Tem de ser menor que Ft,Rd. Cisalhamento por atrito nao esta modelado (atrito: M2).
    double preload {0.0};
    /// folga do furo: deslizamento (modulo) ate o parafuso encostar nas duas chapas. Antes dela so resta uma rigidez numerica
    /// minuscula (`kGapRegularization` vezes Kv) para a analise nao ter mecanismo. 0 = sem folga (comportamento anterior).
    double slipGap {0.0};
    /// NBR 8800:2024, 6.3.3.4: (Ft/FtRd)^2 + (Fv/FvRd)^2 <= 1 (modo produto). falso = reta da EN (eq. 3.6.1, modo comparacao).
    bool quadratic {false};
};

/// c1 e c2 (eq. 3.5.3 e 3.5.5) a partir do escoamento Re, da ruptura Rm, do alongamento A (fracao) e de E.
void boltDuctility(double yield, double ultimate, double elongation, double youngs, double &c1, double &c2);

/// Rigidez ao cisalhamento do parafuso associando k11 (fuste) e k12 (esmagamento nas chapas A e B) em serie (EN 1993-1-8, Tab. 6.11).
double boltShearStiffnessEn(double diameter, double fub, double tA, double fuA, double tB, double fuB, double e1, double p1);

/// Rigidez de Winkler por unidade de area (MPa/mm = N/mm^3) do apoio em bloco de concreto (CBFEM: Ec / ((1,65 + nu) sqrt(Aeff)) * (1/(h/(0,5 d) + 0,3) + 1)).
double concreteWinklerStiffness(double Ec, double nu, double Aeff, double height, double diameter);

struct BoltResponse {
    double tension {0.0};
    double shear {0.0};
    Eigen::Matrix2d jacobian {Eigen::Matrix2d::Zero()};   ///< d(tracao, cisalhamento) / d(alongamento, deslizamento)
    /// deformacao em relacao a superficie ultima: 1 = resistencia atingida; > 1 = capacidade de deformacao excedida
    double deformationRatio {0.0};
    /// max(Ft/FtRd, Fv/FvRd + Ft/(1,4 FtRd)) (eq. 3.6.1)
    double forceRatio {0.0};
};

/// Superficies regradas das figuras 3.6.2 e 3.6.3. `elongation` ja inclui o da protensao; `slip` >= 0.
/// Lei sem descarregamento elastico: valida para carregamento monotonico.
BoltResponse boltResponse(const BoltLaw &law, double elongation, double slip);

/// Haste entre dois conjuntos de nos (media dos deslocamentos de cada conjunto). Conjunto `nutNodes` vazio: apoio rigido.
/// `axis`: do lado da porca para o lado da cabeca.
/// Rigidez numerica dentro da folga do furo, em fracao da rigidez ao cisalhamento do parafuso.
constexpr double kGapRegularization = 1e-4;

class BoltElement : public Element {
public:
    /// `shearPlane` (duas chapas com cisalhamento): distancia, ao longo do eixo e com sinal, do plano medio dos nos da cabeca e dos da porca
    /// ate o plano de corte comum. Cada lado leva o seu deslocamento ate la (u + rotacao x braco): sem isso um giro de corpo rigido produz
    /// deslizamento e o cortante passa de uma chapa a outra sem o binario F x d.
    BoltElement(const std::vector<int> &headNodes, const std::vector<int> &nutNodes, const fem::Vec3 &axis, const BoltLaw &law,
                const std::optional<std::array<double, 2>> &shearPlane = std::nullopt);
    void evaluate(const Eigen::VectorXd &u, const Stage &stage, ElementEvaluation &out) override;
    bool symmetricTangent() const override { return m_law.shearStiffness <= 0.0; }
    bool requiresPreloadPhase() const override { return m_law.preload > 0.0; }
    void commit() override { m_lock = m_trialLock; }
    const BoltResponse &response() const { return m_last; }
    bool grounded() const { return m_nuts == 0; }
    /// Folga no furo com cisalhamento: a rigidez cresce de repente quando o parafuso encosta.
    bool hasClearance() const { return m_law.slipGap > 0.0 && m_law.shearStiffness > 0.0; }
    /// Direcao global do deslizamento da cabeca em relacao a porca (nula sem deslizamento).
    const fem::Vec3 &slipDirection() const { return m_slip; }

private:
    int m_heads, m_nuts, m_stride {3};
    std::array<double, 2> m_lever {0.0, 0.0};   // braco ate o plano de corte: cabeca, porca
    fem::Vec3 m_axis;
    BoltLaw m_law;
    BoltResponse m_last;
    fem::Vec3 m_slip {fem::Vec3::Zero()};
    double m_lock {0.0}, m_trialLock {0.0};   // alongamento introduzido pela protensao
};

} // namespace cbfem
