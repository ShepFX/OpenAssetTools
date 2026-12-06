#include "PathDataDumperT5.h"

#include "Utils/Logging/Log.h"

#include <nlohmann/json.hpp>

using namespace T5;

namespace
{
    void DumpPath(AssetDumpingContext& context, const char* name, const PathData& p)
    {
        const auto& strs = context.m_zone.m_script_strings;
        auto str = [&](uint16_t i) -> std::string { return i < strs.Count() ? strs.Value(i) : std::string(); };
        nlohmann::json js;
        js["game"] = "t5";
        js["name"] = name ? name : "";
        js["nodeCount"] = p.nodeCount;
        js["chainNodeCount"] = p.chainNodeCount;
        js["visBytes"] = p.visBytes;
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
            n["origin"] = {c.vOrigin[0], c.vOrigin[1], c.vOrigin[2]};
            n["angle"] = c.fAngle;
            n["forward"] = {c.forward[0], c.forward[1]};
            n["radius"] = c.fRadius;
            n["minUseDistSq"] = c.minUseDistSq;
            n["overlap"] = {c.wOverlapNode[0], c.wOverlapNode[1]};
            n["chain"] = {c.wChainId, c.wChainDepth, c.wChainParent};
            auto& links = n["links"] = nlohmann::json::array();
            for (unsigned l = 0; l < c.totalLinkCount && c.Links; l++)
            {
                const auto& L = c.Links[l];
                links.push_back({L.fDist, L.nodeNum, static_cast<int>(L.disconnectCount), static_cast<int>(L.negotiationLink), 0});
            }
            const auto& d = p.nodes[i].dynamic;
            n["dyn"] = {d.wLinkCount, d.wOverlapCount, d.turretEntNumber, d.userCount};
            if (p.basenodes)
                n["base"] = {p.basenodes[i].vOrigin[0], p.basenodes[i].vOrigin[1], p.basenodes[i].vOrigin[2], p.basenodes[i].type};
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
        const auto f = context.OpenAssetFile(std::string("pathdata/") + (name ? name : "world") + ".pathdata.json");
        if (f)
            *f << js.dump(1);
        con::info("Dumped path data for {}: {} nodes, {} vis bytes, {} tree nodes", name ? name : "", p.nodeCount, p.visBytes, p.nodeTreeCount);
    }
} // namespace

namespace path_data
{
    void DumperGameWorldSpT5::DumpAsset(AssetDumpingContext& context, const XAssetInfo<GameWorldSp>& asset)
    {
        DumpPath(context, asset.Asset()->name, asset.Asset()->path);
    }

    void DumperGameWorldMpT5::DumpAsset(AssetDumpingContext& context, const XAssetInfo<GameWorldMp>& asset)
    {
        DumpPath(context, asset.Asset()->name, asset.Asset()->path);
    }
} // namespace path_data
