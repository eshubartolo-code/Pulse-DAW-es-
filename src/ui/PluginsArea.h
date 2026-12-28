#pragma once

#include "../engine/PerfLog.h"
#include "../engine/TrackSets.h"
#include "PluginDetailView.h"
#include "SetMenu.h"

namespace pd
{

/** Una casilla de plugin: nombre · encender/apagar · algunos knobs · orden · quitar · edición completa. */
class PluginTile : public juce::Component, private juce::Timer
{
public:
    PluginTile (Session & s, te::AudioTrack & track, te::Plugin & p, bool isInstrument)
        : session_ (s), trackId_ (track.itemID), pluginId_ (p.itemID), instrument_ (isInstrument)
    {
        name_ = p.getName();
        if (const auto info = findEffect (p.getPluginType()))
            source_ = info->source;
        else if (dynamic_cast<te::FourOscPlugin*> ( &p) != nullptr)
            source_ = "Tracktion 4OSC";
        else if (auto id = builtInIdOf (p); id.isNotEmpty())
            source_ = findBuiltIn (id)->manufacturer;
        else if (auto* ext = dynamic_cast<te::ExternalPlugin*> ( &p))
            source_ = (ext->desc.pluginFormatName == bridge::formatName ? juce::String::fromUTF8 ("Puente VST3") : ext->desc.pluginFormatName)
                      + juce::String::fromUTF8 (" ·  ") + ext->desc.manufacturerName;

        // El botón de preset siempre está presente (guardar·importar·exportar·programas propios)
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

        // Reemplazar · mover · quitar juntos (para que se vean sin necesidad de pulsación larga)
        addAndMakeVisible (more_);
        more_.setTitle (instrument_ ? juce::String::fromUTF8 ("Menú de instrumento - Cambiar") : juce::String::fromUTF8 ("Menú de efecto - Cambiar · Mover · Quitar"));
        more_.onClick = [this] { haptics::tick(); showTileMenu(); };
    }

    std::function<void()> onChanged;
    /** Cambiar: los efectos se reemplazan por otro efecto en la misma posición, los instrumentos por la lista de instrumentos del navegador */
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

        // Casilla: panel oscuro + encabezado, una banda de color delgada arriba (color de pista para instrumentos, gris si está apagado)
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

        if (isLow())
            return;

