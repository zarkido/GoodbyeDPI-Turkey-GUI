#include "pch.h"
#include "PathUtils.h"
#include <shlobj.h>
#include <vector>

namespace GoodByDpi_App::Utils
{
    std::filesystem::path GetExecutablePath()
    {
        // Grow the buffer so paths longer than MAX_PATH are not silently truncated.
        std::vector<wchar_t> buffer(MAX_PATH);
        for (int attempt = 0; attempt < 8; ++attempt)
        {
            DWORD len = ::GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
            if (len == 0)
            {
                return {};
            }
            if (len < buffer.size())
            {
                return std::filesystem::path(std::wstring(buffer.data(), len));
            }
            buffer.resize(buffer.size() * 2);
        }
        return {};
    }

    std::filesystem::path GetExecutableDirectory()
    {
        return GetExecutablePath().parent_path();
    }

    std::wstring GetLauncherExecutablePath()
    {
        wchar_t const* launcherEnv = _wgetenv(L"GOODBYDPI_LAUNCHER_EXE");
        std::error_code ec;
        if (launcherEnv && wcslen(launcherEnv) > 0 && std::filesystem::exists(launcherEnv, ec))
        {
            return std::wstring(launcherEnv);
        }
        return GetExecutablePath().wstring();
    }

    std::filesystem::path GetAppDataDirectory()
    {
        wchar_t const* appData = _wgetenv(L"APPDATA");
        std::filesystem::path dir;
        if (appData && wcslen(appData) > 0)
        {
            dir = std::filesystem::path(appData) / L"GoodByDpi";
        }
        else
        {
            PWSTR knownPath = nullptr;
            if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &knownPath)) && knownPath)
            {
                dir = std::filesystem::path(knownPath) / L"GoodByDpi";
                ::CoTaskMemFree(knownPath);
            }
            else
            {
                dir = GetExecutableDirectory() / L"GoodByDpi";
            }
        }

        std::error_code ec;
        std::filesystem::create_directories(dir, ec);

        return dir;
    }

    std::wstring GetSettingsFilePath()
    {
        auto configPath = GetAppDataDirectory() / L"settings.ini";
        std::error_code ec;
        if (!std::filesystem::exists(configPath, ec))
        {
            std::filesystem::path oldConfig = GetExecutableDirectory() / L"settings.ini";
            if (std::filesystem::exists(oldConfig, ec))
            {
                std::filesystem::copy_file(oldConfig, configPath, std::filesystem::copy_options::overwrite_existing, ec);
            }
        }
        return configPath.wstring();
    }

    std::wstring GetCrashLogFilePath()
    {
        return (GetAppDataDirectory() / L"crashlog.txt").wstring();
    }

    std::wstring GetPermanentLauncherPath()
    {
        return (GetAppDataDirectory() / L"app" / L"GoodByDpi.exe").wstring();
    }
}
