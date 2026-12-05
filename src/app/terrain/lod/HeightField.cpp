#include "HeightField.h"
#include "sleek/node/scene.h"
#include "Cells.h"
#include "Quad.h"
#include <iostream>

namespace terrain
{
    HeightField::HeightField(sleek::scene3d::Scene *scene, sleek::driver::context *context, Layer *dt, QuadSize qsize, float scale)
        : Node(scene), pData(dt), ctx(context), quad_size(qsize), hscl(scale)
    {
        setMinimumQuality(HFQ_LOWLES);
        setMaximumQuality(HFQ_HIGHT);

        data_height = dt->height() / quad_size;
        data_width = dt->width() / quad_size;

        sleek::u32 y1 = 0;
        for(sleek::u32 y0 = 0; y0 < dt->height(); y0 += quad_size, ++y1)
        {
            sleek::u32 x1 = 0;
            for(sleek::u32 x0 = 0; x0 < dt->width(); x0 += quad_size, ++x1)
            {
                Quad *p = new Quad(this, dt, scale, 1);
                p->setQuadPositionInArray({(int)x1, (int)y1});
                p->setQuadPositionData({(int)x0, (int)y0});
                p->setQuadScaleData({(int)quad_size, (int)quad_size});
                data.push_back(p);
            }
        }

        cell_size = quad_size / 4;
        cell_height = dt->height() / (quad_size * cell_size);
        cell_width = dt->width() / (quad_size * cell_size);

        y1 = 0;
        for(sleek::u32 y0 = 0; y0 < dt->height(); y0 += quad_size * cell_size, ++y1)
        {
            sleek::u32 x1 = 0;
            for(sleek::u32 x0 = 0; x0 < dt->width(); x0 += quad_size * cell_size, ++x1)
            {
                Cells *tmp = new Cells(this, (float)cell_size, {(int)x0, (int)y0});
                tmp->cell = new Quad(this, dt, scale, (sleek::u8)cell_size);
                tmp->cell->setQuadPositionInArray({(int)x1, (int)y1});
                tmp->cell->setQuadPositionData({(int)x0, (int)y0});
                tmp->cell->setQuadScaleData({(int)quad_size, (int)quad_size});
                tmp->cell->owner = tmp;
                cell.push_back(tmp);
            }
        }

        for(auto *q : data)
            q->rebuildAdjacentQuad();
        for(auto *c : cell)
            if(c->cell)
                c->cell->rebuildAdjacentQuad();
        recalculate();
        std::cout << "HeightField " << data.size() << " quads, " << cell.size() << " cells" << std::endl;
    }

    HeightField::~HeightField()
    {
        for(auto *c : cell) delete c;
        for(auto *q : data) delete q;
    }

    void HeightField::setMinimumQuality(HeightFieldQuality i)
    {
        lq = (sleek::u8)i;
        while(lq > 0 && (1u << lq) >= quad_size)
            lq--;
    }

    void HeightField::setMaximumQuality(HeightFieldQuality i) { hq = (sleek::u8)i; }
    void HeightField::setLodDistance(float t) { lod_dest = t; }
    void HeightField::setWireframe(bool w) { wire = w; }
    void HeightField::setDebugBox(bool b) { debugBox = b; }

    void HeightField::setHeightScale(float t)
    {
        hscl = t;
        for(auto *q : data) q->setHeightScale(t);
        for(auto *c : cell) if(c->cell) c->cell->setHeightScale(t);
    }

    void HeightField::setScale(const sleek::math::vec3f &t) noexcept
    {
        for(auto *q : data)
            if(q) q->setScale(t);
        for(auto *c : cell)
            if(c->cell) c->cell->setScale(t);
    }

    void HeightField::recalculate()
    {
        bool first = true;
        for(auto *c : cell)
        {
            if(c->cell) c->cell->recalculate();
            bool cellFirst = true;
            for(auto *q : c->data)
            {
                q->recalculate();
                auto qb = q->getModifedBoundingBox();
                if(cellFirst) { c->boundingbox = qb; cellFirst = false; }
                else c->boundingbox.merge(qb);
                if(first) { boundingbox = qb; first = false; }
                else boundingbox.merge(qb);
            }
        }
        need = true;
    }