        g.setColour (theme::textDim);
        g.setFont (theme::small (10.5f));
        g.drawText (juce::String::fromUTF8 (instrument_ ? "Instrumento · " : "Efecto · ") + source_,
                    card.toNearestInt().withTop ((int) card.getY() + (int) headerHeight + 4).withHeight (14).reduced (10, 0),
                    juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto card = getLocalBounds().reduced (2).withTrimmedRight (5).withTrimmedBottom (5);
        power_.setBounds (card.getRight() - 42, card.getY() + 4, 38, (int) headerHeight - 6);
        more_.setBounds (power_.getX() - 40, card.getY() + 4, 38, (int) headerHeight - 6);

        auto body = card.withTrimmedTop ((int) headerHeight + (isLow() ? 2 : 20)).reduced (8, isLow() ? 1 : 4);
        auto footer = body.removeFromBottom (isLow() ? 36 : 40);

        edit_.setBounds (footer.removeFromRight (native_.isVisible() ? 52 : 64));
        if (native_.isVisible())
        {
            footer.removeFromRight (4);
            native_.setBounds (footer.removeFromRight (52));
        }

        if (! instrument_)
        {
            // Si no hay espacio, ocultar los botones en vez de mostrarlos pulsados: mover y quitar también están en el ⋯ de arriba
            const auto movable = footer.getWidth() >= 36 + 3 + 36;
            left_.setVisible (movable);
            right_.setVisible (movable);
            if (movable)
            {
                left_.setBounds (footer.removeFromLeft (36));
                footer.removeFromLeft (3);
                right_.setBounds (footer.removeFromLeft (36));
            }
            const auto removable = movable && footer.getWidth() >= 3 + 36;
            remove_.setVisible (removable);
            if (removable)
            {
                // Separar quitar de mover (para evitar pulsaciones accidentales). Se puede recuperar inmediatamente con "Deshacer" del aviso
                footer.removeFromLeft (juce::jmin (14, juce::jmax (3, footer.getWidth() - 36 - 64)));
                remove_.setBounds (footer.removeFromLeft (36));
            }
        }

        // Si tiene programas propios, una línea ancha con el nombre; si no, un pequeño botón "Preset" en el espacio libre de abajo (para no reducir el espacio de los knobs)
        if (hasPrograms_ || footer.getWidth() < 64)
        {
            body.removeFromBottom (isLow() ? 2 : 0);
            auto row = body.removeFromBottom (isLow() ? 34 : 38);
            body.removeFromBottom (4);
            program_.setBounds (row);
        }
        else
        {
            footer.removeFromRight (4);
            footer.removeFromLeft (4);
            program_.setBounds (footer.removeFromRight (juce::jmin (96, footer.getWidth())));
        }

        // En casillas pequeñas, los knobs se reducen a puntos: si una casilla baja de 64px, aumentar las columnas; si aún así no cabe, solo los primeros knobs.
        // Si no cabe ni una línea, ocultar los knobs (los botones están en 'Pantalla' · 'Editar')
        constexpr int minCell = 64;
        const auto maxRows = body.getHeight() < 54 ? 0 : juce::jmax (1, body.getHeight() / minCell);
        const auto columns = juce::jlimit (2, 3, (knobs_.size() + maxRows - 1) / juce::jmax (1, maxRows));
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
    /** Casilla más pequeña: solo encabezado · preset · botones de abajo (cuando el teléfono pequeño está en horizontal). Por encima de esto también se muestran el creador y el asa */
    static constexpr int lowest = 127;
    bool isLow() const { return getHeight() < 150; }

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

        // Usar los mismos nombres en coreano que en la vista simple (brillo · reverberación …)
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

        // Si se cambia el sonido original, los knobs también reflejan ese sonido
        if (auto* p = plugin(); soundsOf (p) != nullptr && soundsOf (p)->patch() != patch_)
        {
            makeKnobs (*p);
            resized();
        }

        // Los plugins a través de Wine (Serum, etc.) tardan unos segundos en aparecer tras abrir la app, así que al crear la casilla no se sabe si tienen pantalla propia:
        // cuando aparezcan, añadir el botón 'Pantalla' (antes no se mostraba hasta volver a elegir, así que al pulsar la casilla solo salían los parámetros)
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

    // Pulsación larga en la casilla (encabezado · espacio vacío) abre el menú (quitar, etc.), pulsación larga y arrastrar lateralmente cambia el orden. Con ratón se puede arrastrar directamente.
    void showTileMenu()
    {
        juce::PopupMenu m;
        m.addItem (juce::String::fromUTF8 ("Abrir"), [this] { if (onOpenEditor) onOpenEditor (pluginId_); });
        m.addItem (power_.getToggleState() ? juce::String::fromUTF8 ("Apagar (bypass)") : juce::String::fromUTF8 ("Encender"), [this] { power_.triggerClick(); });
        if (! instrument_)
        {
            m.addItem (juce::String::fromUTF8 ("Cambiar por otro efecto (en la misma posición)"), [this, id = pluginId_]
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

        // Mientras está levantado, empujar lateralmente no debe desplazar la lista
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
                // Con ratón se levanta directamente sin pulsación larga (con el dedo hay que mantener pulsado para distinguirlo del desplazamiento)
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
                showTileMenu(); // Pulsación larga y soltar sin mover
            return;
        }

        if (holdFired_)
            return;

        // Un toque en el encabezado (nombre) abre la pantalla del plugin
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
    /** Para pruebas: simular una pulsación larga */
    void fireHoldForTesting() { hold_.stopTimer(); if (hold_.onFire) hold_.onFire(); }

private:
    juce::OwnedArray<ParamKnob> knobs_;
    const sounds::Patch patch_ = nullptr;

    IconButton power_ { "Bypass", icons::Kind::power, true };
    IconButton more_ { "More", icons::Kind::more };
    IconButton left_ { "Move left", icons::Kind::left }, right_ { "Move right", icons::Kind::right },
               remove_ { "Remove", icons::Kind::close };

    juce::TextButton edit_ { juce::String::fromUTF8 ("Editar") };
    juce::TextButton native_ { juce::String::fromUTF8 ("Pantalla") };
    juce::TextButton program_;
    bool hasPrograms_ = false;
};

/** Área de plugins: muestra en horizontal el instrumento + las casillas de efectos de la pista seleccionada, y al final 'Añadir efecto'.
Al abrir un plugin desde una casilla, su pantalla se acopla dentro de esta área.
Los controles de pista y reproducción siguen funcionando; al pulsar 'Vista ampliada', el área inferior crece. */
class PluginsArea : public juce::Component, public juce::DragAndDropTarget, private Session::Listener, private juce::Timer
{
public:
    /** Cuando la posición del plugin sigue igual pero su contenido (instancia · knobs) cambia (por ejemplo, cuando el plugin puenteado termina de cargar) */
    void refreshTiles() { rebuild(); }

    // Al soltar aquí una fila de efectos/instrumentos del navegador, se añade a la pista seleccionada
    std::function<void (const juce::var &)> onRowDropped;

    bool isInterestedInDragSource (const SourceDetails & d) override { return d.description.toString().startsWith ("pulse-row:"); }
    void itemDragEnter (const SourceDetails &) override { dropHover_ = true; repaint(); }
    void itemDragExit (const SourceDetails &) override { dropHover_ = false; repaint(); }
    void itemDropped (const SourceDetails & d) override
    {
        dropHover_ = false;
        repaint();
        if (onRowDropped)
            onRowDropped (d.description);
    }

    void paintOverChildren (juce::Graphics & g) override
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

    explicit PluginsArea (Session & s) : session_ (s)
    {
        setOpaque (true);

        addAndMakeVisible (viewport_);
        viewport_.setViewedComponent (&content_, false);
        viewport_.setScrollBarsShown (false, true);
        viewport_.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::nonHover);

        content_.addAndMakeVisible (add_);
        add_.onClick = [this] { showAddMenu(); };

        content_.addAndMakeVisible (sets_);
        ui::style (sets_, ui::Variant::secondary);
        sets_.setTooltip (juce::String::fromUTF8 ("Al elegir un uso, se configuran a la vez varios efectos y reverberación (voz · bombo · guitarra acústica …)"));
        sets_.onClick = [this] { showSets(); };

        session_.addListener (this);
        rebuild();
        startTimerHz (4);
    }

    ~PluginsArea() override
    {
        closeDetail();
        session_.removeListener (this);
    }

    /** Al abrir o cerrar la pantalla del plugin (MainComponent ajusta el tamaño del área inferior y el modo de dibujo). */
    std::function<void (bool opened)> onDetailChanged;
    /** Menú de '+ Efecto' → 'Buscar por uso · nombre' (abre la pestaña de efectos del navegador). */
    std::function<void()> onBrowseEffects;
    /** Justo antes de crear la pantalla propia (MainComponent deja temporalmente el dibujo por OpenGL). */
    std::function<void()> onBeforeNativeEditor;
    /** Botón de vista ampliada. */
    std::function<void()> onToggleMaximize;
    /** Cambiar instrumento: abre la lista de instrumentos del navegador (MainComponent) */
    std::function<void()> onPickInstrument;

    /** Menú para elegir efecto. Si hay 'replacing', reemplaza ese efecto en la misma posición (con un solo deshacer). */
    void showAddMenu (te::EditItemID replacing = {})
    {
        auto* track = session_.selectedTrack();
        if (track == nullptr)
            return;

        // TODO: submenús por categoría + arriba los recientes y 'Buscar por uso'
        juce::PopupMenu menu;
        if (replacing.isValid())
            if (auto old = te::findPluginForID (session_.edit(), replacing))
                menu.addSectionHeader (old->getName() + juce::String::fromUTF8 (" Cambiar"));

        // Después de insertar: si estamos reemplazando, mover a la posición antigua y quitar el anterior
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
                session_.batch (replacing.isValid() ? "Replace effect" : "Add effect", [&]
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
                    session_.batch (replacing.isValid() ? "Replace effect" : "Add effect", [&]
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
        menu.addSectionHeader (juce::String::fromUTF8 ("Efectos de Pulse"));
        for (const auto* b : ourEffects())
            menu.addItem (b->name + juce::String::fromUTF8 (" · ") + b->description.upToFirstOccurrenceOf (juce::String::fromUTF8 (" · "), false, false), [addBuiltIn, id = b->id] { addBuiltIn (id); });

        menu.addSectionHeader (juce::String::fromUTF8 ("Más efectos"));
        juce::StringArray order;
        for (const auto& e : builtInEffects())
        {
            const auto cat = juce::String::fromUTF8 (e.category);
            order.addIfNotAlreadyThere (cat);
            byCategory[cat].addItem (juce::String (e.name), [addType, type = juce::String (e.type)] { addType (type); });
        }
        for (const auto& b : builtInPlugins())
        {
            if (b.isInstrument || b.ours())
                continue;
            const auto cat = b.category.isNotEmpty() ? b.category : juce::String::fromUTF8 ("Otros");
            order.addIfNotAlreadyThere (cat);
            byCategory[cat].addItem (b.name, [addBuiltIn, id = b.id] { addBuiltIn (id); });
        }
        for (const auto& cat : order)
            menu.addSubMenu (cat, byCategory[cat]);

        ui::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (&add_).withStandardItemHeight (40));
    }

    /** Set: al elegir un uso, se cambian todos los efectos de una vez */
    void showSets()
    {
        juce::PopupMenu menu;
        fillSetMenu (menu, [this] (const sets::Set& s) { applySet (s); });
        ui::showMenu (menu, juce::PopupMenu::Options().withTargetComponent (&sets_).withStandardItemHeight (44));
    }

    void applySet (const sets::Set& s)
    {
        auto* t = session_.selectedTrack();
        if (t == nullptr)
            return;
        closeDetail();
        const auto had = ! session_.effectsOf (*t).isEmpty();
        sets::apply (session_, *t, s);
        rebuild();
        if (session_.onRemoved) // Aviso con 'Deshacer'
            session_.onRemoved (juce::String::fromUTF8 ("'") + juce::String::fromUTF8 (s.name) + juce::String::fromUTF8 (had ? "' aplicado" : "' añadido"));
    }

    juce::TextButton& setsButton() { return sets_; }
    int numTiles() const { return tiles_.size(); }
    PluginTile* tile (int i) { return tiles_[i]; }
    PluginDetailView* detail() const { return detail_.get(); }

    /** Si la pantalla propia del plugin acoplado dibuja con OpenGL (sea visible o no). */
    bool hasOpenGLEditor() { return detail_ != nullptr && detail_->editorUsesOpenGL(); }
    /** Si esa pantalla es visible ahora (ni está cubierta). */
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

    /** Cuando otra ventana cubre esta área, ocultar la pantalla propia. */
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
            g.drawText (juce::String::fromUTF8 ("Al elegir una pista, aquí se muestran los instrumentos y efectos."), getLocalBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        viewport_.setBounds (getLocalBounds().reduced (8, 8));
        layoutTiles();
        if (detail_ != nullptr)
            detail_->setBounds (getLocalBounds());
    }

    /** Abre la pantalla del plugin dentro de esta área. Si es native, la pantalla propia del plugin; si no existe o es false, la lista de parámetros. */
    void openEditor (te::EditItemID trackId, te::EditItemID pluginId, bool native)
    {
        openView (trackId, pluginId, native ? PluginDetailView::View::native : PluginDetailView::View::params);
    }

    /** Abre la pantalla del instrumento de esta pista. Si ya está abierta, devuelve false (quien llama debe cerrarla) */
    bool openInstrument (te::AudioTrack& t)
    {
        auto* inst = session_.instrumentOf (t);
        if (inst == nullptr || (detail_ != nullptr && detail_->pluginId() == inst->itemID))
            return false;
        openDefault (t.itemID, inst->itemID);
        return true;
    }

    /** Para pruebas: equivalente a pulsar el nombre · el botón editar de una casilla */
    void openDefaultForTest (te::EditItemID trackId, te::EditItemID pluginId) { openDefault (trackId, pluginId); }

    /** Si es instrumento, abre en modo 'Simplificado'; si es efecto, en parámetros (nombre de casilla · botón editar). */
    void openDefault (te::EditItemID trackId, te::EditItemID pluginId)
    {
        auto* t = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), trackId));
        auto* p = t != nullptr ? findPlugin (*t, pluginId) : nullptr;
        const auto instrument = p != nullptr && session_.instrumentOf (*t) == p;

        // Los plugins de Windows (Serum, etc.) tienen su propia pantalla como pantalla del plugin: abrir en modo nativo (si aún está cargando, cambiar cuando esté listo)
        if (p != nullptr && isWindowsPlugin (*p))
        {
            openView (trackId, pluginId, hasNativeEditor (*p) ? PluginDetailView::View::native : PluginDetailView::View::params);
            if (detail_ != nullptr && ! hasNativeEditor (*p))
                detail_->switchToScreenWhenReady();
            return;
        }

        openView (trackId, pluginId, instrument ? PluginDetailView::View::quick : PluginDetailView::View::params);
    }

