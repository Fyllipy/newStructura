#pragma once
// X3(b): divisor da area de trabalho das ligacoes (ficha/gerenciador + modelo 3D). Lado a lado em janela larga; empilhado em janela estreita.
// Troca a orientacao sem reparentar os filhos (o contexto OpenGL do 3D nao e recriado). Lembra a fracao por pagina e orientacao.
#include <QResizeEvent>
#include <QSettings>
#include <QSplitter>
#include <QString>

#include <algorithm>

namespace Structura::UI {

class WorkSplitter : public QSplitter
{
public:
    static constexpr int kMinSheetWidth = 760;     ///< abaixo disto a ficha corta a tabela de verificacoes: volta ao empilhado
    static constexpr double kSheetFraction = 0.55; ///< ficha ~55 %, 3D ~45 %

    /// Lado a lado so quando 55 % da largura ja da a largura minima da ficha (1366 px fica empilhado). `pageMinimum`: minimo da pagina exibida.
    static Qt::Orientation orientationFor(int width, int pageMinimum = 0)
    {
        return width * kSheetFraction >= std::max(kMinSheetWidth, pageMinimum) ? Qt::Horizontal : Qt::Vertical;
    }

    explicit WorkSplitter(QWidget *parent = nullptr) : QSplitter(Qt::Vertical, parent)
    {
        setChildrenCollapsible(false);
        connect(this, &QSplitter::splitterMoved, this, [this]() {
            const int all = extent();
            if (all > 0 && bothVisible()) {
                QSettings().setValue(key(), static_cast<double>(sizes().value(0)) / all);
            }
        });
    }

    /// Pagina exibida: chave da fracao lembrada, minimo de largura e a fracao de altura usada no empilhado quando nada foi lembrado.
    void setPage(const QString &page, int pageMinimumWidth, double stackedFraction)
    {
        m_page = page;
        m_pageMinimum = pageMinimumWidth;
        m_stackedFraction = stackedFraction;
        applyModelVisibility();
        arrange();
    }

    /// Recolhe (ou devolve) o modelo 3D para dar todo o espaco a ficha; a escolha e lembrada.
    void setModelCollapsed(bool collapsed)
    {
        QSettings().setValue(QStringLiteral("workSplitter/modelCollapsed"), collapsed);
        applyModelVisibility();
    }
    [[nodiscard]] bool modelCollapsed() const { return QSettings().value(QStringLiteral("workSplitter/modelCollapsed"), false).toBool(); }

    /// O 3D so fica escondido enquanto a area de trabalho (widget 0) esta aberta: sem ela o modelo sempre volta.
    void applyModelVisibility()
    {
        if (count() >= 2) {
            widget(1)->setVisible(widget(0)->isHidden() || !modelCollapsed());
        }
    }

    void arrange()
    {
        if (count() < 2 || m_page.isEmpty()) {
            return;
        }
        const Qt::Orientation wanted = orientationFor(width(), m_pageMinimum);
        if (orientation() != wanted) {
            setOrientation(wanted);
        }
        widget(0)->setMinimumWidth(wanted == Qt::Horizontal ? std::max(kMinSheetWidth, m_pageMinimum) : 0);
        const int all = std::max(400, extent());
        double fraction = QSettings().value(key(), 0.0).toDouble();
        if (fraction < 0.2 || fraction > 0.8) {
            fraction = wanted == Qt::Horizontal ? kSheetFraction : m_stackedFraction;
        }
        const int first = static_cast<int>(all * fraction);
        setSizes({first, all - first});
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QSplitter::resizeEvent(event);
        if (!m_page.isEmpty() && orientationFor(width(), m_pageMinimum) != orientation()) {
            arrange();
        }
    }

private:
    [[nodiscard]] int extent() const { return orientation() == Qt::Horizontal ? width() : height(); }
    [[nodiscard]] bool bothVisible() const { return count() >= 2 && !widget(0)->isHidden() && !widget(1)->isHidden(); }
    [[nodiscard]] QString key() const
    {
        return QStringLiteral("workSplitter/%1/%2").arg(orientation() == Qt::Horizontal ? QStringLiteral("sideFraction") : QStringLiteral("topFraction"), m_page);
    }

    QString m_page;
    int m_pageMinimum {0};
    double m_stackedFraction {0.8};
};

} // namespace Structura::UI
