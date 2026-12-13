#include "CbfemVerificationPage.h"

#include "ui/DesignColors.h"

#include <QDir>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace Structura::Cbfem {

namespace {

QString percent(double ratio) { return QString::number(100.0 * ratio, 'f', 1).replace('.', ',') + QStringLiteral(" %"); }

void addRow(QTableWidget *table, const QString &component, std::optional<double> utilization, const QString &note)
{
    const int row = table->rowCount();
    table->insertRow(row);
    table->setItem(row, 0, new QTableWidgetItem(component));
    auto *use = new QTableWidgetItem(utilization ? percent(*utilization) : CbfemVerificationPage::absent());
    if (utilization) {
        use->setForeground(Structura::UI::designEtaColor(*utilization));   // cores 0,7 / 0,9 / 1,0 de DesignColors.h
    }
    table->setItem(row, 1, use);
    table->setItem(row, 2, new QTableWidgetItem(note));
}

} // namespace

CbfemVerificationPage::CbfemVerificationPage(QWidget *parent) : QWidget(parent)
{
    setStyleSheet(QStringLiteral("CbfemVerificationPage{background:#f2f5fa;} QLabel{color:#1b2430;}"));
    auto *layout = new QVBoxLayout(this);
    m_headline = new QLabel(QStringLiteral("Verificação"));
    m_headline->setStyleSheet(QStringLiteral("font-weight:700;color:#0a6a9b;"));
    m_badge = new QLabel;
    m_vtu = new QLabel;
    m_table = new QTableWidget(0, 3);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Componente"), QStringLiteral("Aproveitamento"), QStringLiteral("Observação")});
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_assumptions = new QPlainTextEdit;
    m_assumptions->setReadOnly(true);
    m_assumptions->setMaximumHeight(110);
    m_curve = new CbfemMomentRotationWidget;
    layout->addWidget(m_headline);
    layout->addWidget(m_badge);
    layout->addWidget(m_table);
    layout->addWidget(m_vtu);
    layout->addWidget(m_curve);
    layout->addWidget(m_assumptions);
}

bool CbfemVerificationPage::loadFolder(const QString &folder)
{
    const ResultData result = readResultFile(QDir(folder).filePath(QStringLiteral("result.json")));
    VtuSummary vtu;
    const QStringList vtus = QDir(folder).entryList({QStringLiteral("*.vtu")}, QDir::Files, QDir::Name);
    if (vtus.isEmpty()) {
        vtu.error = QStringLiteral("nenhum arquivo .vtu na pasta");
    } else {
        vtu = readVtuSummary(QDir(folder).filePath(vtus.first()));
    }
    setData(result, vtu);
    return result.valid;
}

QString CbfemVerificationPage::sealText(const ResultData &r)
{
    if (!r.hasReference) {
        return r.indicative ? QStringLiteral("INDICATIVO") : QStringLiteral("validado contra cálculo manual");
    }
    if (r.referenceStatus == QLatin1String("validated")) {
        return QStringLiteral("validado contra cálculo manual (caso %1)").arg(r.referenceCaseId);
    }
    if (r.referenceStatus == QLatin1String("attention")) {
        const QString sign = r.referenceDifferencePercent >= 0.0 ? QStringLiteral("+") : QString();
        return QStringLiteral("ATENÇÃO (caso %1, diferença %2%3 %)").arg(r.referenceCaseId, sign, QString::number(r.referenceDifferencePercent, 'f', 1).replace('.', ','));
    }
    if (!r.referenceInDomain && !r.referenceCaseId.isEmpty()) {
        return QStringLiteral("INDICATIVO (fora do domínio de validação)");
    }
    return QStringLiteral("INDICATIVO (%1)").arg(r.referenceReason.isEmpty() ? QStringLiteral("sem caso de referência") : r.referenceReason);
}

