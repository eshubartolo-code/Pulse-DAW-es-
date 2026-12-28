#pragma once

#include "UrlStream.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_opengl/juce_opengl.h>
#include "../engine/PluginCatalog.h"
#include "../engine/Session.h"
#include "../engine/Sounds.h"
#include "../plugins/BuiltIns.h"
#include "../bridge/Bridge.h"
#include "../bridge/WinScreen.h"
#include "../engine/Presets.h"
#include "Icons.h"
#include "Widgets.h"
#include "QuickView.h"
#include "AuditionBar.h"
#include "Components.h"
#include "TouchDiagnostics.h"

namespace pd
{

/** Busca un plugin por ID (para no mantener punteros durante mucho tiempo). */
inline te::Plugin findPlugin (te::AudioTrack& track, te::EditItemID id)
{
    for (auto* p : track.pluginList.getPlugins())
        if (p->itemID == id)
            return p;
    return nullptr;
}

/** 4OSC muestra primero en la casilla los parámetros más usados de entre decenas. */
inline juce::Array<te::AutomatableParameter*> mainParameters (te::Plugin& p, int maxCount)
{
    juce::Array<te::AutomatableParameter*> result;
    if (auto* synth = dynamic_cast<te::FourOscPlugin*> (&p))
    {
        for (auto* param : { synth->filterFreq.get(), synth->filterResonance.get(), synth->ampAttack.get(), synth->ampRelease.get(),
                             synth->reverbMix.get(), synth->masterLevel.get() })
            if (param != nullptr && result.size() < maxCount)
                result.add (param);
        return result;
    }

    // Los sintetizadores integrados eligen qué parámetros mostrar primero (los de la lista no siempre son los más útiles)
    static const std::map<juce::String, std::vector<const char*>> first {
        { "vial", { "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Filter 1 Cutoff", "Volume" } },
        { "pulse-wave", { "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Brillo filtro 1", "Volumen general" } },
        { "pulse-voice", { "Grueso ↔ Agudo", "Aire", "Curvatura", "Vibrato", "Doble voz", "Volumen" } },
        { "pulse-reverb", { "Longitud", "Mezcla", "Tamaño", "Espacio inicial", "Longitud agudos", "Separación" } },
        { "pulse-eq", { "Tamaño 2", "Tamaño 3", "Tamaño 4", "Tamaño 5", "Tamaño 6", "Tamaño 7" } },
        { "pulse-comp", { "Umbral", "Intensidad", "Ataque", "Liberación", "Calidez", "Mezcla" } },
        { "pulse-delay", { "Tempo izquierdo", "Repeticiones", "Mezcla", "Separación", "Corte agudos", "Ping-pong" } },
        { "pulse-shape", { "Ciclo", "Volumen", "Filtro", "Estéreo", "Suavidad", "Mezcla" } },
        { "pulse-motion", { "Velocidad", "Profundidad", "Resonancia", "Mezcla", "Tipo", "Anchura estéreo" } },
        { "pulse-drive", { "Saturación", "Brillo", "Graves", "Agudos", "Mezcla", "Nivel de salida" } },
    };

    if (const auto names = first.find (builtInIdOf (p)); names != first.end())
    {
        for (auto* name : names->second)
            for (auto* param : p.getAutomatableParameters())
                if (param->getParameterName() == juce::String::fromUTF8 (name) && result.size() < maxCount)
                    result.add (param);
        if (! result.isEmpty())
            return result;
    }

    auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
    for (auto* param : p.getAutomatableParameters())
    {
        // El Dry/Wet que añade el motor a plugins externos se quita de la casilla (está en la edición completa)
        if (ext != nullptr && (param == ext->dryGain.get() || param == ext->wetGain.get()))
            continue;
        if (result.size() < maxCount && ! isUnusedParameter (*param))
            result.add (param);
    }
    return result;
}

/** Knob asociado a un parámetro. El valor se intercambia normalizado (0~1). */
class ParamKnob : public juce::Component, private juce::Timer
{
public:
    /** Si ownTimer es false, el padre actualiza el valor con refresh() (reduce los temporizadores en listas con cientos de filas). */
    ParamKnob (te::AutomatableParameter& param, bool horizontal, bool ownTimer = true)
        : param_ (&param)
    {
        addAndMakeVisible (slider_);
        slider_.setSliderStyle (horizontal ? juce::Slider::LinearHorizontal : juce::Slider::RotaryHorizontalVerticalDrag);
        slider_.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider_.setRange (0.0, 1.0);
        slider_.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider_.setWantsKeyboardFocus (false);
        slider_.setViewportIgnoreDragFlag (true); // Para que al girar el knob no se desplace la fila de la casilla
        slider_.setSliderSnapsToMousePosition (false);
        slider_.setValue (param.getCurrentNormalisedValue(), juce::dontSendNotification);
        slider_.setDoubleClickReturnValue (true, param.valueRange.convertTo0to1 (param.getDefaultValue().value_or (param.getCurrentValue())));
        slider_.onValueChange = [this]
        {
            if (param_ != nullptr)
                param_->setNormalisedParameter ((float) slider_.getValue(), juce::sendNotificationSync);
            repaint();
        };
        slider_.onDragStart = [this] { if (param_ != nullptr && paramGestureHook()) paramGestureHook() (*param_, true); };
        slider_.onDragEnd = [this] { if (param_ != nullptr && paramGestureHook()) paramGestureHook() (*param_, false); };

        name_ = parameterName (param);
        horizontal_ = horizontal;
        if (ownTimer)
            startTimerHz (10);
    }

