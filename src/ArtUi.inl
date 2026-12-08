class ArtPanel final : public WorkspacePopup {
    WeakRef<LevelEditorLayer> level;
    std::optional<picker::art::Image> image;
    picker::art::Plan result;
    std::optional<picker::art::Library> nativeShapes;
    CCDrawNode* preview=nullptr;
    CCSprite* source=nullptr;
    Slider *quality=nullptr,*palette=nullptr;
    CCLabelTTF *status=nullptr,*counts=nullptr,*qualityReadout=nullptr;
    Chip original,tiles,save;
    bool optimize=false,showRaster=false,dirty=false,closed=false,choosing=false;
    unsigned prior=0,priorPalette=0;
    std::string error;

    static constexpr float L=213,B=59,W=306,H=174;
    void redraw() {
        preview->clear();
        if (source) source->setVisible(showRaster);
        paint(original,showRaster?0x493268:skin::button,skin::bright,showRaster);
        paint(tiles,!showRaster?0x493268:skin::button,skin::bright,!showRaster);
        if (!image || showRaster || !result.width || !result.height) return;
        auto max=std::min(W/image->size.x,H/image->size.y);
        auto w=image->size.x*max,h=image->size.y*max;
        auto x=L+(W-w)*.5,y=B+(H-h)*.5;
        auto dx=w/result.width,dy=h/result.height;
        for (auto const& tile:result.tiles) {
            auto const rgb=result.colors[tile.palette];
            CCPoint from{float(x+tile.x*dx),float(y+tile.y*dy)},to{float(x+(tile.x+tile.w)*dx),float(y+(tile.y+tile.h)*dy)};
            CCPoint q[]{from,{to.x,from.y},to,{from.x,to.y}};
            preview->drawPolygon(q,4,ccc4f(rgb.r/255.f,rgb.g/255.f,rgb.b/255.f,rgb.a/255.f),0,ccc4f(0,0,0,0));
        }
        if (nativeShapes) for (auto const& shape:result.shapes) {
            auto mask=nativeShapes->find(shape.key);
            if (!mask) continue;
            auto rgb=result.colors[shape.palette];
            auto tint=ccc4f(rgb.r/255.f,rgb.g/255.f,rgb.b/255.f,rgb.a/255.f);
            auto point=[&](unsigned u,unsigned v) {
                auto p=rotate(Vec{(double(u)/picker::art::maskSize-.5)*shape.w*dx,
                    (double(v)/picker::art::maskSize-.5)*shape.h*dy},shape.angle);
                return CCPoint{float(x+shape.x*dx+p.x),float(y+shape.y*dy+p.y)};
            };
            for (unsigned row=0;row<picker::art::maskSize;++row) {
                auto bits=mask->rows[row];
                for (unsigned u=0;u<picker::art::maskSize;) {
                    if (!(bits&(1u<<u))) {++u;continue;}
                    auto end=u+1;
                    while (end<picker::art::maskSize && bits&(1u<<end)) ++end;
                    CCPoint quad[]{point(u,row),point(end,row),point(end,row+1),point(u,row+1)};
                    preview->drawPolygon(quad,4,tint,0,ccc4f(0,0,0,0));u=end;
                }
            }
        }
    }
    void updatePlan(float) {
        if (!dirty) return;
        dirty=false;
        auto cells=unsigned(std::lround(12+quality->getValue()*148));
        auto colors=unsigned(std::lround(3+palette->getValue()*29));
        qualityReadout->setString(fmt::format("{} celdas / {} colores",cells,colors).c_str());
        if (image && (cells!=prior || colors!=priorPalette)) {
            result=picker::art::tile(image->rgba,image->w,image->h,cells,colors);
            if (!nativeShapes) nativeShapes=picker::art::buildLibrary();
            if (result.width && result.height && !nativeShapes->shapes.empty()) {
                auto dx=image->size.x/result.width,dy=image->size.y/result.height;
                picker::art::fitMasks(result,nativeShapes->shapes,.07-.048*quality->getValue(),dx/dy);
            }
            auto maxW=nativeShapes->fill?nativeShapes->fill->width*25.:96.;
            auto maxH=nativeShapes->fill?nativeShapes->fill->height*25.:96.;
            picker::art::splitLongTiles(result,
                unsigned(std::max(1.,std::floor(maxW*result.width/image->size.x))),
                unsigned(std::max(1.,std::floor(maxH*result.height/image->size.y))));
            prior=cells;priorPalette=colors;
        }
        auto pieces=result.pieces();
        auto haveFill=result.tiles.empty() || (nativeShapes && nativeShapes->fill.has_value());
        auto valid=image && pieces && haveFill && pieces<=1400 && (!optimize || pieces<image->originals);
        save.item->setEnabled(valid);
        paint(save,valid?skin::mint:skin::button,valid?skin::surface:skin::dim);
        counts->setString(!image?"Sin imagen":image->originals?
            fmt::format("{} > {} piezas",image->originals,pieces).c_str():fmt::format("{} piezas",pieces).c_str());
        auto msg=!error.empty()?error:!image?"Captura la seleccion para empezar.":
            !pieces?"El resultado no contiene pixeles visibles.":
            !haveFill?"No hay relleno compatible en el atlas activo. Revisa el paquete de texturas.":
            pieces>1400?"Supera 1.400 piezas. Baja el detalle o el numero de colores.":
            !valid?"La copia no ahorra piezas con estos ajustes. Baja el detalle o usa Convertir arte.":
            fmt::format("{} siluetas ajustadas. El original sigue intacto.",result.shapes.size());
        bounded(status,msg,497);redraw();
    }
    void imageReady(std::optional<picker::art::Image> next) {
        if (source) {source->removeFromParent();source=nullptr;}
        image=std::move(next);prior=priorPalette=0;result={};
        if (image) {
            auto texture=picker::props::media::upload(image->rgba,image->w,image->h);
            if (texture) if (auto sprite=CCSprite::createWithTexture(texture.data())) {
                sprite->setPosition({L+W/2,B+H/2});
                auto dim=sprite->getContentSize();auto s=std::min(W/dim.width,H/dim.height);
                sprite->setScale(s);sprite->setFlipY(true);sprite->setBlendFunc({GL_ONE,GL_ONE_MINUS_SRC_ALPHA});
                m_mainLayer->addChild(sprite,2);source=sprite;
            }
        }
        dirty=true;updatePlan(0);
    }
    void capture(CCObject*) {
        auto active=level.lock();if (!active || active.data()!=LevelEditorLayer::get()) return;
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
            self->imageReady(picker::art::file(active.data(),std::filesystem::path(picked->native()),self->error));
        });
    }
    void slider(CCObject*) {dirty=true;}
    void onOriginal(CCObject*) {showRaster=true;redraw();}
    void onTiles(CCObject*) {showRaster=false;redraw();}
    void structures(CCObject*) {onClose(nullptr);OptimizePanel::open({},{});}
    void exportArt(CCObject*) {
        if (!image || !nativeShapes) return;
        updatePlan(0);
        auto active=level.lock();
        auto inserted=picker::art::exportNative(active.data(),*image,result,*nativeShapes,optimize);
        if (!inserted.error.empty()) {error=inserted.error;dirty=true;updatePlan(0);return;}
        onClose(nullptr);
        Notification::create(fmt::format("{} piezas nativas. Ctrl+Z para deshacer.",inserted.objects),NotificationIcon::Success)->show();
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
        preview=CCDrawNode::create();m_mainLayer->addChild(preview,1);
        chip("Capturar seleccion",111,232,168,22,menu_selector(ArtPanel::capture));
        if (optimize) chip("Estructuras / objetos",111,203,168,22,menu_selector(ArtPanel::structures));
        else chip("Abrir PNG / JPEG",111,203,168,22,menu_selector(ArtPanel::choose));
        label("DETALLE",39,170,8.f,skin::dim,true);
        quality=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        palette=Slider::create(this,menu_selector(ArtPanel::slider),.62f);
        if (!quality || !palette) return false;
        quality->setPosition({115,154});palette->setPosition({115,107});
        quality->setValue(optimize?.63f:.78f);palette->setValue(.7f);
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
    void onExit() override {closed=true;WorkspacePopup::onExit();}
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
