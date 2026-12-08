#include "ConnectionManagerPanel.h"
#include "ui/ConnectionPreview.h"
#include "ConnectionStyle.h"
#include "TableReadability.h"

#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QFileDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QSplitter>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPointer>
#include <QProgressDialog>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QTableWidget>
#include <QThread>
#include <QVBoxLayout>

#include <algorithm>

namespace Structura::UI {

using namespace Structura::App::Services;

namespace {
// A1: as 9 colunas do mockup 01
enum Column { kId, kNode, kPair, kType, kRequiredKind, kResistance, kMechanical, kRequirement, kChanged, kColumnCount };

QString stateKeyToModel(const QString &key)
{
    if (key == QLatin1String("notrun")) return QStringLiteral("notCalculated");
    if (key == QLatin1String("requirement")) return QStringLiteral("requirementFails");
    return key;
}
}

ConnectionManagerPanel::ConnectionManagerPanel(Callbacks callbacks, QWidget *parent)
    : QWidget(parent)
    , m_cb(std::move(callbacks))
{
    setObjectName(QStringLiteral("connectionManagerPanel"));
    setStyleSheet(ConnectionStyle::sharedStyleSheet());
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    // A1: faixa de rascunho ativo na ficha (garante que o rascunho nunca fique inalcancavel ao trocar de tela)
    m_draftBanner = new QWidget;
    m_draftBanner->setObjectName(QStringLiteral("activeDraftBanner"));
    m_draftBanner->setStyleSheet(QStringLiteral(
        "#activeDraftBanner { background:#fff7e0; border:1px solid #d4a017; border-radius:4px; }"));
    auto *draftRow = new QHBoxLayout(m_draftBanner);
    draftRow->setContentsMargins(8, 4, 8, 4);
    draftRow->setSpacing(8);
    m_draftLabel = new QLabel;
    m_draftLabel->setObjectName(QStringLiteral("activeDraftLabel"));
    m_draftLabel->setStyleSheet(QStringLiteral("color:#6b4f00; font-weight:600;"));
    m_returnToDraft = new QPushButton(tr("Voltar ao rascunho"));
    m_returnToDraft->setObjectName(QStringLiteral("returnToDraftButton"));
    ConnectionStyle::markPrimaryButton(m_returnToDraft);
    connect(m_returnToDraft, &QPushButton::clicked, this, [this]() {
        if (m_cb.returnToDraft) {
            m_cb.returnToDraft();
        }
    });
    draftRow->addWidget(m_draftLabel, 1);
    draftRow->addWidget(m_returnToDraft);
    m_draftBanner->hide();
    root->addWidget(m_draftBanner);

    auto *filters = new QHBoxLayout;
    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText(tr("Buscar (nó, viga, tipologia, estado, causa…)"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setToolTip(tr("Busca em todas as colunas, sem diferenciar maiúsculas nem acentos."));
    m_groupCombo = new QComboBox;
    m_groupCombo->setToolTip(tr("Agrupa as linhas por método de análise, nó, tipologia ou pórtico/nível."));
    m_groupCombo->addItem(tr("Agrupar por: método"), QStringLiteral("method"));
    m_groupCombo->addItem(tr("Agrupar por: nenhum"), QStringLiteral("none"));
    m_groupCombo->addItem(tr("Agrupar por: nó"), QStringLiteral("node"));
    m_groupCombo->addItem(tr("Agrupar por: tipologia"), QStringLiteral("type"));
    m_groupCombo->addItem(tr("Agrupar por: pórtico / nível"), QStringLiteral("level"));
    m_typeCombo = new QComboBox;
    m_typeCombo->setToolTip(tr("Filtra pela tipologia da ligação."));
    m_typeCombo->addItem(tr("Todas as tipologias"), -1);
    for (auto *combo : {m_groupCombo, m_typeCombo}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(16);
    }
    m_searchEdit->setMinimumWidth(180);
    m_stateCombo = new QComboBox;   // mantido oculto: os filtros de estado agora sao a lista de filtros salvos
    m_stateCombo->hide();
    for (const auto &key : {"all", "passes", "fails", "unverifiable", "notCalculated", "stale", "requirementFails", "indeterminate", "proposals"}) {
        m_stateCombo->addItem(QString::fromLatin1(key), QString::fromLatin1(key));
    }
    m_exportTable = new QPushButton(tr("Exportar quadro…"));
    m_exportTable->setToolTip(tr("Grava em CSV as linhas e colunas exibidas agora (filtro e busca aplicados)."));
    filters->addWidget(m_searchEdit, 3);
    filters->addWidget(m_groupCombo, 1);
    filters->addWidget(m_typeCombo, 1);
    auto *marks = new QCheckBox(tr("Marcas no 3D"));
    marks->setChecked(true);
    marks->setToolTip(tr("Mostra um selo com o símbolo do estado em cada ligação, no modelo 3D. O filtro mostra só as ligações filtradas."));
    filters->addWidget(marks);
    filters->addWidget(m_exportTable);
    connect(marks, &QCheckBox::toggled, this, [this](bool on) {
        if (m_cb.marksVisibleChanged) {
            m_cb.marksVisibleChanged(on);
        }
    });
    root->addLayout(filters);

    auto *middle = new QHBoxLayout;
    m_filterList = new QListWidget;
    m_filterList->setObjectName(QStringLiteral("savedFilters"));
    m_filterList->setWordWrap(false);   // ajuste 2: uma linha por filtro, sem quebra
    m_filterList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_filterList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_filterList->setTextElideMode(Qt::ElideNone);
    m_filterList->setToolTip(tr("Filtros salvos, com a contagem de ligações de cada um."));
    middle->addWidget(m_filterList, 0, Qt::AlignTop);

    m_table = new QTableWidget(0, kColumnCount);
    {
        QStringList titles = ConnectionManagerModel::columnTitles();
        for (auto &title : titles) {
            title.replace(QLatin1Char(' '), QLatin1Char(10));   // o cabecalho quebra linha (nunca e cortado); o CSV mantem o titulo em uma linha
        }
        m_table->setHorizontalHeaderLabels(titles);
    }
    m_table->verticalHeader()->hide();
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);   // C5: acoes em lote sobre a selecao
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);   // somente leitura
    m_table->setAlternatingRowColors(true);
    // ajuste 5 + U0: a linha selecionada e o cabecalho seguem o proto.css, mantendo a fonte 9pt da tabela
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget { font-size:9pt; background:#ffffff; gridline-color:#e3e8f0; border:1px solid #cbd4e2; color:#1b2430; }"
        "QHeaderView::section { font-size:9pt; background:#eef2f8; color:#1b2430; font-weight:600; border:1px solid #e3e8f0; padding:2px 4px; }"
        "QTableWidget::item:selected { background:#dcecf7; color:#1b2430; }"
        "QTableWidget::item:selected:!active { background:#dcecf7; color:#1b2430; }"));
    makeTableReadable(m_table, {kType, kResistance, kMechanical, kRequirement}, {}, 110);   // P4: texto longo quebra linha; nada e cortado
    {
        QFont f = m_table->font();
        f.setPointSizeF(9.0);   // densidade de planilha: 9 colunas legiveis em 1366 px
        m_table->setFont(f);
        m_table->horizontalHeader()->setFont(f);
    }
    m_table->horizontalHeader()->setMinimumSectionSize(44);
    {
        // ordem do mockup (ID, No, Par, Tipologia, Requerido, Resistencia, Resposta mecanica, Ao requerido, Alterada) e larguras ESTAVEIS: as colunas curtas tem largura
        // fixa pelo maior texto possivel (nao mudam depois de "Verificar todas"); so as de texto longo dividem o que sobra
        auto *header = m_table->horizontalHeader();
        header->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        for (int col = 0; col < kColumnCount; ++col) {
            if (auto *hi = m_table->horizontalHeaderItem(col)) {
                hi->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            }
        }
        const QFontMetrics fm(m_table->font());
        const QList<QPair<int, QString>> fixed {{kId, QStringLiteral("99999")}, {kNode, QStringLiteral("99999")}, {kPair, QStringLiteral("99999 → 99999")},
                                                 {kRequiredKind, QStringLiteral("Semirrígida")}, {kChanged, QStringLiteral("desatualizada")}};
        for (const auto &f : fixed) {
            header->setSectionResizeMode(f.first, QHeaderView::Fixed);
            header->resizeSection(f.first, std::max(header->sectionSizeHint(f.first), fm.horizontalAdvance(f.second) + 16));
        }
    }   // A1: 9 colunas em 1366 px; so as de texto longo dividem o espaco que sobra
    middle->addWidget(m_table, 1);