    void HeightField::animate(const sleek::math::vec3f &camera)
    {
        for(auto *q : data)
            if(q) q->preCalculateLodFactor(camera);

        bool changed = true;
        while(changed)
        {
            changed = false;
            for(auto *q : data)
            {
                if(!q) continue;
                Quad *nb[4] = {q->left, q->right, q->up, q->down};
                for(auto *n : nb)
                {
                    if(!n || n == q) continue;
                    if(q->calculateLOD >= n->calculateLOD + 2)
                    {
                        q->calculateLOD -= 1;
                        changed = true;
                    }
                }
            }
        }

        for(auto *q : data)
        {
            if(!q || q->currentLOD == q->calculateLOD) continue;
            q->currentLOD = q->calculateLOD;
            q->need = true;
            Quad *nb[4] = {q->left, q->right, q->up, q->down};
            for(auto *n : nb)
                if(n && n != q) n->need = true;
        }

        for(auto *c : cell)
            c->OnAnimate(camera);
    }

    void HeightField::render() noexcept
    {
        if(!enabled || !smgr)
            return;
        // The camera moves inside Scene::render, before this node is drawn.
        // Distance has to be measured from that position, or the detail trails the view.
        if(smgr->getCamera())
            animate(smgr->getCamera()->getPosition());
            
        Node::render();

        updatedTiles = 0;
        renderedTiles = 0;
        primitives = 0;

        if(mat)
            mat->setWireframe(wire ? sleek::driver::rwf_wireframe : sleek::driver::rwf_fill);

        auto *drawer = smgr->getDrawManager();
        auto *cam = smgr->getCamera();
        auto *frustum = cam ? cam->getViewFrustum() : nullptr;
        auto model = getModelMatrix();
        auto worldBox = [&](const sleek::math::aabbox3df &local) {
            auto mn = local.getUpperLeft();
            auto mx = local.getLowerRight();
            sleek::math::vec3f corner[8] = {
                {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mn.x, mx.y, mn.z}, {mx.x, mx.y, mn.z},
                {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mn.x, mx.y, mx.z}, {mx.x, mx.y, mx.z}
            };
            sleek::math::aabbox3df out;
            for(int i = 0; i < 8; ++i)
            {
                sleek::math::vec3f w(model * sleek::math::vec4f(corner[i], 1.f));
                if(i == 0) out = {w, w};
                else out.addInternalPoint(w);
            }
            return out;
        };
        for(auto *c : cell)
        {
            if(frustum && !c->data.empty() && !frustum->box(worldBox(c->boundingbox)))
                continue;
            c->render(drawer, pos);
        }

        if(debugBox)
        {
            auto edge = [&](Quad *q, sleek::math::pixel color) {
                if(!q)
                    return;
                auto b = q->getModifedBoundingBox();
                auto a = b.getUpperLeft();
                auto z = b.getLowerRight();
                sleek::math::vec3f p[8] = {
                    {a.x, a.y, a.z}, {z.x, a.y, a.z}, {z.x, a.y, z.z}, {a.x, a.y, z.z},
                    {a.x, z.y, a.z}, {z.x, z.y, a.z}, {z.x, z.y, z.z}, {a.x, z.y, z.z}
                };
                const int e[] = {0,1, 1,2, 2,3, 3,0, 4,5, 5,6, 6,7, 7,4, 0,4, 1,5, 2,6, 3,7};
                for(int i = 0; i < 24; i += 2)
                    drawer->drawLine(p[e[i]], p[e[i + 1]], color);
            };
            for(auto *c : cell)
            {
                if(frustum && !c->data.empty() && !frustum->box(worldBox(c->boundingbox)))
                    continue;
                if(c->CorQ)
                {
                    for(auto *q : c->data)
                        edge(q, {255, 255, 220, 40});
                }
                else
                    edge(c->cell, {255, 80, 180, 255});
            }
        }
        need = false;
    }
}
