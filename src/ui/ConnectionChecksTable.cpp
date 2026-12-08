#include "ui/DecimalDisplay.h"
#include "ConnectionChecksTable.h"
#include "app/services/ConnectionService.h"

#include <QApplication>
#include <QHeaderView>
#include <QPainter>
#include <QStyledItemDelegate>

#include <algorithm>
#include <cmath>

namespace Structura::UI {

namespace D = Structura::Design::Connections;

namespace {
constexpr int kRatioRole = Qt::UserRole + 1;
constexpr int kStatusRole = Qt::UserRole + 2;

/// Barra de razao: preenchimento proporcional a razao (1,0 = trilho cheio); acima de 1 a barra enche e fica vermelha.
class RatioBarDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        // numero a esquerda, barra a direita: a barra nunca passa por cima do numero
        QStyleOptionViewItem background = option;
        initStyleOption(&background, index);
        const QString number = background.text;
        background.text.clear();
        const QWidget *widget = option.widget;
        (widget ? widget->style() : QApplication::style())->drawControl(QStyle::CE_ItemViewItem, &background, painter, widget);
        const int textWidth = numberWidth(background);
        painter->save();
        painter->setFont(background.font);
        painter->setPen((background.state & QStyle::State_Selected) ? QColor(Qt::white)   // mesma cor da selecao definida na folha de estilo da tabela
                                                                    : background.palette.color(QPalette::Text));
        painter->drawText(QRect(option.rect.left() + 4, option.rect.top(), textWidth, option.rect.height()), Qt::AlignVCenter | Qt::AlignLeft, number);
        painter->restore();
        const double ratio = index.data(kRatioRole).toDouble();
        const int status = index.data(kStatusRole).toInt();
        const QRect cell = option.rect.adjusted(4 + textWidth + 8, 4, -4, -4);
        const QRect track(cell.left(), cell.center().y() - 3, std::max(0, cell.width()), 6);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0xe3, 0xe7, 0xee));
        painter->drawRoundedRect(track, 3, 3);
        QColor color(0x3c, 0xaa, 0x5a);   // atende
        double fill = std::min(ratio, 1.0);
        if (status == static_cast<int>(D::CheckStatus::Unverifiable)) {
            color = QColor(0x8c, 0x5a, 0xb4);
            fill = 1.0;
        } else if (ratio > 1.0 + 1e-9) {
            color = QColor(0xcd, 0x32, 0x32);
            fill = 1.0;
        } else if (ratio > 0.9) {
            color = QColor(0xe6, 0xb4, 0x28);
        }
        if (fill > 0.0) {
            painter->setBrush(color);
            painter->drawRoundedRect(QRect(track.left(), track.top(), std::max(4, static_cast<int>(track.width() * fill)), track.height()), 3, 3);
        }
        painter->restore();
    }
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(option, index);
        QStyleOptionViewItem o = option;
        initStyleOption(&o, index);
        s.setWidth(std::max(s.width(), numberWidth(o) + 72));
        s.setHeight(std::max(s.height(), 26));
        return s;
    }

private:
    static int numberWidth(const QStyleOptionViewItem &option) { return QFontMetrics(option.font).horizontalAdvance(QStringLiteral("00,000")); }
};
} // namespace

QString ConnectionChecksTable::formatNumber(double value)
{
    if (std::abs(value) >= 1.0e8) {
        return QStringLiteral("—");
    }
    return decimalComma(QString::number(value, 'f', std::abs(value) >= 100.0 ? 1 : 2));
}

ConnectionChecksTable::ConnectionChecksTable(QWidget *parent)
    : QTreeWidget(parent)
{
    setObjectName(QStringLiteral("checksTable"));
    setColumnCount(kColumnCount);
    setHeaderLabels({tr("Verificação"), tr("Norma"), tr("Solicitação\n/ adotado"), tr("Resistência\n/ limite"), tr("Razão"), tr("Estado")});
    setRootIsDecorated(true);
    setAlternatingRowColors(true);
    setUniformRowHeights(false);
    setWordWrap(true);
    setTextElideMode(Qt::ElideNone);
    setItemDelegateForColumn(kRatio, new RatioBarDelegate(this));
    // Y3(c): linha selecionada com texto claro sobre azul escuro (contraste >= 4,5), com e sem foco
    setStyleSheet(QStringLiteral("QTreeWidget::item:selected { background:#0b5a85; color:#ffffff; } QTreeWidget::item:selected:!active { background:#0b5a85; color:#ffffff; }"));
    auto *h = header();
    h->setStretchLastSection(false);
    h->setSectionResizeMode(QHeaderView::Interactive);
    h->setMinimumSectionSize(48);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
}

void ConnectionChecksTable::resizeEvent(QResizeEvent *event)
{
    QTreeWidget::resizeEvent(event);
    fitColumns();
}

void ConnectionChecksTable::fitColumns()
{
    const int width = viewport()->width();
    if (width <= 0) {
        return;
    }
    // numericas: o que o conteudo e o cabecalho pedem
    int fixed = 0;
    for (const int col : {kDemand, kResistance, kRatio}) {
        const int wanted = std::max(sizeHintForColumn(col), header()->sectionSizeHint(col));
        setColumnWidth(col, wanted);
        fixed += columnWidth(col);
    }
    const int rest = std::max(0, width - fixed - 2);
    const int name = std::clamp(static_cast<int>(rest * 0.46), 120, kMaxNameWidth);
    const int clause = std::max(80, static_cast<int>((rest - name) * 0.45));
    setColumnWidth(kName, name);
    setColumnWidth(kClause, clause);
    setColumnWidth(kState, std::max(90, rest - name - clause));
    doItemsLayout();   // as alturas das linhas acompanham a quebra de texto
}

