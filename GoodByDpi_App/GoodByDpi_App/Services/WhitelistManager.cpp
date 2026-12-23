#include "pch.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include "WhitelistManager.h"
#include "SettingsManager.h"
#include "CrashLogger.h"
#include "Utils/StringUtils.h"
#include "Utils/PathUtils.h"
#include <algorithm>
#include <unordered_set>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Normaliz.lib")

namespace GoodByDpi_App::Services
{
    using Utils::ToLowerAscii;
    using Utils::WideToUtf8;

    namespace
    {
        bool IsTrimChar(wchar_t c)
        {
            return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == L'\v' || c == L'\f' ||
                   c == 0x00A0 || c == 0x200B || c == 0x3000 || c == 0xFEFF;
        }

        std::wstring Trim(std::wstring_view s)
        {
            size_t b = 0;
            size_t e = s.size();
            while (b < e && IsTrimChar(s[b])) ++b;
            while (e > b && IsTrimChar(s[e - 1])) --e;
            return std::wstring(s.substr(b, e - b));
        }

        bool AllDigits(std::wstring_view s)
        {
            if (s.empty()) return false;
            return std::all_of(s.begin(), s.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; });
        }

        bool HasUpperAscii(std::string_view s)
        {
            return std::any_of(s.begin(), s.end(), [](char c) { return c >= 'A' && c <= 'Z'; });
        }

        bool IsSectionHeader(std::wstring const& trimmed)
        {
            return trimmed.size() >= 2 && trimmed.front() == L'[' && trimmed.back() == L']';
        }

