#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>

namespace pd::a11y
{

/** Nombre que lee TalkBack. Los botones de icono se crean con nombre en inglés (tooltip), así que se cambia a español para que se lea. */
inline juce::String titleFor (const juce::String& name)
{
    static const std::map<juce::String, const char*> names {
        { "Add track", "Añadir pista" }, { "Back", "Atrás" }, { "Browser", "Navegador" }, { "Bypass", "Activar/Desactivar" },
        { "Copy", "Copiar (mantén pulsado y arrastra para copiar)" }, { "Cycle", "Repetir rango" }, { "Editor", "Editor" }, { "Expression", "Expresión" },
        { "Fold audition", "Plegar escucha previa" }, { "Fold stack", "Plegar grupo" }, { "Fold thumb bar", "Plegar barra de pulgar" }, { "Fold tools", "Plegar herramientas" },
        { "Forward", "Adelante" }, { "Go to start", "Ir al inicio" }, { "Inspector", "Inspector" }, { "Loop Grid", "Loop Grid" },
        { "Loop play", "Reproducción en bucle" }, { "Maximize", "Maximizar" }, { "Metronome", "Metrónomo" }, { "Mixer", "Mezclador" },
        { "More", "Más" }, { "More knobs", "Siguientes controles" }, { "Move left", "Mover a la izquierda" }, { "Move right", "Mover a la derecha" }, { "Narrow channels", "Canales estrechos" },
        { "Next preset", "Siguiente preajuste" }, { "Play Panel", "Play Panel" }, { "Play", "Reproducir" }, { "Plug-ins", "Plugins" },
        { "Previous preset", "Preajuste anterior" }, { "Projects", "Proyectos" }, { "Record", "Grabar" }, { "Redo", "Rehacer" },
        { "Remove", "Quitar" }, { "Select", "Seleccionar varios (mantén pulsado)" }, { "Settings", "Ajustes" }, { "Snap", "Ajustar al compás" },
        { "Stop", "Detener" }, { "Undo", "Deshacer" }, { "On", "Activar" }
    };
    if (auto it = names.find (name); it != names.end())
        return juce::String::fromUTF8 (it->second);
    return name;
}

/** Un lugar invisible que permite a TalkBack señalar uno a uno los elementos que solo se dibujan en pantalla (una región · una casilla).
    El toque de dedo pasa directamente por debajo. Doble toque = press, acción de menú = showMenu. */
class Proxy : public juce::Component
{
public:
    explicit Proxy (juce::AccessibilityRole r = juce::AccessibilityRole::button) : role_ (r)
    {
        setInterceptsMouseClicks (false, false);
        setWantsKeyboardFocus (false);
    }

    std::function<void()> onPress, onMenu;
    /** Al leer activado · seleccionado (si no existe, no se puede seleccionar). */
    std::function<bool()> isChecked;
    juce::AccessibilityRole role() const { return role_; }

    /** Prueba · la misma acción que invoca el lector de pantalla. */
    bool perform (juce::AccessibilityActionType type)
    {
        if (auto* h = getAccessibilityHandler())
            return h->getActions().invoke (type);
        // Las pantallas no adjuntas a una ventana (prueba) no tienen manejador: se crea la misma acción directamente
        return createAccessibilityHandler()->getActions().invoke (type);
    }

private:
    class Handler : public juce::AccessibilityHandler
    {
    public:
        Handler (Proxy& p, juce::AccessibilityActions a) : juce::AccessibilityHandler (p, p.role_, std::move (a)), proxy_ (p) {}
        juce::AccessibleState getCurrentState() const override
        {
            auto s = juce::AccessibilityHandler::getCurrentState();
            if (proxy_.isChecked)
            {
                s = s.withCheckable();
                if (proxy_.isChecked())
                    s = s.withChecked();
            }
            return s;
        }

    private:
        Proxy& proxy_;
    };

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        // Deja ambos siempre puestos para que los callbacks se puedan añadir más tarde
        juce::AccessibilityActions actions;
        actions.addAction (juce::AccessibilityActionType::press, [this] { if (onPress) onPress(); });
        actions.addAction (juce::AccessibilityActionType::showMenu, [this] { if (onMenu) onMenu(); });
        if (isChecked)
            actions.addAction (juce::AccessibilityActionType::toggle, [this] { if (onPress) onPress(); });
        return std::make_unique<Handler> (*this, std::move (actions));
    }

    juce::AccessibilityRole role_;
};

/** Anuncia una frase al lector de pantalla (snackbar, etc.). */
inline void announce (const juce::String& text)
{
    if (text.isNotEmpty())
        juce::AccessibilityHandler::postAnnouncement (text, juce::AccessibilityHandler::AnnouncementPriority::medium);
}

} // namespace pd::a11y