    // painel de resumo (A1c + Bloco 1 item 1): selo menor ao lado do titulo (nao por cima), com rolagem interna para nunca cortar nem sobrepor
    auto *sideScroll = new QScrollArea;
    sideScroll->setObjectName(QStringLiteral("summaryScroll"));
    sideScroll->setFixedWidth(236);
    sideScroll->setWidgetResizable(true);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideScroll->setFrameShape(QFrame::NoFrame);
    auto *side = new QWidget;
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(6, 0, 4, 0);
    sideLayout->setSpacing(4);
    m_sumImage = new QLabel;
    m_sumImage->setObjectName(QStringLiteral("summaryImage"));
    m_sumImage->setAlignment(Qt::AlignCenter);
    m_sumImage->setFixedSize(28, 28);
    m_sumTitle = new QLabel(tr("Selecione uma linha"));
    m_sumTitle->setObjectName(QStringLiteral("summaryTitle"));
    m_sumTitle->setWordWrap(true);
    m_sumTitle->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_sumTitle->setStyleSheet(QStringLiteral("font-weight:700;"));
    auto *titleRow = new QHBoxLayout;
    titleRow->setContentsMargins(0, 0, 0, 0);
    titleRow->setSpacing(8);
    titleRow->addWidget(m_sumImage, 0, Qt::AlignTop);
    titleRow->addWidget(m_sumTitle, 1);
    sideLayout->addLayout(titleRow);
    m_sumDrawing = new ConnectionPreview;   // IM-15 (mockup 01): desenho da ligacao selecionada no resumo
    m_sumDrawing->setObjectName(QStringLiteral("summaryDrawing"));
    m_sumDrawing->setDimensioned2D(true);
    m_sumDrawing->setMinimumSize(0, 0);
    m_sumDrawing->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // cabe na largura do resumo (nao o alarga)
    m_sumDrawing->setFixedHeight(184);   // tamanho util: a viga, a chapa e as fileiras ficam legiveis (o resumo rola se o painel for baixo)
    m_sumDrawing->hide();
    auto *actionsSlot = new QVBoxLayout;   // as acoes ficam acima do desenho: visiveis mesmo com o painel baixo
    actionsSlot->setContentsMargins(0, 0, 0, 0);
    sideLayout->addLayout(actionsSlot);
    m_sumState = new QLabel;
    m_sumState->setWordWrap(true);
    m_sumBlock = new QLabel;
    m_sumBlock->setObjectName(QStringLiteral("summaryStateBlock"));
    m_sumBlock->setWordWrap(true);
    m_sumBlock->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_sumCause = new QLabel;
    m_sumCause->setObjectName(QStringLiteral("summaryCause"));
    m_sumCause->setWordWrap(true);
    m_sumCause->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_sumCause->setStyleSheet(QStringLiteral("color:#5a6472;"));
    m_sumOpen = new QPushButton(tr("Abrir ficha"));
    ConnectionStyle::markPrimaryButton(m_sumOpen);
    m_sumShow = new QPushButton(tr("Mostrar no modelo"));
    m_sumGoToField = new QPushButton(tr("Ir para o campo"));
    m_sumGoToField->setObjectName(QStringLiteral("goToFieldButton"));
    m_sumGoToField->setToolTip(tr("Abre a ficha em edição no primeiro dado que falta para verificar esta ligação."));
    m_sumGoToField->hide();
    auto *actionsRow = new QHBoxLayout;
    actionsRow->setContentsMargins(0, 0, 0, 0);
    actionsRow->setSpacing(4);
    actionsRow->addWidget(m_sumOpen, 1);   // ajuste 3: as acoes ficam junto do resumo
    actionsRow->addWidget(m_sumShow, 1);
    actionsRow->addWidget(m_sumGoToField, 1);
    actionsSlot->addLayout(actionsRow);
    m_sumState->hide();   // o estado geral ja aparece no selo e na linha "Resistência/Ao requerido": nao se repete (texto mantido para leitura)
    m_sumDelivers = new QLabel;
    m_sumDelivers->setObjectName(QStringLiteral("summaryDelivers"));
    m_sumDelivers->setWordWrap(true);
    m_sumDelivers->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    m_sumDelivers->hide();
    sideLayout->addWidget(m_sumDelivers);
    auto *stateCaption = new QLabel(tr("Estado"));
    ConnectionStyle::markSectionHeader(stateCaption);
    stateCaption->setStyleSheet(QStringLiteral("font-weight:700; font-size:10pt; color:#0a6a9b; border-bottom:1px solid #cbd4e2;"));
    sideLayout->addWidget(stateCaption);
    m_sumBlock->setTextFormat(Qt::RichText);
    sideLayout->addWidget(m_sumBlock);
    auto *causeCaption = new QLabel(tr("Causa principal"));
    ConnectionStyle::markSectionHeader(causeCaption);
    causeCaption->setStyleSheet(QStringLiteral("font-weight:700; font-size:10pt; color:#0a6a9b; border-bottom:1px solid #cbd4e2;"));
    sideLayout->addWidget(causeCaption);
    sideLayout->addWidget(m_sumCause);
    sideLayout->addWidget(m_sumDrawing);   // X3(o): o desenho vem depois de "Estado" e "Causa principal" (o painel baixo os cortava)
    sideLayout->addStretch(1);
    sideScroll->setWidget(side);
    middle->addWidget(sideScroll);
    root->addLayout(middle, 1);

    m_emptyNotice = new QLabel;
    m_emptyNotice->setObjectName(QStringLiteral("emptyManagerNotice"));
    m_emptyNotice->setWordWrap(true);
    m_emptyNotice->setAlignment(Qt::AlignCenter);
    m_emptyNotice->setStyleSheet(QStringLiteral("color:#5b6777; font-size:10.5pt; padding:6px;"));
    m_emptyNotice->hide();
    root->addWidget(m_emptyNotice);

    m_summary = new QLabel;
    m_summary->setWordWrap(true);
    m_summary->setStyleSheet(QStringLiteral("color:#5a6472;"));
    root->addWidget(m_summary);

    auto *buttons = new QGridLayout;
    m_verifyAll = new QPushButton(tr("Verificar todas"));
    m_calcAllReq = new QPushButton(tr("Calcular requerido e curva de todas"));
    m_calcAllReq->setToolTip(tr("Calcula resposta mecânica (curva M–θ) e comparação ao requerido de todas as ligações em segundo plano, com progresso e Cancelar."));
    m_goTo = new QPushButton(tr("Ir para no modelo"));
    m_sheet = new QPushButton(tr("Ficha…"));
    m_edit = new QPushButton(tr("Editar…"));
    m_editFromNode = new QPushButton(tr("Editar a partir do nó"));
    m_editFromNode->setToolTip(tr("Edita a ligação existente do nó selecionado no modelo (mesmo número; nada é recriado)."));
    m_remove = new QPushButton(tr("Excluir…"));
    m_undoRemove = new QPushButton(tr("Desfazer exclusão"));
    m_replace = new QPushButton(tr("Substituir tipologia…"));
    m_copy = new QPushButton(tr("Copiar ligações…"));
    m_create = new QPushButton(tr("Nova ligação…"));
    m_analyzeNode = new QPushButton(tr("Analisar nó"));
    m_analyzeNode->setObjectName(QStringLiteral("analyzeNodeButton"));
    m_analyzeNode->setToolTip(tr("Abre a tela \"Nó N — análise do requisito\" (barras do nó, declarações do projeto e pares disponíveis para criar ligações)."));
    m_batch = new QPushButton(tr("Ações em lote ▾"));
    m_batch->setToolTip(tr("Agem sobre a seleção (Ctrl/Shift) ou sobre as linhas do filtro (Selecionar todas). Nada é alterado sem confirmação e as alterações entram no desfazer."));
    {
        auto *menu = new QMenu(m_batch);
        auto report = [this](const BatchReport &r) {
            QMessageBox::information(this, tr("Relatório do lote"),
                                     tr("%1 de %2 ligação(ões) processada(s)%3; %4 mudaram de estado.\n\n%5").arg(r.processed).arg(r.total).arg(r.cancelled ? tr(" (CANCELADO)") : QString()).arg(r.changed).arg(r.lines.join(QStringLiteral("\n"))));
        };
        menu->addAction(tr("Selecionar todas as exibidas"), this, [this]() { selectAllVisible(); });
        menu->addAction(tr("Reverificar as desatualizadas / não calculadas"), this, [this, report]() { report(reverifyStale()); });
        menu->addAction(tr("Verificar as selecionadas (resistência)"), this, [this, report]() { report(verifySelected()); });
        menu->addAction(tr("Calcular requerido e resposta mecânica das selecionadas"), this, [this, report]() { report(computeFullForSelected()); });
        menu->addSeparator();
        menu->addAction(tr("Usar as dimensões do modelo nas selecionadas"), this, [this]() { useModelDimensionsOnSelected(); });
        menu->addAction(tr("Preencher com o padrão para revisar…"), this, [this]() { fillDefaultsOnSelected(); });
        menu->addAction(tr("Limpar ligações duplicadas…"), this, [this]() { cleanDuplicates(); });
        menu->addAction(tr("Excluir as selecionadas…"), this, [this]() { removeSelectedMany(); });
        menu->addAction(tr("Copiar memorial das selecionadas"), this, [this]() { copyMemorialOfSelected(); });
        m_batch->setMenu(menu);
    }
    m_open = new QPushButton(tr("Abrir ligação…"));
    m_openAvailable = static_cast<bool>(m_cb.openDialog);   // o dialogo antigo foi retirado da interface
    m_calculator = new QPushButton(tr("Calculadora avulsa…"));
    m_calculator->setToolTip(tr("Verifica uma ligação fora do modelo (janela própria)."));
    m_useModel = new QPushButton(tr("Usar as dimensões do modelo (todas)"));
    m_useModel->setToolTip(tr("Grava, em todas as ligações que divergem, as dimensões e o aço (fy/fu) das seções do modelo. As demais verificações continuam valendo."));
    {
        // so as acoes principais ficam na faixa; as demais vao em "Mais acoes" (os botoes continuam existindo, ocultos, e o menu os aciona)
        m_more = new QPushButton(tr("Mais ações ▾"));
        auto *menu = new QMenu(m_more);
        const QList<QPushButton *> secondary {m_goTo, m_sheet, m_editFromNode, m_open, m_replace, m_copy, m_calculator, m_useModel};
        QList<QPair<QPushButton *, QAction *>> pairs;
        for (auto *b : secondary) {
            b->setParent(this);
            b->hide();
            auto *action = menu->addAction(b->text(), this, [b]() { b->click(); });
            action->setToolTip(b->toolTip());
            pairs.append({b, action});
        }
        connect(menu, &QMenu::aboutToShow, this, [this, pairs]() {
            for (const auto &p : pairs) {
                p.second->setEnabled(p.first->isEnabled());
                p.second->setVisible(p.first != m_open || m_openAvailable);
            }
        });
        m_more->setMenu(menu);
        int index = 0;
        for (auto *b : {m_verifyAll, m_calcAllReq, m_batch, m_create, m_analyzeNode, m_edit, m_remove, m_undoRemove, m_more}) {
            buttons->addWidget(b, 0, index++);
        }
    }
    root->addLayout(buttons);

