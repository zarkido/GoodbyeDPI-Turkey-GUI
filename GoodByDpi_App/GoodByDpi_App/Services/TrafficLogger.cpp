#include "pch.h"
#include "TrafficLogger.h"
#include <chrono>
#include <cstdio>
#include <ctime>

namespace GoodByDpi_App::Services
{
    TrafficLogger& TrafficLogger::Instance()
    {
        static TrafficLogger s_instance;
        return s_instance;
    }

    void TrafficLogger::SetEnabled(bool enabled)
    {
        m_enabled.store(enabled);
        if (!enabled)
        {
            Clear();
        }
    }

    bool TrafficLogger::IsEnabled() const
    {
        return m_enabled.load();
    }

    void TrafficLogger::RegisterLogAddedCallback(std::function<void(ConnectionLogItem const&)> callback)
    {
        std::lock_guard lock(m_mutex);
        m_callbacks.push_back(std::move(callback));
    }

    void TrafficLogger::RegisterLogUpdatedCallback(std::function<void(uint64_t, std::wstring const&)> callback)
    {
        std::lock_guard lock(m_mutex);
        m_updateCallbacks.push_back(std::move(callback));
    }

    void TrafficLogger::UpdateTargetForIp(std::wstring const& ip, std::wstring const& newTarget)
    {
        if (!m_enabled.load()) return;
        if (ip.empty() || newTarget.empty() || ip == newTarget) return;

        std::vector<std::pair<uint64_t, std::wstring>> updatedItems;
        std::vector<std::function<void(uint64_t, std::wstring const&)>> cbs;
        {
            std::lock_guard lock(m_mutex);
            for (auto& item : m_items)
            {
                if (item.ip == ip && item.target == ip)
                {
                    item.target = newTarget;
                    updatedItems.push_back({ item.id, newTarget });
                }
            }
            if (updatedItems.empty()) return;
            cbs = m_updateCallbacks;
        }

        for (auto const& up : updatedItems)
        {
            for (auto const& cb : cbs)
            {
                if (cb) cb(up.first, up.second);
            }
        }
    }

    void TrafficLogger::AddLog(
        std::wstring const& target,
        std::wstring const& ip,
        uint16_t port,
        std::wstring const& protocol,
        bool isDpiProcessed
    )
    {
        if (!m_enabled.load()) return;
        if (target.empty()) return;

        constexpr auto kDebounceWindow = std::chrono::milliseconds(2000);
        auto nowSteady = std::chrono::steady_clock::now();

        ConnectionLogItem item;
        std::vector<std::function<void(ConnectionLogItem const&)>> cbs;

        std::wstring debounceKey = target + L"|" + std::to_wstring(port);

        {
            std::lock_guard lock(m_mutex);
            // Re-check under the lock so an entry cannot slip in after SetEnabled(false)/Clear().
            if (!m_enabled.load()) return;

            auto it = m_recentTargets.find(debounceKey);
            if (it != m_recentTargets.end())
            {
                if (nowSteady - it->second < kDebounceWindow)
                {
                    return;
                }
                it->second = nowSteady;
            }
            else
            {
                // Entries older than the debounce window can never suppress anything, so drop
                // them (at most once a second) instead of rescanning the whole map on every call.
                if (m_recentTargets.size() >= 256 && nowSteady - m_lastPrune >= std::chrono::seconds(1))
                {
                    m_lastPrune = nowSteady;
                    for (auto rIt = m_recentTargets.begin(); rIt != m_recentTargets.end();)
                    {
                        if (nowSteady - rIt->second >= kDebounceWindow)
                        {
                            rIt = m_recentTargets.erase(rIt);
                        }
                        else
                        {
                            ++rIt;
                        }
                    }
                }
                if (m_recentTargets.size() >= 8192)
                {
                    m_recentTargets.clear();
                }
                m_recentTargets.emplace(std::move(debounceKey), nowSteady);
            }

            std::time_t inTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
            struct tm tmBuf {};
            localtime_s(&tmBuf, &inTime);
            wchar_t timeBuf[16]{};
            swprintf_s(timeBuf, _countof(timeBuf), L"%02d:%02d:%02d", tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);

            item.id = m_nextId++;
            item.target = target;
            item.ip = ip;
            item.port = port;
            item.protocol = protocol;
            item.isDpiProcessed = isDpiProcessed;
            item.timeString = timeBuf;

            if (m_items.size() >= 100)
            {
                m_items.pop_front();
            }
            m_items.push_back(item);
            cbs = m_callbacks;
        }

        for (auto const& cb : cbs)
        {
            if (cb) cb(item);
        }
    }

    std::vector<ConnectionLogItem> TrafficLogger::GetLogs() const
    {
        std::lock_guard lock(m_mutex);
        return std::vector<ConnectionLogItem>(m_items.begin(), m_items.end());
    }

    void TrafficLogger::Clear()
    {
        std::lock_guard lock(m_mutex);
        m_items.clear();
        m_recentTargets.clear();
    }
}
