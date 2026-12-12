// Botao CBFEM na janela principal (Adendo 10-B), fora da tela. Com STRUCTURA_CBFEM_UI: o botao existe na faixa e fica desabilitado sem cbfem_app.exe
// ao lado do executavel. Sem a opcao: a acao nao existe.
#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QToolButton>
#include <QtTest/QtTest>

#include "ui/MainWindow.h"

class TestCbfemButton : public QObject
{
    Q_OBJECT
private slots:
    void button()
    {
        QVERIFY2(!QFileInfo::exists(QCoreApplication::applicationDirPath() + "/cbfem_app.exe"), "o teste supoe o modulo ausente");
        MainWindow window;
        auto *action = window.findChild<QAction *>(QStringLiteral("cbfemOpenAction"));
#ifdef CBFEM_BUTTON_EXPECTED
        QVERIFY2(action, "a acao CBFEM deveria existir");
        QVERIFY(!action->isEnabled());
        QVERIFY(action->toolTip().contains(QStringLiteral("módulo CBFEM não instalado")));
        bool onRibbon = false;
        for (const QToolButton *button : window.findChildren<QToolButton *>()) {
            onRibbon = onRibbon || button->defaultAction() == action || button->actions().contains(action);
        }
        QVERIFY2(onRibbon, "o botao deveria estar na faixa");
#else
        QVERIFY2(!action, "com a opcao desligada o botao nao existe");
        for (const QToolButton *button : window.findChildren<QToolButton *>()) {
            QVERIFY(button->text() != QStringLiteral("CBFEM"));
        }
#endif
    }
};

QTEST_MAIN(TestCbfemButton)
#include "TestCbfemButton.moc"
