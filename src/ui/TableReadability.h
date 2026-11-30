#pragma once

// P4 (conferencia das telas): tabelas das ligacoes nunca cortam texto. Colunas "curtas" ajustam-se ao conteudo (cabecalho incluido); colunas de texto longo dividem o
// espaco que sobra, quebram linha e as linhas crescem para caber. Sem texto elidido; o que nao couber em uma linha quebra, e a celula guarda o texto inteiro na dica.

#include <QAbstractItemView>
#include <QHeaderView>
#include <QPointer>
#include <QTableWidget>
#include <QEvent>
#include <QFontMetrics>
#include <QTimer>
#include <algorithm>

namespace Structura::UI {

/// Altura de cada linha = a do texto mais alto entre as colunas, quebrando linha na largura util da coluna (calculo proprio: o do Qt subestimava textos longos).
inline void fitTableRows(QTableWidget *table)
{
    const QFontMetrics fm(table->font());
    for (int row = 0; row < table->rowCount(); ++row) {
        int height = fm.height() + 8;
        for (int col = 0; col < table->columnCount(); ++col) {
            const auto *item = table->item(row, col);
            if (!item || item->text().isEmpty()) {
                continue;
            }
            const int usable = std::max(10, table->columnWidth(col) - 10);
            height = std::max(height, fm.boundingRect(QRect(0, 0, usable, 100000), Qt::TextWordWrap, item->text()).height() + 8);
        }
        if (table->rowHeight(row) != height) {
            table->setRowHeight(row, height);
        }
    }
}

/// Reajusta a altura das linhas quando a tabela e exibida ou redimensionada (a largura final das colunas "Stretch" so existe depois do layout).
class RowRefitFilter final : public QObject
{
public:
    explicit RowRefitFilter(QTableWidget *table) : QObject(table), m_table(table) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Resize || event->type() == QEvent::Show || event->type() == QEvent::LayoutRequest) {
            QPointer<QTableWidget> guard(m_table);
            QTimer::singleShot(0, m_table, [guard]() {
                if (guard) {
                    fitTableRows(guard);
                }
            });
        }
        return QObject::eventFilter(watched, event);
    }

private:
    QTableWidget *m_table;
};

/// `wrapColumns`: colunas de texto longo (Stretch + quebra de linha). As demais: ResizeToContents (cabecalho e valor completos).
/// `leadingColumns`: colunas LOGICAS que aparecem primeiro (ordem visual) - os estados ficam visiveis sem rolar para o lado; os indices logicos nao mudam.
inline void makeTableReadable(QTableWidget *table, const QList<int> &wrapColumns, const QList<int> &leadingColumns = {}, int minimumWrapWidth = 150)
{
    table->setWordWrap(true);
    table->setTextElideMode(Qt::ElideNone);
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    auto *header = table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setMinimumSectionSize(96);
    header->setTextElideMode(Qt::ElideNone);
    for (int col = 0; col < table->columnCount(); ++col) {
        header->setSectionResizeMode(col, wrapColumns.contains(col) ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    }
    // o cabecalho nao quebra linha: a largura minima das colunas de texto longo e a do maior cabecalho entre elas
    int minimum = minimumWrapWidth;
    for (const int col : wrapColumns) {
        minimum = std::max(minimum, header->sectionSizeHint(col));
    }
    header->setMinimumSectionSize(minimum);
    for (int i = 0; i < leadingColumns.size(); ++i) {
        header->moveSection(header->visualIndex(leadingColumns.at(i)), i);
    }
    // as linhas acompanham a largura das colunas (quebra de linha muda a altura)
    QPointer<QTableWidget> guard(table);
    auto refit = [guard]() {
        if (guard) {
            fitTableRows(guard);
        }
    };
    QObject::connect(header, &QHeaderView::sectionResized, table, [refit]() { QTimer::singleShot(0, refit); });
    auto *filter = new RowRefitFilter(table);
    table->installEventFilter(filter);
    table->viewport()->installEventFilter(filter);
}

/// Chamar depois de preencher/reconstruir a tabela.
inline void refitTableRows(QTableWidget *table)
{
    table->resizeColumnsToContents();   // so as colunas ResizeToContents mudam; as Stretch seguem o espaco
    fitTableRows(table);
    QTimer::singleShot(0, table, [table]() { fitTableRows(table); });
}

} // namespace Structura::UI
