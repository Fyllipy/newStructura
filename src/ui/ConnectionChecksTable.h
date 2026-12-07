#pragma once

// A4 (Fase 3) — verificacoes da ligacao em TABELA: verificacao, norma, solicitacao/adotado, resistencia/limite, razao com barra e estado, ordenadas pela razao
// (a mais critica primeiro). Cada linha expande o memorial da verificacao (formulas e valores substituidos). Nada e recalculado aqui: so apresenta `Check`.

#include "design/Connections.h"

#include <QTreeWidget>

#include <vector>

namespace Structura::UI {

class ConnectionChecksTable final : public QTreeWidget
{
    Q_OBJECT

public:
    enum Column { kName, kClause, kDemand, kResistance, kRatio, kState, kColumnCount };

    explicit ConnectionChecksTable(QWidget *parent = nullptr);
    void setChecks(const std::vector<Structura::Design::Connections::Check> &checks);

    [[nodiscard]] int checkCount() const { return topLevelItemCount(); }
    [[nodiscard]] QString nameAt(int row) const;
    [[nodiscard]] double ratioAt(int row) const;          ///< razao exibida (1e9 = nao verificavel)
    [[nodiscard]] QString cellText(int row, int column) const;
    [[nodiscard]] QString detailAt(int row) const;        ///< memorial da verificacao (linha filha)
    void setDetailExpanded(int row, bool expanded);
    [[nodiscard]] bool isDetailExpanded(int row) const;
    [[nodiscard]] static QString formatNumber(double value);

    static constexpr int kMaxNameWidth = 380;   ///< X3(b): a coluna do nome nao passa disto; o resto vai para Norma e Estado

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void fitColumns();   ///< reparte a largura visivel entre as colunas (textos quebram linha; sem rolagem horizontal)
};

} // namespace Structura::UI
