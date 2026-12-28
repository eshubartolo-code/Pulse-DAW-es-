#pragma once

#include "../engine/PerfLog.h"
#include "PluginDetailView.h"

namespace pd
{

/** Un mosaico de plugin: nombre · activar/desactivar · algunos controles · orden · quitar · edición completa. */
class PluginTile : public juce::Component, private juce::Timer
{
public:
    PluginTile (Session& s, te::AudioTrack& track, te::Plugin& p, bool isInstrument)
        : session_ (s), trackId_ (track.itemID), pluginId_ (p.itemID), instrument_ (isInstrument)
    {
        name_ = p.getName();
        if (const auto* info = findEffect (p.getPluginType()))
            source_ = info->source;
        else if (dynamic_cast<te::FourOscPlugin*> (&p) != nullptr)
            source_ = "Tracktion 4OSC";
        else if (auto id = builtInIdOf (p); id.isNotEmpty())
            source_ = findBuiltIn (id)->licence + juce::String::fromUTF8 (" · ") + findBuiltIn (id)->manufacturer;
        else if (auto* ext = dynamic_cast<te::ExternalPlugin*> (&p))
            source_ = (ext->desc.pluginFormatName == bridge::formatName ? juce::String::fromUTF8 ("Puente VST3") : ext->desc.pluginFormatName)
                      + juce::String::fromUTF8 (" · ") + ext->desc.manufacturerName;

        // El botón de preajustes está siempre (guardar · importar · exportar · programa propio)
        hasPrograms_ = ! session_.programNames (p).isEmpty();
        addAndMakeVisible (program_);
        program_.onClick = [this] { showProgramMenu(); };
        updateProgramText();
        startTimerHz (2);

        native_.onClick = [this] { if (onOpenNativeEditor) onOpenNativeEditor (pluginId_); };
        if (hasNativeEditor (p) || hasPulseScreen (p))
            addAndMakeVisible (native_);

        makeKnobs (p);

        addAndMakeVisible (power_);
        power_.setClickingTogglesState (true);
        power_.setToggleState (p.isEnabled(), juce::dontSendNotification);
        power_.onClick = [this]
        {
            if (auto* pl = plugin())
                session_.setPluginEnabled (*pl, power_.getToggleState());
            repaint();
        };

        for (auto* b : { &left_, &right_, &remove_ })
        {
            addAndMakeVisible (*b);
            b->setVisible (! instrument_);
        }
        left_.onClick = [this] { if (auto* pl = plugin()) session_.movePlugin (*pl, -1); if (onChanged) onChanged(); };
        right_.onClick = [this] { if (auto* pl = plugin()) session_.movePlugin (*pl, 1); if (onChanged) onChanged(); };
        remove_.setIconColour (theme::red.withAlpha (0.85f));
        remove_.onClick = [this] { if (auto* pl = plugin()) session_.removePlugin (*pl); if (onChanged) onChanged(); };

        addAndMakeVisible (edit_);
        edit_.onClick = [this] { if (onOpenEditor) onOpenEditor (pluginId_); };

        // Cambiar · mover · quitar en un solo lugar (visible sin mantener pulsado)
        addAndMakeVisible (more_);
        more_.setTitle (instrument_ ? juce::String::fromUTF8 ("Menú de instrumento - Cambiar") : juce::String::fromUTF8 ("Menú de efecto - Cambiar · Mover · Quitar"));
        more_.onClick = [this] { haptics::tick(); showTileMenu(); };
    }

    std::function<void()> onChanged;
    /** Cambiar: el efecto se cambia por otro en el mismo lugar, el instrumento abre la lista de instrumentos del navegador */
    std::function<void (te::EditItemID)> onReplace;
    std::function<void (te::EditItemID)> onOpenEditor, onOpenNativeEditor;
    juce::Button& programButton() { return program_; }
    juce::Button& moreButton() { return more_; }
    juce::Button& nativeButton() { return native_; }
    te::EditItemID pluginId() const { return pluginId_; }

