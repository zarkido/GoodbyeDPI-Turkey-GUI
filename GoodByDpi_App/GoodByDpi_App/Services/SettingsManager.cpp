#include "pch.h"
#include "SettingsManager.h"
#include "PingService.h"
#include "DpiEngine.h"
#include "AutoStartManager.h"
#include "WhitelistManager.h"
#include "CrashLogger.h"
#include "Utils/PathUtils.h"
#include "Utils/StringUtils.h"
#include <fstream>
#include <filesystem>
#include <iterator>
#include <algorithm>
#include <climits>
#include <cwchar>
#include <vector>

namespace GoodByDpi_App::Services
{
    namespace
    {
        std::wstring TrimLine(std::wstring const& s)
        {
            size_t b = 0;
            size_t e = s.size();
            while (b < e && (s[b] == L' ' || s[b] == L'\t' || s[b] == L'\r' || s[b] == L'\n' || s[b] == 0xFEFF)) ++b;
            while (e > b && (s[e - 1] == L' ' || s[e - 1] == L'\t' || s[e - 1] == L'\r' || s[e - 1] == L'\n')) --e;
            return s.substr(b, e - b);
        }

        bool IsSectionHeader(std::wstring const& trimmed)
        {
            return trimmed.size() >= 2 && trimmed.front() == L'[' && trimmed.back() == L']';
        }

        bool EqualsIgnoreCaseAscii(std::wstring const& a, std::wstring const& b)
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

