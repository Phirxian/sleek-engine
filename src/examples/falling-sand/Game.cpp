#include "Game.h"
#include "Core.h"

#include <GL/gl.h>
#include <cmath>
#include <cstring>

using namespace sleek;

Game::Game(Core *mom) noexcept
    : core(mom), screen(mom->getDevice()), driver(mom->getDriver()), context(mom->getContext()),
      currentBuffer(0), mouseLeftDown(false), mouseRightDown(false),
      simSize(512, 512), brushSize(5.0f)
{
    // Create ping-pong FBOs for sand simulation
    for(int i = 0; i < 2; ++i)
    {
        sandFBO[i] = context->createFBO(simSize, {driver::TXFMT_RGBA}, true);
        sandFBO[i]->setBackground(0x00000000);
        sandFBO[i]->update();
    }
    
    // Initialize sand texture
    initializeSandTexture();
    
    // Create quad mesh for rendering
    quadMesh = std::shared_ptr<driver::mesh>(driver::Geometry().createWall(math::vec2f(2, 2)));
    context->createVAO(quadMesh.get());
    quadMesh->getIdentifier()->update();
    
    // Create compute shader for sand physics
    {
        auto vert = core->getFileSystem()->read("shader/screen/default.vert");
        auto frag = core->getFileSystem()->read("shader/sand/compute.frag");
        
        if(!frag)
        {
            std::cerr << "Failed to load compute shader" << std::endl;
            return;
        }
        
        computeShader = context->createShader();
        computeShader->attacheShader(driver::shd_vert, vert->readAll(), "main");
        computeShader->attacheShader(driver::shd_frag, frag->readAll(), "main");
        computeShader->compileShader();
        
        computeShader->user[0] = this;
        computeShader->setCallback([](driver::shader *sh) noexcept {
            Game *game = (Game*)sh->user[0];
            sh->setTexture("sandState", game->sandFBO[game->currentBuffer]->getTexture(0), 0);
            sh->setVariable("resolution", game->simSize);
            // Use a simple counter for time-based effects
            static float time = 0.0f;
            time += 0.016f; // ~60fps
            sh->setVariable("time", time);
        });
    }
    
    // Create render shader for displaying sand
    {
        auto vert = core->getFileSystem()->read("shader/screen/default.vert");
        auto frag = core->getFileSystem()->read("shader/sand/render.frag");
        
        if(!frag)
        {
            std::cerr << "Failed to load render shader" << std::endl;
            return;
        }
        
        renderShader = context->createShader();
        renderShader->attacheShader(driver::shd_vert, vert->readAll(), "main");
        renderShader->attacheShader(driver::shd_frag, frag->readAll(), "main");
        renderShader->compileShader();
        
        renderMaterial = std::make_shared<driver::material>();
        renderMaterial->setMode(driver::rmd_polygon);
        renderMaterial->setShadeModel(driver::rsd_flat);
        renderMaterial->setFaceCulling(driver::rfc_back);
        renderMaterial->setMaterialRender(driver::rmt_solid);
        // Will be updated in callback
        renderMaterial->Texture.push_back(sandFBO[0]->getTexture(0));
        renderMaterial->setShader(renderShader);
        
        renderShader->user[0] = this;
        renderShader->setCallback([](driver::shader *sh) noexcept {
            Game *game = (Game*)sh->user[0];
            // After compute, currentBuffer points to the updated buffer
            sh->setTexture("sandState", game->sandFBO[game->currentBuffer]->getTexture(0), 0);
            sh->setVariable("resolution", game->simSize);
        });
    }
}

Game::~Game() noexcept
{
}

void Game::initializeSandTexture() noexcept
{
    // Create a temporary texture to initialize the FBO
    auto tempTex = std::make_shared<driver::texture>(simSize, driver::TXFMT_RGBA);
    auto size = tempTex->getDimension();
    
    // Initialize with empty sand state and boundary walls
    for(int y = 0; y < size.y; ++y)
    {
        for(int x = 0; x < size.x; ++x)
        {
            // Boundary walls
            if(x == 0 || x == size.x - 1 || y == size.y - 1)
            {
                tempTex->setPixel({x, y}, math::pixel(255, 0, 0, 255)); // R: material type (255 = wall)
            }
            else
            {
                tempTex->setPixel({x, y}, math::pixel(0, 0, 0, 0)); // Empty
            }
        }
    }
    
    // Render the texture to both FBOs
    for(int i = 0; i < 2; ++i)
    {
        tempTex->createIdentifier(context);
        tempTex->getIdentifier()->update();
        
        sandFBO[i]->bind(driver::ECB_COLOR);
        glViewport(0, 0, simSize.x, simSize.y);
        
        driver->beginTo2D();
        driver->drawTexture(tempTex.get(), {0, 0, 0}, {0, 0, 0}, {1, 1}, math::pixel(255, 255, 255, 255));
        driver->endFrom2D();
        
        sandFBO[i]->unbind();
    }
}

void Game::swapBuffers() noexcept
{
    currentBuffer = 1 - currentBuffer;
}

