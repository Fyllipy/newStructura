#pragma once

// C5 — MARCAS das ligacoes sobre o 3D: um selo por ligacao com SIMBOLO (alem da cor), legivel em zoom normal. Dica ao passar o mouse (ligacao, resistencia, requerido, causa);
// clique seleciona a ligacao no gerenciador; duplo clique abre a ficha. Mostrar/ocultar e "so um estado" (filtro). Qt puro: a posicao em tela vem de um projetor injetado.

#include "app/services/ConnectionStateService.h"

#include <QHash>
#include <QPointF>
#include <QVector>
#include <QVector3D>
#include <QWidget>

#include <functional>
#include <optional>

class QLabel;

namespace Structura::UI {

class ConnectionMarks final : public QObject
{
    Q_OBJECT

public:
    struct Mark {
        int connectionId {0};
        QVector3D world;                                   ///< ponto da ligacao no modelo
        QString title;                                     ///< "Ligacao 3 — Chapa de extremidade (no 10, viga 14)"
        Structura::App::Services::ConnectionState state;   ///< estado C0 (simbolo, cor, palavra, causa)
        bool mechanicalValidated {true};                   ///< falso: a dica nao mostra o comportamento requerido (rigidez/classe) desta ligacao
    };
    using Projector = std::function<std::optional<QPointF>(const QVector3D &world)>;   ///< ponto em coordenadas do widget pai; vazio = fora da tela

    explicit ConnectionMarks(QWidget *parent);

    void setMarks(const QVector<Mark> &marks);
    void reposition(const Projector &projector);
    void setShown(bool shown);                             ///< mostrar/ocultar todas
    [[nodiscard]] bool shown() const { return m_shown; }
    /// "Mostrar so um estado": vazio = todos.
    void setOnlyState(std::optional<Structura::App::Services::ConnectionStateService::VisualState> only);
    /// Mostra so as ligacoes dadas (filtro do gerenciador); `active` falso = todas.
    void setVisibleIds(const QSet<int> &ids, bool active);

    [[nodiscard]] int markCount() const { return m_badges.size(); }
    [[nodiscard]] int visibleCount() const;
    [[nodiscard]] QString symbolOf(int connectionId) const;
    [[nodiscard]] QString tooltipOf(int connectionId) const;
    [[nodiscard]] QWidget *badgeOf(int connectionId) const;
    [[nodiscard]] QSize badgeSize() const;
    [[nodiscard]] int badgeFontPixels() const;

signals:
    void clicked(int connectionId);
    void doubleClicked(int connectionId);

private:
    class Badge;
    void applyVisibility();

    QWidget *m_parent {nullptr};
    QHash<int, Badge *> m_badges;
    bool m_shown {true};
    std::optional<Structura::App::Services::ConnectionStateService::VisualState> m_only;
    QSet<int> m_visibleIds;
    bool m_filterActive {false};
};

} // namespace Structura::UI
