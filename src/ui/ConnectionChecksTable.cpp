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
        QStyledItemDelegate::paint(painter, option, index);
        const double ratio = index.data(kRatioRole).toDouble();
        const int status = index.data(kStatusRole).toInt();
        const QRect cell = option.rect.adjusted(4, 4, -4, -4);
        const QRect track(cell.left(), cell.bottom() - 6, cell.width(), 6);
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
        s.setWidth(std::max(s.width(), 110));
        s.setHeight(std::max(s.height(), 26));
        return s;
    }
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
    setHeaderLabels({tr("Verificação"), tr("Norma"), tr("Solicitação / adotado"), tr("Resistência / limite"), tr("Razão"), tr("Estado")});
    setRootIsDecorated(true);
    setAlternatingRowColors(true);
    setUniformRowHeights(false);
    setWordWrap(true);
    setTextElideMode(Qt::ElideNone);
    setItemDelegateForColumn(kRatio, new RatioBarDelegate(this));
    setStyleSheet(QStringLiteral("QTreeWidget::item:selected { background:#cfe2ff; color:#102a56; }"));
    auto *h = header();
    h->setStretchLastSection(false);
    h->setSectionResizeMode(kName, QHeaderView::Stretch);
    for (const int col : {kClause, kDemand, kResistance, kRatio, kState}) {
        h->setSectionResizeMode(col, QHeaderView::ResizeToContents);
    }
    h->setMinimumSectionSize(48);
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