    connect(m_filterList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (row >= 0 && m_filterList->item(row)) {
            const QString key = m_filterList->item(row)->data(Qt::UserRole).toString();
            if (key != m_stateFilter) {
                setStateFilter(key);
            }
        }
    });
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &text) { setSearch(text); });
    connect(m_groupCombo, &QComboBox::currentIndexChanged, this, [this]() { setGrouping(m_groupCombo->currentData().toString()); });
    connect(m_exportTable, &QPushButton::clicked, this, [this]() {
        QString path = m_cb.saveCsvPath ? m_cb.saveCsvPath() : QFileDialog::getSaveFileName(this, tr("Exportar quadro"), QStringLiteral("ligacoes.csv"), tr("CSV (*.csv)"));
        if (!path.isEmpty() && !exportTable(path)) {
            QMessageBox::warning(this, tr("Exportar quadro"), tr("Não foi possível gravar o arquivo."));
        }
    });
    connect(m_sumOpen, &QPushButton::clicked, this, [this]() { openSheetForSelected(false); });
    connect(m_sumShow, &QPushButton::clicked, this, [this]() { goToSelected(); });
    connect(m_sumGoToField, &QPushButton::clicked, this, [this]() { goToMissingFieldOfSelected(); });
    connect(m_typeCombo, &QComboBox::currentIndexChanged, this, [this]() { setTypeFilter(m_typeCombo->currentData().toInt()); });
    connect(m_verifyAll, &QPushButton::clicked, this, [this]() {
        // A1: acima de 50 ligacoes roda resistencia rapida (< 1 s); requerido e resposta mecanica ficam sob demanda (ficha ou lote com progresso/Cancelar).
        verifyAll(m_connections.size() <= 50);
    });
    connect(m_calcAllReq, &QPushButton::clicked, this, [this]() { verifyAllRequirementInBackground(); });
    connect(m_goTo, &QPushButton::clicked, this, [this]() { goToSelected(); });
    connect(m_open, &QPushButton::clicked, this, [this]() { openSelected(); });
    connect(m_sheet, &QPushButton::clicked, this, [this]() { openSheetForSelected(false); });
    connect(m_calculator, &QPushButton::clicked, this, [this]() {
        if (m_cb.calculator) {
            m_cb.calculator();
        }
    });
    connect(m_remove, &QPushButton::clicked, this, [this]() { removeSelected(); });
    connect(m_undoRemove, &QPushButton::clicked, this, [this]() { restoreRemoved(); });
    connect(m_replace, &QPushButton::clicked, this, [this]() { replaceSelected(); });
    connect(m_copy, &QPushButton::clicked, this, [this]() { copyRequested(); });
    connect(m_create, &QPushButton::clicked, this, [this]() { createRequested(); });
    connect(m_analyzeNode, &QPushButton::clicked, this, [this]() { analyzeSelectedNode(); });
    connect(m_edit, &QPushButton::clicked, this, [this]() { openSheetForSelected(true); });
    // A2: duplo clique real no viewport da tabela abre a tela do no (linha proposta) ou a ficha (ligacao existente)
    class TableDoubleClickFilter final : public QObject
    {
    public:
        TableDoubleClickFilter(QTableWidget *table, std::function<void(int)> onRow, QObject *parent)
            : QObject(parent), m_table(table), m_onRow(std::move(onRow)) {}
    protected:
        bool eventFilter(QObject *, QEvent *event) override
        {
            if (event->type() == QEvent::MouseButtonDblClick) {
                auto *me = static_cast<QMouseEvent *>(event);
                if (me->button() == Qt::LeftButton) {
                    const QModelIndex idx = m_table->indexAt(me->pos());
                    if (idx.isValid() && m_onRow) {
                        m_onRow(idx.row());
                        return true;
                    }
                }
            }
            return false;
        }
    private:
        QTableWidget *m_table;
        std::function<void(int)> m_onRow;
    };
    auto handleDoubleClickRow = [this](int row) {
        if (isProposalRow(row) && row < m_rowProposalIndex.size() && m_rowProposalIndex.at(row) >= 0) {
            const auto &prop = m_rowProposal.at(m_rowProposalIndex.at(row));
            if (m_cb.openNodeScreen && prop.nodeId > 0) {
                m_cb.openNodeScreen(prop.nodeId);
            }
            return;
        }
        if (connectionIndexAt(row) >= 0) {
            openSheetForSelected(false);
        }
    };
    m_table->viewport()->installEventFilter(new TableDoubleClickFilter(m_table, handleDoubleClickRow, m_table));
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [handleDoubleClickRow](int row, int) { handleDoubleClickRow(row); });
    connect(m_editFromNode, &QPushButton::clicked, this, [this]() { editFromSelectedNode(); });
    connect(m_useModel, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, tr("Ligações"), tr("Aplicar as dimensões e o aço das seções do modelo em todas as ligações que divergem?")) == QMessageBox::Yes) {
            applyModelDimensionsToAll();
        }
    });
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this]() {
        completeSelectedState();
        updateSummaryPanel();
        const bool any = selectedConnection() != nullptr;
        m_goTo->setEnabled(any);
        m_open->setEnabled(any);
        m_sheet->setEnabled(any);
        m_edit->setEnabled(any);
        m_remove->setEnabled(any);
        m_replace->setEnabled(any);
        if (!m_syncing && any && m_cb.selectInModel) {   // painel -> modelo (sem enquadrar; "Ir para" enquadra)
            m_cb.selectInModel(*selectedConnection());
        }
    });
    m_goTo->setEnabled(false);
    m_open->setEnabled(false);
    m_sheet->setEnabled(false);
    m_edit->setEnabled(false);
    m_remove->setEnabled(false);
    m_replace->setEnabled(false);
    m_sumOpen->setEnabled(false);
    m_sumShow->setEnabled(false);
    reload();
}

ConnectionManagerPanel::~ConnectionManagerPanel()
{
    if (m_bgCancel) {
        m_bgCancel->store(true);
    }
    if (m_bgThread) {
        m_bgThread->wait(5000);
    }
}

void ConnectionManagerPanel::reset()
{
    if (m_bgCancel) {
        m_bgCancel->store(true);
    }
    m_states.clear();
    m_lastMs = 0;
    m_statusNote.clear();
    m_pairsDirty = true;
    m_inputsFn = nullptr;
    setActiveDraftConnectionId(0);
    m_table->clearSelection();
    reload();
}

