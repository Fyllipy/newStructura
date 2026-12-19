#pragma once

// Leitura do result.json do cbfem_host (esquema structura.cbfem.result, v2) e do resumo de um .vtu. So leitura: nenhuma logica de calculo aqui.
// Campo ausente fica AUSENTE (std::optional vazio / lista vazia) e a tela mostra "⊘", nunca zero (INTERFACE_ESPEC.md, mapa tela -> result.json).

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace Structura::Cbfem {

struct MomentPoint {
    double moment {0.0};     ///< N mm
    double rotation {0.0};   ///< rad
};

struct RigidityData {
    double mjRd {0.0}, sjIni {0.0}, phiCd {0.0}, secantTwoThirds {0.0}, med {0.0};
    bool medReached {false}, aboveTwoThirds {false};
    std::optional<double> phiEd, secantEd;
    std::vector<MomentPoint> points;
    // classificacao (so quando a entrada a pediu)
    bool hasClassification {false};
    QString className, rule;
    std::optional<double> stiffnessUsed, pinnedLimit, rigidLimit, globalStiffness;
    QStringList notes;
};

struct BoltData {
    QString group;
    int position {0};
    double force {0.0}, ratio {0.0};
    double shear {0.0}, bearingRatio {0.0}, punchingRatio {0.0}, slipRatio {0.0};
};

struct WeldData {
    QString id;
    double maxEquivalentPlasticStrain {0.0};
    double maxEquivalentStress {0.0};
    double stressRatio {0.0};
};

struct ConcreteData {
    double maxStress {0.0}, peakStress {0.0}, bearingRatio {0.0};
};

struct PlateSummaryData {
    double maxPlasticStrain {0.0}, maxEquivalentStress {0.0}, stressRatio {0.0};
};

struct PlateItemData {
    QString id;
    double maxEquivalentStress {0.0}, maxPlasticStrain {0.0}, stressRatio {0.0}, strainRatio {0.0};
};

struct CaseData {
    QString id, governing;
    double utilization {0.0}, loadFactorAtLimit {0.0}, equilibriumError {0.0};
    std::vector<BoltData> bolts;
    std::optional<RigidityData> rigidity;
};

struct ResultData {
    bool valid {false};
    QString error;            ///< por que nao leu (arquivo ausente, JSON invalido, esquema desconhecido)
    QString status;           ///< ok | unverifiable | failed
    QString failure;
    bool indicative {true};
    QString thicknessRule, strainMeasure;
    double strainLimit {0.0};
    QStringList assumptions, warnings;
    std::vector<QString> unverifiable;   ///< "caminho: mensagem"
    std::optional<double> utilization, loadFactorAtLimit, alphaCr;
    QString governing, governingCase;
    std::vector<CaseData> cases;
    std::vector<QString> weldIds;
    std::vector<double> weldStrains;
    std::vector<WeldData> welds;
    std::optional<ConcreteData> concrete;
    std::optional<PlateSummaryData> plates;
    std::vector<PlateItemData> plateItems;
    QString engine;
    QString failureCode;   ///< v3: timeout | maxSteps | noConvergence | cancelled | failed (so com status failed)
    // v3: selo de validacao (Adendo 10, 1.2)
    bool hasReference {false};
    QString referenceStatus, referenceCaseId, referenceVerdict, referenceReason;   ///< status: validated | attention | indicative
    bool referenceInDomain {false};
    double referenceDifferencePercent {0.0}, referenceDistance {0.0};
};

ResultData parseResult(const QJsonObject &root);
ResultData readResultFile(const QString &path);

struct VtuSummary {
    bool valid {false};
    QString error;
    int points {0}, cells {0};
    QStringList pointArrays, cellArrays;
};

/// So o cabecalho XML (contagens e nomes dos campos); os dados anexados em binario nao sao lidos nesta etapa.
VtuSummary readVtuSummary(const QString &path);

} // namespace Structura::Cbfem
