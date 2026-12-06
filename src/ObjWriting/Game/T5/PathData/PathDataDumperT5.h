#pragma once

#include "Dumping/AbstractAssetDumper.h"
#include "Game/T5/T5.h"

namespace path_data
{
    // Shep: dumps GameWorldSp/Mp path data (nodes, links, vis, tree) to <name>.pathdata.json
    class DumperGameWorldSpT5 final : public AbstractAssetDumper<T5::AssetGameWorldSp>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T5::AssetGameWorldSp::Type>& asset) override;
    };

    class DumperGameWorldMpT5 final : public AbstractAssetDumper<T5::AssetGameWorldMp>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T5::AssetGameWorldMp::Type>& asset) override;
    };

    // Shep: dumps XModel collision surfaces (static-model player collision) to xmodelcoll/<name>.json
    class DumperXModelCollT5 final : public AbstractAssetDumper<T5::AssetXModel>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T5::AssetXModel::Type>& asset) override;
    };

    // Shep: dumps the clipmap's static model list (props with collision) to clipmap/<name>.staticmodels.json
    class DumperClipMapPvsT5 final : public AbstractAssetDumper<T5::AssetClipMapPvs>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T5::AssetClipMapPvs::Type>& asset) override;
    };

    class DumperClipMapT5 final : public AbstractAssetDumper<T5::AssetClipMap>
    {
    protected:
        void DumpAsset(AssetDumpingContext& context, const XAssetInfo<T5::AssetClipMap::Type>& asset) override;
    };
} // namespace path_data
