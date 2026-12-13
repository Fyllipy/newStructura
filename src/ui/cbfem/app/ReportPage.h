#pragma once
// Tela Relatorio (Adendo 11, C2-d): previa do memorial.html da pasta de resultados e exportacao em PDF pelo Qt
// (QTextDocument + QPdfWriter; sem biblioteca nova). O memorial e gerado pelo cbfem_memorial, em processo separado.
#include "CbfemResult.h"

#include <QPushButton>
#include <QTextBrowser>
#include <QWidget>

#include <optional>

namespace Structura::Cbfem {

class ReportPage final : public QWidget
{
    Q_OBJECT
public:
    explicit ReportPage(QWidget *parent = nullptr);

    void setMemorialExecutable(const QString &path) { m_executable = path; }
    /// Le <folder>/memorial.html (gerando-o com o cbfem_memorial se faltar). Falso, com o motivo na previa, se nao houver.
    bool load(const QString &folder, const std::optional<RigidityData> &rigidity);
    /// PDF A4 do que esta na previa. Falso se nao ha memorial ou nao der para gravar.
    bool exportPdf(const QString &path) const;

    [[nodiscard]] QTextBrowser *preview() const { return m_preview; }
    [[nodiscard]] QPushButton *pdfButton() const { return m_pdf; }

private:
    QTextBrowser *m_preview;
    QPushButton *m_pdf;
    QString m_executable;
};

} // namespace Structura::Cbfem
