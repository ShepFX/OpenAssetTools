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

namespace path_data
{
    void DumperXModelCollT5::DumpAsset(AssetDumpingContext& context, const XAssetInfo<XModel>& asset)
    {
        const auto* m = asset.Asset();
        if (!m || !m->collSurfs || m->numCollSurfs <= 0)
            return;
        nlohmann::json js;
        js["name"] = m->name ? m->name : "";
        js["contents"] = m->contents;
        auto& surfs = js["surfs"] = nlohmann::json::array();
        for (int i = 0; i < m->numCollSurfs; i++)
        {
            const auto& cs = m->collSurfs[i];
            nlohmann::json e;
            e["contents"] = cs.contents;
            e["surfFlags"] = cs.surfFlags;
            e["bone"] = cs.boneIdx;
            e["mins"] = {cs.mins[0], cs.mins[1], cs.mins[2]};
            e["maxs"] = {cs.maxs[0], cs.maxs[1], cs.maxs[2]};
            auto& tris = e["tris"] = nlohmann::json::array();
            for (int t = 0; t < cs.numCollTris && cs.collTris; t++)
            {
                const auto& ct = cs.collTris[t];
                tris.push_back({ct.plane[0], ct.plane[1], ct.plane[2], ct.plane[3], ct.svec[0], ct.svec[1], ct.svec[2], ct.svec[3],
                                ct.tvec[0], ct.tvec[1], ct.tvec[2], ct.tvec[3]});
            }
            surfs.push_back(e);
        }
        const auto f = context.OpenAssetFile(std::string("xmodelcoll/") + (m->name ? m->name : "model") + ".json");
        if (f)
            *f << js.dump();
    }
} // namespace path_data

namespace
{
    void DumpStaticModels(AssetDumpingContext& context, const clipMap_t* c)
    {
        if (!c)
            return;
        nlohmann::json js;
        js["name"] = c->name ? c->name : "";
        auto& list = js["staticModels"] = nlohmann::json::array();
        for (unsigned i = 0; i < c->numStaticModels && c->staticModelList; i++)
        {
            const auto& m = c->staticModelList[i];
            list.push_back({{"model", m.xmodel && m.xmodel->name ? m.xmodel->name : ""},
                            {"origin", {m.origin[0], m.origin[1], m.origin[2]}},
                            {"absmin", {m.absmin[0], m.absmin[1], m.absmin[2]}},
                            {"absmax", {m.absmax[0], m.absmax[1], m.absmax[2]}}});
        }
        const auto f = context.OpenAssetFile("clipmap/staticmodels.json");
        if (f)
            *f << js.dump(1);
        con::info("Dumped {} clipmap static models", c->numStaticModels);
    }
} // namespace

namespace path_data
{
    void DumperClipMapPvsT5::DumpAsset(AssetDumpingContext& context, const XAssetInfo<clipMap_t>& asset)
    {
        DumpStaticModels(context, asset.Asset());
    }

    void DumperClipMapT5::DumpAsset(AssetDumpingContext& context, const XAssetInfo<clipMap_t>& asset)
    {
        DumpStaticModels(context, asset.Asset());
    }
} // namespace path_data
