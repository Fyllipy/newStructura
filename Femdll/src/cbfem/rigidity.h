#pragma once

#include <optional>
#include <string>
#include <vector>

/// Curva momento-rotacao da ligacao, rigidez e classificacao (Adendo 7, 2.3 e 2.4). Funcoes puras sobre numeros: o resultado e
/// sempre INDICATIVO.
///
/// Como a rotacao e medida: a borda carregada se move como corpo rigido junto do no mestre (elo rigido); a outra borda e o apoio
/// (barra que fica fixa). A rotacao da ligacao e a do no mestre em torno do eixo do momento aplicado, em rad.
namespace cbfem {

struct RotationPoint {
    double moment {0.0};     ///< N mm
    double rotation {0.0};   ///< rad
};

struct RigidityResult {
    bool valid {false};
    std::string reason;
    double mjRd {0.0};               ///< momento resistente: o do passo em que o criterio de capacidade e atingido
    double sjIni {0.0};              ///< inclinacao do primeiro trecho com rotacao
    double phiCd {0.0};              ///< rotacao em Mj,Rd (interpolada)
    double secantTwoThirds {0.0};    ///< M / phi em 2/3 de Mj,Rd: o Si da NBR 8800:2024, 6.1.2.1
    double med {0.0};                ///< momento de calculo (o do caso)
    bool medReached {false};         ///< MEd <= Mj,Rd: ha ponto de MEd na curva
    bool aboveTwoThirds {false};     ///< MEd > 2/3 Mj,Rd
    double phiEd {0.0};
    double secantEd {0.0};           ///< rigidez secante em MEd
    std::vector<RotationPoint> points;
};

/// `points`: crescentes em momento, a partir da origem; o ultimo ja passou do limite. `limitMoment` = Mj,Rd; `designMoment` = MEd.
RigidityResult analyzeMomentRotation(const std::vector<RotationPoint> &points, double limitMoment, double designMoment);

enum class StiffnessNorm { Nbr8800, En1993 };
enum class JointClass { Pinned, SemiRigid, Rigid };

/// Tipologia para o eta da EN 1993-1-8, Tab. 5.2 (PROVISORIO)
enum class ConnectionKind { Welded, BoltedEndPlate, BoltedAngleCleats, BasePlate };

/// Tab. 5.2: viga-pilar (`beamToColumn`) ou outras (viga-viga, emendas, bases). Vazio = a tabela nao traz valor (nao inferido).
std::optional<double> defaultEta(ConnectionKind kind, bool beamToColumn);

struct ClassificationInput {
    StiffnessNorm norm {StiffnessNorm::Nbr8800};
    double beamStiffness {0.0};        ///< E Iv / Lv da viga ligada, N mm / rad
    bool braced {false};               ///< so EN: sistema de contraventamento reduz o deslocamento horizontal em 80 % ou mais (kb = 8)
    bool storeyRatioOk {true};         ///< Kv / Kp >= 0,1 no andar (NBR 6.1.2.2; EN Fig. 5.4); falso => no maximo semirrigida
    std::optional<double> eta;         ///< so EN: coeficiente de modificacao da rigidez; prevalece sobre a tabela
    std::optional<ConnectionKind> connection;   ///< so EN: sem `eta`, o padrao vem da Tab. 5.2 por tipologia (PROVISORIO)
    bool beamToColumn {true};
};

struct Classification {
    bool valid {true};
    std::string reason;
    JointClass kind {JointClass::SemiRigid};
    double stiffnessUsed {0.0};        ///< NBR: Si em 2/3 de Mj,Rd; EN: Sj,ini
    double pinnedLimit {0.0}, rigidLimit {0.0};
    bool hasGlobalStiffness {false};
    double globalStiffness {0.0};      ///< para a analise elastica global; ver `rule`
    std::string rule;                  ///< norma e regra usadas
    bool indicative {true};
    std::vector<std::string> notes;
};

Classification classifyJoint(const RigidityResult &rigidity, const ClassificationInput &input);

const char *jointClassName(JointClass kind);

} // namespace cbfem
