// C5: marcas das ligacoes sobre o 3D: simbolo alem da cor, dica, clique, duplo clique, mostrar/ocultar e so um estado.
#include "ui/ConnectionMarks.h"

#include <QApplication>
#include <QSignalSpy>
#include <QToolTip>
#include <QEnterEvent>
#include <QtTest/QtTest>

using namespace Structura::App::Services;
using Structura::UI::ConnectionMarks;

namespace {

ConnectionState state(ResistanceStatus r, RequirementStatus q, double eta = 0.5, const QString &category = {}, const QString &cause = {})
{
    ConnectionState s;
    s.resistance = r;
    s.requirement = q;
    s.eta = eta;
    s.category = category;
    s.cause = cause;
    s.freshness = Freshness::Current;
    s.fingerprint = QStringLiteral("x");
    return s;
}

QVector<ConnectionMarks::Mark> sampleMarks()
{
    return {
        {1, QVector3D(0, 0, 0), QStringLiteral("Ligação 1 — Chapa de extremidade (nó 10, viga 14)"), state(ResistanceStatus::Passes, RequirementStatus::Meets)},
        {2, QVector3D(1, 0, 0), QStringLiteral("Ligação 2"), state(ResistanceStatus::Fails, RequirementStatus::Meets, 1.6)},
        {3, QVector3D(2, 0, 0), QStringLiteral("Ligação 3"), state(ResistanceStatus::Unverifiable, RequirementStatus::NotAssessed, 0.0, QStringLiteral("PERFIL INCOMPATÍVEL"), QStringLiteral("viga em U"))},
        {4, QVector3D(3, 0, 0), QStringLiteral("Ligação 4"), state(ResistanceStatus::Passes, RequirementStatus::DoesNotMeet)},
        {5, QVector3D(4, 0, 0), QStringLiteral("Ligação 5"), state(ResistanceStatus::Passes, RequirementStatus::Indeterminate)},
        {6, QVector3D(5, 0, 0), QStringLiteral("Ligação 6"), state(ResistanceStatus::NotRun, RequirementStatus::NotAssessed)},
    };
}

} // namespace

class TestConnectionMarks : public QObject
{
    Q_OBJECT

private slots:
    // U2: a dica do selo de tipologia sem modelo mecanico validado nao traz o "requerido" (rigidez/classe)
    void tooltipOfUnvalidatedTypologyHasNoRequirement()
    {
        QWidget host;
        host.resize(400, 300);
        ConnectionMarks marks(&host);
        auto list = sampleMarks();
        list[3].mechanicalValidated = false;   // ligacao 4: requerido "nao atende"
        marks.setMarks(list);
        const QString requirement = ConnectionStateService::requirementText(list[3].state);
        QVERIFY(!requirement.isEmpty());
        QVERIFY2(!marks.tooltipOf(4).contains(requirement.toHtmlEscaped()), qPrintable(marks.tooltipOf(4)));
        QVERIFY2(marks.tooltipOf(4).contains(QStringLiteral("não disponível")), qPrintable(marks.tooltipOf(4)));
        QVERIFY2(marks.tooltipOf(2).contains(ConnectionStateService::requirementText(list[1].state).toHtmlEscaped()), "a validada continua com o requerido");
    }

