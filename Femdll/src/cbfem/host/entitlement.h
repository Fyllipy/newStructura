#pragma once
// D9: direito de uso do modulo CBFEM. Verifica o token de direito (Ed25519) emitido pelo servidor em /license/module-token.
// Contrato do token: b64url(json) "." b64url(assinatura de "structura-module-token-v1\0" || json), campos typ, lic, uid, mod[], fp, eng, iat, exp, nonce.
// O host recebe token, chave publica e fingerprint da maquina por stdin (nunca por linha de comando, arquivo ou ambiente).
#include <cstdint>
#include <string>

namespace cbfem::entitlement {

struct Request {
    std::string token;
    std::string publicKeyHex;   // 32 bytes em hexadecimal
    std::string fingerprint;    // o mesmo fingerprint do cliente (64 hex); o token traz o SHA-256 dele
};

enum class Verdict { Ok, Missing, Malformed, Signature, Type, Expired, Fingerprint, Module, Engine };

/// Codigo estavel de texto (ENTITLEMENT_...), usado na saida e nos testes.
const char *code(Verdict verdict);

/// Le o JSON do stdin ({"token","publicKey","fingerprint"}). Texto vazio -> Missing; invalido -> Malformed.
Verdict parseRequest(const std::string &text, Request &out);

/// Verifica assinatura, typ, validade (com tolerancia de 300 s para emissao no futuro), fingerprint, modulo e versao do motor
/// (mesma versao maior). `now` em segundos desde 1970.
Verdict verify(const Request &request, std::int64_t now, const std::string &engineVersion);

std::string sha256Hex(const std::string &data);

} // namespace cbfem::entitlement
