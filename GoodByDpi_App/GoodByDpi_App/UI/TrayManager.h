#pragma once
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <string>
#include <functional>
#include <cstddef>

namespace GoodByDpi_App::UI
{
    struct TrayMenuItem
    {
        UINT id;
        std::wstring text;
        wchar_t icon;
        bool isSeparator;
        bool isToggleItem;
        bool isRunning;
    };

    class TrayManager
    {
    public:
        TrayManager();
        ~TrayManager();

        TrayManager(TrayManager const&) = delete;
        TrayManager& operator=(TrayManager const&) = delete;

        void Initialize(HWND hWnd, UINT restoreMsg);
        void Remove();
        void UpdateTooltip(std::wstring const& tooltip);
        void ShowNotification(std::wstring const& title, std::wstring const& message);

        void SetOnRestore(std::function<void()> callback);
        void SetOnMinimize(std::function<void()> callback);
        void SetOnToggleState(std::function<void()> callback);
        void SetOnExit(std::function<void()> callback);
        void SetGetMenuStrings(std::function<void(std::wstring& open, std::wstring& action, std::wstring& exit, bool& isRunning)> callback);

    private:
        static LRESULT CALLBACK SubclassProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);

        static constexpr UINT kCallbackMessage = WM_USER + 101;
        static constexpr UINT_PTR kAddRetryTimerId = 0x47445049;
        static constexpr UINT kAddRetryIntervalMs = 2000;
        static constexpr UINT kMaxAddRetries = 30;

        bool AddIcon();
        void DestroyOwnedIcon();
        bool IsOwnMenuItem(ULONG_PTR itemData) const;

        HWND m_hWnd{ nullptr };
        NOTIFYICONDATAW m_nid{};
        HICON m_hIcon{ nullptr };
        bool m_ownsIcon{ false };
        bool m_wantIcon{ false };
        bool m_isSubclassed{ false };
        bool m_isCreated{ false };
        UINT m_addRetryCount{ 0 };
        UINT m_taskbarCreatedMsg{ 0 };
        TrayMenuItem const* m_activeMenuItems{ nullptr };
        size_t m_activeMenuItemCount{ 0 };
        bool m_wasMinimized{ false };
        UINT m_restoreMsg{ 0 };

        std::function<void()> m_onRestore;
        std::function<void()> m_onMinimize;
        std::function<void()> m_onToggleState;
        std::function<void()> m_onExit;
        std::function<void(std::wstring&, std::wstring&, std::wstring&, bool&)> m_getMenuStrings;
    };
}
