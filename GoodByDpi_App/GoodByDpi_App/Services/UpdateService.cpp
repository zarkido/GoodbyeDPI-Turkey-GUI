#include "pch.h"
#include "UpdateService.h"
#include "Utils/PathUtils.h"
#include "Utils/StringUtils.h"
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>
#include <sstream>
#include <cstdio>
#include <cwchar>
#include <winrt/Windows.Data.Json.h>

#pragma comment(lib, "winhttp.lib")

namespace GoodByDpi_App::Services
{
    using namespace winrt::Windows::Data::Json;

    struct ScopedWinHttpHandle
    {
        HINTERNET handle{ nullptr };

        ScopedWinHttpHandle() = default;
        explicit ScopedWinHttpHandle(HINTERNET h) : handle(h) {}
        ~ScopedWinHttpHandle()
        {
            Reset();
        }

        ScopedWinHttpHandle(ScopedWinHttpHandle const&) = delete;
        ScopedWinHttpHandle& operator=(ScopedWinHttpHandle const&) = delete;

        ScopedWinHttpHandle(ScopedWinHttpHandle&& other) noexcept : handle(other.handle)
        {
            other.handle = nullptr;
        }

        ScopedWinHttpHandle& operator=(ScopedWinHttpHandle&& other) noexcept
        {
            if (this != &other)
            {
                Reset();
                handle = other.handle;
                other.handle = nullptr;
            }
            return *this;
        }

        void Reset(HINTERNET h = nullptr)
        {
            if (handle)
            {
                ::WinHttpCloseHandle(handle);
                handle = nullptr;
            }
            handle = h;
        }

        HINTERNET Get() const
        {
            return handle;
        }

        explicit operator bool() const
        {
            return handle != nullptr;
        }
    };

    namespace
    {
        constexpr wchar_t kUserAgent[] = L"GoodbyeDPI-Turkey-GUI-Updater";
        constexpr wchar_t kAssetName[] = L"GoodByDpi.exe";
        constexpr wchar_t kDefaultReleasePage[] = L"https://github.com/zarkido/GoodbyeDPI-Turkey-GUI/releases/latest";
        constexpr uint64_t kMinUpdateFileSize = 1024ull * 1024ull;
        constexpr size_t kMaxApiResponseSize = 4u * 1024u * 1024u;

        std::wstring TrimWhitespace(std::wstring const& value)
        {
            auto isSpace = [](wchar_t c) {
                return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' || c == L'\f' || c == L'\v' || c == 0x00A0 || c == 0xFEFF;
            };
            size_t begin = 0;
            size_t end = value.size();
            while (begin < end && isSpace(value[begin])) ++begin;
            while (end > begin && isSpace(value[end - 1])) --end;
            return value.substr(begin, end - begin);
        }

        bool StartsWithHttps(std::wstring const& url)
        {
            return url.size() > 8 && _wcsnicmp(url.c_str(), L"https://", 8) == 0;
        }

        // Parses "v1.2.0", "1.10", " V2.0.1 " etc. into numeric parts. Returns false if no number was found.
        bool ParseVersionNumbers(std::wstring const& version, int (&parts)[3])
        {
            parts[0] = parts[1] = parts[2] = 0;
            std::wstring s = TrimWhitespace(version);
            size_t i = 0;
            if (i < s.size() && (s[i] == L'v' || s[i] == L'V')) ++i;

            int count = 0;
            while (count < 3 && i < s.size() && s[i] >= L'0' && s[i] <= L'9')
            {
                int value = 0;
                while (i < s.size() && s[i] >= L'0' && s[i] <= L'9')
                {
                    if (value < 100000000) value = value * 10 + static_cast<int>(s[i] - L'0');
                    ++i;
                }
                parts[count++] = value;
                if (i < s.size() && s[i] == L'.')
                {
                    ++i;
                    continue;
                }
                break;
            }
            return count > 0;
        }

        std::wstring GetJsonString(JsonObject const& obj, wchar_t const* key)
        {
            if (!obj || !obj.HasKey(key)) return {};
            auto value = obj.GetNamedValue(key);
            if (!value || value.ValueType() != JsonValueType::String) return {};
            return std::wstring(value.GetString());
        }

        uint64_t GetJsonUInt64(JsonObject const& obj, wchar_t const* key)
        {
            if (!obj || !obj.HasKey(key)) return 0;
            auto value = obj.GetNamedValue(key);
            if (!value || value.ValueType() != JsonValueType::Number) return 0;
            double number = value.GetNumber();
            if (!(number > 0.0) || number > 9.0e15) return 0;
            return static_cast<uint64_t>(number);
        }

