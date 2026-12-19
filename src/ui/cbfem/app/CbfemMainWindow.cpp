#include "CbfemMainWindow.h"
#include "CbfemIcons.h"
#include "PlateDxf.h"
#include "ui/DesignColors.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QComboBox>
#include <QDate>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QProgressBar>
#include <QScrollArea>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QToolButton>
#include <QSplitter>
#include <QStandardPaths>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QVBoxLayout>

namespace Structura::Cbfem {

namespace {

const char *const kStyle =
    "QMainWindow,QWidget#page{background:#f2f5fa;} QWidget{color:#1b2430;font-size:13px;}"
    "QLabel#header{background:#0d7fb9;color:white;font-weight:700;padding:7px 12px;}"
    "QTabWidget::pane{border:0;border-top:1px solid #cbd4e2;} QTabBar{background:#eef2f8;}"
    "QTabBar::tab{background:transparent;padding:8px 18px;border:0;border-top:3px solid transparent;}"
    "QTabBar::tab:selected{background:white;color:#0a6a9b;font-weight:700;border:1px solid #cbd4e2;border-bottom:0;border-top:3px solid #0d7fb9;}"
    "QWidget#ribbon{background:white;border-bottom:1px solid #cbd4e2;} QFrame#group{border:0;border-right:1px solid #e3e8f0;}"
    "QLabel#groupTitle{color:#5b6777;font-size:11px;}"
    "QPushButton{background:white;border:1px solid #cbd4e2;border-radius:4px;padding:7px 14px;font-weight:600;}"
    "QPushButton:hover:!disabled{background:#dcecf7;} QPushButton:disabled{color:#9aa5b3;}"
    "QPushButton[primary=\"true\"]{background:#0d7fb9;border-color:#0d7fb9;color:white;}"
    "QPushButton[primary=\"true\"]:hover:!disabled{background:#0a6a9b;} QPushButton[primary=\"true\"]:disabled{background:#a9bccb;border-color:#a9bccb;color:white;}"
    "QToolButton[ribbon=\"true\"]{border:0;border-radius:4px;background:transparent;font-weight:500;font-size:12px;min-width:56px;padding:3px 8px 2px 8px;}"
    "QToolButton[ribbon=\"true\"]:hover:!disabled{background:#dcecf7;} QToolButton[ribbon=\"true\"]:pressed{background:#c4dff0;}"
    "QToolButton[ribbon=\"true\"]:disabled{color:#9aa5b3;}"
    "QFrame#card,QWidget#side{background:white;border:1px solid #cbd4e2;border-radius:3px;}"
    "QLabel#cardTitle{background:#0d7fb9;color:white;font-weight:700;padding:6px 10px;}"
    "QLabel#section{color:#0a6a9b;font-weight:700;border-bottom:1px solid #cbd4e2;padding-bottom:2px;}"
    "QLabel#muted{color:#5b6777;font-size:12px;}"
    "QHeaderView::section{background:#eef2f8;border:1px solid #e3e8f0;padding:4px 8px;font-weight:600;}"
    "QTableWidget,QTreeWidget,QPlainTextEdit,QTextBrowser{background:white;border:1px solid #cbd4e2;}"
    "QTableWidget::item:selected,QTreeWidget::item:selected{background:#dcecf7;color:#1b2430;}"
    "QProgressBar{background:#e3e8f0;border:0;border-radius:5px;max-height:10px;} QProgressBar::chunk{background:#0d7fb9;border-radius:5px;}";

QString comma(double v, int digits) { return QString::number(v, 'f', digits).replace('.', ','); }

const char *const kLater = "ainda não disponível nesta versão: use um modelo parametrizado (painel Propriedades)";

QLabel *styled(const QString &text, const char *name)
{
    auto *label = new QLabel(text);
    label->setObjectName(QLatin1String(name));
    label->setWordWrap(true);
    return label;
}

QPushButton *primary(const QString &text)
{
    auto *button = new QPushButton(text);
    button->setProperty("primary", true);
    if (text == QLatin1String("Calcular")) {
        button->setIcon(cbfemIcon(QStringLiteral("cbfem-calculate"), Qt::white, Qt::white));
        button->setIconSize(QSize(20, 20));
    }
    return button;
}

/// Botao da faixa de comandos; com `why` fica desligado e diz o motivo.
QToolButton *command(const QString &text, const QString &why = {})
{
    auto *button = new QToolButton;
    button->setText(text);
    button->setProperty("ribbon", true);
    button->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    button->setAutoRaise(true);
    button->setMinimumHeight(68);   // altura uniforme: com 1 ou 2 linhas de texto os botoes e os titulos dos grupos alinham
    const QString iconName = cbfemIconNameForCommand(text);
    if (!iconName.isEmpty()) {
        button->setIcon(cbfemIcon(iconName));
        button->setIconSize(QSize(26, 26));
    }
    if (!why.isEmpty()) {
        button->setEnabled(false);
        button->setToolTip(why);
    }
    return button;
}

/// Faixa de comandos do mockup: grupos com titulo embaixo; em janela estreita a faixa rola.
QWidget *ribbon(const QList<std::pair<QString, QList<QWidget *>>> &groups)
{
    auto *bar = new QWidget;
    bar->setObjectName(QStringLiteral("ribbon"));
    bar->setAttribute(Qt::WA_StyledBackground);
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(4, 2, 4, 2);
    row->setSpacing(0);
    for (const auto &[title, widgets] : groups) {
        auto *group = new QFrame;
        group->setObjectName(QStringLiteral("group"));
        auto *column = new QVBoxLayout(group);
        column->setContentsMargins(6, 2, 6, 0);
        column->setSpacing(0);
        auto *buttons = new QHBoxLayout;
        buttons->setSpacing(2);
        for (QWidget *w : widgets) {
            buttons->addWidget(w);
        }
        column->addLayout(buttons, 1);
        auto *caption = styled(title, "groupTitle");
        caption->setWordWrap(false);
        caption->setAlignment(Qt::AlignHCenter);
        column->addWidget(caption);
        row->addWidget(group);
    }
    row->addStretch(1);
    auto *scroll = new QScrollArea;
    scroll->setWidget(bar);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedHeight(100);
    return scroll;
}

/// Painel lateral branco.
QWidget *side()
{
    auto *panel = new QWidget;
    panel->setObjectName(QStringLiteral("side"));
    panel->setAttribute(Qt::WA_StyledBackground);
    return panel;
}

QTableWidget *grid(const QStringList &headers)
{
    auto *table = new QTableWidget(0, static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    return table;
}

void addCells(QTableWidget *table, const QStringList &cells)
{
    const int row = table->rowCount();
    table->insertRow(row);
    for (int column = 0; column < cells.size(); ++column) {
        table->setItem(row, column, new QTableWidgetItem(cells[column]));
    }
}

QFrame *card(const QString &title, QVBoxLayout **body)
{
    auto *frame = new QFrame;
    frame->setObjectName(QStringLiteral("card"));
    auto *outer = new QVBoxLayout(frame);
    outer->setContentsMargins(1, 1, 1, 1);
    outer->addWidget(styled(title, "cardTitle"));
    *body = new QVBoxLayout;
    (*body)->setContentsMargins(11, 6, 11, 11);
    outer->addLayout(*body, 1);
    return frame;
}

QString recentFile() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/cbfem_recentes.json"); }

QJsonArray readRecent()
{
    QFile f(recentFile());
    return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).array() : QJsonArray();
}

} // namespace

ProgressDialog::ProgressDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Calculando ligação CBFEM…"));
    setModal(true);
    setMinimumWidth(480);
    auto *layout = new QVBoxLayout(this);
    auto *header = new QHBoxLayout;
    m_text = new QLabel(QStringLiteral("Preparando o cálculo…"));
    m_text->setStyleSheet(QStringLiteral("font-weight:700;"));
    m_percentLabel = new QLabel(QStringLiteral("0 %"));
    m_percentLabel->setStyleSheet(QStringLiteral("font-weight:700;color:#0a6a9b;"));
    m_percentLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    header->addWidget(m_text, 1);
    header->addWidget(m_percentLabel);
    layout->addLayout(header);

    m_bar = new QProgressBar;
    m_bar->setRange(0, 100);
    m_bar->setValue(0);
    m_bar->setTextVisible(true);
    m_bar->setFormat(QStringLiteral("%p%"));
    m_bar->setMaximumHeight(18);
    layout->addWidget(m_bar);

    m_elapsedLabel = new QLabel(QStringLiteral("Tempo decorrido: 00:00"));
    m_elapsedLabel->setObjectName(QStringLiteral("muted"));
    layout->addWidget(m_elapsedLabel);

    auto *logTitle = new QLabel(QStringLiteral("Detalhes do cálculo:"));
    logTitle->setObjectName(QStringLiteral("section"));
    layout->addWidget(logTitle);

    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setMinimumHeight(150);
    m_log->setMaximumBlockCount(400);
    layout->addWidget(m_log, 1);

    auto *buttons = new QHBoxLayout;
    buttons->addStretch(1);
    m_cancel = new QPushButton(QStringLiteral("Cancelar"));
    buttons->addWidget(m_cancel);
    layout->addLayout(buttons);

    m_clock = new QTimer(this);
    m_clock->setInterval(1000);
    connect(m_clock, &QTimer::timeout, this, &ProgressDialog::refreshElapsed);
}

void ProgressDialog::reset(const QString &initialDetail)
{
    m_bar->setRange(0, 100);
    m_bar->setValue(0);
    m_percentLabel->setText(QStringLiteral("0 %"));
    m_text->setText(QStringLiteral("Iniciando motor CBFEM…"));
    m_elapsedLabel->setText(QStringLiteral("Tempo decorrido: 00:00"));
    m_log->clear();
    m_elapsed.start();
    m_clock->start();
    if (!initialDetail.isEmpty()) {
        m_log->appendPlainText(QStringLiteral("[00:00] ") + initialDetail);
    }
}

void ProgressDialog::refreshElapsed()
{
    if (!m_elapsed.isValid()) {
        return;
    }
    const qint64 secs = m_elapsed.elapsed() / 1000;
    m_elapsedLabel->setText(QStringLiteral("Tempo decorrido: %1:%2")
                                .arg(secs / 60, 2, 10, QLatin1Char('0'))
                                .arg(secs % 60, 2, 10, QLatin1Char('0')));
}

void ProgressDialog::setProgress(int step, double loadFactor)
{
    m_text->setText(QStringLiteral("Passo %1 · fator de carga %2").arg(step).arg(comma(loadFactor, 4)));
}

void ProgressDialog::updateStatus(int percent, const QString &stage, const QString &detail)
{
    const int clamped = qBound(0, percent, 100);
    m_bar->setValue(clamped);
    m_percentLabel->setText(QStringLiteral("%1 %").arg(clamped));
    if (!stage.isEmpty()) {
        m_text->setText(stage);
    }
    refreshElapsed();
    if (!detail.isEmpty()) {
        const qint64 secs = m_elapsed.isValid() ? m_elapsed.elapsed() / 1000 : 0;
        m_log->appendPlainText(QStringLiteral("[%1:%2] %3")
                                   .arg(secs / 60, 2, 10, QLatin1Char('0'))
                                   .arg(secs % 60, 2, 10, QLatin1Char('0'))
                                   .arg(detail));
    }
    if (clamped >= 100) {
        m_clock->stop();
    }
}