QString CbfemVerificationPage::failureText(const ResultData &r)
{
    if (r.failureCode == QLatin1String("timeout")) {
        return QStringLiteral("tempo esgotado: o cálculo foi interrompido pelo limite de tempo");
    }
    if (r.failureCode == QLatin1String("maxSteps")) {
        return QStringLiteral("máximo de passos atingido: o cálculo foi interrompido pelo limite de passos");
    }
    if (r.failureCode == QLatin1String("noConvergence")) {
        return QStringLiteral("não convergiu: ") + r.failure;
    }
    if (r.failureCode == QLatin1String("cancelled")) {
        return QStringLiteral("cancelado: ") + r.failure;
    }
    return r.failure;
}

void CbfemVerificationPage::setData(const ResultData &result, const VtuSummary &vtu)
{
    m_table->setRowCount(0);
    m_assumptions->clear();
    if (!result.valid) {
        m_headline->setText(QStringLiteral("Verificação · resultado não lido"));
        m_badge->setText(QStringLiteral("⊘ ") + result.error);
        m_vtu->setText(QStringLiteral("Campos (VTU): ") + absent());
        m_curve->setRigidity(std::nullopt, result.error);
        return;
    }
    m_headline->setText(QStringLiteral("Verificação · ") + (result.status == QLatin1String("ok") ? QStringLiteral("resultado") : result.status));
    // INDICATIVO enquanto o resultado disser (a tipologia validada contra calculo manual ainda nao e informada pelo host)
    m_badge->setText(QStringLiteral("Status do critério: ") + sealText(result));
    if (result.status == QLatin1String("failed")) {
        addRow(m_table, QStringLiteral("Análise"), std::nullopt, QStringLiteral("FALHOU: ") + failureText(result));
    } else if (result.status == QLatin1String("unverifiable")) {
        for (const QString &u : result.unverifiable) {
            addRow(m_table, QStringLiteral("Não verificável"), std::nullopt, u);
        }
    } else {
        addRow(m_table, QStringLiteral("Governa: ") + (result.governing.isEmpty() ? absent() : result.governing), result.utilization,
               QStringLiteral("caso ") + (result.governingCase.isEmpty() ? absent() : result.governingCase));
        for (const CaseData &c : result.cases) {
            addRow(m_table, QStringLiteral("Caso ") + c.id, c.utilization, QStringLiteral("governa ") + c.governing);
            for (const BoltData &b : c.bolts) {
                addRow(m_table, QStringLiteral("  Parafuso %1 #%2").arg(b.group).arg(b.position), b.ratio, QStringLiteral("força %1 kN").arg(b.force / 1.0e3, 0, 'f', 1).replace('.', ','));
            }
        }
        for (std::size_t i = 0; i < result.weldIds.size(); ++i) {
            addRow(m_table, QStringLiteral("Solda ") + result.weldIds[i], result.strainLimit > 0.0 ? std::optional<double>(result.weldStrains[i] / result.strainLimit) : std::nullopt,
                   QStringLiteral("ε pl máx. %1").arg(result.weldStrains[i], 0, 'g', 3).replace('.', ','));
        }
    }
    m_vtu->setText(vtu.valid ? QStringLiteral("Campos (VTU): %1 pontos, %2 células; pontos: %3; células: %4")
                                   .arg(vtu.points).arg(vtu.cells).arg(vtu.pointArrays.join(QStringLiteral(", ")), vtu.cellArrays.join(QStringLiteral(", ")))
                             : QStringLiteral("Campos (VTU): ⊘ ") + vtu.error);
    QString details = QStringLiteral("Variante: %1 / %2 / limite %3 %\n").arg(result.thicknessRule, result.strainMeasure).arg(100.0 * result.strainLimit, 0, 'g', 3);
    details += result.assumptions.join(QLatin1Char('\n'));
    if (!result.warnings.isEmpty()) {
        details += QStringLiteral("\nAvisos: ") + result.warnings.join(QStringLiteral("; "));
    }
    m_assumptions->setPlainText(details);
    // curva M-phi do caso governante (ou do primeiro com rigidez)
    std::optional<RigidityData> rigidity;
    for (const CaseData &c : result.cases) {
        if (c.rigidity && (rigidity == std::nullopt || c.id == result.governingCase)) {
            rigidity = c.rigidity;
        }
    }
    m_curve->setRigidity(rigidity, QStringLiteral("nenhum caso do resultado tem momento aplicado"));
}

} // namespace Structura::Cbfem
