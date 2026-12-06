#include "GameWorldMpLinker.h"

#include "BSP/BSPUtil.h"
#include "Utils/Logging/Log.h"

#include <nlohmann/json.hpp>
#include <cstring>

using namespace T6;
using namespace BSP;

namespace
{
    class GameWorldMpLinkerImpl : public GameWorldMpLinker
    {
    private:
        MemoryManager& m_memory;
        ISearchPath& m_search_path;
        AssetCreationContext& m_context;

        scr_string_t ScriptString(const nlohmann::json& js, const char* key) const
        {
            auto& strs = m_context.GetZone().m_script_strings;
            if (!js.contains(key) || !js[key].is_string() || js[key].get<std::string>().empty())
                return strs.AddOrGetScriptString(nullptr);
            return strs.AddOrGetScriptString(js[key].get<std::string>());
        }

        // Shep: BSP/pathdata.json (same layout as the BSP dumper's pathdata.json) -> compiled path network.
        // Without it the map ships 0 nodes and the game builds paths from node entities at load, which
        // drops every traversal (node_negotiation_begin "cannot find animscript").
        bool LoadPathData(GameWorldMp* gw)
        {
            const auto file = m_search_path.Open(BSPUtil::getFileNameForBSPAsset("pathdata.json"));
            if (!file.IsOpen())
                return false;

            nlohmann::json js;
            try
            {
                js = nlohmann::json::parse(*file.m_stream);
            }
            catch (const nlohmann::json::exception& e)
            {
                con::error("pathdata.json: {}", e.what());
                return false;
            }

            const auto& jn = js.at("nodes");
            const unsigned count = static_cast<unsigned>(jn.size());
            PathData& p = gw->path;
            p.nodeCount = count;
            p.originalNodeCount = count;
            p.nodes = m_memory.Alloc<pathnode_t>(count + 128);
            p.basenodes = m_memory.Alloc<pathbasenode_t>(count + 128);
            unsigned linkTotal = 0;
            for (unsigned i = 0; i < count; i++)
            {
                const auto& n = jn[i];
                auto& c = p.nodes[i].constant;
                c.type = static_cast<nodeType>(n.at("type").get<int>());
                c.spawnflags = n.value("spawnflags", 0);
                c.targetname = ScriptString(n, "targetname");
                c.script_linkName = ScriptString(n, "script_linkName");
                c.script_noteworthy = ScriptString(n, "script_noteworthy");
                c.target = ScriptString(n, "target");
                c.animscript = ScriptString(n, "animscript");
                c.animscriptfunc = 0;
                const auto& o = n.at("origin");
                c.vOrigin.x = o[0].get<float>();
                c.vOrigin.y = o[1].get<float>();
                c.vOrigin.z = o[2].get<float>();
                c.fAngle = n.value("angle", 0.0f);
                if (n.contains("forward"))
                {
                    c.forward.x = n["forward"][0].get<float>();
                    c.forward.y = n["forward"][1].get<float>();
                }
                c.fRadius = n.value("radius", 0.0f);
                c.minUseDistSq = n.value("minUseDistSq", 0.0f);
                c.wOverlapNode[0] = -1;
                c.wOverlapNode[1] = -1;
                const auto& jl = n.at("links");
                c.totalLinkCount = static_cast<uint16_t>(jl.size());
                c.Links = c.totalLinkCount ? m_memory.Alloc<pathlink_s>(c.totalLinkCount) : nullptr;
                for (unsigned l = 0; l < c.totalLinkCount; l++)
                {
                    auto& L = c.Links[l];
                    L.fDist = jl[l][0].get<float>();
                    L.nodeNum = static_cast<uint16_t>(jl[l][1].get<int>());
                    L.disconnectCount = 0;
                    L.negotiationLink = static_cast<char>(jl[l][3].get<int>());
                    L.flags = static_cast<char>(jl[l][4].get<int>());
                }
                linkTotal += c.totalLinkCount;
            }

            const std::string vis = js.value("pathVis", std::string());
            p.visBytes = static_cast<int>(vis.size() / 2);
            p.pathVis = p.visBytes ? m_memory.Alloc<char>(p.visBytes) : nullptr;
            for (int i = 0; i < p.visBytes; i++)
                p.pathVis[i] = static_cast<char>(std::stoi(vis.substr(i * 2, 2), nullptr, 16));
            p.smoothBytes = 0;
            p.smoothCache = nullptr;

            const auto& jt = js.at("tree");
            p.nodeTreeCount = static_cast<int>(jt.size());
            p.nodeTree = p.nodeTreeCount ? m_memory.Alloc<pathnode_tree_t>(p.nodeTreeCount) : nullptr;
            for (int i = 0; i < p.nodeTreeCount; i++)
            {
                const auto& e = jt[i];
                auto& t = p.nodeTree[i];
                t.axis = e.at("axis").get<int>();
                t.dist = e.value("dist", 0.0f);
                if (t.axis < 0)
                {
                    const auto& ns = e.at("nodes");
                    t.u.s.nodeCount = static_cast<int>(ns.size());
                    t.u.s.nodes = m_memory.Alloc<uint16_t>(ns.size() ? ns.size() : 1);
                    for (size_t k = 0; k < ns.size(); k++)
                        t.u.s.nodes[k] = static_cast<uint16_t>(ns[k].get<int>());
                }
                else
                {
                    t.u.child[0] = &p.nodeTree[e.at("child")[0].get<int>()];
                    t.u.child[1] = &p.nodeTree[e.at("child")[1].get<int>()];
                }
            }
            con::info("Path data: {} nodes, {} links, {} vis bytes, {} tree nodes", count, linkTotal, p.visBytes, p.nodeTreeCount);
            return true;
        }

    public:
        explicit GameWorldMpLinkerImpl(MemoryManager& memory, ISearchPath& searchPath, AssetCreationContext& context)
            : m_memory(memory),
              m_search_path(searchPath),
              m_context(context)
        {
        }

        GameWorldMp* linkGameWorldMp(BSPData* bsp) override
        {
            GameWorldMp* gameWorldMp = m_memory.Alloc<GameWorldMp>();

            gameWorldMp->name = m_memory.Dup(bsp->bspName.c_str());

            if (LoadPathData(gameWorldMp))
                return gameWorldMp;

            gameWorldMp->path.nodeCount = 0;
            gameWorldMp->path.originalNodeCount = 0;
            gameWorldMp->path.visBytes = 0;
            gameWorldMp->path.smoothBytes = 0;
            gameWorldMp->path.nodeTreeCount = 0;

            // The game has 128 empty nodes allocated
            int extraNodeCount = gameWorldMp->path.nodeCount + 128;
            gameWorldMp->path.nodes = m_memory.Alloc<pathnode_t>(extraNodeCount);
            gameWorldMp->path.basenodes = m_memory.Alloc<pathbasenode_t>(extraNodeCount);
            gameWorldMp->path.pathVis = nullptr;
            gameWorldMp->path.smoothCache = nullptr;
            gameWorldMp->path.nodeTree = nullptr;

            return gameWorldMp;
        }
    };
} // namespace

std::unique_ptr<GameWorldMpLinker> GameWorldMpLinker::Create(MemoryManager& memory, ISearchPath& searchPath, AssetCreationContext& context)
{
    return std::make_unique<GameWorldMpLinkerImpl>(memory, searchPath, context);
}
