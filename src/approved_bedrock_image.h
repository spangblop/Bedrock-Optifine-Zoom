#pragma once

#include <Windows.h>
#include <bcrypt.h>

#include <array>
#include <filesystem>
#include <fstream>

inline bool approvedBedrockImage() {
    constexpr std::array<unsigned char, 32> expected{
        0x91, 0x38, 0xed, 0x5c, 0x5a, 0x21, 0x3c, 0x3d,
        0xe8, 0x91, 0xf5, 0x66, 0x93, 0x54, 0x2c, 0x6d,
        0xe1, 0xf5, 0x25, 0x8b, 0x04, 0xfa, 0xc4, 0x88,
        0x9a, 0xc3, 0x72, 0x33, 0x78, 0x5a, 0x70, 0x0e
    };
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (length == 0 || length == std::size(path))
        return false;
    const std::filesystem::path image(path);
    if (_wcsicmp(image.filename().c_str(), L"Minecraft.Windows.exe") != 0)
        return false;

    std::ifstream file(image, std::ios::binary);
    if (!file)
        return false;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        return false;
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool valid = BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
    std::array<unsigned char, 65536> buffer;
    while (valid && file) {
        file.read(reinterpret_cast<char *>(buffer.data()), buffer.size());
        const auto count = static_cast<ULONG>(file.gcount());
        if (count != 0)
            valid = BCryptHashData(hash, buffer.data(), count, 0) >= 0;
    }
    std::array<unsigned char, expected.size()> digest;
    valid = valid && file.eof() && !file.bad() &&
        BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) >= 0;
    if (hash)
        BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    return valid && digest == expected;
}
