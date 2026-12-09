#pragma once
// D9: token de direito do modulo CBFEM (analise numerica). Emitido pelo servidor em POST /license/module-token.
// Formato: b64url(json) "." b64url(assinatura Ed25519 de "structura-module-token-v1\0" || json). Dominio e typ proprios: um token de
// licenca NAO vale como direito. Nao altera nenhuma funcao existente do cliente.
#include <cstdint>
#include <string>

#include "license_client.h"

namespace structura_license {

/// Verifica assinatura, typ ("cbfem-entitlement"), validade (emissao no futuro > 300 s conta como vencido), fingerprint (o token traz o
/// SHA-256 dele), e a presenca de `module` na lista `mod`. `reason` recebe ENTITLEMENT_MISSING / MALFORMED / SIGNATURE / TYPE / EXPIRED /
/// FINGERPRINT / MODULE; vazio quando valido. `now` em segundos desde 1970.
bool VerifyModuleToken(const std::string& token,
                       const uint8_t serverPubKey[32],
                       const std::string& fingerprint,
                       const std::string& module,
                       long long now,
                       std::string& outPayloadJson,
                       std::string& reason);

/// Pede o token ao servidor (sessao ja aberta) e o verifica antes de devolver; fail-closed (sem rede ou recusa -> false e outError).
/// O token vai ao cbfem_host por pipe anonimo no stdin, nunca por linha de comando, arquivo ou variavel de ambiente.
bool RequestModuleToken(const std::string& serverUrl,
                        const ClientSession& session,
                        const std::string& module,          // "analise_numerica"
                        const std::string& engineVersion,   // ex.: "0.2"
                        const std::string& installDir,
                        const uint8_t releasePubKey[32],
                        const uint8_t serverPubKey[32],
                        std::string& outToken,
                        std::string& outError);

} // namespace structura_license
