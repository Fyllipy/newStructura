// Cifra um solver com a chave de teste deste build, usando a mesma rotina do cliente. So gera fixtures de teste.
// Uso: make_test_fixtures <arquivo com a chave em hex> <solver em claro> <saida .enc>
// A chave nunca e impressa.
#include "dll_cipher.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {

int hexValue(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

} // namespace

int wmain(int argc, wchar_t **argv)
{
    if (argc != 4) {
        std::fprintf(stderr, "uso: make_test_fixtures <chave> <solver> <saida>\n");
        return 2;
    }
    std::ifstream keyFile {std::filesystem::path(argv[1])};
    std::string hex;
    keyFile >> hex;
    std::uint8_t key[32] {};
    if (hex.size() != 64) {
        std::fprintf(stderr, "arquivo de chave de teste ausente ou invalido\n");
        return 3;
    }
    for (int i = 0; i < 32; ++i) {
        const int high = hexValue(hex[2 * i]), low = hexValue(hex[2 * i + 1]);
        if (high < 0 || low < 0) {
            std::fprintf(stderr, "arquivo de chave de teste ausente ou invalido\n");
            return 3;
        }
        key[i] = static_cast<std::uint8_t>(high * 16 + low);
    }
    std::ifstream input {std::filesystem::path(argv[2]), std::ios::binary};
    const std::vector<std::uint8_t> plain((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::vector<std::uint8_t> encrypted;
    if (!structura_license::EncryptDllBuffer(plain.data(), plain.size(), key, encrypted)) {
        std::fprintf(stderr, "falha ao cifrar o solver\n");
        return 4;
    }
    std::ofstream output {std::filesystem::path(argv[3]), std::ios::binary | std::ios::trunc};
    output.write(reinterpret_cast<const char *>(encrypted.data()), static_cast<std::streamsize>(encrypted.size()));
    return output ? 0 : 5;
}
