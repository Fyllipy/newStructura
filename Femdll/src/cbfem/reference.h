#pragma once

#include "joint_model.h"

#include <string>
#include <vector>

/// Selo "validado contra calculo manual" com dominio de validade (Adendo 10, 1.2). O nucleo nao conhece tipologia: cada caso de
/// referencia (docs/cbfem/CASOS_REFERENCIA.md) guarda o vetor de parametros do modelo que foi comparado com o calculo manual; o
/// DOMINIO de uma tipologia e a caixa envolvente (minimo e maximo de cada parametro) dos seus casos. Fora dela, ou com veredito
/// ATENCAO, o resultado e INDICATIVO e o texto diz o motivo.
namespace cbfem {

/// Impressao digital do modelo SEM tipologia, origem, assinatura, casos de carga e premissas. Um modelo que veio de um gerador leva a
/// assinatura da hora da geracao; se a impressao difere, o modelo foi editado fora do gerador (nao e protecao contra fraude: so
/// distingue "editado" de "gerado").
std::string modelFingerprint(const JointModel &model);

/// Nomes e valores dos parametros que definem o dominio (mesma ordem). Opcional ausente = -1.
std::vector<std::string> referenceFeatureNames();
std::vector<double> referenceFeatures(const JointModel &model);

struct ReferenceCase {
    std::string id;           ///< p. ex. "tstub-tf20-m4"
    std::string typology;     ///< id do template
    std::string verdict;      ///< "VALIDADO" | "ATENCAO"
    double differencePercent {0.0};   ///< (CBFEM - manual) / manual, medida (b)
    std::string manual;       ///< de onde vem a referencia manual
    std::vector<double> features;
};

const std::vector<ReferenceCase> &referenceCases();

/// Adendo 11-C e decisao do dono (14/12/2026): enquanto a divida de mutacao do selo (reference.cpp e rigidity.cpp) tiver sobrevivente
/// real, nenhum resultado sai VALIDADO nem ATENCAO. Paga em 14/12/2026: restam so equivalentes (docs/cbfem/DIVIDA_MUTACAO.md)
inline constexpr bool kSealDebtPaid = true;

/// 14/12/2026: o elemento de parafuso foi corrigido (plano de corte comum, com rotacoes). Ate o dono aprovar a tabela antes x depois
/// (CASOS_REFERENCIA.md, 1.23), todo modelo com parafuso sai INDICATIVO, "a revalidar". O veredito dos casos nao muda.
inline constexpr bool kBoltSealsApproved = false;

struct ReferenceAssessment {
    std::string status {"indicative"};   ///< "validated" | "attention" | "indicative"
    std::string caseId;                  ///< caso mais proximo da mesma tipologia; vazio = nenhum
    std::string verdict {"nenhum"};      ///< veredito do caso mais proximo: VALIDADO | ATENCAO | nenhum
    bool inDomain {false};
    double distanceToDomain {0.0};       ///< maior excesso relativo fora da caixa; 0 = dentro
    double differencePercent {0.0};
    bool fromGenerator {false};          ///< modelo de gerador, nao editado depois
    std::string reason;                  ///< por que e INDICATIVO (vazio quando validado)
    std::vector<std::string> outside;    ///< parametros fora do dominio
};

ReferenceAssessment assessReference(const JointModel &model);

/// Estado e motivo a partir do caso mais proximo (caseId, verdict, differencePercent) e do dominio (inDomain, outside).
void classifyVerdict(ReferenceAssessment &assessment);

/// Texto de estado para a tela e o memorial (ASCII; a interface acentua).
std::string referenceStatusText(const ReferenceAssessment &assessment);

} // namespace cbfem
