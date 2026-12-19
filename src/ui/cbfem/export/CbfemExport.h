#pragma once
// Exportacao de uma ligacao ou de um no do Structura para o modulo CBFEM (Adendo 11, D1 e D2). So dados: nada do modelo do
// programa e alterado e nenhuma geometria e inventada. O arquivo sai como modelo "custom" sem chapas, com o bloco `source`
// (barras, ligacoes e esforcos do projeto) e a lista do que falta informar. O cbfem_app le `source` e o retira antes do calculo.
#include <QHash>
#include <QJsonObject>
#include <functional>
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
    // dados do projeto para o modulo desenhar o no e preencher os modelos; 0 ou vazio = nao informado (nao vai para o arquivo)
    QString family;
    QMap<QString, double> geometry;        ///< dimensoes da secao em mm, com as chaves do projeto (d, bf, tf, tw...)
    std::array<double, 3> direction {};    ///< unitario, do no exportado para a outra ponta
    std::array<double, 3> depthAxis {};    ///< eixo local y (altura da secao), global
    std::array<double, 3> offsetMm {};     ///< excentricidade do eixo da secao no no, em mm (global)
    double lengthMm {0.0}, youngMpa {0.0}, fyMpa {0.0}, fuMpa {0.0}, poisson {0.0};
};

struct ExportCombination {
    QString name;
    QHash<int, std::array<double, 12>> localForces;   ///< por barra: N Vy Vz T My Mz na ponta I e depois na J, unidades do projeto
};

struct ExportCope {
    bool top {true};
    double length {0.0}, depth {0.0};   ///< mm
};

/// Uma ligacao que o no pode ter: a ja gravada no projeto (connectionId > 0) ou uma tipologia compativel montada pelo Structura com as
/// dimensoes padrao dele. A malha 3D e a mesma da vista do Structura, em mm, relativa ao no.
struct ExportOption {
    int connectionId {0}, memberId {0}, type {0}, baseType {0};
    bool atEnd {false};
    QString typeName, group;
    QMap<QString, double> values;
    QStringList parts;              ///< chapas, parafusos e soldas, em texto
    QList<double> points;           ///< x y z
    QList<int> triangles, colors;   ///< 3 indices e 3 componentes RGB por triangulo
    double trimMm {0.0};            ///< onde o perfil da barra comeca, a partir do no
    QList<ExportCope> copes;
};

struct ExportSource {
    QList<ExportConnection> connections;
    std::function<QList<ExportOption>(int nodeId)> optionsForNode;   ///< vazio = o projeto nao oferece tipologias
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