void ConnectionManagerPanel::reload()
{
    m_connections = m_cb.connections ? m_cb.connections() : QVector<NodeConnection> {};
    m_pairsDirty = true;
    m_statusNote.clear();
    m_inputsFn = nullptr;   // o modelo pode ter mudado: a proxima selecao monta de novo
    if (m_calcAllReq) {
        m_calcAllReq->setVisible(m_connections.size() > 50);
    }
    // tipologias presentes
    const QSet<int> before = [&] {
        QSet<int> s;
        for (int i = 1; i < m_typeCombo->count(); ++i) {
            s.insert(m_typeCombo->itemData(i).toInt());
        }
        return s;
    }();
    QSet<int> present;
    for (const auto &c : m_connections) {
        present.insert(c.type);
    }
    if (present != before) {
        const int keep = m_typeFilter;
        m_typeCombo->blockSignals(true);
        m_typeCombo->clear();
        m_typeCombo->addItem(tr("Todas as tipologias"), -1);
        QList<int> types = present.values();
        std::sort(types.begin(), types.end());
        for (const int type : types) {
            m_typeCombo->addItem(ConnectionService::typeName(type), type);
        }
        const int index = m_typeCombo->findData(keep);
        m_typeCombo->setCurrentIndex(index >= 0 ? index : 0);
        m_typeFilter = index >= 0 ? keep : -1;
        m_typeCombo->blockSignals(false);
    }
    // estados conhecidos: marcados "desatualizada" se as entradas mudaram desde o calculo
    if (!m_states.isEmpty() && m_cb.stateInputsFactory) {
        const auto inputs = m_cb.stateInputsFactory();
        for (const auto &c : m_connections) {
            auto it = m_states.find(c.id);
            if (it != m_states.end()) {
                StateContext ctx = inputs(c, m_connections).context;
                if (!ctx.lookup) {
                    ctx.lookup = m_cb.modelMember;
                }
                it.value().freshness = ConnectionStateService::freshness(it.value(), c, ctx);
            }
        }
    }
    rebuildTable();
}

qint64 ConnectionManagerPanel::verifyAll(bool withRequirement)
{
    QElapsedTimer timer;
    timer.start();
    m_connections = m_cb.connections ? m_cb.connections() : QVector<NodeConnection> {};
    if (m_calcAllReq) {
        m_calcAllReq->setVisible(m_connections.size() > 50);
    }
    const auto inputs = m_cb.stateInputsFactory ? m_cb.stateInputsFactory() : InputsFn {};
    m_inputsFn = inputs;
    const QHash<int, ConnectionState> previous = m_states;
    m_states.clear();
    int done = 0;
    int recomputed = 0;
    const int total = m_connections.size();
    bool cancelled = false;
    for (int i = 0; i < m_connections.size(); ++i) {
        if (m_cb.progress && !m_cb.progress(done, total)) {
            cancelled = true;
            // cancelado: o que falta mantem o estado anterior (se houver)
            for (const auto &rest : m_connections) {
                if (!m_states.contains(rest.id) && previous.contains(rest.id)) {
                    m_states.insert(rest.id, previous.value(rest.id));
                }
            }
            break;
        }
        const int connId = m_connections.at(i).id;
        // A2: quando ja ha estado calculado na sessao, confere a impressao digital ANTES de recalcular esforcos (evita O(N) em 2o clique sem mudancas)
        const auto old = previous.constFind(connId);
        if (old != previous.constEnd() && (!withRequirement || old->mechanical != MechanicalStatus::NotComputed)) {
            StateInputs checkIn = inputs ? inputs(m_connections.at(i), m_connections) : StateInputs {};
            if (!checkIn.context.lookup) {
                checkIn.context.lookup = m_cb.modelMember;
            }
            if (old->fingerprint == ConnectionStateService::fingerprint(m_connections.at(i), checkIn.context)) {
                ConnectionState kept = old.value();
                kept.freshness = Freshness::Current;
                m_states.insert(connId, kept);
                ++done;
                continue;
            }
        }
        // os esforcos primeiro: na 1a iteracao pedir esforcos pode rodar a analise e gravar chaves de equilibrio do no
        // (nmCount/nm0/ne0) em m_extras.connections; relemos m_connections apenas em i == 0 (evita N copias de N ligacoes em lotes grandes).
        const auto computedForces = m_cb.forces ? m_cb.forces(m_connections.at(i), m_connections) : std::nullopt;
        if (i == 0 && m_cb.connections) {
            const auto freshAll = m_cb.connections();
            if (freshAll.size() == m_connections.size()) {
                m_connections = freshAll;
            }
        }
        const NodeConnection &c = (i < m_connections.size() && m_connections.at(i).id == connId) ? m_connections.at(i) : m_connections.at(std::min(i, static_cast<int>(m_connections.size()) - 1));
        StateInputs in = inputs ? inputs(c, m_connections) : StateInputs {};
        if (!in.context.lookup) {
            in.context.lookup = m_cb.modelMember;
        }
        in.forces = computedForces;
        // 1c: estado ja calculado com a MESMA impressao digital das entradas continua valido (requerido e resposta mecanica incluidos)
        if (old != previous.constEnd() && old->fingerprint == ConnectionStateService::fingerprint(c, in.context) && (!withRequirement || old->mechanical != MechanicalStatus::NotComputed)) {
            ConnectionState kept = old.value();
            kept.freshness = Freshness::Current;
            m_states.insert(c.id, kept);
        } else {
            in.withMechanical = withRequirement;
            if (!withRequirement) {
                in.requirement = {};
            }
            const auto state = ConnectionStateService::compute(c, in);
            m_states.insert(c.id, state);
            ++recomputed;
            if (m_cb.stateChanged) {
                m_cb.stateChanged(state);
            }
        }
        ++done;
    }
    if (m_cb.progress && !cancelled) {
        m_cb.progress(total, total);
    }
    const qint64 elapsed = timer.elapsed();
    // A2: quando nada precisou ser recalculado, NAO sobrescreve m_lastMs, NAO refaz tabela nem 3D, e exibe aviso explicito no status e no resumo.
    if (!cancelled && recomputed == 0 && total > 0) {
        m_statusNote = tr("Nada a reverificar: todas as %1 ligações já estão atualizadas.").arg(total);
        if (m_summary) {
            m_summary->setText(summaryText());
        }
        if (m_cb.statusMessage) {
            m_cb.statusMessage(m_statusNote);
        }
        return elapsed;
    }
    m_statusNote.clear();
    m_lastMs = elapsed;
    rebuildTable();
    if (!cancelled && total > 0) {
        const QString note = tr("Verificadas %1 de %2 ligações (%3 ms)%4.").arg(recomputed).arg(total).arg(m_lastMs)
                                 .arg(withRequirement ? QString() : tr(" — resistência (requerido/curva sob demanda)"));
        if (m_cb.statusMessage) {
            m_cb.statusMessage(note);
        }
    }
    if (m_cb.finished) {
        m_cb.finished();
    }
    return m_lastMs;
}

