#include "pch.h"
#include "StringUtils.h"
#include <algorithm>
#include <climits>

namespace GoodByDpi_App::Utils
{
    std::wstring Utf8ToWide(std::string_view str)
    {
        if (str.empty() || str.size() > static_cast<size_t>(INT_MAX)) return {};
        int const inputLen = static_cast<int>(str.size());
        // Invalid sequences are replaced with U+FFFD instead of failing the whole conversion.
        int size = ::MultiByteToWideChar(CP_UTF8, 0, str.data(), inputLen, nullptr, 0);
        if (size <= 0) return {};
        std::wstring result(static_cast<size_t>(size), L'\0');
        int written = ::MultiByteToWideChar(CP_UTF8, 0, str.data(), inputLen, result.data(), size);
        if (written <= 0) return {};
        result.resize(static_cast<size_t>(written));
        return result;
    }

    std::string WideToUtf8(std::wstring_view wstr)
    {
        if (wstr.empty() || wstr.size() > static_cast<size_t>(INT_MAX)) return {};
        int const inputLen = static_cast<int>(wstr.size());
        // Unpaired surrogates are replaced with U+FFFD instead of failing the whole conversion.
        int size = ::WideCharToMultiByte(CP_UTF8, 0, wstr.data(), inputLen, nullptr, 0, nullptr, nullptr);
        if (size <= 0) return {};
        std::string result(static_cast<size_t>(size), '\0');
        int written = ::WideCharToMultiByte(CP_UTF8, 0, wstr.data(), inputLen, result.data(), size, nullptr, nullptr);
        if (written <= 0) return {};
        result.resize(static_cast<size_t>(written));
        return result;
    }

    std::string ToLowerAscii(std::string_view str)
    {
        // Only A-Z are changed. std::tolower depends on the C locale and could alter UTF-8 bytes >= 0x80.
        std::string res(str);
        std::transform(res.begin(), res.end(), res.begin(), [](char c) {
            return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
        });
        return res;
    }

    std::string ToLowerUtf8(std::wstring_view wstr)
    {
        std::string utf8 = WideToUtf8(wstr);
        return ToLowerAscii(utf8);
    }
}
