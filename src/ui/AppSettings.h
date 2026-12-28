#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "Theme.h"

namespace pd::settings
{

/** Configuración relacionada con la pantalla (se guarda en cada dispositivo, independiente del proyecto). */
inline juce::PropertiesFile& file()
{
    static juce::PropertiesFile props ([]
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "PocketDAW";
        o.folderName = "PocketDAW";
        o.filenameSuffix = ".ui.settings";
        o.osxLibrarySubFolder = "Application Support";
        return o;
    }());
    return props;
}

/** Si se ha usado antes en este dispositivo (distingue entre primera instalación y actualización a nueva versión). Se llama al iniciar la app, antes de escribir nada. */
inline bool usedBefore() { static const bool before = file().getFile().existsAsFile(); return before; }

/** Última versión abierta (se guarda desde la 0.19) */
inline juce::String lastVersion() { return file().getValue ("lastVersion", {}); }
inline void setLastVersion (const juce::String& v) { file().setValue ("lastVersion", v); file().saveIfNeeded(); }

/** Si en Android la pantalla se dibuja con GPU (OpenGL). Al activarlo es mucho más rápido. */
inline bool gpuRendering() { return file().getBoolValue ("gpuRendering", true); }
inline void setGpuRendering (bool on) { file().setValue ("gpuRendering", on); file().saveIfNeeded(); }

/** Material You: en Android 12+ usa los colores del fondo de pantalla como colores de la app. */
inline bool dynamicColour() { return file().getBoolValue ("dynamicColour", true); }
inline void setDynamicColour (bool on) { file().setValue ("dynamicColour", on); file().saveIfNeeded(); }

/** Posición de la barra del pulgar: "left" / "right" / "off". Por defecto a la izquierda (mano derecha toca la pantalla, pulgar izquierdo controla reproducción). */
inline juce::String thumbSide() { return file().getValue ("thumbSide", "left"); }

/** Pausa automática: durante las pausas, las pistas pesadas se renderizan previamente como audio (ahorra CPU y batería). */
inline bool autoFreeze() { return file().getBoolValue ("autoFreeze", true); }
inline void setAutoFreeze (bool on) { file().setValue ("autoFreeze", on); file().saveIfNeeded(); }

/** Adaptarse al modo de entrada: si solo se usa ratón, se compacta; si se usan atajos de teclado, se pliega la barra rápida (se despliega al tocar con el dedo). */
inline bool adaptToInput() { return file().getBoolValue ("adaptToInput", true); }
inline void setAdaptToInput (bool on) { file().setValue ("adaptToInput", on); file().saveIfNeeded(); }

/** Efectos añadidos recientemente ("type:reverb" o "builtin:mda-delay"), el más reciente primero. */
inline juce::StringArray recentEffects() { return juce::StringArray::fromTokens (file().getValue ("recentEffects", {}), "\n", {}); }
inline void noteRecentEffect (const juce::String& key)
{
    auto list = recentEffects();
    list.removeString (key);
    list.insert (0, key);
    while (list.size() > 6)
        list.remove (list.size() - 1);
    file().setValue ("recentEffects", list.joinIntoString ("\n"));
    file().saveIfNeeded();
}

/** Última configuración de exportación ("M4A,24,0,1": formato · bits · muestreo · normalizar). La próxima vez empieza igual. */
inline juce::StringArray lastExport() { return juce::StringArray::fromTokens (file().getValue ("lastExport", {}), ",", {}); }
inline void setLastExport (const juce::StringArray& s) { file().setValue ("lastExport", s.joinIntoString (",")); file().saveIfNeeded(); }

/** Sonidos originales usados recientemente en pistas (id del sonido o "kit:<kit>"), el más reciente primero. La ventana "Añadir pista" los muestra primero. */
inline juce::StringArray recentSounds() { return juce::StringArray::fromTokens (file().getValue ("recentSounds", {}), "\n", {}); }
inline void noteRecentSound (const juce::String& id)
{
    auto list = recentSounds();
    if (id.isEmpty() || (! list.isEmpty() && list[0] == id))
        return;
    list.removeString (id);
    list.insert (0, id);
    while (list.size() > 10)
        list.remove (list.size() - 1);
    file().setValue ("recentSounds", list.joinIntoString ("\n"));
    file().saveIfNeeded();
}

/** Favoritos del navegador ("4osc:Bass", "builtin:vial", "type:reverb", "bridge:<identificador>"), en el orden en que se añadieron. */
inline juce::StringArray favorites() { return juce::StringArray::fromTokens (file().getValue ("favorites", {}), "\n", {}); }
inline bool isFavorite (const juce::String& key) { return key.isNotEmpty() && favorites().contains (key); }
inline void setFavorite (const juce::String& key, bool on)
{
    auto list = favorites();
    list.removeString (key);
    if (on)
        list.add (key);
    file().setValue ("favorites", list.joinIntoString ("\n"));
    file().saveIfNeeded();
}