CbfemMainWindow::CbfemMainWindow(const AppArgs &args, const LicenseGate &license, QWidget *parent)
    : QMainWindow(parent), m_args(args), m_license(license)
{
    setWindowTitle(QStringLiteral("Structura CBFEM"));
    setWindowIcon(cbfemIcon(QStringLiteral("cbfem"), QColor(QStringLiteral("#1e232b")), QColor(QStringLiteral("#0d7fb9")), 64));
    setStyleSheet(QLatin1String(kStyle));
    m_hostExecutable = QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_host.exe");
    m_runner = new HostRunner(this);
    m_progress = new ProgressDialog(this);
    connect(m_runner, &HostRunner::progress, m_progress, &ProgressDialog::setProgress);
    connect(m_runner, &HostRunner::statusUpdated, m_progress, &ProgressDialog::updateStatus);
    connect(m_runner, &HostRunner::finished, this, &CbfemMainWindow::onHostFinished);
    connect(m_progress->cancelButton(), &QPushButton::clicked, m_runner, &HostRunner::cancel);

    auto *central = new QWidget;
    central->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_header = styled(QStringLiteral("Structura — CBFEM"), "header");
    m_banner = new QLabel;
    m_banner->setWordWrap(true);
    m_banner->setStyleSheet(QStringLiteral("background:#fff4d6;color:#6b4e00;padding:6px;"));
    m_tabs = new QTabWidget;
    m_status = new QLabel;
    m_map = new FieldMapView;
    layout->addWidget(m_header);
    layout->addWidget(m_banner);
    layout->addWidget(m_tabs, 1);
    layout->addWidget(m_status);
    setCentralWidget(central);
    buildHome();
    buildModel();
    buildVerification();
    buildRigidity();
    buildReport();
    // modo somente leitura: o aviso diz o motivo; nao calcula
    m_banner->setVisible(readOnly());
    if (readOnly()) {
        m_banner->setText(QStringLiteral("Modo somente leitura: ") + m_license.readOnlyReason() + QStringLiteral(". Abre resultados já calculados, mas não calcula."));
    }
    if (!m_license.requiresEntitlement()) {
        m_banner->setVisible(true);
        m_banner->setText(QStringLiteral("BUILD DE DESENVOLVIMENTO: proteções desligadas, o cálculo não exige o token do módulo. Não distribuir."));
    }
    m_calculate->setEnabled(false);
    if (!m_args.modelPath.isEmpty()) {
        openModel(m_args.modelPath);
    }
    if (!m_args.resultFolder.isEmpty()) {
        openResultFolder(m_args.resultFolder);
    }
}

namespace {

/// Barra cuja emenda escolhida ja cobre `member` (colinear e oposta a ela); 0 = nenhuma.
int spliceOver(const QJsonArray &members, const QJsonArray &options, const QMap<int, int> &chosen, int member)
{
    const auto axis = [&members](int id) {
        for (const QJsonValue &v : members) {
            if (v.toObject().value(QLatin1String("memberId")).toInt() == id) {
                return v.toObject().value(QLatin1String("direction")).toArray();
            }
        }
        return QJsonArray();
    };
    const QJsonArray mine = axis(member);
    for (auto it = chosen.cbegin(); it != chosen.cend(); ++it) {
        const QJsonArray other = axis(it.key());
        if (it.key() != member && options[it.value()].toObject().value(QLatin1String("baseType")).toInt() == 3 && mine.size() == 3 && other.size() == 3
            && mine[0].toDouble() * other[0].toDouble() + mine[1].toDouble() * other[1].toDouble() + mine[2].toDouble() * other[2].toDouble() < -0.985) {
            return it.key();
        }
    }
    return 0;
}

} // namespace

void CbfemMainWindow::buildHome()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 18, 24, 14);
    layout->setSpacing(14);
    auto *title = styled(QStringLiteral("Nova análise de ligação"), "title");
    title->setStyleSheet(QStringLiteral("font-size:20px;font-weight:700;"));
    layout->addWidget(title);
    layout->addWidget(styled(QStringLiteral("Escolha de onde vem a ligação. Barras, seções, aços e esforços vêm do Structura: selecione o nó no programa e clique em CBFEM."), "muted"));

    auto *cards = new QHBoxLayout;
    cards->setSpacing(14);
    QVBoxLayout *body = nullptr;
    cards->addWidget(card(QStringLiteral("1 · Ligação já definida no Structura"), &body), 1);
    body->addWidget(styled(QStringLiteral("Ligações do projeto no nó importado, com a tipologia."), "muted"));
    m_homeConnections = grid({QStringLiteral("Ligação"), QStringLiteral("Tipologia"), QStringLiteral("Barra")});
    body->addWidget(m_homeConnections, 1);
    m_openConnection = primary(QStringLiteral("Abrir no CBFEM"));
    m_openConnection->setEnabled(false);
    connect(m_openConnection, &QPushButton::clicked, this, [this] { m_tabs->setCurrentIndex(1); });
    body->addWidget(m_openConnection);

    cards->addWidget(card(QStringLiteral("2 · Nó do modelo global"), &body), 1);
    m_homeNode = styled(QStringLiteral("⊘ nenhum nó importado. No Structura, selecione um nó e clique em CBFEM."), "muted");
    body->addWidget(m_homeNode);
    m_homeView = new NodeView;
    body->addWidget(m_homeView, 1);
    m_openNode = primary(QStringLiteral("Abrir nó no CBFEM"));
    m_openNode->setEnabled(false);
    connect(m_openNode, &QPushButton::clicked, this, [this] { m_tabs->setCurrentIndex(1); });
    body->addWidget(m_openNode);

    cards->addWidget(card(QStringLiteral("3 · Ligação nova (criar ou editar)"), &body), 1);
    body->addWidget(styled(QStringLiteral("Parta de um modelo parametrizado e informe o que o projeto não descreve (chapas, parafusos, soldas)."), "muted"));
    auto *tiles = new QGridLayout;
    const std::pair<const char *, const char *> kinds[] = {{"endplate", "Chapa de extremidade"}, {"splice", "Emenda de viga"}, {"columnbase", "Base de pilar"},
                                                           {"gusset", "Gusset (diagonal)"}, {"doubleangle", "Cantoneira dupla"}, {"tstub", "T-stub"}};
    for (int i = 0; i < 6; ++i) {
        auto *tile = new QPushButton(QString::fromUtf8(kinds[i].second));
        const QString id = QLatin1String(kinds[i].first);
        tile->setIcon(cbfemIcon(QStringLiteral("cbfem-") + id));
        tile->setIconSize(QSize(28, 28));
        connect(tile, &QPushButton::clicked, this, [this, id] {
            const int index = m_modelPage->templates()->findData(id);
            if (index >= 0) {
                m_modelPage->templates()->setCurrentIndex(index);
            }
            m_tabs->setCurrentIndex(1);
        });
        tiles->addWidget(tile, i / 2, i % 2);
    }
    body->addLayout(tiles);
    body->addStretch(1);
    auto *openModelButton = new QPushButton(QStringLiteral("Abrir modelo salvo…"));
    openModelButton->setObjectName(QStringLiteral("openModelButton"));
    openModelButton->setIcon(cbfemIcon(QStringLiteral("cbfem-open")));
    connect(openModelButton, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Abrir modelo"), {}, QStringLiteral("Modelo CBFEM (*.json)"));
        if (!path.isEmpty() && openModel(path)) {
            m_tabs->setCurrentIndex(1);
        }
    });
    auto *openResultButton = new QPushButton(QStringLiteral("Abrir resultado…"));
    openResultButton->setObjectName(QStringLiteral("openResultButton"));
    openResultButton->setIcon(cbfemIcon(QStringLiteral("cbfem-open")));
    connect(openResultButton, &QPushButton::clicked, this, [this] {
        const QString folder = QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta de resultados"));
        if (!folder.isEmpty()) {
            openResultFolder(folder);
        }
    });
    body->addWidget(openModelButton);
    body->addWidget(openResultButton);
    layout->addLayout(cards, 3);

    layout->addWidget(card(QStringLiteral("Análises recentes"), &body), 2);
    m_recent = grid({QStringLiteral("Análise"), QStringLiteral("Aproveitamento"), QStringLiteral("Estado"), QStringLiteral("Data"), QStringLiteral("Pasta")});
    connect(m_recent, &QTableWidget::cellDoubleClicked, this, [this](int row, int) { openResultFolder(m_recent->item(row, 4)->text()); });
    body->addWidget(m_recent);
    showRecent();
    layout->addWidget(styled(QStringLiteral("Fluxo:  Início › Modelo › Calcular › Verificação › Rigidez › Relatório"), "muted"));
    m_tabs->addTab(page, QStringLiteral("Início"));
}

void CbfemMainWindow::showRecent()
{
    m_recent->setRowCount(0);
    for (const QJsonValue &v : readRecent()) {
        const QJsonObject o = v.toObject();
        addCells(m_recent, {o["title"].toString(), o["utilization"].toString(), o["state"].toString(), o["date"].toString(), o["folder"].toString()});
    }
}

void CbfemMainWindow::remember(const QString &folder, const ResultData &result)
{
    const QString title = m_source.isEmpty() ? QFileInfo(folder).fileName() : QStringLiteral("Nó %1").arg(m_source.value(QLatin1String("nodeId")).toInt());
    QJsonArray list {QJsonObject {{"title", title},
                                  {"utilization", result.utilization ? comma(100.0 * *result.utilization, 1) + QStringLiteral(" %") : QStringLiteral("⊘")},
                                  {"state", !result.utilization ? (result.status == QLatin1String("failed") ? QStringLiteral("falhou") : QStringLiteral("não verificável")) : *result.utilization <= 1.0 ? QStringLiteral("atende") : QStringLiteral("não atende")},
                                  {"date", QDate::currentDate().toString(QStringLiteral("dd/MM/yyyy"))},
                                  {"folder", folder}}};
    for (const QJsonValue &v : readRecent()) {
        if (v.toObject()["folder"].toString() != folder && list.size() < 12) {
            list.append(v);
        }
    }
    QDir().mkpath(QFileInfo(recentFile()).absolutePath());
    QFile f(recentFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(list).toJson());
    }
    showRecent();
}

