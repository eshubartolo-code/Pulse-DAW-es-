#pragma once

#include "PluginControls.h"
#include "ScreenTools.h"
#include "PulseScreens.h"
#include "SoundsView.h"

namespace pd
{

/** Pantalla de plugin acoplada dentro del área de plugins.
Barra superior: Atrás · Nombre · Preset (◀ nombre ▶) · Encender/Apagar · Pantalla propia/Parámetros · Ampliar */
class PluginDetailView : public juce::Component, private juce::Timer
{
public:
    /* Vista: Rápida (knobs principales del instrumento · preset · teclado) / Pantalla (pantalla propia del plugin) / Parámetros (lista completa). */
    enum class View { quick = 0, native = 1, params = 2 };

    PluginDetailView (Session& s, te::AudioTrack& track, te::Plugin& plugin, EditorPtr nativeEditor, View requested = View::params)
        : session_ (s), plugin_ (&plugin), trackId_ (track.itemID), colour_ (track.getColour()), name_ (plugin.getName())
    {
        setOpaque (true);

        // Para que la escritura de automatización sepa que se está agarrando y soltando un knob en esta pantalla de plugin (incluyendo GUI propia)
        session_.watchPluginGestures (plugin);

        native_ = nativeEditor != nullptr;

        // 4OSC sin pantalla propia y nuestros instrumentos · efectos usan la pantalla dibujada por Pulse como 'Pantalla'
        const auto pulseScreen = hasPulseScreen (plugin);
        canShowNative_ = pulseScreen || hasNativeEditor (plugin); // También plugins a través de Wine (pantalla dibujada dentro de la app)
        isInstrument_ = s.instrumentOf (track) == &plugin;
        pulseScreen_ = ! native_ && pulseScreen && requested == View::native;
        view_ = native_ || pulseScreen_ ? View::native : (requested == View::quick && isInstrument_ ? View::quick : View::params);

        if (native_)
            body_ = std::make_unique<EmbeddedEditorHolder> (std::move (nativeEditor));
        else if (pulseScreen_)
            body_ = makePulseScreen (s, plugin);
        else if (view_ == View::quick && soundsOf (&plugin) != nullptr)
            body_ = std::make_unique<SoundsView> (s, plugin);
        else if (view_ == View::quick)
            body_ = std::make_unique<QuickView> (s, plugin);
        else
            body_ = std::make_unique<GenericParameterView> (plugin);

        addAndMakeVisible (*body_);

        addAndMakeVisible (back_);
        back_.setTooltip (juce::String::fromUTF8 ("Volver a la lista de plugins"));
        back_.onClick = [this] { if (onBack) onBack(); };

        addAndMakeVisible (power_);
        power_.setClickingTogglesState (true);
        power_.setToggleState (plugin.isEnabled(), juce::dontSendNotification);
        power_.onClick = [this] { session_.setPluginEnabled (*plugin_, power_.getToggleState()); repaint(); };

        // El botón de preset siempre está presente (guardar · importar · exportar). Si el plugin tiene programas propios, también ◀ ▶.
        addAndMakeVisible (program_);
        program_.onClick = [this]
        {
            showProgramMenu (session_, *plugin_, program_, [this] (int i) { session_.setProgram (*plugin_, i); updateProgram(); },
                             [safe = juce::Component::SafePointer<PluginDetailView> (this)] { if (safe != nullptr) safe->updateProgram(); });
        };
        updateProgram();

        hasPrograms_ = ! session_.programNames (plugin).isEmpty();
        if (hasPrograms_)
        {
            for (auto* b : { (juce::Component*) &prev_, (juce::Component*) &next_ })
                addAndMakeVisible (b);
            prev_.onClick = [this] { stepProgram (-1); };
            next_.onClick = [this] { stepProgram (1); };
            updateProgram();
        }

        // Cambio de vista: solo las disponibles como segmentos
        if (isInstrument_)
            views_.add (View::quick);
        if (canShowNative_)
            views_.add (View::native);
        views_.add (View::params);

        if (views_.size() > 1)
        {
            juce::StringArray names;
            for (auto v : views_)
                names.add (v == View::quick ? juce::String::fromUTF8 ("Rápido") : v == View::native ? juce::String::fromUTF8 ("Pantalla")
                                                                                                      : juce::String::fromUTF8 ("Parámetros"));
            mode_ = std::make_unique<ui::Segmented> (names);
            mode_->setSelected (views_.indexOf (view_));
            mode_->onChange = [this] (int i) { if (onSwitchView) onSwitchView (views_[i]); };
            addAndMakeVisible (*mode_);
        }

        // Debajo de la vista propia del instrumento · parámetros: escuchar en bucle y capturar notas con el teclado (la vista rápida ya tiene teclado)
        if (isInstrument_ && view_ != View::quick)
        {
            audition_ = std::make_unique<AuditionBar> (s);
            audition_->onHeightChanged = [this] { resized(); };
            addAndMakeVisible (*audition_);
        }

        // Sidechain: solo plugins que pueden recibirlo (compresores, etc.). Mover este plugin con el sonido de la pista seleccionada
        if (session_.canSidechain (*plugin_))
        {
            ui::style (sidechain_, ui::Variant::secondary);
            sidechain_.setTooltip (juce::String::fromUTF8 ("Sidechain — Mover este plugin con el sonido de otra pista (como el kick)"));
            sidechain_.onClick = [this] { showSidechainMenu(); };
            addAndMakeVisible (sidechain_);
            refreshSidechain();
        }

        if (auto* holder = nativeHolder())
        {
            tools_ = std::make_unique<ScreenTools> (*holder, session_);
            addAndMakeVisible (*tools_);
        }

        addAndMakeVisible (maximize_);
        maximize_.setTooltip (juce::String::fromUTF8 ("Vista ampliada"));
        maximize_.onClick = [this] { if (onToggleMaximize) onToggleMaximize(); };

        startTimerHz (4);
    }

