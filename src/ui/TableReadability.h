#pragma once

// P4 (conferencia das telas): tabelas das ligacoes nunca cortam texto. Colunas "curtas" ajustam-se ao conteudo (cabecalho incluido); colunas de texto longo dividem o
// espaco que sobra, quebram linha e as linhas crescem para caber. Sem texto elidido; o que nao couber em uma linha quebra, e a celula guarda o texto inteiro na dica.

#include <QAbstractItemView>
#include <QHeaderView>
#include <QPointer>
#include <QTableWidget>
#include <QEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHash>
#include <QScreen>
#include <QTimer>
#include <algorithm>

namespace Structura::UI {

/// Prefixo da chave da memoria de medidas: tudo que muda o numero que boundingRect devolve alem da largura e do texto. A fonte (familia, tamanho, estilo) NAO basta:
/// o mesmo tamanho em pontos vira outro tamanho em pixels quando muda o DPI logico (QT_SCALE_FACTOR, QT_FONT_DPI, tela de outro monitor, escala do Windows), e a razao de pixels
/// do dispositivo tambem. As metricas reais (altura e largura media) entram como ultima defesa: se qualquer coisa mudar a medida da fonte, a chave muda e o texto e remedido.
inline QString measureKeyPrefix(const QFont &font, double logicalDpi, double devicePixelRatio, const QFontMetrics &metrics)
{
    return font.key() + QLatin1Char('|') + QString::number(logicalDpi, 'f', 2) + QLatin1Char('|') + QString::number(devicePixelRatio, 'f', 3) + QLatin1Char('|')
           + QString::number(metrics.height()) + QLatin1Char('/') + QString::number(metrics.averageCharWidth());
}

/// Quantas medidas reais (boundingRect) ja foram feitas: os testes confirmam que mudar fonte ou escala forca a remedicao e que repetir nao.
inline int &fitTableRowsMeasureCount()
{
    static int count = 0;
    return count;
}

/// Altura de cada linha = a do texto mais alto entre as colunas, quebrando linha na largura util da coluna (calculo proprio: o do Qt subestimava textos longos).
inline void fitTableRows(QTableWidget *table)
{
    const QFontMetrics fm(table->font());
    // Desempenho ("Verificar todas" com 1.000 ligacoes): a medida de um texto quebrado depende so de fonte, largura util e texto, e as colunas de estado
    // repetem os mesmos textos em centenas de linhas. A memoria devolve exatamente o numero que boundingRect devolveria (mesma fonte, largura e texto).
    static QHash<QString, int> measured;
    if (measured.size() > 20000) {
        measured.clear();
    }
    const QScreen *screen = table->screen() ? table->screen() : QGuiApplication::primaryScreen();
    const QString fontKey = measureKeyPrefix(table->font(), screen ? screen->logicalDotsPerInchY() : 0.0, table->devicePixelRatioF(), fm);
    for (int row = 0; row < table->rowCount(); ++row) {
        int height = fm.height() + 8;
        for (int col = 0; col < table->columnCount(); ++col) {
            const auto *item = table->item(row, col);
            if (!item || item->text().isEmpty()) {
                continue;
            }
            int cellWidth = table->columnWidth(col);
            for (int extra = 1; extra < table->columnSpan(row, col); ++extra) {   // celula mesclada: o texto usa a largura de todas as colunas
                cellWidth += table->columnWidth(col + extra);
            }
            const int usable = std::max(10, cellWidth - 10);
            const QString text = item->text();
            const QString key = fontKey + QLatin1Char('|') + QString::number(usable) + QLatin1Char('|') + text;
            auto found = measured.constFind(key);
            if (found == measured.constEnd()) {
                ++fitTableRowsMeasureCount();
                found = measured.insert(key, fm.boundingRect(QRect(0, 0, usable, 100000), Qt::TextWordWrap, text).height());
            }
            height = std::max(height, found.value() + 8);
        }
        if (table->rowHeight(row) != height) {
            table->setRowHeight(row, height);
        }
    }
}

/// Colunas de texto longo dividem o espaco que sobra, mas nenhuma fica mais estreita que o proprio cabecalho nem que a maior palavra das celulas (o modo Stretch
/// ignora esse piso quando o minimo global do cabecalho e baixo: com a barra vertical visivel o cabecalho saia cortado). Se nem os pisos juntos cabem, o espaco
/// e dividido por igual, sem rolagem para o lado (as 9 colunas continuam a vista).
inline void distributeWrapColumns(QTableWidget *table)
{
    auto *header = table->horizontalHeader();
    const QVariantList wrap = table->property("wrapColumns").toList();
    const QFontMetrics fm(table->font());
    int available = table->viewport()->width();
    QList<int> pending;
    QList<int> floors;
    int floorSum = 0;
    for (int col = 0; col < table->columnCount(); ++col) {
        if (table->isColumnHidden(col)) {
            continue;
        }
        if (!wrap.contains(col)) {
            available -= table->columnWidth(col);
            continue;
        }
        int needed = header->sectionSizeHint(col);
        for (int row = 0; row < table->rowCount(); ++row) {
            if (const auto *item = table->item(row, col)) {
                for (const QString &word : item->text().simplified().split(QLatin1Char(' '))) {
                    needed = std::max(needed, fm.horizontalAdvance(word) + 10);
                }
            }
        }
        pending << col;
        floors << needed;
        floorSum += needed;
    }
    if (floorSum <= available) {
        for (bool again = true; again && !pending.isEmpty();) {
            again = false;
            const int share = available / static_cast<int>(pending.size());
            for (int i = 0; i < pending.size(); ++i) {
                if (floors.at(i) > share) {
                    header->resizeSection(pending.at(i), floors.at(i));
                    available -= floors.at(i);
                    pending.removeAt(i);
                    floors.removeAt(i);
                    again = true;
                    break;
                }
            }
        }
    }
    for (int i = 0; i < pending.size(); ++i) {
        const int width = std::max(header->minimumSectionSize(), available / static_cast<int>(pending.size() - i));
        header->resizeSection(pending.at(i), width);
        available -= width;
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
            if (event->type() == QEvent::Resize && watched == m_table->viewport()) {
                distributeWrapColumns(m_table);
            }
            QTimer::singleShot(0, m_table, [guard]() {
                if (guard) {
                    distributeWrapColumns(guard);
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
        header->setSectionResizeMode(col, wrapColumns.contains(col) ? QHeaderView::Fixed : QHeaderView::ResizeToContents);
    }
    QVariantList wrap;
    for (const int col : wrapColumns) {
        wrap << col;
    }
    table->setProperty("wrapColumns", wrap);
    table->setProperty("minimumWrapWidth", minimumWrapWidth);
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
    table->resizeColumnsToContents();
    distributeWrapColumns(table);   // as de texto longo voltam a dividir o espaco (piso = cabecalho)
    fitTableRows(table);
    QTimer::singleShot(0, table, [table]() { fitTableRows(table); });
}

} // namespace Structura::UI
