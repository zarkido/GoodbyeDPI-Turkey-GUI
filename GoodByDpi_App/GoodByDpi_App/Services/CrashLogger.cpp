#include "pch.h"
#include "CrashLogger.h"
#include "Utils/PathUtils.h"
#include "Utils/StringUtils.h"
#include <fstream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <shlobj.h>

namespace GoodByDpi_App::Services
{
    static std::wstring GetTimestampString()
    {
        auto now = std::chrono::system_clock::now();
        auto inTime = std::chrono::system_clock::to_time_t(now);
        struct tm tmBuf {};
        localtime_s(&tmBuf, &inTime);
        std::wstringstream wss;
        wss << std::setfill(L'0')
            << std::setw(4) << (tmBuf.tm_year + 1900) << L"-"
            << std::setw(2) << (tmBuf.tm_mon + 1) << L"-"
            << std::setw(2) << tmBuf.tm_mday << L" "
            << std::setw(2) << tmBuf.tm_hour << L":"
            << std::setw(2) << tmBuf.tm_min << L":"
            << std::setw(2) << tmBuf.tm_sec;
        return wss.str();
    }

    static std::wstring ExceptionCodeToString(DWORD code)
    {
        switch (code)
        {
        case EXCEPTION_ACCESS_VIOLATION: return L"EXCEPTION_ACCESS_VIOLATION (0xC0000005)";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return L"EXCEPTION_ARRAY_BOUNDS_EXCEEDED (0xC000008C)";
        case EXCEPTION_BREAKPOINT: return L"EXCEPTION_BREAKPOINT (0x80000003)";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return L"EXCEPTION_DATATYPE_MISALIGNMENT (0x80000002)";
        case EXCEPTION_FLT_DENORMAL_OPERAND: return L"EXCEPTION_FLT_DENORMAL_OPERAND (0xC000008D)";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO: return L"EXCEPTION_FLT_DIVIDE_BY_ZERO (0xC000008E)";
        case EXCEPTION_FLT_INEXACT_RESULT: return L"EXCEPTION_FLT_INEXACT_RESULT (0xC000008F)";
        case EXCEPTION_FLT_INVALID_OPERATION: return L"EXCEPTION_FLT_INVALID_OPERATION (0xC0000090)";
        case EXCEPTION_FLT_OVERFLOW: return L"EXCEPTION_FLT_OVERFLOW (0xC0000091)";
        case EXCEPTION_FLT_STACK_CHECK: return L"EXCEPTION_FLT_STACK_CHECK (0xC0000092)";
        case EXCEPTION_FLT_UNDERFLOW: return L"EXCEPTION_FLT_UNDERFLOW (0xC0000093)";
        case EXCEPTION_ILLEGAL_INSTRUCTION: return L"EXCEPTION_ILLEGAL_INSTRUCTION (0xC000001D)";
        case EXCEPTION_IN_PAGE_ERROR: return L"EXCEPTION_IN_PAGE_ERROR (0xC0000006)";
        case EXCEPTION_INT_DIVIDE_BY_ZERO: return L"EXCEPTION_INT_DIVIDE_BY_ZERO (0xC0000094)";
        case EXCEPTION_INT_OVERFLOW: return L"EXCEPTION_INT_OVERFLOW (0xC0000095)";
        case EXCEPTION_INVALID_DISPOSITION: return L"EXCEPTION_INVALID_DISPOSITION (0xC0000026)";
        case EXCEPTION_NONCONTINUABLE_EXCEPTION: return L"EXCEPTION_NONCONTINUABLE_EXCEPTION (0xC0000025)";
        case EXCEPTION_PRIV_INSTRUCTION: return L"EXCEPTION_PRIV_INSTRUCTION (0xC0000096)";
        case EXCEPTION_SINGLE_STEP: return L"EXCEPTION_SINGLE_STEP (0x80000004)";
        case EXCEPTION_STACK_OVERFLOW: return L"EXCEPTION_STACK_OVERFLOW (0xC00000FD)";
        case 0xE06D7363: return L"MSVC_CPP_EXCEPTION (0xE06D7363)";
        default:
        {
            std::wstringstream ss;
            ss << L"0x" << std::hex << std::uppercase << code;
            return ss.str();
        }
        }
    }

    CrashLogger& CrashLogger::Instance()
    {
        static CrashLogger s_instance;
        return s_instance;
    }

    CrashLogger::CrashLogger()
    {
        m_logPath = Utils::GetCrashLogFilePath();
        std::error_code ec;
        std::filesystem::create_directories(m_logPath.parent_path(), ec);
    }

    void CrashLogger::Initialize()
    {
        if (m_initialized) return;
        m_initialized = true;

        ::SetUnhandledExceptionFilter(UnhandledFilter);
        std::set_terminate(TerminateHandler);
    }

    std::filesystem::path CrashLogger::GetCrashLogPath() const
    {
        return m_logPath;
    }

