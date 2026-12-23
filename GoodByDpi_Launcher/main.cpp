#define _CRT_SECURE_NO_WARNINGS
#define _SILENCE_CXX20_U8PATH_DEPRECATION_WARNING
#include <windows.h>
#include <compressapi.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include "resource.h"

#pragma comment(lib, "Cabinet.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "User32.lib")
#pragma comment(lib, "Advapi32.lib")

#pragma pack(push, 1)
struct PackageHeader
{
    char magic[8];
    uint32_t algorithm;
    uint32_t payloadVersion;
    uint32_t fileCount;
};
#pragma pack(pop)

constexpr wchar_t kSingleInstanceMutex[] = L"GoodByDpi_App_SingleInstance_Mutex";
constexpr wchar_t kRestoreMessageName[] = L"GoodByDpi_RestoreInstance";

bool IsApplicationRunning()
{
    HANDLE mutex = ::OpenMutexW(SYNCHRONIZE, FALSE, kSingleInstanceMutex);
    DWORD const error = ::GetLastError();
    if (mutex)
    {
        ::CloseHandle(mutex);
        return true;
    }
    return error == ERROR_ACCESS_DENIED;
}

BOOL CALLBACK RequestCloseApplicationWindow(HWND window, LPARAM)
{
    DWORD processId = 0;
    ::GetWindowThreadProcessId(window, &processId);
    if (processId == 0 || processId == ::GetCurrentProcessId())
    {
        return TRUE;
    }

    HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process)
    {
        return TRUE;
    }

    wchar_t processPath[32768]{};
    DWORD pathLength = static_cast<DWORD>(sizeof(processPath) / sizeof(processPath[0]));
    BOOL gotPath = ::QueryFullProcessImageNameW(process, 0, processPath, &pathLength);
    ::CloseHandle(process);
    if (!gotPath)
    {
        return TRUE;
    }

    std::filesystem::path imagePath(std::wstring(processPath, pathLength));
    if (_wcsicmp(imagePath.filename().c_str(), L"GoodByDpi_App.exe") == 0)
    {
        DWORD_PTR ignored = 0;
        ::SendMessageTimeoutW(window, WM_CLOSE, 0, 0, SMTO_ABORTIFHUNG, 1500, &ignored);
    }
    return TRUE;
}

bool WaitForApplicationToExit(DWORD timeoutMs)
{
    DWORD const start = ::GetTickCount();
    while (::GetTickCount() - start < timeoutMs)
    {
        if (!IsApplicationRunning())
        {
            return true;
        }
        ::Sleep(200);
    }
    return !IsApplicationRunning();
}

std::filesystem::path GetRuntimeDirectory(uint32_t payloadVersion)
{
    // Each embedded build gets its own runtime folder. Windows can keep the
    // previous build's files locked without blocking extraction of the new one.
    std::wstring const versionedFolder = L".runtime-" + std::to_wstring(payloadVersion);
    wchar_t appData[MAX_PATH];
    DWORD len = ::GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (len > 0 && len < MAX_PATH)
    {
        return std::filesystem::path(appData) / L"GoodByDpi" / versionedFolder;
    }
    PWSTR knownPath = nullptr;
    if (SUCCEEDED(::SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &knownPath)) && knownPath)
    {
        std::filesystem::path res = std::filesystem::path(knownPath) / L"GoodByDpi" / versionedFolder;
        ::CoTaskMemFree(knownPath);
        return res;
    }
    wchar_t temp[MAX_PATH];
    ::GetTempPathW(MAX_PATH, temp);
    return std::filesystem::path(temp) / L"GoodByDpi" / versionedFolder;
}

