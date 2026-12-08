#pragma once

// C0 (Proposta C) — ESTADO DA LIGACAO, calculado em memoria e nunca persistido. Um unico servico responde, por ligacao:
//   resistencia (atende / reprova / nao verificavel com categoria e causa / nao calculada),
//   resposta mecanica (curva M-teta, so resistencia, indisponivel, nao calculada),
//   comparacao com o comportamento requerido (por sentido e global),
//   atualizacao (atual / desatualizada), por impressao digital das ENTRADAS (ver `StateContext`).
// Lista, veredito, copia, integridade e glifo 3D leem daqui: nao ha dois calculos de estado. Resistencia e requisito NUNCA viram um unico "OK".

#include "app/ProjectDataTypes.h"
#include "app/services/BaseStiffnessService.h"
#include "app/services/ConnectionMechanicalResponseService.h"
#include "app/services/ConnectionService.h"
#include "design/jointengine/RealVsRequired.h"

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>
#include <optional>

namespace Structura::App::Services {

enum class ResistanceStatus { NotRun, Passes, Fails, Unverifiable };
enum class MechanicalStatus { NotComputed, Unavailable, ResistanceOnly, Curve, StiffnessOnly };   // StiffnessOnly: base de pilar, so Sj,ini sem tracao nos chumbadores
enum class RequirementStatus { NotAssessed, Meets, DoesNotMeet, Indeterminate, NotApplicable };
enum class Freshness { Current, Stale };

/// Selo de uma barra do modelo que entra no calculo (secao, material, aco, comprimento).
struct MemberStamp {
    int memberId {0};
    QString section;                       ///< nome + geometria da secao (o que a ligacao enxerga)
    QString material;                      ///< nome do material
    double youngMPa {0.0};
    double fy {0.0};
    double fu {0.0};
    QString steelName;                     ///< aco efetivo usado pelas ligacoes (do projeto ou da barra)
    double lengthMm {0.0};                 ///< vao / altura do andar (entra em E.I/L e nos limites de rigidez)
    bool continuousAtNode {false};         ///< continuidade da barra no no (apoio continuo)
    double skewDeg {0.0};                  ///< inclinacao em relacao a face do apoio
};

/// TODAS as entradas, alem de `NodeConnection`, de que o estado depende (plano, secao 3). A impressao digital cobre cada uma.
struct StateContext {
    QVector<MemberStamp> members;          ///< viga e apoio da ligacao
    QVector<MemberStamp> storeyMembers;    ///< pilares e vigas do andar do no (Kv/Kp): so entram na impressao digital
    QString storeyFingerprint;             ///< opcional: texto canonico pre-computado de storeyMembers (evita O(N^2) em lotes grandes)
    QVector<Structura::App::ProjectData::NodeConnection> sameNode;   ///< demais ligacoes do mesmo no (somam demanda no apoio)
    int structuralSystem {0};              ///< declaracoes do projeto
    int bracingCondition {0};
    QString defaultSteel;
    bool defaultSteelDeclared {false};
    QString analysisFingerprint;           ///< esforcos da analise e combinacoes
    QString standardEdition {QStringLiteral("NBR 8800:2024")};   ///< norma e coeficientes
    QString engineVersion {QStringLiteral("3")};                  ///< versao do calculo (3: caminhos do rasgamento que faltavam e furo + 2 mm na chapa de extremidade flexivel; resultados salvos antes ficam desatualizados)
    ConnectionService::MemberLookup lookup;   ///< secoes do modelo (divergencias, familias)
};

/// Vocabulario unico: simbolo + palavra, nunca so cor.
struct ConnectionState {
    int connectionId {0};

