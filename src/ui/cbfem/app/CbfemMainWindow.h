#pragma once
// Janela propria do CBFEM (Adendo 10, 2.2): abas Inicio, Modelo, Verificacao e Rigidez; o calculo roda no cbfem_host (processo separado).
// Identidade do Structura: azul #0d7fb9 / #0a6a9b, fundo #f2f5fa, cores de aproveitamento de DesignColors.h.
#include "AppArgs.h"
#include "CbfemVerificationPage.h"
#include "FieldMapView.h"
#include "HostRunner.h"
#include "LicenseGate.h"
#include "ModelPage.h"
#include "NodeView.h"
#include "ReportPage.h"

#include <QMap>
#include <QComboBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QToolButton>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>

namespace Structura::Cbfem {

/// Janela de progresso do calculo: porcentagem, etapa atual, registro detalhado e Cancelar (encerra o host na hora).
class ProgressDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit ProgressDialog(QWidget *parent = nullptr);
    void reset(const QString &initialDetail = {});
    void setProgress(int step, double loadFactor);
    void updateStatus(int percent, const QString &stage, const QString &detail);
    [[nodiscard]] QPushButton *cancelButton() const { return m_cancel; }
    [[nodiscard]] QString text() const { return m_text->text(); }
    [[nodiscard]] int percent() const { return m_bar->value(); }
    [[nodiscard]] QString details() const { return m_log->toPlainText(); }

private:
    void refreshElapsed();

    QLabel *m_text;
    QLabel *m_percentLabel;
    QLabel *m_elapsedLabel;
    QProgressBar *m_bar;
    QPlainTextEdit *m_log;
    QPushButton *m_cancel;
    QElapsedTimer m_elapsed;
    QTimer *m_clock;
};

class CbfemMainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    CbfemMainWindow(const AppArgs &args, const LicenseGate &license, QWidget *parent = nullptr);

    /// Abre uma pasta com result.json (e .vtu). Falso se nao puder ser lido.
    bool openResultFolder(const QString &folder);
    /// Abre um .cbfem.json (entrada v3). So guarda o caminho e mostra o resumo; o calculo e o botao Calcular.
    bool openModel(const QString &path);
    void setHostExecutable(const QString &path) { m_hostExecutable = path; }
    void setCalculationLimits(int timeoutSeconds, int maxSteps) { m_timeoutSeconds = timeoutSeconds; m_maxSteps = maxSteps; }
    /// Roda o host sobre o modelo aberto (so com direito de uso).
    bool calculate();
    /// Arquivo .ini das configuracoes do app (pasta de configuracao do usuario)
    [[nodiscard]] static QString settingsFile();
    bool exportRigidityCsv(const QString &path) const;
    /// DXF das chapas do modelo aberto. Falso sem modelo, sem chapa desenhavel ou se nao der para gravar.
    bool exportPlateDxf(const QString &path) const;

    [[nodiscard]] QTabWidget *tabs() const { return m_tabs; }
    [[nodiscard]] CbfemVerificationPage *verification() const { return m_verification; }
    [[nodiscard]] QTabWidget *detailTabs() const { return m_details; }
    [[nodiscard]] QTableWidget *rigidityTable() const { return m_rigidityTable; }
    [[nodiscard]] QPushButton *calculateButton() const { return m_calculate; }
    [[nodiscard]] QToolButton *dxfButton() const { return m_dxf; }
    [[nodiscard]] ReportPage *report() const { return m_report; }
    [[nodiscard]] ModelPage *modelPage() const { return m_modelPage; }
    [[nodiscard]] QLabel *banner() const { return m_banner; }
    [[nodiscard]] QLabel *rigiditySummary() const { return m_rigiditySummary; }
    [[nodiscard]] QLabel *statusLine() const { return m_status; }
    [[nodiscard]] HostRunner *runner() const { return m_runner; }
    [[nodiscard]] ProgressDialog *progressDialog() const { return m_progress; }
    [[nodiscard]] QList<QToolButton *> fieldButtons() const { return m_fieldButtons; }
    [[nodiscard]] QString modelPath() const { return m_modelPath; }
    [[nodiscard]] bool readOnly() const { return !m_license.canCalculate(); }
    [[nodiscard]] FieldMapView *fieldMap() const { return m_map; }
    [[nodiscard]] NodeView *nodeView() const { return m_nodeView; }
    [[nodiscard]] QTreeWidget *modelTree() const { return m_tree; }
    [[nodiscard]] QTableWidget *forcesTable() const { return m_forces; }
    [[nodiscard]] QString headerText() const { return m_header ? m_header->text() : QString(); }
    /// Texto da origem (modelo vindo do Structura) e o modelo como vai para o host (sem o bloco `source`).
    [[nodiscard]] QString sourceText() const { return m_sourceText; }
    [[nodiscard]] QJsonObject hostModel() const;

