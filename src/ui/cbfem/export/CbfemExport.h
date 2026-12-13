#pragma once
// Exportacao de uma ligacao ou de um no do Structura para o modulo CBFEM (Adendo 11, D1 e D2). So dados: nada do modelo do
// programa e alterado e nenhuma geometria e inventada. O arquivo sai como modelo "custom" sem chapas, com o bloco `source`
// (barras, ligacoes e esforcos do projeto) e a lista do que falta informar. O cbfem_app le `source` e o retira antes do calculo.
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <array>

namespace Structura::Cbfem {

struct ExportConnection {
    int id {0}, nodeId {0}, memberId {0};
    bool atEnd {false};
    int type {0};
    QString typeName, grade;
    QMap<QString, double> values;   ///< como gravados no projeto, com as chaves do projeto
};

struct ExportMember {
    int memberId {0}, nodeI {0}, nodeJ {0};
    QString section, material;
};

struct ExportCombination {
    QString name;
    QHash<int, std::array<double, 12>> localForces;   ///< por barra: N Vy Vz T My Mz na ponta I e depois na J, unidades do projeto
};

struct ExportSource {
    QList<ExportConnection> connections;
    QList<ExportMember> members;
    QList<ExportCombination> combinations;
    double forceToN {1.0};       ///< fator de forca das unidades do projeto para N
    double lengthToMm {1000.0};
    QString noResultsReason;     ///< nao vazio: os esforcos nao valem (sem analise ou desatualizada)
};

enum class CombinationChoice { All, Critical, Chosen };

struct ExportRequest {
    int nodeId {0};
    int connectionId {0};   ///< 0 = todas as ligacoes do no
    CombinationChoice choice {CombinationChoice::Critical};
    QStringList chosen;
};

/// Objeto .cbfem.json (versao 3). Vazio, com o motivo em `error`, se o pedido nao existe.
QJsonObject buildExport(const ExportSource &source, const ExportRequest &request, QString *error = nullptr);

} // namespace Structura::Cbfem
