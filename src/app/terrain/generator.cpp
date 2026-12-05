#include "generator.h"
#include "layergradientrender.h"
#include "ui/IGUIControlPoint.h"
#include "sleek/gui/element/button.h"
#include "sleek/gui/element/checkbox.h"
#include "sleek/gui/element/statictext.h"
#include "sleek/gui/element/picture.h"
#include "sleek/gui/element/window.h"
#include "sleek/io/filesystem.h"
#include "sleek/loader/loader.h"
#include "noisepp/utils/NoiseBuilders.h"
#include <algorithm>
#include <cstdio>
#include <iostream>
#include <unistd.h>

namespace terrain
{
    namespace
    {
        size_t currentRss()
        {
            FILE *fp = fopen("/proc/self/statm", "r");
            if(!fp)
                return 0;
            long pages = 0;
            if(fscanf(fp, "%*s%ld", &pages) != 1)
                pages = 0;
            fclose(fp);
            long page = sysconf(_SC_PAGESIZE);
            if(page < 1)
                page = 4096;
            return (size_t)pages * (size_t)page;
        }

        std::string readAll(sleek::io::filesystem *fs, const char *path)
        {
            auto file = fs->read(path);
            if(!file)
                return {};
            return file->readAll();
        }
    }

    generator::generator(std::shared_ptr<sleek::device::Device> screen,
                         std::shared_ptr<sleek::driver::driver> driver,
                         std::shared_ptr<sleek::driver::context> context,
                         std::shared_ptr<sleek::gui::Interface> gui,
                         std::shared_ptr<sleek::io::filesystem> fs)
        : screen(screen), driver(driver), context(context), gui(gui), fs(fs),
          passes(context.get(), driver.get())
    {
        scene = std::make_shared<sleek::scene3d::Scene>(screen.get(), driver.get());
        camera = std::make_shared<sleek::scene3d::camera::FPSCamera>(screen.get());
        camera->setFarValue(100000.f);
        camera->setPosition({10.f, 10.f, 10.f});
        camera->setOrientation(45.f, 0.f);
        camera->setMovementSpeed(0.5f);
        scene->setCamera(camera);
        auto loader = std::make_shared<sleek::loader::loader>(fs);
        pinIn = loader->loadTexture("texture/terrain/input.png");
        pinOut = loader->loadTexture("texture/terrain/output.png");
        for(auto &pin : {pinIn, pinOut})
        {
            if(!pin)
                continue;
            pin->setIdentifier(context->createTexture(pin.get(), false));
            pin->getIdentifier()->update();
        }
        gui->getCursor()->showCursor(true);
        gui->getCursor()->showTexture(true);
        auto pointor = loader->loadTexture("texture/pointor.png");
        if(pointor)
        {
            pointor->createIdentifier(context.get());
            pointor->getIdentifier()->update();
            gui->getCursor()->setTexture(pointor);
        }
        setupUi();
        rebuildField();
    }

    generator::~generator() noexcept
    {
        if(context)
            context->bind();
        if(scene)
            scene->clear();
        field = nullptr;
        heightmap = nullptr;
        if(material)
        {
            material->Texture.clear();
            material->setShader(nullptr);
            material = nullptr;
        }
        for(auto &tex : splat)
            tex = nullptr;
        pinIn = nullptr;
        pinOut = nullptr;
        if(gui)
            gui->clear();
        nodes.clear();
        tabs = nullptr;
        board = nullptr;
        wireframe = nullptr;
    }

    sleek::math::vec2i generator::sinkPin(int i) const
    {
        return {884, 10 + i * 15};
    }

    void generator::showTab(int tab)
    {
        activeTab = tab;
        if(tabs)
            tabs->setActive(tab);
    }

