// Linha de comando de teste de interoperabilidade (servidor Python -> verificador C++): module_token_cli <token> <chavePublicaHex> <fingerprint> <modulo>
// Imprime OK ou o motivo (ENTITLEMENT_...); saida 0 so quando valido.
#include "../module_token.h"

#include <cstdio>
#include <ctime>

int main(int argc, char **argv)
{
    if (argc != 5) {
        return 2;
    }
    uint8_t pub[32];
    const std::string hex = argv[2];
    for (int i = 0; i < 32 && hex.size() == 64; ++i) {
        unsigned v = 0;
        std::sscanf(hex.c_str() + 2 * i, "%02x", &v);
        pub[i] = static_cast<uint8_t>(v);
    }
    std::string payload, reason;
    const bool ok = structura_license::VerifyModuleToken(argv[1], pub, argv[3], argv[4], static_cast<long long>(std::time(nullptr)), payload, reason);
    std::printf("%s\n", ok ? "OK" : reason.c_str());
    return ok ? 0 : 1;
}
