#include "ModuleLayer.h"
#include "../ui/IGUIControlPoint.h"
#include "../generator.h"
#include "sleek/gui/interface.h"
#include "sleek/gui/theme.h"

namespace terrain
{
    namespace
    {
        const std::vector<ModuleDesc> generators = {
            {noisepp::MODULE_CONSTANT, L"constant"},
            {noisepp::MODULE_PERLIN, L"perlin"},
            {noisepp::MODULE_BILLOW, L"billow"},
            {noisepp::MODULE_RIDGEDMULTI, L"ridged multi"},
            {noisepp::MODULE_VORONOI, L"voronoi"},
            {noisepp::MODULE_CHECKERBOARD, L"checkerboard"}
        };
        const std::vector<ModuleDesc> operators = {
            {noisepp::MODULE_MINIMUM, L"minimum"},
            {noisepp::MODULE_MAXIMUM, L"maximum"},
            {noisepp::MODULE_INVERT, L"invert"},
            {noisepp::MODULE_ADDITION, L"addition"},
            {noisepp::MODULE_MULTIPLY, L"multiply"},
            {noisepp::MODULE_POWER, L"power"},
            {noisepp::MODULE_EXPONENT, L"exponent"},
            {noisepp::MODULE_ABSOLUTE, L"absolute"},
            {noisepp::MODULE_CLAMP, L"clamp"},
            {noisepp::MODULE_SELECT, L"select"},
            {noisepp::MODULE_BLEND, L"blend"}
        };
        const std::vector<ModuleDesc> affectors = {
            {noisepp::MODULE_TERRACE, L"terrace"},
            {noisepp::MODULE_CURVE, L"curve"},
            {noisepp::MODULE_TURBULENCE, L"turbulence"},
            {noisepp::MODULE_SCALEPOINT, L"scalepoint"},
            {noisepp::MODULE_SCALEBIAS, L"scalebias"},
            {noisepp::MODULE_TRANSLATEPOINT, L"translatepoint"}
        };
        const std::vector<ModuleDesc> empty;
    }

    const std::vector<ModuleDesc> &moduleCatalog(E_MODULE_LAYER_TYPE kind)
    {
        switch(kind)
        {
            case EMLT_GENERATOR: return generators;
            case EMLT_OPERATOR: return operators;
            case EMLT_AFFECTOR: return affectors;
            default: return empty;
        }
    }

    noisepp::Module *createNoiseModule(noisepp::ModuleTypeId id)
    {
        using namespace noisepp;
        switch(id)
        {
            case MODULE_CONSTANT: return new ConstantModule();
            case MODULE_PERLIN: return new PerlinModule();
            case MODULE_BILLOW: return new BillowModule();
            case MODULE_RIDGEDMULTI: return new RidgedMultiModule();
            case MODULE_VORONOI: return new VoronoiModule();
            case MODULE_CHECKERBOARD: return new CheckerboardModule();
            case MODULE_MINIMUM: return new MinimumModule();
            case MODULE_MAXIMUM: return new MaximumModule();
            case MODULE_INVERT: return new InvertModule();
            case MODULE_ADDITION: return new AdditionModule();
            case MODULE_MULTIPLY: return new MultiplyModule();
            case MODULE_POWER: return new PowerModule();
            case MODULE_EXPONENT: return new ExponentModule();
            case MODULE_ABSOLUTE: return new AbsoluteModule();
            case MODULE_CLAMP: return new ClampModule();
            case MODULE_SELECT: return new SelectModule();
            case MODULE_BLEND: return new BlendModule();
            case MODULE_TERRACE: return new TerraceModule();
            case MODULE_CURVE: return new CurveModule();
            case MODULE_TURBULENCE: return new TurbulenceModule();
            case MODULE_SCALEPOINT: return new ScalePointModule();
            case MODULE_SCALEBIAS: return new ScaleBiasModule();
            case MODULE_TRANSLATEPOINT: return new TranslatePointModule();
            default: return new ConstantModule();
        }
    }

    ModuleLayer::ModuleLayer(sleek::gui::Interface *ui, sleek::gui::pin_board *ctx, noisepp::ModuleTypeId id) : frame(ui), pins(ctx)
    {
        plane = new noisepp::ConstantModule();
        static_cast<noisepp::ConstantModule*>(plane)->setValue(0.0);
        loadNoise(id);

        int count = sourceCount();
        for(int i = 0; i < count; ++i)
        {
            auto pin = pins->addInput({5, 5 + i * 10}, {20, 10});
            addChild(pin);
            inPin.push_back(pin);
            m->setSourceModule((size_t)i, *plane);
        }
        int outPos = count < 1 ? 0 : count - 1;
        outPin = pins->addOutput({180, 5}, {20, 10 * (outPos + 1)});
        outPin->setUserData(this);
        addChild(outPin);

        closeButton = ui->addButton(L"x", {{165, 5}, {180, 15}});
        closeButton->user[0] = this;
        closeButton->user[1] = (void*)1;
        addChild(closeButton);

        int height = count > 1 ? 10 * count + 10 : 20;
        setSize({200, height});
        setTextColor({255, 0, 0, 0});
        setText(title);
    }

    ModuleLayer::~ModuleLayer()
    {
        delete m;
        delete plane;
    }

    void ModuleLayer::setPins(std::shared_ptr<sleek::driver::texture> in, std::shared_ptr<sleek::driver::texture> out)
    {
        pinIn = in;
        pinOut = out;
        for(auto &p : inPin)
            p->setTexture(pinIn);
        if(outPin)
            outPin->setTexture(pinOut);
    }

    void ModuleLayer::loadNoise(noisepp::ModuleTypeId id)
    {
        delete m;
        m = createNoiseModule(id);
        for(const auto *list : {&generators, &operators, &affectors})
            for(const auto &d : *list)
                if(d.type == id)
                    title = d.name;
        setText(title);
    }

    void ModuleLayer::wireSources()
    {
        if(!m)
            return;
        for(int i = 0; i < sourceCount() && i < (int)inPin.size(); ++i)
        {
            auto *out = inPin[i]->getLink();
            ModuleLayer *src = out ? static_cast<ModuleLayer*>(out->getUserData()) : nullptr;
            if(src && src != this)
            {
                src->wireSources();
                m->setSourceModule((size_t)i, src->m);
            }
            else
                m->setSourceModule((size_t)i, plane);
        }
    }

    bool ModuleLayer::manage(sleek::device::input *e) noexcept
    {
        if(!e || !isVisible())
            return false;
        if(frame::manage(e))
            return true;
        auto box = getBoundingBox();
        if(e->type == sleek::device::EVENT_MOUSSE_DOWN && e->mouse[sleek::device::MOUSE_LEFT] && box.intersect(e->mouse_pos))
        {
            dragging = true;
            dragStart = e->mouse_pos;
            return true;
        }
        if(e->type == sleek::device::EVENT_MOUSSE_UP)
            dragging = false;
        if(dragging && e->type == sleek::device::EVENT_MOUSSE_MOVED)
        {
            move(relative + (e->mouse_pos - dragStart));
            dragStart = e->mouse_pos;
            return true;
        }
        return false;
    }

    void ModuleLayer::render() noexcept
    {
        if(!isVisible())
            return;
        frame::render();
        if(mom->getTheme())
            mom->getTheme()->drawFont(this);
    }
}