    void eachConnectionHasASymbolAndTheStateColor()
    {
        QWidget host;
        host.resize(800, 600);
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(100 + w.x() * 60, 200)); });
        host.show();
        QCOMPARE(marks.markCount(), 6);
        QCOMPARE(marks.symbolOf(1), QStringLiteral("✔"));
        QCOMPARE(marks.symbolOf(2), QStringLiteral("✖"));
        QCOMPARE(marks.symbolOf(3), QStringLiteral("⊘"));
        QCOMPARE(marks.symbolOf(4), QStringLiteral("▲"));
        QCOMPARE(marks.symbolOf(5), QStringLiteral("⁇"));
        QCOMPARE(marks.symbolOf(6), QStringLiteral("○"));
        // legivel em zoom normal: selo de pelo menos 20 px e fonte de pelo menos 12 px
        QVERIFY(marks.badgeSize().width() >= 20 && marks.badgeSize().height() >= 20);
        QVERIFY(marks.badgeFontPixels() >= 12);
        // a cor do selo e a da tabela unica
        for (const int id : {1, 2, 3, 4, 5, 6}) {
            const auto visual = ConnectionStateService::visualState(sampleMarks().at(id - 1).state);
            QVERIFY2(marks.badgeOf(id)->styleSheet().contains(ConnectionStateService::visualColorHex(visual)), qPrintable(QString::number(id)));
        }
        QCOMPARE(marks.visibleCount(), 6);
    }

    void tooltipHasConnectionResistanceRequirementAndCause()
    {
        QWidget host;
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        const QString tip = marks.tooltipOf(3);
        QVERIFY2(tip.contains(QStringLiteral("Ligação 3")) && tip.contains(QStringLiteral("não verificável")) && tip.contains(QStringLiteral("não calculado")) && tip.contains(QStringLiteral("PERFIL INCOMPATÍVEL")) && tip.contains(QStringLiteral("viga em U")), qPrintable(tip));
        QVERIFY(marks.tooltipOf(1).contains(QStringLiteral("atende")));
    }

    void clickSelectsAndDoubleClickOpens()
    {
        QWidget host;
        host.resize(400, 300);
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(60 + w.x() * 50, 100)); });
        host.show();
        QSignalSpy clicked(&marks, &ConnectionMarks::clicked);
        QSignalSpy doubled(&marks, &ConnectionMarks::doubleClicked);
        QTest::mouseClick(marks.badgeOf(2), Qt::LeftButton);
        QCOMPARE(clicked.count(), 1);
        QCOMPARE(clicked.first().first().toInt(), 2);
        QTest::mouseDClick(marks.badgeOf(4), Qt::LeftButton);
        QCOMPARE(doubled.count(), 1);
        QCOMPARE(doubled.first().first().toInt(), 4);
    }

    void showHideAndOnlyOneStateAndFilter()
    {
        QWidget host;
        host.resize(800, 600);
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(100 + w.x() * 60, 200)); });
        host.show();
        QCOMPARE(marks.visibleCount(), 6);
        marks.setShown(false);
        QCOMPARE(marks.visibleCount(), 0);
        marks.setShown(true);
        QCOMPARE(marks.visibleCount(), 6);
        marks.setOnlyState(ConnectionStateService::VisualState::Fails);   // mostrar so um estado
        QCOMPARE(marks.visibleCount(), 1);
        QVERIFY(marks.badgeOf(2)->isVisibleTo(&host));
        marks.setOnlyState(std::nullopt);
        marks.setVisibleIds({1, 3}, true);   // filtro do gerenciador
        QCOMPARE(marks.visibleCount(), 2);
        marks.setVisibleIds({}, false);
        QCOMPARE(marks.visibleCount(), 6);
        // fora da tela: o selo some
        marks.reposition([](const QVector3D &w) { return w.x() < 2.5 ? std::optional<QPointF>(QPointF(100 + w.x() * 60, 200)) : std::nullopt; });
        QCOMPARE(marks.visibleCount(), 3);
    }

    // 1b: selos de ligacoes no MESMO no se sobrepunham; ficam afastados (nenhum par de selos se cobre).
    void marksOfTheSameNodeDoNotOverlap()
    {
        QWidget host;
        host.resize(800, 600);
        ConnectionMarks marks(&host);
        QVector<ConnectionMarks::Mark> same;
        for (int id = 1; id <= 4; ++id) {
            same.append({id, QVector3D(0, 0, 0), QStringLiteral("Ligação %1").arg(id), state(ResistanceStatus::Passes, RequirementStatus::Meets)});   // todas no mesmo ponto (mesmo no)
        }
        same.append({5, QVector3D(9, 0, 0), QStringLiteral("Ligação 5"), state(ResistanceStatus::Fails, RequirementStatus::Meets, 1.4)});
        marks.setMarks(same);
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(300 + w.x() * 10, 200)); });
        host.show();
        for (int a = 1; a <= 5; ++a) {
            for (int b = a + 1; b <= 5; ++b) {
                QVERIFY2(!marks.badgeOf(a)->geometry().intersects(marks.badgeOf(b)->geometry()), qPrintable(QStringLiteral("selos %1 e %2 se sobrepoem").arg(a).arg(b)));
            }
        }
        // o grupo continua perto do no (nao sai da tela)
        QVERIFY(std::abs(marks.badgeOf(1)->geometry().center().x() - 300) < 120);
        // reposicionar (camera mudou) mantem a separacao
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(500 + w.x() * 3, 300)); });
        QVERIFY(!marks.badgeOf(1)->geometry().intersects(marks.badgeOf(2)->geometry()));
    }

    // 1b: a dica aparece ao passar o mouse sobre o selo (evento de dica entregue ao selo mostra QToolTip com o texto).
    void hoverShowsTheTooltip()
    {
        QWidget host;
        host.resize(400, 300);
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        marks.reposition([](const QVector3D &w) { return std::optional<QPointF>(QPointF(60 + w.x() * 50, 100)); });
        host.show();
        QToolTip::hideText();
        QWidget *badge = marks.badgeOf(3);
        QEnterEvent enter(QPointF(5, 5), badge->mapTo(&host, QPoint(5, 5)), badge->mapToGlobal(QPoint(5, 5)));
        QApplication::sendEvent(badge, &enter);
        QTest::qWait(700);   // a dica abre apos uma curta espera, sem depender do mouse parado
        QVERIFY2(QToolTip::isVisible(), "a dica deve aparecer ao passar o mouse");
        QVERIFY(QToolTip::text().contains(QStringLiteral("Ligação 3")));
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(badge, &leave);
        QTRY_VERIFY2_WITH_TIMEOUT(!QToolTip::isVisible() || QToolTip::text().isEmpty(), "a dica some ao sair do selo", 2000);
    }

    void marksFollowTheProjector()
    {
        QWidget host;
        host.resize(800, 600);
        ConnectionMarks marks(&host);
        marks.setMarks(sampleMarks());
        marks.reposition([](const QVector3D &) { return std::optional<QPointF>(QPointF(300, 150)); });
        const QPoint center = marks.badgeOf(1)->geometry().center();
        QVERIFY(std::abs(center.x() - 300) <= 1 && std::abs(center.y() - 150) <= 1);
        marks.reposition([](const QVector3D &) { return std::optional<QPointF>(QPointF(500, 250)); });   // a camera mudou (zoom/giro)
        const QPoint moved = marks.badgeOf(1)->geometry().center();
        QVERIFY(std::abs(moved.x() - 500) <= 1 && std::abs(moved.y() - 250) <= 1);
    }
};

QTEST_MAIN(TestConnectionMarks)
#include "TestConnectionMarks.moc"