void CbfemMainWindow::buildModel()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_modelPage = new ModelPage;
    m_modelPage->setGeneratorExecutable(QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_generate.exe"));
    connect(m_modelPage->generateButton(), &QPushButton::clicked, this, [this] {
        // modelo vindo do Structura: a pasta do modelo gerado fica ao lado do arquivo exportado
        const QString suffix = m_modelPage->templates()->isHidden() ? QStringLiteral("node") : m_modelPage->templates()->currentData().toString();
        const QString folder = !m_source.isEmpty()
                                   ? QFileInfo(m_sourcePath).absolutePath() + QStringLiteral("/no%1-").arg(m_source.value(QLatin1String("nodeId")).toInt()) + suffix
                                   : QFileDialog::getExistingDirectory(this, QStringLiteral("Pasta do modelo"));
        if (!folder.isEmpty()) {
            m_modelPage->generate(folder);
        }
    });
    m_modelPage->generateButton()->setProperty("primary", true);
    connect(m_modelPage, &ModelPage::generated, this, [this](const QString &path) {
        m_keepNode = true;   // o modelo gerado a partir do no mantem o no na tela
        openModel(path);
        m_keepNode = false;
    });
    connect(m_modelPage->templates(), &QComboBox::currentTextChanged, this, [this](const QString &name) {
        if (m_modelOperation) {
            m_modelOperation->setText(0, QStringLiteral("Modelo: ") + name);
        }
    });

    auto *reload = command(QStringLiteral("Atualizar do\nStructura"));
    reload->setToolTip(QStringLiteral("Lê de novo o arquivo exportado. Para trazer mudanças do projeto, selecione o nó no Structura e clique em CBFEM."));
    connect(reload, &QPushButton::clicked, this, [this] {
        if (!m_sourcePath.isEmpty()) {
            openModel(m_sourcePath);
        }
    });
    m_typologyButton = command(QStringLiteral("Tipologia\ndo nó"));
    m_typologyButton->setToolTip(QStringLiteral("Cardápio de ligações catalogado por tipo, mais opção em branco"));
    m_typologyButton->setEnabled(false);
    m_blankRibbonButton = command(QStringLiteral("Ligação\nem branco"));
    m_blankRibbonButton->setToolTip(QStringLiteral("Mostra apenas as barras que chegam ao nó para modelar a ligação do zero"));
    m_blankRibbonButton->setEnabled(false);
    connect(m_blankRibbonButton, &QPushButton::clicked, this, &CbfemMainWindow::chooseBlankNode);
    m_galleryDialog = new QDialog(this);
    m_galleryDialog->setWindowTitle(QStringLiteral("Cardápio de tipologias da ligação"));
    m_galleryDialog->resize(1060, 660);
    m_galleryCategories = new QListWidget;
    m_galleryCategories->setFixedWidth(190);
    m_gallery = new QListWidget;
    m_gallery->setViewMode(QListView::IconMode);
    m_gallery->setResizeMode(QListView::Adjust);
    m_gallery->setMovement(QListView::Static);
    m_gallery->setIconSize(QSize(220, 160));
    m_gallery->setGridSize(QSize(240, 222));
    m_gallery->setWordWrap(true);
    m_blankNodeButton = new QPushButton(QStringLiteral("Ligação em branco (só barras do nó)"));
    m_blankNodeButton->setIcon(cbfemIcon(QStringLiteral("cbfem-blank")));
    m_blankNodeButton->setToolTip(QStringLiteral("Abre o nó apenas com as barras que chegam nele, sem ligação, para modelar do zero"));
    auto *galleryLayout = new QVBoxLayout(m_galleryDialog);
    galleryLayout->addWidget(styled(QStringLiteral("Escolha a tipologia por categoria ou inicie em branco (apenas as barras do nó). As dimensões das sugestões são as padrão do Structura, ainda sem verificação, e nada é gravado no projeto."), "muted"));
    auto *galleryBody = new QHBoxLayout;
    auto *catCol = new QVBoxLayout;
    catCol->addWidget(styled(QStringLiteral("Tipos"), "section"));
    catCol->addWidget(m_galleryCategories, 1);
    catCol->addWidget(m_blankNodeButton);
    galleryBody->addLayout(catCol);
    galleryBody->addWidget(m_gallery, 1);
    galleryLayout->addLayout(galleryBody, 1);
    connect(m_typologyButton, &QPushButton::clicked, m_galleryDialog, &QDialog::open);
    connect(m_galleryCategories, &QListWidget::currentTextChanged, this, &CbfemMainWindow::filterGalleryByCategory);
    connect(m_gallery, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        const QVariant data = item ? item->data(Qt::UserRole) : QVariant();
        chooseTypology(data.isValid() ? data.toInt() : m_gallery->row(item));
        m_galleryDialog->accept();
    });
    connect(m_blankNodeButton, &QPushButton::clicked, this, [this] {
        chooseBlankNode();
        m_galleryDialog->accept();
    });
    m_bearingCombo = new QComboBox;
    m_bearingCombo->setMinimumWidth(160);
    m_bearingCombo->setToolTip(QStringLiteral("Define qual barra do nó atua como barra de apoio (base)"));
    m_bearingCombo->setEnabled(false);
    connect(m_bearingCombo, &QComboBox::currentIndexChanged, this, [this](int) { onBearingMemberChanged(); });
    auto *steel = command(QStringLiteral("Aço da barra\nna chapa"));
    steel->setToolTip(QStringLiteral("Copia fy e fu do aço da barra para os campos da chapa. A chapa não está no projeto: confira."));
    connect(steel, &QPushButton::clicked, this, [this] {
        const bool ok = m_modelPage->useMemberSteel();
        m_status->setText(ok ? QStringLiteral("fy e fu copiados da barra para a chapa: confira")
                             : QStringLiteral("⊘ a barra não informa fy/fu"));
        if (ok && m_modelPage->templates()->isHidden() && m_modelPage->generateButton()->isEnabled()) {
            autoGenerateWholeNode();
        }
    });
    QList<QWidget *> operations;
    auto *opPlate = command(QStringLiteral("Chapa"));
    opPlate->setToolTip(QStringLiteral("Adiciona chapa de ligação (tala de alma, chapa de topo, gusset ou emenda) a uma barra do nó"));
    connect(opPlate, &QPushButton::clicked, this, &CbfemMainWindow::openAddPlateDialog);
    auto *opCut = command(QStringLiteral("Corte"));
    opCut->setToolTip(QStringLiteral("Adiciona recorte na mesa superior ou inferior de uma viga"));
    connect(opCut, &QPushButton::clicked, this, &CbfemMainWindow::openAddCopeDialog);
    auto *opStiff = command(QStringLiteral("Enrijecedor"));
    opStiff->setToolTip(QStringLiteral("Adiciona enrijecedor transversal na barra de apoio"));
    connect(opStiff, &QPushButton::clicked, this, &CbfemMainWindow::openAddStiffenerDialog);
    auto *opBolts = command(QStringLiteral("Parafusos"));
    opBolts->setToolTip(QStringLiteral("Edita diâmetro, classe, linhas, colunas e espaçamento dos parafusos da operação"));
    connect(opBolts, &QPushButton::clicked, this, &CbfemMainWindow::openEditBoltsDialog);
    auto *opWeld = command(QStringLiteral("Solda"));
    opWeld->setToolTip(QStringLiteral("Edita perna e resistência do metal de solda da operação"));
    connect(opWeld, &QPushButton::clicked, this, &CbfemMainWindow::openEditWeldDialog);
    auto *opAnchors = command(QStringLiteral("Chumbadores"));
    opAnchors->setToolTip(QStringLiteral("Adiciona placa de base com chumbadores e bloco de concreto"));
    connect(opAnchors, &QPushButton::clicked, this, &CbfemMainWindow::openAddBasePlateDialog);
    m_opButtons = {opPlate, opCut, opStiff, opBolts, opWeld, opAnchors};
    for (QToolButton *b : m_opButtons) {
        b->setEnabled(false);
    }
    operations << opPlate << opCut << command(QStringLiteral("Furo"), QString::fromUtf8(kLater))
               << opStiff << opBolts << opWeld
               << command(QStringLiteral("Contato"), QString::fromUtf8(kLater)) << opAnchors;
    m_combination = new QComboBox;
    m_combination->setMinimumWidth(150);
    m_combination->setToolTip(QStringLiteral("Combinação que preenche os esforços do modelo"));
    connect(m_combination, &QComboBox::currentTextChanged, this, [this](const QString &name) {
        m_modelPage->setNodeData(m_source, name);
        updateNodeViewLoads();
    });
    auto *timeLimit = new QSpinBox;
    timeLimit->setObjectName(QStringLiteral("timeLimit"));
    timeLimit->setRange(30, 86400);
    timeLimit->setSingleStep(60);
    timeLimit->setSuffix(QStringLiteral(" s"));
    timeLimit->setPrefix(QStringLiteral("limite "));
    timeLimit->setToolTip(QStringLiteral("Tempo máximo de um cálculo. Ao estourar, não há resultado (nunca um número parcial)."));
    m_timeoutSeconds = QSettings(settingsFile(), QSettings::IniFormat).value(QStringLiteral("calculation/timeLimitSeconds"), m_timeoutSeconds).toInt();
    timeLimit->setValue(m_timeoutSeconds);
    connect(timeLimit, &QSpinBox::valueChanged, this, [this](int seconds) {
        m_timeoutSeconds = seconds;
        QSettings(settingsFile(), QSettings::IniFormat).setValue(QStringLiteral("calculation/timeLimitSeconds"), seconds);
    });
    m_calculate = primary(QStringLiteral("Calcular"));
    connect(m_calculate, &QPushButton::clicked, this, [this] { calculate(); });
    m_dxf = command(QStringLiteral("DXF das\nchapas"));
    m_dxf->setEnabled(false);
    connect(m_dxf, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exportar DXF"), {}, QStringLiteral("DXF (*.dxf)"));
        if (!path.isEmpty()) {
            m_status->setText(exportPlateDxf(path) ? QStringLiteral("DXF gravado: ") + path : QStringLiteral("⊘ não foi possível gravar o DXF"));
        }
    });
    layout->addWidget(ribbon({{QStringLiteral("Origem"), {reload, command(QStringLiteral("Devolver ao\nStructura"), QStringLiteral("depende de autorização: ainda não escreve no projeto"))}},
                              {QStringLiteral("Ligação"), {m_typologyButton, m_blankRibbonButton}},
                              {QStringLiteral("Barras"), {m_bearingCombo, steel}},
                              {QStringLiteral("Operações de fabricação"), operations},
                              {QStringLiteral("Cargas (combinação)"), {m_combination}},
                              {QStringLiteral("Cálculo"), {m_calculate, timeLimit}},
                              {QStringLiteral("Saída"), {m_dxf}}}));

    auto *middle = new QSplitter(Qt::Horizontal);
    auto *left = side();
    auto *leftLayout = new QVBoxLayout(left);
    m_modelInfo = styled(QStringLiteral("Nenhum modelo aberto."), "muted");
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    leftLayout->addWidget(m_modelInfo);
    leftLayout->addWidget(m_tree, 1);
    m_nodeView = new NodeView;
    auto *right = new QScrollArea;
    right->setWidgetResizable(true);
    auto *properties = side();
    auto *propertiesLayout = new QVBoxLayout(properties);
    propertiesLayout->addWidget(styled(QStringLiteral("Propriedades · modelo da ligação"), "section"));
    propertiesLayout->addWidget(m_modelPage, 1);
    right->setWidget(properties);
    middle->addWidget(left);
    middle->addWidget(m_nodeView);
    middle->addWidget(right);
    middle->setStretchFactor(1, 1);
    middle->setSizes({270, 760, 380});

    auto *bottom = new QWidget;
    auto *bottomLayout = new QVBoxLayout(bottom);
    bottomLayout->setContentsMargins(12, 4, 12, 4);
    bottomLayout->addWidget(styled(QStringLiteral("Esforços no nó (kN, kN·m) · vindos do Structura"), "section"));
    m_forces = grid({QStringLiteral("Barra"), QStringLiteral("Combinação"), QStringLiteral("N"), QStringLiteral("Vy"), QStringLiteral("Vz"), QStringLiteral("Mx"),
                     QStringLiteral("My"), QStringLiteral("Mz")});
    bottomLayout->addWidget(m_forces);
    bottomLayout->addWidget(styled(QStringLiteral("Eixos locais de cada barra; N positivo = tração; Mz é o momento no plano da alma."), "muted"));
    auto *vertical = new QSplitter(Qt::Vertical);
    vertical->addWidget(middle);
    vertical->addWidget(bottom);
    vertical->setStretchFactor(0, 1);
    vertical->setSizes({520, 190});
    layout->addWidget(vertical, 1);
    m_tabs->addTab(page, QStringLiteral("Modelo"));
}

