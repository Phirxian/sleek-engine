#pragma once

#include "../define.h"
#include "identifier.h"

namespace sleek
{
    namespace driver
    {
        class ssbo : public identifier
        {
            public:
                ssbo(u32 size, VAO_ALIGNMENT usage = VAO_DYNAMIC) noexcept;
                virtual ~ssbo() noexcept;

                virtual HARDWARE_IDENTIFIER_TYPE getType() const noexcept
                {
                    return HIT_SSBO;
                }

                virtual void resize(u32 size) noexcept;
                virtual u32 getSize() const noexcept;

                virtual void* getHardwareLink() const noexcept = 0;

                virtual void bind() noexcept = 0;
                virtual void bind(int binding) noexcept = 0;

                virtual void write(const void *data, u32 size, u32 offset = 0) noexcept = 0;
            protected:
                u32 size;
                int binding;
                VAO_ALIGNMENT usage;
        };
    }
}
