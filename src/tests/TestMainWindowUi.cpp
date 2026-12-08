// Y3(b): comportamento da JANELA PRINCIPAL em modo offscreen (sem OpenGL: a janela nao e mostrada; nada aqui depende de renderizacao).
// Coberto: botao "Recolher o modelo 3D" (ligacao do botao, ocultacao do 3D, volta ao fechar a area de trabalho, escolha lembrada) e exclusao de cargas + Desfazer.
// Nao coberto: o desenho do 3D, o arraste real da divisoria com o mouse e o atalho de teclado entregue a janela visivel.
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QUndoStack>
#include <QtTest/QtTest>

#include <QVTKOpenGLNativeWidget.h>

#include "app/UndoRedoService.h"
#include "ui/DeleteLoadsDialog.h"
#include "ui/MainWindow.h"
#include "ui/WorkSplitter.h"

class TestMainWindowUi : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QSettings().remove(QStringLiteral("workSplitter"));
    }

    void cleanupTestCase()
    {
        QSettings().remove(QStringLiteral("workSplitter"));
    }

    void collapseButtonHidesTheModelAndIsRemembered()
    {
        {
            MainWindow window;
            auto *button = window.findChild<QToolButton *>(QStringLiteral("collapseModelButton"));
            QVERIFY(button);
            QVERIFY(!button->isChecked());
            window.m_workTop->show();   // como em showWorkTop
            QVERIFY(!window.m_vtkWidget->isHidden());
            button->click();
            QVERIFY2(window.m_vtkWidget->isHidden(), "recolher esconde o 3D");
            window.hideWorkTop();
            QVERIFY2(!window.m_vtkWidget->isHidden(), "sem a area de trabalho o modelo sempre volta");
            window.m_workTop->show();
            static_cast<Structura::UI::WorkSplitter *>(window.m_workSplitter)->applyModelVisibility();
            QVERIFY(window.m_vtkWidget->isHidden());
        }
        MainWindow again;
        auto *button = again.findChild<QToolButton *>(QStringLiteral("collapseModelButton"));
        QVERIFY2(button->isChecked(), "a escolha e lembrada");
        again.m_workTop->show();
        button->click();
        QVERIFY(!again.m_vtkWidget->isHidden());
    }

    void draggedDividerFractionIsRemembered()
    {
        MainWindow window;
        auto *splitter = static_cast<Structura::UI::WorkSplitter *>(window.m_workSplitter);
        splitter->resize(1800, 800);
        window.m_workTop->show();
        splitter->setPage(QStringLiteral("sheet"), 0, 0.8);
        QCOMPARE(splitter->orientation(), Qt::Horizontal);
        splitter->setSizes({1200, 600});
        const int first = splitter->sizes().value(0);
        const int total = first + splitter->sizes().value(1);
        emit splitter->splitterMoved(first, 1);   // o que o arraste da divisoria emite
        splitter->setSizes({900, 900});
        splitter->arrange();
        const double fraction = double(splitter->sizes().value(0)) / (splitter->sizes().value(0) + splitter->sizes().value(1));
        QVERIFY2(std::abs(fraction - double(first) / total) < 0.03, qPrintable(QString::number(fraction)));
    }

    void deletingALoadCanBeUndone()
    {
        MainWindow window;
        Structura::App::ProjectData::NodalLoad load;
        load.nodeId = 1;
        load.fz = -10.0;
        window.m_nodalLoads.append(load);
        const int commands = window.m_undoService->stack()->count();

        // responde aos dialogos modais: modelo inteiro, aceitar, confirmar
        QTimer driver;
        int dialogs = 0;
        connect(&driver, &QTimer::timeout, &driver, [&dialogs]() {
            QWidget *modal = QApplication::activeModalWidget();
            if (auto *dialog = qobject_cast<Structura::UI::DeleteLoadsDialog *>(modal)) {
                const auto radios = dialog->findChildren<QRadioButton *>();
                radios.last()->setChecked(true);   // "modelo inteiro"
                ++dialogs;
                dialog->accept();
            } else if (auto *box = qobject_cast<QMessageBox *>(modal)) {
                ++dialogs;
                box->button(QMessageBox::Yes)->click();
            }
        });
        driver.start(20);
        window.onDeleteLoads();
        driver.stop();

        QCOMPARE(dialogs, 2);
        QCOMPARE(window.m_nodalLoads.size(), 0);
        QCOMPARE(window.m_undoService->stack()->count(), commands + 1);
        QCOMPARE(window.m_undoAction->shortcut(), QKeySequence(QKeySequence::Undo));
        QVERIFY(window.m_undoAction->isEnabled());
        window.m_undoAction->trigger();
        QCOMPARE(window.m_nodalLoads.size(), 1);
        QCOMPARE(window.m_nodalLoads.first().nodeId, 1);
        QCOMPARE(window.m_nodalLoads.first().fz, -10.0);
    }
};

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QStandardPaths::setTestModeEnabled(true);
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("StructuraTests"));
    QCoreApplication::setApplicationName(QStringLiteral("TestMainWindowUi"));
    TestMainWindowUi test;
    return QTest::qExec(&test, argc, argv);
}

#include "TestMainWindowUi.moc"