        bool EqualsIgnoreCaseAscii(std::wstring_view a, std::wstring_view b)
        {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i)
            {
                wchar_t ca = a[i];
                wchar_t cb = b[i];
                if (ca >= L'A' && ca <= L'Z') ca = static_cast<wchar_t>(ca - L'A' + L'a');
                if (cb >= L'A' && cb <= L'Z') cb = static_cast<wchar_t>(cb - L'A' + L'a');
                if (ca != cb) return false;
            }
            return true;
        }

        // Turns what the user typed or pasted (a URL, host:port, *.domain, trailing dot, mixed
        // case...) into the bare host or IP that the engine compares against. Idempotent.
        std::wstring NormalizeItem(std::wstring_view raw)
        {
            std::wstring s;
            s.reserve(raw.size());
            for (wchar_t c : raw)
            {
                if (c < 0x20 || c == 0x7F || c == 0x200B || c == 0xFEFF) continue;
                s.push_back(c);
            }
            s = Trim(s);
            if (s.empty()) return s;

            bool hadScheme = false;
            size_t scheme = s.find(L"://");
            if (scheme != std::wstring::npos)
            {
                s.erase(0, scheme + 3);
                hadScheme = true;
            }

            size_t cut = s.find_first_of(L"/?#\\");
            if (cut != std::wstring::npos)
            {
                // Keep "a.b.c.d/nn" (CIDR notation) as typed instead of silently turning it into a single IP.
                bool looksLikeCidr = !hadScheme && s[cut] == L'/' && (s.size() - cut - 1) <= 3 &&
                                     AllDigits(std::wstring_view(s).substr(cut + 1));
                if (!looksLikeCidr) s.erase(cut);
            }

            size_t at = s.rfind(L'@');
            if (at != std::wstring::npos) s.erase(0, at + 1);

            if (!s.empty() && s.front() == L'[')
            {
                size_t close = s.find(L']');
                if (close != std::wstring::npos) s = s.substr(1, close - 1);
            }
            else
            {
                // host:port (a single colon); several colons mean an IPv6 address.
                size_t colon = s.find(L':');
                if (colon != std::wstring::npos && colon == s.rfind(L':'))
                {
                    std::wstring_view port = std::wstring_view(s).substr(colon + 1);
                    if (port.empty() || AllDigits(port)) s.erase(colon);
                }
            }

            while (s.size() >= 2 && s[0] == L'*' && s[1] == L'.') s.erase(0, 2);
            while (!s.empty() && s.front() == L'.') s.erase(0, 1);
            while (!s.empty() && s.back() == L'.') s.pop_back();
            s = Trim(s);

            for (auto& c : s)
            {
                if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
            }
            return s;
        }

        // The key the engine looks up: canonical text for IPs (same form as inet_ntop gives the
        // engine), lower-case ASCII (punycode for internationalized names) for domains.
        std::string MakeLookupKey(std::wstring const& normalized, bool& isIp)
        {
            isIp = false;
            if (normalized.empty()) return {};

            IN_ADDR a4{};
            IN6_ADDR a6{};
            wchar_t buf[INET6_ADDRSTRLEN]{};
            if (::InetPtonW(AF_INET, normalized.c_str(), &a4) == 1)
            {
                if (::InetNtopW(AF_INET, &a4, buf, ARRAYSIZE(buf)))
                {
                    isIp = true;
                    return ToLowerAscii(WideToUtf8(buf));
                }
            }
            else if (::InetPtonW(AF_INET6, normalized.c_str(), &a6) == 1)
            {
                if (::InetNtopW(AF_INET6, &a6, buf, ARRAYSIZE(buf)))
                {
                    isIp = true;
                    return ToLowerAscii(WideToUtf8(buf));
                }
            }

            std::wstring ascii = normalized;
            bool nonAscii = std::any_of(normalized.begin(), normalized.end(), [](wchar_t c) { return c > 0x7F; });
            if (nonAscii)
            {
                int const inLen = static_cast<int>(normalized.size());
                int n = ::IdnToAscii(IDN_ALLOW_UNASSIGNED, normalized.c_str(), inLen, nullptr, 0);
                if (n > 0)
                {
                    std::wstring out(static_cast<size_t>(n), L'\0');
                    n = ::IdnToAscii(IDN_ALLOW_UNASSIGNED, normalized.c_str(), inLen, out.data(), n);
                    if (n > 0)
                    {
                        out.resize(static_cast<size_t>(n));
                        ascii = std::move(out);
                    }
                }
            }
            return ToLowerAscii(WideToUtf8(ascii));
        }

        std::string LookupKeyOf(std::wstring const& normalized)
        {
            bool isIp = false;
            return MakeLookupKey(normalized, isIp);
        }

        bool IsParentDomain(std::string const& parent, std::string const& domain)
        {
            return domain.size() > parent.size() &&
                   domain.compare(domain.size() - parent.size(), parent.size(), parent) == 0 &&
                   domain[domain.size() - parent.size() - 1] == '.';
        }

        std::vector<std::wstring> ParseWhitelistSection(std::vector<std::wstring> const& lines)
        {
            std::vector<std::wstring> items;
            std::unordered_set<std::string> seen;
            bool inSection = false;
            for (auto const& raw : lines)
            {
                std::wstring line = Trim(raw);
                if (line.empty()) continue;
                if (IsSectionHeader(line))
                {
                    inSection = EqualsIgnoreCaseAscii(line, L"[Whitelist]");
                    continue;
                }
                if (!inSection || line.front() == L';' || line.front() == L'#') continue;

                size_t eq = line.find(L'=');
                std::wstring_view value = (eq != std::wstring::npos) ? std::wstring_view(line).substr(eq + 1) : std::wstring_view(line);
                std::wstring item = NormalizeItem(value);
                if (item.empty()) continue;

                std::string key = LookupKeyOf(item);
                if (key.empty() || !seen.insert(key).second) continue;
                items.push_back(std::move(item));
            }
            return items;
        }
    }

    WhitelistManager& WhitelistManager::Instance()
    {
        static WhitelistManager s_instance;
        return s_instance;
    }

    WhitelistManager::WhitelistManager()
    {
        // The saved whitelist was never read back before, so it looked empty after every restart
        // and the next add/remove overwrote the saved section with only the new entries.
        LoadFromSettings(Utils::GetSettingsFilePath());
    }

    void WhitelistManager::RegisterChangedCallback(std::function<void()> callback)
    {
        std::unique_lock lock(m_mutex);
        m_callbacks.push_back(std::move(callback));
    }

    void WhitelistManager::NotifyChanged()
    {
        std::vector<std::function<void()>> cbs;
        {
            std::shared_lock lock(m_mutex);
            cbs = m_callbacks;
        }
        for (auto const& cb : cbs)
        {
            if (cb) cb();
        }
    }

    void WhitelistManager::RebuildLookupSetsUnsafe()
    {
        m_domainsLower.clear();
        m_ips.clear();

        for (auto const& item : m_items)
        {
            bool isIp = false;
            std::string key = MakeLookupKey(item, isIp);
            if (key.empty()) continue;

            if (isIp)
            {
                m_ips.insert(std::move(key));
            }
            else
            {
                m_domainsLower.insert(std::move(key));
            }
        }
    }

    void WhitelistManager::LoadFromSettings(std::wstring const& configPath)
    {
        std::vector<std::wstring> lines;
        bool ok = false;
        {
            std::lock_guard fileLock(SettingsFileMutex());
            ok = ReadSettingsFileLines(configPath, lines);
        }

        if (!ok)
        {
            // Keep what is in memory; m_loaded stays as it was, so the next change retries the read
            // before anything is written back.
            CrashLogger::Instance().LogMessage(L"WHITELIST", L"Could not read whitelist from: " + configPath);
            return;
        }

        std::vector<std::wstring> fileItems = ParseWhitelistSection(lines);

        std::unique_lock lock(m_mutex);
        if (!m_loaded)
        {
            // Keep entries that were added while the file could not be read.
            std::unordered_set<std::string> keys;
            for (auto const& item : fileItems) keys.insert(LookupKeyOf(item));
            for (auto const& item : m_items)
            {
                if (keys.insert(LookupKeyOf(item)).second)
                {
                    fileItems.push_back(item);
                }
            }
        }
        m_items = std::move(fileItems);
        m_loaded = true;
        RebuildLookupSetsUnsafe();
    }

    void WhitelistManager::SaveToSettings(std::wstring const& configPath) const
    {
        // Hold the file lock across read-modify-write so a concurrent [General] save is not lost,
        // and take the item snapshot inside it so the newest list is what ends up on disk.
        std::lock_guard fileLock(SettingsFileMutex());

        std::vector<std::wstring> existing;
        if (!ReadSettingsFileLines(configPath, existing))
        {
            // Never overwrite a file that exists but could not be read (it holds the other settings).
            CrashLogger::Instance().LogMessage(L"WHITELIST", L"Whitelist not saved, could not read: " + configPath);
            return;
        }

        std::vector<std::wstring> out;
        out.reserve(existing.size() + 8);
        bool skippingOld = false;
        for (auto const& raw : existing)
        {
            std::wstring trimmed = Trim(raw);
            if (IsSectionHeader(trimmed))
            {
                skippingOld = EqualsIgnoreCaseAscii(trimmed, L"[Whitelist]");
                if (skippingOld) continue;
            }
            if (skippingOld) continue;
            out.push_back(raw);
        }

        // Exactly one blank line before the section, instead of one more on every save.
        while (!out.empty() && Trim(out.back()).empty())
        {
            out.pop_back();
        }
        if (!out.empty())
        {
            out.push_back(L"");
        }

        out.push_back(L"[Whitelist]");
        {
            std::shared_lock lock(m_mutex);
            for (size_t i = 0; i < m_items.size(); ++i)
            {
                out.push_back(L"Item" + std::to_wstring(i) + L"=" + m_items[i]);
            }
        }

        if (!WriteSettingsFileLines(configPath, out))
        {
            CrashLogger::Instance().LogMessage(L"WHITELIST", L"Whitelist could not be written to: " + configPath);
        }
    }

    bool WhitelistManager::IsWhitelisted(std::string const& domain, std::string const& ipStr) const
    {
        std::shared_lock lock(m_mutex);
        if (m_ips.empty() && m_domainsLower.empty()) return false;

        if (!ipStr.empty() && !m_ips.empty())
        {
            if (m_ips.find(std::string_view(ipStr)) != m_ips.end())
            {
                return true;
            }
            if (HasUpperAscii(ipStr) && m_ips.find(ToLowerAscii(ipStr)) != m_ips.end())
            {
                return true;
            }
        }

        if (!domain.empty() && !m_domainsLower.empty())
        {
            std::string lowered;
            std::string_view d(domain);
            if (HasUpperAscii(d))
            {
                lowered = ToLowerAscii(d);
                d = lowered;
            }
            while (!d.empty() && d.back() == '.')
            {
                d.remove_suffix(1);
            }

            // The domain itself, then each parent domain (a.b.example.com -> b.example.com -> example.com -> com).
            while (!d.empty())
            {
                if (m_domainsLower.find(d) != m_domainsLower.end())
                {
                    return true;
                }
                size_t dot = d.find('.');
                if (dot == std::string_view::npos) break;
                d.remove_prefix(dot + 1);
            }
        }

        return false;
    }

    bool WhitelistManager::AddItem(std::wstring const& item, std::wstring const& configPath)
    {
        std::wstring normalized = NormalizeItem(item);
        if (normalized.empty()) return false;

        bool isIp = false;
        std::string key = MakeLookupKey(normalized, isIp);
        if (key.empty()) return false;

        bool needLoad = false;
        {
            std::shared_lock lock(m_mutex);
            needLoad = !m_loaded;
        }
        if (needLoad)
        {
            LoadFromSettings(configPath);
        }

        {
            std::unique_lock lock(m_mutex);
            LookupSet const& set = isIp ? m_ips : m_domainsLower;
            if (set.find(key) != set.end())
            {
                return false;
            }
            m_items.push_back(std::move(normalized));
            RebuildLookupSetsUnsafe();
        }
        SaveToSettings(configPath);
        NotifyChanged();
        return true;
    }

    bool WhitelistManager::RemoveItem(std::wstring const& item, std::wstring const& configPath)
    {
        std::wstring normalized = NormalizeItem(item);
        if (normalized.empty()) return false;

        bool isIp = false;
        std::string key = MakeLookupKey(normalized, isIp);
        if (key.empty()) return false;

        bool needLoad = false;
        {
            std::shared_lock lock(m_mutex);
            needLoad = !m_loaded;
        }
        if (needLoad)
        {
            LoadFromSettings(configPath);
        }

        {
            std::unique_lock lock(m_mutex);
            size_t const before = m_items.size();

            auto it = std::find_if(m_items.begin(), m_items.end(), [&key](std::wstring const& s) {
                return LookupKeyOf(s) == key;
            });
            if (it != m_items.end())
            {
                m_items.erase(it);
            }
            else if (!isIp)
            {
                // The traffic log offers "remove" for a subdomain that is whitelisted because a parent
                // domain is listed (IsWhitelisted matches parents); remove the entries causing the match.
                m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&key](std::wstring const& s) {
                    bool sIsIp = false;
                    std::string k = MakeLookupKey(s, sIsIp);
                    return !sIsIp && !k.empty() && IsParentDomain(k, key);
                }), m_items.end());
            }

            if (m_items.size() == before)
            {
                return false;
            }
            RebuildLookupSetsUnsafe();
        }
        SaveToSettings(configPath);
        NotifyChanged();
        return true;
    }

    std::vector<std::wstring> WhitelistManager::GetItems() const
    {
        std::shared_lock lock(m_mutex);
        return m_items;
    }
}
