#pragma once
// Escolha do que exportar (Adendo 11, D3): no, ligacao e combinacoes. Grava o arquivo de troca numa pasta temporaria do usuario.
#include "CbfemExport.h"

#include <QComboBox>
#include <QDialog>
#include <QListWidget>

#include <optional>

namespace Structura::Cbfem {

/// Grava o pedido em `folder`/no<N>.cbfem.json. Vazio, com o motivo, se nao puder.
QString writeExport(const ExportSource &source, const ExportRequest &request, const QString &folder, QString *error = nullptr);

class CbfemExportDialog final : public QDialog
{
public:
    explicit CbfemExportDialog(const ExportSource &source, QWidget *parent = nullptr);

    [[nodiscard]] QComboBox *nodes() const { return m_nodes; }
    [[nodiscard]] QComboBox *connections() const { return m_connections; }
    [[nodiscard]] QComboBox *choice() const { return m_choice; }
    [[nodiscard]] QListWidget *combinations() const { return m_combinations; }
    [[nodiscard]] ExportRequest request() const;
    [[nodiscard]] bool openWithoutExporting() const { return m_without; }

private:
    void showConnections();

    ExportSource m_source;
    QComboBox *m_nodes {nullptr}, *m_connections {nullptr}, *m_choice {nullptr};
    QListWidget *m_combinations {nullptr};
    bool m_without {false};
};

/// Botao CBFEM: com um no selecionado no modelo exporta direto (combinacoes criticas); sem selecao, o dialogo de escolha.
std::optional<QString> launchExport(const ExportSource &source, int selectedNodeId, QWidget *parent);
/// Para o botao do programa: nullopt = cancelado; vazio = abrir o modulo sem arquivo; senao o arquivo gravado.
std::optional<QString> runExportDialog(const ExportSource &source, QWidget *parent);

} // namespace Structura::Cbfem
