#include "Quad.h"
#include "HeightField.h"
#include "../layer.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace terrain
{
    namespace
    {
        void tri(std::vector<sleek::math::index<3>> &idx, sleek::u32 nvert, sleek::u32 a, sleek::u32 b, sleek::u32 c)
        {
            if(a >= nvert || b >= nvert || c >= nvert)
                return;
            if(a == b || b == c || a == c)
                return;
            idx.push_back({a, c, b});
        }
    }

    Quad::Quad(HeightField *mgr, Layer *hm, float scale, sleek::u8 step)
        : data(hm), root(mgr), Scale(scale),
          currentLOD(mgr->getMinimumQuality()), calculateLOD(mgr->getMinimumQuality()),
          data_step(step)
    {
        RenderMesh = std::make_shared<sleek::driver::mesh>();
    }

    Quad::~Quad() = default;

    void Quad::recalculate()
    {
        calculateVertice();
        calculateIndice();
        upload();
    }

    void Quad::upload()
    {
        if(!RenderMesh)
            return;
        if(!RenderMesh->getIdentifier())
            root->ctx->createVAO(RenderMesh.get(), sleek::driver::VAO_DYNAMIC, sleek::driver::VAO_DYNAMIC);
        else
            RenderMesh->getIdentifier()->update();
    }

    void Quad::calculateVertice()
    {
        RenderMesh->vertices.resize(Width * Height);
        bool first = true;
        for(sleek::u32 x = 0; x < Width; ++x)
        {
            sleek::u32 x_ratio = position_data.x + x * data_step;
            float uv_x = data->width() ? (float)x_ratio / (float)data->width() : 0.f;
            for(sleek::u32 y = 0; y < Height; ++y)
            {
                sleek::u32 y_ratio = position_data.y + y * data_step;
                float uv_y = data->height() ? (float)y_ratio / (float)data->height() : 0.f;
                float z = (float)data->getData(std::min(x_ratio, data->width()), std::min(y_ratio, data->height()));
                sleek::math::vertex vtx;
                vtx.Coord = {uv_x, uv_y};
                vtx.Normal = data->getnormal(std::min(x_ratio, data->width()), std::min(y_ratio, data->height()), Scale);
                vtx.Pos = sleek::math::vec3f((float)x_ratio, Scale * z, (float)y_ratio) * scl;
                vtx.Color = {32, 32, 32, 255};
                RenderMesh->vertices[y * Width + x] = vtx;
                if(first) { boundingbox = {vtx.Pos, vtx.Pos}; first = false; }
                else boundingbox.addInternalPoint(vtx.Pos);
            }
        }
    }

    void Quad::preCalculateLodFactor(const sleek::math::vec3f &cPos)
    {
        auto box = getModifedBoundingBox();
        auto mn = box.getUpperLeft();
        auto mx = box.getLowerRight();
        sleek::math::vec3f nearest(
            glm::clamp(cPos.x, std::min(mn.x, mx.x), std::max(mn.x, mx.x)),
            glm::clamp(cPos.y, std::min(mn.y, mx.y), std::max(mn.y, mx.y)),
            glm::clamp(cPos.z, std::min(mn.z, mx.z), std::max(mn.z, mx.z)));
        float dist = glm::length(cPos - nearest);
        int nLod = (int)(dist / std::max(root->lod_dest, 1.f));
        if(nLod > root->lq) calculateLOD = root->lq;
        else if(nLod < root->hq) calculateLOD = root->hq;
        else calculateLOD = nLod;
    }

    void Quad::rebuildAdjacentQuad()
    {
        left = calcAdjacentQuad(HEQ_OUEST);
        right = calcAdjacentQuad(HEQ_EST);
        up = calcAdjacentQuad(HEQ_NORD);
        down = calcAdjacentQuad(HEQ_SUD);
    }

    Quad *Quad::getAdjacentQuad(ADJACENT_QUAD edge)
    {
        switch(edge)
        {
            case HEQ_OUEST: return left ? left : this;
            case HEQ_EST: return right ? right : this;
            case HEQ_NORD: return up ? up : this;
            case HEQ_SUD: return down ? down : this;
            default: return this;
        }
    }

    Quad *Quad::calcAdjacentQuad(ADJACENT_QUAD edge)
    {
        int x = position_array.x;
        int y = position_array.y;
        if(edge & HEQ_OUEST) x--;
        if(edge & HEQ_EST) x++;
        if(edge & HEQ_NORD) y++;
        if(edge & HEQ_SUD) y--;
        if(x < 0 || y < 0 || x >= (int)root->data_width || y >= (int)root->data_height)
            return this;
        return root->data[y * root->data_width + x];
    }

    int Quad::meshLod() const
    {
        int lod = (int)currentLOD;
        lod = currentLOD < root->lq ? (int)root->lq : (int)currentLOD;
        lod = currentLOD > root->hq ? (int)currentLOD : (int)root->hq;
        if(data_step != 1) lod = 1;
        return lod;
    }

    void Quad::calculateIndice()
    {
        const int lod = meshLod();

        const sleek::u32 step = 1u << lod;
        const sleek::u32 step2 = 1u << (lod < 1 ? 1 : lod - 1);
        const sleek::u32 nvert = Width * Height;
        auto &idx = RenderMesh->indices;
        idx.clear();

        auto push = [&](sleek::u32 a, sleek::u32 b, sleek::u32 c) { tri(idx, nvert, a, b, c); };

        if(lod & 1)
        {
            sleek::u32 yStep = Height > 2 * step ? Height - 2 * step : 0;
            sleek::u32 xStep = Width > 2 * step ? Width - 2 * step : 0;
            for(sleek::u32 y = step; y < yStep; y += step)
            for(sleek::u32 x = step; x < xStep; x += step)
            {
                sleek::u32 n = y * Width + x;
                sleek::u32 sH = step * Height;
                push(n + sH, n + sH + step, n + step);
                push(n + sH, n + step, n);
            }
        }
        else
        {
            sleek::u32 yStep = Height > step + 1 ? Height - step - 1 : 0;
            sleek::u32 xStep = Width > step + 1 ? Width - step - 1 : 0;
            sleek::u32 sH = step * Height;
            sleek::u32 s2H = step2 * Height;
            for(sleek::u32 y = step; y < yStep; y += step)
            for(sleek::u32 x = step; x < xStep; x += step)
            {
                sleek::u32 n = y * Width + x;
                push(n + sH, n + s2H + step2, n);
                push(n, n + s2H + step2, n + step);
                push(n + step, n + s2H + step2, n + sH + step);
                push(n + sH + step, n + s2H + step2, n + sH);
            }
        }
        computeEdge();
        computeBorder();
    }

    void Quad::computeBorder()
    {
        const int lod = meshLod();
        const sleek::u32 step = 1u << lod;
        const sleek::u32 step2 = 1u << (lod + 1);
        const sleek::u32 nvert = Width * Height;
        auto &idx = RenderMesh->indices;
        auto push = [&](sleek::u32 a, sleek::u32 b, sleek::u32 c) { tri(idx, nvert, a, b, c); };
        const sleek::u32 sH = step * Height;
        const sleek::u32 sHs = sH + step;
        const sleek::u32 sHs2 = sH + step2;
        const sleek::u32 s2H = step2 * Height;
        const sleek::u32 s2Hs = s2H + step;
        const sleek::u32 s2Hs2 = s2H + step2;
        auto coarser = [&](ADJACENT_QUAD e) {
            return getAdjacentQuad(e)->calculateLOD > calculateLOD;
        };

        sleek::u32 n = 0;
        if(coarser(HEQ_SUD)) push(n, n + sHs, n + step2);
        else { push(n, n + sHs, n + step); push(n + step, n + sHs, n + step2); }
        push(n + step2, n + sHs, n + sHs2);
        if(coarser(HEQ_OUEST)) push(n, n + s2H, n + sHs);
        else { push(n, n + sH, n + sHs); push(n + sH, n + s2H, n + sHs); }
        push(n + sHs, n + s2H, n + s2Hs);

        n = Width - step2 - 1;
        push(n, n + sH, n + sHs);
        if(coarser(HEQ_SUD)) push(n, n + sHs, n + step2);
        else { push(n, n + sHs, n + step); push(n + sHs, n + step2, n + step); }
        if(coarser(HEQ_EST)) push(n + sHs, n + s2Hs2, n + step2);
        else { push(n + sHs, n + sHs2, n + step2); push(n + sHs, n + s2Hs2, n + sHs2); }
        push(n + sHs, n + s2Hs, n + s2Hs2);

        n = (Height - step2 - 1) * Width;
        push(n, n + sHs, n + step);
        if(coarser(HEQ_OUEST)) push(n, n + s2H, n + sHs);
        else { push(n, n + sH, n + sHs); push(n + sH, n + s2H, n + sHs); }
        if(coarser(HEQ_NORD)) push(n + s2H, n + s2Hs2, n + sHs);
        else { push(n + s2H, n + s2Hs, n + sHs); push(n + s2Hs, n + s2Hs2, n + sHs); }
        push(n + sHs, n + s2Hs2, n + sHs2);

        n = (Height - step2 - 1) * Width + Width - step2 - 1;
        push(n + step, n + sHs, n + step2);
        if(coarser(HEQ_EST)) push(n + sHs, n + s2Hs2, n + step2);
        else { push(n + sHs, n + sHs2, n + step2); push(n + sHs, n + s2Hs2, n + sHs2); }
        if(coarser(HEQ_NORD)) push(n + sHs, n + s2H, n + s2Hs2);
        else { push(n + sHs, n + s2H, n + s2Hs); push(n + sHs, n + s2Hs, n + s2Hs2); }
        push(n + sH, n + s2H, n + sHs);
    }

    void Quad::computeEdge()
    {
        const int lod = meshLod();
        const sleek::u32 step = 1u << (lod + 1);
        const sleek::u32 step2 = 1u << lod;
        const sleek::u32 nvert = Width * Height;
        auto &idx = RenderMesh->indices;
        auto push = [&](sleek::u32 a, sleek::u32 b, sleek::u32 c) { tri(idx, nvert, a, b, c); };
        const sleek::u32 sH = step * Height;
        const sleek::u32 sHs = sH + step;
        const sleek::u32 sHs2 = sH + step2;
        const sleek::u32 s2H = step2 * Height;
        const sleek::u32 s2Hs = s2H + step;
        const sleek::u32 s2Hs2 = s2H + step2;
        sleek::u32 yStep = Height - step - 1;
        sleek::u32 xStep = Width - step - 1;

        auto finerOrEqual = [&](ADJACENT_QUAD e) {
            return getAdjacentQuad(e)->calculateLOD <= calculateLOD;
        };
        for(sleek::u32 y = step; y < yStep; y += step)
        {
            sleek::u32 n = y * Width;
            if(finerOrEqual(HEQ_OUEST))
            {
                push(n + sH, n + s2Hs2, n + s2H);
                push(n + s2H, n + s2Hs2, n);
            }
            else
                push(n + sH, n + s2Hs2, n);
            push(n, n + s2Hs2, n + step2);
            push(n + sHs2, n + s2Hs2, n + sH);
        }
        for(sleek::u32 y = step; y < yStep; y += step)
        {
            sleek::u32 n = y * Width + xStep;
            push(n + step2, n + s2Hs2, n + step);
            if(finerOrEqual(HEQ_EST))
            {
                push(n + step, n + s2Hs2, n + s2Hs);
                push(n + s2Hs, n + s2Hs2, n + sHs);
            }
            else
                push(n + step, n + s2Hs2, n + sHs);
            push(n + sHs, n + s2Hs2, n + sHs2);
        }
        for(sleek::u32 x = step; x < xStep; x += step)
        {
            sleek::u32 n = x;
            push(n + s2H, n + s2Hs2, n);
            if(finerOrEqual(HEQ_SUD))
            {
                push(n, n + s2Hs2, n + step2);
                push(n + step2, n + s2Hs2, n + step);
            }
            else
                push(n, n + s2Hs2, n + step);
            push(n + step, n + s2Hs2, n + s2Hs);
        }
        for(sleek::u32 x = step; x < xStep; x += step)
        {
            sleek::u32 n = (Height - step - 1) * Width + x;
            push(n + sH, n + s2Hs2, n + s2H);
            push(n + s2Hs, n + s2Hs2, n + sHs);
            if(finerOrEqual(HEQ_NORD))
            {
                push(n + sHs, n + s2Hs2, n + sHs2);
                push(n + sHs2, n + s2Hs2, n + sH);
            }
            else
                push(n + sHs, n + s2Hs2, n + sH);
        }
    }

    bool Quad::updateLod(bool force)
    {
        if(need || force || RenderMesh->indices.empty())
        {
            calculateIndice();
            upload();
            need = false;
            root->updatedTiles++;
            return true;
        }
        return false;
    }

    void Quad::setScale(sleek::math::vec3f s) { scl = s; }
    void Quad::setQuadPositionData(sleek::math::vec2i i) { position_data = i; }
    void Quad::setQuadPositionInArray(sleek::math::vec2i i) { position_array = i; }
    void Quad::setQuadScaleData(sleek::math::vec2i i) { Width = i.x + 1; Height = i.y + 1; }
    void Quad::setHeightScale(float s) { Scale = s; }
    void Quad::setPosition(sleek::math::vec3f i) { pos = i; }

    sleek::math::aabbox3df Quad::getModifedBoundingBox() const
    {
        return boundingbox + pos;
    }
}
