#include "LicenseGate.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace Structura::Cbfem {

LicenseGate LicenseGate::fromStdinText(const QByteArray &text)
{
    LicenseGate gate;
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(text.trimmed(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        gate.m_reason = QStringLiteral("token de direito ausente ou malformado (modo somente leitura)");
        return gate;
    }
    const QJsonObject o = doc.object();
    for (const char *key : {"token", "publicKey", "fingerprint"}) {
        if (!o.value(QLatin1String(key)).isString() || o.value(QLatin1String(key)).toString().isEmpty()) {
            gate.m_reason = QStringLiteral("token de direito incompleto: falta %1 (modo somente leitura)").arg(QLatin1String(key));
            return gate;
        }
    }
    gate.m_hostInput = text.trimmed() + '\n';
    gate.m_reason.clear();
    return gate;
}

#if defined(STRUCTURA_DEV_BUILD)
LicenseGate LicenseGate::development()
{
    LicenseGate gate;
    gate.m_development = true;
    gate.m_reason.clear();
    return gate;
}
#endif

void LicenseGate::revoke(const QString &reason)
{
    m_hostInput.fill('\0');
    m_hostInput.clear();
    m_reason = reason;
}

} // namespace Structura::Cbfem
