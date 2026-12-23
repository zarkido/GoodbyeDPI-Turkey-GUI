#include "pch.h"
#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif
#include "Utils/PathUtils.h"
#include "Utils/UiUtils.h"
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Text.h>
#include <microsoft.ui.xaml.window.h>
#include <winuser.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <filesystem>
#include <cmath>
#include <algorithm>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;
using namespace ::GoodByDpi_App::Services;
using namespace ::GoodByDpi_App::UI::Components;
using namespace ::GoodByDpi_App::Utils;

namespace winrt::GoodByDpi_App::implementation
{
    namespace
    {
        constexpr size_t kMaxLogCards = 100;
        constexpr size_t kMaxPendingLogUpdates = 1000;
    }

    MainWindow::MainWindow()
    {
        InitializeComponent();

        m_dispatcherQueue = winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();

        auto windowNative = this->try_as<::IWindowNative>();
        if (windowNative)
        {
            HWND hwnd{ nullptr };
            windowNative->get_WindowHandle(&hwnd);
            m_hwnd = hwnd;
        }

        InitializeWindowPresenter();

        m_restoreMsg = ::RegisterWindowMessageW(L"GoodByDpi_RestoreInstance");
        ::ChangeWindowMessageFilterEx(static_cast<HWND>(m_hwnd), m_restoreMsg, MSGFLT_ALLOW, nullptr);
        ::SetWindowSubclass(static_cast<HWND>(m_hwnd), MainWindowSubclassProc, 2, reinterpret_cast<DWORD_PTR>(this));

        AppTitleBar().DoubleTapped([](auto const&, Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const& e) {
            e.Handled(true);
        });
        TitleDragArea().DoubleTapped([](auto const&, Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const& e) {
            e.Handled(true);
        });

        m_windowResizeTimer = DispatcherTimer();
        m_windowResizeTimer.Interval(std::chrono::milliseconds(16));
        m_windowResizeTimer.Tick({ this, &MainWindow::OnWindowResizeTimerTick });

        m_trimTimer = DispatcherTimer();
        m_trimTimer.Interval(std::chrono::milliseconds(400));
        m_trimTimer.Tick([this](auto const&, auto const&) {
            if (m_trimTimer && m_trimTimer.IsEnabled())
            {
                m_trimTimer.Stop();
            }
            if (!m_isWindowVisible && !m_isExiting)
            {
                ::SetProcessWorkingSetSize(::GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
            }
        });

        m_viewModel = std::make_shared<::GoodByDpi_App::ViewModels::MainViewModel>();

        InitializeComponents();
        InitializeTrayIcon();

        AppTitleBar().Loaded([this](IInspectable const&, RoutedEventArgs const&) {
            UpdateTitleBarRegions();
        });
        AppTitleBar().SizeChanged([this](IInspectable const&, SizeChangedEventArgs const&) {
            UpdateTitleBarRegions();
        });
        this->AppWindow().Changed([this](Microsoft::UI::Windowing::AppWindow const&, Microsoft::UI::Windowing::AppWindowChangedEventArgs const&) {
            UpdateTitleBarRegions();
        });
        UpdateTitleBarRegions();

        // Closing through Alt+F4 or the taskbar bypasses ExitApplication(); make sure the engine,
        // timers and tray icon are shut down in that case too.
        this->Closed([this](IInspectable const&, WindowEventArgs const&) {
            ShutdownServices();
        });

        // The service singletons outlive this window and call back on worker threads. Those
        // callbacks must not touch the window from the worker thread, and must not keep a raw
        // pointer to it: they capture a weak reference and the (agile) dispatcher queue only.
        auto const weak = get_weak();
        auto const dispatcher = m_dispatcherQueue;

        PingService::Instance().RegisterPingUpdatedCallback([weak, dispatcher](int euMs, int countryMs) {
            if (!dispatcher) return;
            try
            {
                dispatcher.TryEnqueue([weak, euMs, countryMs]() {
                    auto self = weak.get();
                    if (!self || self->m_isExiting) return;
                    try
                    {
                        if (self->EuPingBlock())
                        {
                            self->EuPingBlock().Text(L"DE: " + (euMs >= 0 ? std::to_wstring(euMs) + L" ms" : L"-- ms"));
                        }
                        if (self->CountryPingBlock() && self->m_viewModel)
                        {
                            std::wstring code = self->m_viewModel->GetPingCountry();
                            self->CountryPingBlock().Text(code + L": " + (countryMs >= 0 ? std::to_wstring(countryMs) + L" ms" : L"-- ms"));
                        }
                    }
                    catch (...)
                    {
                    }
                });
            }
            catch (...)
            {
            }
        });

        std::wstring savedCountry = m_viewModel->GetPingCountry();
        PingService::Instance().SetCountry(savedCountry);
        PingService::Instance().Start();
        if (CountryPingBlock())
        {
            CountryPingBlock().Text(savedCountry + L": -- ms");
        }

        auto const logQueue = m_logQueue;
        auto const scheduleLogDrain = [weak, dispatcher, logQueue]() {
            bool queued = false;
            if (dispatcher)
            {
                try
                {
                    queued = dispatcher.TryEnqueue([weak]() {
                        if (auto self = weak.get())
                        {
                            self->DrainPendingLogs();
                        }
                    });
                }
                catch (...)
                {
                    queued = false;
                }
            }
            if (!queued)
            {
                std::lock_guard lock(logQueue->mutex);
                logQueue->drainScheduled = false;
            }
        };

        TrafficLogger::Instance().RegisterLogAddedCallback([logQueue, scheduleLogDrain](ConnectionLogItem const& logItem) {
            if (!logQueue->streaming.load()) return;
            bool schedule = false;
            {
                std::lock_guard lock(logQueue->mutex);
                logQueue->added.push_back(logItem);
                while (logQueue->added.size() > kMaxLogCards)
                {
                    logQueue->added.pop_front();
                }
                if (!logQueue->drainScheduled)
                {
                    logQueue->drainScheduled = true;
                    schedule = true;
                }
            }
            if (schedule)
            {
                scheduleLogDrain();
            }
        });

        TrafficLogger::Instance().RegisterLogUpdatedCallback([logQueue, scheduleLogDrain](uint64_t id, std::wstring const& newTarget) {
            if (!logQueue->streaming.load()) return;
            bool schedule = false;
            {
                std::lock_guard lock(logQueue->mutex);
                logQueue->updated.emplace_back(id, newTarget);
                while (logQueue->updated.size() > kMaxPendingLogUpdates)
                {
                    logQueue->updated.pop_front();
                }
                if (!logQueue->drainScheduled)
                {
                    logQueue->drainScheduled = true;
                    schedule = true;
                }
            }
            if (schedule)
            {
                scheduleLogDrain();
            }
        });

        m_scrollInactivityTimer = DispatcherTimer();
        m_scrollInactivityTimer.Interval(std::chrono::seconds(5));
        m_scrollInactivityTimer.Tick({ this, &MainWindow::OnScrollInactivityTimerTick });

        if (LogScrollViewer())
        {
            LogScrollViewer().ViewChanging([this](auto const&, auto const&) { OnScrollInteraction(); });
            LogScrollViewer().ViewChanged([this](auto const&, auto const&) { OnScrollInteraction(); });
            LogScrollViewer().PointerWheelChanged([this](auto const&, auto const&) { OnScrollInteraction(); });
            LogScrollViewer().PointerPressed([this](auto const&, auto const&) { OnScrollInteraction(); });
        }

        // View-model notifications can come in bursts (one user action raises several) and may be
        // raised from inside a control's own event handler. Coalesce them into one refresh that
        // runs on the UI thread after the current handler has returned.
        m_viewModel->RegisterPropertyChangedCallback([this]() {
            ScheduleViewModelRefresh();
        });

        UpdateLocalizedStrings();
        UpdateStatusDisplay();
        UpdateTrayTooltip();
        CheckForUpdates(false);
    }

    void MainWindow::InitializeWindowPresenter()
    {
        auto presenter = this->AppWindow().Presenter().as<Microsoft::UI::Windowing::OverlappedPresenter>();
        if (presenter)
        {
            presenter.IsResizable(false);
            presenter.IsMaximizable(false);
            presenter.SetBorderAndTitleBar(true, false);
        }
        this->ExtendsContentIntoTitleBar(true);

        LONG_PTR style = ::GetWindowLongPtrW(static_cast<HWND>(m_hwnd), GWL_STYLE);
        style &= ~WS_MAXIMIZEBOX;
        ::SetWindowLongPtrW(static_cast<HWND>(m_hwnd), GWL_STYLE, style);

        int borderX = GetWindowBorderX(static_cast<HWND>(m_hwnd));
        UINT dpi = ::GetDpiForWindow(static_cast<HWND>(m_hwnd));
        if (dpi == 0) dpi = 96;
        this->AppWindow().Resize({ ::MulDiv(1200, dpi, 96) + borderX, ::MulDiv(700, dpi, 96) });

        std::filesystem::path icoPath = ::GoodByDpi_App::Utils::GetExecutableDirectory() / L"Assets" / L"app.ico";
        if (!std::filesystem::exists(icoPath))
        {
            icoPath = ::GoodByDpi_App::Utils::GetExecutableDirectory() / L"app.ico";
        }
        if (std::filesystem::exists(icoPath))
        {
            this->AppWindow().SetIcon(icoPath.c_str());
        }
    }

    void MainWindow::InitializeComponents()
    {
        m_settingsBtn.Initialize(this->SettingsButton(), this->SettingsIcon());
        m_settingsBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(0, 0, 0, 0),
            Microsoft::UI::ColorHelper::FromArgb(200, 30, 41, 59),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 248, 250, 252));
        m_settingsBtn.SetOnClick([this]() {
            this->SettingsOverlay().Visibility(Visibility::Visible);
            m_autoStartToggle.SetIsOn(m_viewModel->GetAutoStart(), false);
        });