private:
    void buildHome();
    void buildModel();
    void buildVerification();
    void buildRigidity();
    void buildReport();
    void showNode();
public:
    /// Galeria das tipologias do no (catalogada por tipo, a do projeto primeiro), filtro por categoria e ligacao em branco.
    [[nodiscard]] QListWidget *gallery() const { return m_gallery; }
    [[nodiscard]] QListWidget *galleryCategories() const { return m_galleryCategories; }
    [[nodiscard]] QPushButton *blankNodeButton() const { return m_blankNodeButton; }
    void filterGalleryByCategory(const QString &category);
    void chooseTypology(int index);   ///< troca a ligacao da barra dessa opcao; as das outras barras ficam
    void chooseBlankNode();           ///< abre o no em branco, mostrando apenas as barras que chegam ao no
private:
    void autoGenerateWholeNode();
    void updateNodeViewLoads();
    void updateOperationButtons();
    void onBearingMemberChanged();
    void openAddPlateDialog();
    void openAddStiffenerDialog();
    void openAddCopeDialog();
    void openEditBoltsDialog();
    void openEditWeldDialog();
    void openAddBasePlateDialog();
    void clearNode();
    void showBars(const ResultData &result);
    void showRecent();
    void remember(const QString &folder, const ResultData &result);
    void showResult(const ResultData &result);
    void showDetails(const ResultData &result);
    void showField(const QString &arrayName, double deformationScale);
    void onHostFinished(HostRunner::Outcome outcome, int exitCode);

    AppArgs m_args;
    LicenseGate m_license;
    QTabWidget *m_tabs {nullptr}, *m_details {nullptr};
    QLabel *m_banner {nullptr}, *m_status {nullptr}, *m_modelInfo {nullptr}, *m_rigiditySummary {nullptr}, *m_rigidityValue {nullptr};
    QPushButton *m_calculate {nullptr};
    QToolButton *m_dxf {nullptr};
    CbfemVerificationPage *m_verification {nullptr};
    QTableWidget *m_rigidityTable {nullptr};
    QList<QToolButton *> m_fieldButtons;
    HostRunner *m_runner {nullptr};
    ReportPage *m_report {nullptr};
    ModelPage *m_modelPage {nullptr};
    FieldMapView *m_map {nullptr};
    QString m_sourceText;
    NodeView *m_nodeView {nullptr};
    QTreeWidget *m_tree {nullptr};
    QTableWidget *m_forces {nullptr};
    QLabel *m_header {nullptr};
    ProgressDialog *m_progress {nullptr};
    struct Bar {
        QString name;
        QLabel *label;
        QProgressBar *bar;
    };
    QList<Bar> m_bars;
    QJsonObject m_source;
    QString m_sourcePath;
    bool m_keepNode {false};
    bool m_autoGenerating {false};
    QDialog *m_galleryDialog {nullptr};
    QListWidget *m_galleryCategories {nullptr};
    QListWidget *m_gallery {nullptr};
    QPushButton *m_blankNodeButton {nullptr};
    QToolButton *m_blankRibbonButton {nullptr};
    QList<QToolButton *> m_opButtons;
    QMap<int, int> m_chosen;   ///< por barra: indice da opcao em source.options (o no inteiro)
    QJsonArray m_manualOptions; ///< operacoes adicionadas ou editadas manualmente na tela
    void showAssembly();
    QToolButton *m_typologyButton {nullptr};
    NodeView *m_homeView {nullptr};
    QLabel *m_homeNode {nullptr};
    QTableWidget *m_homeConnections {nullptr}, *m_recent {nullptr};
    QPushButton *m_openConnection {nullptr}, *m_openNode {nullptr};
    QComboBox *m_combination {nullptr};
    QComboBox *m_bearingCombo {nullptr};
    QTreeWidgetItem *m_modelOperation {nullptr};
    CbfemMomentRotationWidget *m_chart {nullptr};
    QString m_modelPath, m_resultFolder, m_hostExecutable;
    std::optional<RigidityData> m_rigidity;
    int m_timeoutSeconds {1800}, m_maxSteps {0};
};

} // namespace Structura::Cbfem