    // Caller must hold m_mutex. Writes UTF-8 so non-ASCII text (Turkish messages, user-name paths) is kept;
    // the previous wofstream used the "C" locale and silently stopped writing at the first non-ASCII character.
    void CrashLogger::AppendToLogFile(std::wstring const& text)
    {
        if (m_logPath.empty() || text.empty()) return;

        std::error_code ec;
        std::filesystem::create_directories(m_logPath.parent_path(), ec);

        // Keep the log bounded: once it passes 1 MB, keep one previous generation and start a new file.
        constexpr uintmax_t kMaxLogSize = 1024u * 1024u;
        auto size = std::filesystem::file_size(m_logPath, ec);
        if (!ec && size > kMaxLogSize)
        {
            std::filesystem::path oldPath = m_logPath;
            oldPath += L".old";
            ::MoveFileExW(m_logPath.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING);
        }

        std::string utf8 = Utils::WideToUtf8(text);
        if (utf8.empty()) return;

        HANDLE hFile = ::CreateFileW(m_logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hFile == INVALID_HANDLE_VALUE) return;

        DWORD written = 0;
        ::WriteFile(hFile, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        ::FlushFileBuffers(hFile);
        ::CloseHandle(hFile);
    }

    void CrashLogger::LogMessage(std::wstring const& category, std::wstring const& message)
    {
        try
        {
            std::wstring line = L"[" + GetTimestampString() + L"] [" + category + L"] " + message + L"\r\n";
            std::lock_guard lock(m_mutex);
            AppendToLogFile(line);
        }
        catch (...)
        {
        }
    }

    void CrashLogger::LogXamlException(std::wstring const& message)
    {
        LogMessage(L"XAML_EXCEPTION", message);
    }

    LONG WINAPI CrashLogger::UnhandledFilter(PEXCEPTION_POINTERS pEx)
    {
        Instance().LogException(pEx);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    void CrashLogger::TerminateHandler()
    {
        // Avoid deadlocking if terminate is raised while this thread already holds the log mutex.
        CrashLogger& self = Instance();
        if (self.m_mutex.try_lock())
        {
            try
            {
                self.AppendToLogFile(L"[" + GetTimestampString() + L"] [TERMINATE] std::terminate was invoked.\r\n");
            }
            catch (...)
            {
            }
            self.m_mutex.unlock();
        }
        std::abort();
    }

    void CrashLogger::LogException(PEXCEPTION_POINTERS pEx)
    {
        if (!pEx || !pEx->ExceptionRecord) return;

        // A crash can happen while this same thread is inside LogMessage (holding m_mutex). std::mutex is not
        // recursive, so locking again would deadlock the crashing process; skip logging in that case.
        std::unique_lock lock(m_mutex, std::try_to_lock);
        if (!lock.owns_lock()) return;

        try
        {
            DWORD code = pEx->ExceptionRecord->ExceptionCode;
            PVOID address = pEx->ExceptionRecord->ExceptionAddress;

            wchar_t moduleName[MAX_PATH] = L"Unknown";
            HMODULE hMod = nullptr;
            if (::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(address), &hMod) && hMod)
            {
                if (::GetModuleFileNameW(hMod, moduleName, MAX_PATH) == 0)
                {
                    wcscpy_s(moduleName, L"Unknown");
                }
            }

            std::wstringstream file;
            file << L"================================================================\r\n";
            file << L"[" << GetTimestampString() << L"] CRASH DETECTED\r\n";
            file << L"Exception Code: " << ExceptionCodeToString(code) << L"\r\n";
            file << L"Fault Address: 0x" << std::hex << std::uppercase << reinterpret_cast<uintptr_t>(address) << L"\r\n";
            file << L"Fault Module: " << moduleName << L"\r\n";
            file << L"Thread ID: " << std::dec << ::GetCurrentThreadId() << L"\r\n";
            file << L"Process ID: " << std::dec << ::GetCurrentProcessId() << L"\r\n";

            if (code == EXCEPTION_ACCESS_VIOLATION && pEx->ExceptionRecord->NumberParameters >= 2)
            {
                ULONG_PTR type = pEx->ExceptionRecord->ExceptionInformation[0];
                ULONG_PTR targetAddr = pEx->ExceptionRecord->ExceptionInformation[1];
                file << L"Access Type: " << (type == 0 ? L"Read" : (type == 1 ? L"Write" : L"Execute")) << L"\r\n";
                file << L"Target Address: 0x" << std::hex << std::uppercase << targetAddr << L"\r\n";
            }

#if defined(_M_X64) || defined(_M_AMD64)
            if (pEx->ContextRecord)
            {
                PCONTEXT ctx = pEx->ContextRecord;
                file << L"Registers:\r\n";
                file << L"  RAX: 0x" << std::hex << std::uppercase << ctx->Rax << L"  RBX: 0x" << ctx->Rbx << L"  RCX: 0x" << ctx->Rcx << L"  RDX: 0x" << ctx->Rdx << L"\r\n";
                file << L"  RSI: 0x" << std::hex << std::uppercase << ctx->Rsi << L"  RDI: 0x" << ctx->Rdi << L"  RBP: 0x" << ctx->Rbp << L"  RSP: 0x" << ctx->Rsp << L"\r\n";
                file << L"  RIP: 0x" << std::hex << std::uppercase << ctx->Rip << L"  EFL: 0x" << ctx->EFlags << L"\r\n";
            }
#endif

            file << L"================================================================\r\n\r\n";
            AppendToLogFile(file.str());
        }
        catch (...)
        {
        }
    }
}
