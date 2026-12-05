#include "ogl3_ssbo.h"

namespace sleek
{
    static GLuint ogl3_ssbo_usage[] =
    {
        GL_STATIC_DRAW,
        GL_DYNAMIC_DRAW,
        GL_STREAM_DRAW
    };

    namespace driver
    {
        template<>
        ogl3_ssbo<false>::ogl3_ssbo(u32 bytes, VAO_ALIGNMENT u) noexcept : ssbo(bytes, u)
        {
            glGenBuffers(1, &buffer);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
            glBufferData(GL_SHADER_STORAGE_BUFFER, size, nullptr, ogl3_ssbo_usage[usage]);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        }

        template<>
        ogl3_ssbo<true>::ogl3_ssbo(u32 bytes, VAO_ALIGNMENT u) noexcept : ssbo(bytes, u)
        {
            glGenBuffers(1, &buffer);
            glNamedBufferDataEXT(buffer, size, nullptr, ogl3_ssbo_usage[usage]);
        }

        template<bool dsa>
        ogl3_ssbo<dsa>::~ogl3_ssbo() noexcept
        {
            glDeleteBuffers(1, &buffer);
        }

        template<bool dsa>
        void ogl3_ssbo<dsa>::resize(u32 s) noexcept
        {
            ssbo::resize(s);
            update();
        }

        template<bool dsa>
        void* ogl3_ssbo<dsa>::getHardwareLink() const noexcept
        {
            return (void*)(uintptr_t)buffer;
        }

        template<>
        void ogl3_ssbo<false>::update() noexcept
        {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
            glBufferData(GL_SHADER_STORAGE_BUFFER, size, nullptr, ogl3_ssbo_usage[usage]);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        }

        template<>
        void ogl3_ssbo<true>::update() noexcept
        {
            glNamedBufferDataEXT(buffer, size, nullptr, ogl3_ssbo_usage[usage]);
        }

        template<bool dsa>
        void ogl3_ssbo<dsa>::bind() noexcept
        {
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, buffer);
        }

        template<bool dsa>
        void ogl3_ssbo<dsa>::bind(int point) noexcept
        {
            binding = point;
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, buffer);
        }

        template<bool dsa>
        void ogl3_ssbo<dsa>::unbind() noexcept
        {
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, binding, 0);
        }

        template<>
        void ogl3_ssbo<false>::write(const void *data, u32 bytes, u32 offset) noexcept
        {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer);
            glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, bytes, data);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        }

        template<>
        void ogl3_ssbo<true>::write(const void *data, u32 bytes, u32 offset) noexcept
        {
            glNamedBufferSubDataEXT(buffer, offset, bytes, data);
        }
    }
}