    // resistencia
    ResistanceStatus resistance {ResistanceStatus::NotRun};
    QString category;                      ///< categoria real do NAO VERIFICAVEL ("PERFIL INCOMPATIVEL +1"); vazia se nao ha
    QString cause;                         ///< causa legivel (1a verificacao reprovada ou nao verificavel)
    int failedCount {0};
    int unverifiableCount {0};
    double eta {0.0};                      ///< aproveitamento (so se Passes ou Fails)
    ConnectionService::UnverifiableCause unverifiableCause {ConnectionService::UnverifiableCause::None};   ///< codigo da causa (botao "Ir para o campo" e logica usam este, nunca o texto)
    QString missingItem;                   ///< item que falta (FALTA INFORMAR), para o selo
    bool dataMissing {false};              ///< derivado do codigo: FALTA INFORMAR ou DADO INVALIDO (ha campo a corrigir)

    // resposta mecanica
    MechanicalStatus mechanical {MechanicalStatus::NotComputed};
    QString mechanicalNote;
    double mjRdKnm {0.0};
    double sjIniKnm {0.0};                 ///< base de pilar (StiffnessOnly): rigidez inicial Sj,ini (kN.m/rad)
    double baseMjRdKnm {0.0};              ///< base de pilar: Mj,Rd com tracao nos chumbadores (EN 1993-1-8, complementar); 0 = nao calculado
    ConnectionService::UnverifiableCause baseMjRdCause {ConnectionService::UnverifiableCause::None};   ///< por que nao calculado (FALTA INFORMAR, LIMITE DO METODO...)
    QString baseMjRdNote;                  ///< memoria (ou o motivo do ⊘) do Mj,Rd da base
    bool baseStiffnessDeclaration {false}; ///< a resposta e a rigidez simplificada de base: a ficha traz a declaracao do metodo e dos desvios

    // requerido
    RequirementStatus requirement {RequirementStatus::NotAssessed};
    QString requirementSummary;
    QString positiveClass;                 ///< "rotulada" | "semirrígida" | "rígida" | ""
    QString negativeClass;
    QString requiredKind;                  ///< comportamento requerido do no (Rigida, Semirrigida, Rotulada); vazio = nao avaliado

    // atualizacao
    Freshness freshness {Freshness::Stale};
    QString fingerprint;                   ///< das entradas no momento do calculo

    /// Resistencia E comportamento requerido: so "atende" quando os dois eixos atendem. Um eixo reprovado/nao verificavel nunca aparece aprovado.
    [[nodiscard]] bool fullyApproved() const
    {
        return resistance == ResistanceStatus::Passes && (requirement == RequirementStatus::Meets || requirement == RequirementStatus::NotApplicable) && freshness == Freshness::Current;
    }
};

/// Entradas de um calculo de estado (o que a interface ja tem a mao).
struct StateInputs {
    StateContext context;
    std::optional<ConnectionService::Forces> forces;     ///< sem esforcos: a resistencia fica "nao calculada"
    double youngMPa {0.0};                              ///< E do aco da viga (0 = desconhecido: resposta mecanica indisponivel)
    /// Comparacao com o requerido, a partir das duas respostas mecanicas; vazio = requerido nao avaliado.
    std::function<std::optional<Structura::Design::JointEngine::DirectionalComparison>(const ConnectionMechanicalBoth &)> requirement;
    bool withMechanical {true};
    /// Pilar do modelo (comprimento, inercia, area, fy) para a classificacao de base 5.2.2.5(2); vazio = nao informado pelo modelo.
    BaseColumnData baseColumn;
};

class ConnectionStateService
{
public:
    /// Estado completo. Os numeros da resistencia sao os de `ConnectionService::evaluate` (nada e recalculado por outro caminho).
    [[nodiscard]] static ConnectionState compute(const Structura::App::ProjectData::NodeConnection &connection, const StateInputs &inputs);
    /// Somente a resistencia (resultado ja avaliado): categoria, causa, contagens.
    [[nodiscard]] static ConnectionState fromEvaluation(const Structura::App::ProjectData::NodeConnection &connection, const ConnectionService::Evaluation &evaluation);
    /// Impressao digital das entradas (secao 3 do plano). Muda quando QUALQUER entrada listada muda.
    [[nodiscard]] static QString fingerprint(const Structura::App::ProjectData::NodeConnection &connection, const StateContext &context);
    /// Texto canonico ordenado de `storeyMembers`, reutilizavel por andar em lotes grandes.
    [[nodiscard]] static QString storeyStampText(const QVector<MemberStamp> &storeyMembers);
    /// E4 (Fase 4 / C6): lista unica de chaves derivadas do modelo ou visuais, ignoradas na impressao digital e no diff de versoes.
    [[nodiscard]] static bool isDerivedOrVisualKey(const QString &key);
    /// Atual se a impressao digital guardada coincide com a das entradas de agora.
    [[nodiscard]] static Freshness freshness(const ConnectionState &state, const Structura::App::ProjectData::NodeConnection &connection, const StateContext &context);

