#pragma once
// Direito de uso do modulo (D9, Adendo 10-B). O token chega do Structura por canal protegido (stdin), fica SO em memoria e e repassado
// ao cbfem_host por stdin (--require-entitlement). Nunca vai para argumento, arquivo, log ou relatorio. Sem token: modo SOMENTE LEITURA
// (abre resultados ja calculados, nao calcula). A validade criptografica e do host: o app so sabe se ha um token no formato esperado.
#include <QByteArray>
#include <QString>

namespace Structura::Cbfem {

class LicenseGate
{
public:
    LicenseGate() = default;
    /// Texto lido do stdin: um objeto JSON {"token","publicKey","fingerprint"} (o formato que o host aceita).
    static LicenseGate fromStdinText(const QByteArray &text);
#if defined(STRUCTURA_DEV_BUILD)
    /// SO no build de desenvolvimento (como o login do Structura): calcula sem token. Nao existe nos builds de release.
    static LicenseGate development();
#endif
    [[nodiscard]] bool canCalculate() const { return m_development || !m_hostInput.isEmpty(); }
    /// O host deve exigir o token (--require-entitlement). Falso so no build de desenvolvimento.
    [[nodiscard]] bool requiresEntitlement() const { return !m_development; }
    /// Por que nao calcula (vazio quando calcula).
    [[nodiscard]] QString readOnlyReason() const { return m_reason; }
    /// Tira o direito (o host recusou o token): volta ao modo somente leitura, com o motivo.
    void revoke(const QString &reason);
    /// Bytes para o stdin do host (token + fim de linha). So o HostRunner os usa; nao ha acessor de texto.
    [[nodiscard]] QByteArray hostInput() const { return m_hostInput; }

private:
    QByteArray m_hostInput;
    bool m_development {false};
    QString m_reason {QStringLiteral("o Structura não entregou o token de direito do módulo (modo somente leitura)")};
};

} // namespace Structura::Cbfem
