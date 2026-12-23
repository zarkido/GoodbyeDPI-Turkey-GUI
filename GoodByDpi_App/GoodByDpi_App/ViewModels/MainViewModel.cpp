#include "pch.h"
#include "MainViewModel.h"
#include "Services/SettingsManager.h"
#include "Services/PingService.h"
#include "Utils/PathUtils.h"
#include "Utils/StringUtils.h"

namespace GoodByDpi_App::ViewModels
{
    namespace
    {
        bool IsTrimChar(wchar_t c)
        {
            return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == 0x00A0 || c == 0x200B || c == 0xFEFF;
        }

        std::wstring ToLowerAsciiW(std::wstring s)
        {
            for (auto& c : s)
            {
                if (c >= L'A' && c <= L'Z')
                {
                    c = static_cast<wchar_t>(c - L'A' + L'a');
                }
            }
            return s;
        }

        bool IsIpLike(std::wstring const& s)
        {
            if (s.empty()) return false;
            for (wchar_t c : s)
            {
                if (!(c >= L'0' && c <= L'9') && c != L'.' && c != L':')
                {
                    return false;
                }
            }
            return true;
        }

        // Lower-cased host of a log target, for comparing it with whitelist entries.
        std::wstring ToHostKey(std::wstring const& raw)
        {
            size_t begin = 0;
            size_t end = raw.size();
            while (begin < end && IsTrimChar(raw[begin])) ++begin;
            while (end > begin && IsTrimChar(raw[end - 1])) --end;
            std::wstring s = ToLowerAsciiW(raw.substr(begin, end - begin));
            while (!s.empty() && s.back() == L'.')
            {
                s.pop_back();
            }
            return s;
        }
    }

    MainViewModel::MainViewModel()
    {
        try
        {
            m_settingsPath = Utils::GetSettingsFilePath();
        }
        catch (...)
        {
            m_settingsPath.clear();
        }

        std::weak_ptr<bool> alive = m_aliveToken;
        Services::LocalizationService::Instance().RegisterLanguageChangedCallback([this, alive](Services::AppLanguage) {
            if (auto token = alive.lock()) NotifyChanged();
        });
        Services::SettingsManager::Instance().RegisterSettingsChangedCallback([this, alive]() {
            if (auto token = alive.lock()) NotifyChanged();
        });
        Services::WhitelistManager::Instance().RegisterChangedCallback([this, alive]() {
            if (auto token = alive.lock()) NotifyChanged();
        });
        m_isRunning = Services::DpiEngine::Instance().IsRunning();
    }

    bool MainViewModel::IsRunning() const
    {
        // The engine can stop on its own after a fatal driver error; don't keep reporting "active".
        return m_isRunning && Services::DpiEngine::Instance().IsRunning();
    }

    void MainViewModel::SetRunning(bool running)
    {
        OnRunningStateApplied(ApplyEngineState(running));
    }

    bool MainViewModel::ApplyEngineState(bool running)
    {
        auto& engine = Services::DpiEngine::Instance();
        try
        {
            if (running)
            {
                engine.Start(Services::SettingsManager::Instance().GetPreset());
            }
            else
            {
                engine.Stop();
            }
        }
        catch (...)
        {
        }
        return engine.IsRunning();
    }

    void MainViewModel::OnRunningStateApplied(bool running)
    {
        m_isRunning = running;
        NotifyChanged();
    }

    void MainViewModel::ToggleRunning()
    {
        SetRunning(!m_isRunning);
    }

    Services::AppLanguage MainViewModel::GetCurrentLanguage() const
    {
        return Services::LocalizationService::Instance().GetCurrentLanguage();
    }

    void MainViewModel::SetLanguage(Services::AppLanguage lang)
    {
        Services::LocalizationService::Instance().SetLanguage(lang);
    }

    Services::DpiPreset MainViewModel::GetPreset() const
    {
        return Services::SettingsManager::Instance().GetPreset();
    }

    void MainViewModel::SetPreset(Services::DpiPreset preset)
    {
        if (preset == Services::SettingsManager::Instance().GetPreset())
        {
            return;
        }

        // SettingsManager::SetPreset() persists the preset and hands it to DpiEngine::SetPreset(),
        // which applies it to a running engine. The old code then also called DpiEngine::Start()
        // on the running engine, which is a no-op, so that call never did anything useful.
        try
        {
            Services::SettingsManager::Instance().SetPreset(preset);
        }
        catch (...)
        {
        }
        m_isRunning = Services::DpiEngine::Instance().IsRunning();
        NotifyChanged();
    }