    void generator::setupUi()
    {
        auto root = std::make_shared<sleek::gui::tab>(gui.get());
        tabs = root.get();
        tabs->setSize({1024, 768});
        tabs->move({0, 0});
        gui->addCustomFrame(root);

        auto diagramBoard = std::make_shared<sleek::gui::pin_board>(gui.get());
        board = diagramBoard.get();
        page[0] = tabs->addPage(L"Diagram", diagramBoard);
        page[1] = tabs->addPage(L"Save");
        page[2] = tabs->addPage(L"Render");

        auto diagramPage = page[0];
        auto savePage = page[1];
        auto renderPage = page[2];

        auto addBtn = [&](std::shared_ptr<sleek::gui::frame> parent, const wchar_t *text, sleek::math::aabbox2di box, uintptr_t tag) {
            auto b = gui->addButton(text, box);
            b->user[0] = (void*)tag;
            parent->addChild(b);
        };
        addBtn(diagramPage, L"Update Heightmap", {{5, 5}, {200, 20}}, 1);
        addBtn(diagramPage, L"Update Splatmap 0", {{5, 25}, {200, 40}}, 2);
        addBtn(diagramPage, L"Update Splatmap 1", {{5, 45}, {200, 60}}, 3);
        addBtn(diagramPage, L"Tools", {{205, 5}, {400, 20}}, 4);

        const wchar_t *sinkName[] = {L"HeightField", L"Splatmap0", L"Splatmap1"};
        const sleek::math::aabbox2di sinkBox[] = {
            {{890, 5}, {910, 20}},
            {{890, 20}, {910, 35}},
            {{890, 35}, {910, 50}}
        };
        const sleek::math::aabbox2di sinkLabel[] = {
            {{910, 5}, {999, 20}},
            {{910, 20}, {999, 35}},
            {{910, 35}, {999, 50}}
        };
        for(int i = 0; i < 3; ++i)
        {
            inmap[i] = board->addInput(sinkBox[i].getUpperLeft(), sinkBox[i].getSize());
            inmap[i]->setTexture(pinIn);
            diagramPage->addChild(inmap[i]);
            diagramPage->addChild(gui->addStaticText(sinkName[i], sinkLabel[i]));
        }
        const wchar_t *boundText[] = {L"1.00", L"1.00", L"4.50", L"4.50"};
        const sleek::math::aabbox2di boundBox[] = {
            {{899, 50}, {999, 70}},
            {{899, 75}, {999, 95}},
            {{899, 100}, {999, 120}},
            {{899, 125}, {999, 145}}
        };
        for(int i = 0; i < 4; ++i)
        {
            bound[i] = gui->addSpinBox(boundText[i], boundBox[i]);
            bound[i]->setStepSize(0.01f);
            diagramPage->addChild(bound[i]);
        }

        int maxRows = 0;
        for(int col = 0; col < MELT_COUNT; ++col)
            maxRows = std::max(maxRows, (int)moduleCatalog((E_MODULE_LAYER_TYPE)col).size());
        sleek::math::vec2i toolSize{MELT_COUNT * 125 + 10, maxRows * 20 + 50};
        sleek::math::vec2i diagramCenter{511, 375};
        tool = gui->addWindow(L"Tool", {diagramCenter - toolSize / 2, diagramCenter + toolSize / 2});
        const wchar_t *colName[] = {L"standar", L"generator", L"operator", L"affector"};
        for(int col = 0; col < MELT_COUNT; ++col)
        {
            auto title = gui->addStaticText(colName[col], {{col * 125 + 5, 23}, {(col + 1) * 125, 40}});
            tool->addChild(title);
            const auto &list = moduleCatalog((E_MODULE_LAYER_TYPE)col);
            for(int row = 0; row < (int)list.size(); ++row)
            {
                auto b = gui->addButton(list[row].name, {{col * 125 + 5, row * 20 + 45}, {(col + 1) * 125, (row + 1) * 20 + 40}});
                b->user[0] = (void*)(uintptr_t)(1000 * (col + 1) + row);
                tool->addChild(b);
            }
        }
        diagramPage->addChild(tool);

        addBtn(savePage, L"Save", {{5, 5}, {110, 20}}, 5);
        const sleek::math::aabbox2di previewBox[] = {
            {{408, 25}, {601, 218}},
            {{607, 25}, {800, 218}},
            {{806, 25}, {999, 218}}
        };
        for(int i = 0; i < 3; ++i)
        {
            preview[i] = gui->addPicture(nullptr, L"", previewBox[i]);
            preview[i]->setScalable(true);
            savePage->addChild(preview[i]);
        }

        auto addCheck = [&](const wchar_t *text, sleek::math::aabbox2di box, bool on) {
            auto c = gui->addCheckbox(text, box);
            c->setChecked(on);
            renderPage->addChild(c);
            return c;
        };
        splatToggle = addCheck(L"Splat", {{5, 5}, {110, 20}}, true);
        phongToggle = addCheck(L"Phong", {{5, 25}, {110, 40}}, true);
        addCheck(L"Colormap", {{5, 45}, {110, 60}}, false);
        ssaoToggle = addCheck(L"SSAO", {{5, 65}, {110, 80}}, true);
        wireframe = addCheck(L"Wireframe", {{5, 85}, {160, 100}}, false);
        quadBox = addCheck(L"Quad box", {{5, 105}, {160, 120}}, false);
        renderPage->addChild(gui->addStaticText(L"117.0", {{5, 125}, {100, 140}}));
        renderPage->addChild(gui->addStaticText(L"Shininess", {{100, 125}, {200, 140}}));
        addBtn(renderPage, L"EmisiveColor", {{5, 145}, {110, 160}}, 6);
        addBtn(renderPage, L"DiffuseColor", {{5, 165}, {110, 180}}, 7);
        addBtn(renderPage, L"SpecularColor", {{5, 185}, {110, 200}}, 8);

        addModule(noisepp::MODULE_PERLIN, {200, 40});
        inmap[0]->setLink(nodes.back()->outputPin());
        addModule(noisepp::MODULE_BILLOW, {200, 160});
        inmap[1]->setLink(nodes.back()->outputPin());
        addModule(noisepp::MODULE_PERLIN, {200, 280});
        inmap[2]->setLink(nodes.back()->outputPin());

        showTab(1);

        auto vp = screen->getInfo().size;
        int bottom = vp.y;
        auto place = [&](int i, sleek::math::vec2i at, const wchar_t *label) {
            stats[i] = std::make_shared<sleek::gui::graph>(gui.get());
            stats[i]->move(at);
            stats[i]->setSize({90, 40});
            stats[i]->setName(label);
        };
        place(0, {10, bottom - 190}, L"Fps");
        place(1, {10, bottom - 145}, L"Updated Tiles");
        place(2, {10, bottom - 100}, L"Rendered Tiles");
        place(3, {10, bottom - 55}, L"Primitives");
        place(4, {110, bottom - 55}, L"Mem");
        statRss = currentRss();
        statClock = std::chrono::steady_clock::now();
    }