        bool FileLooksLikeExecutable(std::filesystem::path const& path)
        {
            std::ifstream in(path, std::ios::binary);
            if (!in.is_open()) return false;
            char magic[2]{};
            in.read(magic, 2);
            return in.gcount() == 2 && magic[0] == 'M' && magic[1] == 'Z';
        }

        DWORD QueryStatusCode(HINTERNET hRequest)
        {
            DWORD statusCode = 0;
            DWORD size = sizeof(statusCode);
            if (!::WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                    WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &size, WINHTTP_NO_HEADER_INDEX))
            {
                return 0;
            }
            return statusCode;
        }

        uint64_t QueryContentLength(HINTERNET hRequest)
        {
            wchar_t buffer[32]{};
            DWORD size = sizeof(buffer);
            if (!::WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                    buffer, &size, WINHTTP_NO_HEADER_INDEX))
            {
                return 0;
            }
            buffer[31] = L'\0';
            return static_cast<uint64_t>(_wcstoui64(buffer, nullptr, 10));
        }

        // Opens an HTTPS GET request and waits for the response headers. Returns the HTTP status code (0 on failure).
        DWORD OpenHttpsGet(std::wstring const& url, ScopedWinHttpHandle& hSession, ScopedWinHttpHandle& hConnect,
            ScopedWinHttpHandle& hRequest, LPCWSTR extraHeaders, int receiveTimeoutMs)
        {
            if (!StartsWithHttps(url)) return 0;

            URL_COMPONENTS components{};
            components.dwStructSize = sizeof(components);
            components.dwSchemeLength = static_cast<DWORD>(-1);
            components.dwHostNameLength = static_cast<DWORD>(-1);
            components.dwUrlPathLength = static_cast<DWORD>(-1);
            components.dwExtraInfoLength = static_cast<DWORD>(-1);
            if (!::WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &components) ||
                components.nScheme != INTERNET_SCHEME_HTTPS || !components.lpszHostName || components.dwHostNameLength == 0)
            {
                return 0;
            }

            std::wstring host(components.lpszHostName, components.dwHostNameLength);
            std::wstring pathAndQuery;
            if (components.lpszUrlPath && components.dwUrlPathLength > 0)
            {
                pathAndQuery.assign(components.lpszUrlPath, components.dwUrlPathLength);
            }
            if (components.lpszExtraInfo && components.dwExtraInfoLength > 0)
            {
                pathAndQuery.append(components.lpszExtraInfo, components.dwExtraInfoLength);
            }
            if (pathAndQuery.empty()) pathAndQuery = L"/";

            hSession.Reset(::WinHttpOpen(kUserAgent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
            if (!hSession) return 0;

            ::WinHttpSetTimeouts(hSession.Get(), 10000, 10000, 15000, receiveTimeoutMs);

            hConnect.Reset(::WinHttpConnect(hSession.Get(), host.c_str(), components.nPort, 0));
            if (!hConnect) return 0;

            hRequest.Reset(::WinHttpOpenRequest(hConnect.Get(), L"GET", pathAndQuery.c_str(), nullptr,
                WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
            if (!hRequest) return 0;

            // Follow redirects (GitHub asset downloads redirect to a CDN host) but never downgrade HTTPS to HTTP.
            DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
            ::WinHttpSetOption(hRequest.Get(), WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

            if (extraHeaders)
            {
                ::WinHttpAddRequestHeaders(hRequest.Get(), extraHeaders, static_cast<DWORD>(-1), WINHTTP_ADDREQ_FLAG_ADD);
            }

            if (!::WinHttpSendRequest(hRequest.Get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
            {
                return 0;
            }

            if (!::WinHttpReceiveResponse(hRequest.Get(), nullptr))
            {
                return 0;
            }

            return QueryStatusCode(hRequest.Get());
        }

        // Escapes characters that cmd.exe would expand inside a batch file.
        std::wstring EscapeForBatch(std::wstring const& value)
        {
            std::wstring result;
            result.reserve(value.size());
            for (wchar_t c : value)
            {
                if (c == L'%') result += L"%%";
                else result += c;
            }
            return result;
        }
    }

    UpdateService& UpdateService::Instance()
    {
        static UpdateService s_instance;
        return s_instance;
    }

    std::wstring UpdateService::GetCurrentVersion() const
    {
        return L"v1.3.0";
    }

    void UpdateService::RememberAsset(std::wstring const& downloadUrl, uint64_t size)
    {
        std::lock_guard lock(m_stateMutex);
        m_lastAssetUrl = downloadUrl;
        m_lastAssetSize = size;
    }

    uint64_t UpdateService::GetExpectedAssetSize(std::wstring const& downloadUrl) const
    {
        std::lock_guard lock(m_stateMutex);
        return (!downloadUrl.empty() && downloadUrl == m_lastAssetUrl) ? m_lastAssetSize : 0;
    }

    bool UpdateService::IsNewerVersion(std::wstring const& currentVer, std::wstring const& latestVer)
    {
        int cur[3]{};
        int lat[3]{};
        if (!ParseVersionNumbers(latestVer, lat)) return false;
        if (!ParseVersionNumbers(currentVer, cur)) return false;

        for (int i = 0; i < 3; ++i)
        {
            if (lat[i] != cur[i]) return lat[i] > cur[i];
        }
        return false;
    }

    bool UpdateService::ParseReleaseJson(std::wstring const& jsonStr, UpdateInfo& outInfo)
    {
        try
        {
            JsonObject root{ nullptr };
            if (!JsonObject::TryParse(winrt::hstring(jsonStr), root) || !root)
            {
                return false;
            }

            outInfo.currentVersion = Instance().GetCurrentVersion();
            outInfo.latestVersion = TrimWhitespace(GetJsonString(root, L"tag_name"));
            outInfo.releaseTitle = TrimWhitespace(GetJsonString(root, L"name"));
            outInfo.releaseUrl = TrimWhitespace(GetJsonString(root, L"html_url"));
            outInfo.downloadUrl.clear();
            outInfo.downloadSize = 0;

            if (outInfo.latestVersion.empty())
            {
                // Not a release object (e.g. an API error payload).
                return false;
            }

            if (!StartsWithHttps(outInfo.releaseUrl))
            {
                outInfo.releaseUrl.clear();
            }

            if (root.HasKey(L"assets"))
            {
                auto assetsValue = root.GetNamedValue(L"assets");
                if (assetsValue && assetsValue.ValueType() == JsonValueType::Array)
                {
                    auto assets = assetsValue.GetArray();
                    for (uint32_t i = 0; i < assets.Size(); ++i)
                    {
                        auto itemValue = assets.GetAt(i);
                        if (!itemValue || itemValue.ValueType() != JsonValueType::Object) continue;
                        auto item = assets.GetObjectAt(i);
                        std::wstring name = TrimWhitespace(GetJsonString(item, L"name"));
                        if (_wcsicmp(name.c_str(), kAssetName) == 0)
                        {
                            std::wstring url = TrimWhitespace(GetJsonString(item, L"browser_download_url"));
                            if (StartsWithHttps(url))
                            {
                                outInfo.downloadUrl = url;
                                outInfo.downloadSize = GetJsonUInt64(item, L"size");
                            }
                            break;
                        }
                    }
                }
            }

            // If no executable asset exists, downloadUrl stays empty so the UI opens the release page
            // instead of "downloading" the HTML release page as an executable.
            outInfo.isUpdateAvailable = IsNewerVersion(outInfo.currentVersion, outInfo.latestVersion);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    void UpdateService::CheckForUpdatesAsync(std::function<void(bool, UpdateInfo const&)> onComplete)
    {
        std::thread([onComplete = std::move(onComplete)]() {
            UpdateInfo info;
            bool parsed = false;

            try
            {
                info.currentVersion = Instance().GetCurrentVersion();

                ScopedWinHttpHandle hSession;
                ScopedWinHttpHandle hConnect;
                ScopedWinHttpHandle hRequest;
                DWORD status = OpenHttpsGet(
                    L"https://api.github.com/repos/zarkido/GoodbyeDPI-Turkey-GUI/releases/latest",
                    hSession, hConnect, hRequest,
                    L"User-Agent: GoodbyeDPI-Turkey-GUI\r\nAccept: application/vnd.github.v3+json\r\n",
                    15000);

                if (status == 200)
                {
                    std::string utf8Body;
                    std::vector<char> buffer(16 * 1024);
                    bool readOk = true;
                    for (;;)
                    {
                        DWORD bytesRead = 0;
                        if (!::WinHttpReadData(hRequest.Get(), buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead))
                        {
                            readOk = false;
                            break;
                        }
                        if (bytesRead == 0) break;
                        utf8Body.append(buffer.data(), bytesRead);
                        if (utf8Body.size() > kMaxApiResponseSize)
                        {
                            readOk = false;
                            break;
                        }
                    }

                    if (readOk && !utf8Body.empty())
                    {
                        parsed = ParseReleaseJson(Utils::Utf8ToWide(utf8Body), info);
                        if (parsed)
                        {
                            Instance().RememberAsset(info.downloadUrl, info.downloadSize);
                        }
                    }
                }
            }
            catch (...)
            {
                parsed = false;
            }

            if (onComplete)
            {
                try
                {
                    onComplete(parsed, info);
                }
                catch (...)
                {
                }
            }
        }).detach();
    }

    void UpdateService::DownloadUpdateAsync(
        std::wstring const& downloadUrl,
        std::function<void(size_t, size_t)> onProgress,
        std::function<void(bool, std::wstring const&)> onComplete)
    {
        auto safeComplete = [](std::function<void(bool, std::wstring const&)> const& cb, bool ok, std::wstring const& path) {
            if (!cb) return;
            try
            {
                cb(ok, path);
            }
            catch (...)
            {
            }
        };

        std::wstring url = TrimWhitespace(downloadUrl);
        if (!StartsWithHttps(url))
        {
            safeComplete(onComplete, false, L"");
            return;
        }

        bool expected = false;
        if (!m_isDownloading.compare_exchange_strong(expected, true))
        {
            // A download is already in progress; two downloads would corrupt the same target file.
            safeComplete(onComplete, false, L"");
            return;
        }

        uint64_t expectedSize = GetExpectedAssetSize(url);

        std::thread([url, expectedSize, onProgress = std::move(onProgress), onComplete = std::move(onComplete), safeComplete]() {
            bool success = false;
            std::filesystem::path targetFile;
            std::filesystem::path partFile;

            try
            {
                std::filesystem::path appDataDir = Utils::GetAppDataDirectory();
                targetFile = appDataDir / L"GoodByDpi_Update.exe";
                partFile = appDataDir / L"GoodByDpi_Update.exe.part";

                std::error_code ec;
                std::filesystem::remove(targetFile, ec);
                std::filesystem::remove(partFile, ec);

                ScopedWinHttpHandle hSession;
                ScopedWinHttpHandle hConnect;
                ScopedWinHttpHandle hRequest;
                DWORD status = OpenHttpsGet(url, hSession, hConnect, hRequest, nullptr, 30000);

                if (status == 200)
                {
                    uint64_t contentLength = QueryContentLength(hRequest.Get());
                    uint64_t total = contentLength > 0 ? contentLength : expectedSize;

                    uint64_t downloaded = 0;
                    bool streamOk = true;
                    {
                        std::ofstream out(partFile, std::ios::binary | std::ios::trunc);
                        if (!out.is_open())
                        {
                            streamOk = false;
                        }
                        else
                        {
                            std::vector<char> buffer(64 * 1024);
                            uint64_t lastReported = 0;
                            constexpr uint64_t kReportStep = 256ull * 1024ull;
                            for (;;)
                            {
                                DWORD bytesRead = 0;
                                if (!::WinHttpReadData(hRequest.Get(), buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead))
                                {
                                    streamOk = false;
                                    break;
                                }
                                if (bytesRead == 0) break;

                                out.write(buffer.data(), bytesRead);
                                if (!out)
                                {
                                    streamOk = false;
                                    break;
                                }
                                downloaded += bytesRead;

                                if (onProgress && total > 0 && (downloaded - lastReported >= kReportStep || downloaded >= total))
                                {
                                    lastReported = downloaded;
                                    uint64_t shown = downloaded > total ? total : downloaded;
                                    onProgress(static_cast<size_t>(shown), static_cast<size_t>(total));
                                }
                            }
                            out.flush();
                            if (!out) streamOk = false;
                        }
                    }

                    bool sizeOk = streamOk && downloaded >= kMinUpdateFileSize &&
                        (contentLength == 0 || downloaded == contentLength) &&
                        (expectedSize == 0 || downloaded == expectedSize);

                    if (sizeOk && FileLooksLikeExecutable(partFile))
                    {
                        if (::MoveFileExW(partFile.c_str(), targetFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                        {
                            success = true;
                        }
                    }
                }

                if (!success)
                {
                    std::filesystem::remove(partFile, ec);
                    std::filesystem::remove(targetFile, ec);
                }
            }
            catch (...)
            {
                success = false;
                std::error_code ec;
                if (!partFile.empty()) std::filesystem::remove(partFile, ec);
                if (!targetFile.empty()) std::filesystem::remove(targetFile, ec);
            }

            Instance().m_isDownloading = false;
            safeComplete(onComplete, success, success ? targetFile.wstring() : std::wstring());
        }).detach();
    }

    bool UpdateService::ApplyUpdateAndRestart(std::wstring const& downloadedFilePath)
    {
        try
        {
            std::error_code ec;
            if (!std::filesystem::exists(downloadedFilePath, ec) || ec)
            {
                return false;
            }
            auto fileSize = std::filesystem::file_size(downloadedFilePath, ec);
            if (ec || fileSize < kMinUpdateFileSize || !FileLooksLikeExecutable(downloadedFilePath))
            {
                return false;
            }

            std::wstring targetExe = Utils::GetLauncherExecutablePath();
            if (targetExe.empty())
            {
                return false;
            }

            std::filesystem::path appDataDir = Utils::GetAppDataDirectory();
            std::filesystem::path batchPath = appDataDir / L"updater.cmd";
            std::filesystem::path versionFile = appDataDir / L"app" / L".version";

            std::wstring const src = EscapeForBatch(downloadedFilePath);
            std::wstring const dst = EscapeForBatch(targetExe);
            std::wstring const ver = EscapeForBatch(versionFile.wstring());
            std::wstring const pid = std::to_wstring(::GetCurrentProcessId());

            std::wstring script;
            script += L"@echo off\r\n";
            script += L"chcp 65001 >nul\r\n";
            script += L"set /a waits=0\r\n";
            script += L"set /a tries=0\r\n";
            // Wait (max ~30s) for this process to exit, then force it.
            script += L":wait_loop\r\n";
            script += L"tasklist /fi \"PID eq " + pid + L"\" 2>nul | findstr /i \"" + pid + L"\" >nul\r\n";
            script += L"if errorlevel 1 goto wait_done\r\n";
            script += L"set /a waits+=1\r\n";
            script += L"if %waits% GEQ 30 goto wait_kill\r\n";
            script += L"timeout /t 1 /nobreak >nul\r\n";
            script += L"goto wait_loop\r\n";
            script += L":wait_kill\r\n";
            script += L"taskkill /f /pid " + pid + L" >nul 2>&1\r\n";
            script += L":wait_done\r\n";
            script += L"timeout /t 1 /nobreak >nul\r\n";
            script += L"taskkill /f /im GoodByDpi_App.exe >nul 2>&1\r\n";
            script += L"taskkill /f /im goodbyedpi.exe >nul 2>&1\r\n";
            script += L"net stop WinDivert >nul 2>&1\r\n";
            script += L"if exist \"" + ver + L"\" del /f /q \"" + ver + L"\" >nul 2>&1\r\n";
            // Copy with a bounded number of retries so a locked/protected target can't loop forever.
            script += L":copy_loop\r\n";
            script += L"copy /y \"" + src + L"\" \"" + dst + L"\" >nul 2>&1\r\n";
            script += L"if not errorlevel 1 goto copy_done\r\n";
            script += L"set /a tries+=1\r\n";
            script += L"if %tries% GEQ 30 goto copy_end\r\n";
            script += L"timeout /t 1 /nobreak >nul\r\n";
            script += L"goto copy_loop\r\n";
            script += L":copy_done\r\n";
            script += L"del /f /q \"" + src + L"\" >nul 2>&1\r\n";
            script += L":copy_end\r\n";
            script += L"start \"\" \"" + dst + L"\"\r\n";
            script += L"del /f /q \"%~f0\" >nul 2>&1\r\n";

            // Write as UTF-8 (no BOM) so paths with non-ASCII characters (e.g. Turkish user names) survive;
            // the script switches the console to code page 65001 on its first line.
            std::string utf8Script = Utils::WideToUtf8(script);
            if (utf8Script.empty())
            {
                return false;
            }

            {
                std::ofstream batchFile(batchPath, std::ios::binary | std::ios::trunc);
                if (!batchFile.is_open())
                {
                    return false;
                }
                batchFile.write(utf8Script.data(), static_cast<std::streamsize>(utf8Script.size()));
                batchFile.flush();
                if (!batchFile)
                {
                    return false;
                }
            }

            HINSTANCE res = ::ShellExecuteW(nullptr, L"open", batchPath.c_str(), nullptr, appDataDir.c_str(), SW_HIDE);
            return reinterpret_cast<INT_PTR>(res) > 32;
        }
        catch (...)
        {
            return false;
        }
    }

    void UpdateService::OpenReleasePage(std::wstring const& releaseUrl)
    {
        std::wstring url = TrimWhitespace(releaseUrl);
        // Only ever hand an https URL to the shell; anything else could be interpreted as a local program.
        if (!StartsWithHttps(url))
        {
            url = kDefaultReleasePage;
        }
        ::ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}
