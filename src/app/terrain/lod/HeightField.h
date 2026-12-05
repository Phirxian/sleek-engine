#pragma once

#include "../layer.h"
#include "sleek/node/node.h"
#include "sleek/driver/context.h"
#include <vector>

namespace terrain
{
    enum HeightFieldQuality
    {
        HFQ_ULTRA_HIGHT,
        HFQ_HIGHT,
        HFQ_NORMAL,
        HFQ_LOW,
        HFQ_LOWLES,
        HFQ_ULTRA_LOW,
        HFQ_EXTRA_LOW,
        HFQ_COUNT
    };

    enum QuadSize
    {
        QDS_SMALL = 8,
        QDS_SMALLES = 16,
        QDS_NORMAL = 32,
        QDS_HIGHT = 64,
        QDS_HIGHTES = 128
    };

    class Cells;
    class Quad;

    // Geomipmap height field: tiles, per-tile LOD from camera distance,
    // and a coarser cell mesh when every tile in the cell shares a low LOD.
    class HeightField : public sleek::scene3d::Node
    {
        public:
            HeightField(sleek::scene3d::Scene *scene, sleek::driver::context *ctx, Layer *data,
                        QuadSize quad_size = QDS_NORMAL, float scale = 1.f);
            ~HeightField() override;

            void recalculate();
            void animate(const sleek::math::vec3f &camera);

            void setLodDistance(float);
            void setHeightScale(float);
            void setScale(const sleek::math::vec3f&) noexcept override;
            void setMinimumQuality(HeightFieldQuality);
            void setMaximumQuality(HeightFieldQuality);
            void setWireframe(bool);
            void setDebugBox(bool);

            float getLodDistance() const { return lod_dest; }
            float getHeightScale() const { return hscl; }
            HeightFieldQuality getMinimumQuality() const { return (HeightFieldQuality)lq; }
            HeightFieldQuality getMaximumQuality() const { return (HeightFieldQuality)hq; }
            const sleek::math::aabbox3df &getBoundingBox() const { return boundingbox; }
            Layer *getQuadData() const { return pData; }

            sleek::u32 getNumberTitleIsUpdated() const { return updatedTiles; }
            sleek::u32 getNumberTitleIsRender() const { return renderedTiles; }
            sleek::u32 getPrimitiveCountDraw() const { return primitives; }

            void render() noexcept override;

            std::vector<Cells*> cell;
            std::vector<Quad*> data;
        protected:
            Layer *pData;
            sleek::driver::context *ctx;
            sleek::u32 data_height = 0, data_width = 0, quad_size = 0;
            sleek::u32 cell_height = 0, cell_width = 0, cell_size = 0;
            float hscl = 1.f, lod_dest = 650.f;
            sleek::math::aabbox3df boundingbox;
            sleek::u8 hq = HFQ_HIGHT, lq = HFQ_LOWLES;
            bool need = true;
            bool wire = false;
            bool debugBox = false;
            sleek::u32 updatedTiles = 0;
            sleek::u32 renderedTiles = 0;
            sleek::u32 primitives = 0;

            friend class Quad;
            friend class Cells;
    };
}
