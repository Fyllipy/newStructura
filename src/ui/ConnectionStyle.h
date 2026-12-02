#pragma once

// U0 (Fase 3, Bloco 2) — estilo visual compartilhado para todas as telas do modulo de ligacoes (Proposta C), derivado de _shared/proto.css (somente leitura):
//   --blue: #0d7fb9; --blue-dk: #0a6a9b; --bg: #f2f5fa; --line: #cbd4e2; --line-lt: #e3e8f0; --txt: #1b2430; --mut: #5b6777; --sel: #dcecf7.
// Aplicado ao gerenciador, a ficha e as telas do no (02_no) e de tipologia (03_tipologia), sem alterar textos nem numeros.

#include "app/services/ConnectionStateService.h"

#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QStyle>
#include <QWidget>

namespace Structura::UI::ConnectionStyle {

inline QString sharedStyleSheet()
{
    return QStringLiteral(
        "QTableWidget, QTreeWidget { font-size:9pt; background:#ffffff; gridline-color:#e3e8f0; border:1px solid #cbd4e2; color:#1b2430; }"
        "QHeaderView::section { font-size:9pt; background:#eef2f8; color:#1b2430; font-weight:600; border:1px solid #e3e8f0; }"
        "QTableWidget::item:selected, QTreeWidget::item:selected { background:#dcecf7; color:#1b2430; }"
        "QTableWidget::item:selected:!active, QTreeWidget::item:selected:!active { background:#dcecf7; color:#1b2430; }"
        "QListWidget#savedFilters { background:#f2f5fa; border:1px solid #cbd4e2; color:#1b2430; }"
        "QListWidget#savedFilters::item:selected { background:#dcecf7; color:#1b2430; font-weight:600; }"
        "QTabWidget::pane { border-top:1px solid #cbd4e2; background:#ffffff; }"
        "QWidget#historyPage QPushButton { padding:3px 10px; }"
        "QPushButton[primary=\"true\"] { background:#0d7fb9; color:#ffffff; border:1px solid #0d7fb9; border-radius:4px; font-weight:600; padding:3px 10px; }"
        "QPushButton[primary=\"true\"]:hover { background:#0a6a9b; border-color:#0a6a9b; }"
        "QPushButton:disabled, QPushButton[primary=\"true\"]:disabled { background:#d5dbe2; color:#7b8794; border:1px dashed #9aa5b1; border-radius:4px; padding:2px 6px; }"
        "QLabel[sectionHeader=\"true\"] { font-weight:700; font-size:10pt; color:#0a6a9b; border-bottom:1px solid #cbd4e2; padding-bottom:1px; }"
        "QLabel[panelHeader=\"true\"] { background:#0d7fb9; color:#ffffff; font-weight:700; padding:4px 8px; }"
        "QFrame[card=\"true\"], QWidget[card=\"true\"] { background:#ffffff; border:1px solid #cbd4e2; border-radius:3px; }");
}

inline QString chipStyleSheet(Structura::App::Services::ConnectionStateService::VisualState visual)
{
    const QString color = Structura::App::Services::ConnectionStateService::visualColorHex(visual);
    return QStringLiteral("QLabel { background:%1; color:#ffffff; border:1px solid %1; border-radius:11px; padding:2px 10px; font-weight:700; }").arg(color);
}

inline void markPrimaryButton(QPushButton *button)
{
    if (!button) {
        return;
    }
    button->setProperty("primary", true);
    if (button->style()) {
        button->style()->unpolish(button);
        button->style()->polish(button);
    }
}

inline void markSectionHeader(QLabel *label)
{
    if (!label) {
        return;
    }
    label->setProperty("sectionHeader", true);
}

inline void markCard(QWidget *widget)
{
    if (!widget) {
        return;
    }
    widget->setProperty("card", true);
}

} // namespace Structura::UI::ConnectionStyle