    te::Plugin* plugin() const
    {
        if (auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), trackId_)))
            return findPlugin (*t, pluginId_);
        return nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        auto* p = plugin();
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), trackId_));
        const auto enabled = p != nullptr && p->isEnabled();
        auto card = getLocalBounds().toFloat().reduced (2.0f).withTrimmedRight (5.0f).withTrimmedBottom (5.0f);

        // Mosaico: panel oscuro + línea de cabecera, franja fina de color arriba (instrumentos color de pista, apagados en gris)
        theme::drawCard (g, card, theme::surface, 6.0f, theme::raised);
        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (card.toNearestInt());
            g.setColour (theme::raised);
            g.fillRect (card.withHeight (headerHeight));
            g.setColour (! enabled ? theme::textDim : (instrument_ && t != nullptr ? t->getColour() : theme::blue));
            g.fillRect (card.withHeight (3.0f));
        }

        g.setColour (enabled ? theme::text : theme::textDim);
        g.setFont (theme::font (14.0f, true));
        g.drawFittedText (name_, card.toNearestInt().withHeight ((int) headerHeight).reduced (10, 0).withTrimmedRight (82),
                          juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (theme::textDim);
        g.setFont (theme::small (10.5f));
        g.drawText (instrument_ ? juce::String::fromUTF8 ("INSTRUMENTO · ") + source_ : source_.toUpperCase(),
                    card.toNearestInt().withTop ((int) card.getY() + (int) headerHeight + 4).withHeight (14).reduced (10, 0),
                    juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto card = getLocalBounds().reduced (2).withTrimmedRight (5).withTrimmedBottom (5);
        power_.setBounds (card.getRight() - 42, card.getY() + 4, 38, (int) headerHeight - 6);
        more_.setBounds (power_.getX() - 40, card.getY() + 4, 38, (int) headerHeight - 6);

        auto body = card.withTrimmedTop ((int) headerHeight + 20).reduced (8, 4);
        auto footer = body.removeFromBottom (40);
        edit_.setBounds (footer.removeFromRight (native_.isVisible() ? 52 : 64));
        if (native_.isVisible())
        {
            footer.removeFromRight (4);
            native_.setBounds (footer.removeFromRight (52));
        }
        if (! instrument_)
        {
            left_.setBounds (footer.removeFromLeft (36));
            footer.removeFromLeft (3);
            right_.setBounds (footer.removeFromLeft (36));
            // Quitar se separa de mover (para no pulsar por error). Si se pulsa, se recupera al instante con "Deshacer" del aviso
            footer.removeFromLeft (juce::jmin (14, juce::jmax (3, footer.getWidth() - 36 - 64)));
            remove_.setBounds (footer.removeFromLeft (36));
        }
        // Si tiene programa propio, fila ancha con el nombre; si no, botón pequeño "Preajustes" en el hueco de abajo (para no reducir el espacio de los controles)
        if (hasPrograms_ || footer.getWidth() < 64)
        {
            auto row = body.removeFromBottom (38);
            body.removeFromBottom (4);
            program_.setBounds (row);
        }
        else
        {
            footer.removeFromRight (4);
            footer.removeFromLeft (4);
            program_.setBounds (footer.removeFromRight (juce::jmin (96, footer.getWidth())));
        }

        // En celdas bajas los controles se encogen como puntos: si una celda baja de 64 px, se reparten en más columnas y, si aún falta, solo los primeros controles
        constexpr int minCell = 64;
        const auto maxRows = juce::jmax (1, body.getHeight() / minCell);
        const auto columns = juce::jlimit (2, 3, (knobs_.size() + maxRows - 1) / maxRows);
        const auto shown = juce::jmin (knobs_.size(), maxRows * columns);
        for (int i = 0; i < knobs_.size(); ++i)
            knobs_[i]->setVisible (i < shown);
        const auto rows = (shown + columns - 1) / columns;
        if (rows == 0)
            return;

        const auto cellW = body.getWidth() / columns;
        const auto cellH = juce::jmin (96, body.getHeight() / rows);
        for (int i = 0; i < shown; ++i)
            knobs_[i]->setBounds (body.getX() + (i % columns) * cellW, body.getY() + (i / columns) * cellH, cellW, cellH);
    }

    static constexpr float headerHeight = 42.0f;

private:
    void updateProgramText()
    {
        if (auto* p = plugin())
        {
            const auto text = programLabel (session_, *p);
            if (program_.getButtonText() != text)
                program_.setButtonText (text);
        }
    }

    void makeKnobs (te::Plugin& p)
    {
        knobs_.clear();
        if (auto* s = soundsOf (&p))
            patch_ = s->patch();
        // Usa los mismos nombres en español que la vista simple (brillo · resonancia …)
        const auto smart = smartParameters (p, 32);
        for (auto* param : mainParameters (p, instrument_ ? 6 : 4))
        {
            auto* knob = knobs_.add (new ParamKnob (*param, false));
            for (auto& sp : smart)
                if (sp.param == param && sp.label != parameterName (*param))
                    knob->setDisplayName (sp.label);
            addAndMakeVisible (knob);
        }
    }

    void timerCallback() override
    {
        updateProgramText();
        // Si cambia el sonido nativo, los controles pasan a ser los de ese sonido
        if (auto* p = plugin(); soundsOf (p) != nullptr && soundsOf (p)->patch() != patch_)
        {
            makeKnobs (*p);
            resized();
        }
        // Los plugins detrás de Wine (Serum, etc.) tardan unos segundos en aparecer al abrir la app, así que al crear el mosaico no se sabe si tienen pantalla propia:
        // cuando aparecen se añade el botón 'Pantalla' (antes no se veía hasta volver a elegir y al pulsar el mosaico solo salían parámetros)
        if (! native_.isVisible())
            if (auto* p = plugin(); p != nullptr && hasNativeEditor (*p))
            {
                addAndMakeVisible (native_);
                resized();
            }
    }

    void showProgramMenu()
    {
        if (auto* p = plugin())
            pd::showProgramMenu (session_, *p, program_, [this] (int i)
            {
                if (auto* pl = plugin())
                    session_.setProgram (*pl, i);
                updateProgramText();
            }, [safe = juce::Component::SafePointer<juce::Component> (this), this] { if (safe != nullptr) updateProgramText(); });
    }

    // Mantener pulsado el mosaico (cabecera·zona vacía) abre el menú (quitar, etc.); mantener pulsado y arrastrar lateralmente cambia el orden. Con ratón se arrastra directamente.
    void showTileMenu()
    {
        juce::PopupMenu m;
        m.addItem (juce::String::fromUTF8 ("Abrir"), [this] { if (onOpenEditor) onOpenEditor (pluginId_); });
        m.addItem (power_.getToggleState() ? juce::String::fromUTF8 ("Desactivar (bypass)") : juce::String::fromUTF8 ("Activar"), [this] { power_.triggerClick(); });
        if (! instrument_)
        {
            m.addItem (juce::String::fromUTF8 ("Cambiar por otro efecto (en el mismo lugar)"), [this, id = pluginId_]
            {
                if (onReplace)
                    onReplace (id);
            });
            m.addItem (juce::String::fromUTF8 ("Mover a la izquierda"), [this] { left_.triggerClick(); });
            m.addItem (juce::String::fromUTF8 ("Mover a la derecha"), [this] { right_.triggerClick(); });
            m.addSeparator();
            m.addItem (juce::String::fromUTF8 ("Quitar"), [this] { remove_.triggerClick(); });
        }
        else if (onReplace)
            m.addItem (juce::String::fromUTF8 ("Cambiar por otro instrumento"), [this, id = pluginId_] { onReplace (id); });
        ui::showMenu (m, juce::PopupMenu::Options().withTargetComponent (this).withStandardItemHeight (44));
    }

    void setLifted (bool on)
    {
        lifted_ = on;
        setAlpha (on ? 0.75f : 1.0f);
        if (! on)
            setTransform ({});
        // Mientras está levantado, arrastrar lateralmente no debe desplazar la lista
        if (auto* vp = findParentComponentOfClass<juce::Viewport>())
            vp->setScrollOnDragMode (on ? juce::Viewport::ScrollOnDragMode::never : juce::Viewport::ScrollOnDragMode::nonHover);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        holdFired_ = movedWhileLifted_ = false;
        if (e.mods.isPopupMenu())
        {
            holdFired_ = true;
            showTileMenu();
            return;
        }
        hold_.onFire = [this]
        {
            holdFired_ = true;
            haptics::heavy();
            setLifted (true);
        };
        hold_.startTimer (450);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto dx = e.getDistanceFromDragStartX();
        if (! lifted_)
        {
            if (std::abs (dx) > 8 || std::abs (e.getDistanceFromDragStartY()) > 8)
            {
                hold_.stopTimer();
                // Con ratón se levanta directamente sin mantener pulsado (con dedo hay que mantener para distinguir del desplazamiento)
                if (! e.source.isTouch() && ! instrument_ && std::abs (dx) > 8)
                    setLifted (true);
            }
            if (! lifted_)
                return;
        }
        if (instrument_)
            return;
        movedWhileLifted_ = movedWhileLifted_ || std::abs (dx) > 10;
        setTransform (juce::AffineTransform::translation ((float) dx, 0.0f));
        toFront (false);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        hold_.stopTimer();
        if (lifted_)
        {
            const auto steps = instrument_ ? 0 : juce::roundToInt ((float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth()));
            const auto wasMoved = movedWhileLifted_;
            setLifted (false);
            if (steps != 0)
            {
                haptics::click();
                if (auto* pl = plugin())
                    for (int i = 0; i < std::abs (steps); ++i)
                        session_.movePlugin (*pl, steps > 0 ? 1 : -1);
                if (onChanged)
                    onChanged();
            }
            else if (! wasMoved && holdFired_)
                showTileMenu(); // Se mantuvo pulsado y se soltó en el sitio
            return;
        }
        if (holdFired_)
            return;
        // Pulsar la cabecera del mosaico (nombre) abre la pantalla del plugin
        if (e.mouseWasClicked() && e.getPosition().y < (int) headerHeight + 6 && onOpenNativeEditor != nullptr && onOpenEditor != nullptr)
        {
            if (native_.isVisible())
                onOpenNativeEditor (pluginId_);
            else
                onOpenEditor (pluginId_);
        }
    }

    Session& session_;
    const te::EditItemID trackId_, pluginId_;
    const bool instrument_;
    juce::String name_, source_;
    struct HoldTimer : juce::Timer
    {
        std::function<void()> onFire;
        void timerCallback() override { stopTimer(); if (onFire) onFire(); }
    } hold_;
    bool lifted_ = false, holdFired_ = false, movedWhileLifted_ = false;
public:
    bool lifted() const { return lifted_; }
    /** Para pruebas: como si se hubiera mantenido pulsado */
    void fireHoldForTesting() { hold_.stopTimer(); if (hold_.onFire) hold_.onFire(); }
private:
    juce::OwnedArray<ParamKnob> knobs_;
    const sounds::Patch* patch_ = nullptr;
    IconButton power_ { "Bypass", icons::Kind::power, true };
    IconButton more_ { "More", icons::Kind::more };
    IconButton left_ { "Move left", icons::Kind::left }, right_ { "Move right", icons::Kind::right },
               remove_ { "Remove", icons::Kind::close };
    juce::TextButton edit_ { juce::String::fromUTF8 ("Editar") };
    juce::TextButton native_ { juce::String::fromUTF8 ("Pantalla") };
    juce::TextButton program_;
    bool hasPrograms_ = false;
};

