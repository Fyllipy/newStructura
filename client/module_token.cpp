#include "module_token.h"

#include "ed25519_compact.h"
#include "json_helper.h"
#include "sha256.h"

#include <vector>

namespace structura_license {
namespace {

// DOM_MODULE_TOKEN = b"structura-module-token-v1\0" (26 bytes, com o NUL final)
const char kDomainModuleToken[26] = {'s','t','r','u','c','t','u','r','a','-','m','o','d','u','l','e','-','t','o','k','e','n','-','v','1','\0'};

std::string Sha256Hex(const std::string& text) {
    Sha256 h;
    h.Update(text);
    uint8_t digest[32];
    h.Final(digest);
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (uint8_t c : digest) {
        out += hex[c >> 4];
        out += hex[c & 15];
    }
    return out;
}

bool SameText(const std::string& a, const std::string& b) {   // tempo independente do conteudo
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

// `module` esta na lista de strings da chave `mod` do nivel superior?
bool ListHasModule(const std::string& json, const std::string& module) {
    const size_t at = JsonFindTopLevelValue(json, "mod");
    if (at == std::string::npos || at >= json.size() || json[at] != '[') return false;
    const size_t end = json.find(']', at);
    if (end == std::string::npos) return false;
    return json.substr(at, end - at).find("\"" + module + "\"") != std::string::npos;
}

} // namespace

bool VerifyModuleToken(const std::string& token,
                       const uint8_t serverPubKey[32],
                       const std::string& fingerprint,
                       const std::string& module,
                       long long now,
                       std::string& outPayloadJson,
                       std::string& reason) {
    outPayloadJson.clear();
    reason.clear();
    if (token.empty()) { reason = "ENTITLEMENT_MISSING"; return false; }
    if (token.size() > 2048) { reason = "ENTITLEMENT_MALFORMED"; return false; }
    const size_t dot = token.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= token.size()) { reason = "ENTITLEMENT_MALFORMED"; return false; }
    std::vector<uint8_t> payload, sig;
    if (!Base64Decode(token.substr(0, dot), payload) || payload.empty() || !Base64Decode(token.substr(dot + 1), sig) || sig.size() != 64) {
        reason = "ENTITLEMENT_MALFORMED";
        return false;
    }
    std::vector<uint8_t> blob(kDomainModuleToken, kDomainModuleToken + sizeof(kDomainModuleToken));
    blob.insert(blob.end(), payload.begin(), payload.end());
    if (!Ed25519VerifyCompact(blob.data(), blob.size(), sig.data(), serverPubKey)) { reason = "ENTITLEMENT_SIGNATURE"; return false; }
    const std::string json(payload.begin(), payload.end());
    if (JsonGetString(json, "typ") != "cbfem-entitlement") { reason = "ENTITLEMENT_TYPE"; return false; }
    const long long exp = JsonGetInt(json, "exp", 0), iat = JsonGetInt(json, "iat", 0);
    if (exp < now || iat > now + 300) { reason = "ENTITLEMENT_EXPIRED"; return false; }
    if (!SameText(JsonGetString(json, "fp"), Sha256Hex(fingerprint))) { reason = "ENTITLEMENT_FINGERPRINT"; return false; }
    if (!ListHasModule(json, module)) { reason = "ENTITLEMENT_MODULE"; return false; }
    outPayloadJson = json;
    return true;
}

} // namespace structura_license