    ~PluginDetailView() override
    {
        tools_.reset();
        body_.reset(); // La pantalla propia se destruye antes que el plugin
        session_.unwatchPluginGestures (*plugin_);
    }

    std::function<void()> onBack, onToggleMaximize;
    std::function<void (View)> onSwitchView;

    View view() const { return view_; }
    ui::Segmented* viewControl() { return mode_.get(); }
    QuickView* quickView() { return dynamic_cast<QuickView*> (body_.get()); }
    SoundsView* soundsView() { return dynamic_cast<SoundsView*> (body_.get()); }

    te::EditItemID pluginId() const { return plugin_->itemID; }
    te::EditItemID trackId() const { return trackId_; }
    te::Plugin& plugin() { return *plugin_; }
    bool isNative() const { return native_; }

    /** Pantalla del plugin (pantalla propia o pantalla de sinte dibujada por Pulse): abrir en grande. */
    bool isOwnScreen() const { return native_ || pulseScreen_; }

    FourOscScreen* fourOscScreen() { return dynamic_cast<FourOscScreen*> (body_.get()); }
    WaveScreen* waveScreen() { return dynamic_cast<WaveScreen*> (body_.get()); }
    ReverbScreen* reverbScreen() { return dynamic_cast<ReverbScreen*> (body_.get()); }
    TuneScreen* tuneScreen() { return dynamic_cast<TuneScreen*> (body_.get()); }
    VoiceScreen* voiceScreen() { return dynamic_cast<VoiceScreen*> (body_.get()); }
    GraphScreen* graphScreen() { return dynamic_cast<GraphScreen*> (body_.get()); }

    bool pluginStillExists() const { return plugin_->getOwnerTrack() != nullptr; }
    EmbeddedEditorHolder* nativeHolder() { return native_ ? static_cast<EmbeddedEditorHolder*> (body_.get()) : nullptr; }

    /** Si la pantalla propia dibuja en una Surface separada de la pantalla de la app (plugins OpenGL · pantalla de plugins Windows).
        OpenGL pierde el contexto si se oculta, así que se recuerda lo visto una vez, y justo después de abrir (antes de que se conecte el contexto) también se considera así. */
    bool editorUsesOpenGL()
    {
        auto* holder = nativeHolder();
        if (holder == nullptr)
            return false;
        if (holder->editor().getProperties().contains (winscreen::nativeSurface))
            return true;
        if (! usesGL_ && usesOwnOpenGL (holder->editor()))
            usesGL_ = true;
        return usesGL_ || juce::Time::getMillisecondCounter() - createdAt_ < 800;
    }

    /** Plugin Windows aún cargando: cuando aparezca la pantalla propia, cambiar a esa vista. */
    void switchToScreenWhenReady() { screenWhenReady_ = true; }

    GenericParameterView* parameterView() { return view_ == View::params ? static_cast<GenericParameterView*> (body_.get()) : nullptr; }

    juce::Button& programButton() { return program_; }
    juce::Button& maximizeButton() { return maximize_; }

    /** Barra de herramientas al lado de la pantalla propia (manejar · mover · ampliar · reducir). nullptr si la pantalla no se puede ampliar. */
    ScreenTools* screenTools() { return tools_ != nullptr && tools_->isVisible() ? tools_.get() : nullptr; }

    juce::Button& backButton() { return back_; }

