#include "entitlement.h"

#include "vendor/ed25519_compact.h"

#include <json.hpp>

#include <cstdio>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

namespace cbfem::entitlement {
namespace {

using Json = nlohmann::json;

constexpr char kDomain[] = {'s','t','r','u','c','t','u','r','a','-','m','o','d','u','l','e','-','t','o','k','e','n','-','v','1','\0'};
constexpr std::size_t kMaxToken = 2048;
constexpr std::int64_t kFutureTolerance = 300;
constexpr const char *kModule = "analise_numerica";

bool base64urlDecode(const std::string &text, std::string &out)
{
    out.clear();
    unsigned buffer = 0;
    int bits = 0;
    for (const char c : text) {
        int v;
        if (c >= 'A' && c <= 'Z') v = c - 'A';
        else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
        else if (c >= '0' && c <= '9') v = c - '0' + 52;
        else if (c == '-' || c == '+') v = 62;
        else if (c == '_' || c == '/') v = 63;
        else if (c == '=') continue;
        else return false;
        buffer = (buffer << 6) | static_cast<unsigned>(v);
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out += static_cast<char>((buffer >> bits) & 0xFF);
        }
    }
    return true;
}

bool hexDecode(const std::string &text, std::uint8_t *out, std::size_t bytes)
{
    if (text.size() != bytes * 2) {
        return false;
    }
    for (std::size_t i = 0; i < bytes; ++i) {
        unsigned value = 0;
        for (int k = 0; k < 2; ++k) {
            const char c = text[2 * i + k];
            unsigned v;
            if (c >= '0' && c <= '9') v = c - '0';
            else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
            else return false;
            value = value * 16 + v;
        }
        out[i] = static_cast<std::uint8_t>(value);
    }
    return true;
}

bool sameText(const std::string &a, const std::string &b)   // tempo independente do conteudo
{
    if (a.size() != b.size()) {
        return false;
    }
    unsigned char difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    }
    return difference == 0;
}

std::string majorOf(const std::string &version)
{
    return version.substr(0, version.find('.'));
}

} // namespace

const char *code(Verdict verdict)
{
    switch (verdict) {
    case Verdict::Ok: return "ENTITLEMENT_OK";
    case Verdict::Missing: return "ENTITLEMENT_MISSING";
    case Verdict::Malformed: return "ENTITLEMENT_MALFORMED";
    case Verdict::Signature: return "ENTITLEMENT_SIGNATURE";
    case Verdict::Type: return "ENTITLEMENT_TYPE";
    case Verdict::Expired: return "ENTITLEMENT_EXPIRED";
    case Verdict::Fingerprint: return "ENTITLEMENT_FINGERPRINT";
    case Verdict::Module: return "ENTITLEMENT_MODULE";
    case Verdict::Engine: return "ENTITLEMENT_ENGINE";
    }
    return "ENTITLEMENT_MALFORMED";
}

std::string sha256Hex(const std::string &data)
{
    unsigned char digest[32] {};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char *>(data.data())), static_cast<ULONG>(data.size()),
                   digest, sizeof digest) != 0) {
        return {};
    }
    std::string hex;
    char byte[3];
    for (const unsigned char c : digest) {
        std::snprintf(byte, sizeof byte, "%02x", c);
        hex += byte;
    }
    return hex;
}

Verdict parseRequest(const std::string &text, Request &out)
{
    out = {};
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) {
        return Verdict::Missing;
    }
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        return Verdict::Malformed;
    }
    for (const char *key : {"token", "publicKey", "fingerprint"}) {
        if (!j.contains(key) || !j[key].is_string()) {
            return Verdict::Malformed;
        }
    }
    out.token = j["token"].get<std::string>();
    out.publicKeyHex = j["publicKey"].get<std::string>();
    out.fingerprint = j["fingerprint"].get<std::string>();
    return Verdict::Ok;
}

Verdict verify(const Request &request, std::int64_t now, const std::string &engineVersion)
{
    if (request.token.empty() || request.token.size() > kMaxToken) {
        return request.token.empty() ? Verdict::Missing : Verdict::Malformed;
    }
    std::uint8_t publicKey[32];
    if (!hexDecode(request.publicKeyHex, publicKey, 32)) {
        return Verdict::Malformed;
    }
    const std::size_t dot = request.token.find('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 >= request.token.size()) {
        return Verdict::Malformed;
    }
    std::string payload, signature;
    if (!base64urlDecode(request.token.substr(0, dot), payload) || payload.empty() || !base64urlDecode(request.token.substr(dot + 1), signature)
        || signature.size() != 64) {
        return Verdict::Malformed;
    }
    std::vector<std::uint8_t> message(kDomain, kDomain + sizeof kDomain);
    message.insert(message.end(), payload.begin(), payload.end());
    if (!structura_license::Ed25519VerifyCompact(message.data(), message.size(), reinterpret_cast<const std::uint8_t *>(signature.data()), publicKey)) {
        return Verdict::Signature;
    }
    const Json claims = Json::parse(payload, nullptr, false);
    if (claims.is_discarded() || !claims.is_object()) {
        return Verdict::Malformed;
    }
    if (!claims.contains("typ") || !claims["typ"].is_string() || claims["typ"].get<std::string>() != "cbfem-entitlement") {
        return Verdict::Type;
    }
    if (!claims.contains("exp") || !claims["exp"].is_number_integer() || !claims.contains("iat") || !claims["iat"].is_number_integer()) {
        return Verdict::Malformed;
    }
    if (claims["exp"].get<std::int64_t>() < now || claims["iat"].get<std::int64_t>() > now + kFutureTolerance) {
        return Verdict::Expired;
    }
    if (!claims.contains("fp") || !claims["fp"].is_string() || !claims.contains("mod") || !claims["mod"].is_array() || !claims.contains("eng")
        || !claims["eng"].is_string()) {
        return Verdict::Malformed;
    }
    if (!sameText(claims["fp"].get<std::string>(), sha256Hex(request.fingerprint))) {
        return Verdict::Fingerprint;
    }
    bool hasModule = false;
    for (const auto &m : claims["mod"]) {
        hasModule = hasModule || (m.is_string() && m.get<std::string>() == kModule);
    }
    if (!hasModule) {
        return Verdict::Module;
    }
    if (majorOf(claims["eng"].get<std::string>()) != majorOf(engineVersion)) {
        return Verdict::Engine;
    }
    return Verdict::Ok;
}

} // namespace cbfem::entitlement