        m_minimizeBtn.Initialize(this->MinimizeButton(), this->MinimizeIcon());
        m_minimizeBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(0, 0, 0, 0),
            Microsoft::UI::ColorHelper::FromArgb(200, 30, 41, 59),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 248, 250, 252));
        m_minimizeBtn.SetOnClick([this]() {
            auto presenter = this->AppWindow().Presenter().try_as<Microsoft::UI::Windowing::OverlappedPresenter>();
            if (presenter)
            {
                presenter.Minimize();
                this->OnWindowHiddenToTray();
            }
        });

        m_closeBtn.Initialize(this->CloseButton(), this->CloseIcon());
        m_closeBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(0, 0, 0, 0),
            Microsoft::UI::ColorHelper::FromArgb(230, 220, 38, 38),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 255, 255, 255));
        m_closeBtn.SetOnClick([this]() {
            this->ShowCloseConfirmation();
        });

        m_logToggleBtn.Initialize(this->LogToggleButton(), this->LogToggleIcon(), this->LogToggleText());
        m_logToggleBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(255, 16, 23, 38),
            Microsoft::UI::ColorHelper::FromArgb(255, 30, 41, 59),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 248, 250, 252));
        m_logToggleBtn.SetBorders(
            Microsoft::UI::ColorHelper::FromArgb(255, 31, 41, 61),
            Microsoft::UI::ColorHelper::FromArgb(255, 51, 65, 85));
        m_logToggleBtn.SetActiveColors(
            Microsoft::UI::ColorHelper::FromArgb(255, 3, 105, 161),
            Microsoft::UI::ColorHelper::FromArgb(255, 56, 189, 248),
            Microsoft::UI::ColorHelper::FromArgb(255, 255, 255, 255));
        m_logToggleBtn.SetOnClick([this]() {
            this->ToggleLogPanel();
        });

        m_logClearBtn.Initialize(this->LogClearBtn(), this->LogClearIcon(), this->LogClearText());
        m_logClearBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(255, 16, 23, 38),
            Microsoft::UI::ColorHelper::FromArgb(255, 30, 41, 59),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 56, 189, 248));
        m_logClearBtn.SetBorders(
            Microsoft::UI::ColorHelper::FromArgb(255, 31, 41, 61),
            Microsoft::UI::ColorHelper::FromArgb(255, 56, 189, 248));
        m_logClearBtn.SetOnClick([this]() {
            TrafficLogger::Instance().Clear();
            ClearLogVisuals();
        });

        m_settingsCloseBtn.Initialize(this->SettingsModalCloseIconBtn(), nullptr);
        m_settingsCloseBtn.SetColors(
            Microsoft::UI::ColorHelper::FromArgb(0, 0, 0, 0),
            Microsoft::UI::ColorHelper::FromArgb(255, 31, 41, 61),
            Microsoft::UI::ColorHelper::FromArgb(255, 148, 163, 184),
            Microsoft::UI::ColorHelper::FromArgb(255, 248, 250, 252));
        m_settingsCloseBtn.SetOnClick([this]() {
            CloseSettingsModal();
        });

        m_updateBadgeBtn.Initialize(this->UpdateBadgeButton(), nullptr, this->UpdateBadgeText());
        m_updateBadgeBtn.SetColors(
            ColorRgb(2, 132, 199),
            ColorRgb(3, 105, 161),
            ColorRgb(255, 255, 255),
            ColorRgb(255, 255, 255));
        m_updateBadgeBtn.SetBorders(
            ColorRgb(56, 189, 248),
            ColorRgb(125, 211, 252));
        m_updateBadgeBtn.SetOnClick([this]() {
            if (m_viewModel)
            {
                ShowUpdateDialog(m_viewModel->GetUpdateInfo());
            }
        });

        m_settingsCheckUpdateBtn.Initialize(this->SettingsCheckUpdateBtn(), this->SettingsCheckUpdateIcon(), this->SettingsCheckUpdateBtnText());
        m_settingsCheckUpdateBtn.SetColors(
            ColorRgb(22, 34, 56),
            ColorRgb(30, 58, 95),
            ColorRgb(56, 189, 248),
            ColorRgb(125, 211, 252));
        m_settingsCheckUpdateBtn.SetBorders(
            ColorRgb(45, 59, 85),
            ColorRgb(56, 189, 248));
        m_settingsCheckUpdateBtn.SetOnClick([this]() {
            CheckForUpdates(true);
        });

        m_autoStartToggle.Initialize(this->AutoStartRow(), this->AutoStartToggle(), this->AutoStartKnob());
        m_autoStartToggle.SetIsOn(m_viewModel->GetAutoStart(), false);
        m_autoStartToggle.SetOnToggled([this](bool isOn) {
            try
            {
                m_viewModel->SetAutoStart(isOn);
            }
            catch (...)
            {
            }
        });

        m_presetDropdown.Initialize(this->PresetSelectTrigger(), this->PresetSelectedText(), this->PresetSelectChevron(), 462.0);
        m_presetDropdown.SetOnSelectionChanged([this](std::wstring const& tag) {
            int p = _wtoi(tag.c_str());
            if (p < 0 || p > 6) return;
            try
            {
                m_viewModel->SetPreset(static_cast<DpiPreset>(p));
            }
            catch (...)
            {
            }
        });

        m_pingCountryDropdown.Initialize(this->PingCountrySelectTrigger(), this->PingCountrySelectedText(), this->PingCountrySelectChevron(), 462.0);
        m_pingCountryDropdown.SetOnSelectionChanged([this](std::wstring const& tag) {
            m_viewModel->SetPingCountry(tag);
            if (this->CountryPingBlock())
            {
                this->CountryPingBlock().Text(tag + L": -- ms");
            }
        });

        m_langDropdown.Initialize(this->LanguageSelectTrigger(), this->LanguageSelectedText(), this->LanguageSelectChevron(), 462.0);
        m_langDropdown.SetOnSelectionChanged([this](std::wstring const& tag) {
            auto lang = (tag == L"TR") ? AppLanguage::Turkish : AppLanguage::English;
            m_viewModel->SetLanguage(lang);
        });

        m_whitelistView.Initialize(this->WhitelistItemsList(), this->WhitelistInputBox(), this->WhitelistAddBtn(), this->WhitelistAddBtnText());
        m_whitelistView.SetOnAdd([this](std::wstring const& item) {
            try
            {
                m_viewModel->AddWhitelistItem(item);
                RefreshWhitelistView();
            }
            catch (...)
            {
            }
        });
        m_whitelistView.SetOnDelete([this](std::wstring const& item) {
            try
            {
                m_viewModel->RemoveWhitelistItem(item);
                RefreshWhitelistView();
            }
            catch (...)
            {
            }
        });
    }

    void MainWindow::ActionRing_StateToggled(IInspectable const&, bool const& isActive)
    {
        RequestRunningState(isActive);
    }

    winrt::fire_and_forget MainWindow::RequestRunningState(bool desired)
    {
        if (!m_viewModel || m_isExiting) co_return;

        if (m_isServiceTransitioning)
        {
            // A start/stop is already in flight (double click, tray toggle during a click...).
            // Ignore the request and put the ring back to the state being applied.
            UpdateStatusDisplay();
            co_return;
        }

        if (desired == m_viewModel->IsRunning() && desired == DpiEngine::Instance().IsRunning())
        {
            UpdateStatusDisplay();
            co_return;
        }

        m_isServiceTransitioning = true;
        m_transitionTarget = desired;
        UpdateStatusDisplay();

        auto const weak = get_weak();
        auto const dispatcher = m_dispatcherQueue;

        // Starting/stopping the engine loads the driver, talks to the service manager, flushes the
        // DNS cache and joins the packet thread; do it off the UI thread so the window never freezes.
        // Nothing below touches `this`.
        co_await winrt::resume_background();

        bool const running = ::GoodByDpi_App::ViewModels::MainViewModel::ApplyEngineState(desired);

        if (dispatcher)
        {
            try
            {
                dispatcher.TryEnqueue([weak, running]() {
                    if (auto self = weak.get())
                    {
                        self->OnRunningStateApplied(running);
                    }
                });
            }
            catch (...)
            {
            }
        }
    }

    void MainWindow::OnRunningStateApplied(bool running)
    {
        m_isServiceTransitioning = false;
        if (m_isExiting)
        {
            // The window was closed while the engine was starting: don't leave it running.
            if (running)
            {
                try
                {
                    DpiEngine::Instance().Stop();
                }
                catch (...)
                {
                }
            }
            return;
        }

        try
        {
            if (m_viewModel)
            {
                m_viewModel->OnRunningStateApplied(running);
            }
            UpdateStatusDisplay();
            UpdateTrayTooltip();
        }
        catch (...)
        {
        }
    }

    void MainWindow::ScheduleViewModelRefresh()
    {
        if (m_isExiting) return;
        if (m_refreshPending.exchange(true)) return;

        bool queued = false;
        auto const dispatcher = m_dispatcherQueue;
        if (dispatcher)
        {
            auto const weak = get_weak();
            try
            {
                queued = dispatcher.TryEnqueue([weak]() {
                    if (auto self = weak.get())
                    {
                        self->RunViewModelRefresh();
                    }
                });
            }
            catch (...)
            {
                queued = false;
            }
        }

        if (!queued)
        {
            m_refreshPending = false;
        }
    }

    void MainWindow::RunViewModelRefresh()
    {
        m_refreshPending = false;
        if (m_isExiting || !m_viewModel) return;
        try
        {
            UpdateLocalizedStrings();
            UpdateStatusDisplay();
            UpdateTrayTooltip();
        }
        catch (...)
        {
        }
    }

    void MainWindow::SettingsBackdrop_PointerPressed(IInspectable const&, Input::PointerRoutedEventArgs const& e)
    {
        e.Handled(true);
        CloseSettingsModal();
    }

    void MainWindow::UpdateLocalizedStrings()
    {
        this->Title(m_viewModel->AppTitle());
        AppTitleBlock().Text(m_viewModel->AppTitle());
        PillText().Text(m_viewModel->StatusPillText());
        LogToggleText().Text(m_viewModel->LogButtonText());
        LogPanelTitleBlock().Text(m_viewModel->LogTitle());
        LogClearText().Text(m_viewModel->GetCurrentLanguage() == AppLanguage::Turkish ? L"Temizle" : L"Clear");

        SettingsModalTitle().Text(m_viewModel->SettingsTitle());
        SettingsIspTitle().Text(m_viewModel->SettingsIspPreset());
        SettingsIspDesc().Text(m_viewModel->SettingsIspPresetDesc());

        SettingsPingCountryTitle().Text(m_viewModel->SettingsPingCountry());
        SettingsPingCountryDesc().Text(m_viewModel->SettingsPingCountryDesc());

        SettingsLangTitle().Text(m_viewModel->SettingsLanguageLabel());
        SettingsLangDesc().Text(m_viewModel->SettingsLanguageDesc());
        SettingsAutoStartTitle().Text(m_viewModel->SettingsAutoStart());
        SettingsAutoStartDesc().Text(m_viewModel->SettingsAutoStartDesc());
        {
            // Only resync when the state really differs: forcing it on every refresh cut the
            // toggle's own animation short right after the user clicked it.
            bool const autoStart = m_viewModel->GetAutoStart();
            if (m_autoStartToggle.IsOn() != autoStart)
            {
                m_autoStartToggle.SetIsOn(autoStart, false);
            }
        }

        SettingsWhitelistTitleBlock().Text(m_viewModel->SettingsWhitelistTitle());
        SettingsWhitelistDescBlock().Text(m_viewModel->SettingsWhitelistDesc());
        m_whitelistView.SetAddButtonText(m_viewModel->SettingsWhitelistAddBtn());
        m_whitelistView.SetInputPlaceholder(m_viewModel->SettingsWhitelistPlaceholder());

        // Rebuilding the three flyouts creates every item element again; their texts only depend on
        // the language, so rebuild them only when it changed (this runs on every notification).
        int const languageKey = static_cast<int>(m_viewModel->GetCurrentLanguage());
        bool const languageChanged = (languageKey != m_lastLocalizedLanguage);
        m_lastLocalizedLanguage = languageKey;

        bool isTr = (m_viewModel->GetCurrentLanguage() == AppLanguage::Turkish);
        if (languageChanged)
        {
            m_presetDropdown.SetItems({
                { L"0", L"DEF", m_viewModel->GetPresetName(DpiPreset::TurkTelekomDefault) },
                { L"1", L"ALT 1", m_viewModel->GetPresetName(DpiPreset::SuperonlineAlt1) },
                { L"2", L"ALT 2", m_viewModel->GetPresetName(DpiPreset::SuperonlineAlt2) },
                { L"3", L"ALT 3", m_viewModel->GetPresetName(DpiPreset::SuperonlineAlt3) },
                { L"4", L"ALT 4", m_viewModel->GetPresetName(DpiPreset::SuperonlineAlt4) },
                { L"5", L"ALT 5", m_viewModel->GetPresetName(DpiPreset::VodafoneAlt5) },
                { L"6", L"ALT 6", m_viewModel->GetPresetName(DpiPreset::VodafoneAlt6) }
            });

            m_pingCountryDropdown.SetItems({
                { L"TR", L"TR", isTr ? L"Türkiye (İstanbul - 195.175.39.39)" : L"Turkey (Istanbul - 195.175.39.39)" },
                { L"UK", L"UK", isTr ? L"Birleşik Krallık (Londra - 8.8.4.4)" : L"United Kingdom (London - 8.8.4.4)" },
                { L"US", L"US", isTr ? L"Amerika Birleşik Devletleri (1.1.1.1)" : L"United States (1.1.1.1)" }
            });

            m_langDropdown.SetItems({
                { L"EN", L"EN", L"English (US)" },
                { L"TR", L"TR", L"Türkçe (TR)" }
            });
        }
        m_presetDropdown.SetSelectedItem(std::to_wstring(static_cast<int>(m_viewModel->GetPreset())));
        m_pingCountryDropdown.SetSelectedItem(m_viewModel->GetPingCountry());
        m_langDropdown.SetSelectedItem(isTr ? L"TR" : L"EN");

        RefreshWhitelistView();

        SettingsUpdateTitle().Text(m_viewModel->SettingsCheckUpdatesText());
        SettingsUpdateDesc().Text(m_viewModel->SettingsCheckUpdatesDescText());
        if (!m_isCheckingUpdates)
        {
            // Don't overwrite the "checking..." label of a manual check that is still running.
            SettingsCheckUpdateBtnText().Text(isTr ? L"Denetle" : L"Check");
        }

        if (m_viewModel && m_viewModel->HasUpdateAvailable())
        {
            UpdateBadgeText().Text(m_viewModel->GetUpdateInfo().latestVersion);
            UpdateBadgeButton().Visibility(Visibility::Visible);
        }
        else
        {
            UpdateBadgeButton().Visibility(Visibility::Collapsed);
        }

        if (languageChanged)
        {
            Controls::ToolTipService::SetToolTip(SettingsButton(), box_value(m_viewModel->SettingsButtonText()));
            Controls::ToolTipService::SetToolTip(MinimizeButton(), box_value(m_viewModel->TitleBarMinimize()));
            Controls::ToolTipService::SetToolTip(CloseButton(), box_value(m_viewModel->TitleBarClose()));
            Controls::ToolTipService::SetToolTip(UpdateBadgeButton(), box_value(m_viewModel->UpdateAvailableText()));
        }
    }

    void MainWindow::UpdateStatusDisplay()
    {
        PillText().Text(m_viewModel->StatusPillText());
        if (m_viewModel->IsRunning())
        {
            StatusPill().Background(SolidBrush(255, 6, 78, 59));
            StatusPill().BorderBrush(SolidBrush(255, 16, 185, 129));
            PillDot().Fill(SolidBrush(255, 52, 211, 153));
            PillText().Foreground(SolidBrush(255, 167, 243, 208));
        }
        else
        {
            StatusPill().Background(SolidBrush(255, 69, 10, 10));
            StatusPill().BorderBrush(SolidBrush(255, 153, 27, 27));
            PillDot().Fill(SolidBrush(255, 239, 68, 68));
            PillText().Foreground(SolidBrush(255, 252, 165, 165));
        }
        // While a start/stop is in flight the ring shows the state being applied.
        bool const ringActive = m_isServiceTransitioning ? m_transitionTarget : m_viewModel->IsRunning();
        if (this->ActionRing().IsActive() != ringActive)
        {
            this->ActionRing().IsActive(ringActive);
        }
        if (!m_isWindowVisible)
        {
            // IsActive() restarts the ring's 60 fps animation timer; keep it paused while hidden.
            this->ActionRing().PauseAnimation();
        }
    }

    void MainWindow::ToggleLogPanel()
    {
        m_isLogOpen = !m_isLogOpen;
        UpdateLogStreamingState();
        m_logToggleBtn.SetActive(m_isLogOpen);
        m_targetWindowWidth = m_isLogOpen ? 1600.0 : 1200.0;
        if (m_isLogOpen)
        {
            PopulateInitialLogs();
        }
        else
        {
            ClearLogVisuals();
            ::SetProcessWorkingSetSize(::GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
        }
        if (!m_windowResizeTimer.IsEnabled())
        {
            m_windowResizeTimer.Start();
        }
    }

    void MainWindow::PopulateInitialLogs()
    {
        ClearLogVisuals();
        auto logs = TrafficLogger::Instance().GetLogs();
        // Only the newest kMaxLogCards cards are kept; don't build cards that would be removed at once.
        size_t const first = logs.size() > kMaxLogCards ? logs.size() - kMaxLogCards : 0;
        for (size_t i = first; i < logs.size(); ++i)
        {
            AppendLogCard(logs[i]);
        }
    }

    void MainWindow::OnWindowResizeTimerTick(IInspectable const&, IInspectable const&)
    {
        if (m_isExiting)
        {
            m_windowResizeTimer.Stop();
            return;
        }
        int borderX = GetWindowBorderX(static_cast<HWND>(m_hwnd));
        UINT dpi = ::GetDpiForWindow(static_cast<HWND>(m_hwnd));
        if (dpi == 0) dpi = 96;

        double diff = m_targetWindowWidth - m_currentWindowWidth;
        if (std::abs(diff) < 1.0)
        {
            m_currentWindowWidth = m_targetWindowWidth;
            this->AppWindow().Resize({ ::MulDiv(static_cast<int>(m_targetWindowWidth), dpi, 96) + borderX, ::MulDiv(700, dpi, 96) });
            m_windowResizeTimer.Stop();
        }
        else
        {
            m_currentWindowWidth += diff * 0.25;
            this->AppWindow().Resize({ ::MulDiv(static_cast<int>(m_currentWindowWidth), dpi, 96) + borderX, ::MulDiv(700, dpi, 96) });
        }
        UpdateTitleBarRegions();
    }

    void MainWindow::OnScrollInteraction()
    {
        if (!LogScrollViewer()) return;

        double offset = LogScrollViewer().VerticalOffset();
        double scrollable = LogScrollViewer().ScrollableHeight();

        if (scrollable > 0 && offset >= scrollable - 15.0)
        {
            m_lastScrollInteractionTime = std::chrono::steady_clock::time_point{};
            if (m_scrollInactivityTimer && m_scrollInactivityTimer.IsEnabled())
            {
                m_scrollInactivityTimer.Stop();
            }
            return;
        }

        m_lastScrollInteractionTime = std::chrono::steady_clock::now();
        if (m_scrollInactivityTimer)
        {
            m_scrollInactivityTimer.Stop();
            m_scrollInactivityTimer.Start();
        }
    }

    void MainWindow::OnScrollInactivityTimerTick(IInspectable const&, IInspectable const&)
    {
        if (m_scrollInactivityTimer)
        {
            m_scrollInactivityTimer.Stop();
        }
        m_lastScrollInteractionTime = std::chrono::steady_clock::time_point{};
        if (LogScrollViewer())
        {
            LogScrollViewer().ChangeView(nullptr, LogScrollViewer().ScrollableHeight(), nullptr);
        }
    }

    void MainWindow::UpdateTitleBarRegions()
    {
        if (!m_hwnd || m_isExiting) return;
        try
        {
            auto nonClientInputSrc = winrt::Microsoft::UI::Input::InputNonClientPointerSource::GetForWindowId(this->AppWindow().Id());
            if (!nonClientInputSrc) return;

            UINT dpi = ::GetDpiForWindow(static_cast<HWND>(m_hwnd));
            if (dpi == 0) dpi = 96;

            int titleBarHeightPx = ::MulDiv(50, dpi, 96);
            auto size = this->AppWindow().Size();

            int mainAreaWidthPx = ::MulDiv(1200, dpi, 96);
            int buttonAreaWidthPx = ::MulDiv(170, dpi, 96);
            int caption1Width = mainAreaWidthPx - buttonAreaWidthPx;
            if (caption1Width < 0) caption1Width = 0;

            std::vector<winrt::Windows::Graphics::RectInt32> captionRects;
            captionRects.push_back({ 0, 0, caption1Width, titleBarHeightPx });

            if (size.Width > mainAreaWidthPx)
            {
                int logCaptionWidth = size.Width - mainAreaWidthPx;
                captionRects.push_back({ mainAreaWidthPx, 0, logCaptionWidth, titleBarHeightPx });
            }

            winrt::Windows::Graphics::RectInt32 passthroughRect{ caption1Width, 0, buttonAreaWidthPx, titleBarHeightPx };

            nonClientInputSrc.SetRegionRects(winrt::Microsoft::UI::Input::NonClientRegionKind::Caption, captionRects);
            nonClientInputSrc.SetRegionRects(winrt::Microsoft::UI::Input::NonClientRegionKind::Passthrough, { passthroughRect });
        }
        catch (...) {}
    }

    void MainWindow::InitializeTrayIcon()
    {
        m_trayManager.SetOnRestore([this]() { RestoreWindow(); });
        m_trayManager.SetOnMinimize([this]() { OnWindowHiddenToTray(); });
        m_trayManager.SetOnToggleState([this]() { ToggleStateFromTray(); });
        m_trayManager.SetOnExit([this]() { ExitApplication(); });
        m_trayManager.SetGetMenuStrings([this](std::wstring& open, std::wstring& action, std::wstring& exit, bool& isRunning) {
            if (m_viewModel)
            {
                open = m_viewModel->TrayOpen();
                action = m_viewModel->IsRunning() ? m_viewModel->TrayStop() : m_viewModel->TrayStart();
                exit = m_viewModel->TrayExit();
                isRunning = m_viewModel->IsRunning();
            }
        });
        m_trayManager.Initialize(static_cast<HWND>(m_hwnd), m_restoreMsg);
    }

    void MainWindow::RemoveTrayIcon()
    {
        m_trayManager.Remove();
    }

    void MainWindow::UpdateTrayTooltip()
    {
        if (m_viewModel)
        {
            m_trayManager.UpdateTooltip(m_viewModel->TrayTip());
        }
    }

    void MainWindow::ShowTrayNotification()
    {
        if (m_viewModel)
        {
            m_trayManager.ShowNotification(m_viewModel->TrayNotificationTitle(), m_viewModel->TrayNotificationBody());
        }
    }

    winrt::fire_and_forget MainWindow::ShowCloseConfirmation()
    {
        auto strongThis = get_strong();
        if (m_isDialogOpen || m_isExiting || !m_viewModel) co_return;

        // Only one ContentDialog may be open per XamlRoot; a second ShowAsync() throws and an
        // exception escaping a fire_and_forget coroutine terminates the process.
        auto content = this->Content();
        if (!content || !content.XamlRoot()) co_return;

        m_isDialogOpen = true;
        auto result = Controls::ContentDialogResult::None;
        try
        {
            auto dialog = Controls::ContentDialog();
            dialog.XamlRoot(content.XamlRoot());
            dialog.Title(box_value(m_viewModel->CloseDialogTitle()));
            dialog.PrimaryButtonText(m_viewModel->CloseDialogMinimizeTray());
            dialog.SecondaryButtonText(m_viewModel->CloseDialogExit());
            dialog.CloseButtonText(m_viewModel->CloseDialogCancel());
            dialog.DefaultButton(Controls::ContentDialogButton::Primary);

            auto msgBlock = Controls::TextBlock();
            msgBlock.Text(m_viewModel->CloseDialogMessage());
            msgBlock.TextWrapping(TextWrapping::Wrap);
            msgBlock.FontSize(14.0);
            msgBlock.Foreground(SolidBrush(255, 203, 213, 225));
            msgBlock.Margin({ 0, 8, 0, 0 });
            msgBlock.Width(380.0);
            dialog.Content(msgBlock);

            result = co_await dialog.ShowAsync();
        }
        catch (...)
        {
            result = Controls::ContentDialogResult::None;
        }
        m_isDialogOpen = false;

        if (m_isExiting) co_return;

        try
        {
            if (result == Controls::ContentDialogResult::Primary)
            {
                if (m_hwnd)
                {
                    ::ShowWindow(static_cast<HWND>(m_hwnd), SW_HIDE);
                    ShowTrayNotification();
                    OnWindowHiddenToTray();
                }
            }
            else if (result == Controls::ContentDialogResult::Secondary)
            {
                ExitApplication();
            }
        }
        catch (...)
        {
        }
    }

    void MainWindow::OnWindowHiddenToTray()
    {
        // Minimizing raises this twice (the minimize button and the WM_SIZE hook of the tray manager).
        if (!m_isWindowVisible || m_isExiting) return;

        m_isWindowVisible = false;
        UpdateLogStreamingState();
        PingService::Instance().Stop();
        TrafficLogger::Instance().SetEnabled(false);
        TrafficLogger::Instance().Clear();
        ClearLogVisuals();
        this->ActionRing().PauseAnimation();
        if (this->AppRootGrid())
        {
            this->AppRootGrid().Visibility(Visibility::Collapsed);
        }
        ::SetProcessWorkingSetSize(::GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
        if (m_trimTimer)
        {
            m_trimTimer.Start();
        }
    }

    void MainWindow::RestoreWindow()
    {
        if (m_hwnd && !m_isExiting)
        {
            // Called from several places (tray click, restore broadcast, WM_SIZE). When the window is
            // already shown, just bring it forward instead of rebuilding the log list and restarting ping.
            HWND const shownHwnd = static_cast<HWND>(m_hwnd);
            if (m_isWindowVisible && ::IsWindowVisible(shownHwnd) && !::IsIconic(shownHwnd))
            {
                ::SetForegroundWindow(shownHwnd);
                return;
            }
            if (m_trimTimer && m_trimTimer.IsEnabled())
            {
                m_trimTimer.Stop();
            }
            if (this->AppRootGrid())
            {
                this->AppRootGrid().Visibility(Visibility::Visible);
            }
            this->AppWindow().Show();
            HWND hWnd = static_cast<HWND>(m_hwnd);
            ::ShowWindow(hWnd, SW_SHOW);
            ::ShowWindow(hWnd, SW_RESTORE);
            ::SetForegroundWindow(hWnd);
            this->Activate();
            m_isWindowVisible = true;
            UpdateLogStreamingState();
            this->UpdateTitleBarRegions();
            TrafficLogger::Instance().SetEnabled(true);
            PingService::Instance().Start();
            this->ActionRing().ResumeAnimation();
            if (m_isLogOpen)
            {
                PopulateInitialLogs();
            }
        }
    }

    void MainWindow::ToggleStateFromTray()
    {
        if (m_viewModel)
        {
            RequestRunningState(!m_viewModel->IsRunning());
        }
    }

    void MainWindow::StartAutoService()
    {
        if (m_viewModel)
        {
            RequestRunningState(true);
        }
    }

    void MainWindow::ExitApplication()
    {
        if (m_isShutDown) return;
        ShutdownServices();
        try
        {
            this->Close();
        }
        catch (...)
        {
        }
    }

    void MainWindow::ShutdownServices()
    {
        if (m_isShutDown) return;
        m_isShutDown = true;
        m_isExiting = true;
        UpdateLogStreamingState();

        for (auto* timer : { &m_windowResizeTimer, &m_scrollInactivityTimer, &m_trimTimer })
        {
            try
            {
                if (*timer && timer->IsEnabled())
                {
                    timer->Stop();
                }
            }
            catch (...)
            {
            }
        }

        PingService::Instance().Stop();
        try
        {
            DpiEngine::Instance().Stop();
        }
        catch (...)
        {
        }
        RemoveTrayIcon();
    }

    void MainWindow::RefreshWhitelistView()
    {
        // Every view-model notification ends up here; only rebuild the list when it changed.
        auto items = m_viewModel->GetWhitelistItems();
        auto emptyText = m_viewModel->SettingsWhitelistEmpty();
        if (m_whitelistRendered && items == m_lastWhitelistItems && emptyText == m_lastWhitelistEmptyText)
        {
            return;
        }
        m_whitelistView.SetItems(items, emptyText);
        m_lastWhitelistItems = std::move(items);
        m_lastWhitelistEmptyText = std::move(emptyText);
        m_whitelistRendered = true;
    }

    void MainWindow::AppendLogCard(ConnectionLogItem const& logItem)
    {
        if (!LogItemsContainer()) return;
        // The same event can be delivered twice when the panel is (re)populated while queued
        // events are still pending.
        if (m_logTargetTextBlocks.find(logItem.id) != m_logTargetTextBlocks.end()) return;

        uint64_t const logId = logItem.id;
        TextBlock targetBlock{ nullptr };
        auto card = LogCardFactory::CreateCard(
            logItem,
            m_viewModel->IsWhitelisted(logItem.target),
            m_viewModel->LogStatusProcessed(),
            m_viewModel->LogStatusBypassed(),
            m_viewModel->LogAddWhitelist(),
            m_viewModel->LogRemoveWhitelist(),
            [this, logId](std::wstring const& target) {
                try
                {
                    // The card captured the target it was created with, which is often the bare IP;
                    // the displayed target is later replaced with the resolved domain. Whitelist what
                    // the user actually sees on the card.
                    std::wstring effectiveTarget = target;
                    auto it = m_logTargetTextBlocks.find(logId);
                    if (it != m_logTargetTextBlocks.end() && it->second)
                    {
                        hstring const shown = it->second.Text();
                        if (!shown.empty())
                        {
                            effectiveTarget.assign(shown.c_str(), shown.size());
                        }
                    }

                    if (m_viewModel->IsWhitelisted(effectiveTarget))
                    {
                        // The matching entry may be a parent domain or differ in case; an exact
                        // remove silently did nothing then. Remove whatever makes it whitelisted.
                        m_viewModel->RemoveWhitelistMatches(effectiveTarget);
                    }
                    else
                    {
                        m_viewModel->AddWhitelistItem(effectiveTarget);
                    }
                    RefreshWhitelistView();
                }
                catch (...)
                {
                }
            },
            targetBlock);

        // Track every card (even without a target block) so the map and the card list stay in
        // step; trimmed cards are dropped from the map instead of being kept alive forever.
        m_logTargetTextBlocks[logId] = targetBlock;
        m_logCardIds.push_back(logId);

        LogItemsContainer().Children().Append(card);
        while (LogItemsContainer().Children().Size() > kMaxLogCards)
        {
            LogItemsContainer().Children().RemoveAt(0);
            if (!m_logCardIds.empty())
            {
                m_logTargetTextBlocks.erase(m_logCardIds.front());
                m_logCardIds.pop_front();
            }
        }
    }

    void MainWindow::ClearLogVisuals()
    {
        if (LogItemsContainer())
        {
            LogItemsContainer().Children().Clear();
        }
        m_logTargetTextBlocks.clear();
        m_logCardIds.clear();
        {
            std::lock_guard lock(m_logQueue->mutex);
            m_logQueue->added.clear();
            m_logQueue->updated.clear();
        }
        m_lastScrollInteractionTime = std::chrono::steady_clock::time_point{};
        if (m_scrollInactivityTimer && m_scrollInactivityTimer.IsEnabled())
        {
            m_scrollInactivityTimer.Stop();
        }
    }

    void MainWindow::UpdateLogStreamingState()
    {
        m_logQueue->streaming.store(m_isWindowVisible && m_isLogOpen && !m_isExiting);
    }

    void MainWindow::DrainPendingLogs()
    {
        std::deque<ConnectionLogItem> added;
        std::deque<std::pair<uint64_t, std::wstring>> updated;
        {
            std::lock_guard lock(m_logQueue->mutex);
            added.swap(m_logQueue->added);
            updated.swap(m_logQueue->updated);
            m_logQueue->drainScheduled = false;
        }

        if (!m_isWindowVisible || !m_isLogOpen || m_isExiting) return;

        try
        {
            for (auto const& item : added)
            {
                AppendLogCard(item);
            }

            for (auto const& update : updated)
            {
                auto it = m_logTargetTextBlocks.find(update.first);
                if (it != m_logTargetTextBlocks.end() && it->second)
                {
                    it->second.Text(update.second);
                }
            }

            if (!added.empty())
            {
                bool canAutoScroll = true;
                if (m_lastScrollInteractionTime != std::chrono::steady_clock::time_point{})
                {
                    auto now = std::chrono::steady_clock::now();
                    auto diffMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastScrollInteractionTime).count();
                    if (diffMs < 5000)
                    {
                        canAutoScroll = false;
                    }
                }
                if (canAutoScroll && LogScrollViewer())
                {
                    LogScrollViewer().ChangeView(nullptr, LogScrollViewer().ScrollableHeight(), nullptr);
                }
            }
        }
        catch (...)
        {
        }
    }

    void MainWindow::CloseSettingsModal()
    {
        if (SettingsOverlay())
        {
            SettingsOverlay().Visibility(Visibility::Collapsed);
        }
        m_presetDropdown.Close();
        m_pingCountryDropdown.Close();
        m_langDropdown.Close();
    }

    LRESULT CALLBACK MainWindow::MainWindowSubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        auto pThis = reinterpret_cast<MainWindow*>(dwRefData);

        if (uMsg == WM_NCLBUTTONDBLCLK)
        {
            return 0;
        }

        if (uMsg == WM_SYSCOMMAND && ((wParam & 0xFFF0) == SC_MAXIMIZE))
        {
            return 0;
        }

        if (pThis && pThis->m_restoreMsg != 0 && uMsg == pThis->m_restoreMsg)
        {
            pThis->RestoreWindow();
            return 0;
        }

        if (uMsg == WM_NCDESTROY)
        {
            ::RemoveWindowSubclass(hWnd, MainWindowSubclassProc, uIdSubclass);
        }

        return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    void MainWindow::CheckForUpdates(bool isManual)
    {
        if (isManual && SettingsCheckUpdateBtnText())
        {
            SettingsCheckUpdateBtnText().Text(m_viewModel ? m_viewModel->UpdateCheckingText() : L"...");
        }

        if (m_isCheckingUpdates)
        {
            // A check (e.g. the automatic one at startup) is already running: report its result
            // to the user instead of silently ignoring the click.
            if (isManual) m_isManualCheckPending = true;
            return;
        }
        m_isCheckingUpdates = true;
        m_isManualCheckPending = isManual;

        auto const weak = get_weak();
        auto const dispatcher = m_dispatcherQueue;
        try
        {
            UpdateService::Instance().CheckForUpdatesAsync([weak, dispatcher](bool success, UpdateInfo const& info) {
                if (!dispatcher) return;
                try
                {
                    dispatcher.TryEnqueue([weak, success, info]() {
                        auto self = weak.get();
                        if (!self) return;
                        bool const manual = self->m_isManualCheckPending;
                        self->m_isManualCheckPending = false;
                        self->m_isCheckingUpdates = false;
                        if (self->m_isExiting) return;
                        try
                        {
                            self->OnUpdateCheckCompleted(manual, success, info);
                        }
                        catch (...)
                        {
                        }
                    });
                }
                catch (...)
                {
                }
            });
        }
        catch (...)
        {
            // Could not start the worker thread.
            m_isCheckingUpdates = false;
            m_isManualCheckPending = false;
            if (isManual)
            {
                OnUpdateCheckCompleted(true, false, UpdateInfo{});
            }
        }
    }

    void MainWindow::OnUpdateCheckCompleted(bool isManual, bool success, UpdateInfo const& info)
    {
        bool isTr = (m_viewModel && m_viewModel->GetCurrentLanguage() == AppLanguage::Turkish);
        if (SettingsCheckUpdateBtnText())
        {
            SettingsCheckUpdateBtnText().Text(isTr ? L"Denetle" : L"Check");
        }

        if (success)
        {
            if (m_viewModel)
            {
                m_viewModel->SetUpdateInfo(info);
            }

            if (info.isUpdateAvailable)
            {
                if (UpdateBadgeText())
                {
                    UpdateBadgeText().Text(info.latestVersion);
                }
                if (UpdateBadgeButton())
                {
                    UpdateBadgeButton().Visibility(Visibility::Visible);
                }
                if (isManual)
                {
                    ShowUpdateDialog(info);
                }
            }
            else
            {
                if (UpdateBadgeButton())
                {
                    UpdateBadgeButton().Visibility(Visibility::Collapsed);
                }
                if (isManual)
                {
                    ShowManualCheckResultDialog(true, info);
                }
            }
        }
        else if (isManual)
        {
            ShowManualCheckResultDialog(false, info);
        }
    }

    winrt::fire_and_forget MainWindow::ShowUpdateDialog(UpdateInfo info)
    {
        auto strongThis = get_strong();
        if (m_isDialogOpen || m_isExiting) co_return;

        // Only one ContentDialog may be open per XamlRoot; a second ShowAsync() throws and an
        // exception escaping a fire_and_forget coroutine terminates the process.
        auto content = this->Content();
        if (!content || !content.XamlRoot()) co_return;

        m_isDialogOpen = true;
        try
        {
            auto dialog = Controls::ContentDialog();
            dialog.XamlRoot(content.XamlRoot());
            bool isTr = (m_viewModel && m_viewModel->GetCurrentLanguage() == AppLanguage::Turkish);

            dialog.Title(box_value(isTr ? L"Yeni Güncelleme Mevcut!" : L"New Update Available!"));
            dialog.PrimaryButtonText(m_viewModel ? m_viewModel->UpdateNowText() : L"Update Now");
            dialog.SecondaryButtonText(m_viewModel ? m_viewModel->UpdateViewReleaseText() : L"View Release");
            dialog.CloseButtonText(m_viewModel ? m_viewModel->UpdateLaterText() : L"Later");
            dialog.DefaultButton(Controls::ContentDialogButton::Primary);

            auto rootPanel = Controls::StackPanel();
            rootPanel.Spacing(12);
            rootPanel.Width(380.0);

            auto msgBlock = Controls::TextBlock();
            std::wstring msg = isTr
                ? (L"GoodByDpi için yeni bir sürüm (" + info.latestVersion + L") yayınlandı!\nMevcut sürümünüz: " + info.currentVersion)
                : (L"A new version (" + info.latestVersion + L") of GoodByDpi is available!\nYour current version: " + info.currentVersion);
            msgBlock.Text(msg);
            msgBlock.TextWrapping(TextWrapping::Wrap);
            msgBlock.FontSize(13.5);
            msgBlock.Foreground(SolidBrush(255, 226, 232, 240));
            rootPanel.Children().Append(msgBlock);

            if (!info.releaseTitle.empty())
            {
                auto titleBlock = Controls::TextBlock();
                titleBlock.Text(info.releaseTitle);
                titleBlock.FontSize(12.0);
                titleBlock.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
                titleBlock.Foreground(SolidBrush(255, 56, 189, 248));
                rootPanel.Children().Append(titleBlock);
            }

            dialog.Content(rootPanel);

            dialog.SecondaryButtonClick([info](Controls::ContentDialog const&, Controls::ContentDialogButtonClickEventArgs const&) {
                UpdateService::Instance().OpenReleasePage(info.releaseUrl);
            });

            // 0 = idle, 1 = downloading, 2 = download/apply failed (button now says "Go to GitHub").
            auto downloadState = std::make_shared<int>(0);
            auto const weak = get_weak();
            auto const dispatcher = m_dispatcherQueue;

            // The handler must not capture the dialog itself (that is a reference cycle that leaks
            // the dialog), and the worker-thread callbacks only get weak references to UI objects.
            dialog.PrimaryButtonClick([weak, dispatcher, info, isTr, downloadState](Controls::ContentDialog const& sender, Controls::ContentDialogButtonClickEventArgs const& args) {
                if (*downloadState == 2 || info.downloadUrl.empty() || info.downloadUrl.find(L"http") != 0)
                {
                    // After a failure the primary button reads "Go to GitHub"; it used to start the
                    // download again instead.
                    UpdateService::Instance().OpenReleasePage(info.releaseUrl);
                    return;
                }

                args.Cancel(true);
                if (*downloadState == 1) return;
                *downloadState = 1;

                sender.IsPrimaryButtonEnabled(false);
                sender.IsSecondaryButtonEnabled(false);
                sender.Title(box_value(isTr ? L"Güncelleme İndiriliyor..." : L"Downloading Update..."));

                auto dlPanel = Controls::StackPanel();
                dlPanel.Spacing(12.0);
                dlPanel.Width(380.0);

                auto statusText = Controls::TextBlock();
                statusText.Text(isTr ? L"Yeni sürüm indiriliyor, lütfen bekleyin..." : L"Downloading latest version, please wait...");
                statusText.FontSize(13.0);
                statusText.Foreground(SolidBrush(255, 148, 163, 184));
                dlPanel.Children().Append(statusText);

                auto progBar = Controls::ProgressBar();
                progBar.Height(8.0);
                progBar.CornerRadius(CornerRadius{ 4.0, 4.0, 4.0, 4.0 });
                progBar.IsIndeterminate(true);
                dlPanel.Children().Append(progBar);

                auto percentText = Controls::TextBlock();
                percentText.FontSize(12.0);
                percentText.Foreground(SolidBrush(255, 56, 189, 248));
                percentText.HorizontalAlignment(HorizontalAlignment::Right);
                dlPanel.Children().Append(percentText);

                sender.Content(dlPanel);

                auto const weakSender = winrt::make_weak(sender);
                auto const weakStatus = winrt::make_weak(statusText);
                auto const weakProg = winrt::make_weak(progBar);
                auto const weakPercent = winrt::make_weak(percentText);

                auto const onFailed = [weakSender, weakStatus, isTr, downloadState](bool downloadFailed) {
                    *downloadState = 2;
                    if (auto status = weakStatus.get())
                    {
                        status.Text(downloadFailed
                            ? (isTr ? L"İndirme başarısız oldu. Lütfen internet bağlantınızı kontrol edin." : L"Download failed. Please check your internet connection.")
                            : (isTr ? L"Güncelleme uygulanamadı. Sürüm sayfasından manuel indirebilirsiniz." : L"Failed to apply update. You can download manually from GitHub."));
                    }
                    if (auto dlg = weakSender.get())
                    {
                        dlg.IsPrimaryButtonEnabled(true);
                        dlg.PrimaryButtonText(isTr ? L"GitHub'a Git" : L"Go to GitHub");
                    }
                };

                // Progress arrives very often from the download thread; only post when the whole
                // percentage changes instead of flooding the UI thread's queue.
                auto lastPercent = std::make_shared<std::atomic<int>>(-1);

                try
                {
                    UpdateService::Instance().DownloadUpdateAsync(
                        info.downloadUrl,
                        [dispatcher, weakProg, weakPercent, lastPercent](size_t downloaded, size_t total) {
                            if (!dispatcher || total == 0) return;
                            int const pct = static_cast<int>((static_cast<double>(downloaded) / static_cast<double>(total)) * 100.0);
                            if (lastPercent->exchange(pct) == pct) return;
                            try
                            {
                                dispatcher.TryEnqueue([weakProg, weakPercent, downloaded, total]() {
                                    try
                                    {
                                        auto progBar = weakProg.get();
                                        auto percentText = weakPercent.get();
                                        if (!progBar || !percentText) return;
                                        progBar.IsIndeterminate(false);
                                        double percent = (static_cast<double>(downloaded) / static_cast<double>(total)) * 100.0;
                                        progBar.Value(percent);
                                        double dlMb = static_cast<double>(downloaded) / (1024.0 * 1024.0);
                                        double totMb = static_cast<double>(total) / (1024.0 * 1024.0);
                                        wchar_t buf[64];
                                        swprintf_s(buf, L"%.1f MB / %.1f MB (%%%d)", dlMb, totMb, static_cast<int>(percent));
                                        percentText.Text(buf);
                                    }
                                    catch (...)
                                    {
                                    }
                                });
                            }
                            catch (...)
                            {
                            }
                        },
                        [dispatcher, weak, weakStatus, weakProg, isTr, onFailed](bool success, std::wstring const& downloadedFile) {
                            if (!dispatcher) return;
                            try
                            {
                                dispatcher.TryEnqueue([weak, weakStatus, weakProg, isTr, onFailed, success, downloadedFile]() {
                                    try
                                    {
                                        if (!success)
                                        {
                                            onFailed(true);
                                            return;
                                        }

                                        if (auto progBar = weakProg.get())
                                        {
                                            progBar.IsIndeterminate(true);
                                        }
                                        if (auto status = weakStatus.get())
                                        {
                                            status.Text(isTr ? L"Güncelleme kuruluyor ve uygulama yeniden başlatılıyor..." : L"Applying update and restarting application...");
                                        }
                                        if (UpdateService::Instance().ApplyUpdateAndRestart(downloadedFile))
                                        {
                                            if (auto self = weak.get())
                                            {
                                                self->ExitApplication();
                                            }
                                        }
                                        else
                                        {
                                            onFailed(false);
                                        }
                                    }
                                    catch (...)
                                    {
                                    }
                                });
                            }
                            catch (...)
                            {
                            }
                        }
                    );
                }
                catch (...)
                {
                    onFailed(true);
                }
            });

            co_await dialog.ShowAsync();
        }
        catch (...)
        {
        }
        m_isDialogOpen = false;
    }

    winrt::fire_and_forget MainWindow::ShowManualCheckResultDialog(bool success, UpdateInfo info)
    {
        auto strongThis = get_strong();
        if (m_isDialogOpen || m_isExiting) co_return;

        auto content = this->Content();
        if (!content || !content.XamlRoot()) co_return;

        m_isDialogOpen = true;
        try
        {
            auto dialog = Controls::ContentDialog();
            dialog.XamlRoot(content.XamlRoot());
            bool isTr = (m_viewModel && m_viewModel->GetCurrentLanguage() == AppLanguage::Turkish);

            dialog.Title(box_value(isTr ? L"Güncelleme Denetimi" : L"Update Check"));
            dialog.CloseButtonText(isTr ? L"Tamam" : L"OK");
            dialog.DefaultButton(Controls::ContentDialogButton::Close);

            auto block = Controls::TextBlock();
            block.TextWrapping(TextWrapping::Wrap);
            block.FontSize(13.5);
            block.Width(360.0);

            if (!success)
            {
                block.Text(isTr ? L"Güncellemeler denetlenirken bir hata oluştu. Lütfen internet bağlantınızı kontrol edin." : L"Failed to check for updates. Please check your internet connection.");
                block.Foreground(SolidBrush(255, 248, 113, 113));
            }
            else
            {
                block.Text(isTr ? (L"Harika! En güncel sürümü kullanıyorsunuz (" + info.currentVersion + L").") : (L"Great! You are on the latest version (" + info.currentVersion + L")."));
                block.Foreground(SolidBrush(255, 52, 211, 153));
            }

            dialog.Content(block);
            co_await dialog.ShowAsync();
        }
        catch (...)
        {
        }
        m_isDialogOpen = false;
    }
}

#include "MainWindow.xaml.g.hpp"
