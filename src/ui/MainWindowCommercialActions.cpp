#include "MainWindow.h"
#include "SvgIcons.h"

#include <QAction>
#include <QIcon>

/// Acoes exclusivas da edicao Comercial: flambagem, analise modal e dinamica, ligacoes, DSTV/IFC, pranchas, dimensionamento e vigas/lajes mistas.
/// A edicao Demonstrativa nao compila este arquivo (ver src/demo/DemoStubs.cpp): suas acoes nem existem.
void MainWindow::createCommercialActions()
{
    m_bucklingAction = new QAction(tr("Flambagem\nelastica"), this);
    m_bucklingAction->setIcon(Structura::UI::actionIcon(QStringLiteral("buckling.svg")));
    m_bucklingAction->setToolTip(tr("Fatores críticos de carga e modos de flambagem elástica linear de uma combinação"));
    connect(m_bucklingAction, &QAction::triggered, this, &MainWindow::onBucklingAnalysis);
    m_dynamicsAction = new QAction(tr("Dinamica"), this);
    m_dynamicsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("dynamics.svg")));
    m_dynamicsAction->setToolTip(tr("Espectro de resposta (SRSS/CQC), vibração de pisos (NBR 8800, Anexo I) e resposta no tempo"));
    connect(m_dynamicsAction, &QAction::triggered, this, &MainWindow::onDynamics);
    m_modalAction = new QAction(tr("Analise\nmodal"), this);
    m_modalAction->setIcon(Structura::UI::actionIcon(QStringLiteral("modal.svg")));
    m_modalAction->setToolTip(tr("Frequências naturais, períodos, participação de massa e formas modais"));
    connect(m_modalAction, &QAction::triggered, this, &MainWindow::onModalAnalysis);
    m_connectionsAction = new QAction(tr("Ligacoes"), this);
    m_connectionsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_connectionsAction->setToolTip(tr("Verifica grupos de parafusos e filetes de solda (NBR 8800:2024, 6.2 e 6.3), com esforços da barra selecionada"));
    connect(m_connectionsAction, &QAction::triggered, this, &MainWindow::onConnectionManager);   // o dialogo antigo foi retirado da interface (codigo mantido): Ligacoes abre o gerenciador
    m_connectionManagerAction = new QAction(tr("Gerenciador de\nligações"), this);
    m_connectionManagerAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_connectionManagerAction->setToolTip(tr("Lista todas as ligações do modelo com o estado de cada uma (resistência, requerido, resposta mecânica), filtros e \"ir para\"; somente leitura"));
    connect(m_connectionManagerAction, &QAction::triggered, this, &MainWindow::onConnectionManager);
    m_newConnectionAction = new QAction(tr("Nova\nligação"), this);
    m_newConnectionAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_newConnectionAction->setToolTip(tr("Cria uma nova ligação (abre a tela de análise do requisito do nó se um nó estiver selecionado)"));
    connect(m_newConnectionAction, &QAction::triggered, this, &MainWindow::onNewConnectionFromRibbon);
    m_analyzeNodeAction = new QAction(tr("Analisar\nnó"), this);
    m_analyzeNodeAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_analyzeNodeAction->setToolTip(tr("Abre a tela \"Nó N — análise do requisito\" para o nó selecionado no modelo ou no gerenciador"));
    connect(m_analyzeNodeAction, &QAction::triggered, this, &MainWindow::onAnalyzeNodeFromRibbon);
    m_verifyAllConnectionsAction = new QAction(tr("Verificar\ntodas"), this);
    m_verifyAllConnectionsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("check-design.svg")));
    m_verifyAllConnectionsAction->setToolTip(tr("Abre o gerenciador e verifica resistência, comportamento requerido e resposta mecânica de todas as ligações"));
    connect(m_verifyAllConnectionsAction, &QAction::triggered, this, &MainWindow::onVerifyAllConnectionsFromRibbon);
    m_copyConnectionsAction = new QAction(tr("Replicar\nligações"), this);
    m_copyConnectionsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection-copy.svg")));
    m_copyConnectionsAction->setToolTip(tr("Copia uma ligação para outros nós: a cada cópia selecione a barra que se apoia e a barra de apoio; as cópias que não atendem aos esforços do nó de destino ficam em vermelho"));
    connect(m_copyConnectionsAction, &QAction::triggered, this, &MainWindow::onCopyConnections);
    m_jointMomentRotationAction = new QAction(tr("Gráfico\nMomento-Rotação"), this);
    m_jointMomentRotationAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_jointMomentRotationAction->setToolTip(tr("Selecione duas barras que compartilham um nó: diagrama momento-rotação e classificação da rigidez da ligação (NBR 8800:2024, 6.1.2)"));
    m_jointMomentRotationAction->setEnabled(false);
    connect(m_jointMomentRotationAction, &QAction::triggered, this, &MainWindow::onJointMomentRotation);
    m_nodeBehaviorAction = new QAction(tr("Comportamento\ndo nó"), this);
    m_nodeBehaviorAction->setIcon(Structura::UI::actionIcon(QStringLiteral("connection.svg")));
    m_nodeBehaviorAction->setToolTip(tr("Selecione um nó: orienta o comportamento estrutural requerido (rotulado, semirrígido ou rígido) a partir do modelo, antes de definir a ligação (NBR 8800:2024, 6.1.2)"));
    m_nodeBehaviorAction->setEnabled(false);
    connect(m_nodeBehaviorAction, &QAction::triggered, this, &MainWindow::onNodeRequiredBehavior);
    m_exportDstvAction = new QAction(tr("Exportar NC\n(DSTV)"), this);
    m_exportDstvAction->setIcon(Structura::UI::actionIcon(QStringLiteral("dxf.svg")));
    m_exportDstvAction->setToolTip(tr("Grava um arquivo .nc1 (DSTV) por chapa das ligações, com contorno e furação, para máquinas de corte e furação CNC"));
    connect(m_exportDstvAction, &QAction::triggered, this, &MainWindow::onExportDstv);
    m_exportIfcAction = new QAction(tr("Exportar\nIFC"), this);
    m_exportIfcAction->setIcon(Structura::UI::actionIcon(QStringLiteral("dxf.svg")));
    m_exportIfcAction->setToolTip(tr("Exporta as peças de perfil (pilares, vigas e diagonais, com o comprimento de corte e a seção) em IFC4 para BIM e outros programas"));
    connect(m_exportIfcAction, &QAction::triggered, this, &MainWindow::onExportIfc);
    m_sheetsAction = new QAction(tr("Pranchas"), this);
    m_sheetsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("sheets.svg")));
    m_sheetsAction->setToolTip(tr("Gera plantas, elevações com cotas, lista de barras e detalhes de ligações; exporta PDF e DXF"));
    connect(m_sheetsAction, &QAction::triggered, this, &MainWindow::onGenerateDrawings);

    m_integrityAction = new QAction(tr("Integridade") + QLatin1Char(10) + tr("estrutural"), this);
    m_integrityAction->setIcon(Structura::UI::actionIcon(QStringLiteral("model-check.svg")));
    m_integrityAction->setToolTip(tr("NBR 8800:2024, 4.13: travamento dos pilares, força de tração das contenções e ligações, e colapso progressivo por falha acidental de um pilar"));
    connect(m_integrityAction, &QAction::triggered, this, &MainWindow::onStructuralIntegrity);
    m_compositeAction = new QAction(tr("Vigas e lajes\nmistas"), this);
    m_compositeAction->setIcon(Structura::UI::actionIcon(QStringLiteral("composite.svg")));
    m_compositeAction->setToolTip(tr("Viga mista de aço e concreto (NBR 8800, Anexo L) e laje mista com forma de aço incorporada — steel deck (Anexo N)"));
    connect(m_compositeAction, &QAction::triggered, this, &MainWindow::onCompositeFloor);
    m_designSettingsAction = new QAction(tr("Parâmetros"), this);
    m_designSettingsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("design-params.svg")));
    m_designSettingsAction->setToolTip(tr("Aço, comprimentos efetivos, travamentos e combinações do dimensionamento"));
    connect(m_designSettingsAction, &QAction::triggered, this, &MainWindow::onDesignSettings);
    m_verifyDesignAction = new QAction(tr("Verificar\nperfis"), this);
    m_verifyDesignAction->setIcon(Structura::UI::actionIcon(QStringLiteral("check-design.svg")));
    m_verifyDesignAction->setToolTip(tr("Verifica os perfis adotados (NBR 8800 / NBR 14762) com os esforços da última análise"));
    connect(m_verifyDesignAction, &QAction::triggered, this, &MainWindow::onVerifyDesign);
    m_optimizeDesignAction = new QAction(tr("Dimensionar\nperfis"), this);
    m_optimizeDesignAction->setIcon(Structura::UI::actionIcon(QStringLiteral("design-optimize.svg")));
    m_optimizeDesignAction->setToolTip(tr("Adota o perfil mais leve da série que atende, reanalisando até convergir"));
    connect(m_optimizeDesignAction, &QAction::triggered, this, &MainWindow::onOptimizeDesign);
    m_bucklingLengthsAction = new QAction(tr("Comprimentos de\nflambagem (K)"), this);
    m_bucklingLengthsAction->setIcon(Structura::UI::actionIcon(QStringLiteral("design-params.svg")));
    m_bucklingLengthsAction->setToolTip(tr("Define o comprimento de flambagem das barras selecionadas: pelo tipo de vinculação (K teórico ou recomendado), por um K arbitrário ou pelo comprimento efetivo"));
    connect(m_bucklingLengthsAction, &QAction::triggered, this, &MainWindow::onBucklingLengths);
}