    /** Reinicia un plugin de Windows · PC. Si su pantalla está abierta, primero se cierra; cuando vuelva a cargar, se restaura la vista anterior. */
    void restartBridged (te::Plugin& p)
    {
        const te::Plugin::Ptr keep (&p);
        const auto shown = detail_ != nullptr && detail_->pluginId() == p.itemID;
        const auto trackId = shown ? detail_->trackId() : te::EditItemID();
        const auto wasNative = shown && detail_->isNative();
        if (shown)
            detail_.reset(); // La pantalla propia · la de parámetros apuntan a una instancia que será destruida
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
            // Los plugins a través del puente de PC se muestran en la ventana del PC. Los que están a través de Wine (en este dispositivo) se dibujan dentro de la app (ver abajo pantalla propia).
            if (auto* ext = dynamic_cast<te::ExternalPlugin*> (p))
                if (auto* bridged = dynamic_cast<bridge::BridgedInstance*> (ext->getAudioPluginInstance()))
                    if (! bridged->hasEditor() && bridged->showRemoteEditor())
                        return;
        }

        // Algunos plugins solo pueden tener una pantalla propia, así que primero cerramos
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
        // Retrasar un ciclo para no destruir la pantalla que contiene el botón desde dentro de su callback
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginsArea> (this)] { if (safe) safe->closeDetail(); });
    }

    void layoutTiles()
    {
        const auto h = juce::jmax (PluginTile::lowest, viewport_.getHeight() - viewport_.getScrollBarThickness());
        const auto w = tileWidth (h);
        int x = 0;
        for (auto* t : tiles_)
        {
            t->setBounds (x, 0, w, h);
            x += w + 6;
        }

        // Botón tipo pastilla (el círculo grande anterior solo ocupaba espacio)
        add_.setBounds (x + 4, 8, 112, theme::density::pick (48, 40));
        sets_.setBounds (add_.getBounds().translated (0, add_.getHeight() + 8));
        if (sets_.getBottom() > h) // Pantalla baja: al lado
            sets_.setBounds (add_.getBounds().translated (add_.getWidth() + 8, 0));

        content_.setSize (juce::jmax (viewport_.getWidth(), sets_.getRight() + 8), h);
    }

    static int tileWidth (int height) { return juce::jlimit (190, 250, height); }

    void selectionChanged() override { rebuildIfNeeded(); }
    void editReplaced() override
    {
        closeDetail();
        lastViews_.clear();
        dropTiles(); // No dejar agarres apuntando a plugins del proyecto anterior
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
        // Si el plugin de la pantalla abierta se ha eliminado (deshacer, etc.) o se ha seleccionado otra pista, volver a la lista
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

        // No crear mientras no sea visible (antes, al elegir pista, el panel oculto recreaba todos los agarres). Se crean al hacerse visible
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
        sets_.setVisible (add_.isVisible());
        layoutTiles();
        repaint();
    }

    Session& session_;
    juce::Viewport viewport_;
    juce::Component content_;
    juce::OwnedArray<PluginTile> tiles_;
    juce::TextButton add_ { juce::String::fromUTF8 ("+ Efecto") }, sets_ { juce::String::fromUTF8 ("Set") };
    juce::Array<te::EditItemID> shownIds_;
    std::unique_ptr<PluginDetailView> detail_;
    std::map<te::EditItemID, EmbeddedEditorHolder::View> lastViews_; // Última posición de cada plugin cuando se amplió
    bool maximized_ = false, covered_ = false;
};

} // namespace pd
