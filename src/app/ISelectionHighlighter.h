#pragma once

#include <QSet>
#include <QUuid>

namespace Structura::App {

/// Porta minima do destaque de barras no modelo: so o que o dialogo "Nova ligacao" precisa. Implementada pelo SceneController (VTK) e por um duplo nos testes.
class ISelectionHighlighter
{
public:
    virtual ~ISelectionHighlighter() = default;
    virtual void setSelectedBars(const QSet<QUuid> &barIds) = 0;
};

} // namespace Structura::App
