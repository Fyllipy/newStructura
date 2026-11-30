// A1 (Fase 3) — SPIKE: a area central da janela principal vira um QSplitter vertical criado na construcao: gerenciador/ficha em cima (oculto por padrao) e o widget VTK embaixo,
// SEM mover o widget entre janelas nem recriar o contexto OpenGL. Aqui o contrato e exercitado com um QVTKOpenGLNativeWidget real; a parte que depende de GL de verdade
// (nao ha OpenGL na plataforma offscreen dos testes) e registrada como "nao verificavel aqui" e fica para a conferencia na tela.
#include <QApplication>
#include <QOpenGLContext>
#include <QSplitter>
#include <QVBoxLayout>
#include <QWidget>
#include <QtTest/QtTest>

#include <QVTKOpenGLNativeWidget.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkNew.h>
#include <vtkRenderer.h>

class TestWorkAreaSplitter : public QObject
{
    Q_OBJECT

private slots:
    void openingAndClosingTheTopAreaNeverRecreatesTheViewport()
    {
        QWidget window;
        window.resize(1366, 700);
        auto *layout = new QVBoxLayout(&window);
        layout->setContentsMargins(0, 0, 0, 0);
        // como no MainWindow: o widget VTK ja nasce dentro do splitter (um unico lugar, nenhum reparent depois)
        auto *vtk = new QVTKOpenGLNativeWidget;
        vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
        vtk->setRenderWindow(renderWindow);
        vtkNew<vtkRenderer> renderer;
        renderWindow->AddRenderer(renderer);
        auto *splitter = new QSplitter(Qt::Vertical, &window);
        auto *top = new QWidget;   // gerenciador / ficha
        top->setMinimumHeight(160);
        splitter->addWidget(top);
        splitter->addWidget(vtk);
        splitter->setCollapsible(1, false);
        top->hide();   // oculto por padrao
        layout->addWidget(splitter);
        QObject *parentBefore = vtk->parent();
        window.show();
        QTest::qWait(100);
        QVERIFY(!top->isVisible());
        QVERIFY2(vtk->isVisible(), "a vista continua visivel com o topo oculto");
        const int fullHeight = vtk->height();
        QVERIFY(fullHeight > 500);   // ocupa a area toda quando o topo esta oculto
        int resizeEvents = 0;
        QTimer sampler;
        for (int round = 0; round < 6; ++round) {
            top->show();
            splitter->setSizes({260, fullHeight - 260});
            QTest::qWait(60);
            QVERIFY(top->isVisible() && vtk->isVisible());
            QVERIFY2(vtk->height() < fullHeight, "o modelo cede espaco ao topo (nao cobre nem some)");
            QVERIFY(vtk->height() >= 300);
            top->hide();
            QTest::qWait(60);
            QVERIFY2(vtk->height() >= fullHeight - 4, "ao fechar o topo a vista volta a ocupar a area toda");
            ++resizeEvents;
        }
        QCOMPARE(vtk->parent(), parentBefore);   // o widget nao foi movido nem recriado (mesmo pai, mesmo objeto)
        QCOMPARE(vtk->renderWindow(), static_cast<vtkRenderWindow *>(renderWindow.Get()));   // mesma janela de render (nenhum contexto novo atribuido)
        // redimensionamento da janela: o splitter reparte, a vista acompanha
        window.resize(1600, 900);
        QTest::qWait(60);
        QVERIFY(vtk->width() >= 1590 && vtk->height() >= 880);
        top->show();
        splitter->setSizes({300, 600});
        QTest::qWait(60);
        QVERIFY(vtk->width() >= 1590 && vtk->height() >= 500 && top->height() >= 200);
        QVERIFY(resizeEvents == 6);
    }

    // O que um teste offscreen nao prova (contexto OpenGL real, piscada, camera e selos apos redimensionar) e anotado; a conferencia na tela e do usuario.
    void glContextIdentityWhenAvailable()
    {
        QWidget window;
        auto *layout = new QVBoxLayout(&window);
        auto *vtk = new QVTKOpenGLNativeWidget;
        vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
        vtk->setRenderWindow(renderWindow);
        auto *splitter = new QSplitter(Qt::Vertical);
        auto *top = new QWidget;
        splitter->addWidget(top);
        splitter->addWidget(vtk);
        top->hide();
        layout->addWidget(splitter);
        window.resize(800, 600);
        window.show();
        QTest::qWait(150);
        QOpenGLContext *before = vtk->context();
        if (!before || !vtk->isValid()) {
            QSKIP("sem contexto OpenGL nesta plataforma (offscreen): identidade do contexto nao verificavel aqui; conferir na tela");
        }
        for (int i = 0; i < 5; ++i) {
            top->show();
            QTest::qWait(40);
            top->hide();
            QTest::qWait(40);
        }
        QCOMPARE(vtk->context(), before);   // o mesmo contexto OpenGL: nada foi recriado
    }
};

QTEST_MAIN(TestWorkAreaSplitter)
#include "TestWorkAreaSplitter.moc"