    void setMaximized (bool m)
    {
        maximize_.setIcon (m ? icons::Kind::collapse : icons::Kind::expand);
        maximize_.setTooltip (m ? juce::String::fromUTF8 ("Tamaño original") : juce::String::fromUTF8 ("Vista ampliada"));
    }

    /** Si está usando toda la ventana solo (MainComponent::soloPlugin). */
    void setAlone (bool alone)
    {
        if (std::exchange (alone_, alone) != alone && tools_ != nullptr)
            tools_->setPlayShown (alone);
    }

    /** Cuando otra ventana cubre esta, ocultar la pantalla propia (las pantallas OpenGL se ven a través de lo dibujado encima). */
    void setBodyHidden (bool hidden)
    {
        if (body_ != nullptr)
            body_->setVisible (! hidden);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background);
        auto header = getLocalBounds().removeFromTop (narrow() ? 2 * headerHeight - 6 : headerHeight);
        paintMenuBarLike (g, header);
        g.setColour (colour_);
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) nameArea_.getX(), (float) nameArea_.getCentreY() - 5.0f, 10.0f, 10.0f), 3.0f);
        g.setColour (plugin_->isEnabled() ? theme::text : theme::textDim);
        g.setFont (theme::font (16.0f, true));
        g.drawFittedText (name_, nameArea_.withTrimmedLeft (18), juce::Justification::centredLeft, 1, 0.75f);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto header = r.removeFromTop (headerHeight).reduced (6, 5);
        const auto button = header.getHeight();

        back_.setBounds (header.removeFromLeft (button + 8));
        header.removeFromLeft (6);

        maximize_.setBounds (header.removeFromRight (button + 4));
        header.removeFromRight (6);

        power_.setBounds (header.removeFromRight (button + 4));
        header.removeFromRight (6);

        const auto first = header;

        if (narrow()) // Teléfono en vertical: nombre · encendido arriba, preset · vista abajo
            header = r.removeFromTop (headerHeight - 6).reduced (8, 2);

        if (mode_ != nullptr)
        {
            mode_->setBounds (header.removeFromRight ((getWidth() < 760 ? 62 : 80) * views_.size()).reduced (0, 2));
            header.removeFromRight (8);
        }

        if (sidechain_.isVisible())
        {
            sidechain_.setBounds (header.removeFromRight (juce::jlimit (90, 170, header.getWidth() / 4)).reduced (0, 2));
            header.removeFromRight (8);
        }

        {
            // Si es estrecho, reducir el espacio del nombre y dar más al preset. Si aún así no cabe, quitar ◀ ▶, y si no hay sitio ni para el nombre, ocultar todo (si solo quedan ◀ ▶ no se sabe qué se está cambiando)
            const auto shown = header.getWidth() >= 70;
            const auto arrows = hasPrograms_ && header.getWidth() >= 2 * (button + 4) + 64;
            program_.setVisible (shown);
            prev_.setVisible (arrows);
            next_.setVisible (arrows);
            if (shown)
            {
                const auto programWidth = narrow() ? header.getWidth() : juce::jlimit (150, 380, header.getWidth() - juce::jmin (220, header.getWidth() / 3));
                auto programArea = header.removeFromRight (programWidth);
                if (arrows)
                {
                    next_.setBounds (programArea.removeFromRight (button));
                    programArea.removeFromRight (4);
                    prev_.setBounds (programArea.removeFromLeft (button));
                    programArea.removeFromLeft (4);
                }
                program_.setBounds (programArea);
                header.removeFromRight (8);
            }
        }

        nameArea_ = narrow() ? first : header;

        if (audition_ != nullptr)
        {
            audition_->setForcedFold (getHeight() < 400);
            audition_->setBounds (r.removeFromBottom (audition_->preferredHeight()));
        }

        if (screenTools() != nullptr)
            tools_->setBounds (r.removeFromRight (ScreenTools::width));

        body_->setBounds (r);
    }

    AuditionBar* auditionBar() { return audition_.get(); }

    /** Teclado desplegado debajo de esta pantalla (si no hay o está plegado, nullptr). Las notificaciones se colocan encima de esto. */
    const juce::Component* keysShown()
    {
        if (audition_ != nullptr)
            return audition_->isVisible() && audition_->getHeight() > ui::FoldStrip::thickness ? audition_.get() : nullptr;

        const juce::Component* keys = nullptr;
        if (auto* quick = quickView())
            keys = &quick->keys();
        else if (auto* sounds = soundsView())
            keys = &sounds->keyboard();

        return keys != nullptr && keys->isVisible() ? keys : nullptr;
    }

    juce::TextButton& sidechainButton() { return sidechain_; }

    void refreshSidechain()
    {
        auto* source = session_.sidechainSource (*plugin_);
        sidechain_.setButtonText (source != nullptr ? juce::String::fromUTF8 ("SC: ") + source->getName() : juce::String::fromUTF8 ("Sidechain"));
        ui::style (sidechain_, source != nullptr ? ui::Variant::primary : ui::Variant::secondary);
    }

    void showSidechainMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (juce::String::fromUTF8 ("Fuente de sidechain"));
        auto* current = session_.sidechainSource (*plugin_);

        m.addItem (juce::String::fromUTF8 ("Apagar"), current != nullptr, current == nullptr, [this] { session_.setSidechainSource (*plugin_, nullptr); refreshSidechain(); });

        for (auto* t : session_.tracks())
            if (t != plugin_->getOwnerTrack())
                m.addItem (t->getName(), true, t == current, [this, id = t->itemID]
                {
                    if (auto* track = dynamic_cast<te::AudioTrack*> (te::findTrackForID (session_.edit(), id)))
                        session_.setSidechainSource (*plugin_, track);
                    refreshSidechain();
                });

        ui::showMenu (m, juce::PopupMenu::Options().withTargetComponent (sidechain_).withStandardItemHeight (44));
    }

    static constexpr int headerHeight = 52;

    /** Teléfono en vertical: barra superior en dos filas (también al dividir con las pistas. Solo una fila cuando es muy bajo) */
    bool narrow() const { return getWidth() < 480 && getHeight() > 340; }

