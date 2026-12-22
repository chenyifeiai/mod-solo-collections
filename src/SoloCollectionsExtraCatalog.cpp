#include "SoloCollectionsExtraCatalog.h"

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace SoloCollections
{
namespace
{
std::mutex& StatsMutex()
{
    static std::mutex mutex;
    return mutex;
}

ExtraCatalogLoadStats& MutableStats()
{
    static ExtraCatalogLoadStats stats;
    return stats;
}

std::string Trim(std::string_view sv)
{
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r' || sv.front() == '\n'))
        sv.remove_prefix(1);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r' || sv.back() == '\n'))
        sv.remove_suffix(1);
    return std::string(sv);
}

std::vector<std::string> Split(std::string const& line, char delim)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true)
    {
        std::size_t pos = line.find(delim, start);
        if (pos == std::string::npos)
        {
            out.push_back(Trim(std::string_view(line).substr(start)));
            return out;
        }
        out.push_back(Trim(std::string_view(line).substr(start, pos - start)));
        start = pos + 1;
    }
}

bool ParseU32(std::string const& text, std::uint32_t& out)
{
    if (text.empty())
        return false;
    try
    {
        std::size_t idx = 0;
        unsigned long val = std::stoul(text, &idx, 10);
        if (idx != text.size() || val > 0xFFFFFFFFUL)
            return false;
        out = static_cast<std::uint32_t>(val);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

std::filesystem::path ResolveExtraCatalogDir()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    if (char const* env = std::getenv("SOLO_COLLECTIONS_EXTRA_DIR"); env && *env)
    {
        fs::path p(env);
        if (fs::is_directory(p, ec))
            return p;
    }
    for (char const* candidate : { "/srv/wow/data/solo_collections", "data/solo_collections", "./solo_collections" })
    {
        fs::path p(candidate);
        if (fs::is_directory(p, ec))
            return p;
    }
    return {};
}
}

std::size_t AppendExtraMountCollections(std::vector<MountCollectionDefinition>& out)
{
    namespace fs = std::filesystem;
    fs::path dir = ResolveExtraCatalogDir();
    if (dir.empty())
        return 0;

    fs::path file = dir / "mounts.tsv";
    std::ifstream in(file);
    if (!in.is_open())
        return 0;

    std::unordered_set<std::uint32_t> existingIds;
    std::unordered_set<std::uint32_t> existingSpells;
    existingIds.reserve(out.size() * 2 + 64);
    existingSpells.reserve(out.size() * 2 + 64);
    for (MountCollectionDefinition const& m : out)
    {
        existingIds.insert(m.Id.Value());
        for (std::uint32_t sp : m.UnlockSpellIds)
            existingSpells.insert(sp);
        if (m.CanonicalActionSpellId != 0)
            existingSpells.insert(m.CanonicalActionSpellId);
    }

    std::size_t added = 0;
    std::string line;
    while (std::getline(in, line))
    {
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;
        std::vector<std::string> cols = Split(trimmed, '\t');
        if (cols.size() < 6)
            continue;
        std::uint32_t collId = 0, spellId = 0, creatureId = 0, ridingSkill = 0, flyingFlag = 0;
        if (!ParseU32(cols[0], collId) || cols[1].empty() || !ParseU32(cols[2], spellId) ||
            !ParseU32(cols[3], creatureId) || !ParseU32(cols[4], ridingSkill) || !ParseU32(cols[5], flyingFlag))
            continue;
        if (collId == 0 || spellId == 0 || creatureId == 0)
            continue;
        if (existingIds.contains(collId) || existingSpells.contains(spellId))
            continue;

        bool isFlying = flyingFlag != 0;
        MountCollectionDefinition def;
        def.Id = CollectionId{ collId };
        def.Key = cols[1];
        def.CanonicalSpellId = spellId;
        def.CreatureIds = { creatureId };
        def.UnlockSpellIds = { spellId };
        def.ActionVariants = { { spellId, { 0u }, { 0u }, ridingSkill, isFlying } };
        def.PreviewCreatureEntry = creatureId;
        def.Lifecycle = CatalogLifecycle::Active;
        def.JournalVisible = true;
        def.Actionable = true;
        def.Draggable = true;
        def.RandomEligible = true;
        def.CanonicalActionSpellId = spellId;
        def.Capability = isFlying ? MountCapability::Flying : MountCapability::Ground;
        def.ExclusionReason = MountExclusionReason::None;

        existingIds.insert(collId);
        existingSpells.insert(spellId);
        out.push_back(std::move(def));
        ++added;
    }

    {
        std::scoped_lock lock(StatsMutex());
        MutableStats().Directory = dir.string();
        MutableStats().Mounts = added;
    }
    return added;
}

