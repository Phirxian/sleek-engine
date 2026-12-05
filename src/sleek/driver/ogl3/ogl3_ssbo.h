#ifndef OGL3_SSBO
#define OGL3_SSBO

#include "ogl3.h"
#include "../ssbo.h"

#ifndef GL_SHADER_STORAGE_BUFFER
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#endif

namespace sleek
{
    namespace driver
    {
        template<bool dsa>
        class ogl3_ssbo : public ssbo
        {
            public:
                ogl3_ssbo(u32 size, VAO_ALIGNMENT usage = VAO_DYNAMIC) noexcept;
                virtual ~ogl3_ssbo() noexcept;

                virtual void* getHardwareTarget() const noexcept { return (void*)GL_SHADER_STORAGE_BUFFER; }
                virtual void* getHardwareLink() const noexcept;
                virtual void resize(u32 size) noexcept;

                virtual void update() noexcept;
                virtual void bind() noexcept;
                virtual void bind(int binding) noexcept;
                virtual void unbind() noexcept;

                virtual void write(const void *data, u32 size, u32 offset = 0) noexcept;
            protected:
                GLuint buffer;
            private:
        };
    }
}

#endif