    std::wstring MainViewModel::GetPresetName(Services::DpiPreset preset) const
    {
        std::wstring key = L"Preset_" + std::to_wstring(static_cast<int>(preset));
        return Services::LocalizationService::Instance().GetString(key);
    }

    std::wstring MainViewModel::GetPingCountry() const
    {
        return Services::SettingsManager::Instance().GetPingCountry();
    }

    void MainViewModel::SetPingCountry(std::wstring const& country)
    {
        Services::SettingsManager::Instance().SetPingCountry(country);
        Services::PingService::Instance().SetCountry(country);
        NotifyChanged();
    }

    std::vector<std::wstring> MainViewModel::GetWhitelistItems() const
    {
        return Services::WhitelistManager::Instance().GetItems();
    }

    bool MainViewModel::AddWhitelistItem(std::wstring const& item)
    {
        // WhitelistManager normalizes the entry (URL, host:port, case...) and rejects duplicates.
        bool res = false;
        try
        {
            res = Services::WhitelistManager::Instance().AddItem(item, m_settingsPath.empty() ? Utils::GetSettingsFilePath() : m_settingsPath);
        }
        catch (...)
        {
            res = false;
        }
        if (res) NotifyChanged();
        return res;
    }

    bool MainViewModel::RemoveWhitelistItem(std::wstring const& item)
    {
        bool res = false;
        try
        {
            res = Services::WhitelistManager::Instance().RemoveItem(item, m_settingsPath.empty() ? Utils::GetSettingsFilePath() : m_settingsPath);
        }
        catch (...)
        {
            res = false;
        }
        if (res) NotifyChanged();
        return res;
    }

    bool MainViewModel::RemoveWhitelistMatches(std::wstring const& target)
    {
        std::wstring const host = ToHostKey(target);
        if (host.empty()) return false;

        auto& manager = Services::WhitelistManager::Instance();
        std::wstring const cfg = m_settingsPath.empty() ? Utils::GetSettingsFilePath() : m_settingsPath;
        bool removedAny = false;
        try
        {
            for (auto const& existing : manager.GetItems())
            {
                std::wstring const entry = ToLowerAsciiW(existing);
                if (entry.empty()) continue;

                bool matches = (entry == host);
                if (!matches && !IsIpLike(entry) && host.size() > entry.size())
                {
                    size_t const offset = host.size() - entry.size();
                    matches = host[offset - 1] == L'.' && host.compare(offset, entry.size(), entry) == 0;
                }

                if (matches && manager.RemoveItem(existing, cfg))
                {
                    removedAny = true;
                }
            }
        }
        catch (...)
        {
        }
        if (removedAny) NotifyChanged();
        return removedAny;
    }

    bool MainViewModel::IsWhitelisted(std::wstring const& item) const
    {
        if (item.empty()) return false;
        std::string s = Utils::WideToUtf8(item);
        return Services::WhitelistManager::Instance().IsWhitelisted(s, s);
    }

