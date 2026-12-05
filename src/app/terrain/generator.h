#pragma once

#include "module/ModuleLayer.h"
#include "lod/HeightField.h"
#include "sleek/gui/element/tab.h"
#include "sleek/gui/element/pin.h"
#include "sleek/device/event.h"
#include "sleek/gui/interface.h"
#include "sleek/node/scene.h"
#include "sleek/node/camera/fps.h"
#include "sleek/io/filesystem.h"
#include "sleek/driver/texture.h"
#include "sleek/driver/pass/pipeline.h"
#include "sleek/gui/element/picture.h"
#include "sleek/gui/element/window.h"
#include "sleek/gui/element/checkbox.h"
#include "sleek/gui/element/spinbox.h"
#include "sleek/gui/element/graph.h"
#include <chrono>
#include <memory>
#include <vector>

namespace terrain
{
    class generator : public sleek::device::event
    {
        public:
            generator(std::shared_ptr<sleek::device::Device> screen,
                      std::shared_ptr<sleek::driver::driver> driver,
                      std::shared_ptr<sleek::driver::context> context,
                      std::shared_ptr<sleek::gui::Interface> gui,
                      std::shared_ptr<sleek::io::filesystem> fs);
            ~generator();

            bool manage(sleek::device::input *) noexcept override;
            void draw();

            void scheduleDeletion(ModuleLayer *layer);
            void beginLink(ModuleLayer *output);
            void dragTo(sleek::math::vec2i);
            void dropLink(sleek::math::vec2i);
            bool isLinking() const { return linking; }
            void editModule(ModuleLayer *layer);
        private:
            void setupUi();
            void addModule(noisepp::ModuleTypeId id, sleek::math::vec2i at);
            void flushDeletions();
            void bake(ModuleLayer *sink, Layer *layer);
            void uploadTexture(const Layer *layer, std::shared_ptr<sleek::driver::texture> &tex);
            void rebuildField();
            void updateMap(int layer);
            void updateMaterial();
            void showTab(int tab);
            void syncWires();
            sleek::math::vec2i sinkPin(int i) const;

            std::shared_ptr<sleek::device::Device> screen;
            std::shared_ptr<sleek::driver::driver> driver;
            std::shared_ptr<sleek::driver::context> context;
            std::shared_ptr<sleek::gui::Interface> gui;
            std::shared_ptr<sleek::io::filesystem> fs;
            std::shared_ptr<sleek::scene3d::Scene> scene;
            std::shared_ptr<sleek::scene3d::camera::FPSCamera> camera;
            std::shared_ptr<sleek::driver::material> material;
            sleek::driver::pipeline passes;
            std::shared_ptr<sleek::driver::texture> splat[3];
            std::shared_ptr<sleek::driver::texture> detail[6];
            std::shared_ptr<sleek::driver::texture> pinIn, pinOut;

            sleek::gui::tab *tabs = nullptr;
            sleek::gui::pin_board *board = nullptr;
            std::shared_ptr<sleek::gui::frame> page[3];
            std::shared_ptr<sleek::gui::window> tool;
            std::shared_ptr<sleek::gui::picture> preview[3];
            std::shared_ptr<sleek::gui::checkbox> splatToggle, phongToggle, ssaoToggle, wireframe, quadBox;
            std::shared_ptr<sleek::gui::graph> stats[5];
            std::chrono::steady_clock::time_point statClock;
            size_t statRss = 0;
            sleek::u32 statUpdated = 0;
            std::shared_ptr<sleek::gui::pin_input> inmap[3];
            std::shared_ptr<sleek::gui::spinbox> bound[4];
            ModuleLayer *pending = nullptr;
            ModuleLayer *sinkSource[3] = {nullptr, nullptr, nullptr};
            sleek::math::vec2i dragPos;
            bool linking = false;
            int activeTab = 1;
            std::vector<std::shared_ptr<ModuleLayer>> nodes;
            std::vector<ModuleLayer*> deletionQueue;
            std::unique_ptr<Layer> heightmap;
            std::shared_ptr<HeightField> field;
            sleek::u32 size = 1u << 10;
            bool showGraph = true;
    };
}
