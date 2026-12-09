// D9: verificacao do token de direito do modulo no cliente (typ, fingerprint, modulo, validade, assinatura e dominio).
// Compilar: g++ -std=c++17 -I.. tests/test_module_token.cpp module_token.cpp ed25519_compact.cpp tweetnacl.c -o test_module_token
#include "../module_token.h"

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

extern "C" {
#include "../tweetnacl.h"
}
#include "../sha256.h"

using namespace structura_license;

static int failures = 0;
static void check(bool ok, const std::string &what)
{
    std::printf("[%s] %s\n", ok ? "ok" : "FALHA", what.c_str());
    failures += ok ? 0 : 1;
}

static std::string b64url(const std::string &raw)
{
    static const char *a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    for (size_t i = 0; i < raw.size(); i += 3) {
        unsigned v = static_cast<unsigned char>(raw[i]) << 16;
        v |= i + 1 < raw.size() ? static_cast<unsigned char>(raw[i + 1]) << 8 : 0;
        v |= i + 2 < raw.size() ? static_cast<unsigned char>(raw[i + 2]) : 0;
        out += a[(v >> 18) & 63];
        out += a[(v >> 12) & 63];
        if (i + 1 < raw.size()) out += a[(v >> 6) & 63];
        if (i + 2 < raw.size()) out += a[v & 63];
    }
    return out;
}

static std::string sha256Hex(const std::string &s)
{
    Sha256 h;
    h.Update(s);
    uint8_t d[32];
    h.Final(d);
    char b[3];
    std::string out;
    for (uint8_t c : d) {
        std::snprintf(b, sizeof b, "%02x", c);
        out += b;
    }
    return out;
}

struct Keys {
    unsigned char pub[32], sec[64];
    Keys() { crypto_sign_keypair(pub, sec); }
};

static std::string sign(const Keys &k, const std::string &json, const std::string &domain)
{
    const std::string message = domain + json;
    std::string sm(message.size() + 64, '\0');
    unsigned long long n = 0;
    crypto_sign(reinterpret_cast<unsigned char *>(&sm[0]), &n, reinterpret_cast<const unsigned char *>(message.data()), message.size(), k.sec);
    return b64url(json) + "." + b64url(sm.substr(0, 64));
}

static const std::string kModuleDomain("structura-module-token-v1\0", 26);
static const std::string kFp(64, 'a');

static std::string claims(const std::string &typ, long long iat, long long exp, const std::string &mod, const std::string &fp)
{
    return "{\"eng\":\"0.2\",\"exp\":" + std::to_string(exp) + ",\"fp\":\"" + fp + "\",\"iat\":" + std::to_string(iat) + ",\"lic\":7,\"mod\":[" + mod
           + "],\"nonce\":\"abcdef0123456789\",\"typ\":\"" + typ + "\",\"uid\":3}";
}

int main()
{
    const Keys keys;
    const long long now = static_cast<long long>(std::time(nullptr));
    std::string reason, payload;
    const auto verify = [&](const std::string &token, const std::string &fingerprint = kFp) {
        reason.clear();
        payload.clear();
        return VerifyModuleToken(token, keys.pub, fingerprint, "analise_numerica", now, payload, reason);
    };
    const std::string good = claims("cbfem-entitlement", now, now + 3600, "\"analise_numerica\"", sha256Hex(kFp));

    check(verify(sign(keys, good, kModuleDomain)) && reason.empty(), "token valido aceito");
    check(payload == good, "devolve o payload assinado");
    check(!verify(sign(keys, good, kModuleDomain), std::string(64, 'b')) && reason == "ENTITLEMENT_FINGERPRINT", "outra maquina: ENTITLEMENT_FINGERPRINT");
    check(!verify(sign(keys, good, std::string("structura-token-v1\0", 19))) && reason == "ENTITLEMENT_SIGNATURE", "dominio de licenca: ENTITLEMENT_SIGNATURE");
    {
        std::string t = sign(keys, good, kModuleDomain);
        char &c = t[t.find('.') + 1];
        c = c == 'A' ? 'B' : 'A';
        check(!verify(t) && reason == "ENTITLEMENT_SIGNATURE", "assinatura adulterada: ENTITLEMENT_SIGNATURE");
        std::string u = sign(keys, good, kModuleDomain);
        u = b64url(good + " ") + u.substr(u.find('.'));
        check(!verify(u) && reason == "ENTITLEMENT_SIGNATURE", "payload alterado depois de assinar: ENTITLEMENT_SIGNATURE");
    }
    check(!verify(sign(keys, claims("license", now, now + 3600, "\"analise_numerica\"", sha256Hex(kFp)), kModuleDomain)) && reason == "ENTITLEMENT_TYPE",
          "typ de licenca: ENTITLEMENT_TYPE");
    check(!verify(sign(keys, claims("cbfem-entitlement", now - 100, now - 10, "\"analise_numerica\"", sha256Hex(kFp)), kModuleDomain)) && reason == "ENTITLEMENT_EXPIRED",
          "vencido: ENTITLEMENT_EXPIRED");
    check(!verify(sign(keys, claims("cbfem-entitlement", now + 7200, now + 9000, "\"analise_numerica\"", sha256Hex(kFp)), kModuleDomain)) && reason == "ENTITLEMENT_EXPIRED",
          "emitido no futuro: ENTITLEMENT_EXPIRED");
    check(!verify(sign(keys, claims("cbfem-entitlement", now, now + 3600, "\"outro\"", sha256Hex(kFp)), kModuleDomain)) && reason == "ENTITLEMENT_MODULE",
          "outro modulo: ENTITLEMENT_MODULE");
    check(!verify(sign(keys, claims("cbfem-entitlement", now, now + 3600, "", sha256Hex(kFp)), kModuleDomain)) && reason == "ENTITLEMENT_MODULE", "lista vazia: ENTITLEMENT_MODULE");
    // "analise_numerica" so como texto de outro campo nao vale
    check(!verify(sign(keys, "{\"exp\":" + std::to_string(now + 3600) + ",\"fp\":\"" + sha256Hex(kFp) + "\",\"iat\":" + std::to_string(now)
                              + ",\"mod\":[],\"nome\":\"analise_numerica\",\"typ\":\"cbfem-entitlement\"}", kModuleDomain)) && reason == "ENTITLEMENT_MODULE",
          "modulo citado fora da lista mod: ENTITLEMENT_MODULE");
    check(!verify("") && reason == "ENTITLEMENT_MISSING", "vazio: ENTITLEMENT_MISSING");
    check(!verify("sem-ponto") && reason == "ENTITLEMENT_MALFORMED", "sem ponto: ENTITLEMENT_MALFORMED");
    check(!verify(std::string(3000, 'x') + "." + std::string(86, 'y')) && reason == "ENTITLEMENT_MALFORMED", "grande demais: ENTITLEMENT_MALFORMED");
    {   // chave publica errada
        unsigned char other[32];
        for (int i = 0; i < 32; ++i) other[i] = keys.pub[i] ^ 0x5a;
        reason.clear();
        check(!VerifyModuleToken(sign(keys, good, kModuleDomain), other, kFp, "analise_numerica", now, payload, reason) && reason == "ENTITLEMENT_SIGNATURE",
              "chave publica diferente: ENTITLEMENT_SIGNATURE");
    }
    std::printf("%d falha(s)\n", failures);
    return failures ? 1 : 0;
}