    std::wstring MainViewModel::AppTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"AppTitle");
    }

    std::wstring MainViewModel::SettingsButtonText() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsButton");
    }

    std::wstring MainViewModel::TitleBarMinimize() const
    {
        return Services::LocalizationService::Instance().GetString(L"TitleBarMinimize");
    }

    std::wstring MainViewModel::TitleBarClose() const
    {
        return Services::LocalizationService::Instance().GetString(L"TitleBarClose");
    }

    std::wstring MainViewModel::StatusPillText() const
    {
        return Services::LocalizationService::Instance().GetString(m_isRunning ? L"StatusActive" : L"StatusDisabled");
    }

    std::wstring MainViewModel::SettingsTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsTitle");
    }

    std::wstring MainViewModel::SettingsLanguageLabel() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsLanguage");
    }

    std::wstring MainViewModel::SettingsLanguageDesc() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsLanguageDesc");
    }

    std::wstring MainViewModel::SettingsAutoStart() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsAutoStart");
    }

    std::wstring MainViewModel::SettingsAutoStartDesc() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsAutoStartDesc");
    }

    std::wstring MainViewModel::SettingsIspPreset() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsIspPreset");
    }

    std::wstring MainViewModel::SettingsIspPresetDesc() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsIspPresetDesc");
    }

    std::wstring MainViewModel::SettingsPingCountry() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsPingCountry");
    }

    std::wstring MainViewModel::SettingsPingCountryDesc() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsPingCountryDesc");
    }

    std::wstring MainViewModel::SettingsWhitelistTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsWhitelistTitle");
    }

    std::wstring MainViewModel::SettingsWhitelistDesc() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsWhitelistDesc");
    }

    std::wstring MainViewModel::SettingsWhitelistAddBtn() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsWhitelistAddBtn");
    }

    std::wstring MainViewModel::SettingsWhitelistPlaceholder() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsWhitelistPlaceholder");
    }

    std::wstring MainViewModel::SettingsWhitelistEmpty() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsWhitelistEmpty");
    }

    bool MainViewModel::GetAutoStart() const
    {
        return Services::SettingsManager::Instance().GetAutoStart();
    }

    void MainViewModel::SetAutoStart(bool autoStart)
    {
        Services::SettingsManager::Instance().SetAutoStart(autoStart);
    }

    std::wstring MainViewModel::CloseDialogTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"CloseDialogTitle");
    }

    std::wstring MainViewModel::CloseDialogMessage() const
    {
        return Services::LocalizationService::Instance().GetString(L"CloseDialogMessage");
    }

    std::wstring MainViewModel::CloseDialogMinimizeTray() const
    {
        return Services::LocalizationService::Instance().GetString(L"CloseDialogMinimizeTray");
    }

    std::wstring MainViewModel::CloseDialogExit() const
    {
        return Services::LocalizationService::Instance().GetString(L"CloseDialogExit");
    }

    std::wstring MainViewModel::CloseDialogCancel() const
    {
        return Services::LocalizationService::Instance().GetString(L"CloseDialogCancel");
    }

    std::wstring MainViewModel::TrayOpen() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayOpen");
    }

    std::wstring MainViewModel::TrayStart() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayStart");
    }

    std::wstring MainViewModel::TrayStop() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayStop");
    }

    std::wstring MainViewModel::TrayExit() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayExit");
    }

    std::wstring MainViewModel::TrayTip() const
    {
        return Services::LocalizationService::Instance().GetString(m_isRunning ? L"TrayTipActive" : L"TrayTipInactive");
    }

    std::wstring MainViewModel::TrayNotificationTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayNotificationTitle");
    }

    std::wstring MainViewModel::TrayNotificationBody() const
    {
        return Services::LocalizationService::Instance().GetString(L"TrayNotificationBody");
    }

    std::wstring MainViewModel::LogButtonText() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogButton");
    }

    std::wstring MainViewModel::LogTitle() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogTitle");
    }

    std::wstring MainViewModel::LogStatusProcessed() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogStatusProcessed");
    }

    std::wstring MainViewModel::LogStatusBypassed() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogStatusBypassed");
    }

    std::wstring MainViewModel::LogAddWhitelist() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogAddWhitelist");
    }

    std::wstring MainViewModel::LogRemoveWhitelist() const
    {
        return Services::LocalizationService::Instance().GetString(L"LogRemoveWhitelist");
    }

    std::wstring MainViewModel::UpdateAvailableText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateAvailable");
    }

    std::wstring MainViewModel::UpdateCheckingText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateChecking");
    }

    std::wstring MainViewModel::UpdateUpToDateText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateUpToDate");
    }

    std::wstring MainViewModel::UpdateNowText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateNow");
    }

    std::wstring MainViewModel::UpdateViewReleaseText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateViewRelease");
    }

    std::wstring MainViewModel::UpdateLaterText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateLater");
    }

    std::wstring MainViewModel::UpdateDownloadingText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateDownloading");
    }

    std::wstring MainViewModel::UpdateFailedText() const
    {
        return Services::LocalizationService::Instance().GetString(L"UpdateFailed");
    }

    std::wstring MainViewModel::SettingsCheckUpdatesText() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsCheckUpdates");
    }

    std::wstring MainViewModel::SettingsCheckUpdatesDescText() const
    {
        return Services::LocalizationService::Instance().GetString(L"SettingsCheckUpdatesDesc");
    }

    bool MainViewModel::HasUpdateAvailable() const
    {
        return m_updateInfo.isUpdateAvailable;
    }

    Services::UpdateInfo MainViewModel::GetUpdateInfo() const
    {
        return m_updateInfo;
    }

    void MainViewModel::SetUpdateInfo(Services::UpdateInfo const& info)
    {
        m_updateInfo = info;
        NotifyChanged();
    }

    void MainViewModel::RegisterPropertyChangedCallback(std::function<void()> callback)
    {
        m_callbacks.push_back(std::move(callback));
    }

    void MainViewModel::NotifyChanged()
    {
        // Iterate a copy: a callback may register another callback.
        auto const callbacks = m_callbacks;
        for (auto const& callback : callbacks)
        {
            if (callback)
            {
                callback();
            }
        }
    }
}
