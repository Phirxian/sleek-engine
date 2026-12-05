#include "ssbo.h"

namespace sleek
{
    namespace driver
    {
        ssbo::ssbo(u32 i, VAO_ALIGNMENT u) noexcept
            : identifier(0), size(i), binding(0), usage(u)
        {
        }

        ssbo::~ssbo() noexcept
        {
        }

        void ssbo::resize(u32 s) noexcept
        {
            size = s;
        }

        u32 ssbo::getSize() const noexcept
        {
            return size;
        }
    }
}
