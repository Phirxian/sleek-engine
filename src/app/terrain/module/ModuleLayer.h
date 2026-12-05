#pragma once

#include "noisepp/core/Noise.h"
#include "sleek/gui/element/frame.h"
#include "sleek/gui/element/button.h"
#include "sleek/gui/element/pin.h"
#include <string>
#include <vector>

namespace terrain
{
    class generator;

    enum E_MODULE_LAYER_TYPE
    {
        EMLT_STANDAR,
        EMLT_GENERATOR,
        EMLT_OPERATOR,
        EMLT_AFFECTOR,
        MELT_COUNT
    };

    struct ModuleDesc
    {
        noisepp::ModuleTypeId type;
        const wchar_t *name;
    };

    const std::vector<ModuleDesc> &moduleCatalog(E_MODULE_LAYER_TYPE kind);

    class ModuleLayer : public sleek::gui::frame
    {
        public:
            ModuleLayer(sleek::gui::Interface *ui, sleek::gui::pin_board *pins, noisepp::ModuleTypeId id);
            ~ModuleLayer() override;

            void setPins(std::shared_ptr<sleek::driver::texture> in, std::shared_ptr<sleek::driver::texture> out);
            void loadNoise(noisepp::ModuleTypeId id);
            void wireSources();
            noisepp::Module *module() const { return m; }
            int sourceCount() const { return m ? (int)m->getSourceModuleCount() : 0; }
            sleek::gui::pin_output *outputPin() const { return outPin.get(); }

            bool manage(sleek::device::input *) noexcept override;
            void render() noexcept override;

            generator *generatorPtr = nullptr;
            std::wstring title;
            std::shared_ptr<sleek::gui::button> closeButton;
        private:
            sleek::gui::pin_board *pins = nullptr;
            std::vector<std::shared_ptr<sleek::gui::pin_input>> inPin;
            std::shared_ptr<sleek::gui::pin_output> outPin;
            noisepp::Module *m = nullptr;
            noisepp::Module *plane = nullptr;
            bool dragging = false;
            sleek::math::vec2i dragStart;
            std::shared_ptr<sleek::driver::texture> pinIn, pinOut;
    };

    noisepp::Module *createNoiseModule(noisepp::ModuleTypeId id);
}
