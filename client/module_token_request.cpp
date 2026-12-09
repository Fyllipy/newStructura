// D9: pedido do token de direito do modulo CBFEM ao servidor. Parte de rede, separada de module_token.cpp (verificacao pura, testavel
// sem Windows). Nao altera nenhuma funcao existente. Falhas NAO travam a sessao: faltar o direito de um modulo nao e violacao.
#include "module_token.h"

#include "ed25519_compact.h"
#include "json_helper.h"
#include "winhttp_client.h"
#include "../Structuradll/src/core/solver_security.h"

#include <chrono>

namespace structura_license {

bool RequestModuleToken(const std::string& serverUrl,
                        const ClientSession& session,
                        const std::string& module,
                        const std::string& engineVersion,
                        const std::string& installDir,
                        const uint8_t releasePubKey[32],
                        const uint8_t serverPubKey[32],
                        std::string& outToken,
                        std::string& outError) {
    outToken.clear();
    outError.clear();
    if (!session.online || session.licenseToken.empty()) {
        outError = "MODULE_BLOCKED_OFFLINE";
        return false;
    }
    Attestation att{};
    if (VerifyInstall(installDir, releasePubKey, Ed25519VerifyCompact, att) != IntegrityStatus::Ok) {
        outError = "INTEGRITY_CHECK_FAILED";
        return false;
    }
    const std::string body = "{"
        "\"license_token\":\"" + EscapeJson(session.licenseToken) + "\","
        "\"fingerprint\":\"" + EscapeJson(session.fingerprint) + "\","
        "\"module\":\"" + EscapeJson(module) + "\","
        "\"engine_version\":\"" + EscapeJson(engineVersion) + "\","
        "\"integrity\":{"
            "\"manifest_version\":" + std::to_string(att.manifestVersion) + ","
            "\"files_root\":\"" + EscapeJson(att.filesRoot) + "\","
            "\"file_count\":" + std::to_string(att.fileCount) + ","
            "\"exe_hash\":\"" + EscapeJson(att.exeHash) + "\""
        "}"
    "}";
    const HttpResponse resp = HttpPost(serverUrl + OBF_STR("/license/module-token"), body, session.licenseToken, 5000);
    if (resp.statusCode != 200) {
        // 403 MODULE_NOT_LICENSED, LICENSE_INVALID...: o detalhe do servidor e o motivo; sem rede -> NETWORK
        const std::string detail = JsonGetString(resp.body, "detail");
        outError = resp.statusCode == 0 ? "NETWORK_TIMEOUT_MODULE_BLOCKED" : (detail.empty() ? "MODULE_TOKEN_REJECTED" : detail);
        return false;
    }
    const std::string token = JsonGetString(resp.body, "entitlement_token");
    std::string payload, reason;
    const long long now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    if (!VerifyModuleToken(token, serverPubKey, session.fingerprint, module, now, payload, reason)) {
        outError = reason;   // servidor falso ou token de outra maquina: nunca entregue ao host
        return false;
    }
    outToken = token;
    return true;
}

} // namespace structura_license
