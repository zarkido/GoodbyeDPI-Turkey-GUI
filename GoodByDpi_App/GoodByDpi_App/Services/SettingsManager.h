#pragma once
#include <string>
#include <functional>
#include <vector>
#include <shared_mutex>
#include <mutex>
#include <atomic>
#include "DpiEngine.h"
#include "LocalizationService.h"

namespace GoodByDpi_App::Services
{
    // settings.ini is shared by SettingsManager ([General]) and WhitelistManager ([Whitelist]).
    // Every read-modify-write of the file must hold SettingsFileMutex() for its whole duration,
    // otherwise one writer can silently drop the other's section. Lock order: this mutex first,
    // then any manager's own m_mutex.
    std::mutex& SettingsFileMutex();

    // Reads the file as text (UTF-8 with or without BOM, UTF-16 with BOM, or legacy 8-bit) and
    // returns its lines without line terminators. A missing file is a success with no lines.
    // Returns false only when the file exists but could not be read.
    bool ReadSettingsFileLines(std::wstring const& path, std::vector<std::wstring>& outLines);

    // Writes the lines as UTF-8 through a temporary file that then replaces the target, so a
    // failed or interrupted write never leaves a truncated settings file behind.
    bool WriteSettingsFileLines(std::wstring const& path, std::vector<std::wstring> const& lines);

    class SettingsManager
    {
    public:
        static SettingsManager& Instance();

        void Initialize();

        AppLanguage GetLanguage() const;
        void SetLanguage(AppLanguage language);

        bool GetAutoStart() const;
        void SetAutoStart(bool autoStart);
        void SyncAutoStartPath();

        DpiPreset GetPreset() const;
        void SetPreset(DpiPreset preset);

        std::wstring GetPingCountry() const;
        void SetPingCountry(std::wstring const& country);

        void RegisterSettingsChangedCallback(std::function<void()> callback);

        void SaveSettings();
        void LoadSettings();

    private:
        SettingsManager();
        ~SettingsManager() = default;
        SettingsManager(SettingsManager const&) = delete;
        SettingsManager& operator=(SettingsManager const&) = delete;

        void NotifyChanged();

        mutable std::shared_mutex m_mutex;
        AppLanguage m_language{ AppLanguage::English };
        bool m_autoStart{ false };
        DpiPreset m_preset{ DpiPreset::TurkTelekomDefault };
        std::wstring m_pingCountry{ L"TR" };
        std::vector<std::function<void()>> m_callbacks;
        std::atomic<bool> m_initialized{ false };
    };
}
