#pragma once

// INCREMENTO 2: o que o programa REALMENTE oferece para cada tipologia de ligação — separado em quatro capacidades independentes, sem restringir a escolha:
//   (1) configurável (o módulo paramétrico define seus componentes);
//   (2) dimensionamento normativo disponível (há verificações de resistência);
//   (3) modelo mecânico disponível (há modelo fundamentado de rigidez/resistência da ligação, hoje o método dos componentes EN para algumas tipologias);
//   (4) geração de curva M–θ disponível (só onde há modelo mecânico que a produz).
// A lista é a MESMA do configurador existente (tipos legados + `ConnectionCatalog`); nada é duplicado. As capacidades vêm de `ConnectionCatalog`, do serviço
// de componentes e do adaptador do JME (`JointTopologyAdapter::mechanicalCapability`). O comportamento requerido NÃO filtra a lista.

#include "app/ProjectDataTypes.h"
#include "design/jointengine/Capability.h"

#include <QString>
#include <QVector>

#include <map>
#include <set>
#include <string>
#include <vector>

namespace Structura::App::Services {

struct TypologyRow {
    int type {0};                 ///< id do configurador (tipo legado 0..7 ou id >= 100 do catálogo)
    QString name;
    QString group;
    bool configurable {true};
    bool normativeDesign {false};
    Structura::Design::JointEngine::ValidityStatus mechanical {Structura::Design::JointEngine::ValidityStatus::NotYetAvailable};
    std::string mechanicalModelId;   ///< vazio se não há modelo mecânico
    bool momentRotation {false};     ///< curva M–θ disponível (só com modelo mecânico que a produz)
    bool mechanicalValidated {false};///< modelo mecânico (rigidez e curva M–θ) validado e liberado ao usuário: ver TypologyCapabilityService::mechanicalModelValidated
    std::string justification;
    std::vector<std::string> missingFoundations;
};

/// Ligação já definida no nó (módulo paramétrico) com o que o JME deriva dela.
struct DefinedConnection {
    int id {0};
    int memberId {0};
    int type {0};
    QString typeName;
    std::string topologyStatus;       ///< Complete | Partial | Unavailable
    int topologyGaps {0};
    Structura::Design::JointEngine::ValidityStatus mechanical {Structura::Design::JointEngine::ValidityStatus::NotYetAvailable};
    bool momentRotation {false};
    std::string mechanicalModelId;    ///< modelo que responde (EnComponentMethod | NbrResistanceOnly | vazio)
    std::string fingerprint;          ///< CFP (12 primeiros caracteres)
};

/// Metodo pelo qual a ligacao e analisada: agrupa o seletor de tipologias e o gerenciador. A ordem dos valores e a ordem de exibicao.
enum class AnalysisMethod {
    MechanicalModel = 0,   ///< modelo mecanico validado (resistencia, rigidez, curva M-theta; bases: so a rigidez inicial sem tracao)
    AnalyticalNbr = 1,     ///< verificacao analitica (NBR e normas de referencia): so resistencia
    Numerical = 2          ///< reservado a ligacoes que so existam numericamente (segunda etapa): nenhuma no catalogo
};

class TypologyCapabilityService
{
public:
    /// Todas as tipologias configuráveis (tipos legados do configurador + catálogo), cada uma com as quatro capacidades.
    [[nodiscard]] static std::vector<TypologyRow> list();
    /// Capacidades de uma tipologia (tipo legado ou id do catálogo).
    [[nodiscard]] static TypologyRow row(int type);
    /// Modelo mecânico completo (Sj,ini, curva M–θ, classificação) validado contra fonte independente e liberado ao usuário. Conjunto = decisão do dono (rodada R7):
    /// 7, 135, 144, 145, 146, 147 e as bases 4, 172, 173 (domínio sem tração, já delimitado pelo serviço de bases). Falso para todas as demais: elas só verificam resistência.
    /// Registro DERIVADO de flags por família (nao ha lista de ids para editar): cada tipologia pertence a uma familia (`familyOf`) e a categoria vem da flag mecanica da familia.
    /// As flags mecanicas das familias completas e das bases sem tracao sao verdadeiras; todas as demais, falsas. A categoria e SO mecanica (rigidez, curva, classe): liberar a
    /// RESISTENCIA de uma familia (TubularEn::releasedToUser, flags de resistencia) nao a move; BaseResistanceService::releasedToUser (bases com tracao) tambem nao altera a
    /// categoria das bases, que continuam validadas pelo Sj,ini do dominio sem tracao.
    [[nodiscard]] static bool mechanicalModelValidated(int type);
    [[nodiscard]] static std::string familyOf(int type);
    /// Flags mecanicas por familia (nome -> liberada). Mutavel para testes e para a decisao do dono.
    [[nodiscard]] static std::map<std::string, bool> &mechanicalFamilyFlags();
    /// Flags por familia do bloco COMPLEMENTAR de analise numerica (CBFEM) na ficha: todas desligadas; so a decisao do dono liga uma. Nao muda o grupo.
    [[nodiscard]] static std::map<std::string, bool> &numericalFamilyFlags();
    /// Modelo mecanico validado ou verificacao analitica; a analise numerica complementar nao tira a tipologia do grupo.
    [[nodiscard]] static AnalysisMethod methodOf(int type);
    [[nodiscard]] static QString methodTitle(AnalysisMethod method);
    /// O que a ligacao entrega, em texto para o painel de descricao.
    [[nodiscard]] static QString deliversText(int type);
    /// Descreve as ligações cadastradas no nó pelo JME (topologia derivada, capacidade, fingerprint). `memberIdsAtNode` = barras que chegam ao nó.
    [[nodiscard]] static std::vector<DefinedConnection> describeAtNode(const QVector<Structura::App::ProjectData::NodeConnection> &connections, int nodeId,
                                                                       const std::vector<int> &memberIdsAtNode, double beamYoungModulusMPa);
};

} // namespace Structura::App::Services