void CbfemMainWindow::buildVerification()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    struct Field { const char *label, *array; double scale; };
    const Field fields[] = {{"Tensão\nequivalente", "vonMisesMax", 0.0}, {"Deformação\nplástica", "equivalentPlasticStrain", 0.0}, {"Malha", "", 0.0},
                            {"Deformada", "", 10.0}, {"Forças nos\nparafusos", "connectorForce", 0.0}};
    for (const Field &f : fields) {
        auto *button = command(QString::fromUtf8(f.label));
        const QString array = QString::fromLatin1(f.array);
        const double scale = f.scale;
        connect(button, &QPushButton::clicked, this, [this, array, scale] { showField(array, scale); });
        button->setProperty("array", array);
        button->setProperty("scale", scale);
        m_fieldButtons.append(button);
    }
    auto *image = command(QStringLiteral("Imagem"));
    connect(image, &QPushButton::clicked, this, [this] {
        const QString path = m_map->image().isNull() ? QString() : QFileDialog::getSaveFileName(this, QStringLiteral("Salvar imagem"), {}, QStringLiteral("PNG (*.png)"));
        m_status->setText(path.isEmpty() ? QStringLiteral("⊘ sem imagem para salvar")
                                         : m_map->image().save(path) ? QStringLiteral("Imagem gravada: ") + path : QStringLiteral("⊘ não foi possível gravar"));
    });
    layout->addWidget(ribbon({{QStringLiteral("Mapa de cor"), {m_fieldButtons[0], m_fieldButtons[1], command(QStringLiteral("Deslocamento"), QString::fromUtf8(kLater)),
                                                              command(QStringLiteral("Contato"), QString::fromUtf8(kLater))}},
                              {QStringLiteral("Exibir"), {m_fieldButtons[2], m_fieldButtons[3], m_fieldButtons[4]}},
                              {QStringLiteral("Saída"), {image}}}));

    auto *middle = new QSplitter(Qt::Horizontal);
    auto *left = side();
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->addWidget(styled(QStringLiteral("Resultados gerais"), "section"));
    for (const char *name : {"Chapas", "Parafusos", "Soldas", "Contato", "Flambagem"}) {
        auto *label = new QLabel;
        auto *bar = new QProgressBar;
        bar->setRange(0, 100);
        bar->setTextVisible(false);
        leftLayout->addWidget(label);
        leftLayout->addWidget(bar);
        m_bars.append({QString::fromUtf8(name), label, bar});
    }
    m_verification = new CbfemVerificationPage;
    m_verification->curve()->hide();   // a curva fica na aba Rigidez
    leftLayout->addWidget(m_verification, 1);
    middle->addWidget(left);
    middle->addWidget(m_map);
    middle->setStretchFactor(1, 1);
    middle->setSizes({380, 1000});

    m_details = new QTabWidget;
    const auto addTable = [this](const QString &title, const QStringList &headers) { m_details->addTab(grid(headers), title); };
    addTable(QStringLiteral("Chapas"), {QStringLiteral("Chapa"), QStringLiteral("Aproveitamento"), QStringLiteral("Observação")});
    addTable(QStringLiteral("Parafusos"), {QStringLiteral("Caso"), QStringLiteral("Parafuso"), QStringLiteral("Força (kN)"), QStringLiteral("Aproveitamento")});
    addTable(QStringLiteral("Soldas"), {QStringLiteral("Solda"), QStringLiteral("ε pl máx."), QStringLiteral("Aproveitamento")});
    addTable(QStringLiteral("Contato"), {QStringLiteral("Contato")});
    auto *vertical = new QSplitter(Qt::Vertical);
    vertical->addWidget(middle);
    vertical->addWidget(m_details);
    vertical->setStretchFactor(0, 1);
    vertical->setSizes({520, 220});
    layout->addWidget(vertical, 1);
    m_tabs->addTab(page, QStringLiteral("Verificação"));
    showBars({});
}

void CbfemMainWindow::showBars(const ResultData &result)
{
    std::optional<double> values[5];
    QString bucklingSuffix;
    if (result.valid && result.status == QLatin1String("ok")) {
        if (!result.plateItems.empty()) {
            double pMax = 0.0;
            for (const PlateItemData &p : result.plateItems) {
                pMax = std::max(pMax, std::max(p.strainRatio, p.stressRatio));
            }
            values[0] = pMax;
        } else if (result.plates) {
            const double sr = result.strainLimit > 0.0 ? result.plates->maxPlasticStrain / result.strainLimit : 0.0;
            values[0] = std::max(sr, result.plates->stressRatio);
        } else if (result.governing.startsWith(QLatin1String("plate:"))) {
            values[0] = result.utilization;
        }
        for (const CaseData &c : result.cases) {
            for (const BoltData &b : c.bolts) {
                values[1] = std::max(values[1].value_or(0.0), b.ratio);
            }
        }
        if (!result.welds.empty()) {
            for (const WeldData &w : result.welds) {
                const double r = w.stressRatio > 0.0 ? w.stressRatio : (result.strainLimit > 0.0 ? w.maxEquivalentPlasticStrain / result.strainLimit : 0.0);
                values[2] = std::max(values[2].value_or(0.0), r);
            }
        } else if (result.strainLimit > 0.0) {
            for (const double strain : result.weldStrains) {
                values[2] = std::max(values[2].value_or(0.0), strain / result.strainLimit);
            }
        }
        if (result.concrete && result.concrete->bearingRatio > 0.0) {
            values[3] = result.concrete->bearingRatio;
        }
        if (result.alphaCr && *result.alphaCr > 0.0) {
            values[4] = 1.0 / *result.alphaCr;
            bucklingSuffix = QStringLiteral(" (αcr = %1)").arg(comma(*result.alphaCr, 2));
        }
    }
    for (int i = 0; i < m_bars.size(); ++i) {
        const auto &[name, label, bar] = m_bars[i];
        const QString valText = values[i] ? comma(100.0 * *values[i], 1) + QStringLiteral(" %") + (i == 4 ? bucklingSuffix : QString()) : QStringLiteral("⊘");
        label->setText(QStringLiteral("<b>%1</b> · %2").arg(name, valText));
        bar->setValue(values[i] ? static_cast<int>(std::min(100.0, 100.0 * *values[i])) : 0);
        if (values[i]) {
            bar->setStyleSheet(QStringLiteral("QProgressBar::chunk{background:%1;border-radius:5px;}").arg(Structura::UI::designEtaColor(*values[i]).name()));
        }
    }
}

void CbfemMainWindow::buildRigidity()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *export_ = command(QStringLiteral("Exportar\nCSV"));
    connect(export_, &QPushButton::clicked, this, [this] {
        const QString target = (m_resultFolder.isEmpty() ? QDir::currentPath() : m_resultFolder) + QStringLiteral("/momento_rotacao.csv");
        m_status->setText(exportRigidityCsv(target) ? QStringLiteral("CSV gravado em ") + target : QStringLiteral("⊘ sem curva momento-rotação para exportar"));
    });
    const QString perCase = QStringLiteral("a curva mostrada é a do momento aplicado no caso governante");
    layout->addWidget(ribbon({{QStringLiteral("Esforço analisado"), {command(QStringLiteral("Momento"), perCase), command(QStringLiteral("Axial N"), QString::fromUtf8(kLater))}},
                              {QStringLiteral("Saída"), {export_, command(QStringLiteral("Exportar\nDXF"), QString::fromUtf8(kLater))}},
                              {QStringLiteral("Integração"), {command(QStringLiteral("Aplicar rigidez ao\nnó no Structura"),
                                                                     QStringLiteral("depende de autorização: ainda não escreve no projeto"))}}}));
    auto *middle = new QSplitter(Qt::Horizontal);
    m_chart = new CbfemMomentRotationWidget;
    m_chart->setRigidity(std::nullopt, QStringLiteral("sem resultado aberto"));
    auto *right = side();
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->addWidget(styled(QStringLiteral("Resultados"), "section"));
    m_rigiditySummary = styled(QStringLiteral("Rigidez: ⊘ sem resultado aberto"), "summary");
    m_rigidityValue = styled(QStringLiteral("Rigidez calculada: ⊘ sem resultado aberto"), "summary");
    m_rigidityValue->setObjectName(QStringLiteral("rigidityValue"));
    m_rigidityValue->setWordWrap(true);
    m_rigidityTable = grid({QStringLiteral("Momento (kN·m)"), QStringLiteral("Rotação (mrad)")});
    auto *point = new QCheckBox(QStringLiteral("CSV com ponto decimal e vírgula entre colunas"));
    point->setObjectName(QStringLiteral("csvPointOption"));
    rightLayout->addWidget(m_rigidityValue);
    rightLayout->addWidget(m_rigiditySummary);
    rightLayout->addWidget(m_rigidityTable, 1);
    rightLayout->addWidget(point);
    middle->addWidget(m_chart);
    middle->addWidget(right);
    middle->setStretchFactor(0, 1);
    middle->setSizes({960, 420});
    layout->addWidget(middle, 1);
    m_tabs->addTab(page, QStringLiteral("Rigidez"));
}

void CbfemMainWindow::buildReport()
{
    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("page"));
    auto *layout = new QHBoxLayout(page);
    auto *left = side();
    left->setFixedWidth(320);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->addWidget(styled(QStringLiteral("Conteúdo do memorial"), "section"));
    leftLayout->addWidget(styled(QStringLiteral("Resumo e selo\nEntradas\nMalha e medida de deformação\nChapas, parafusos e soldas\nMomento-rotação\nLista de materiais\nPremissas"), "body"));
    leftLayout->addWidget(styled(QStringLiteral("Rastreabilidade: entradas, malha, integração, medida de deformação, versão do motor e status saem sempre."), "muted"));
    leftLayout->addStretch(1);
    m_report = new ReportPage;
    m_report->setMemorialExecutable(QCoreApplication::applicationDirPath() + QStringLiteral("/cbfem_memorial.exe"));
    layout->addWidget(left);
    layout->addWidget(m_report, 1);
    m_tabs->addTab(page, QStringLiteral("Relatório"));
}

void CbfemMainWindow::clearNode()
{
    m_source = {};
    m_sourcePath.clear();
    m_sourceText.clear();
    m_header->setText(QStringLiteral("Structura — CBFEM"));
    m_nodeView->setMembers({});
    m_nodeView->setLoads({});
    m_nodeView->setBearingMember(-1);
    m_homeView->setMembers({});
    m_gallery->clear();
    m_galleryCategories->clear();
    m_chosen.clear();
    m_manualOptions = {};
    m_typologyButton->setEnabled(false);
    m_blankRibbonButton->setEnabled(false);
    updateOperationButtons();
    m_modelOperation = nullptr;
    m_tree->clear();
    m_forces->setRowCount(0);
    m_homeConnections->setRowCount(0);
    m_combination->clear();
    if (m_bearingCombo) {
        const QSignalBlocker block(m_bearingCombo);
        m_bearingCombo->clear();
        m_bearingCombo->setEnabled(false);
    }
    m_modelPage->setNodeData({}, {});
    m_openConnection->setEnabled(false);
    m_openNode->setEnabled(false);
    m_homeNode->setText(QStringLiteral("⊘ nenhum nó importado. No Structura, selecione um nó e clique em CBFEM."));
}