    void generator::addModule(noisepp::ModuleTypeId id, sleek::math::vec2i at)
    {
        auto node = std::make_shared<ModuleLayer>(gui.get(), board, id);
        node->generatorPtr = this;
        node->setPins(pinIn, pinOut);
        node->move(at);
        if(page[0])
            page[0]->addChild(node);
        nodes.push_back(node);
    }

    void generator::scheduleDeletion(ModuleLayer *layer)
    {
        deletionQueue.push_back(layer);
    }

    void generator::flushDeletions()
    {
        if(deletionQueue.empty())
            return;
        if(gui)
            gui->setActiveFrame(nullptr);
        std::vector<std::shared_ptr<ModuleLayer>> dying;
        for(auto *layer : deletionQueue)
        {
            auto it = std::find_if(nodes.begin(), nodes.end(), [&](auto &n){ return n.get() == layer; });
            if(it != nodes.end())
            {
                dying.push_back(*it);
                nodes.erase(it);
            }
        }
        deletionQueue.clear();
        for(auto &layer : dying)
            if(page[0])
                page[0]->removeChild(layer);
        dying.clear();
    }

    void generator::beginLink(ModuleLayer *output)
    {
        pending = output;
        linking = output != nullptr;
    }

    void generator::dragTo(sleek::math::vec2i pos)
    {
        dragPos = pos;
    }

    void generator::dropLink(sleek::math::vec2i)
    {
        pending = nullptr;
        linking = false;
    }

    void generator::syncWires() {}

    void generator::editModule(ModuleLayer *layer)
    {
        if(!layer || !layer->module())
            return;
        auto id = layer->module()->getType();
        if(id != noisepp::MODULE_CURVE && id != noisepp::MODULE_TERRACE)
            return;
        auto editor = std::make_shared<IGUIControlPoint>(gui.get(), layer);
        editor->move({240, 80});
        gui->addCustomFrame(editor);
    }

    void generator::bake(ModuleLayer *sinkNode, Layer *layer)
    {
        if(!sinkNode || !layer || !sinkNode->module())
            return;
        sinkNode->wireSources();
        noisepp::utils::PlaneBuilder2D builder;
        const int w = (int)layer->width() + 1;
        const int h = (int)layer->height() + 1;
        std::vector<noisepp::Real> buf((size_t)w * (size_t)h);
        builder.setSize(w, h);
        builder.setBounds(
            bound[0] ? bound[0]->getValue() : 1.0,
            bound[1] ? bound[1]->getValue() : 1.0,
            bound[2] ? bound[2]->getValue() : 4.5,
            bound[3] ? bound[3]->getValue() : 4.5);
        builder.setDestination(buf.data());
        builder.setModule(sinkNode->module());
        builder.build();
        for(int y = 0; y < h; ++y)
        for(int x = 0; x < w; ++x)
            layer->setData((sleek::u32)x, (sleek::u32)y, buf[(size_t)y * w + x]);
    }