bool ExtractPayload(BYTE const* data, DWORD dataSize, std::filesystem::path const& targetDir, uint32_t& outVersion)
{
    if (dataSize < sizeof(PackageHeader))
    {
        return false;
    }

    PackageHeader const* hdr = reinterpret_cast<PackageHeader const*>(data);
    if (memcmp(hdr->magic, "GBDPIPK1", 8) != 0)
    {
        return false;
    }

    outVersion = hdr->payloadVersion;
    DWORD alg = hdr->algorithm;
    uint32_t fileCount = hdr->fileCount;

    DECOMPRESSOR_HANDLE decompressor = nullptr;
    if (!::CreateDecompressor(alg, nullptr, &decompressor))
    {
        return false;
    }

    std::error_code ec;
    std::filesystem::create_directories(targetDir, ec);
    ::SetFileAttributesW(targetDir.c_str(), FILE_ATTRIBUTE_HIDDEN);

    DWORD offset = sizeof(PackageHeader);
    std::vector<BYTE> decompBuf;

    for (uint32_t i = 0; i < fileCount; ++i)
    {
        if (offset + sizeof(uint16_t) + sizeof(uint32_t) + sizeof(uint32_t) > dataSize)
        {
            ::CloseDecompressor(decompressor);
            return false;
        }

        uint16_t pathLen = *reinterpret_cast<uint16_t const*>(data + offset);
        offset += sizeof(uint16_t);

        if (offset + pathLen > dataSize)
        {
            ::CloseDecompressor(decompressor);
            return false;
        }

        std::string relPathUtf8(reinterpret_cast<char const*>(data + offset), pathLen);
        offset += pathLen;

        if (relPathUtf8.empty() ||
            relPathUtf8.front() == '/' || relPathUtf8.front() == '\\' ||
            relPathUtf8.find("..") != std::string::npos ||
            relPathUtf8.find(':') != std::string::npos)
        {
            ::CloseDecompressor(decompressor);
            return false;
        }

        uint32_t uncompSize = *reinterpret_cast<uint32_t const*>(data + offset);
        offset += sizeof(uint32_t);

        uint32_t compSize = *reinterpret_cast<uint32_t const*>(data + offset);
        offset += sizeof(uint32_t);

        if (offset + compSize > dataSize)
        {
            ::CloseDecompressor(decompressor);
            return false;
        }

        BYTE const* compData = data + offset;
        offset += compSize;

        std::filesystem::path filePath = targetDir / std::filesystem::u8path(relPathUtf8);
        std::filesystem::create_directories(filePath.parent_path(), ec);

        if (decompBuf.size() < uncompSize)
        {
            decompBuf.resize(uncompSize);
        }

        SIZE_T bytesWritten = 0;
        BOOL ok = ::Decompress(
            decompressor,
            const_cast<BYTE*>(compData),
            compSize,
            decompBuf.data(),
            uncompSize,
            &bytesWritten
        );

        if (!ok || bytesWritten != uncompSize)
        {
            ::CloseDecompressor(decompressor);
            return false;
        }

        std::ofstream outFile(filePath, std::ios::binary | std::ios::trunc);
        if (outFile.is_open())
        {
            outFile.write(reinterpret_cast<char const*>(decompBuf.data()), uncompSize);
        }
    }

    ::CloseDecompressor(decompressor);
    return true;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR pCmdLine, int)
{
    HRSRC hRes = ::FindResourceW(hInstance, MAKEINTRESOURCEW(IDR_PAYLOAD), RT_RCDATA);
    if (!hRes)
    {
        return 1;
    }

    HGLOBAL hGlobal = ::LoadResource(hInstance, hRes);
    if (!hGlobal)
    {
        return 1;
    }

    BYTE const* pPayload = static_cast<BYTE const*>(::LockResource(hGlobal));
    DWORD payloadSize = ::SizeofResource(hInstance, hRes);
    if (!pPayload || payloadSize < sizeof(PackageHeader))
    {
        return 1;
    }

    PackageHeader const* hdr = reinterpret_cast<PackageHeader const*>(pPayload);
    uint32_t expectedVersion = hdr->payloadVersion;

    std::filesystem::path runtimeDir = GetRuntimeDirectory(expectedVersion);
    std::filesystem::path mainExe = runtimeDir / L"GoodByDpi_App.exe";
    std::filesystem::path versionFile = runtimeDir / L".version";

    std::error_code ec;
    uint32_t currentVersion = 0;
    bool hasCurrentRuntime = std::filesystem::exists(mainExe, ec) && !ec;
    ec.clear();
    bool hasVersionFile = std::filesystem::exists(versionFile, ec) && !ec;
    if (hasCurrentRuntime && hasVersionFile)
    {
        std::ifstream vf(versionFile, std::ios::binary);
        if (!vf.is_open() || !vf.read(reinterpret_cast<char*>(&currentVersion), sizeof(currentVersion)))
        {
            currentVersion = 0;
        }
    }

    bool const needExtract = !hasCurrentRuntime || !hasVersionFile || currentVersion != expectedVersion;
    if (IsApplicationRunning())
    {
        if (!needExtract)
        {
            UINT const restoreMsg = ::RegisterWindowMessageW(kRestoreMessageName);
            ::PostMessageW(HWND_BROADCAST, restoreMsg, 0, 0);
            return 0;
        }

        ::EnumWindows(RequestCloseApplicationWindow, 0);
        if (!WaitForApplicationToExit(30000))
        {
            ::MessageBoxW(nullptr,
                L"The previous GoodByDpi instance did not close. Close it manually, then run the new EXE again.",
                L"GoodByDpi Update",
                MB_OK | MB_ICONERROR);
            return 3;
        }
    }

    if (needExtract)
    {
        uint32_t extractedVersion = 0;
        if (!ExtractPayload(pPayload, payloadSize, runtimeDir, extractedVersion))
        {
            ::MessageBoxW(nullptr,
                L"Windows could not unpack the new GoodByDpi files. Check free disk space and try again.",
                L"GoodByDpi Update",
                MB_OK | MB_ICONERROR);
            return 2;
        }
        std::ofstream vf(versionFile, std::ios::binary | std::ios::trunc);
        if (vf.is_open())
        {
            vf.write(reinterpret_cast<char const*>(&extractedVersion), sizeof(extractedVersion));
        }
    }

    wchar_t currentLauncherPath[MAX_PATH];
    ::GetModuleFileNameW(nullptr, currentLauncherPath, MAX_PATH);
    ::_wputenv_s(L"GOODBYDPI_LAUNCHER_EXE", currentLauncherPath);

    std::wstring cmdLine = L"\"" + mainExe.wstring() + L"\"";
    if (pCmdLine && wcslen(pCmdLine) > 0)
    {
        cmdLine += L" ";
        cmdLine += pCmdLine;
    }

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };

    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    std::wstring workDir = runtimeDir.wstring();

    BOOL created = ::CreateProcessW(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        workDir.c_str(),
        &si,
        &pi
    );

    if (created)
    {
        ::CloseHandle(pi.hThread);
        ::CloseHandle(pi.hProcess);
    }
    else
    {
        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.lpVerb = L"runas";
        sei.lpFile = mainExe.c_str();
        sei.lpParameters = pCmdLine;
        sei.lpDirectory = workDir.c_str();
        sei.nShow = SW_SHOWNORMAL;
        ::ShellExecuteExW(&sei);
    }

    return 0;
}
