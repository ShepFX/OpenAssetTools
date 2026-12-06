#include "BSPDumperT6.h"

#include "BSPUnlinker.h"
#include "BSPWriter.h"

#include <nlohmann/json.hpp>

using namespace T6;
using namespace BSP;


namespace
{
    // Shep: dump GameWorldMp path data (nodes, links, vis, tree) as JSON so we can see how stock maps store it.
    void dumpPathData(AssetDumpingContext& context, const GameWorldMp* gw)
    {
        if (!gw)
            return;
        const auto& strs = context.m_zone.m_script_strings;
        auto str = [&](uint16_t i) -> std::string { return i < strs.Count() ? strs.Value(i) : std::string(); };
        const PathData& p = gw->path;
        nlohmann::json js;
        js["nodeCount"] = p.nodeCount;
        js["originalNodeCount"] = p.originalNodeCount;
        js["visBytes"] = p.visBytes;
        js["smoothBytes"] = p.smoothBytes;
        js["nodeTreeCount"] = p.nodeTreeCount;
        auto& nodes = js["nodes"] = nlohmann::json::array();
        for (unsigned i = 0; i < p.nodeCount && p.nodes; i++)
        {
            const auto& c = p.nodes[i].constant;
            nlohmann::json n;
            n["type"] = static_cast<int>(c.type);
            n["spawnflags"] = c.spawnflags;
            n["targetname"] = str(c.targetname);
            n["script_linkName"] = str(c.script_linkName);
            n["script_noteworthy"] = str(c.script_noteworthy);
            n["target"] = str(c.target);
            n["animscript"] = str(c.animscript);
            n["animscriptfunc"] = c.animscriptfunc;
            n["origin"] = {c.vOrigin.x, c.vOrigin.y, c.vOrigin.z};
            n["angle"] = c.fAngle;
            n["forward"] = {c.forward.x, c.forward.y};
            n["radius"] = c.fRadius;
            n["minUseDistSq"] = c.minUseDistSq;
            n["overlap"] = {c.wOverlapNode[0], c.wOverlapNode[1]};
            auto& links = n["links"] = nlohmann::json::array();
            for (unsigned l = 0; l < c.totalLinkCount && c.Links; l++)
            {
                const auto& L = c.Links[l];
                links.push_back({L.fDist, L.nodeNum, static_cast<int>(L.disconnectCount), static_cast<int>(L.negotiationLink), static_cast<int>(L.flags)});
            }
            const auto& d = p.nodes[i].dynamic;
            n["dyn"] = {d.wLinkCount, d.wOverlapCount, d.turretEntNumber, d.userCount};
            if (p.basenodes)
                n["base"] = {p.basenodes[i].vOrigin.x, p.basenodes[i].vOrigin.y, p.basenodes[i].vOrigin.z, p.basenodes[i].type};
            nodes.push_back(n);
        }
        std::string vis;
        static const char* hex = "0123456789abcdef";
        for (int i = 0; i < p.visBytes && p.pathVis; i++)
        {
            vis += hex[(static_cast<unsigned char>(p.pathVis[i]) >> 4) & 15];
            vis += hex[static_cast<unsigned char>(p.pathVis[i]) & 15];
        }
        js["pathVis"] = vis;
        auto& tree = js["tree"] = nlohmann::json::array();
        for (int i = 0; i < p.nodeTreeCount && p.nodeTree; i++)
        {
            const auto& t = p.nodeTree[i];
            nlohmann::json e;
            e["axis"] = t.axis;
            e["dist"] = t.dist;
            if (t.axis < 0)
            {
                auto& ns = e["nodes"] = nlohmann::json::array();
                for (int k = 0; k < t.u.s.nodeCount && t.u.s.nodes; k++)
                    ns.push_back(t.u.s.nodes[k]);
            }
            else
            {
                e["child"] = {t.u.child[0] ? static_cast<long long>(t.u.child[0] - p.nodeTree) : -1,
                              t.u.child[1] ? static_cast<long long>(t.u.child[1] - p.nodeTree) : -1};
            }
            tree.push_back(e);
        }
        const auto f = context.OpenAssetFile("bsp/pathdata.json");
        if (f)
            *f << js.dump(1);
        con::info("Dumped path data: {} nodes, {} vis bytes, {} tree nodes", p.nodeCount, p.visBytes, p.nodeTreeCount);
    }
} // namespace

[[nodiscard]] std::optional<asset_type_t> DumperT6::GetHandlingAssetType() const
{
    return std::nullopt;
}

[[nodiscard]] size_t DumperT6::GetProgressTotalCount(AssetDumpingContext& context) const
{
    return 0;
}

void DumperT6::Dump(AssetDumpingContext& context)
{
    const auto& gfxWorldPool = context.m_zone.m_pools.PoolAssets<T6::AssetGfxWorld>();
    if (gfxWorldPool.size() != 1)
        return;

    con::info("BSP Dumping Started");

    const auto& colWorldPool = context.m_zone.m_pools.PoolAssets<T6::AssetClipMapPvs>();
    const auto& mapEntsPool = context.m_zone.m_pools.PoolAssets<T6::AssetMapEnts>();
    const auto& comWorldPool = context.m_zone.m_pools.PoolAssets<T6::AssetComWorld>();
    const auto& gameWorldMpPool = context.m_zone.m_pools.PoolAssets<T6::AssetGameWorldMp>();
    const auto& skinnedvertsPool = context.m_zone.m_pools.PoolAssets<T6::AssetSkinnedVerts>();
    const auto& lightDefPool = context.m_zone.m_pools.PoolAssets<T6::AssetLightDef>();
    const auto* mapEntsInfo = *mapEntsPool.begin();
    const auto* colWorldInfo = *colWorldPool.begin();
    const auto* comWorldInfo = *comWorldPool.begin();
    const auto* gfxWorldInfo = *gfxWorldPool.begin();
    const auto* gameWorldMpInfo = *gameWorldMpPool.begin();
    const auto* skinnedvertsInfo = *skinnedvertsPool.begin();
    BSPData dumpData;
    BSPAssetPtrs assetPtrs;
    assetPtrs.mapEnts = mapEntsInfo->Asset();
    assetPtrs.clipmap = colWorldInfo->Asset();
    assetPtrs.comworld = comWorldInfo->Asset();
    assetPtrs.gfxworld = gfxWorldInfo->Asset();
    assetPtrs.gameWorldMp = gameWorldMpInfo->Asset();
    assetPtrs.skinnedverts = skinnedvertsInfo->Asset();
    for (const auto& lightDef : lightDefPool)
        assetPtrs.lightDefs.emplace_back(lightDef->Asset());
    dumpPathData(context, assetPtrs.gameWorldMp);
    dumpBSPData(dumpData, context.m_zone.m_name, assetPtrs);

    con::info("BSP Writing Started");

    const std::unique_ptr<std::ostream> gfxAssetFile = context.OpenAssetFile("bsp/map_gfx.glb");
    if (!gfxAssetFile)
    {
        con::error("Unable to open bsp output bsp/map_gfx.glb file.");
        return;
    }
    const std::unique_ptr<std::ostream> colAssetFile = context.OpenAssetFile("bsp/map_col.glb");
    if (!colAssetFile)
    {
        con::error("Unable to open bsp output bsp/map_col.glb file.");
        return;
    }

    writeDumpDataToGltf(dumpData, gfxAssetFile, colAssetFile);

    con::info("Dumped BSP \"{}\"", context.m_zone.m_name);

    context.IncrementProgress();
}
