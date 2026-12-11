#pragma once

// Tela de Verificacao do CBFEM em MODO LEITURA (INTERFACE_ESPEC.md): le result.json e .vtu existentes e mostra o que o contrato traz.
// Nada e calculado aqui; dado ausente aparece como "⊘ falta informar", nunca como zero.

#include "CbfemMomentRotationWidget.h"
#include "CbfemResult.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QWidget>

namespace Structura::Cbfem {

class CbfemVerificationPage final : public QWidget
{
public:
    explicit CbfemVerificationPage(QWidget *parent = nullptr);

    /// Pasta com `result.json` e, opcionalmente, um `*.vtu`. Devolve falso (e mostra o motivo) se o resultado nao puder ser lido.
    bool loadFolder(const QString &folder);
    void setData(const ResultData &result, const VtuSummary &vtu);

    [[nodiscard]] QTableWidget *table() const { return m_table; }
    [[nodiscard]] QString headline() const { return m_headline->text(); }
    [[nodiscard]] QString statusBadge() const { return m_badge->text(); }
    [[nodiscard]] QString vtuLine() const { return m_vtu->text(); }
    [[nodiscard]] QString assumptionsText() const { return m_assumptions->toPlainText(); }
    [[nodiscard]] CbfemMomentRotationWidget *curve() const { return m_curve; }

    static QString absent() { return QStringLiteral("⊘ falta informar"); }

private:
    QLabel *m_headline, *m_badge, *m_vtu;
    QTableWidget *m_table;
    QPlainTextEdit *m_assumptions;
    CbfemMomentRotationWidget *m_curve;
};

} // namespace Structura::Cbfem