private:
    static juce::AudioPluginInstance* instanceOf (te::Plugin& p)
    {
        auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
        return ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
    }

    static void paintMenuBarLike (juce::Graphics& g, juce::Rectangle<int> r)
    {
        g.setColour (theme::surface);
        g.fillRect (r);
        g.setColour (theme::separator);
        g.fillRect (r.removeFromBottom (1));
    }

    void stepProgram (int delta)
    {
        const auto count = session_.programNames (*plugin_).size();
        if (count <= 0)
            return;
        const auto next = (session_.currentProgram (*plugin_) + delta + count) % count;
        session_.setProgram (*plugin_, next);
        updateProgram();
    }

    void updateProgram()
    {
        if (! program_.isVisible())
            return;
        const auto text = programLabel (session_, *plugin_);
        if (program_.getButtonText() != text)
            program_.setButtonText (text);
    }

    void refreshTools()
    {
        auto* holder = nativeHolder();
        if (holder == nullptr)
            return;
        holder->refresh();
        if (holder->canZoom() != tools_->isVisible())
        {
            tools_->setVisible (holder->canZoom());
            resized();
        }
        tools_->refresh();
    }

    void timerCallback() override
    {
        refreshTools();

        // Al abrir, el plugin aún estaba cargando y no había casilla 'Pantalla': cuando aparezca, volver a crearla (para ir directamente a esa vista si se desea)
        if (! canShowNative_ && onSwitchView != nullptr && hasNativeEditor (*plugin_))
        {
            canShowNative_ = true;
            onSwitchView (screenWhenReady_ ? View::native : view_);
            return;
        }

        updateProgram();

        if (sidechain_.isVisible())
            refreshSidechain(); // Puede haber cambiado por deshacer, etc.

        if (power_.getToggleState() != plugin_->isEnabled())
        {
            power_.setToggleState (plugin_->isEnabled(), juce::dontSendNotification);
            repaint();
        }
    }

    Session& session_;
    te::Plugin::Ptr plugin_; // Para que el plugin no se borre mientras la pantalla está abierta
    const te::EditItemID trackId_;
    juce::Colour colour_;
    juce::String name_;

    bool native_ = false, canShowNative_ = false, usesGL_ = false, isInstrument_ = false, pulseScreen_ = false;
    bool hasPrograms_ = false; // Presets del plugin (◀ ▶)
    View view_ = View::params;
    bool screenWhenReady_ = false;

    juce::Array<View> views_;
    std::unique_ptr<ui::Segmented> mode_;
    std::unique_ptr<AuditionBar> audition_;

    const juce::uint32 createdAt_ = juce::Time::getMillisecondCounter();
    std::unique_ptr<juce::Component> body_;
    juce::Rectangle<int> nameArea_;

    IconButton back_ { "Back", icons::Kind::back }, power_ { "Bypass", icons::Kind::power, true },
               prev_ { "Previous preset", icons::Kind::left }, next_ { "Next preset", icons::Kind::right },
               maximize_ { "Maximize", icons::Kind::expand };

    juce::TextButton program_, sidechain_;
    std::unique_ptr<ScreenTools> tools_;

    bool alone_ = false;
};

} // namespace pd