    void generator::uploadTexture(const Layer *layer, std::shared_ptr<sleek::driver::texture> &tex)
    {
        tex = std::make_shared<sleek::driver::texture>(sleek::math::vec2i(256, 256), sleek::driver::TXFMT_RGBA);
        LayerGradientRender().renderImage(layer, tex.get());
        // Non-DSA upload. The DSA path leaves a name glDeleteTextures rejects.
        tex->setIdentifier(context->createTexture(tex.get(), false));
        tex->getIdentifier()->update();
        if(preview[0] && &tex == &splat[0]) preview[0]->setTexture(tex);
        if(preview[1] && &tex == &splat[1]) preview[1]->setTexture(tex);
        if(preview[2] && &tex == &splat[2]) preview[2]->setTexture(tex);
    }

    void generator::updateMaterial()
    {
        material = std::make_shared<sleek::driver::material>();
        material->setMode(sleek::driver::rmd_polygon);
        material->setShadeModel(sleek::driver::rsd_smooth);
        material->setFaceCulling(sleek::driver::rfc_back);
        const char *detailFile[] = {
            "texture/terrain/sand.jpg",
            "texture/terrain/ground.jpg",
            "texture/terrain/ter_dirt1.jpg",
            "texture/terrain/ter_moss1.jpg",
            "texture/terrain/Snow.jpg",
            "texture/terrain/rock_brown3.jpg"
        };
        auto loader = std::make_shared<sleek::loader::loader>(fs);
        for(int i = 0; i < 6; ++i)
        {
            if(!detail[i])
                detail[i] = loader->loadTexture(detailFile[i]);
            if(detail[i] && !detail[i]->getIdentifier())
            {
                detail[i]->setIdentifier(context->createTexture(detail[i].get(), false));
                detail[i]->getIdentifier()->update();
            }
        }
        for(int i = 0; i < 3; ++i)
            if(splat[i] && splat[i]->getIdentifier())
                material->Texture.push_back(splat[i]->getIdentifier().get());
        for(int i = 0; i < 6; ++i)
            if(detail[i] && detail[i]->getIdentifier())
                material->Texture.push_back(detail[i]->getIdentifier().get());

        auto shade = context->createShader();
        shade->attacheShader(sleek::driver::shd_vert, readAll(fs.get(), "shader/terrain/splat.vert"), "main");
        shade->attacheShader(sleek::driver::shd_frag, readAll(fs.get(), "shader/terrain/splat.frag"), "main");
        if(shade->compileShader())
        {
            shade->user[0] = field.get();
            shade->user[1] = this;
            shade->setCallback([](sleek::driver::shader *sh) noexcept {
                auto *node = static_cast<sleek::scene3d::Node*>(sh->user[0]);
                auto *self = static_cast<generator*>(sh->user[1]);
                if(!node || !node->getScene() || !node->getScene()->getCamera())
                    return;
                auto *camera = node->getScene()->getCamera();
                sh->setVariable("model", node->getModelMatrix());
                sh->setVariable("view", camera->getViewMatrix());
                sh->setVariable("projection", camera->getProjectionMatrix());
                sh->setVariable("useSplat", self && self->splatToggle && self->splatToggle->getChecked() != 0.f ? 1 : 0);
                sh->setVariable("usePhong", self && self->phongToggle && self->phongToggle->getChecked() != 0.f ? 1 : 0);
                auto mat = node->getMaterial();
                const char *name[] = {"splat0", "splat1", "splat2", "sandTex", "groundTex", "dirtTex", "mossTex", "snowTex", "rockTex"};
                if(!mat)
                    return;
                for(int i = 0; i < 9 && i < (int)mat->Texture.size(); ++i)
                    sh->setTexture(name[i], mat->Texture[i], i);
            });
            material->setShader(shade);
        }
        else
            std::cerr << "terrain splat shader failed\n";
        if(field)
            field->setMaterial(material);
    }

    void generator::rebuildField()
    {
        Layer maps[3] = {Layer(size, size), Layer(size, size), Layer(size, size)};
        for(int i = 0; i < 3; ++i)
            bake(inmap[i] && inmap[i]->getLink() ? static_cast<ModuleLayer*>(inmap[i]->getLink()->getUserData()) : nullptr, &maps[i]);
        heightmap = std::make_unique<Layer>(size, size);
        for(sleek::u32 y = 0; y <= size; ++y)
        for(sleek::u32 x = 0; x <= size; ++x)
            heightmap->setData(x, y, maps[0].getData(x, y));

        for(int i = 0; i < 3; ++i)
            uploadTexture(&maps[i], splat[i]);

        const auto quad = QDS_NORMAL;
        field = std::make_shared<HeightField>(scene.get(), context.get(), heightmap.get(), quad, 1.f);
        const float dst = 20.f;
        field->setMinimumQuality(HFQ_ULTRA_LOW);
        field->setHeightScale(size / 12.f);
        field->setScale({dst, dst, dst});
        field->setLodDistance((float)quad * dst * 1.5f);
        field->setPosition({0, 0, 0});
        field->recalculate();
        scene->clear();
        scene->addSceneNode(field);
        updateMaterial();
    }

