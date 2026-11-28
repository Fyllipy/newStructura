#pragma once

namespace Structura::UI {

/// Pedido de ligacao vindo da janela do no (comportamento requerido) para o configurador de ligacoes.
/// `valid` e a unica indicacao de "ha pedido": `type` pode ser 0, que e um tipo legitimo (NodeConnection::kShearTab, chapa de cisalhamento).
struct PendingConnectionRequest {
    bool valid {false};
    int nodeId {0};
    int beamId {0};
    int supportId {0};
    int type {0};

    [[nodiscard]] static PendingConnectionRequest make(int nodeId, int beamId, int supportId, int type)
    {
        return {true, nodeId, beamId, supportId, type};
    }
    /// O configurador deve iniciar a criacao de uma ligacao deste tipo ao abrir.
    [[nodiscard]] bool startsNewConnection() const { return valid; }
};

} // namespace Structura::UI