    // vocabulario (simbolo + palavra)
    [[nodiscard]] static QString idLabel(int connectionId);                        ///< DE-1: "L-001"
    [[nodiscard]] static QString resistanceChip(const ConnectionState &state);     ///< DE-1: resistanceText + razao quando houve calculo ("✔ atende 0,89")
    [[nodiscard]] static QString stiffnessMethodNote(const ConnectionState &state);///< declaracao do metodo da rigidez; vazia sem curva M-teta
    [[nodiscard]] static QString resistanceText(const ConnectionState &state);       ///< "✔ atende" | "✖ reprova (+N não verificáveis)" | "▲ não verificável — CATEGORIA" | "○ não calculada"
    [[nodiscard]] static QString mechanicalText(const ConnectionState &state);       ///< "◐ só resistência (Mj,Rd …)" | "● curva M–θ" | "— indisponível" | "○ não calculada"
    [[nodiscard]] static QString requirementText(const ConnectionState &state);      ///< "✔ atende ao requerido" | "✖ não atende ao requerido" | "▲ indeterminado" | "—"
    [[nodiscard]] static QString freshnessText(Freshness freshness);                 ///< "⟳ desatualizada" | "" (atual)
    /// Rotulo geral da ligacao (lista, statusText, 3D): nunca "aprovada" se algum eixo nao atende.
    [[nodiscard]] static QString overallText(const ConnectionState &state);
    /// ESTADO VISUAL unico (lista, gerenciador, 3D e legenda): um simbolo, uma cor e uma palavra por estado.
    enum class VisualState { Meets, Attention, Fails, Unverifiable, NotCalculated, Stale, Indeterminate };
    [[nodiscard]] static VisualState visualState(const ConnectionState &state);
    [[nodiscard]] static QString visualSymbol(VisualState v);      ///< ✔ ▲ ✖ ⊘ ○ ⟳
    [[nodiscard]] static QString visualColorHex(VisualState v);    ///< #3caa5a #e6b428 #cd3232 #8c5ab4 #96a0b0 #4678be
    [[nodiscard]] static QString visualColorName(VisualState v);
    [[nodiscard]] static QString visualWord(VisualState v);
    /// Valor do glifo 3D na escala de ConnectionSolids (CO1): 0 = cinza (nao verificavel, nao calculada ou desatualizada: nunca vermelho), 0,85 = ambar (atende a
    /// resistencia mas NAO ao requerido, ou requerido indeterminado: nunca verde), aproveitamento real (<= 1) quando atende aos dois, > 1 (vermelho) so se REPROVA.
    [[nodiscard]] static double glyphValue(const ConnectionState &state);
    /// Legenda do glifo 3D (HTML): cor + simbolo + palavra para cada estado. As cores sao as de `ConnectionSolids::color`.
    [[nodiscard]] static QString legendHtml();
    /// Simbolo do estado geral para legendas e listas: ✔ atende, ✖ reprova, ▲ nao verificavel / nao atende ao requerido, ○ nao calculada, ⟳ desatualizada.
    [[nodiscard]] static QString glyphSymbol(const ConnectionState &state);
    /// Veredito do requerido para o memorial (separado da resistencia).
    [[nodiscard]] static ConnectionService::RequirementVerdict requirementVerdict(const ConnectionState &state);
    /// Rotulo pela causa: FALTA INFORMAR (+ item), DADO INVALIDO, LIMITE DO METODO ou a categoria real.
    [[nodiscard]] static QString unverifiableLabel(const ConnectionState &state);
};

} // namespace Structura::App::Services