void CbfemMainWindow::showNode()
{
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    const QJsonArray cases = m_source.value(QLatin1String("loadCases")).toArray();
    const int node = m_source.value(QLatin1String("nodeId")).toInt();
    m_header->setText(QStringLiteral("Structura — CBFEM · Nó %1").arg(node));
    m_nodeView->setMembers(members);
    m_homeView->setMembers(members);
    m_tree->clear();
    m_forces->setRowCount(0);
    m_homeConnections->setRowCount(0);
    const auto branch = [this](const QString &title) {
        auto *item = new QTreeWidgetItem(m_tree, {title});
        item->setExpanded(true);
        QFont font = item->font(0);
        font.setBold(true);
        item->setFont(0, font);
        item->setForeground(0, QColor(0x0a, 0x6a, 0x9b));
        return item;
    };
    auto *bars = branch(QStringLiteral("Barras"));
    QStringList names;
    for (const QJsonValue &v : members) {
        const QJsonObject m = v.toObject();
        const QString text = QStringLiteral("Barra %1 · %2 · %3").arg(m["memberId"].toInt()).arg(m["section"].toString(), m["material"].toString());
        new QTreeWidgetItem(bars, {text});
        names << text;
    }
    auto *efforts = branch(QStringLiteral("Esforços"));
    new QTreeWidgetItem(efforts, {QStringLiteral("%1 combinação(ões)").arg(cases.size())});
    m_modelOperation = new QTreeWidgetItem(branch(QStringLiteral("Operações")), {QStringLiteral("Modelo: ") + m_modelPage->templates()->currentText()});
    auto *validation = branch(QStringLiteral("Validação"));
    for (const QJsonValue &v : m_source.value(QLatin1String("missing")).toArray()) {
        auto *item = new QTreeWidgetItem(validation, {v.toString()});
        item->setToolTip(0, v.toString());
        item->setForeground(0, QColor(0xb8, 0x65, 0x0d));
    }
    {
        const QSignalBlocker block(m_combination);
        m_combination->clear();
        for (const QJsonValue &v : cases) {
            m_combination->addItem(v.toObject()["combination"].toString());
        }
    }
    if (m_bearingCombo) {
        const QSignalBlocker block(m_bearingCombo);
        m_bearingCombo->clear();
        int bearingIdx = 0;
        double bestScore = -1e300;
        for (int i = 0; i < members.size(); ++i) {
            const QJsonObject m = members[i].toObject();
            const int mid = m.value(QLatin1String("memberId")).toInt();
            m_bearingCombo->addItem(QStringLiteral("Apoio: Barra %1 (%2)").arg(mid).arg(m.value(QLatin1String("section")).toString()), mid);
            if (m.value(QLatin1String("bearing")).toBool(false)) {
                bearingIdx = i;
                bestScore = 1e300;
            } else if (bestScore < 1e299) {
                const QJsonArray dir = m.value(QLatin1String("direction")).toArray();
                const double vert = dir.size() == 3 ? std::abs(dir[2].toDouble()) : 0.0;
                const double d = m.value(QLatin1String("geometry")).toObject().value(QLatin1String("d")).toDouble(200.0);
                const double score = (vert > 0.7 ? 5000.0 : 0.0) + d;
                if (score > bestScore) {
                    bestScore = score;
                    bearingIdx = i;
                }
            }
        }
        if (m_bearingCombo->count() > 0) {
            m_bearingCombo->setCurrentIndex(bearingIdx);
            m_bearingCombo->setEnabled(m_bearingCombo->count() > 1);
        }
    }
    for (const QJsonValue &v : cases) {
        const QJsonObject load = v.toObject();
        for (const QJsonValue &e : load["members"].toArray()) {
            const QJsonObject m = e.toObject();
            const double sign = m["end"].toString() == QLatin1String("I") ? -1.0 : 1.0;   // esforco interno (N + tracao)
            QStringList cells {QString::number(m["memberId"].toInt()), load["combination"].toString()};
            int k = 0;
            for (const char *key : {"N", "Vy", "Vz", "T", "My", "Mz"}) {
                cells << comma(sign * m[QLatin1String(key)].toDouble() / (k++ < 3 ? 1.0e3 : 1.0e6) + 0.0, 1);
            }
            addCells(m_forces, cells);
        }
    }
    m_modelPage->setNodeData(m_source, m_combination->currentText());
    for (const QJsonValue &v : m_source.value(QLatin1String("connections")).toArray()) {
        const QJsonObject c = v.toObject();
        addCells(m_homeConnections, {QString::number(c["id"].toInt()), c["typeName"].toString(), QString::number(c["memberId"].toInt())});
    }
    m_openConnection->setEnabled(m_homeConnections->rowCount() > 0);
    m_openNode->setEnabled(true);
    m_homeNode->setText(QStringLiteral("Nó %1\n%2").arg(node).arg(names.join(QLatin1Char('\n'))));
    m_modelInfo->setText(QStringLiteral("Origem: nó %1 do projeto").arg(node));

    const QJsonArray options = m_source.value(QLatin1String("options")).toArray();
    m_gallery->clear();
    m_galleryCategories->clear();
    NodeView thumbnail;
    thumbnail.resize(220, 160);
    int existing = -1;
    QStringList categories;
    bool hasSaved = false;
    for (int i = 0; i < options.size(); ++i) {
        const QJsonObject o = options[i].toObject();
        const bool saved = o.value(QLatin1String("connectionId")).toInt() > 0;
        hasSaved = hasSaved || saved;
        const QString group = o.value(QLatin1String("group")).toString().trimmed().isEmpty()
                                  ? QStringLiteral("Outras")
                                  : o.value(QLatin1String("group")).toString().trimmed();
        if (!categories.contains(group)) {
            categories.append(group);
        }
        thumbnail.setMembers(members, o);
        auto *item = new QListWidgetItem(QIcon(thumbnail.grab()),
                                         QStringLiteral("%1\nbarra %2 · %3").arg(o.value(QLatin1String("typeName")).toString())
                                             .arg(o.value(QLatin1String("memberId")).toInt())
                                             .arg(saved ? QStringLiteral("no projeto") : group),
                                         m_gallery);
        item->setTextAlignment(Qt::AlignHCenter);
        item->setData(Qt::UserRole, i);
        item->setData(Qt::UserRole + 1, group);
        item->setData(Qt::UserRole + 2, saved);
        if (saved && existing < 0) {
            existing = m_gallery->count() - 1;
        }
    }
    m_galleryCategories->addItem(QStringLiteral("Todas"));
    if (hasSaved) {
        m_galleryCategories->addItem(QStringLiteral("No projeto"));
    }
    for (const QString &cat : categories) {
        m_galleryCategories->addItem(cat);
    }
    m_galleryCategories->setCurrentRow(0);
    m_typologyButton->setEnabled(!options.isEmpty());
    m_blankRibbonButton->setEnabled(!members.isEmpty());
    m_manualOptions = {};
    updateOperationButtons();
    // o no inteiro: cada barra ligada recebe a ligacao gravada ou, sem ela, a primeira sugestao; a emenda cobre os dois lados
    m_chosen.clear();
    for (const bool savedPass : {true, false}) {
        for (int i = 0; i < options.size(); ++i) {
            const QJsonObject o = options[i].toObject();
            const int member = o.value(QLatin1String("memberId")).toInt();
            if ((o.value(QLatin1String("connectionId")).toInt() > 0) == savedPass && !m_chosen.contains(member) && spliceOver(members, options, m_chosen, member) == 0) {
                m_chosen.insert(member, i);
            }
        }
    }
    if (!members.isEmpty()) {
        showAssembly();
    }
    if (!m_chosen.isEmpty()) {
        m_tabs->setCurrentIndex(1);
    }
    if (existing < 0 && !options.isEmpty()) {
        m_galleryDialog->open();
    }
}

void CbfemMainWindow::filterGalleryByCategory(const QString &category)
{
    const bool all = category.isEmpty() || category == QLatin1String("Todas");
    const bool savedOnly = category == QLatin1String("No projeto");
    for (int i = 0; i < m_gallery->count(); ++i) {
        QListWidgetItem *item = m_gallery->item(i);
        const bool match = all || (savedOnly ? item->data(Qt::UserRole + 2).toBool() : item->data(Qt::UserRole + 1).toString() == category);
        item->setHidden(!match);
    }
}

void CbfemMainWindow::updateNodeViewLoads()
{
    if (!m_nodeView) {
        return;
    }
    const QString comb = m_combination ? m_combination->currentText() : QString();
    QJsonArray activeLoads;
    const QJsonArray cases = m_source.value(QLatin1String("loadCases")).toArray();
    for (const QJsonValue &v : cases) {
        const QJsonObject lc = v.toObject();
        if (comb.isEmpty() || lc.value(QLatin1String("combination")).toString() == comb) {
            activeLoads = lc.value(QLatin1String("members")).toArray();
            break;
        }
    }
    m_nodeView->setLoads(activeLoads);
}

void CbfemMainWindow::chooseBlankNode()
{
    if (m_source.isEmpty()) {
        return;
    }
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    m_chosen.clear();
    m_manualOptions = {};
    m_nodeView->setMembers(members);
    m_nodeView->setBearingMember(m_bearingCombo && m_bearingCombo->currentIndex() >= 0 ? m_bearingCombo->currentData().toInt() : -1);
    updateNodeViewLoads();
    m_modelPage->setBlankNode();
    m_calculate->setEnabled(false);
    m_calculate->setToolTip(QStringLiteral("nó em branco: adicione operações ou escolha uma tipologia antes de calcular"));
    if (m_modelOperation) {
        m_modelOperation->setText(0, QStringLiteral("Modelo: ligação em branco (só barras)"));
        qDeleteAll(m_modelOperation->takeChildren());
        for (const QJsonValue &v : members) {
            const int id = v.toObject().value(QLatin1String("memberId")).toInt();
            new QTreeWidgetItem(m_modelOperation, {QStringLiteral("barra %1: sem operação (modelagem manual)").arg(id)});
        }
        m_modelOperation->setExpanded(true);
    }
    m_tabs->setCurrentIndex(1);
}

void CbfemMainWindow::autoGenerateWholeNode()
{
    if (m_autoGenerating || m_source.isEmpty() || !m_modelPage->generateButton()->isEnabled() || !m_modelPage->hasGenerator()) {
        return;
    }
    const QString baseDir = !m_sourcePath.isEmpty() ? QFileInfo(m_sourcePath).absolutePath() : QDir::tempPath();
    const QString folder = baseDir + QStringLiteral("/no%1-node").arg(m_source.value(QLatin1String("nodeId")).toInt());
    m_autoGenerating = true;
    m_modelPage->generate(folder);
    m_autoGenerating = false;
}

void CbfemMainWindow::chooseTypology(int index)
{
    const QJsonArray options = m_source.value(QLatin1String("options")).toArray();
    if (index < 0 || index >= options.size()) {
        return;
    }
    const QJsonObject option = options[index].toObject();
    const int member = option.value(QLatin1String("memberId")).toInt();
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    if (const int other = spliceOver(members, options, m_chosen, member)) {
        m_chosen.remove(other);   // a emenda que vinha da barra colinear da lugar a escolha desta
    }
    m_chosen.insert(member, index);
    m_gallery->setCurrentRow(index);
    showAssembly();
    m_tabs->setCurrentIndex(1);
}

void CbfemMainWindow::showAssembly()
{
    const QJsonArray options = m_source.value(QLatin1String("options")).toArray();
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    QJsonArray chosen;
    QSet<int> includedIndices;
    for (auto it = m_chosen.cbegin(); it != m_chosen.cend(); ++it) {
        const int idx = it.value();
        if (idx >= 0 && idx < options.size() && !includedIndices.contains(idx)) {
            includedIndices.insert(idx);
            chosen.append(options[idx]);
        }
        // Inclui tambem outras operacoes gravadas no projeto para a mesma barra
        const int memberId = it.key();
        for (int i = 0; i < options.size(); ++i) {
            if (includedIndices.contains(i)) {
                continue;
            }
            const QJsonObject o = options[i].toObject();
            if (o.value(QLatin1String("memberId")).toInt() == memberId && o.value(QLatin1String("connectionId")).toInt() > 0) {
                includedIndices.insert(i);
                chosen.append(o);
            }
        }
    }
    for (const QJsonValue &mo : m_manualOptions) {
        chosen.append(mo);
    }
    m_nodeView->setMembers(members, chosen);
    m_nodeView->setBearingMember(m_bearingCombo && m_bearingCombo->currentIndex() >= 0 ? m_bearingCombo->currentData().toInt() : -1);
    updateNodeViewLoads();
    // Regra do no inteiro: sempre passa todas as opcoes do no e o source inteiro (vale para 1 ou varias chegadas).
    m_modelPage->setWholeNode(static_cast<int>(chosen.size()), chosen);
    if (!m_modelOperation) {
        return;
    }
    m_modelOperation->setText(0, m_modelPage->generateButton()->isEnabled() ? QStringLiteral("Modelo: nó inteiro")
                                                                            : QStringLiteral("Modelo de cálculo: ainda não há"));
    qDeleteAll(m_modelOperation->takeChildren());
    for (const QJsonValue &v : members) {
        const int id = v.toObject().value(QLatin1String("memberId")).toInt();
        QList<QJsonObject> memberOps;
        if (m_chosen.contains(id)) {
            memberOps.append(options[m_chosen.value(id)].toObject());
        }
        for (const QJsonValue &mo : m_manualOptions) {
            if (mo.toObject().value(QLatin1String("memberId")).toInt() == id) {
                memberOps.append(mo.toObject());
            }
        }
        if (memberOps.isEmpty()) {
            const int other = spliceOver(members, options, m_chosen, id);
            new QTreeWidgetItem(m_modelOperation, {other ? QStringLiteral("barra %1: emenda com a barra %2").arg(id).arg(other)
                                                         : QStringLiteral("barra %1: apoio ou sem tipologia compatível").arg(id)});
            continue;
        }
        for (const QJsonObject &option : memberOps) {
            const QString originTag = option.value(QLatin1String("manual")).toBool(false) ? QStringLiteral("manual")
                                      : option.value(QLatin1String("connectionId")).toInt() > 0 ? QStringLiteral("do projeto")
                                                                                                : QStringLiteral("sugerida");
            auto *bar = new QTreeWidgetItem(m_modelOperation, {QStringLiteral("barra %1: %2 (%3)").arg(id).arg(option.value(QLatin1String("typeName")).toString(), originTag)});
            for (const QJsonValue &part : option.value(QLatin1String("parts")).toArray()) {
                auto *item = new QTreeWidgetItem(bar, {part.toString()});
                item->setToolTip(0, part.toString());
            }
            bar->setExpanded(true);
        }
    }
    m_modelOperation->setExpanded(true);
    autoGenerateWholeNode();
}