void ConnectionChecksTable::setChecks(const std::vector<D::Check> &checks)
{
    clear();
    std::vector<const D::Check *> order;
    for (const auto &c : checks) {
        order.push_back(&c);
    }
    // a mais critica primeiro (razao decrescente; empate: ordem original)
    std::stable_sort(order.begin(), order.end(), [](const D::Check *a, const D::Check *b) { return a->ratio() > b->ratio(); });
    for (const D::Check *check : order) {
        auto *item = new QTreeWidgetItem(this);
        const bool evaluated = check->status == D::CheckStatus::Evaluated;
        item->setText(kName, QString::fromStdString(check->name));
        item->setText(kClause, QString::fromStdString(check->clause));
        if (evaluated) {
            const double adopted = check->upperLimit ? check->resistance : check->demand;   // VE3: so a exibicao troca as colunas do limite superior
            const double limit = check->upperLimit ? check->demand : check->resistance;
            const QString unit = QString::fromStdString(check->unit);
            item->setText(kDemand, QStringLiteral("%1 %2").arg(formatNumber(adopted), unit).trimmed());
            item->setText(kResistance, QStringLiteral("%1 %2").arg(formatNumber(limit), unit).trimmed());
            item->setText(kRatio, decimalComma(QString::number(check->ratio(), 'f', 3)));
        } else {
            item->setText(kDemand, QStringLiteral("—"));
            item->setText(kResistance, QStringLiteral("—"));
            item->setText(kRatio, check->status == D::CheckStatus::Unverifiable ? QStringLiteral("—") : QString());
        }
        if (check->status == D::CheckStatus::Unverifiable) {
            const QString cat = Structura::App::Services::ConnectionService::unverifiableCategoryForCheck(*check);
            item->setText(kState, tr("NÃO VERIFICÁVEL — %1").arg(cat));
        } else {
            item->setText(kState, QString::fromStdString(check->statusLabel()));
        }
        item->setData(kRatio, kRatioRole, check->ratio());
        item->setData(kRatio, kStatusRole, static_cast<int>(check->status));
        if (evaluated && !check->ok()) {
            item->setForeground(kState, QColor(0xcd, 0x32, 0x32));
        } else if (check->status == D::CheckStatus::Unverifiable) {
            item->setForeground(kState, QColor(0x8c, 0x5a, 0xb4));
        } else if (check->status == D::CheckStatus::Complementary) {
            item->setForeground(kState, QColor(QStringLiteral("#5b4bb7")));
            QFont f = item->font(kState);
            f.setItalic(true);
            item->setFont(kState, f);
        } else if (check->status == D::CheckStatus::Information) {
            item->setForeground(kState, QColor(QStringLiteral("#6b7785")));
        }
        // memorial da verificacao: linha filha (expansivel)
        QStringList lines;
        const QString reason = QString::fromStdString(check->reason);
        if (check->status == D::CheckStatus::Unverifiable
            && (reason.contains(QStringLiteral("fileiras tracionadas")) || reason.contains(QStringLiteral("alavanca na mesa do pilar")))
            && (reason.contains(QStringLiteral("validada")) || reason.contains(QStringLiteral("metodologia aprovada")))) {
            lines << tr("Causa: alavanca na mesa do pilar validada pelo programa só para 1 fileira tracionada; a norma não impõe esse limite.");
        }
        for (const auto &line : check->lines) {
            lines << QString::fromStdString(line);
        }
        if (check->status != D::CheckStatus::Evaluated && !check->reason.empty() && lines.isEmpty()) {
            lines << reason;
        }
        if (!lines.isEmpty()) {
            auto *child = new QTreeWidgetItem(item);
            child->setText(kName, lines.join(QLatin1Char(10)));
            child->setFirstColumnSpanned(true);
            child->setFlags(Qt::ItemIsEnabled);
            child->setForeground(kName, QColor(0x40, 0x4a, 0x58));
        }
    }
    collapseAll();
    fitColumns();
}

QString ConnectionChecksTable::nameAt(int row) const { return topLevelItem(row) ? topLevelItem(row)->text(kName) : QString(); }
double ConnectionChecksTable::ratioAt(int row) const { return topLevelItem(row) ? topLevelItem(row)->data(kRatio, kRatioRole).toDouble() : 0.0; }
QString ConnectionChecksTable::cellText(int row, int column) const { return topLevelItem(row) ? topLevelItem(row)->text(column) : QString(); }
QString ConnectionChecksTable::detailAt(int row) const
{
    const auto *item = topLevelItem(row);
    return item && item->childCount() > 0 ? item->child(0)->text(kName) : QString();
}
void ConnectionChecksTable::setDetailExpanded(int row, bool expanded)
{
    if (auto *item = topLevelItem(row)) {
        item->setExpanded(expanded);
    }
}
bool ConnectionChecksTable::isDetailExpanded(int row) const { return topLevelItem(row) && topLevelItem(row)->isExpanded(); }

} // namespace Structura::UI
