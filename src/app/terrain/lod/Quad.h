#pragma once

#include "sleek/driver/mesh.h"
#include "sleek/math/math.h"
#include <memory>

namespace terrain
{
    class Cells;
    class HeightField;
    class Layer;

    class Quad
    {
        public:
            enum ADJACENT_QUAD
            {
                HEQ_CURRENT = 0,
                HEQ_NORD = 1,
                HEQ_SUD = 2,
                HEQ_OUEST = 4,
                HEQ_EST = 8
            };

            Quad(HeightField *root, Layer *hm, float scale, sleek::u8 data_step);
            ~Quad();

            void recalculate();
            void preCalculateLodFactor(const sleek::math::vec3f &camera);
            void rebuildAdjacentQuad();
            void upload();

            void setQuadPositionData(sleek::math::vec2i);
            void setQuadPositionInArray(sleek::math::vec2i);
            void setQuadScaleData(sleek::math::vec2i);
            void setHeightScale(float);
            void setScale(sleek::math::vec3f);
            void setPosition(sleek::math::vec3f);

            sleek::u16 getCalculatedLod() const { return (sleek::u16)calculateLOD; }
            sleek::math::aabbox3df getModifedBoundingBox() const;
            sleek::math::vec2i getQuadPositionInArray() const { return position_array; }
            sleek::driver::mesh *getLodMeshBuffer() const { return RenderMesh.get(); }

            bool visible = true;
        protected:
            bool updateLod(bool force);
            int meshLod() const;
            void calculateVertice();
            void calculateIndice();
            void computeBorder();
            void computeEdge();
            Quad *getAdjacentQuad(ADJACENT_QUAD);
            Quad *calcAdjacentQuad(ADJACENT_QUAD);

            bool need = true;
            sleek::math::vec2i position_array;
            sleek::math::vec2i position_data;
            sleek::math::aabbox3df boundingbox;
            sleek::math::vec3f scl{1, 1, 1};
            sleek::math::vec3f pos{0, 0, 0};
            float Scale = 1.f;
            sleek::u32 Width = 0, Height = 0, calculateLOD = 1, currentLOD = 1;
            sleek::u8 data_step = 1;
            std::shared_ptr<sleek::driver::mesh> RenderMesh;
            Layer *data = nullptr;
            HeightField *root = nullptr;
            Cells *owner = nullptr;
            Quad *left = nullptr;
            Quad *right = nullptr;
            Quad *up = nullptr;
            Quad *down = nullptr;

            friend class HeightField;
            friend class Cells;
    };
}
