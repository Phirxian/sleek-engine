#pragma once

#include "../sleek/device/event.h"
#include "../sleek/driver/driver.h"
#include "../sleek/driver/texture.h"
#include "../sleek/driver/fbo.h"
#include "../sleek/driver/shader.h"
#include "../sleek/driver/mesh.h"
#include "../sleek/driver/material.h"
#include "../sleek/math/timer.h"

class Core;

class Game : public sleek::device::event
{
    public:
        Game(Core *mom) noexcept;
        virtual ~Game() noexcept;

        bool manage(sleek::device::input *a) noexcept override;
        void render() noexcept;

    private:
        Core *core;
        sleek::device::Device *screen;
        sleek::driver::driver *driver;
        sleek::driver::context *context;

        // Sand simulation textures (ping-pong)
        std::shared_ptr<sleek::driver::fbo> sandFBO[2];
        int currentBuffer;
        
        // Render material and mesh
        std::shared_ptr<sleek::driver::material> renderMaterial;
        std::shared_ptr<sleek::driver::mesh> quadMesh;
        
        // Shaders
        std::shared_ptr<sleek::driver::shader> computeShader;
        std::shared_ptr<sleek::driver::shader> renderShader;
        
        // Mouse state
        sleek::math::vec2i lastMousePos;
        bool mouseLeftDown;
        bool mouseRightDown;
        
        // Simulation parameters
        sleek::math::vec2i simSize;
        float brushSize;
        
        void swapBuffers() noexcept;
        void addSand(const sleek::math::vec2i &pos, float radius, bool erase) noexcept;
        void initializeSandTexture() noexcept;
};