void Game::addSand(const math::vec2i &pos, float radius, bool erase) noexcept
{
    // Convert screen coordinates to texture coordinates
    auto screenSize = screen->getInfo().size;
    int tx = (pos.x * simSize.x) / screenSize.x;
    int ty = (simSize.y - 1) - (pos.y * simSize.y) / screenSize.y;
    
    // Create a small texture with the brush pattern
    int r = (int)radius;
    int size = r * 2 + 1;
    auto brushTex = std::make_shared<driver::texture>(math::vec2i(size, size), driver::TXFMT_RGBA);
    
    int r2 = r * r;
    for(int dy = -r; dy <= r; ++dy)
    {
        for(int dx = -r; dx <= r; ++dx)
        {
            if(dx * dx + dy * dy <= r2)
            {
                if(erase)
                {
                    brushTex->setPixel({dx + r, dy + r}, math::pixel(0, 0, 0, 0));
                }
                else
                {
                    brushTex->setPixel({dx + r, dy + r}, math::pixel(1, 0, 0, 255)); // Sand
                }
            }
        }
    }
    
    brushTex->createIdentifier(context);
    brushTex->getIdentifier()->update();
    
    // Render brush to current FBO
    sandFBO[currentBuffer]->bind(driver::ECB_COLOR);
    glViewport(0, 0, simSize.x, simSize.y);
    
    // Enable blending for additive drawing
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    // Use pixel coordinates - center the brush at (tx, ty)
    int px = tx - r;
    int py = ty - r;
    
    driver->beginTo2D();
    driver->drawTextureScale(brushTex.get(), {px, py}, {0, 0, 0}, {(float)size, (float)size, 1.0f}, {1.0f, 1.0f}, math::pixel(255, 255, 255, 255));
    driver->endFrom2D();
    
    glDisable(GL_BLEND);
    sandFBO[currentBuffer]->unbind();
    
    // Also update the other buffer to keep them in sync
    sandFBO[1 - currentBuffer]->bind(driver::ECB_COLOR);
    glViewport(0, 0, simSize.x, simSize.y);
    glEnable(GL_BLEND);
    driver->beginTo2D();
    driver->drawTextureScale(brushTex.get(), {px, py}, {0, 0, 0}, {(float)size, (float)size, 1.0f}, {1.0f, 1.0f}, math::pixel(255, 255, 255, 255));
    driver->endFrom2D();
    glDisable(GL_BLEND);
    sandFBO[1 - currentBuffer]->unbind();
}

bool Game::manage(sleek::device::input *a) noexcept
{
    if(a->type == sleek::device::EVENT_MOUSSE_DOWN)
    {
        if(a->mouse[sleek::device::MOUSE_LEFT])
        {
            mouseLeftDown = true;
            lastMousePos = a->mouse_pos;
            addSand(a->mouse_pos, brushSize, false);
        }
        if(a->mouse[sleek::device::MOUSE_RIGHT])
        {
            mouseRightDown = true;
            lastMousePos = a->mouse_pos;
            addSand(a->mouse_pos, brushSize, true);
        }
    }
    
    if(a->type == sleek::device::EVENT_MOUSSE_UP)
    {
        if(a->mouse[sleek::device::MOUSE_LEFT])
            mouseLeftDown = false;
        if(a->mouse[sleek::device::MOUSE_RIGHT])
            mouseRightDown = false;
    }
    
    if(a->type == sleek::device::EVENT_MOUSSE_MOVED)
    {
        if(mouseLeftDown || mouseRightDown)
        {
            // Draw line between last position and current position
            math::vec2i delta = a->mouse_pos - lastMousePos;
            float dist = std::sqrt(delta.x * delta.x + delta.y * delta.y);
            int steps = (int)(dist / 2.0f) + 1;
            
            for(int i = 0; i <= steps; ++i)
            {
                float t = (float)i / (float)steps;
                math::vec2i pos = lastMousePos + math::vec2i(
                    (int)(delta.x * t),
                    (int)(delta.y * t)
                );
                addSand(pos, brushSize, mouseRightDown);
            }
            
            lastMousePos = a->mouse_pos;
        }
    }
    
    if(a->type == sleek::device::EVENT_KEY_DOWN)
    {
        if(a->key[sleek::device::KEY_SPACE])
        {
            // Clear sand
            initializeSandTexture();
            return true;
        }
    }
    
    return false;
}

void Game::render() noexcept
{
    // Update sand simulation
    {
        // Bind destination FBO (write to the other buffer)
        int writeBuffer = 1 - currentBuffer;
        sandFBO[writeBuffer]->bind(driver::ECB_COLOR);
        
        // Set viewport
        glViewport(0, 0, simSize.x, simSize.y);
        
        // Bind compute shader (reads from currentBuffer, writes to writeBuffer)
        computeShader->bind();
        
        // Draw fullscreen quad to compute new sand state
        driver->setActiveMaterial(renderMaterial);
        driver->beginTo2D();
        driver->drawMesh(quadMesh.get(), {0, 0, 0});
        driver->endFrom2D();
        
        sandFBO[writeBuffer]->unbind();
        
        // Swap buffers (now currentBuffer points to the updated state)
        swapBuffers();
    }
    
    // Render sand to screen
    {
        auto screenSize = screen->getInfo().size;
        glViewport(0, 0, screenSize.x, screenSize.y);
        
        // Update texture reference
        renderMaterial->Texture[0] = sandFBO[currentBuffer]->getTexture(0);
        
        renderShader->bind();
        driver->setActiveMaterial(renderMaterial);
        
        driver->beginTo2D();
        driver->drawMesh(quadMesh.get(), {0, 0, 0});
        driver->endFrom2D();
    }
}