std::size_t AppendExtraAppearanceCollections(std::vector<AppearanceCollectionDefinition>& out)
{
    namespace fs = std::filesystem;
    fs::path dir = ResolveExtraCatalogDir();
    if (dir.empty())
        return 0;

    fs::path file = dir / "appearances.tsv";
    std::ifstream in(file);
    if (!in.is_open())
        return 0;

    std::unordered_set<std::uint32_t> existingIds;
    std::unordered_set<std::uint32_t> existingSources;
    existingIds.reserve(out.size() * 2 + 1024);
    existingSources.reserve(out.size() * 2 + 1024);
    for (AppearanceCollectionDefinition const& a : out)
    {
        existingIds.insert(a.Id.Value());
        for (std::uint32_t sid : a.SourceItemIds)
            existingSources.insert(sid);
    }

    std::size_t added = 0;
    std::string line;
    while (std::getline(in, line))
    {
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;
        std::vector<std::string> cols = Split(trimmed, '\t');
        if (cols.size() < 7)
            continue;
        std::uint32_t collId = 0, displayId = 0, slotFamily = 0, itemClass = 0, itemSubclass = 0, primaryItem = 0;
        if (!ParseU32(cols[0], collId) || !ParseU32(cols[1], displayId) || !ParseU32(cols[2], slotFamily) ||
            !ParseU32(cols[3], itemClass) || !ParseU32(cols[4], itemSubclass) || !ParseU32(cols[5], primaryItem))
            continue;
        if (collId < 10 || displayId == 0 || slotFamily == 0 || primaryItem == 0)
            continue;
        if (existingIds.contains(collId))
            continue;

        std::vector<std::uint32_t> sources;
        for (std::string const& tok : Split(cols[6], ','))
        {
            std::uint32_t sid = 0;
            if (ParseU32(tok, sid) && sid > 0 && !existingSources.contains(sid))
            {
                existingSources.insert(sid);
                sources.push_back(sid);
            }
        }
        if (sources.empty())
            continue;

        existingIds.insert(collId);
        out.push_back({ CollectionId{ collId }, displayId, slotFamily, itemClass, itemSubclass, primaryItem, std::move(sources) });
        ++added;
    }

    {
        std::scoped_lock lock(StatsMutex());
        MutableStats().Directory = dir.string();
        MutableStats().Appearances = added;
    }
    return added;
}

std::size_t AppendExtraSetCollections(std::vector<SetCollectionDefinition>& out)
{
    namespace fs = std::filesystem;
    fs::path dir = ResolveExtraCatalogDir();
    if (dir.empty())
        return 0;

    fs::path file = dir / "sets.tsv";
    std::ifstream in(file);
    if (!in.is_open())
        return 0;

    std::unordered_set<std::uint32_t> existingIds;
    existingIds.reserve(out.size() * 2 + 128);
    for (SetCollectionDefinition const& s : out)
        existingIds.insert(s.Id.Value());

    std::size_t added = 0;
    std::string line;
    while (std::getline(in, line))
    {
        std::string trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;
        std::vector<std::string> cols = Split(trimmed, '\t');
        if (cols.size() < 4)
            continue;
        std::uint32_t collId = 0, itemSetId = 0;
        if (!ParseU32(cols[0], collId) || cols[1].empty() || !ParseU32(cols[2], itemSetId))
            continue;
        if (collId == 0 || itemSetId == 0 || existingIds.contains(collId))
            continue;

        std::vector<SetMemberDefinition> members;
        std::unordered_set<std::string> seenMemberKeys;
        for (std::string const& mtok : Split(cols[3], ';'))
        {
            if (mtok.empty())
                continue;
            std::vector<std::string> parts = Split(mtok, ':');
            if (parts.size() < 4)
                continue;
            std::uint32_t appId = 0, itemId = 0;
            if (parts[0].empty() || parts[1].empty() || !ParseU32(parts[2], appId) || !ParseU32(parts[3], itemId))
                continue;
            if (appId == 0 || itemId == 0 || !seenMemberKeys.insert(parts[0]).second)
                continue;
            members.push_back({ parts[0], parts[1], true, { CollectionId{ appId } }, { itemId } });
        }
        if (members.empty())
            continue;

        SetCollectionDefinition def;
        def.Id = CollectionId{ collId };
        def.Key = cols[1];
        def.ItemSetId = itemSetId;
        def.ClassPolicy = SetClassPolicyMode::Any;
        def.AllowedClassKeys = {};
        def.Variants = { { "default", 1u, true, SetVariantLifecycle::Active, std::move(members) } };

        existingIds.insert(collId);
        out.push_back(std::move(def));
        ++added;
    }

    {
        std::scoped_lock lock(StatsMutex());
        MutableStats().Directory = dir.string();
        MutableStats().Sets = added;
    }
    return added;
}

ExtraCatalogLoadStats const& GetExtraCatalogLoadStats()
{
    std::scoped_lock lock(StatsMutex());
    return MutableStats();
}
}