void ConnectionManagerPanel::verifyAllRequirementInBackground()
{
    if (m_bgRunning) {
        return;
    }
    m_connections = m_cb.connections ? m_cb.connections() : QVector<NodeConnection> {};
    if (m_connections.isEmpty()) {
        return;
    }
    const auto inputs = m_cb.stateInputsFactory ? m_cb.stateInputsFactory() : InputsFn {};
    m_inputsFn = inputs;
    struct BgItem {
        NodeConnection connection;
        StateInputs inputs;
    };
    QVector<BgItem> items;
    items.reserve(m_connections.size());
    for (const auto &c : m_connections) {
        const auto known = m_states.constFind(c.id);
        if (known != m_states.constEnd() && known->mechanical != MechanicalStatus::NotComputed && known->freshness == Freshness::Current) {
            continue;
        }
        StateInputs in = inputs ? inputs(c, m_connections) : StateInputs {};
        if (!in.context.lookup) {
            in.context.lookup = m_cb.modelMember;
        }
        in.forces = m_cb.forces ? m_cb.forces(c, m_connections) : std::nullopt;
        in.withMechanical = true;
        items.append({c, std::move(in)});
    }
    if (items.isEmpty()) {
        m_statusNote = tr("Nada a calcular: todas as %1 ligações já têm requerido e curva atualizados.").arg(m_connections.size());
        if (m_summary) {
            m_summary->setText(summaryText());
        }
        if (m_cb.statusMessage) {
            m_cb.statusMessage(m_statusNote);
        }
        return;
    }

    m_bgRunning = true;
    auto cancelFlag = std::make_shared<std::atomic<bool>>(false);
    m_bgCancel = cancelFlag;
    const int total = items.size();

    QPointer<QProgressDialog> dlg = new QProgressDialog(
        tr("Calculando requerido e curva M–θ (%1 ligações)…").arg(total), tr("Cancelar"), 0, total, this);
    dlg->setWindowModality(Qt::NonModal);
    dlg->setMinimumDuration(0);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setValue(0);
    dlg->show();
    connect(dlg, &QProgressDialog::canceled, this, [cancelFlag]() { cancelFlag->store(true); });

    QPointer<ConnectionManagerPanel> self(this);
    auto *thread = QThread::create([self, dlg, cancelFlag, items = std::move(items), total]() mutable {
        int done = 0;
        QElapsedTimer timer;
        timer.start();
        for (int i = 0; i < items.size(); ++i) {
            if (cancelFlag->load()) {
                break;
            }
            const auto state = ConnectionStateService::compute(items.at(i).connection, items.at(i).inputs);
            ++done;
            const int currentDone = done;
            QMetaObject::invokeMethod(self, [self, dlg, state, currentDone]() {
                if (!self) {
                    return;
                }
                self->m_states.insert(state.connectionId, state);
                if (self->m_cb.stateChanged) {
                    self->m_cb.stateChanged(state);
                }
                if (dlg) {
                    dlg->setValue(currentDone);
                }
            }, Qt::QueuedConnection);
        }
        const bool wasCancelled = cancelFlag->load();
        const qint64 elapsed = timer.elapsed();
        QMetaObject::invokeMethod(self, [self, dlg, done, total, wasCancelled, elapsed]() {
            if (dlg) {
                dlg->close();
            }
            if (!self) {
                return;
            }
            self->m_bgRunning = false;
            self->m_bgThread = nullptr;
            self->m_statusNote = wasCancelled
                ? tr("Requerido e curva cancelados: %1 de %2 ligações calculadas (%3 ms).").arg(done).arg(total).arg(elapsed)
                : tr("Requerido e curva calculados para %1 de %2 ligações (%3 ms).").arg(done).arg(total).arg(elapsed);
            self->rebuildTable();
            if (self->m_cb.statusMessage) {
                self->m_cb.statusMessage(self->m_statusNote);
            }
            if (self->m_cb.finished) {
                self->m_cb.finished();
            }
        }, Qt::QueuedConnection);
    });
    m_bgThread = thread;
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void ConnectionManagerPanel::setStateFilter(const QString &key)
{
    m_stateFilter = stateKeyToModel(key);
    rebuildTable();
}

void ConnectionManagerPanel::setSearch(const QString &text)
{
    m_search = text;
    if (m_searchEdit && m_searchEdit->text() != text) {
        m_searchEdit->blockSignals(true);
        m_searchEdit->setText(text);
        m_searchEdit->blockSignals(false);
    }
    rebuildTable();
}

void ConnectionManagerPanel::setGrouping(const QString &key)
{
    m_grouping = key;
    const int index = m_groupCombo->findData(key);
    if (index >= 0 && m_groupCombo->currentIndex() != index) {
        m_groupCombo->blockSignals(true);
        m_groupCombo->setCurrentIndex(index);
        m_groupCombo->blockSignals(false);
    }
    rebuildTable();
}

void ConnectionManagerPanel::setTypeFilter(int type)
{
    m_typeFilter = type;
    const int index = m_typeCombo->findData(type);
    if (index >= 0 && m_typeCombo->currentIndex() != index) {
        m_typeCombo->blockSignals(true);
        m_typeCombo->setCurrentIndex(index);
        m_typeCombo->blockSignals(false);
    }
    rebuildTable();
}

void ConnectionManagerPanel::setActiveDraftConnectionId(int connectionId)
{
    m_activeDraftId = connectionId > 0 ? connectionId : 0;
    if (!m_draftBanner || !m_draftLabel) {
        return;
    }
    if (m_activeDraftId > 0) {
        m_draftLabel->setText(tr("Rascunho não aplicado na L-%1").arg(m_activeDraftId, 3, 10, QLatin1Char('0')));
        m_draftBanner->show();
    } else {
        m_draftBanner->hide();
    }
}

void ConnectionManagerPanel::feedModel()
{
    QVector<NodeConnection> shown;
    for (const auto &c : m_connections) {
        if (m_typeFilter < 0 || c.type == m_typeFilter) {
            shown.append(c);
        }
    }
    if (m_pairsDirty) {
        m_cachedPairs = m_cb.pairs ? m_cb.pairs() : QVector<ConnectionManagerModel::Pair> {};
        m_pairsDirty = false;
    }
    const QVector<ConnectionManagerModel::Pair> pairs = (m_typeFilter < 0) ? m_cachedPairs : QVector<ConnectionManagerModel::Pair> {};
    m_model.setData(shown, m_states, pairs, m_cb.levelOf);
    m_model.setSearch(m_search);
    m_model.setFilter(m_stateFilter);
    m_model.setGrouping(m_grouping);
}

int ConnectionManagerPanel::connectionIndexAt(int row) const
{
    return row >= 0 && row < m_rowConn.size() && m_rowConn.at(row) >= 0 ? m_rowConn.at(row) : -1;
}

void ConnectionManagerPanel::rebuildTable()
{
    feedModel();
    // filtros salvos com contagens (calculadas sobre todas as ligacoes, nao dependem do filtro nem da busca)
    {
        const auto saved = m_model.savedFilters();
        m_filterList->blockSignals(true);
        m_filterList->clear();
        int current = 0;
        for (int i = 0; i < saved.size(); ++i) {
            auto *item = new QListWidgetItem(QStringLiteral("%1  (%2)").arg(saved.at(i).title).arg(saved.at(i).count));
            item->setData(Qt::UserRole, saved.at(i).key);
            m_filterList->addItem(item);
            if (saved.at(i).key == m_stateFilter) {
                current = i;
            }
        }
        m_filterList->setCurrentRow(current);
        m_filterList->blockSignals(false);
        int widest = 0;
        for (int i = 0; i < m_filterList->count(); ++i) {
            widest = std::max(widest, m_filterList->fontMetrics().horizontalAdvance(m_filterList->item(i)->text()));
        }
        m_filterList->setFixedWidth(widest + 26);   // cabe a linha mais longa (com contagem de 4 digitos) sem quebra
        m_filterList->setFixedHeight(m_filterList->count() * m_filterList->sizeHintForRow(0) + 8);
    }
    QHash<int, int> indexById;
    for (int i = 0; i < m_connections.size(); ++i) {
        indexById.insert(m_connections.at(i).id, i);
    }
    m_visible.clear();
    m_rowConn.clear();
    m_rowProposal.clear();
    m_rowProposalIndex.clear();
    const auto groups = m_model.groups();
    const bool grouped = m_grouping != QLatin1String("none");
    int rowCount = 0;
    for (const auto &g : groups) {
        rowCount += g.rows.size() + (grouped ? 1 : 0);
    }
    m_table->setUpdatesEnabled(false);
    m_table->blockSignals(true);
    m_table->clearSpans();
    m_table->setRowCount(rowCount);
    int row = 0;
    const QFont boldFont = [this] {
        QFont f = m_table->font();
        f.setBold(true);
        return f;
    }();
    for (const auto &g : groups) {
        if (grouped) {
            m_rowConn.append(-1);
            m_rowProposalIndex.append(-1);
            for (int col = 0; col < kColumnCount; ++col) {
                auto *item = new QTableWidgetItem(col == 0 ? QStringLiteral("▾ %1  (%2)").arg(g.title).arg(g.rows.size()) : QString());
                item->setFlags(Qt::ItemIsEnabled);   // nao selecionavel
                item->setFont(boldFont);
                item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                item->setSizeHint(QSize(1, m_table->fontMetrics().height() + 8));   // celula mesclada: o titulo nao pode alargar a coluna ID
                item->setBackground(QColor(0xe9, 0xed, 0xf3));
                item->setForeground(QColor(0x20, 0x28, 0x34));
                m_table->setItem(row, col, item);
            }
            m_table->setSpan(row, 0, 1, kColumnCount);
            ++row;
        }
        for (const auto &r : g.rows) {
            int connIndex = -2;
            int proposalIndex = -1;
            if (!r.proposal) {
                connIndex = indexById.value(r.id, -1);
                m_visible.append(connIndex);
            } else {
                m_rowProposal.append(r);
                proposalIndex = m_rowProposal.size() - 1;
            }
            m_rowConn.append(connIndex);
            m_rowProposalIndex.append(proposalIndex);
            for (int col = 0; col < kColumnCount; ++col) {
                auto *item = new QTableWidgetItem(m_model.cell(r, col));
                item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
                if (r.proposal) {
                    item->setForeground(QColor(0x6b, 0x76, 0x85));
                    QFont f = item->font();
                    f.setItalic(true);
                    item->setFont(f);
                }
                if (col == kResistance && !r.proposal) {
                    const auto symbol = ConnectionStateService::visualColorHex(ConnectionStateService::visualState(r.state));
                    item->setForeground(QColor(symbol));
                    item->setToolTip(r.state.cause);
                }
                m_table->setItem(row, col, item);
            }
            ++row;
        }
    }
    m_table->blockSignals(false);
    m_table->setUpdatesEnabled(true);
    refitTableRows(m_table);
    // X3(f): gerenciador vazio orienta o proximo passo
    const bool filtered = m_stateFilter != QLatin1String("all") || m_typeFilter >= 0 || !m_search.isEmpty();
    m_emptyNotice->setText(filtered ? tr("Nenhuma ligação neste filtro. Limpe a busca ou escolha \"Todas\".")
                                    : tr("Nenhuma ligação. Clique em \"Nova ligação…\" para criar a primeira (selecione antes um nó ou uma viga no modelo)."));
    m_emptyNotice->setVisible(rowCount == 0);
    m_summary->setText(summaryText());
    updateUndoRemoveButton();
    updateSummaryPanel();
    if (m_cb.filterChanged) {
        m_cb.filterChanged(visibleIds(), m_stateFilter != QLatin1String("all") || m_typeFilter >= 0 || !m_search.isEmpty());
    }
}

int ConnectionManagerPanel::topHeightFor(int total, int content, double minFraction, double maxFraction)
{
    const int lo = static_cast<int>(total * minFraction);
    const int hi = static_cast<int>(total * maxFraction);
    return std::clamp(content, lo, std::max(lo, hi));
}

int ConnectionManagerPanel::preferredHeight() const
{
    int rows = 0;
    for (int row = 0; row < std::min(m_table->rowCount(), 24); ++row) {
        rows += m_table->rowHeight(row);
    }
    int middle = m_table->horizontalHeader()->height() + rows;
    if (m_sumTitle && !m_sumBlock->text().isEmpty()) {
        const int w = 220;
        const int summaryHeight = std::max(28, m_sumTitle->heightForWidth(w - 36)) + m_sumOpen->sizeHint().height()
                                + m_sumBlock->heightForWidth(w) + m_sumCause->heightForWidth(w) + (m_sumDelivers->text().isEmpty() ? 0 : m_sumDelivers->heightForWidth(w)) + 64;
        middle = std::max(middle, summaryHeight);
    }
    // controles (busca, filtros, botoes, resumo de contagem) + area central (tabela / resumo)
    return 140 + middle + m_summary->sizeHint().height();
}

int ConnectionManagerPanel::tableRowCount() const
{
    return m_table->rowCount();
}

bool ConnectionManagerPanel::isGroupRow(int row) const
{
    return row >= 0 && row < m_rowConn.size() && m_rowConn.at(row) == -1;
}

bool ConnectionManagerPanel::isProposalRow(int row) const
{
    return row >= 0 && row < m_rowConn.size() && m_rowConn.at(row) == -2;
}

bool ConnectionManagerPanel::exportTable(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    feedModel();
    file.write("\xEF\xBB\xBF");   // BOM: o Excel abre acentos corretamente
    file.write(m_model.exportCsv().toUtf8());
    return true;
}

void ConnectionManagerPanel::updateSummaryPanel()
{
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    ConnectionManagerModel::Summary s;
    bool have = false;
    ConnectionState state;
    if (!rows.isEmpty()) {
        const int row = rows.first().row();
        if (const int idx = connectionIndexAt(row); idx >= 0) {
            for (const auto &r : m_model.rows()) {
                if (!r.proposal && r.id == m_connections.at(idx).id) {
                    s = m_model.summary(r);
                    state = r.state;
                    have = true;
                    break;
                }
            }
        } else if (isProposalRow(row) && row < m_rowProposalIndex.size() && m_rowProposalIndex.at(row) >= 0) {
            s = m_model.summary(m_rowProposal.at(m_rowProposalIndex.at(row)));
            have = true;
        }
    }
    if (!have) {
        m_sumTitle->setText(tr("Selecione uma linha"));
        m_sumState->clear();
        m_sumBlock->clear();
        m_sumCause->clear();
        m_sumDelivers->clear();
        m_sumDelivers->hide();
        m_sumImage->clear();
        m_sumImage->setStyleSheet(QString());
        m_sumDrawing->hide();
        m_sumOpen->setEnabled(false);
        m_sumShow->setEnabled(false);
        m_sumGoToField->hide();
        return;
    }
    m_sumTitle->setText(s.title);
    if (const int idx = connectionIndexAt(rows.first().row()); idx >= 0) {
        m_sumDrawing->setConnection(m_connections.at(idx), state.eta);
        m_sumDrawing->show();
    } else {
        m_sumDrawing->hide();   // linha "proposta": ainda nao ha ligacao para desenhar
    }
    m_sumState->setText(s.state);
    QStringList html;
    for (const QString &line : s.stateLines) {
        const int colon = line.indexOf(QLatin1Char(':'));
        html << (colon > 0 ? QStringLiteral("<b>%1:</b> %2").arg(line.left(colon).toHtmlEscaped(), line.mid(colon + 1).trimmed().toHtmlEscaped()) : line.toHtmlEscaped());
    }
    m_sumBlock->setText(html.join(QStringLiteral("<br>")));
    m_sumCause->setText(s.cause);
    m_sumDelivers->setText(s.delivers);
    m_sumDelivers->setVisible(!s.delivers.isEmpty());
    const auto visual = rows.isEmpty() || connectionIndexAt(rows.first().row()) < 0 ? ConnectionStateService::VisualState::NotCalculated : ConnectionStateService::visualState(state);
    m_sumImage->setText(ConnectionStateService::visualSymbol(visual));
    m_sumImage->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:white;border-radius:14px;background:%1;").arg(ConnectionStateService::visualColorHex(visual)));
    m_sumImage->setToolTip(ConnectionStateService::visualWord(visual));
    m_sumOpen->setEnabled(s.canOpenSheet);
    m_sumShow->setEnabled(s.canShowInModel);
    // a linha NAO VERIFICAVEL por dado que falta leva direto ao campo (a mensagem diz qual)
    m_sumGoToField->setVisible(have && connectionIndexAt(rows.first().row()) >= 0 && state.resistance == ResistanceStatus::Unverifiable
                                 && (state.unverifiableCause == ConnectionService::UnverifiableCause::MissingInput || state.unverifiableCause == ConnectionService::UnverifiableCause::InvalidInput));
}

void ConnectionManagerPanel::goToMissingFieldOfSelected()
{
    if (const auto *c = selectedConnection(); c && m_cb.goToMissingField) {
        m_cb.goToMissingField(*c);
    }
}

QString ConnectionManagerPanel::summaryTitle() const { return m_sumTitle->text(); }
QString ConnectionManagerPanel::summaryStateBlock() const { return m_sumBlock->text(); }
QString ConnectionManagerPanel::summaryState() const { return m_sumState->text(); }
QString ConnectionManagerPanel::summaryCause() const { return m_sumCause->text(); }
bool ConnectionManagerPanel::summaryCanOpenSheet() const { return m_sumOpen->isEnabled(); }

QString ConnectionManagerPanel::summaryText() const
{
    // item 4: resistencia e requerido sao contados em separado; "aprovada" so com os dois eixos atendendo (e atualizada)
    int passes = 0, fails = 0, unverifiable = 0, notRun = 0, stale = 0;
    int reqMeets = 0, reqNot = 0, reqIndeterminate = 0, reqUnknown = 0, approved = 0;
    for (const auto &c : m_connections) {
        const auto it = m_states.constFind(c.id);
        if (it == m_states.constEnd()) {
            ++notRun;
            ++reqUnknown;
            continue;
        }
        switch (it->resistance) {
        case ResistanceStatus::Passes: ++passes; break;
        case ResistanceStatus::Fails: ++fails; break;
        case ResistanceStatus::Unverifiable: ++unverifiable; break;
        case ResistanceStatus::NotRun: ++notRun; break;
        }
        switch (it->requirement) {
        case RequirementStatus::Meets:
        case RequirementStatus::NotApplicable: ++reqMeets; break;
        case RequirementStatus::DoesNotMeet: ++reqNot; break;
        case RequirementStatus::Indeterminate: ++reqIndeterminate; break;
        case RequirementStatus::NotAssessed: ++reqUnknown; break;
        }
        if (it->freshness == Freshness::Stale) {
            ++stale;
        }
        if (it->fullyApproved()) {
            ++approved;
        }
    }
    QString text = tr("%1 de %2 ligações exibidas. Resistência: ✔ %3 · ✖ %4 · ⊘ %5 · ○ %6 · ⟳ %7. Requerido: ✔ %8 · ✖ %9 · ⁇ %10 · ○ %11. Ligações aprovadas (resistência e requerido): %12")
                       .arg(m_visible.size()).arg(m_connections.size()).arg(passes).arg(fails).arg(unverifiable).arg(notRun).arg(stale).arg(reqMeets).arg(reqNot).arg(reqIndeterminate).arg(reqUnknown).arg(approved);
    if (m_lastMs > 0) {
        text += tr(" — última verificação: %1 ms").arg(m_lastMs);
    }
    if (m_connections.size() > 50 && reqUnknown > 0 && notRun < m_connections.size()) {
        text += tr(" — requerido e curva calculados ao abrir a ligação (projeto com mais de 50 ligações)");
    }
    if (!m_statusNote.isEmpty()) {
        text += QStringLiteral("  |  ") + m_statusNote;
    }
    return text;
}

int ConnectionManagerPanel::visibleRowCount() const
{
    return m_visible.size();
}

QString ConnectionManagerPanel::cellText(int row, int column) const
{
    const auto *item = m_table->item(row, column);
    return item ? item->text() : QString();
}

std::optional<ConnectionState> ConnectionManagerPanel::stateOf(int connectionId) const
{
    const auto it = m_states.constFind(connectionId);
    return it == m_states.constEnd() ? std::nullopt : std::optional<ConnectionState>(it.value());
}

void ConnectionManagerPanel::selectRow(int row)
{
    m_table->selectRow(row);
}

const ConnectionManagerPanel::NodeConnection *ConnectionManagerPanel::selectedConnection() const
{
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    const int idx = rows.isEmpty() ? -1 : connectionIndexAt(rows.first().row());
    return idx >= 0 ? &m_connections.at(idx) : nullptr;
}

void ConnectionManagerPanel::completeSelectedState()
{
    // proposta A: a resposta mecanica e o requerido da ligacao selecionada sao calculados agora (o modelo e montado uma vez e reaproveitado)
    const auto *selected = selectedConnection();
    if (!selected || !m_cb.stateInputsFactory) {
        return;
    }
    const NodeConnection connection = *selected;
    const auto known = m_states.constFind(connection.id);
    if (known != m_states.constEnd() && known->mechanical != MechanicalStatus::NotComputed) {
        return;   // ja completo
    }
    if (!m_inputsFn) {
        m_inputsFn = m_cb.stateInputsFactory();
    }
    const auto computedForces = m_cb.forces ? m_cb.forces(connection, m_connections) : std::nullopt;   // esforcos antes do contexto (1a)
    StateInputs in = m_inputsFn(connection, m_connections);
    if (!in.context.lookup) {
        in.context.lookup = m_cb.modelMember;
    }
    in.forces = computedForces;
    in.withMechanical = true;
    const auto state = ConnectionStateService::compute(connection, in);
    m_states.insert(connection.id, state);
    if (m_cb.stateChanged) {
        m_cb.stateChanged(state);
    }
    const int row = m_table->currentRow();
    rebuildTable();
    if (row >= 0 && row < m_table->rowCount()) {
        m_table->blockSignals(true);
        m_table->selectRow(row);
        m_table->blockSignals(false);
    }
    if (m_cb.finished) {
        m_cb.finished();
    }
}

int ConnectionManagerPanel::selectedConnectionId() const
{
    const auto *c = selectedConnection();
    return c ? c->id : 0;
}

int ConnectionManagerPanel::connectionNodeOf(int connectionId) const
{
    for (const auto &c : m_connections) {
        if (c.id == connectionId) {
            return c.nodeId;
        }
    }
    return 0;
}

void ConnectionManagerPanel::syncFromModel(const QList<int> &memberIds, int nodeId)
{
    if (const auto *current = selectedConnection(); current && (memberIds.contains(current->memberId) || (nodeId > 0 && current->nodeId == nodeId))) {
        return;   // a linha selecionada ja corresponde a selecao do modelo
    }
    m_syncing = true;
    m_table->blockSignals(true);
    m_table->clearSelection();
    int found = -1;
    for (int row = 0; row < m_table->rowCount() && found < 0; ++row) {
        const int idx = connectionIndexAt(row);
        if (idx < 0) {
            continue;
        }
        const auto &c = m_connections.at(idx);
        if (memberIds.contains(c.memberId) || (nodeId > 0 && c.nodeId == nodeId)) {
            found = row;
        }
    }
    if (found >= 0) {
        m_table->selectRow(found);
        m_table->scrollToItem(m_table->item(found, 0));
    }
    m_table->blockSignals(false);
    const bool any = selectedConnection() != nullptr;
    m_goTo->setEnabled(any);
    m_open->setEnabled(any);
    m_sheet->setEnabled(any);
    m_edit->setEnabled(any);
    m_syncing = false;
}

void ConnectionManagerPanel::openSheetForSelected(bool edit)
{
    if (const auto *c = selectedConnection(); c && m_cb.openSheet) {
        m_cb.openSheet(*c, edit);
    }
}

bool ConnectionManagerPanel::editFromSelectedNode()
{
    const int node = m_cb.selectedNodeId ? m_cb.selectedNodeId() : 0;
    if (node <= 0) {
        return false;
    }
    // prefere a linha ja selecionada se for deste no; senao a primeira ligacao do no
    const NodeConnection *target = nullptr;
    if (const auto *selected = selectedConnection(); selected && selected->nodeId == node) {
        target = selected;
    }
    if (!target) {
        for (const auto &c : m_connections) {
            if (c.nodeId == node) {
                target = &c;
                break;
            }
        }
    }
    if (!target) {
        if (m_cb.openNodeScreen) {
            return m_cb.openNodeScreen(node);
        }
        return false;
    }
    if (!m_cb.openSheet) {
        return false;
    }
    m_cb.openSheet(*target, true);
    return true;
}

bool ConnectionManagerPanel::analyzeSelectedNode()
{
    if (!m_cb.openNodeScreen) {
        return false;
    }
    int node = 0;
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    if (!rows.isEmpty()) {
        const int row = rows.first().row();
        if (isProposalRow(row) && row < m_rowProposalIndex.size() && m_rowProposalIndex.at(row) >= 0) {
            node = m_rowProposal.at(m_rowProposalIndex.at(row)).nodeId;
        } else if (const int idx = connectionIndexAt(row); idx >= 0) {
            node = m_connections.at(idx).nodeId;
        }
    }
    if (node <= 0 && m_cb.selectedNodeId) {
        node = m_cb.selectedNodeId();
    }
    return node > 0 && m_cb.openNodeScreen(node);
}

bool ConnectionManagerPanel::removeSelected()
{
    const auto *c = selectedConnection();
    if (!c || !m_cb.removeConnection) {
        return false;
    }
    const int id = c->id;
    const QString text = tr("Excluir a ligação %1 (%2, nó %3, viga %4)? \"Desfazer exclusão\" devolve a ligação com o mesmo número.").arg(id).arg(ConnectionService::typeName(c->type)).arg(c->nodeId).arg(c->memberId);
    if (m_cb.confirm && !m_cb.confirm(text)) {
        return false;
    }
    if (!m_cb.removeConnection(id)) {
        return false;
    }
    m_states.remove(id);
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

bool ConnectionManagerPanel::restoreRemoved()
{
    if (!m_cb.restoreLastRemoved || !m_cb.restoreLastRemoved()) {
        return false;
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

bool ConnectionManagerPanel::replaceSelected()
{
    const auto *c = selectedConnection();
    if (!c || !m_cb.replaceConnection || !m_cb.pickType) {
        return false;
    }
    const int id = c->id;
    const int type = m_cb.pickType();
    if (type < 0) {
        return false;
    }
    const QString text = tr("Substituir a tipologia da ligação %1 por \"%2\"? Serão descartados a geometria, os aços e as dimensões da tipologia atual (o resultado é recalculado); "
                            "serão mantidos o número da ligação, o nó, a viga, a extremidade e a barra de apoio.").arg(id).arg(ConnectionService::typeName(type));
    if (m_cb.confirm && !m_cb.confirm(text)) {
        return false;
    }
    if (!m_cb.replaceConnection(id, type)) {
        return false;
    }
    m_states.remove(id);
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return true;
}

void ConnectionManagerPanel::copyRequested()
{
    if (m_cb.copyConnections) {
        m_cb.copyConnections();
    }
}

void ConnectionManagerPanel::createRequested()
{
    if (m_cb.selectedNodeId && m_cb.openNodeScreen) {
        const int node = m_cb.selectedNodeId();
        if (node > 0 && m_cb.openNodeScreen(node)) {
            return;
        }
    }
    if (!m_cb.createConnection) {
        return;
    }
    const int id = m_cb.createConnection();
    if (id <= 0) {
        return;   // cancelado
    }
    reload();
    for (const auto &c : m_connections) {
        if (c.id == id) {
            if (m_cb.openSheet) {
                m_cb.openSheet(c, true);   // a ficha da nova ligacao abre em edicao
            }
            break;
        }
    }
}

bool ConnectionManagerPanel::undoRemoveEnabled() const
{
    return m_undoRemove && m_undoRemove->isEnabled();
}

void ConnectionManagerPanel::updateUndoRemoveButton()
{
    m_undoRemove->setEnabled(m_cb.canRestore && m_cb.canRestore());
}

bool ConnectionManagerPanel::selectConnectionId(int connectionId)
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        if (connectionIndexAt(row) >= 0 && m_connections.at(connectionIndexAt(row)).id == connectionId) {
            m_table->selectRow(row);
            m_table->scrollToItem(m_table->item(row, 0));
            return true;
        }
    }
    return false;
}

void ConnectionManagerPanel::selectAllVisible()
{
    m_table->selectAll();
}

QList<int> ConnectionManagerPanel::selectedIds() const
{
    QList<int> ids;
    const auto rows = m_table->selectionModel() ? m_table->selectionModel()->selectedRows() : QModelIndexList {};
    for (const auto &index : rows) {
        if (const int idx = connectionIndexAt(index.row()); idx >= 0) {
            ids.append(m_connections.at(idx).id);
        }
    }
    return ids;
}

QList<int> ConnectionManagerPanel::visibleIds() const
{
    QList<int> ids;
    for (const int index : m_visible) {
        ids.append(m_connections.at(index).id);
    }
    return ids;
}

QString ConnectionManagerPanel::stateSummary(int id) const
{
    const auto it = m_states.constFind(id);
    if (it == m_states.constEnd()) {
        return QStringLiteral("○");
    }
    return ConnectionStateService::visualSymbol(ConnectionStateService::visualState(it.value()));
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::runBatch(const QList<int> &ids, bool full)
{
    BatchReport report;
    report.total = ids.size();
    QElapsedTimer timer;
    timer.start();
    if (!m_inputsFn && m_cb.stateInputsFactory) {
        m_inputsFn = m_cb.stateInputsFactory();   // o modelo e montado uma vez para o lote
    }
    QHash<int, QString> before;
    for (const int id : ids) {
        before.insert(id, stateSummary(id));
    }
    int done = 0;
    for (const int id : ids) {
        if (m_cb.progress && !m_cb.progress(done, report.total)) {
            report.cancelled = true;   // o lote para aqui: o que ja foi calculado fica (cada estado e completo por ligacao)
            break;
        }
        const NodeConnection *connection = nullptr;
        for (const auto &c : m_connections) {
            if (c.id == id) {
                connection = &c;
                break;
            }
        }
        if (!connection) {
            continue;
        }
        // os esforcos primeiro: pedir esforcos pode rodar a analise e mudar a impressao digital da analise; o contexto do estado e montado DEPOIS (1a)
        const auto computedForces = m_cb.forces ? m_cb.forces(*connection, m_connections) : std::nullopt;
        StateInputs in = m_inputsFn ? m_inputsFn(*connection, m_connections) : StateInputs {};
        if (!in.context.lookup) {
            in.context.lookup = m_cb.modelMember;
        }
        in.forces = computedForces;
        in.withMechanical = full;
        const auto state = ConnectionStateService::compute(*connection, in);
        m_states.insert(id, state);
        if (m_cb.stateChanged) {
            m_cb.stateChanged(state);
        }
        ++done;
        ++report.processed;
    }
    if (m_cb.progress && !report.cancelled) {
        m_cb.progress(report.total, report.total);
    }
    for (const int id : ids) {
        const QString after = stateSummary(id);
        if (after != before.value(id)) {
            ++report.changed;
            const auto it = m_states.constFind(id);
            report.lines << tr("Ligação %1: %2 → %3 (%4)").arg(id).arg(before.value(id), after, it == m_states.constEnd() ? QString() : ConnectionStateService::visualWord(ConnectionStateService::visualState(it.value())));
        }
    }
    report.ms = timer.elapsed();
    m_lastReport = report;
    const QList<int> keep = selectedIds();
    rebuildTable();
    m_table->blockSignals(true);
    for (int row = 0; row < m_table->rowCount(); ++row) {
        if (connectionIndexAt(row) >= 0 && keep.contains(m_connections.at(connectionIndexAt(row)).id)) {
            m_table->selectRow(row);   // ExtendedSelection acumula
        }
    }
    m_table->blockSignals(false);
    m_summary->setText(summaryText() + QStringLiteral("  |  ") + tr("Lote: %1 de %2 processada(s), %3 mudaram de estado%4 (%5 ms)").arg(report.processed).arg(report.total).arg(report.changed).arg(report.cancelled ? tr(", CANCELADO") : QString()).arg(report.ms));
    if (m_cb.finished) {
        m_cb.finished();
    }
    return report;
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::computeFullForSelected()
{
    return runBatch(selectedIds(), true);
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::verifySelected()
{
    return runBatch(selectedIds(), false);
}

ConnectionManagerPanel::BatchReport ConnectionManagerPanel::reverifyStale()
{
    QList<int> ids;
    for (const auto &c : m_connections) {
        const auto it = m_states.constFind(c.id);
        if (it == m_states.constEnd() || it->freshness == Freshness::Stale || it->resistance == ResistanceStatus::NotRun) {
            ids.append(c.id);
        }
    }
    return runBatch(ids, false);
}

int ConnectionManagerPanel::useModelDimensionsOnSelected()
{
    const QList<int> ids = selectedIds();
    if (ids.isEmpty() || !m_cb.applyModelDimensionsTo) {
        return 0;
    }
    if (m_cb.confirm && !m_cb.confirm(tr("Aplicar as dimensões e o aço das seções do modelo nas %1 ligação(ões) selecionada(s) que divergem? A alteração entra no desfazer.").arg(ids.size()))) {
        return -1;
    }
    const QList<int> changed = m_cb.applyModelDimensionsTo(ids);
    for (const int id : changed) {
        m_states.remove(id);   // as ligacoes mudaram: estados antigos descartados ate verificar
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return changed.size();
}

int ConnectionManagerPanel::fillDefaultsOnSelected()
{
    const QList<int> ids = selectedIds();
    if (ids.isEmpty() || !m_cb.fillDefaultsTo) {
        return 0;
    }
    if (m_cb.confirm && !m_cb.confirm(tr("Preencher, nas %1 ligação(ões) selecionada(s), só os dados que faltam com o valor padrão da tipologia? "
                                         "Cada valor fica marcado como \"padrão (revisar)\" e a ligação não conta como verificada até a revisão. Um único Desfazer reverte o lote.").arg(ids.size()))) {
        return -1;
    }
    const QList<int> changed = m_cb.fillDefaultsTo(ids);
    for (const int id : changed) {
        m_states.remove(id);
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return changed.size();
}

int ConnectionManagerPanel::cleanDuplicates()
{
    if (!m_cb.auditDuplicates || !m_cb.cleanDuplicates) {
        return 0;
    }
    const auto audit = m_cb.auditDuplicates();
    m_lastDuplicatePreview = Structura::App::Services::ConnectionDuplicateService::previewText(audit);
    if (audit.duplicates.isEmpty()) {
        QMessageBox::information(this, tr("Ligações duplicadas"),
                                 audit.empty() ? tr("Nenhuma ligação duplicada, repetida ou órfã.") : tr("Nenhuma duplicata a remover.\n\n%1").arg(m_lastDuplicatePreview));
        return 0;
    }
    const QString question = tr("%1 ligação(ões) duplicada(s) serão removidas, uma preservada por grupo. As removidas só entregam à preservada os dados que ela não tem, e o histórico delas fica registrado nela. "
                                "\"Desfazer\" (ou \"Desfazer exclusão\") devolve tudo em um passo.\n\n%2\n\nLimpar agora?")
                                .arg(audit.removableCount()).arg(m_lastDuplicatePreview);
    if (m_cb.confirm && !m_cb.confirm(question)) {
        return -1;
    }
    const QList<int> removed = m_cb.cleanDuplicates(audit);
    for (const int id : removed) {
        m_states.remove(id);
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return static_cast<int>(removed.size());
}

int ConnectionManagerPanel::removeSelectedMany()
{
    const QList<int> ids = selectedIds();
    if (ids.isEmpty() || !m_cb.removeConnections) {
        return 0;
    }
    if (m_cb.confirm && !m_cb.confirm(tr("Excluir %1 ligação(ões) selecionada(s)? \"Desfazer exclusão\" devolve o grupo com os mesmos números.").arg(ids.size()))) {
        return -1;
    }
    const int removed = m_cb.removeConnections(ids);
    for (const int id : ids) {
        m_states.remove(id);
    }
    reload();
    if (m_cb.finished) {
        m_cb.finished();
    }
    return removed;
}

QString ConnectionManagerPanel::copyMemorialOfSelected()
{
    QStringList parts;
    for (const int id : selectedIds()) {
        for (const auto &c : m_connections) {
            if (c.id == id && m_cb.memorial) {
                const auto it = m_states.constFind(id);
                parts << m_cb.memorial(c, it == m_states.constEnd() ? ConnectionState {} : it.value());
            }
        }
    }
    const QString text = parts.join(QStringLiteral("\n\n----------------------------------------\n\n"));
    QApplication::clipboard()->setText(text);
    return text;
}

void ConnectionManagerPanel::goToSelected()
{
    if (const auto *c = selectedConnection(); c && m_cb.focus) {
        m_cb.focus(*c);
    }
}

void ConnectionManagerPanel::openSelected()
{
    if (const auto *c = selectedConnection(); c && m_cb.openDialog) {
        m_cb.openDialog(*c);
    }
}

int ConnectionManagerPanel::applyModelDimensionsToAll()
{
    const int changed = m_cb.applyModelDimensions ? m_cb.applyModelDimensions() : 0;
    reload();   // as ligacoes mudaram: os estados antigos aparecem como desatualizados ate "Verificar todas"
    if (m_cb.finished) {
        m_cb.finished();
    }
    return changed;
}

} // namespace Structura::UI