/** Área de Plug-ins: coloca en horizontal los mosaicos de instrumento + efectos de la pista seleccionada y al final '+ Efecto'.
    Al abrir un plugin desde un mosaico, su pantalla aparece dentro de esta área.
    La pista y la reproducción de arriba se siguen usando; al pulsar maximizar se agranda el área inferior. */
class PluginsArea : public juce::Component, public juce::DragAndDropTarget, private Session::Listener, private juce::Timer
{
public:
    /** Cuando los lugares de los plugins son los mismos pero cambia su contenido (instancia · controles) (cuando los plugins puente terminan de aparecer detrás) */
    void refreshTiles() { rebuild(); }
    // Soltar aquí una fila de efecto·instrumento del navegador lo añade a la pista elegida
    std::function<void (const juce::var&)> onRowDropped;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("pulse-row:"); }
    void itemDragEnter (const SourceDetails&) override { dropHover_ = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover_ = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dropHover_ = false;
        repaint();
        if (onRowDropped)
            onRowDropped (d.description);
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (dropHover_)
        {
            g.setColour (theme::primary.withAlpha (0.12f));
            g.fillRect (getLocalBounds());
            g.setColour (theme::primary);
            g.drawRect (getLocalBounds(), 2);
        }
    }
    bool dropHover_ = false;
    explicit PluginsArea (Session& s) : session_ (s)
    {
        setOpaque (true);
        addAndMakeVisible (viewport_);
        viewport_.setViewedComponent (&content_, false);
        viewport_.setScrollBarsShown (false, true);
        viewport_.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::nonHover);
        content_.addAndMakeVisible (add_);
        add_.onClick = [this] { showAddMenu(); };
        session_.addListener (this);
        rebuild();
        startTimerHz (4);
    }

    ~PluginsArea() override
    {
        closeDetail();
        session_.removeListener (this);
    }

    /** Cuando se abre o cierra la pantalla de un plugin (MainComponent ajusta el tamaño del área inferior · forma de dibujar). */
    std::function<void (bool opened)> onDetailChanged;
    /** 'Buscar por uso·nombre' del menú '+ Efecto' (abre la pestaña de efectos del navegador). */
    std::function<void()> onBrowseEffects;
    /** Justo antes de crear una pantalla propia (MainComponent pausa un momento el dibujado OpenGL). */
    std::function<void()> onBeforeNativeEditor;
    /** Botón maximizar. */
    std::function<void()> onToggleMaximize;
    /** Cambiar instrumento: abre la lista de instrumentos del navegador (MainComponent) */
    std::function<void()> onPickInstrument;

    /** Menú de elegir efecto. Si replacing es válido, cambia ese efecto en el mismo lugar (un solo deshacer). */
    void showAddMenu (te::EditItemID replacing = {})
    {
        auto* track = session_.selectedTrack();
        if (track == nullptr)
            return;

        // : submenús por categoría + arriba lo usado recientemente y 'Buscar por uso'
        juce::PopupMenu menu;
        if (replacing.isValid())
            if (auto old = te::findPluginForID (session_.edit(), replacing))
                menu.addSectionHeader (old->getName() + juce::String::fromUTF8 (": Cambiar"));
        // Tras añadir: si se está reemplazando, mover al lugar antiguo y quitar el viejo
        const auto placed = [this, replacing] (te::Plugin* made)
        {
            if (made == nullptr || ! replacing.isValid())
                return;
            auto* t = session_.selectedTrack();
            auto old = te::findPluginForID (session_.edit(), replacing);
            if (t == nullptr || old == nullptr)
                return;
            const auto fx = session_.effectsOf (*t);
            const auto from = fx.indexOf (made), to = fx.indexOf (old.get());
            for (int i = from; i > to && i >= 0; --i)
                session_.movePlugin (*made, -1);
            session_.removePlugin (*old);
        };
        const auto addType = [this, placed, replacing] (const juce::String& type)
        {
            if (auto* t = session_.selectedTrack())
                session_.batch (replacing.isValid() ? "Reemplazar efecto" : "Añadir efecto", [&]
                {
                    if (auto* made = session_.addEffect (*t, type))
                    {
                        settings::noteRecentEffect ("type:" + type);
                        placed (made);
                    }
                });
            rebuild();
        };
        const auto addBuiltIn = [this, placed, replacing] (const juce::String& id)
        {
            if (auto* t = session_.selectedTrack())
                if (auto* b = findBuiltIn (id))
                    session_.batch (replacing.isValid() ? "Reemplazar efecto" : "Añadir efecto", [&]
                    {
                        if (auto* made = session_.addEffectPlugin (*t, describe (*b)))
                        {
                            settings::noteRecentEffect ("builtin:" + id);
                            placed (made);
                        }
                    });
            rebuild();
        };

        if (onBrowseEffects)
            menu.addItem (juce::String::fromUTF8 ("Buscar por uso · nombre…"), [this] { onBrowseEffects(); });

        const auto recent = settings::recentEffects();
        if (! recent.isEmpty())
        {
            menu.addSectionHeader (juce::String::fromUTF8 ("Recientes"));
            for (const auto& key : recent)
            {
                const auto value = key.fromFirstOccurrenceOf (":", false, false);
                if (key.startsWith ("type:"))
                {
                    if (auto* e = findEffect (value))
                        menu.addItem (juce::String (e->name) + "  (" + e->source + ")", [addType, value] { addType (value); });
                }
                else if (auto* b = findBuiltIn (value))
                {
                    menu.addItem (b->name, [addBuiltIn, value] { addBuiltIn (value); });
                }
            }
            menu.addSeparator();
        }

        std::map<juce::String, juce::PopupMenu> byCategory;
        juce::StringArray order;
        for (const auto& e : builtInEffects())
        {
            const auto cat = juce::String::fromUTF8 (e.category);
            order.addIfNotAlreadyThere (cat);
            byCategory[cat].addItem (juce::String (e.name) + "  (" + e.source + ")", [addType, type = juce::String (e.type)] { addType (type); });
        }
        for (const auto& b : builtInPlugins())
        {
            if (b.isInstrument)
                continue;
            const auto cat = b.category.isNotEmpty() ? b.category : juce::String::fromUTF8 ("Otros");
            order.addIfNotAlreadyThere (cat);
            byCategory[cat].addItem (b.name + "  (" + b.licence + ")", [addBuiltIn, id = b.id] { addBuiltIn (id); });
        }
        for (const auto& cat : order)
            menu.addSubMenu (cat, byCategory[cat]);

        ui::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (&add_).withStandardItemHeight (40));
    }

    int numTiles() const { return tiles_.size(); }
    PluginTile* tile (int i) { return tiles_[i]; }
    PluginDetailView* detail() { return detail_.get(); }

    /** Si la pantalla propia del plugin abierto dibuja con OpenGL (esté visible o no). */
    bool hasOpenGLEditor() { return detail_ != nullptr && detail_->editorUsesOpenGL(); }

    /** Si esa pantalla está visible ahora mismo (y no tapada). */
    bool showsOpenGLEditor()
    {
        if (! hasOpenGLEditor() || covered_)
            return false;
        for (juce::Component* c = detail_->nativeHolder(); c != nullptr; c = c->getParentComponent())
            if (! c->isVisible())
                return false;
        return true;
    }

    void setMaximized (bool m)
    {
        maximized_ = m;
        if (detail_ != nullptr)
            detail_->setMaximized (m);
    }

    /** Oculta la pantalla propia cuando otra ventana tapa esta área. */
    void setNativeEditorCovered (bool covered)
    {
        covered_ = covered;
        if (detail_ != nullptr)
            detail_->setBodyHidden (covered);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background);
        if (detail_ == nullptr && session_.selectedTrack() == nullptr)
        {
            g.setColour (theme::textDim);
            g.setFont (theme::font (15.0f));
            g.drawText (juce::String::fromUTF8 ("Elige una pista para ver su instrumento y efectos."), getLocalBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        viewport_.setBounds (getLocalBounds().reduced (8, 8));
        layoutTiles();
        if (detail_ != nullptr)
            detail_->setBounds (getLocalBounds());
    }

    /** Abre la pantalla del plugin dentro de esta área. Si native, pantalla propia del plugin; si no existe o false, lista de parámetros. */
    void openEditor (te::EditItemID trackId, te::EditItemID pluginId, bool native)
    {
        openView (trackId, pluginId, native ? PluginDetailView::View::native : PluginDetailView::View::params);
    }

    /** Abre la pantalla del instrumento de esta pista. Si ya está abierta devuelve false (quien llama la cierra) */
    bool openInstrument (te::AudioTrack& t)
    {
        auto* inst = session_.instrumentOf (t);
        if (inst == nullptr || (detail_ != nullptr && detail_->pluginId() == inst->itemID))
            return false;
        openDefault (t.itemID, inst->itemID);
        return true;
    }

    /** Para pruebas: igual que pulsar el nombre · botón editar del mosaico */
    void openDefaultForTest (te::EditItemID trackId, te::EditItemID pluginId) { openDefault (trackId, pluginId); }

    /** Si es instrumento, 'Simple', si es efecto, parámetros (nombre del mosaico · botón editar). */
    void openDefault (te::EditItemID trackId, te::EditItemID pluginId)
    {
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), trackId));
        auto* p = t != nullptr ? findPlugin (*t, pluginId) : nullptr;
        const auto instrument = p != nullptr && session_.instrumentOf (*t) == p;
        // Los plugins de Windows (Serum, etc.) tienen su propia pantalla que es el plugin: se abre como pantalla propia (si aún está cargando, se cambia cuando aparezca)
        if (p != nullptr && isWindowsPlugin (*p))
        {
            openView (trackId, pluginId, hasNativeEditor (*p) ? PluginDetailView::View::native : PluginDetailView::View::params);
            if (detail_ != nullptr && ! hasNativeEditor (*p))
                detail_->switchToScreenWhenReady();
            return;
        }
        openView (trackId, pluginId, instrument ? PluginDetailView::View::quick : PluginDetailView::View::params);
    }

    /** Apaga y enciende un plugin de Windows · PC. Si la pantalla de ese plugin está abierta, la cierra primero y al volver a aparecer vuelve a la vista que se estaba viendo. */
    void restartBridged (te::Plugin& p)
    {
        const te::Plugin::Ptr keep (&p);
        const auto shown = detail_ != nullptr && detail_->pluginId() == p.itemID;
        const auto trackId = shown ? detail_->trackId() : te::EditItemID();
        const auto wasNative = shown && detail_->isNative();
        if (shown)
            detail_.reset(); // La pantalla propia · de parámetros apunta a la instancia que se va a borrar
        session_.restartBridged (p);
        if (shown)
        {
            openView (trackId, p.itemID, PluginDetailView::View::params);
            if (wasNative && detail_ != nullptr)
                detail_->switchToScreenWhenReady();
        }
    }

    static bool isWindowsPlugin (te::Plugin& p)
    {
        auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
        return ext != nullptr && ext->desc.pluginFormatName == bridge::formatName;
    }

    void openView (te::EditItemID trackId, te::EditItemID pluginId, PluginDetailView::View view)
    {
        const auto native = view == PluginDetailView::View::native;
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), trackId));
        auto* p = t != nullptr ? findPlugin (*t, pluginId) : nullptr;
        if (p == nullptr)
            return;

        if (native)
        {
            // Los plugins detrás del puente PC se muestran en una ventana del lado PC. Los de detrás de Wine (este dispositivo) se dibujan dentro de la app (camino de pantalla propia abajo).
            if (auto* ext = dynamic_cast<te::ExternalPlugin*> (p))
                if (auto* bridged = dynamic_cast<bridge::BridgedInstance*> (ext->getAudioPluginInstance()))
                    if (! bridged->hasEditor() && bridged->showRemoteEditor())
                        return;
        }

        // Hay plugins de los que solo se puede crear una pantalla propia, así que se cierra antes.
        closeDetail (false);

        EditorPtr editor;
        if (native && hasNativeEditor (*p))
        {
            if (onBeforeNativeEditor != nullptr)
                onBeforeNativeEditor();
            editor = createNativeEditor (*p);
        }

        detail_ = std::make_unique<PluginDetailView> (session_, *t, *p, std::move (editor), view);
        detail_->onBack = [this] { closeDetailAsync(); };
        detail_->onToggleMaximize = [this] { if (onToggleMaximize) onToggleMaximize(); };
        detail_->onSwitchView = [this, trackId, pluginId] (PluginDetailView::View v)
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginsArea> (this), trackId, pluginId, v]
                                             { if (safe) safe->openView (trackId, pluginId, v); });
        };
        detail_->setMaximized (maximized_);
        if (auto* holder = detail_->nativeHolder())
            if (const auto last = lastViews_.find (pluginId); last != lastViews_.end())
                holder->restore (last->second);
        addAndMakeVisible (*detail_);
        detail_->setBounds (getLocalBounds());
        detail_->setBodyHidden (covered_);
        viewport_.setVisible (false);

        if (onDetailChanged != nullptr)
            onDetailChanged (true);
    }

    void closeDetail (bool notify = true)
    {
        if (detail_ == nullptr)
            return;

        if (auto* holder = detail_->nativeHolder())
            lastViews_[detail_->pluginId()] = holder->view();
        detail_.reset();
        viewport_.setVisible (true);
        rebuildIfNeeded();
        repaint();

        if (notify && onDetailChanged != nullptr)
            onDetailChanged (false);
    }