void CbfemMainWindow::onBearingMemberChanged()
{
    if (!m_bearingCombo || m_bearingCombo->currentIndex() < 0 || m_source.isEmpty()) {
        return;
    }
    const int chosenBearing = m_bearingCombo->currentData().toInt();
    QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    for (int i = 0; i < members.size(); ++i) {
        QJsonObject m = members[i].toObject();
        m.insert(QLatin1String("bearing"), m.value(QLatin1String("memberId")).toInt() == chosenBearing);
        members[i] = m;
    }
    m_source.insert(QLatin1String("members"), members);
    m_modelPage->setNodeData(m_source, m_combination ? m_combination->currentText() : QString());
    showAssembly();
    m_status->setText(QStringLiteral("Barra de apoio (base) definida: barra %1").arg(chosenBearing));
}

void CbfemMainWindow::updateOperationButtons()
{
    const bool enabled = !m_source.isEmpty() && !m_source.value(QLatin1String("members")).toArray().isEmpty();
    for (QToolButton *b : m_opButtons) {
        b->setEnabled(enabled);
    }
}

void CbfemMainWindow::openAddPlateDialog()
{
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    if (members.isEmpty()) {
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Adicionar chapa de ligação"));
    auto *form = new QFormLayout(&dlg);
    auto *barBox = new QComboBox;
    for (const QJsonValue &mv : members) {
        const QJsonObject m = mv.toObject();
        const int id = m.value(QLatin1String("memberId")).toInt();
        barBox->addItem(QStringLiteral("Barra %1 (%2)").arg(id).arg(m.value(QLatin1String("section")).toString()), id);
    }
    if (barBox->count() > 1) {
        barBox->setCurrentIndex(1);
    }
    auto *typeBox = new QComboBox;
    typeBox->addItem(QStringLiteral("Tala de alma (cisalhamento)"), 0);
    typeBox->addItem(QStringLiteral("Chapa de topo (momento)"), 7);
    typeBox->addItem(QStringLiteral("Gusset (diagonal)"), 2);
    typeBox->addItem(QStringLiteral("Emenda por tala de cobertura"), 3);
    auto *tSpin = new QDoubleSpinBox; tSpin->setRange(4.0, 80.0); tSpin->setValue(12.0); tSpin->setSuffix(QStringLiteral(" mm"));
    auto *wSpin = new QDoubleSpinBox; wSpin->setRange(60.0, 1200.0); wSpin->setValue(160.0); wSpin->setSuffix(QStringLiteral(" mm"));
    auto *hSpin = new QDoubleSpinBox; hSpin->setRange(60.0, 1500.0); hSpin->setValue(260.0); hSpin->setSuffix(QStringLiteral(" mm"));
    auto *dbSpin = new QDoubleSpinBox; dbSpin->setRange(8.0, 48.0); dbSpin->setValue(20.0); dbSpin->setSuffix(QStringLiteral(" mm"));
    auto *wLegSpin = new QDoubleSpinBox; wLegSpin->setRange(3.0, 30.0); wLegSpin->setValue(8.0); wLegSpin->setSuffix(QStringLiteral(" mm"));
    form->addRow(QStringLiteral("Barra:"), barBox);
    form->addRow(QStringLiteral("Tipo:"), typeBox);
    form->addRow(QStringLiteral("Espessura:"), tSpin);
    form->addRow(QStringLiteral("Largura:"), wSpin);
    form->addRow(QStringLiteral("Altura:"), hSpin);
    form->addRow(QStringLiteral("Parafuso (db):"), dbSpin);
    form->addRow(QStringLiteral("Perna de solda:"), wLegSpin);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const int memberId = barBox->currentData().toInt();
    const int bt = typeBox->currentData().toInt();
    QJsonObject vals {{"plateT", tSpin->value()}, {"plateW", wSpin->value()}, {"plateH", hSpin->value()},
                      {"gWidth", wSpin->value()}, {"gHeight", hSpin->value()}, {"gT", tSpin->value()},
                      {"db", dbSpin->value()}, {"weldLeg", wLegSpin->value()}, {"weldW", wLegSpin->value()}};
    QJsonObject op {{"connectionId", 0}, {"memberId", memberId}, {"atEnd", false}, {"type", bt}, {"baseType", bt},
                    {"typeName", typeBox->currentText()}, {"group", QStringLiteral("Manual")}, {"manual", true},
                    {"values", vals}, {"parts", QJsonArray {QStringLiteral("PL %1 x %2 x %3 mm · M%4 · filete %5 mm")
                        .arg(tSpin->value(), 0, 'f', 1).arg(wSpin->value(), 0, 'f', 0).arg(hSpin->value(), 0, 'f', 0)
                        .arg(dbSpin->value(), 0, 'f', 0).arg(wLegSpin->value(), 0, 'f', 1)}}};
    m_manualOptions.append(op);
    showAssembly();
    m_status->setText(QStringLiteral("Operação adicionada: %1 na barra %2").arg(typeBox->currentText()).arg(memberId));
}

void CbfemMainWindow::openAddStiffenerDialog()
{
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    if (members.isEmpty()) {
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Adicionar enrijecedor no apoio"));
    auto *form = new QFormLayout(&dlg);
    auto *posSpin = new QDoubleSpinBox; posSpin->setRange(20.0, 2000.0); posSpin->setValue(200.0); posSpin->setSuffix(QStringLiteral(" mm"));
    auto *tSpin = new QDoubleSpinBox; tSpin->setRange(4.0, 60.0); tSpin->setValue(10.0); tSpin->setSuffix(QStringLiteral(" mm"));
    auto *chSpin = new QDoubleSpinBox; chSpin->setRange(0.0, 80.0); chSpin->setValue(15.0); chSpin->setSuffix(QStringLiteral(" mm"));
    auto *wSpin = new QDoubleSpinBox; wSpin->setRange(3.0, 25.0); wSpin->setValue(6.0); wSpin->setSuffix(QStringLiteral(" mm"));
    auto *bothBox = new QCheckBox(QStringLiteral("Ambos os lados da alma"));
    bothBox->setChecked(true);
    form->addRow(QStringLiteral("Posição ao longo do apoio:"), posSpin);
    form->addRow(QStringLiteral("Espessura:"), tSpin);
    form->addRow(QStringLiteral("Chanfro nos cantos:"), chSpin);
    form->addRow(QStringLiteral("Perna de solda:"), wSpin);
    form->addRow(bothBox);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const int bearingId = members.first().toObject().value(QLatin1String("memberId")).toInt();
    QJsonObject op {{"connectionId", 0}, {"memberId", bearingId}, {"atEnd", false}, {"type", 100}, {"baseType", 100},
                    {"typeName", QStringLiteral("Enrijecedor transversal")}, {"group", QStringLiteral("Manual")}, {"manual", true},
                    {"values", QJsonObject {{"positionX", posSpin->value()}, {"stiffT", tSpin->value()}, {"chamfer", chSpin->value()},
                                            {"weldLeg", wSpin->value()}, {"bothSides", bothBox->isChecked() ? 1.0 : 0.0}}},
                    {"parts", QJsonArray {QStringLiteral("Enrijecedor t = %1 mm em x = %2 mm").arg(tSpin->value(), 0, 'f', 1).arg(posSpin->value(), 0, 'f', 0)}}};
    m_manualOptions.append(op);
    showAssembly();
    m_status->setText(QStringLiteral("Enrijecedor adicionado ao modelo do nó"));
}

void CbfemMainWindow::openAddCopeDialog()
{
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    if (members.isEmpty()) {
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Adicionar recorte de mesa"));
    auto *form = new QFormLayout(&dlg);
    auto *barBox = new QComboBox;
    for (const QJsonValue &mv : members) {
        const QJsonObject m = mv.toObject();
        const int id = m.value(QLatin1String("memberId")).toInt();
        barBox->addItem(QStringLiteral("Barra %1 (%2)").arg(id).arg(m.value(QLatin1String("section")).toString()), id);
    }
    if (barBox->count() > 1) {
        barBox->setCurrentIndex(1);
    }
    auto *sideBox = new QComboBox;
    sideBox->addItem(QStringLiteral("Mesa superior"), true);
    sideBox->addItem(QStringLiteral("Mesa inferior"), false);
    auto *lSpin = new QDoubleSpinBox; lSpin->setRange(10.0, 500.0); lSpin->setValue(80.0); lSpin->setSuffix(QStringLiteral(" mm"));
    auto *dSpin = new QDoubleSpinBox; dSpin->setRange(5.0, 200.0); dSpin->setValue(35.0); dSpin->setSuffix(QStringLiteral(" mm"));
    form->addRow(QStringLiteral("Barra:"), barBox);
    form->addRow(QStringLiteral("Mesa:"), sideBox);
    form->addRow(QStringLiteral("Comprimento:"), lSpin);
    form->addRow(QStringLiteral("Profundidade:"), dSpin);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const int memberId = barBox->currentData().toInt();
    const QJsonObject cope {{"top", sideBox->currentData().toBool()}, {"length", lSpin->value()}, {"depth", dSpin->value()}};
    // Anexa o recorte a uma operacao manual existente da barra ou cria um registro de recorte no source.options escolhido
    bool attached = false;
    for (int i = 0; i < m_manualOptions.size(); ++i) {
        QJsonObject o = m_manualOptions[i].toObject();
        if (o.value(QLatin1String("memberId")).toInt() == memberId) {
            QJsonArray copes = o.value(QLatin1String("copes")).toArray();
            copes.append(cope);
            o.insert(QLatin1String("copes"), copes);
            m_manualOptions[i] = o;
            attached = true;
            break;
        }
    }
    if (!attached && m_chosen.contains(memberId)) {
        QJsonArray opts = m_source.value(QLatin1String("options")).toArray();
        const int idx = m_chosen.value(memberId);
        if (idx >= 0 && idx < opts.size()) {
            QJsonObject o = opts[idx].toObject();
            QJsonArray copes = o.value(QLatin1String("copes")).toArray();
            copes.append(cope);
            o.insert(QLatin1String("copes"), copes);
            opts[idx] = o;
            m_source.insert(QLatin1String("options"), opts);
            attached = true;
        }
    }
    if (attached) {
        showAssembly();
        m_status->setText(QStringLiteral("Recorte aplicado na barra %1").arg(memberId));
    } else {
        m_status->setText(QStringLiteral("⊘ adicione primeiro uma chapa na barra %1 antes do recorte").arg(memberId));
    }
}

void CbfemMainWindow::openEditBoltsDialog()
{
    if (m_chosen.isEmpty() && m_manualOptions.isEmpty()) {
        m_status->setText(QStringLiteral("⊘ nenhuma operação no nó para editar parafusos"));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Editar parafusos do nó"));
    auto *form = new QFormLayout(&dlg);
    auto *dbSpin = new QDoubleSpinBox; dbSpin->setRange(8.0, 48.0); dbSpin->setValue(20.0); dbSpin->setSuffix(QStringLiteral(" mm"));
    auto *fubSpin = new QDoubleSpinBox; fubSpin->setRange(400.0, 1200.0); fubSpin->setValue(800.0); fubSpin->setSuffix(QStringLiteral(" MPa"));
    auto *rowsSpin = new QSpinBox; rowsSpin->setRange(2, 12); rowsSpin->setValue(3);
    auto *colsSpin = new QSpinBox; colsSpin->setRange(1, 6); colsSpin->setValue(2);
    auto *pitchSpin = new QDoubleSpinBox; pitchSpin->setRange(25.0, 300.0); pitchSpin->setValue(70.0); pitchSpin->setSuffix(QStringLiteral(" mm"));
    auto *gaugeSpin = new QDoubleSpinBox; gaugeSpin->setRange(40.0, 400.0); gaugeSpin->setValue(90.0); gaugeSpin->setSuffix(QStringLiteral(" mm"));
    form->addRow(QStringLiteral("Diâmetro (db):"), dbSpin);
    form->addRow(QStringLiteral("Resistência (fub):"), fubSpin);
    form->addRow(QStringLiteral("Linhas:"), rowsSpin);
    form->addRow(QStringLiteral("Colunas:"), colsSpin);
    form->addRow(QStringLiteral("Passo vertical:"), pitchSpin);
    form->addRow(QStringLiteral("Gabarito (gauge):"), gaugeSpin);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const auto applyBolts = [&](QJsonObject &o) {
        QJsonObject v = o.value(QLatin1String("values")).toObject();
        v.insert(QLatin1String("db"), dbSpin->value());
        v.insert(QLatin1String("boltFub"), fubSpin->value());
        v.insert(QLatin1String("rows"), rowsSpin->value());
        v.insert(QLatin1String("cols"), colsSpin->value());
        v.insert(QLatin1String("pitch"), pitchSpin->value());
        v.insert(QLatin1String("gauge"), gaugeSpin->value());
        o.insert(QLatin1String("values"), v);
    };
    QJsonArray opts = m_source.value(QLatin1String("options")).toArray();
    for (const int idx : std::as_const(m_chosen)) {
        if (idx >= 0 && idx < opts.size()) {
            QJsonObject o = opts[idx].toObject();
            applyBolts(o);
            opts[idx] = o;
        }
    }
    m_source.insert(QLatin1String("options"), opts);
    for (int i = 0; i < m_manualOptions.size(); ++i) {
        QJsonObject o = m_manualOptions[i].toObject();
        applyBolts(o);
        m_manualOptions[i] = o;
    }
    showAssembly();
    m_status->setText(QStringLiteral("Parafusos atualizados: M%1 (fub = %2 MPa)").arg(dbSpin->value(), 0, 'f', 0).arg(fubSpin->value(), 0, 'f', 0));
}

void CbfemMainWindow::openEditWeldDialog()
{
    if (m_chosen.isEmpty() && m_manualOptions.isEmpty()) {
        m_status->setText(QStringLiteral("⊘ nenhuma operação no nó para editar soldas"));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Editar soldas do nó"));
    auto *form = new QFormLayout(&dlg);
    auto *legSpin = new QDoubleSpinBox; legSpin->setRange(3.0, 30.0); legSpin->setValue(8.0); legSpin->setSuffix(QStringLiteral(" mm"));
    auto *fwSpin = new QDoubleSpinBox; fwSpin->setRange(300.0, 700.0); fwSpin->setValue(485.0); fwSpin->setSuffix(QStringLiteral(" MPa"));
    form->addRow(QStringLiteral("Perna do filete:"), legSpin);
    form->addRow(QStringLiteral("Resistência do eletrodo (fw):"), fwSpin);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const auto applyWeld = [&](QJsonObject &o) {
        QJsonObject v = o.value(QLatin1String("values")).toObject();
        v.insert(QLatin1String("weldLeg"), legSpin->value());
        v.insert(QLatin1String("weldW"), legSpin->value());
        v.insert(QLatin1String("weldFw"), fwSpin->value());
        o.insert(QLatin1String("values"), v);
    };
    QJsonArray opts = m_source.value(QLatin1String("options")).toArray();
    for (const int idx : std::as_const(m_chosen)) {
        if (idx >= 0 && idx < opts.size()) {
            QJsonObject o = opts[idx].toObject();
            applyWeld(o);
            opts[idx] = o;
        }
    }
    m_source.insert(QLatin1String("options"), opts);
    for (int i = 0; i < m_manualOptions.size(); ++i) {
        QJsonObject o = m_manualOptions[i].toObject();
        applyWeld(o);
        m_manualOptions[i] = o;
    }
    showAssembly();
    m_status->setText(QStringLiteral("Soldas atualizadas: perna %1 mm, fw = %2 MPa").arg(legSpin->value(), 0, 'f', 1).arg(fwSpin->value(), 0, 'f', 0));
}

void CbfemMainWindow::openAddBasePlateDialog()
{
    const QJsonArray members = m_source.value(QLatin1String("members")).toArray();
    if (members.isEmpty()) {
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Adicionar placa de base e chumbadores"));
    auto *form = new QFormLayout(&dlg);
    auto *barBox = new QComboBox;
    for (const QJsonValue &mv : members) {
        const QJsonObject m = mv.toObject();
        const int id = m.value(QLatin1String("memberId")).toInt();
        barBox->addItem(QStringLiteral("Barra %1 (%2)").arg(id).arg(m.value(QLatin1String("section")).toString()), id);
    }
    auto *tSpin = new QDoubleSpinBox; tSpin->setRange(8.0, 100.0); tSpin->setValue(22.0); tSpin->setSuffix(QStringLiteral(" mm"));
    auto *wSpin = new QDoubleSpinBox; wSpin->setRange(150.0, 1500.0); wSpin->setValue(360.0); wSpin->setSuffix(QStringLiteral(" mm"));
    auto *hSpin = new QDoubleSpinBox; hSpin->setRange(150.0, 1500.0); hSpin->setValue(360.0); hSpin->setSuffix(QStringLiteral(" mm"));
    auto *dSpin = new QDoubleSpinBox; dSpin->setRange(12.0, 48.0); dSpin->setValue(20.0); dSpin->setSuffix(QStringLiteral(" mm"));
    auto *fubSpin = new QDoubleSpinBox; fubSpin->setRange(400.0, 1000.0); fubSpin->setValue(500.0); fubSpin->setSuffix(QStringLiteral(" MPa"));
    auto *fjdSpin = new QDoubleSpinBox; fjdSpin->setRange(5.0, 60.0); fjdSpin->setValue(15.0); fjdSpin->setSuffix(QStringLiteral(" MPa"));
    form->addRow(QStringLiteral("Pilar:"), barBox);
    form->addRow(QStringLiteral("Espessura da placa:"), tSpin);
    form->addRow(QStringLiteral("Largura (B):"), wSpin);
    form->addRow(QStringLiteral("Comprimento (N):"), hSpin);
    form->addRow(QStringLiteral("Chumbador (d):"), dSpin);
    form->addRow(QStringLiteral("fub do chumbador:"), fubSpin);
    form->addRow(QStringLiteral("fjd do concreto:"), fjdSpin);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }
    const int memberId = barBox->currentData().toInt();
    QJsonObject op {{"connectionId", 0}, {"memberId", memberId}, {"atEnd", false}, {"type", 4}, {"baseType", 4},
                    {"typeName", QStringLiteral("Placa de base com chumbadores")}, {"group", QStringLiteral("Base")}, {"manual", true},
                    {"values", QJsonObject {{"plateT", tSpin->value()}, {"plateW", wSpin->value()}, {"plateH", hSpin->value()},
                                            {"anchorD", dSpin->value()}, {"anchorFub", fubSpin->value()}, {"fjd", fjdSpin->value()}}},
                    {"parts", QJsonArray {QStringLiteral("Placa %1 x %2 x %3 mm · 4 x Ø%4 mm · fjd = %5 MPa")
                        .arg(tSpin->value(), 0, 'f', 1).arg(wSpin->value(), 0, 'f', 0).arg(hSpin->value(), 0, 'f', 0)
                        .arg(dSpin->value(), 0, 'f', 0).arg(fjdSpin->value(), 0, 'f', 1)}}};
    m_manualOptions.append(op);
    showAssembly();
    m_status->setText(QStringLiteral("Placa de base adicionada na barra %1").arg(memberId));
}

bool CbfemMainWindow::openResultFolder(const QString &folder)
{
    m_resultFolder = folder;
    const bool ok = m_verification->loadFolder(folder);
    showResult(readResultFile(QDir(folder).filePath(QStringLiteral("result.json"))));
    m_report->load(folder, m_rigidity);
    m_map->load(folder);
    const ResultData read = readResultFile(QDir(folder).filePath(QStringLiteral("result.json")));
    showBars(read);
    m_chart->setRigidity(m_rigidity, QStringLiteral("nenhum caso do resultado tem momento aplicado"));
    if (ok) {
        remember(folder, read);
    }
    m_status->setText(ok ? QStringLiteral("Resultado aberto: ") + folder : QStringLiteral("⊘ resultado não lido: ") + folder);
    if (ok) {
        m_tabs->setCurrentIndex(2);
    }
    return ok;
}

void CbfemMainWindow::showResult(const ResultData &result)
{
    showDetails(result);
    m_rigidityTable->setRowCount(0);
    m_rigidity.reset();
    m_rigidityValue->setText(QStringLiteral("Rigidez calculada: ⊘ sem curva momento-rotação"));
    if (!result.valid) {
        m_rigiditySummary->setText(QStringLiteral("Rigidez: ⊘ ") + result.error);
        return;
    }
    for (const CaseData &c : result.cases) {
        if (c.rigidity && (!m_rigidity || c.id == result.governingCase)) {
            m_rigidity = c.rigidity;
        }
    }
    if (!m_rigidity) {
        m_rigiditySummary->setText(QStringLiteral("Rigidez: ⊘ nenhum caso do resultado tem momento aplicado"));
        return;
    }
    const RigidityData &r = *m_rigidity;
    m_rigidityValue->setText(QStringLiteral("Rigidez calculada: Sj,ini = %1 kN·m/rad\nSelo do resultado (resistência): %2\nAtenção: rigidez sem validação contra o livro · não gravada no projeto")
                                 .arg(comma(r.sjIni / 1e6, 1), CbfemVerificationPage::sealText(result)));
    QString text = QStringLiteral("Mj,Rd = %1 kN·m · Sj,ini = %2 kN·m/rad · φCd = %3 mrad · 2/3 Mj,Rd: S = %4 kN·m/rad · MEd = %5 kN·m")
                       .arg(comma(r.mjRd / 1e6, 2), comma(r.sjIni / 1e6, 1), comma(r.phiCd * 1e3, 3), comma(r.secantTwoThirds / 1e6, 1), comma(r.med / 1e6, 2));
    if (r.hasClassification) {
        const QString name = r.className == QStringLiteral("pinned") ? QStringLiteral("rotulada")
                             : r.className == QStringLiteral("rigid") ? QStringLiteral("rígida")
                                                                      : QStringLiteral("semirrígida");
        text += QStringLiteral("\nClassificação: %1 (%2)").arg(name, r.rule);
        if (r.pinnedLimit && r.rigidLimit) {
            text += QStringLiteral(" · Sj,P = %1 · Sj,R = %2 kN·m/rad").arg(comma(*r.pinnedLimit / 1e6, 1), comma(*r.rigidLimit / 1e6, 1));
        }
        if (r.globalStiffness) {
            text += QStringLiteral("\nRigidez para a análise global: %1 kN·m/rad").arg(comma(*r.globalStiffness / 1e6, 1));
        }
        for (const QString &note : r.notes) {
            text += QStringLiteral("\n• ") + note;
        }
    } else {
        text += QStringLiteral("\nClassificação: ⊘ falta informar E Iv/Lv da viga");
    }
    text += QStringLiteral("\nStatus do critério: ") + CbfemVerificationPage::sealText(result);
    m_rigiditySummary->setText(text);
    for (const MomentPoint &p : r.points) {
        const int row = m_rigidityTable->rowCount();
        m_rigidityTable->insertRow(row);
        m_rigidityTable->setItem(row, 0, new QTableWidgetItem(comma(p.moment / 1e6, 3)));
        m_rigidityTable->setItem(row, 1, new QTableWidgetItem(comma(p.rotation * 1e3, 4)));
    }
}

void CbfemMainWindow::showDetails(const ResultData &result)
{
    const auto table = [this](int tab) { return qobject_cast<QTableWidget *>(m_details->widget(tab)); };
    for (int i = 0; i < m_details->count(); ++i) {
        table(i)->setRowCount(0);
    }
    const auto add = [&table](int tab, const QStringList &cells) {
        QTableWidget *t = table(tab);
        const int row = t->rowCount();
        t->insertRow(row);
        for (int column = 0; column < cells.size(); ++column) {
            t->setItem(row, column, new QTableWidgetItem(cells[column]));
        }
    };
    const QString absent = QStringLiteral("⊘");
    const auto percent = [&absent](std::optional<double> v) { return v ? comma(100.0 * *v, 1) + QStringLiteral(" %") : absent; };
    if (result.valid && result.status == QLatin1String("ok")) {
        if (!result.plateItems.empty()) {
            for (const PlateItemData &p : result.plateItems) {
                const bool isGov = result.governing == QStringLiteral("plate:") + p.id;
                const double ratio = std::max(p.strainRatio, p.stressRatio);
                const QString obs = QStringLiteral("σvm = %1 MPa · εpl = %2 %%%3")
                                        .arg(comma(p.maxEquivalentStress, 1), comma(100.0 * p.maxPlasticStrain, 3),
                                             isGov ? QStringLiteral(" · governante") : QString());
                add(0, {p.id, percent(ratio), obs});
            }
        } else if (result.governing.startsWith(QLatin1String("plate:"))) {
            add(0, {result.governing.mid(6), percent(result.utilization), QStringLiteral("chapa governante, caso ") + result.governingCase});
        }
        for (const CaseData &c : result.cases) {
            for (const BoltData &b : c.bolts) {
                add(1, {c.id, QStringLiteral("%1 #%2").arg(b.group).arg(b.position), comma(b.force / 1.0e3, 1), percent(b.ratio)});
            }
        }
        for (std::size_t i = 0; i < result.weldIds.size(); ++i) {
            const double wRatio = (i < result.welds.size() && result.welds[i].stressRatio > 0.0)
                                      ? result.welds[i].stressRatio
                                      : (result.strainLimit > 0.0 ? result.weldStrains[i] / result.strainLimit : -1.0);
            add(2, {result.weldIds[i], comma(result.weldStrains[i], 5),
                    wRatio >= 0.0 ? percent(wRatio) : absent});
        }
        if (result.concrete && result.concrete->bearingRatio > 0.0) {
            add(3, {QStringLiteral("Bloco de concreto: σmédia = %1 MPa · pico = %2 MPa · aproveitamento = %3")
                        .arg(comma(result.concrete->maxStress, 2), comma(result.concrete->peakStress, 2),
                             percent(result.concrete->bearingRatio))});
        }
    }
    if (table(0)->rowCount() == 0) {
        add(0, {absent + QStringLiteral(" o result.json não traz aproveitamento por chapa (só da governante)")});
    }
    if (table(1)->rowCount() == 0) {
        add(1, {absent + QStringLiteral(" sem parafusos no resultado")});
    }
    if (table(2)->rowCount() == 0) {
        add(2, {absent + QStringLiteral(" sem soldas no resultado")});
    }
    if (table(3)->rowCount() == 0) {
        add(3, {absent + QStringLiteral(" sem bloco de concreto no resultado; ver contato aço-aço nos campos 3D")});
    }
}

bool CbfemMainWindow::exportRigidityCsv(const QString &path) const
{
    if (!m_rigidity || m_rigidity->points.empty()) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }
    // padrao: ';' entre colunas e virgula decimal (o Excel em portugues le sem ajuste); opcao: ponto decimal e ',' entre colunas
    const QCheckBox *option = findChild<QCheckBox *>(QStringLiteral("csvPointOption"));
    const bool point = option && option->isChecked();
    const QChar column = point ? QLatin1Char(',') : QLatin1Char(';');
    const auto number = [point](double value) {
        const QString text = QString::number(value, 'g', 12);
        return point ? text : QString(text).replace('.', ',');
    };
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);   // UTF-8 com BOM
    out << "momento_Nmm" << column << "rotacao_rad\n";
    for (const MomentPoint &p : m_rigidity->points) {
        out << number(p.moment) << column << number(p.rotation) << '\n';
    }
    return true;
}

namespace {

/// Origem de um modelo vindo do Structura: ligacoes, barras, esforcos e o que falta informar.
QString describeSource(const QJsonObject &source)
{
    if (source.isEmpty()) {
        return {};
    }
    QStringList lines {QStringLiteral("Origem: nó %1 do projeto").arg(source.value(QLatin1String("nodeId")).toInt())};
    for (const QJsonValue &v : source.value(QLatin1String("connections")).toArray()) {
        const QJsonObject c = v.toObject();
        lines << QStringLiteral("ligação %1 (%2), barra %3").arg(c["id"].toInt()).arg(c["typeName"].toString()).arg(c["memberId"].toInt());
    }
    for (const QJsonValue &v : source.value(QLatin1String("members")).toArray()) {
        const QJsonObject m = v.toObject();
        lines << QStringLiteral("barra %1, ponta %2: %3, %4").arg(m["memberId"].toInt()).arg(m["end"].toString(), m["section"].toString(), m["material"].toString());
    }
    for (const QJsonValue &v : source.value(QLatin1String("loadCases")).toArray()) {
        const QJsonObject load = v.toObject();
        for (const QJsonValue &e : load["members"].toArray()) {
            const QJsonObject m = e.toObject();
            QString line = QStringLiteral("%1, barra %2:").arg(load["combination"].toString()).arg(m["memberId"].toInt());
            for (const char *key : {"N", "Vy", "Vz", "T", "My", "Mz"}) {
                line += QStringLiteral(" %1=%2").arg(QLatin1String(key), QString::number(m[QLatin1String(key)].toDouble(), 'g', 12));
            }
            lines << line;
        }
    }
    for (const QJsonValue &v : source.value(QLatin1String("missing")).toArray()) {
        lines << QStringLiteral("falta informar: ") + v.toString();
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace

bool CbfemMainWindow::openModel(const QString &path)
{
    QFile file(path);
    QJsonParseError error;
    const QJsonDocument doc = file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll(), &error) : QJsonDocument();
    if (!doc.isObject() || doc.object().value(QLatin1String("schema")).toString() != QLatin1String("structura.cbfem.input")) {
        m_modelInfo->setText(QStringLiteral("⊘ modelo não lido: ") + path);
        return false;
    }
    const QJsonObject o = doc.object();
    m_modelPath = path;
    m_modelInfo->setText(QStringLiteral("Modelo: %1 · versão %2 · tipologia %3 · origem %4").arg(QFileInfo(path).fileName()).arg(o.value(QLatin1String("version")).toInt())
                             .arg(o.value(QLatin1String("typology")).toString(QStringLiteral("custom")), o.value(QLatin1String("origin")).toObject().value(QLatin1String("kind")).toString(QStringLiteral("new"))));
    m_calculate->setEnabled(!readOnly());
    m_dxf->setEnabled(true);   // nao calcula nada: vale tambem em somente leitura
    m_modelPage->showModel(o);
    const QJsonObject source = o.value(QLatin1String("source")).toObject();
    if (source.isEmpty() && !m_keepNode && !m_source.isEmpty()) {   // outro modelo: o no anterior sai da tela
        clearNode();
    }
    if (!source.isEmpty()) {
        m_source = source;
        m_sourcePath = path;
        m_sourceText = describeSource(source);
        m_calculate->setEnabled(false);   // sem modelo gerado ainda; showNode() libera se gerar automaticamente
        m_calculate->setToolTip(QStringLiteral("gere o modelo da ligação (painel Propriedades) antes de calcular"));
        showNode();
        m_modelInfo->setToolTip(m_sourceText);
        m_tabs->setCurrentIndex(1);
        return true;
    }
    m_calculate->setToolTip(readOnly() ? m_license.readOnlyReason() : QString());
    return true;
}

QJsonObject CbfemMainWindow::hostModel() const
{
    QFile in(m_modelPath);
    QJsonObject model = !m_modelPath.isEmpty() && in.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(in.readAll()).object() : QJsonObject();
    model.remove(QLatin1String("source"));   // dados do Structura: o host recusa campo desconhecido
    return model;
}

bool CbfemMainWindow::exportPlateDxf(const QString &path) const
{
    QFile in(m_modelPath);
    if (m_modelPath.isEmpty() || !in.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QString dxf = buildPlateDxf(QJsonDocument::fromJson(in.readAll()).object());
    QFile out(path);
    return !dxf.isEmpty() && out.open(QIODevice::WriteOnly | QIODevice::Truncate) && out.write(dxf.toLatin1()) == dxf.size();
}

QString CbfemMainWindow::settingsFile()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/cbfem.ini");
}

bool CbfemMainWindow::calculate()
{
    if (readOnly() || m_modelPath.isEmpty()) {
        return false;
    }
    QJsonObject model = hostModel();
    if (model.isEmpty()) {
        return false;
    }
    QJsonObject limits = model.value(QLatin1String("limits")).toObject();
    if (!limits.contains(QLatin1String("memoryMB"))) {
        limits.insert(QLatin1String("memoryMB"), 2048);
    }
    if (m_timeoutSeconds > 0 && !limits.contains(QLatin1String("timeSeconds"))) {
        limits.insert(QLatin1String("timeSeconds"), m_timeoutSeconds);
    }
    if (m_maxSteps > 0 && !limits.contains(QLatin1String("maxSteps"))) {
        limits.insert(QLatin1String("maxSteps"), m_maxSteps);
    }
    model.insert(QLatin1String("limits"), limits);
    const QString job = m_modelPath + QStringLiteral(".job");
    QDir().mkpath(job);
    QFile out(job + QStringLiteral("/input.json"));
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QJsonDocument(model).toJson(QJsonDocument::Compact)) < 0) {
        m_status->setText(QStringLiteral("⊘ não foi possível preparar a pasta do cálculo"));
        return false;
    }
    out.close();
    m_resultFolder = job;
    if (!m_runner->start(m_hostExecutable, job, m_license.requiresEntitlement(), m_license.hostInput(), m_timeoutSeconds > 0 ? (m_timeoutSeconds + 30) * 1000 : 0)) {
        m_status->setText(HostRunner::outcomeText(HostRunner::Outcome::StartFailed));
        return false;
    }
    const int nPlates = model.value(QLatin1String("plates")).toArray().size();
    const int nBolts = model.value(QLatin1String("boltGroups")).toArray().size();
    const int nWelds = model.value(QLatin1String("welds")).toArray().size();
    m_progress->reset(QStringLiteral("Iniciando cbfem_host (%1 chapa(s), %2 grupo(s) de parafusos, %3 solda(s))…")
                          .arg(nPlates)
                          .arg(nBolts)
                          .arg(nWelds));
    m_progress->show();
    return true;
}

void CbfemMainWindow::onHostFinished(HostRunner::Outcome outcome, int)
{
    m_progress->hide();
    if (outcome == HostRunner::Outcome::NotLicensed) {
        m_license.revoke(QStringLiteral("o módulo recusou o token de direito"));
        m_banner->setText(QStringLiteral("Modo somente leitura: ") + m_license.readOnlyReason());
        m_banner->setVisible(true);
        m_calculate->setEnabled(false);
    }
    if (outcome == HostRunner::Outcome::Done) {
        openResultFolder(m_resultFolder);
        return;
    }
    // sem result.json desta execucao: o motivo vem do processo (cancelado, tempo esgotado, entrada invalida...)
    m_status->setText(QStringLiteral("Cálculo não concluído: ") + HostRunner::outcomeText(outcome));
}

void CbfemMainWindow::showField(const QString &arrayName, double deformationScale)
{
    if (!m_map->show(arrayName, deformationScale)) {
        m_status->setText(QStringLiteral("⊘ mapa indisponível: ") + (FieldMapView::available() ? QStringLiteral("nenhum resultado com este campo") : QStringLiteral("build sem VTK")));
        return;
    }
    m_tabs->setCurrentIndex(2);
}

} // namespace Structura::Cbfem
