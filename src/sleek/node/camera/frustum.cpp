#include "frustum.h"
#include "glm/gtc/type_ptr.hpp"
#include <math.h>
#include <algorithm>

namespace sleek
{
    namespace scene3d
    {
        namespace camera
        {
            void NormalizePlane(float frustum[6][4], const int side) noexcept
            {
                float magnitude = (float)sqrt( frustum[side][FPL_A] * frustum[side][FPL_A] + frustum[side][FPL_B] * frustum[side][FPL_B] + frustum[side][FPL_C] * frustum[side][FPL_C] );
                frustum[side][FPL_A] /= magnitude; frustum[side][FPL_B] /= magnitude;
                frustum[side][FPL_C] /= magnitude; frustum[side][FPL_D] /= magnitude;
            }

            void Frustum::calculate(const math::mat4f &view, const math::mat4f &proj) noexcept
            {
                const math::mat4f combined = proj * view;
                const float *clip = glm::value_ptr(combined);

                m_Frustum[FSD_RIGHT][FPL_A] = clip[ 3] - clip[ 0];
                m_Frustum[FSD_RIGHT][FPL_B] = clip[ 7] - clip[ 4];
                m_Frustum[FSD_RIGHT][FPL_C] = clip[11] - clip[ 8];
                m_Frustum[FSD_RIGHT][FPL_D] = clip[15] - clip[12];

                NormalizePlane(m_Frustum, FSD_RIGHT);

                m_Frustum[FSD_LEFT][FPL_A] = clip[ 3] + clip[ 0];
                m_Frustum[FSD_LEFT][FPL_B] = clip[ 7] + clip[ 4];
                m_Frustum[FSD_LEFT][FPL_C] = clip[11] + clip[ 8];
                m_Frustum[FSD_LEFT][FPL_D] = clip[15] + clip[12];

                NormalizePlane(m_Frustum, FSD_LEFT);

                m_Frustum[FSD_BOTTOM][FPL_A] = clip[ 3] + clip[ 1];
                m_Frustum[FSD_BOTTOM][FPL_B] = clip[ 7] + clip[ 5];
                m_Frustum[FSD_BOTTOM][FPL_C] = clip[11] + clip[ 9];
                m_Frustum[FSD_BOTTOM][FPL_D] = clip[15] + clip[13];

                NormalizePlane(m_Frustum, FSD_BOTTOM);

                m_Frustum[FSD_TOP][FPL_A] = clip[ 3] - clip[ 1];
                m_Frustum[FSD_TOP][FPL_B] = clip[ 7] - clip[ 5];
                m_Frustum[FSD_TOP][FPL_C] = clip[11] - clip[ 9];
                m_Frustum[FSD_TOP][FPL_D] = clip[15] - clip[13];

                NormalizePlane(m_Frustum, FSD_TOP);

                m_Frustum[FSD_BACK][FPL_A] = clip[ 3] - clip[ 2];
                m_Frustum[FSD_BACK][FPL_B] = clip[ 7] - clip[ 6];
                m_Frustum[FSD_BACK][FPL_C] = clip[11] - clip[10];
                m_Frustum[FSD_BACK][FPL_D] = clip[15] - clip[14];

                NormalizePlane(m_Frustum, FSD_BACK);

                m_Frustum[FSD_FRONT][FPL_A] = clip[ 3] + clip[ 2];
                m_Frustum[FSD_FRONT][FPL_B] = clip[ 7] + clip[ 6];
                m_Frustum[FSD_FRONT][FPL_C] = clip[11] + clip[10];
                m_Frustum[FSD_FRONT][FPL_D] = clip[15] + clip[14];

                NormalizePlane(m_Frustum, FSD_FRONT);
            }