    /** Hace que el knob siga el valor del parámetro si ha cambiado. */
    void refresh() { timerCallback(); }

    /** Nombre visible (los sintetizadores integrados usan nombres en español). */
    void setDisplayName (const juce::String& n) { name_ = n; repaint(); }
    const juce::String& displayName() const { return name_; }
    juce::Slider& slider() { return slider_; }

    void paint (juce::Graphics& g) override
    {
        if (param_ == nullptr)
            return;
        g.setColour (theme::text);
        g.setFont (theme::font (11.5f, true));
        auto r = getLocalBounds();
        if (horizontal_)
        {
            g.drawFittedText (name_, r.removeFromLeft (getWidth() * 2 / 5).reduced (4, 0), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (theme::textDim);
            g.setFont (theme::small (11.0f));
            g.drawText (param_->getCurrentValueAsString(), r.removeFromRight (70).reduced (4, 0), juce::Justification::centredRight);
        }
        else
        {
            g.drawFittedText (name_, r.removeFromBottom (28).removeFromTop (14), juce::Justification::centred, 1, 0.6f);
            g.setColour (theme::textDim);
            g.setFont (theme::small (10.5f));
            g.drawFittedText (param_->getCurrentValueAsString(), getLocalBounds().removeFromBottom (14), juce::Justification::centred, 1, 0.6f);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        if (horizontal_)
            slider_.setBounds (r.withTrimmedLeft (getWidth() * 2 / 5).withTrimmedRight (74));
        else
            slider_.setBounds (r.withTrimmedBottom (28));
    }

private:
    void timerCallback() override
    {
        if (param_ != nullptr && ! slider_.isMouseButtonDown())
        {
            const auto v = param_->getCurrentNormalisedValue();
            if (std::abs (v - slider_.getValue()) > 1.0e-4)
            {
                slider_.setValue (v, juce::dontSendNotification);
                repaint();
            }
        }
    }

    ParamRef param_;
    juce::Slider slider_;
    juce::String name_;
    bool horizontal_ = false;
};

/** Panel de ventana flotante: fondo oscuro, encabezado, banda de color arriba. */
inline void paintOverlayCard (juce::Graphics& g, juce::Rectangle<int> card, int headerHeight, juce::Colour colour)
{
    theme::drawCard (g, card.toFloat(), theme::surface, 10.0f, theme::raisedHi);
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (card.reduced (1));
    g.setColour (theme::raised);
    g.fillRect (card.withHeight (headerHeight));
    g.setColour (colour);
    g.fillRect (card.withHeight (3));
}

/** Ventana que cubre toda la pantalla (edición de plugin, etc.). Llama a onClose al cerrar. */

/** Crea la pantalla propia del plugin (plugin integrado o plugin externo con pantalla). Devuelve nullptr si no existe. */
inline EditorPtr createNativeEditor (te::Plugin& p)
{
    auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
    auto* instance = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
    if (instance == nullptr)
        return {};
    if (auto* wrapped = dynamic_cast<WrappedProcessor*> (instance))
        return wrapped->createInnerEditor();
    if (instance->hasEditor() && instance->getActiveEditor() == nullptr)
        return EditorPtr (instance->createEditorAndMakeActive());
    return {};
}

inline bool hasNativeEditor (te::Plugin& p)
{
    auto* ext = dynamic_cast<te::ExternalPlugin*> (&p);
    auto* instance = ext != nullptr ? ext->getAudioPluginInstance() : nullptr;
    if (instance == nullptr)
        return false;
    if (auto* wrapped = dynamic_cast<WrappedProcessor*> (instance))
        return wrapped->inner().hasEditor();
    if (auto* bridged = dynamic_cast<bridge::BridgedInstance*> (instance))
        return bridged->remoteHasEditor();
    return instance->hasEditor();
}

/** Muestra el nombre del programa (preset). Si se cargó un archivo de preset, ese nombre; si es "Carpeta / Nombre", solo el nombre; si no, "Número  Nombre".
Si no hay programa ni preset cargado, muestra "Preset". */
inline juce::String programLabel (Session& session, te::Plugin& p)
{
    if (const auto loaded = presets::loadedName (p); loaded.isNotEmpty())
        return loaded;
    const auto names = session.programNames (p);
    const auto current = session.currentProgram (p);
    if (! juce::isPositiveAndBelow (current, names.size()))
        return names.isEmpty() ? juce::String::fromUTF8 ("Preset") : juce::String ("-");
    const auto name = names[current].trim();
    return name.contains (" / ") ? name.fromFirstOccurrenceOf (" / ", false, false)
                                 : juce::String (current + 1).paddedLeft ('0', 2) + "  " + name;
}

/** Guardar · importar · exportar presets (diálogo de selección de archivo y solicitud de nombre). */
namespace preset_ui
{
    inline std::unique_ptr<juce::FileChooser>& chooser()
    {
        static std::unique_ptr<juce::FileChooser> c;
        return c;
    }

    inline void tell (Session& s, const juce::String& text)
    {
        if (s.onAudioNotice)
            s.onAudioNotice (text);
    }

    inline juce::String nameOf (const juce::URL& url)
    {
        juce::String name;
        if (url.isLocalFile())
            name = url.getLocalFile().getFileName();
    #if JUCE_ANDROID
        else
            name = juce::AndroidDocument::fromDocument (url).getInfo().getName();
    #endif
        if (name.isEmpty())
            name = juce::URL::removeEscapeChars (url.getFileName()).fromLastOccurrenceOf ("/", false, false);
        return name;
    }

    inline void saveAs (Session& session, te::Plugin& plugin, juce::Component* near, std::function<void()> done)
    {
        auto* w = new juce::AlertWindow (juce::String::fromUTF8 ("Guardar preset"),
                                         juce::String::fromUTF8 ("Se guarda en la carpeta de presets de la app (") + plugin.getName() + ")",
                                         juce::MessageBoxIconType::NoIcon, near);
        auto suggested = presets::loadedName (plugin);
        if (suggested.isEmpty())
            suggested = plugin.getName() + " " + juce::String (presets::list (plugin).size() + 1);
        w->addTextEditor ("name", suggested);
        w->addButton (juce::String::fromUTF8 ("Guardar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (juce::String::fromUTF8 ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

        // No retiene el plugin mientras la ventana está abierta (se pueden abrir otros proyectos durante ese tiempo)
        w->enterModalState (true, juce::ModalCallbackFunction::create ([&session, ptr = te::SafeSelectable<te::Plugin> (&plugin), w, done] (int result)
        {
            if (result != 1 || ptr == nullptr)
                return;
            juce::String error;
            const auto file = presets::save (*ptr, w->getTextEditorContents ("name"), error);
            tell (session, file.existsAsFile() ? juce::String::fromUTF8 ("Preset guardado: ") + file.getFileNameWithoutExtension() : error);
            if (done)
                done();
        }), true);
    }

    inline void importFile (Session& session, te::Plugin& plugin, std::function<void()> done)
    {
        chooser() = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Importar preset · ") + plugin.getName(),
                                                         juce::File(), presets::patternsFor (plugin) + ";*.zip");
        chooser()->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                [&session, ptr = te::SafeSelectable<te::Plugin> (&plugin), done] (const juce::FileChooser& fc)
        {
            const auto url = fc.getURLResult();
            if (url.isEmpty() || ptr == nullptr)
                return;
            const auto name = nameOf (url);
            auto in = ui::openUrlStream (url);
            juce::String error;
            if (in != nullptr && name.endsWithIgnoreCase (".zip"))
            {
                // Pack de presets gratuito (zip): se importan tal cual, solo se descomprimen los que se pueden leer
                const auto tmp = folders::cache().getChildFile ("preset-pack").getChildFile (juce::File::createLegalFileName (name));
                tmp.getParentDirectory().createDirectory();
                {
                    juce::FileOutputStream out (tmp);
                    out.setPosition (0);
                    out.truncate();
                    out.writeFromInputStream (*in, -1);
                }
                const auto n = presets::importPack (*ptr, tmp, error);
                tmp.deleteFile();
                tell (session, n > 0 ? juce::String (n) + juce::String::fromUTF8 (" presets importados · ") + name.upToLastOccurrenceOf (".", false, false) : error);
                if (done)
                    done();
                return;
            }
            juce::File stored;
            if (in != nullptr)
                session.changePlugin (*ptr, "Load a preset", [&] { stored = presets::importStream (*ptr, *in, name, error); });
            if (in == nullptr)
                error = juce::String::fromUTF8 ("No se pudo abrir el archivo");
            tell (session, stored.existsAsFile() ? juce::String::fromUTF8 ("Preset cargado y añadido a la carpeta de presets: ") + stored.getFileNameWithoutExtension()
                                                 : error);
            if (done)
                done();
        });
    }

    inline void exportFile (Session& session, te::Plugin& plugin, bool native)
    {
        juce::MemoryBlock data;
        const auto ext = presets::write (plugin, data, native);
        auto base = presets::loadedName (plugin);
        if (base.isEmpty())
            base = plugin.getName();
    #if JUCE_ANDROID || JUCE_IOS
        const auto folder = folders::exports();
    #else
        const auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    #endif
        chooser() = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Exportar preset"),
                                                         folder.getChildFile (juce::File::createLegalFileName (base) + "." + ext), "*." + ext);
        chooser()->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                    | juce::FileBrowserComponent::warnAboutOverwriting,
                                [&session, data] (const juce::FileChooser& fc)
        {
            const auto url = fc.getURLResult();
            if (url.isEmpty())
                return;
            bool ok = false;
            if (url.isLocalFile())
                ok = url.getLocalFile().replaceWithData (data.getData(), data.getSize());
            else if (auto out = url.createOutputStream())
                ok = out->write (data.getData(), data.getSize());
            tell (session, ok ? juce::String::fromUTF8 ("Preset exportado") : juce::String::fromUTF8 ("No se pudo exportar"));
        });
    }
} // namespace preset_ui

/** Menú de presets: guardar · importar · exportar, archivos de la carpeta de presets de la app, y programas propios del plugin.
Si los programas tienen forma "Carpeta / Nombre", se agrupan en submenús por carpeta (como los cientos de patches de fábrica de OB-Xf). */
inline juce::PopupMenu programMenu (Session& session, te::Plugin& p, juce::Component& target, std::function<void (int)> choose,
                                    std::function<void()> changed = {})
{
    const auto names = session.programNames (p);
    const auto current = session.currentProgram (p);
    const auto loaded = presets::loadedName (p);
    const te::SafeSelectable<te::Plugin> ptr (&p); // Para que el menú no retenga el plugin
    auto* near = target.getTopLevelComponent();
    juce::PopupMenu m;

    m.addItem (juce::String::fromUTF8 ("Guardar sonido actual como preset…"), [&session, ptr, near, changed] { if (auto* q = ptr.get()) preset_ui::saveAs (session, *q, near, changed); });
    m.addItem (juce::String::fromUTF8 ("Importar desde archivo…"), [&session, ptr, changed] { if (auto* q = ptr.get()) preset_ui::importFile (session, *q, changed); });
    {
        juce::PopupMenu out;
        out.addItem (juce::String::fromUTF8 ("Preset de Pulse (.pdpreset)"), [&session, ptr] { if (auto* q = ptr.get()) preset_ui::exportFile (session, *q, false); });
        juce::StringArray native;
        if (auto* inst = presets::instanceOf (p); inst != nullptr && dynamic_cast<WrappedProcessor*> (inst) == nullptr)
        {
            if (auto* bridged = dynamic_cast<bridge::BridgedInstance*> (inst))
                native = bridged->presetExtensions();
            else
                native = pdbridge::presetfiles::extensionsFor (*inst);
        }
        if (! native.isEmpty())
            out.addItem (juce::String::fromUTF8 ("Formato de plugin (.") + native[0] + ")", [&session, ptr] { if (auto* q = ptr.get()) preset_ui::exportFile (session, *q, true); });
        m.addSubMenu (juce::String::fromUTF8 ("Exportar"), out);
    }

    const auto files = presets::list (p);
    if (! files.isEmpty())
    {
        m.addSectionHeader (juce::String::fromUTF8 ("Mis presets"));
        const auto folder = presets::folderFor (p);
        std::map<juce::String, juce::PopupMenu> sub;
        juce::StringArray subNames;
        for (auto& f : files)
        {
            const auto label = f.getFileNameWithoutExtension();
            auto pick = [&session, ptr, f, changed]
            {
                juce::String error;
                auto ok = true;
                if (auto* q = ptr.get())
                    session.changePlugin (*q, "Load a preset", [&] { ok = presets::load (*q, f, error); });
                if (! ok)
                    preset_ui::tell (session, error);
                if (changed)
                    changed();
            };
            const auto ticked = label == loaded;
            if (f.getParentDirectory() == folder)
                m.addItem (label, true, ticked, pick);
            else
            {
                const auto dir = f.getParentDirectory().getRelativePathFrom (folder);
                subNames.addIfNotAlreadyThere (dir);
                sub[dir].addItem (label, true, ticked, pick);
            }
        }
        for (auto& d : subNames)
            m.addSubMenu (d, sub[d]);
    }

    if (! names.isEmpty())
    {
        m.addSectionHeader (juce::String::fromUTF8 ("Programas del plugin"));
        juce::StringArray programFolders;
        std::map<juce::String, juce::PopupMenu> byFolder;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto name = names[i].trim();
            const auto ticked = loaded.isEmpty() && i == current;
            if (name.contains (" / "))
            {
                const auto folder = name.upToFirstOccurrenceOf (" / ", false, false);
                programFolders.addIfNotAlreadyThere (folder);
                byFolder[folder].addItem (name.fromFirstOccurrenceOf (" / ", false, false), true, ticked, [choose, i] { choose (i); });
            }
            else
            {
                m.addItem (juce::String (i + 1).paddedLeft ('0', 2) + "  " + name, true, ticked, [choose, i] { choose (i); });
            }
        }
        for (const auto& f : programFolders)
            m.addSubMenu (f, byFolder[f]);
    }
    return m;
}

