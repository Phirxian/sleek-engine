#include "Cells.h"
#include "HeightField.h"
#include "Quad.h"

namespace terrain
{
    Cells::Cells(HeightField *r, float csize, sleek::math::vec2i origin) : root(r)
    {
        sleek::u32 x0 = (sleek::u32)origin.x / root->quad_size;
        sleek::u32 y0 = (sleek::u32)origin.y / root->quad_size;
        sleek::u32 x1 = ((sleek::u32)origin.x + root->quad_size * (sleek::u32)csize) / root->quad_size;
        sleek::u32 y1 = ((sleek::u32)origin.y + root->quad_size * (sleek::u32)csize) / root->quad_size;
        for(sleek::u32 x = x0; x < x1 && x < root->data_width; ++x)
        for(sleek::u32 y = y0; y < y1 && y < root->data_height; ++y)
        {
            Quad *tmp = root->data[y * root->data_width + x];
            tmp->owner = this;
            data.push_back(tmp);
        }
    }

    Cells::~Cells()
    {
        delete cell;
    }

    sleek::u32 Cells::OnAnimate(const sleek::math::vec3f &camera)
    {
        last = CorQ;
        if(data.empty())
            return 0;
        (void)camera;

        for(size_t i = 0; i + 1 < data.size(); ++i)
        {
            if(data[i]->calculateLOD > root->hq && data[i]->calculateLOD != data[i + 1]->calculateLOD)
            {
                CorQ = true;
                return (sleek::u32)data.size();
            }
        }
        cell->preCalculateLodFactor(camera);
        if(cell->currentLOD != cell->calculateLOD || last)
            cell->need = true;
        if(cell->currentLOD != cell->calculateLOD)
            cell->currentLOD = cell->calculateLOD;
        CorQ = false;
        return 1;
    }

    void Cells::render(sleek::driver::driver *drawer, const sleek::math::vec3f &origin)
    {
        auto draw = [&](Quad *q) {
            if(!q || !q->visible)
                return;
            q->updateLod(false);
            if(q->getLodMeshBuffer() && !q->getLodMeshBuffer()->indices.empty())
            {
                drawer->drawMesh(q->getLodMeshBuffer(), origin);
                root->renderedTiles++;
                root->primitives += (sleek::u32)q->getLodMeshBuffer()->indices.size();
            }
        };
        // Far away every quad in the cell shares a level, so one cell mesh
        // stands in for the 8x8 quads. Near the camera the levels differ and
        // the individual quads are drawn instead.
        if(CorQ)
        {
            for(auto *q : data)
                draw(q);
        }
        else
            draw(cell);
    }
}