            bool Frustum::point(const math::vec3f &i, const float tolerance) noexcept
            {
                if(m_Frustum[0][FPL_A] * i.x + m_Frustum[0][FPL_B] * i.y + m_Frustum[0][FPL_C] * i.z + m_Frustum[0][FPL_D] < -tolerance) return false;
                if(m_Frustum[1][FPL_A] * i.x + m_Frustum[1][FPL_B] * i.y + m_Frustum[1][FPL_C] * i.z + m_Frustum[1][FPL_D] < -tolerance) return false;
                if(m_Frustum[2][FPL_A] * i.x + m_Frustum[2][FPL_B] * i.y + m_Frustum[2][FPL_C] * i.z + m_Frustum[2][FPL_D] < -tolerance) return false;
                if(m_Frustum[3][FPL_A] * i.x + m_Frustum[3][FPL_B] * i.y + m_Frustum[3][FPL_C] * i.z + m_Frustum[3][FPL_D] < -tolerance) return false;
                if(m_Frustum[4][FPL_A] * i.x + m_Frustum[4][FPL_B] * i.y + m_Frustum[4][FPL_C] * i.z + m_Frustum[4][FPL_D] < -tolerance) return false;
                if(m_Frustum[5][FPL_A] * i.x + m_Frustum[5][FPL_B] * i.y + m_Frustum[5][FPL_C] * i.z + m_Frustum[5][FPL_D] < -tolerance) return false;
                return true;
            }

            bool Frustum::sphere(const math::vec3f &i, float r) noexcept
            {
                r *= 1.5f;
                if(m_Frustum[0][FPL_A] * i.x + m_Frustum[0][FPL_B] * i.y + m_Frustum[0][FPL_C] * i.z + m_Frustum[0][FPL_D] <= -r) return false;
                if(m_Frustum[1][FPL_A] * i.x + m_Frustum[1][FPL_B] * i.y + m_Frustum[1][FPL_C] * i.z + m_Frustum[1][FPL_D] <= -r) return false;
                if(m_Frustum[2][FPL_A] * i.x + m_Frustum[2][FPL_B] * i.y + m_Frustum[2][FPL_C] * i.z + m_Frustum[2][FPL_D] <= -r) return false;
                if(m_Frustum[3][FPL_A] * i.x + m_Frustum[3][FPL_B] * i.y + m_Frustum[3][FPL_C] * i.z + m_Frustum[3][FPL_D] <= -r) return false;
                if(m_Frustum[4][FPL_A] * i.x + m_Frustum[4][FPL_B] * i.y + m_Frustum[4][FPL_C] * i.z + m_Frustum[4][FPL_D] <= -r) return false;
                if(m_Frustum[5][FPL_A] * i.x + m_Frustum[5][FPL_B] * i.y + m_Frustum[5][FPL_C] * i.z + m_Frustum[5][FPL_D] <= -r) return false;
                return true;
            }

            bool Frustum::box(const math::aabbox3df &b) noexcept
            {
                const float minx = std::min(b.upperleft.x, b.lowerright.x);
                const float maxx = std::max(b.upperleft.x, b.lowerright.x);
                const float miny = std::min(b.upperleft.y, b.lowerright.y);
                const float maxy = std::max(b.upperleft.y, b.lowerright.y);
                const float minz = std::min(b.upperleft.z, b.lowerright.z);
                const float maxz = std::max(b.upperleft.z, b.lowerright.z);

                for(int i = 0; i < 6; ++i)
                {
                    const float a = m_Frustum[i][FPL_A];
                    const float bco = m_Frustum[i][FPL_B];
                    const float c = m_Frustum[i][FPL_C];
                    const float d = m_Frustum[i][FPL_D];
                    // Positive corner: the box is outside only when this corner is outside.
                    const float x = a >= 0.f ? maxx : minx;
                    const float y = bco >= 0.f ? maxy : miny;
                    const float z = c >= 0.f ? maxz : minz;
                    if(a * x + bco * y + c * z + d < 0.f)
                        return false;
                }
                return true;
            }

        }
    }
}
