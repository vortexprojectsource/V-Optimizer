#pragma once
#include <windows.h>
#include <string>

namespace skc {
    template <int _size, unsigned char _key1, unsigned char _key2, unsigned char _key3>
    class skCrypt_t {
    public:
        __forceinline constexpr skCrypt_t(const char* data) {
            for (int i = 0; i < _size; ++i) {
                unsigned char x = static_cast<unsigned char>(data[i]) ^ static_cast<unsigned char>(_key1 + i * _key2);
                unsigned char rot = static_cast<unsigned char>(((x << 3) | (x >> 5)) & 0xFF);
                _storage[i] = static_cast<unsigned char>(rot ^ static_cast<unsigned char>(_key3 ^ (i * 0x4Du)));
            }
        }

        __forceinline std::string decrypt() const {
            char buffer[_size];
            for (int i = 0; i < _size; ++i) {
                unsigned char rot = static_cast<unsigned char>(_storage[i] ^ static_cast<unsigned char>(_key3 ^ (i * 0x4Du)));
                unsigned char x = static_cast<unsigned char>(((rot >> 3) | (rot << 5)) & 0xFF);
                buffer[i] = static_cast<char>(x ^ static_cast<unsigned char>(_key1 + i * _key2));
            }
            std::string out(buffer, (_size > 0) ? (_size - 1) : 0);
            SecureZeroMemory(buffer, sizeof(buffer));
            return out;
        }

        __forceinline std::wstring decryptW() const {
            std::string s = decrypt();
            if (s.empty()) return L"";
            int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
            std::wstring ws(len, 0);
            MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &ws[0], len);
            if (!s.empty()) SecureZeroMemory(&s[0], s.size());
            return ws;
        }

        __forceinline operator std::string() const {
            return decrypt();
        }

    private:
        unsigned char _storage[_size]{};
    };
}

#define skCryptKey(str, k1, k2, k3) \
    ([]() { \
        constexpr skc::skCrypt_t<sizeof(str), (k1), (k2), (k3)> _enc(str); \
        return _enc; \
    }())

#define skCrypt(str)  skCryptKey(str, \
    static_cast<unsigned char>(0x5A ^ ((__COUNTER__ * 29 + __TIME__[7]) & 0xFF)), \
    static_cast<unsigned char>(0x1F + ((__COUNTER__ * 13 + __TIME__[6]) & 0x3F)), \
    static_cast<unsigned char>(0xA3 ^ ((__COUNTER__ * 17 + __TIME__[4]) & 0xFF)))
#define skCryptW(str) skCrypt(str).decryptW()
