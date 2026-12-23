#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <unordered_set>
#include <shared_mutex>
#include <functional>

namespace GoodByDpi_App::Services
{
    class WhitelistManager
    {
    public:
        static WhitelistManager& Instance();

        void LoadFromSettings(std::wstring const& configPath);
        void SaveToSettings(std::wstring const& configPath) const;

        bool IsWhitelisted(std::string const& domain, std::string const& ipStr) const;
        bool AddItem(std::wstring const& item, std::wstring const& configPath);
        bool RemoveItem(std::wstring const& item, std::wstring const& configPath);
        std::vector<std::wstring> GetItems() const;

        void RegisterChangedCallback(std::function<void()> callback);

    private:
        WhitelistManager();
        ~WhitelistManager() = default;
        WhitelistManager(WhitelistManager const&) = delete;
        WhitelistManager& operator=(WhitelistManager const&) = delete;

        // Transparent hashing lets the per-packet lookup use string_view suffixes without
        // allocating a std::string for every parent domain.
        struct StringHash
        {
            using is_transparent = void;
            size_t operator()(std::string_view sv) const noexcept { return std::hash<std::string_view>{}(sv); }
        };
        using LookupSet = std::unordered_set<std::string, StringHash, std::equal_to<>>;

        mutable std::shared_mutex m_mutex;
        std::vector<std::wstring> m_items;
        LookupSet m_domainsLower;
        LookupSet m_ips;
        std::vector<std::function<void()>> m_callbacks;
        bool m_loaded{ false };

        void RebuildLookupSetsUnsafe();
        void NotifyChanged();
    };
}
