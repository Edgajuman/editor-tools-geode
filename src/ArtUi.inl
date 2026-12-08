class ArtPanel final : public WorkspacePopup {
    WeakRef<LevelEditorLayer> level;
    std::shared_ptr<picker::art::Image const> image;
    picker::art::Plan result;
    std::optional<picker::art::Library> nativeShapes;
    CCSprite* source=nullptr,*converted=nullptr;
    std::optional<std::filesystem::path> sourceFile;
    struct Job {
        std::atomic_bool ready=false;
        picker::art::Plan plan;
        picker::art::Preview pixels;
        std::shared_ptr<picker::art::Image const> image;
        unsigned detail=0,palette=0;
    };
    std::shared_ptr<Job> pending;
    std::jthread worker;
    Slider *quality=nullptr,*palette=nullptr;
    CCLabelTTF *status=nullptr,*counts=nullptr,*qualityReadout=nullptr;
    Chip original,tiles,save,exact;
    bool optimize=false,showRaster=false,dirty=false,closed=false,choosing=false;
    bool largeConfirmed=false;
    unsigned prior=0,priorPalette=0;
    std::string error;

    static constexpr float L=213,B=59,W=306,H=174;
    void redraw() {
        if (source) source->setVisible(showRaster);
        if (converted) converted->setVisible(!showRaster);
        paint(original,showRaster?0x493268:skin::button,skin::bright,showRaster);
        paint(tiles,!showRaster?0x493268:skin::button,skin::bright,!showRaster);
    }
    CCSprite* newPreview(std::vector<unsigned char> const& pixels,unsigned w,unsigned h) {
        if (!w || !h || pixels.empty() || !image) return nullptr;
        auto texture=picker::props::media::upload(pixels,w,h);
        auto sprite=texture?CCSprite::createWithTexture(texture.data()):nullptr;
        if (!sprite) return nullptr;
        sprite->setPosition({L+W/2,B+H/2});
        auto scale=std::min(W/image->size.x,H/image->size.y);
        auto dim=sprite->getContentSize();
        sprite->setScaleX(float(image->size.x*scale/dim.width));sprite->setScaleY(float(image->size.y*scale/dim.height));
        sprite->setFlipY(true);sprite->setBlendFunc({GL_ONE,GL_ONE_MINUS_SRC_ALPHA});
        m_mainLayer->addChild(sprite,2);
        return sprite;
    }
    void updatePlan(float) {
        if (pending) {
            if (!pending->ready.load(std::memory_order_acquire)) return;
            auto done=std::move(pending);
            if (done->image==image && !dirty) {
                result=std::move(done->plan);prior=done->detail;priorPalette=done->palette;
                if (converted) converted->removeFromParent();
                converted=newPreview(done->pixels.rgba,done->pixels.w,done->pixels.h);
            }
            if (worker.joinable()) worker.join();
        } else if (!dirty) return;
        dirty=false;
        unsigned longest=image?std::max(image->w,image->h):32;
        auto detail=quality->getValue(),colorDetail=palette->getValue();
        auto cells=unsigned(std::lround(16+detail*detail*std::max(0.,double(longest)-16.)));
        auto colors=unsigned(std::lround(8+colorDetail*colorDetail*376));
        qualityReadout->setString(fmt::format("{} px / hasta {} colores",cells,colors).c_str());
        if (image && (cells!=prior || colors!=priorPalette)) {
            largeConfirmed=false;
            if (!nativeShapes) nativeShapes=picker::art::buildLibrary();
            pending=std::make_shared<Job>();
            pending->image=image;pending->detail=cells;pending->palette=colors;
            auto catalog=*nativeShapes;
            worker=std::jthread([job=pending,library=std::move(catalog),detail,optimize=optimize](std::stop_token stop) {
                try {
                    auto const& input=*job->image;
                    auto out=picker::art::tile(input.rgba,input.w,input.h,job->detail,job->palette,stop);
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
                } catch (std::exception const&) {}
                job->ready.store(true,std::memory_order_release);
            });
            save.item->setEnabled(false);paint(save,skin::button,skin::dim);
            bounded(status,"Analizando colores, bordes y siluetas en segundo plano…",497);
            counts->setString("Calculando…");redraw();return;
        }
        auto pieces=result.pieces();
        auto haveFill=result.tiles.empty() || (nativeShapes && nativeShapes->fill.has_value());
        auto valid=image && pieces && haveFill && (!optimize || pieces<image->originals);
        save.item->setEnabled(valid);
        paint(save,valid?skin::mint:skin::button,valid?skin::surface:skin::dim);
        counts->setString(!image?"Sin imagen":image->originals?
            fmt::format("{} > {} piezas",image->originals,pieces).c_str():fmt::format("{} piezas",pieces).c_str());
        auto msg=!error.empty()?error:!image?"Captura la seleccion para empezar.":
            !pieces?"El resultado no contiene pixeles visibles.":
            !haveFill?"No hay relleno compatible en el atlas activo. Revisa el paquete de texturas.":
            !valid?"La copia no ahorra piezas con estos ajustes. Baja el detalle o usa Convertir arte.":
            fmt::format("{} siluetas ajustadas · {} colores{}",result.shapes.size(),result.colors.size(),
                !optimize && picker::art::nativeArtScale(*image,result,*nativeShapes)>1.01?
                " · Se amplía la pieza para conservar el detalle.":" · El original sigue intacto.");
        bounded(status,msg,497);redraw();
    }
    void imageReady(std::optional<picker::art::Image> next) {
        if (source) {source->removeFromParent();source=nullptr;}
        if (converted) {converted->removeFromParent();converted=nullptr;}
        if (worker.joinable()) worker.request_stop();
        image=next?std::make_shared<picker::art::Image>(std::move(*next)):nullptr;
        prior=priorPalette=0;result={};largeConfirmed=false;
        if (image) {
            source=newPreview(image->rgba,image->w,image->h);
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
        imageReady(picker::art::selection(active.data(),error));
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
        dirty=true;largeConfirmed=false;
        if (pending) worker.request_stop();
    }
    void onOriginal(CCObject*) {showRaster=true;redraw();}
    void onTiles(CCObject*) {showRaster=false;redraw();}
    void structures(CCObject*) {onClose(nullptr);OptimizePanel::open({},{});}
    void exportArt(CCObject*) {
        if (!image || !nativeShapes || pending || dirty) return;
        updatePlan(0);
        if (result.pieces()>10000 && !largeConfirmed) {
            largeConfirmed=true;
            bounded(status,fmt::format("{} piezas; puede tardar. Pulsa Generar otra vez para confirmar.",result.pieces()),497);
            return;
        }
        auto active=level.lock();
        auto inserted=picker::art::exportNative(active.data(),*image,result,*nativeShapes,optimize);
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
        if (!surface(535,320,optimize?"Optimizar arte":"Convertir arte (BETA)",
            "CAPTURA TRANSPARENTE   /   MOSAICO NATIVO   /   SIN INTERNET",skin::mint)) return false;
        auto grid=CCDrawNode::create();m_mainLayer->addChild(grid,-2);
        for (float y=B;y<B+H;y+=9) for (float x=L;x<L+W;x+=9) {
            CCPoint t[]{{x,y},{std::min(x+9,L+W),y},{std::min(x+9,L+W),std::min(y+9,B+H)},{x,std::min(y+9,B+H)}};
            grid->drawPolygon(t,4,(int((y-B)/9)+int((x-L)/9))%2?ccc4f(.17f,.14f,.22f,1):ccc4f(.12f,.10f,.17f,1),0,ccc4f(0,0,0,0));
        }
        chip("Capturar seleccion",111,232,168,22,menu_selector(ArtPanel::capture));
        if (optimize) chip("Estructuras / objetos",111,203,168,22,menu_selector(ArtPanel::structures));
        else {
            chip("Abrir PNG / JPEG",67,203,93,22,menu_selector(ArtPanel::choose));
            exact=chip("Imagen local",164,203,90,22,menu_selector(ArtPanel::pasteExact));
        }
        label("DETALLE",39,170,8.f,skin::dim,true);
        quality=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        palette=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        if (!quality || !palette) return false;
        quality->setPosition({115,154});palette->setPosition({115,107});
        quality->setValue(optimize?.80f:1.f);palette->setValue(.84f);
        for (auto slider:{quality,palette}) {slider->setLiveDragging(true);m_mainLayer->addChild(slider,1);}
        label("PALETA",39,125,8.f,skin::dim,true);
        qualityReadout=label("",112,86,8.f,skin::dim);
        counts=label("",112,66,11.f,skin::mint);
        original=chip("Captura",267,249,91,21,menu_selector(ArtPanel::onOriginal));
        tiles=chip("Resultado",373,249,102,21,menu_selector(ArtPanel::onTiles));
        save=chip("Generar",477,249,80,21,menu_selector(ArtPanel::exportArt));
        status=label("",23,25,9.f,skin::dim,true);
        capture(nullptr);schedule(schedule_selector(ArtPanel::updatePlan),.11f);
        return true;
    }
    void onExit() override {closed=true;if(worker.joinable())worker.request_stop();WorkspacePopup::onExit();}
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