        bool WriteBytesToFile(std::wstring const& file, std::string const& bytes, DWORD disposition)
        {
            HANDLE h = ::CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, disposition, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (h == INVALID_HANDLE_VALUE) return false;

            bool ok = true;
            size_t written = 0;
            while (ok && written < bytes.size())
            {
                DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - written, static_cast<size_t>(1) << 20));
                DWORD done = 0;
                if (!::WriteFile(h, bytes.data() + written, chunk, &done, nullptr) || done == 0)
                {
                    ok = false;
                }
                else
                {
                    written += done;
                }
            }
            if (ok && !::SetEndOfFile(h)) ok = false;
            if (ok && !::FlushFileBuffers(h)) ok = false;
            ::CloseHandle(h);
            return ok;
        }
    }

    std::mutex& SettingsFileMutex()
    {
        static std::mutex s_mutex;
        return s_mutex;
    }

    bool ReadSettingsFileLines(std::wstring const& path, std::vector<std::wstring>& outLines)
    {
        outLines.clear();
        if (path.empty()) return false;

        std::filesystem::path fsPath(path);
        std::error_code ec;
        if (!std::filesystem::exists(fsPath, ec))
        {
            // Not found is a valid, empty settings file; any other error means "could not read".
            return !ec;
        }

        std::string bytes;
        {
            std::ifstream in(fsPath, std::ios::binary);
            if (!in.is_open()) return false;
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            if (in.bad()) return false;
        }
        if (bytes.size() > static_cast<size_t>(INT_MAX)) return false;

        auto byteAt = [&bytes](size_t i) { return static_cast<unsigned int>(static_cast<unsigned char>(bytes[i])); };

        std::wstring text;
        if (bytes.size() >= 2 && byteAt(0) == 0xFF && byteAt(1) == 0xFE)
        {
            size_t n = (bytes.size() - 2) / 2;
            text.resize(n);
            for (size_t i = 0; i < n; ++i)
            {
                text[i] = static_cast<wchar_t>(byteAt(2 + 2 * i) | (byteAt(3 + 2 * i) << 8));
            }
        }
        else if (bytes.size() >= 2 && byteAt(0) == 0xFE && byteAt(1) == 0xFF)
        {
            size_t n = (bytes.size() - 2) / 2;
            text.resize(n);
            for (size_t i = 0; i < n; ++i)
            {
                text[i] = static_cast<wchar_t>((byteAt(2 + 2 * i) << 8) | byteAt(3 + 2 * i));
            }
        }
        else
        {
            size_t offset = (bytes.size() >= 3 && byteAt(0) == 0xEF && byteAt(1) == 0xBB && byteAt(2) == 0xBF) ? 3 : 0;
            char const* data = bytes.data() + offset;
            int len = static_cast<int>(bytes.size() - offset);
            if (len > 0)
            {
                int n = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, len, nullptr, 0);
                if (n > 0)
                {
                    text.resize(static_cast<size_t>(n));
                    ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, len, text.data(), n);
                }
                else
                {
                    // Older versions wrote the file through std::wofstream in the "C" locale,
                    // which stores each character as a single byte. Read it back the same way.
                    text.reserve(static_cast<size_t>(len));
                    for (int i = 0; i < len; ++i)
                    {
                        text.push_back(static_cast<wchar_t>(static_cast<unsigned char>(data[i])));
                    }
                }
            }
        }

        size_t start = 0;
        while (start < text.size())
        {
            size_t nl = text.find(L'\n', start);
            std::wstring line = (nl == std::wstring::npos) ? text.substr(start) : text.substr(start, nl - start);
            while (!line.empty() && line.back() == L'\r') line.pop_back();
            outLines.push_back(std::move(line));
            if (nl == std::wstring::npos) break;
            start = nl + 1;
        }
        return true;
    }

    bool WriteSettingsFileLines(std::wstring const& path, std::vector<std::wstring> const& lines)
    {
        if (path.empty()) return false;

        std::wstring text;
        for (auto const& l : lines)
        {
            text += l;
            text += L"\r\n";
        }
        std::string bytes = Utils::WideToUtf8(text);
        if (!text.empty() && bytes.empty()) return false;

        std::filesystem::path target(path);
        std::error_code ec;
        if (target.has_parent_path())
        {
            std::filesystem::create_directories(target.parent_path(), ec);
        }

        std::wstring tempPath = path + L".tmp";
        ::SetFileAttributesW(tempPath.c_str(), FILE_ATTRIBUTE_NORMAL);
        ::DeleteFileW(tempPath.c_str());
        if (WriteBytesToFile(tempPath, bytes, CREATE_ALWAYS))
        {
            if (::MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            {
                return true;
            }

            DWORD const blocking = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
            DWORD attrs = ::GetFileAttributesW(path.c_str());
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & blocking))
            {
                ::SetFileAttributesW(path.c_str(), attrs & ~blocking);
                if (::MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                {
                    return true;
                }
            }
            ::DeleteFileW(tempPath.c_str());
        }

        // Fallback: rewrite the file in place (e.g. the folder does not allow creating new files).
        if (WriteBytesToFile(path, bytes, OPEN_ALWAYS))
        {
            return true;
        }

        DWORD err = ::GetLastError();
        CrashLogger::Instance().LogMessage(L"SETTINGS", L"Failed to write settings file: " + path +
            L" (error " + std::to_wstring(err) + L")");
        return false;
    }

    SettingsManager& SettingsManager::Instance()
    {
        static SettingsManager s_instance;
        return s_instance;
    }

    SettingsManager::SettingsManager()
    {
        Initialize();
    }

    void SettingsManager::Initialize()
    {
        // Instance() already runs this from the constructor and App calls it again explicitly.
        // Run it once so settings are not re-read and the auto-start task is not re-registered.
        if (m_initialized.exchange(true)) return;

        LoadSettings();

        // Load the saved whitelist at startup, so it is shown in the UI and applied by the engine
        // before the first change (every change rewrites the [Whitelist] section from memory).
        // Created before DpiEngine so it outlives the engine's packet worker at exit.
        WhitelistManager::Instance();

        PingService::Instance().SetCountry(GetPingCountry());
        DpiEngine::Instance().SetPreset(GetPreset());

        if (GetAutoStart())
        {
            SyncAutoStartPath();
        }
    }

    AppLanguage SettingsManager::GetLanguage() const
    {
        std::shared_lock lock(m_mutex);
        return m_language;
    }

    void SettingsManager::SetLanguage(AppLanguage language)
    {
        {
            std::unique_lock lock(m_mutex);
            if (m_language == language) return;
            m_language = language;
        }
        SaveSettings();
        NotifyChanged();
    }

    bool SettingsManager::GetAutoStart() const
    {
        std::shared_lock lock(m_mutex);
        return m_autoStart;
    }

    void SettingsManager::SetAutoStart(bool autoStart)
    {
        {
            std::unique_lock lock(m_mutex);
            if (m_autoStart == autoStart) return;
            m_autoStart = autoStart;
        }
        AutoStartManager::SetAutoStart(autoStart);
        SaveSettings();
        NotifyChanged();
    }

    void SettingsManager::SyncAutoStartPath()
    {
        if (GetAutoStart())
        {
            AutoStartManager::SyncPath();
        }
    }

    DpiPreset SettingsManager::GetPreset() const
    {
        std::shared_lock lock(m_mutex);
        return m_preset;
    }

    void SettingsManager::SetPreset(DpiPreset preset)
    {
        {
            std::unique_lock lock(m_mutex);
            if (m_preset == preset) return;
            m_preset = preset;
        }
        SaveSettings();
        DpiEngine::Instance().SetPreset(preset);
        NotifyChanged();
    }

    std::wstring SettingsManager::GetPingCountry() const
    {
        std::shared_lock lock(m_mutex);
        return m_pingCountry;
    }

    void SettingsManager::SetPingCountry(std::wstring const& country)
    {
        {
            std::unique_lock lock(m_mutex);
            if (m_pingCountry == country) return;
            m_pingCountry = country;
        }
        SaveSettings();
        PingService::Instance().SetCountry(country);
        NotifyChanged();
    }

    void SettingsManager::RegisterSettingsChangedCallback(std::function<void()> callback)
    {
        std::unique_lock lock(m_mutex);
        m_callbacks.push_back(std::move(callback));
    }

    void SettingsManager::NotifyChanged()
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

    void SettingsManager::LoadSettings()
    {
        std::wstring configPath = Utils::GetSettingsFilePath();

        std::vector<std::wstring> lines;
        {
            std::lock_guard fileLock(SettingsFileMutex());
            if (!ReadSettingsFileLines(configPath, lines)) return;
        }

        // Parse into locals; a missing or malformed value keeps the current (default) one.
        AppLanguage language;
        bool autoStart;
        DpiPreset preset;
        std::wstring pingCountry;
        {
            std::shared_lock lock(m_mutex);
            language = m_language;
            autoStart = m_autoStart;
            preset = m_preset;
            pingCountry = m_pingCountry;
        }

        // Only keys in [General] (or before any section) are settings; other sections, such as
        // [Whitelist], must not be able to override them.
        bool inGeneral = true;
        for (auto const& raw : lines)
        {
            std::wstring line = TrimLine(raw);
            if (line.empty() || line.front() == L';' || line.front() == L'#') continue;

            if (IsSectionHeader(line))
            {
                inGeneral = EqualsIgnoreCaseAscii(line, L"[General]");
                continue;
            }
            if (!inGeneral) continue;

            size_t eq = line.find(L'=');
            if (eq == std::wstring::npos) continue;
            std::wstring key = TrimLine(line.substr(0, eq));
            std::wstring val = TrimLine(line.substr(eq + 1));

            if (EqualsIgnoreCaseAscii(key, L"Language"))
            {
                if (EqualsIgnoreCaseAscii(val, L"tr") || EqualsIgnoreCaseAscii(val, L"Turkish"))
                {
                    language = AppLanguage::Turkish;
                }
                else if (EqualsIgnoreCaseAscii(val, L"en") || EqualsIgnoreCaseAscii(val, L"English"))
                {
                    language = AppLanguage::English;
                }
            }
            else if (EqualsIgnoreCaseAscii(key, L"AutoStart"))
            {
                autoStart = (val == L"1" || EqualsIgnoreCaseAscii(val, L"true"));
            }
            else if (EqualsIgnoreCaseAscii(key, L"Preset"))
            {
                if (!val.empty())
                {
                    wchar_t* end = nullptr;
                    long p = std::wcstol(val.c_str(), &end, 10);
                    if (end && *end == L'\0' && p >= 0 && p <= 6)
                    {
                        preset = static_cast<DpiPreset>(p);
                    }
                }
            }
            else if (EqualsIgnoreCaseAscii(key, L"PingCountry"))
            {
                if (!val.empty())
                {
                    pingCountry = val;
                }
            }
        }

        std::unique_lock lock(m_mutex);
        m_language = language;
        m_autoStart = autoStart;
        m_preset = preset;
        m_pingCountry = pingCountry;
    }

    void SettingsManager::SaveSettings()
    {
        std::wstring configPath = Utils::GetSettingsFilePath();

        // Hold the file lock across read-modify-write so a concurrent whitelist save is not lost.
        std::lock_guard fileLock(SettingsFileMutex());

        std::vector<std::wstring> existing;
        if (!ReadSettingsFileLines(configPath, existing))
        {
            // Never overwrite a file that exists but could not be read: that would wipe the
            // whitelist and every other section in it.
            CrashLogger::Instance().LogMessage(L"SETTINGS", L"Settings not saved, could not read: " + configPath);
            return;
        }

        // Drop the old [General] section and any keys before the first section (LoadSettings
        // reads those as [General] too, so keeping them would override the values written here).
        std::vector<std::wstring> preserved;
        bool skippingGeneral = true;
        for (auto const& raw : existing)
        {
            std::wstring trimmed = TrimLine(raw);
            if (IsSectionHeader(trimmed))
            {
                skippingGeneral = EqualsIgnoreCaseAscii(trimmed, L"[General]");
                if (skippingGeneral) continue;
            }
            if (skippingGeneral) continue;
            preserved.push_back(raw);
        }

        std::vector<std::wstring> out;
        {
            std::shared_lock lock(m_mutex);
            out.push_back(L"[General]");
            out.push_back(std::wstring(L"Language=") + (m_language == AppLanguage::Turkish ? L"tr" : L"en"));
            out.push_back(std::wstring(L"AutoStart=") + (m_autoStart ? L"1" : L"0"));
            out.push_back(L"Preset=" + std::to_wstring(static_cast<int>(m_preset)));
            out.push_back(L"PingCountry=" + m_pingCountry);
        }
        if (!preserved.empty())
        {
            out.push_back(L"");
            out.insert(out.end(), preserved.begin(), preserved.end());
        }

        WriteSettingsFileLines(configPath, out);
    }
}
