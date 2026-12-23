#include "pch.h"
#include "PingService.h"
#include <winsock2.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <ws2tcpip.h>

#pragma comment(lib, "Iphlpapi.lib")
#pragma comment(lib, "Ws2_32.lib")

namespace GoodByDpi_App::Services
{
    PingService& PingService::Instance()
    {
        static PingService s_instance;
        return s_instance;
    }

    PingService::PingService()
    {
        m_running = true;
        m_enabled = false;
        m_thread = std::thread(&PingService::WorkerLoop, this);
    }

    PingService::~PingService()
    {
        {
            std::lock_guard lock(m_mutex);
            m_running = false;
            m_enabled = false;
        }
        m_cv.notify_all();
        if (m_thread.joinable())
        {
            m_thread.join();
        }
    }

    void PingService::Start()
    {
        {
            // Flags are changed under the mutex so the worker can't miss the wake-up between
            // checking its wait predicate and blocking (lost wake-up).
            std::lock_guard lock(m_mutex);
            m_enabled = true;
        }
        m_cv.notify_all();
    }

    void PingService::Stop()
    {
        {
            std::lock_guard lock(m_mutex);
            m_enabled = false;
        }
        m_cv.notify_all();

        // Wait for a callback that may be running right now; afterwards no callback is invoked until Start().
        std::lock_guard cbLock(m_callbackMutex);
    }

    bool PingService::IsRunning() const
    {
        return m_enabled;
    }

    void PingService::SetCountry(std::wstring const& countryCode)
    {
        {
            std::lock_guard lock(m_mutex);
            m_countryCode = countryCode;
            m_forcePing = true;
        }
        m_cv.notify_all();
    }

    std::wstring PingService::GetCountry() const
    {
        std::lock_guard lock(m_mutex);
        return m_countryCode;
    }

    int PingService::GetLastEuPing() const
    {
        return m_lastEuPing;
    }

    int PingService::GetLastCountryPing() const
    {
        return m_lastCountryPing;
    }

    void PingService::RegisterPingUpdatedCallback(std::function<void(int euMs, int countryMs)> callback)
    {
        std::lock_guard lock(m_mutex);
        m_callbacks.push_back(std::move(callback));
    }

    int PingService::MeasurePing(std::string const& ipStr)
    {
        HANDLE hIcmp = ::IcmpCreateFile();
        if (hIcmp == INVALID_HANDLE_VALUE)
        {
            return -1;
        }

        IN_ADDR addr {};
        if (::inet_pton(AF_INET, ipStr.c_str(), &addr) != 1)
        {
            ::IcmpCloseHandle(hIcmp);
            return -1;
        }

        char sendData[32] = "GBDPI_PROBE_PING";
        DWORD replySize = 256;
        std::vector<BYTE> replyBuffer(replySize, 0);

        DWORD replies = ::IcmpSendEcho(
            hIcmp,
            addr.S_un.S_addr,
            sendData,
            static_cast<WORD>(sizeof(sendData)),
            nullptr,
            replyBuffer.data(),
            replySize,
            1200
        );

        int result = -1;
        if (replies > 0)
        {
            auto pEchoReply = reinterpret_cast<PICMP_ECHO_REPLY>(replyBuffer.data());
            if (pEchoReply->Status == IP_SUCCESS)
            {
                result = static_cast<int>(pEchoReply->RoundTripTime);
            }
        }

        ::IcmpCloseHandle(hIcmp);
        return result;
    }

    void PingService::WorkerLoop()
    {
        while (m_running)
        {
            {
                std::unique_lock lock(m_mutex);
                m_cv.wait(lock, [this] {
                    return !m_running || m_enabled;
                });
            }

            if (!m_running) break;

            std::wstring country;
            {
                std::lock_guard lock(m_mutex);
                country = m_countryCode;
                m_forcePing = false;
            }

            std::string euTarget = "213.133.98.98";
            std::string countryTarget = "195.175.39.39";
            if (country == L"UK")
            {
                countryTarget = "8.8.4.4";
            }
            else if (country == L"US")
            {
                countryTarget = "1.1.1.1";
            }

            int euMs = MeasurePing(euTarget);
            int countryMs = MeasurePing(countryTarget);

            m_lastEuPing = euMs;
            m_lastCountryPing = countryMs;

            std::vector<std::function<void(int, int)>> cbs;
            {
                std::lock_guard lk(m_mutex);
                cbs = m_callbacks;
            }

            {
                std::lock_guard cbLock(m_callbackMutex);
                // Skip stale results: the service was stopped meanwhile (window hidden/closing) or the
                // country changed during the measurement (a fresh measurement follows immediately).
                if (m_running && m_enabled && !m_forcePing.load())
                {
                    for (auto const& cb : cbs)
                    {
                        if (!cb) continue;
                        try
                        {
                            cb(euMs, countryMs);
                        }
                        catch (...)
                        {
                        }
                    }
                }
            }

            {
                std::unique_lock waitLock(m_mutex);
                m_cv.wait_for(waitLock, std::chrono::seconds(5), [this] {
                    return !m_running || !m_enabled || m_forcePing.load();
                });
            }
        }
    }
}