/** Densidad de la pantalla: "auto" (pantallas grandes compactas, teléfonos amplios), "dense", "touch". */
inline juce::String density() { return file().getValue ("density", "auto"); }
inline void setDensity (const juce::String& d) { file().setValue ("density", d); file().saveIfNeeded(); }
inline void applyDensity()
{
    const auto d = density();
    theme::density::mode() = d == "dense" ? theme::density::Mode::dense
                           : d == "touch" ? theme::density::Mode::touch : theme::density::Mode::automatic;
}

inline void setThumbSide (const juce::String& side) { file().setValue ("thumbSide", side); file().saveIfNeeded(); }

/** Diagnóstico táctil: muestra en la pantalla a qué componente tocó cada dedo/ratón (para detectar problemas en el dispositivo). */
inline bool touchDiagnostics() { return file().getBoolValue ("touchDiagnostics", false); }
inline void setTouchDiagnostics (bool on) { file().setValue ("touchDiagnostics", on); file().saveIfNeeded(); }

/** Vibración háptica de botones, ajuste y pulsación larga. */

/** Al grabar MIDI sobre una región existente, fusionarlo con esa región (si se desactiva, se crea una región nueva). */
inline bool midiMerge() { return file().getBoolValue ("midiMerge", false); }
inline void setMidiMerge (bool on) { file().setValue ("midiMerge", on); file().saveIfNeeded(); }

/** Seguimiento de la posición de reproducción (Catch Playhead): si durante la reproducción la cabeza sale de la pantalla, la pista, el piano roll o el editor de audio se desplazan hacia un lado. */
inline bool catchPlayhead() { return file().getBoolValue ("catchPlayhead", true); }

/** Al elegir un instrumento/preset en el navegador, reproducirlo brevemente. */

/** Dispositivo de entrada para grabar (cadena vacía = automático) · teclados MIDI desactivados. */
inline juce::String audioInput() { return file().getValue ("audioInput"); }
inline void setAudioInput (const juce::String& name) { file().setValue ("audioInput", name); file().saveIfNeeded(); }
inline juce::StringArray mutedMidi() { auto a = juce::StringArray::fromLines (file().getValue ("mutedMidi")); a.removeEmptyStrings(); return a; }
inline void setMutedMidi (const juce::StringArray& names) { file().setValue ("mutedMidi", names.joinIntoString ("\n")); file().saveIfNeeded(); }

/** Si el búfer se elige automáticamente, y el valor encontrado para cada dispositivo de salida (Android. engine/AudioStream.h). */
inline bool autoBuffer() { return file().getBoolValue ("autoBuffer", true); }
inline void setAutoBuffer (bool on) { file().setValue ("autoBuffer", on); file().saveIfNeeded(); }
inline juce::String bufferMemory (const juce::String& device) { return file().getValue ("buffer." + device.replaceCharacters (" =", " ")); }
inline void setBufferMemory (const juce::String& device, const juce::String& memory)
{
    file().setValue ("buffer." + device.replaceCharacters (" =", " "), memory);
    file().saveIfNeeded();
}

inline bool browserPreview() { return file().getBoolValue ("browserPreview", true); }
inline void setBrowserPreview (bool on) { file().setValue ("browserPreview", on); file().saveIfNeeded(); }

/** Pantalla completa: oculta la barra de estado y la barra de navegación (barra de tareas), dibujando la app hasta esos bordes (deslizar desde el borde las muestra brevemente). */
inline bool immersive() { return file().getBoolValue ("immersive", true); }
inline void setImmersive (bool on) { file().setValue ("immersive", on); file().saveIfNeeded(); }

/** Notifica a la ventana cuando cambia el modo de pantalla completa (lo decide Main.cpp). */
inline std::function<void()>& onImmersiveChanged() { static std::function<void()> f; return f; }

inline void setCatchPlayhead (bool on) { file().setValue ("catchPlayhead", on); file().saveIfNeeded(); }

inline bool haptics() { return file().getBoolValue ("haptics", true); }
inline void setHaptics (bool on) { file().setValue ("haptics", on); file().saveIfNeeded(); }

/** Vibración cuando suena el metrónomo (el pulso fuerte vibra más). */
inline bool metronomeHaptics() { return file().getBoolValue ("metronomeHaptics", true); }
inline void setMetronomeHaptics (bool on) { file().setValue ("metronomeHaptics", on); file().saveIfNeeded(); }

/** Elementos plegados (barra de herramientas, cabecera de pista, barra del pulgar, secciones del inspector...). Se guardan en el dispositivo. */

/** Indicadores de tareas realizadas una sola vez (si se mostró una guía, etc.). */
inline bool flag (const juce::String& key) { return file().getBoolValue ("flag." + key, false); }
inline void setFlag (const juce::String& key, bool on) { file().setValue ("flag." + key, on); file().saveIfNeeded(); }

inline bool folded (const juce::String& key) { return file().getBoolValue ("fold." + key, false); }
inline void setFolded (const juce::String& key, bool on) { file().setValue ("fold." + key, on); file().saveIfNeeded(); }

/** Número de compases de cuenta atrás antes de grabar (0, 1 o 2). */
inline int countInBars() { return juce::jlimit (0, 2, file().getIntValue ("countInBars", 1)); }
inline void setCountInBars (int bars) { file().setValue ("countInBars", bars); file().saveIfNeeded(); }

} // namespace pd::settings