inline void showProgramMenu (Session& session, te::Plugin& p, juce::Component& target, std::function<void (int)> choose,
                             std::function<void()> changed = {})
{
    const auto many = session.programNames (p).size() > 40 && presets::list (p).size() < 20;
    ui::showMenu (programMenu (session, p, target, std::move (choose), std::move (changed)),
                  juce::PopupMenu::Options().withTargetComponent (&target)
                      .withStandardItemHeight (40)
                      .withMaximumNumColumns (many ? 2 : 1));
}

/** Comprueba si un componente tiene una Surface propia (Android Surface) adjunta debajo: plugins OpenGL (Vial, etc.) o
pantalla de plugin de Windows. Si el OpenGL de la app también está adjunto, el último adjunto cubre completamente al anterior. */
inline bool usesOwnOpenGL (juce::Component& c)
{
    if (juce::OpenGLContext::getContextAttachedTo (c) != nullptr || c.getProperties().contains (winscreen::nativeSurface))
        return true;
    for (auto* child : c.getChildren())
        if (usesOwnOpenGL (*child))
            return true;
    return false;
}

/** Vista genérica que muestra todos los parámetros en filas (funciona con cualquier plugin). Si es ancha, se divide en dos columnas. */
class GenericParameterView : public juce::Component, private juce::Timer
{
public:
    explicit GenericParameterView (te::Plugin& plugin) : plugin_ (&plugin)
    {
        addAndMakeVisible (viewport_);
        viewport_.setViewedComponent (&content_, false);
        viewport_.setScrollBarsShown (true, false);
        viewport_.setScrollBarThickness (10);
        viewport_.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::nonHover);