    void generator::updateMap(int layer)
    {
        if(layer <= 0)
        {
            rebuildField();
            return;
        }
        Layer map(size / 4, size / 4);
        bake(inmap[layer] && inmap[layer]->getLink() ? static_cast<ModuleLayer*>(inmap[layer]->getLink()->getUserData()) : nullptr, &map);
        uploadTexture(&map, splat[layer]);
        if(material && splat[layer] && splat[layer]->getIdentifier())
        {
            if((int)material->Texture.size() > layer)
                material->Texture[layer] = splat[layer]->getIdentifier().get();
        }
    }

    bool generator::manage(sleek::device::input *e) noexcept
    {
        flushDeletions();
        if(e->type == sleek::device::EVENT_KEY_DOWN && e->key[sleek::device::KEY_ESCAPE])
            showGraph = !showGraph;
        if(e->type == sleek::device::EVENT_KEY_DOWN && e->key[sleek::device::KEY_F1] && wireframe)
            wireframe->setChecked(wireframe->getChecked() == 0.f);
        if(e->type == sleek::device::EVENT_KEY_DOWN && e->key[sleek::device::KEY_F2] && quadBox)
            quadBox->setChecked(quadBox->getChecked() == 0.f);

        if(board)
            board->cursor = e->mouse_pos;

        if(showGraph)
            gui->manage(e);
        else if(scene)
            scene->manage(e);

        if(showGraph && e->gui.code == sleek::gui::IET_BUTTON_CLICKED && e->gui.called)
        {
            if(e->gui.called->user[1] == (void*)1)
                scheduleDeletion(static_cast<ModuleLayer*>(e->gui.called->user[0]));
            else
            {
                auto tag = (uintptr_t)e->gui.called->user[0];
                if(tag == 1)
                    updateMap(0);
                else if(tag == 2)
                    updateMap(1);
                else if(tag == 3)
                    updateMap(2);
                else if(tag == 4 && tool)
                    tool->setVisible(!tool->isVisible());
                else if(tag >= 1000)
                {
                    int col = (int)(tag / 1000) - 1;
                    int row = (int)(tag % 1000);
                    const auto &list = moduleCatalog((E_MODULE_LAYER_TYPE)col);
                    if(row >= 0 && row < (int)list.size())
                        addModule(list[row].type, {5, 100});
                }
            }
        }

        if(wireframe && field)
            field->setWireframe(wireframe->getChecked() != 0.f);
        if(quadBox && field)
            field->setDebugBox(quadBox->getChecked() != 0.f);
        return sleek::device::event::manage(e);
    }

    void generator::draw()
    {
        if(!running())
            return;
        if(field)
        {
            sleek::u32 post = sleek::driver::EPP_DEFAULT;
            if(ssaoToggle && ssaoToggle->getChecked() != 0.f)
                post |= sleek::driver::EPP_SSAO;
            passes.setFlags(post);
            passes.begin();
            scene->render();
            passes.end();
            if(passes.ready())
                passes.render();
        }
        if(tabs)
            tabs->setVisible(showGraph);
        if(showGraph)
            gui->render();

        if(field)
            statUpdated += field->getNumberTitleIsUpdated();
        auto now = std::chrono::steady_clock::now();
        if(now - statClock >= std::chrono::milliseconds(500))
        {
            if(stats[0]) stats[0]->addValue((sleek::s32)screen->getFpsCounter().getFps());
            if(stats[1]) stats[1]->addValue((sleek::s32)statUpdated);
            if(stats[2] && field) stats[2]->addValue((sleek::s32)field->getNumberTitleIsRender());
            if(stats[3] && field) stats[3]->addValue((sleek::s32)field->getPrimitiveCountDraw());
            if(stats[4]) stats[4]->addValue((sleek::s32)(currentRss() - statRss));
            statUpdated = 0;
            statClock = now;
        }
        if(stats[0])
        {
            driver->beginTo2D();
            for(auto &g : stats)
                if(g) g->render();
            driver->endFrom2D();
        }
    }
}