private:
    void closeDetailAsync()
    {
        // Retrasa un turno para no borrar desde el callback del botón la pantalla que contiene ese botón
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginsArea> (this)] { if (safe) safe->closeDetail(); });
    }

    void layoutTiles()
    {
        const auto h = juce::jmax (150, viewport_.getHeight() - viewport_.getScrollBarThickness());
        const auto w = tileWidth (h);
        int x = 0;
        for (auto* t : tiles_)
        {
            t->setBounds (x, 0, w, h);
            x += w + 6;
        }
        // Botón pastilla (el gran círculo de antes solo ocupaba espacio)
        add_.setBounds (x + 4, 8, 112, theme::density::pick (48, 40));
        content_.setSize (juce::jmax (viewport_.getWidth(), x + 124), h);
    }

    static int tileWidth (int height) { return juce::jlimit (190, 250, height); }

    void selectionChanged() override { rebuildIfNeeded(); }
    void editReplaced() override
    {
        closeDetail();
        lastViews_.clear();
        dropTiles(); // No dejar controles que apunten a plugins del proyecto antiguo
        rebuildIfNeeded();
    }
    void visibilityChanged() override { rebuildIfNeeded(); }
    void dropTiles()
    {
        tiles_.clear();
        shownIds_.clear();
    }

    void timerCallback() override
    {
        // Si el plugin de la pantalla abierta se borró (deshacer, etc.) o se eligió otra pista, volver a la lista
        if (detail_ != nullptr)
        {
            auto* sel = session_.selectedTrack();
            if (! detail_->pluginStillExists() || sel == nullptr || sel->itemID != detail_->trackId())
                closeDetail();
        }
        rebuildIfNeeded();
    }

    juce::Array<te::EditItemID> currentIds() const
    {
        juce::Array<te::EditItemID> ids;
        if (auto* t = session_.selectedTrack())
        {
            ids.add (t->itemID);
            if (auto* inst = session_.instrumentOf (*t))
                ids.add (inst->itemID);
            for (auto* p : session_.effectsOf (*t))
                ids.add (p->itemID);
        }
        return ids;
    }

    void rebuildIfNeeded()
    {
        if (detail_ != nullptr)
        {
            auto* sel = session_.selectedTrack();
            if (sel == nullptr || sel->itemID != detail_->trackId())
                closeDetail();
        }

        if (currentIds() == shownIds_)
            return;
        // Mientras no está visible no se crea (antes cada vez que se elegía una pista el panel oculto recreaba todos los controles). Se crea al hacerse visible
        if (ui::isVisibleInTree (*this))
            rebuild();
        else
            dropTiles();
    }

    void rebuild()
    {
    PD_PERF ("plugins.rebuild");
        tiles_.clear();
        shownIds_ = currentIds();

        if (auto* t = session_.selectedTrack())
        {
            const auto addTile = [&] (te::Plugin& p, bool instrument)
            {
                auto* tile = tiles_.add (new PluginTile (session_, *t, p, instrument));
                tile->onChanged = [this] { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginsArea> (this)]
                                                                            { if (safe) safe->rebuild(); }); };
                tile->onOpenEditor = [this, trackId = t->itemID] (te::EditItemID id) { openDefault (trackId, id); };
                tile->onOpenNativeEditor = [this, trackId = t->itemID] (te::EditItemID id) { openEditor (trackId, id, true); };
                tile->onReplace = [this, instrument] (te::EditItemID id)
                {
                    if (instrument)
                    {
                        if (onPickInstrument)
                            onPickInstrument();
                    }
                    else
                        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginsArea> (this), id] { if (safe) safe->showAddMenu (id); });
                };
                content_.addAndMakeVisible (tile);
            };

            if (auto* inst = session_.instrumentOf (*t))
                addTile (*inst, true);
            for (auto* p : session_.effectsOf (*t))
                addTile (*p, false);
        }

        add_.setVisible (session_.selectedTrack() != nullptr);
        layoutTiles();
        repaint();
    }

    Session& session_;
    juce::Viewport viewport_;
    juce::Component content_;
    juce::OwnedArray<PluginTile> tiles_;
    juce::TextButton add_ { juce::String::fromUTF8 ("+ Efecto") };
    juce::Array<te::EditItemID> shownIds_;
    std::unique_ptr<PluginDetailView> detail_;
    std::map<te::EditItemID, EmbeddedEditorHolder::View> lastViews_; // Última vista a la que se volvía al ampliar cada plugin
    bool maximized_ = false, covered_ = false;
};

} // namespace pd