        build();
        startTimerHz (10);
    }

    int numRows() const { return rows_.size(); }

    void timerCallback() override
    {
        // El sonido original cambia los nombres y cantidad de knobs según el preset elegido
        if (auto* s = soundsOf (plugin_.get()); s != nullptr && s->patch() != patch_)
        {
            build();
            resized();
        }

        // Solo las filas visibles siguen el valor (ligero aunque haya cientos de parámetros como en Vial)
        const auto visible = viewport_.getViewArea();
        for (auto* row : rows_)
            if (row->getBounds().intersects (visible))
                row->refresh();
    }

    void resized() override
    {
        viewport_.setBounds (getLocalBounds());
        const auto width = getWidth() - viewport_.getScrollBarThickness() - 4;
        const auto columns = width >= 820 ? 2 : 1;
        const auto rowH = 48;
        const auto perColumn = (rows_.size() + columns - 1) / columns;
        const auto colW = width / columns;
        content_.setSize (width, juce::jmax (getHeight(), perColumn * rowH + 8));
        for (int i = 0; i < rows_.size(); ++i)
            rows_[i]->setBounds ((i / perColumn) * colW + 6, 4 + (i % perColumn) * rowH, colW - 12, rowH);
    }

private:
    void build()
    {
        rows_.clear();
        if (auto* s = soundsOf (plugin_.get()))
            patch_ = s->patch();
        for (auto* p : plugin_->getAutomatableParameters())
            if (! isUnusedParameter (*p))
                content_.addAndMakeVisible (rows_.add (new ParamKnob (*p, true, false)));
    }

    te::Plugin::Ptr plugin_;
    const sounds::Patch* patch_ = nullptr;
    juce::Viewport viewport_;
    juce::Component content_;
    juce::OwnedArray<ParamKnob> rows_;
};

} // namespace pd
