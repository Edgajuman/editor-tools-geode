class ArtPanel final : public WorkspacePopup {
    WeakRef<LevelEditorLayer> level;
    std::shared_ptr<picker::art::Image const> image;
    picker::art::Plan result;
    std::optional<paimon::gifimport::ImportPlan> vectorResult;
    std::optional<picker::art::Library> nativeShapes;
    CCSprite *source=nullptr,*converted=nullptr,*heatmap=nullptr;
    CCClippingNode *sourceClip=nullptr,*resultClip=nullptr;
    CCDrawNode *sourceMask=nullptr,*resultMask=nullptr,*splitLine=nullptr;
    std::optional<std::filesystem::path> sourceFile;
    struct Job {
        std::atomic_bool ready=false;
        picker::art::Plan plan;
        picker::art::Preview pixels;
        picker::art::comparison::Difference difference;
        std::optional<paimon::gifimport::ImportPlan> vectorPlan;
        std::shared_ptr<picker::art::Image const> image;
        std::atomic_bool cancelled=false;
        std::string error;
        unsigned detail=0,palette=0;
    };
    std::shared_ptr<Job> pending;
    std::jthread worker;
    Slider *quality=nullptr,*palette=nullptr,*wipe=nullptr;
    CCLabelTTF *status=nullptr,*counts=nullptr,*qualityReadout=nullptr,*comparisonStatus=nullptr;
    Chip original,tiles,save,exact,engine,modeButton;
    Chip colorButton,layerButton,compareButton,heatButton;
    picker::art::ExportOptions exportOptions;
    bool optimize=false,dirty=false,closed=false,choosing=false,vectorMode=
#if defined(_WIN32)
        true;
#else
        false;
#endif
    enum class Display { Source, Result, Compare, Heat };
    Display display=Display::Result;
    double changedPixels=0,meanDelta=0;
    bool largeConfirmed=false;
    unsigned prior=0,priorPalette=0;
    std::string error;

    static constexpr float L=221,B=61,W=298,H=172;
    static void mask(CCDrawNode* node,float x0,float x1) {
        node->clear();
        if (x1<=x0) return;
        CCPoint p[]{{x0,B},{x1,B},{x1,B+H},{x0,B+H}};
        node->drawPolygon(p,4,skin::ink(0xffffff),0,skin::ink(0xffffff));
    }
    void redraw() {
        bool ready=converted && heatmap && source;
        bool split=display==Display::Compare && ready;
        bool heat=display==Display::Heat && ready;
        if (source) source->setVisible(display==Display::Source || split || (!ready && display!=Display::Result));
        if (converted) converted->setVisible(display==Display::Result || split);
        if (heatmap) heatmap->setVisible(heat);
        paint(original,display==Display::Source?0x493268:skin::button,skin::bright,display==Display::Source);
        paint(tiles,display==Display::Result?0x493268:skin::button,skin::bright,display==Display::Result);
        paint(compareButton,split?0x493268:skin::button,ready?skin::bright:skin::dim,split);
        paint(heatButton,heat?0x493268:skin::button,ready?skin::bright:skin::dim,heat);
        compareButton.item->setEnabled(ready);heatButton.item->setEnabled(ready);
        wipe->setVisible(split);splitLine->clear();
        float boundary=L+W*.5f;
        if (split && image) {
            auto s=std::min(W/image->size.x,H/image->size.y);
            auto width=float(image->size.x*s),height=float(image->size.y*s);
            boundary=L+(W-width)*.5f+wipe->getValue()*width;
            splitLine->drawSegment({boundary,B+(H-height)*.5f},{boundary,B+(H+height)*.5f},.65f,skin::ink(skin::mint));
        }
        mask(sourceMask,L,split?boundary:L+W);mask(resultMask,split?boundary:L,L+W);
        bounded(comparisonStatus,split?(image && !image->preservedLights.empty()?
            "Original / reconstrucción · los brillos nativos se incorporan al exportar":"Izquierda: original  /  Derecha: reconstrucción"):
            heat?fmt::format("Diferencia: {:.1f}% · error medio {:.1f}% · tonos cálidos: mayor diferencia",changedPixels,meanDelta):
            image && !image->preservedLights.empty()?fmt::format("{} brillos nativos se copian al exportar.",image->preservedLights.size()):"",492);
    }
    CCSprite* newPreview(std::vector<unsigned char> const& pixels,unsigned w,unsigned h,bool topDown=false,CCNode* target=nullptr) {
        if (!w || !h || pixels.empty() || !image) return nullptr;
        auto texture=picker::props::media::upload(pixels,w,h);
        auto sprite=texture?CCSprite::createWithTexture(texture.data()):nullptr;
        if (!sprite) return nullptr;
        sprite->setPosition({L+W/2,B+H/2});
        auto scale=std::min(W/image->size.x,H/image->size.y);
        auto dim=sprite->getContentSize();
        sprite->setScaleX(float(image->size.x*scale/dim.width));sprite->setScaleY(float(image->size.y*scale/dim.height));
        sprite->setFlipY(!topDown);
        if (topDown) picker::props::media::straightAlpha(sprite);
        else sprite->setBlendFunc({GL_ONE,GL_ONE_MINUS_SRC_ALPHA});
        (target?target:m_mainLayer)->addChild(sprite,2);
        return sprite;
    }
    void updatePlan(float) {
        if (pending) {
            if (!pending->ready.load(std::memory_order_acquire)) return;
            auto done=std::move(pending);
            if (done->image==image && !dirty) {
                vectorResult=std::move(done->vectorPlan);
                result=std::move(done->plan);
                prior=done->detail;priorPalette=done->palette;
                if (!done->error.empty()) {vectorResult.reset();result={};}
                if (converted) converted->removeFromParent();
                if (heatmap) heatmap->removeFromParent();
                converted=newPreview(done->pixels.rgba,done->pixels.w,done->pixels.h,vectorResult.has_value(),resultClip);
                auto const& diff=done->difference;
                heatmap=newPreview(diff.rgba,diff.width,diff.height,true);
                changedPixels=diff.changed;meanDelta=diff.mean;
                if (!done->error.empty()) error=std::move(done->error);
            }
            if (worker.joinable()) worker.join();
        } else if (!dirty) return;
        dirty=false;
        unsigned longest=image?std::max(image->w,image->h):32;
        auto detail=quality->getValue(),colorDetail=palette->getValue();
        auto cells=vectorMode?unsigned(std::lround(48+detail*632)):
            unsigned(std::lround(16+detail*detail*std::max(0.,double(longest)-16.)));
        auto colors=vectorMode?unsigned(std::lround(8+colorDetail*120)):
            unsigned(std::lround(8+colorDetail*colorDetail*376));
        qualityReadout->setString(vectorMode?fmt::format("{} px SVG / hasta {} colores",cells,colors).c_str():
            fmt::format("{} px / hasta {} colores",cells,colors).c_str());
        modeButton.text->setString(vectorMode?"Ruta: SVG":"Ruta: Raster");
        bool const engineReady=!picker::openvector::Engine::get().binary().empty();
        engine.text->setString(engineReady?"Motor listo":picker::openvector::Engine::get().installing()?"Instalando…":"Instalar SVG");
        if (vectorMode && !engineReady) {
            save.item->setEnabled(false);paint(save,skin::button,skin::dim);
            counts->setString(image?"Esperando el motor vectorial":"Sin imagen");
            bounded(status,image?"Instala OpenVector para trazar curvas y formas nativas; Raster conserva el metodo anterior.":
                "Captura la seleccion o abre una imagen.",497);
            redraw();return;
        }
        if (image && (cells!=prior || colors!=priorPalette)) {
            largeConfirmed=false;
            error.clear();
            if (!vectorMode && !nativeShapes) nativeShapes=picker::art::buildLibrary();
            pending=std::make_shared<Job>();
            pending->image=image;pending->detail=cells;pending->palette=colors;
            auto catalog=nativeShapes?*nativeShapes:picker::art::Library{};
            worker=std::jthread([job=pending,library=std::move(catalog),detail,optimize=optimize,
                vectorMode=vectorMode,cells,colors](std::stop_token stop) {
                try {
                    auto const& input=*job->image;
                    if (vectorMode) {
                        auto svg=picker::openvector::Engine::get().vectorize(input.tracePixels(),input.w,input.h,
                            std::min(2u,static_cast<unsigned>(std::lround((1.-detail)*2.))),colors,
                            job->cancelled,job->error);
                        if (!svg.empty() && !stop.stop_requested() && !job->cancelled.load()) {
                            paimon::gifimport::SvgOptions options;
                            options.dimension=static_cast<int>(cells);
                            options.maxColors=static_cast<int>(colors);
                            options.objectBudget=optimize?30000:0;
                            options.background=paimon::gifimport::BackgroundMode::Keep;
                            options.minColorDistance=float(.001+(1.-detail)*(optimize?.015:.009));
                            options.curveTolerance=float(.22+(1.-detail)*1.35);
                            options.simplifyTolerance=float(.44+(1.-detail)*1.5);
                            options.minTriangleArea=float(1.5+(1.-detail)*16.);
                            options.minRegionArea=float(2.+(1.-detail)*23.);
                            options.minVisibleArea=float(.5+(1.-detail)*7.);
                            options.useCanvasBackdrop=!optimize;
                            options.pruneMicroObjects=detail<.97f;
                            auto built=paimon::gifimport::buildSvgPlan(svg,options);
                            if (!built) job->error=built.error;
                            else {
                                job->vectorPlan=std::move(built.plan);
                                if (!stop.stop_requested() && !job->cancelled.load())
                                    picker::art::vector::recoverSourceColors(*job->vectorPlan,input);
                                auto rendered=picker::art::vector::preview(*job->vectorPlan);
                                if (rendered.w && rendered.h) job->pixels=std::move(rendered);
                                else job->error="El SVG se trazo, pero no se pudo renderizar la vista previa.";
                            }
                        }
                    } else {
                        auto out=picker::art::tile(input.tracePixels(),input.w,input.h,job->detail,job->palette,stop);
                        if (out.width && out.height && !stop.stop_requested()) {
                            auto aspect=(input.size.x/out.width)/(input.size.y/out.height);
                            picker::art::fitMasks(out,library.shapes,.060-.056*detail,aspect,stop);
                            if (!stop.stop_requested()) {
                                auto scale=optimize?1.:picker::art::nativeArtScale(input,out,library);
                                auto maxW=library.fill?library.fill->width*24.:90.;
                                auto maxH=library.fill?library.fill->height*24.:90.;
                                picker::art::splitLongTiles(out,
                                    unsigned(std::max(1.,std::floor(maxW*out.width/(input.size.x*scale)))),
                                    unsigned(std::max(1.,std::floor(maxH*out.height/(input.size.y*scale)))));
                                job->pixels=picker::art::rasterPreview(out,library.shapes,aspect,stop);
                                job->plan=std::move(out);
                            }
                        }
                    }
                    if (job->pixels.w && !stop.stop_requested() && !job->cancelled.load()) {
                        bool topDown=job->vectorPlan.has_value();
                        job->difference=picker::art::comparison::compare({input.tracePixels(),input.w,input.h,false,false},
                            {job->pixels.rgba,job->pixels.w,job->pixels.h,topDown,topDown},stop);
                    }
                } catch (std::exception const&) {}
                job->ready.store(true,std::memory_order_release);
            });
            save.item->setEnabled(false);paint(save,skin::button,skin::dim);
            bounded(status,"Analizando colores, bordes y siluetas en segundo plano…",497);
            counts->setString("Calculando…");redraw();return;
        }
        auto pieces=vectorMode?(vectorResult?vectorResult->staticObjects.size():0u):result.pieces();
        if (pieces && image) pieces+=image->preservedLights.size();
        bool const haveFill=vectorMode || result.tiles.empty() || (nativeShapes && nativeShapes->fill.has_value());
        auto valid=image && pieces && haveFill && (!optimize || pieces<image->originals);
        save.item->setEnabled(valid);
        paint(save,valid?skin::mint:skin::button,valid?skin::surface:skin::dim);
        counts->setString(!image?"Sin imagen":image->originals?
            fmt::format("{} > {} piezas",image->originals,pieces).c_str():fmt::format("{} piezas",pieces).c_str());
        auto msg=!error.empty()?error:!image?"Captura la seleccion para empezar.":
            !pieces?"El resultado no contiene pixeles visibles.":
            !haveFill?"No hay relleno compatible en el atlas activo. Revisa el paquete de texturas.":
            !valid?"La ruta SVG no reduce las piezas originales con este ajuste; cambia calidad o usa Convertir arte.":
            vectorMode?fmt::format("{} formas nativas · {} colores · el original sigue intacto",
                pieces,vectorResult?vectorResult->palette.size():0):
            fmt::format("{} siluetas ajustadas · {} colores{}",result.shapes.size(),result.colors.size(),
                !optimize && nativeShapes && picker::art::nativeArtScale(*image,result,*nativeShapes)>1.01?
                " · Se amplía la pieza para conservar el detalle.":" · El original sigue intacto.");
        bounded(status,msg,497);redraw();
    }
    void imageReady(std::optional<picker::art::Image> next) {
        if (source) {source->removeFromParent();source=nullptr;}
        if (converted) {converted->removeFromParent();converted=nullptr;}
        if (heatmap) {heatmap->removeFromParent();heatmap=nullptr;}
        if (pending) pending->cancelled.store(true,std::memory_order_release);
        if (worker.joinable()) worker.request_stop();
        image=next?std::make_shared<picker::art::Image>(std::move(*next)):nullptr;
        prior=priorPalette=0;result={};largeConfirmed=false;
        if (image) {
            source=newPreview(image->rgba,image->w,image->h,false,sourceClip);
        }
        if (exact.item) {
            exact.item->setEnabled(image && sourceFile.has_value());
            paint(exact,image && sourceFile?0x493268:skin::button,image && sourceFile?skin::bright:skin::dim);
        }
        dirty=true;updatePlan(0);
    }
    void capture(CCObject*) {
        auto active=level.lock();if (!active || active.data()!=LevelEditorLayer::get()) return;
        sourceFile.reset();
        imageReady(picker::art::selection(active.data(),error,1536,optimize));
    }
    void choose(CCObject*) {
        if (optimize || choosing) return;
        using namespace geode::utils::file;
        FilePickOptions options;options.filters.push_back({"PNG o JPEG",{"*.png","*.jpg","*.jpeg"}});
        choosing=true;
        async::spawn(pick(PickMode::OpenFile,std::move(options)),[self=Ref(this)](PickResult result) {
            self->choosing=false;
            if (self->closed || result.isErr()) return;
            auto picked=std::move(result).unwrap();
            auto active=self->level.lock();
            if (!picked || !active || active.data()!=LevelEditorLayer::get()) return;
            auto path=std::filesystem::path(picked->native());
            auto next=picker::art::file(active.data(),path,self->error);
            self->sourceFile=next?std::optional(std::move(path)):std::nullopt;
            self->imageReady(std::move(next));
        });
    }
    void slider(CCObject*) {
        dirty=true;largeConfirmed=false;error.clear();
        if (pending) pending->cancelled.store(true,std::memory_order_release);
        if (pending) worker.request_stop();
    }
    void onMode(CCObject*) {
        vectorMode=!vectorMode;dirty=true;prior=priorPalette=0;vectorResult.reset();error.clear();
        if (pending) pending->cancelled.store(true,std::memory_order_release);
        if (worker.joinable()) worker.request_stop();
        updatePlan(0);
    }
    void onEngine(CCObject*) {
        bounded(status,"Descargando y verificando el motor SVG…",497);
        picker::openvector::Engine::get().ensureInstalled([self=Ref(this)](bool ok,std::string message) {
            if (!self || self->closed) return;
            if (!ok) {bounded(self->status,message,497);return;}
            self->error.clear();self->dirty=true;self->prior=self->priorPalette=0;
            bounded(self->status,"OpenVector verificado e listo. Preparando el trazado SVG…",497);
            self->updatePlan(0);
        });
    }
    void onOriginal(CCObject*) {display=Display::Source;redraw();}
    void onTiles(CCObject*) {display=Display::Result;redraw();}
    void onCompare(CCObject*) {display=Display::Compare;redraw();}
    void onHeat(CCObject*) {display=Display::Heat;redraw();}
    void onWipe(CCObject*) {redraw();}
    void onColors(CCObject*) {
        exportOptions.hsv=!exportOptions.hsv;
        colorButton.text->setString(exportOptions.hsv?"Color: HSV":"Color: RGB");
    }
    void onLayers(CCObject*) {
        exportOptions.layers=(exportOptions.layers+1)%(optimize?3:2);
        layerButton.text->setString(std::array{"Capas: una","Capas: color","Capas: origen"}[exportOptions.layers]);
    }
    void structures(CCObject*) {onClose(nullptr);OptimizePanel::open({},{});}
    void exportArt(CCObject*) {
        if (!image || pending || dirty) return;
        updatePlan(0);
        auto pieces=vectorMode?(vectorResult?vectorResult->staticObjects.size():0):result.pieces();
        if (!pieces) return;
        pieces+=image->preservedLights.size();
        if (optimize && pieces>=image->originals) return;
        if (pieces>10000 && !largeConfirmed) {
            largeConfirmed=true;
            bounded(status,fmt::format("{} piezas; puede tardar. Pulsa Generar otra vez para confirmar.",pieces),497);
            return;
        }
        auto active=level.lock();
        auto inserted=vectorMode && vectorResult?picker::art::vector::exportNative(active.data(),*image,*vectorResult,exportOptions):
            nativeShapes?picker::art::exportNative(active.data(),*image,result,*nativeShapes,optimize,exportOptions):
            picker::studio::Inserted{0,0,"La biblioteca raster no esta disponible."};
        if (!inserted.error.empty()) {bounded(status,inserted.error,497);return;}
        onClose(nullptr);
        Notification::create(fmt::format("{} piezas nativas. Ctrl+Z para deshacer.",inserted.objects),NotificationIcon::Success)->show();
    }
    void pasteExact(CCObject*) {
        auto active=level.lock();
        if (!active || active.data()!=LevelEditorLayer::get() || !image || !sourceFile) return;
        auto& library=picker::props::Library::get();
        std::shared_ptr<picker::props::Media> preview;
        std::string message;
        auto id=library.import(*sourceFile,0,message,preview);
        auto preset=library.lookup(id);
        if (!preset) {bounded(status,message,497);return;}
        auto art=*preset;
        art.width=std::max(1.,image->size.x);art.height=std::max(1.,image->size.y);
        if (!library.place(active.data(),art,message)) {bounded(status,message,497);return;}
        library.update(std::move(art));
        onClose(nullptr);
        Notification::create("Imagen original colocada como objeto local.",NotificationIcon::Success)->show();
    }
    bool init(LevelEditorLayer* editor,bool useOptimization) {
        optimize=useOptimization;level=WeakRef<LevelEditorLayer>(editor);
        if (!surface(535,320,optimize?"Optimizar arte":"Convertir arte",
            "TRAZADO SVG   /   FORMAS NATIVAS   /   MOTOR VERIFICADO",skin::mint)) return false;
        auto grid=CCDrawNode::create();m_mainLayer->addChild(grid,-2);
        for (float y=B;y<B+H;y+=9) for (float x=L;x<L+W;x+=9) {
            CCPoint t[]{{x,y},{std::min(x+9,L+W),y},{std::min(x+9,L+W),std::min(y+9,B+H)},{x,std::min(y+9,B+H)}};
            grid->drawPolygon(t,4,(int((y-B)/9)+int((x-L)/9))%2?ccc4f(.17f,.14f,.22f,1):ccc4f(.12f,.10f,.17f,1),0,ccc4f(0,0,0,0));
        }
        chip("Capturar",68,232,100,22,menu_selector(ArtPanel::capture));
        engine=chip("Instalar SVG",166,232,78,22,menu_selector(ArtPanel::onEngine));
#if !defined(_WIN32)
        engine.item->setVisible(false);engine.item->setEnabled(false);
#endif
        if (optimize) chip("Estructuras",67,203,110,22,menu_selector(ArtPanel::structures));
        else {
            chip("Abrir imagen",46,203,79,22,menu_selector(ArtPanel::choose));
            exact=chip("Imagen local",126,203,79,22,menu_selector(ArtPanel::pasteExact));
        }
        modeButton=chip("Ruta: SVG",164,181,82,21,menu_selector(ArtPanel::onMode));
#if !defined(_WIN32)
        modeButton.text->setString("Ruta: Raster");modeButton.item->setEnabled(false);
#endif
        label("DETALLE",39,170,8.f,skin::dim,true);
        quality=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        palette=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        if (!quality || !palette) return false;
        quality->setPosition({115,148});palette->setPosition({115,109});
        quality->setValue(optimize?.80f:1.f);palette->setValue(.84f);
        for (auto slider:{quality,palette}) {slider->setLiveDragging(true);m_mainLayer->addChild(slider,1);}
        label("PALETA",39,125,8.f,skin::dim,true);
        qualityReadout=label("",112,88,8.f,skin::dim);
        counts=label("",112,72,10.f,skin::mint);
        colorButton=chip("Color: RGB",65,50,88,21,menu_selector(ArtPanel::onColors));
        layerButton=chip("Capas: una",161,50,94,21,menu_selector(ArtPanel::onLayers));
        original=chip("Captura",267,249,91,21,menu_selector(ArtPanel::onOriginal));
        tiles=chip("Resultado",373,249,102,21,menu_selector(ArtPanel::onTiles));
        save=chip("Generar",477,249,80,21,menu_selector(ArtPanel::exportArt));
        compareButton=chip("A/B · Comparar",263,48,84,20,menu_selector(ArtPanel::onCompare));
        heatButton=chip("Mapa",333,48,50,20,menu_selector(ArtPanel::onHeat));
        wipe=Slider::create(this,menu_selector(ArtPanel::onWipe),.62f);
        if (!wipe) return false;
        wipe->setValue(.5f);wipe->setPosition({433,48});wipe->setLiveDragging(true);m_mainLayer->addChild(wipe,3);
        sourceClip=CCClippingNode::create();resultClip=CCClippingNode::create();
        sourceMask=CCDrawNode::create();resultMask=CCDrawNode::create();
        sourceClip->setStencil(sourceMask);resultClip->setStencil(resultMask);
        m_mainLayer->addChild(sourceClip,2);m_mainLayer->addChild(resultClip,2);
        splitLine=CCDrawNode::create();m_mainLayer->addChild(splitLine,3);
        status=label("",23,25,9.f,skin::dim,true);
        comparisonStatus=label("",23,13,7.5f,skin::mint,true);
        capture(nullptr);schedule(schedule_selector(ArtPanel::updatePlan),.11f);
        return true;
    }
    void onExit() override {closed=true;if(pending)pending->cancelled.store(true,std::memory_order_release);if(worker.joinable())worker.request_stop();WorkspacePopup::onExit();}
public:
    static void open(bool optimize) {
        auto editor=picker::preview::editorLayer();
        if (!editor) return;
        auto node=new ArtPanel;
        if (!node->init(editor,optimize)) {delete node;return;}
        node->autorelease();node->setID("akiomae.editor-tools/art-conversion");node->activate();
    }
};
void openArt(bool optimize) {ArtPanel::open(optimize);}
