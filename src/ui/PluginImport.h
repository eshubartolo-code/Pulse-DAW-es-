#pragma once

#include "../bridge/Bridge.h"
#include "../bridge/BinaryArch.h"
#include "../bridge/Installer.h"
#include "../bridge/RuntimeSetup.h"
#include "Components.h"
#include "Icons.h"
#include "UrlStream.h"
#include "SystemInfo.h"

namespace pd
{

/** Descarga archivos de plugins a la carpeta Plugins dentro de la app. En Android no hay un gestor de archivos como en PC, así que
aquí se copian/descomprimen los archivos elegidos con el selector. La parte de funciones puras se verifica con pruebas automáticas. */
namespace plugin_import
{
    /** Si esta carpeta (paquete VST3) es para Windows: si dentro de Contents hay una carpeta como x86_64-win. */
    inline bool isWindowsBundle (const juce::File& bundle)
    {
        for (auto& d : bundle.getChildFile ("Contents").findChildFiles (juce::File::findDirectories, false))
            if (d.getFileName().endsWith ("-win"))
                return true;
        return false;
    }

    /** Indica si el runtime necesario para ejecutar esta arquitectura está instalado. */
    inline juce::String runtimeNote (bridge::Arch arch)
    {
        if (arch == bridge::Arch::macos || arch == bridge::Arch::unknown || arch == bridge::Arch::linuxOther)
            return {};
        if (auto r = bridge::runtimeForArch (bridge::archKey (arch)))
            return juce::String::fromUTF8 (" (Runtime: ") + r->name + ")";
        return juce::String::fromUTF8 (" (Aún no hay un paquete de runtime para ejecutar este tipo)");
    }

    /** Resultado de una línea. Si hay installers, estos deben instalarse dentro del runtime (tardan más y se ejecutan en segundo plano). */
    struct Result
    {
        bool ok = false;
        juce::String message;
        juce::Array<juce::File> installers;
    };

    /** Si un archivo debe tratarse como instalador (.exe · .msi) */
    inline bool isInstallerFile (const juce::File& f)
    {
        return f.hasFileExtension ("exe") || f.hasFileExtension ("msi");
    }

    /** Lugar donde se colocan los elementos extraídos de instaladores (dentro de la carpeta de plugins de Windows descargados, por lo que siempre se verifica) */
    inline juce::File installerExtractFolder() { return bridge::userPluginsFolder (true).getChildFile ("Installers"); }

    /** Procesa un instalador y recuerda la ubicación de los plugins instalados fuera de la carpeta de la app (unidad C: de Wine). */
    inline installer::Result runInstaller (const juce::File& file, std::function<bool()> shouldStop = {})
    {
        const auto runner = bridge::windowsProgramRunner();
        auto r = installer::run (file, installerExtractFolder(), runner ? &*runner : nullptr, std::move (shouldStop));
        juce::Array<juce::File> outside;
        for (const auto& p : r.plugins)
            if (! p.isAChildOf (bridge::userPluginsFolder (true)))
                outside.add (p);
        if (! outside.isEmpty())
            bridge::rememberPluginLocations (outside);
        return r;
    }

    /** Recibe archivos/carpetas que ya están en el dispositivo (archivos/paquetes .vst3, .zip, .dll). */
    inline Result importLocal (const juce::File& source)
    {
        const auto name = source.getFileName();
        const auto ext = source.getFileExtension().toLowerCase();
        if (source.isDirectory() && ext == ".vst3")
        {
        #if JUCE_ANDROID
            const auto windows = true;
        #else
            const auto windows = isWindowsBundle (source);
        #endif
            const auto target = bridge::userPluginsFolder (windows).getChildFile (name);
            target.deleteRecursively();
            target.getParentDirectory().createDirectory();
            const auto arch = bridge::archOfPlugin (source);
            return { source.copyDirectoryTo (target), name + juce::String::fromUTF8 (" recibido · ") + bridge::archLabel (arch)
                                                      + " → " + bridge::archRoute (arch) + runtimeNote (arch) };
        }
        if (isInstallerFile (source))
        {
            const auto kind = installer::detect (source);
            if (kind == installer::Kind::notInstaller)
                return { false, name + juce::String::fromUTF8 (": no se puede leer como instalador") };
            Result r;
            r.ok = true;
            r.message = name + " (" + installer::kindName (kind) + juce::String::fromUTF8 (") iniciando instalación");
            r.installers.add (source);
            return r;
        }
        if (ext == ".zip")
        {
            juce::ZipFile zip (source);
            if (zip.getNumEntries() == 0)
                return { false, juce::String::fromUTF8 ("no se puede abrir el zip") };
            // Zip que solo contiene instaladores en lugar de plugins (común): se descomprime y se ejecutan los instaladores
            bool hasPlugin = false;
            juce::StringArray setups;
            for (int i = 0; i < zip.getNumEntries(); ++i)
                if (auto* e = zip.getEntry (i))
                {
                    const auto n = e->filename.toLowerCase();
                    hasPlugin = hasPlugin || n.contains (".vst3") || n.endsWith (".dll");
                    if ((n.endsWith (".exe") || n.endsWith (".msi")) && ! n.contains ("__macosx"))
                        setups.add (e->filename);
                }
            if (! hasPlugin && ! setups.isEmpty())
            {
                const auto temp = folders::cache().getChildFile ("setup")
                                      .getChildFile (source.getFileNameWithoutExtension());
                temp.deleteRecursively();
                temp.createDirectory();
                if (const auto ur = zip.uncompressTo (temp, true); ur.failed())
                    return { false, ur.getErrorMessage() };
                Result r;
                r.ok = true;
                for (const auto& s : setups)
                    if (const auto f = temp.getChildFile (s); f.existsAsFile() && installer::detect (f) != installer::Kind::notInstaller)
                        r.installers.add (f);
                r.message = name + juce::String::fromUTF8 (" instalando ") + juce::String (r.installers.size()) + juce::String::fromUTF8 (" instaladores dentro");
                return r;
            }
            // Determina si los .vst3 dentro del zip son para Windows por el nombre
            bool windows = false;
            for (int i = 0; i < zip.getNumEntries(); ++i)
                if (auto* e = zip.getEntry (i); e != nullptr && (e->filename.contains ("-win/") || e->filename.endsWithIgnoreCase (".dll")))
                    windows = true;
        #if JUCE_ANDROID
            windows = true;
        #endif
            const auto target = bridge::userPluginsFolder (windows);
            target.createDirectory();
            const auto r = zip.uncompressTo (target, true);
            return { r.wasOk(), r.wasOk() ? name + juce::String::fromUTF8 (" descomprimido") : r.getErrorMessage() };
        }
        if (ext == ".vst3" || ext == ".dll")
        {
            // Windows VST3 de un solo archivo (formato antiguo) · VST2 .dll
            const auto target = bridge::userPluginsFolder (true).getChildFile (name);
            target.getParentDirectory().createDirectory();
            const auto ok = source.copyFileTo (target);
            const auto arch = bridge::archOfFile (source);
            auto msg = name + (ok ? juce::String::fromUTF8 (" recibido · ") + bridge::archLabel (arch) : juce::String::fromUTF8 (" no se pudo copiar"));
            if (ok && ext == ".dll")
                msg << juce::String::fromUTF8 (" · VST2 se abre con el paquete de runtime de Windows (puente)") + runtimeNote (arch);
            return { ok, msg };
        }
        // Otros archivos (licencias de plugins · archivos de clave, etc.): se colocan en la carpeta de descargas de Windows.
        // En la pantalla del plugin, 'Buscar licencia' (abrir archivo) va a Descargas y los encuentra allí.
        if (source.existsAsFile() && source.getSize() < 64 * 1024 * 1024)
        {
            int copied = 0;
            for (const auto& r : bridge::findRuntimes())
            {
                if (! r.windowsPaths)
                    continue;
                const auto users = r.winePrefix().getChildFile ("drive_c").getChildFile ("users");
                for (const auto& user : users.findChildFiles (juce::File::findDirectories, false))
                {
                    if (user.getFileName() == "Public")
                        continue;
                    const auto downloads = user.getChildFile ("Downloads");
                    downloads.createDirectory();
                    if (source.copyFileTo (downloads.getChildFile (name)))
                        ++copied;
                }
            }
            if (copied > 0)
                return { true, name + juce::String::fromUTF8 (" colocado en la carpeta de descargas de Windows · Al elegir archivos en la pantalla del plugin, está en Descargas (archivos de licencia, etc.)") };
        }
        return { false, name + juce::String::fromUTF8 (": .vst3 · .dll · .zip · instaladores (.exe · .msi), y otros archivos (licencias, etc.) pueden recibirse después de instalar primero el runtime de Windows") };
    }

    /** Lista de plugins descargados (Windows, este dispositivo, ubicaciones recordadas por instaladores). */
    inline juce::Array<juce::File> installed()
    {
        juce::Array<juce::File> all;
        for (auto windows : { true, false })
            for (auto& f : bridge::userPluginsFolder (windows).findChildFiles (juce::File::findFilesAndDirectories, false))
                if (! f.getFileName().startsWithChar ('.') && f != installerExtractFolder())
                    all.add (f);
        // Los extraídos de instaladores se agrupan por paquete
        for (auto& f : installerExtractFolder().findChildFiles (juce::File::findDirectories, false))
            all.add (f);
        // Los recordados incorrectamente (paquetes de formato LV2 de Wine, etc.) se eliminan de la lista y se olvidan
        for (const auto& f : bridge::rememberedPluginLocations())
        {
            if (installer::isRealPluginBundle (f))
                all.add (f);
            else
                bridge::forgetPluginLocation (f);
        }
        return all;
    }

    /** Si este elemento es una copia gestionada por la app (o si está instalado dentro de Wine: no se elimina, solo se quita de la lista) */
    inline bool isAppCopy (const juce::File& f)
    {
        return f.isAChildOf (bridge::userPluginsFolder (true)) || f.isAChildOf (bridge::userPluginsFolder (false));
    }
} // namespace plugin_import

/** Trabajador encargado de instalar plugins. Solo hay que elegir el archivo y el resto se hace automáticamente:
Recibir en la app → (si es la primera vez) Preparar Windows → Instalar sin ventana → Buscar nuevos plugins.
MainComponent lo mantiene, así que continúa incluso si se cierra la hoja y se hace otra cosa. */
class PluginInstaller : private juce::Timer
{
public:
    enum class Stage { idle, preparing, installing, done };

    ~PluginInstaller() override
    {
        if (thread_ != nullptr)
            thread_->stopThread (5000);
    }

    /** Cada vez que cambia el estado (la pantalla se redibuja). */
    std::function<void()> onChange;

    /** Lo recibido ha cambiado: que el navegador lo vuelva a verificar. fresh = ubicaciones de plugins recién instalados. */
    std::function<void (const juce::Array<juce::File>& fresh)> onImported;

    /** Cuando termina el procesamiento de instaladores (para pruebas). */
    std::function<void()> onInstallersDone;

    Stage stage() const { return stage_; }
    bool isInstalling() const { return thread_ != nullptr && thread_->isThreadRunning(); }
    bool isWaitingForRuntime() const { return ! waitingFiles_.isEmpty(); }
    bool isBusy() const { return isInstalling() || isWaitingForRuntime(); }

    /** Trabajo realizado hasta ahora (varias líneas). */
    juce::String status() const { return status_; }
    void setStatus (const juce::String& t) { status_ = t; changed(); }

    /** Línea corta para mostrar en la barra. */
    juce::String headline() const
    {
        if (isWaitingForRuntime())
            return ui::u8 ("Preparando para usar plugins de Windows · ") + bridge::setup::describe (bridge::setup::status());
        if (isInstalling())
            return names_ + ui::u8 (" instalando · ") + elapsed();
        return {};
    }

    /** Recibe los archivos elegidos (en Android son direcciones content://, así que primero se copian a archivos temporales). */
    void importUrls (const juce::Array<juce::URL>& urls)
    {
        juce::StringArray messages;
        juce::Array<juce::File> installers;
        for (auto& url : urls)
        {
            // content:// puede no ser legible directamente por la app incluso si se resuelve a una ruta real (carpeta de descargas, etc.), así que siempre se copia como stream
            const auto direct = url.getScheme() == "file";
            auto local = direct ? url.getLocalFile() : juce::File();
            if (local.existsAsFile() && ! juce::FileInputStream (local).openedOk())
                local = juce::File();
            const auto copied = local == juce::File();
        #if JUCE_ANDROID
            // content:// se copia directamente con ContentResolver (también se abren direcciones compartidas de almacenamiento de medios · app de archivos)
            if (copied && url.getScheme() == "content")
                if (const auto c = pd::systeminfo::copyContentUri (url.toString (false), juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("shared")); c.existsAsFile())
                    local = c;
        #endif
            if (copied && local == juce::File())
            {
                auto name = displayName (url);
                if (name.isEmpty())
                    name = ui::u8 ("archivo recibido");
                local = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
                if (auto in = ui::openUrlStream (url))
                {
                    local.deleteFile();
                    juce::FileOutputStream out (local);
                    if (out.openedOk())
                        out.writeFromInputStream (*in, -1);
                }
                if (! local.existsAsFile() || local.getSize() == 0)
                {
                    local.deleteFile();
                    messages.add (name + ui::u8 (": no se pudo leer el archivo · Abra ese archivo en la app de archivos con 'Pulse' o elíjalo con 'Seleccionar archivo'"));
                    continue;
                }
            }
            const auto r = plugin_import::importLocal (local);
            messages.add (r.message);
            for (const auto& f : r.installers)
            {
                // Se coloca aparte para que no se elimine mientras se ejecuta en segundo plano
                if (f == local && copied)
                {
                    const auto keep = folders::cache().getChildFile ("setup").getChildFile (f.getFileName());
                    keep.getParentDirectory().createDirectory();
                    f.copyFileTo (keep);
                    installers.add (keep);
                }
                else
                    installers.add (f);
            }
            if (copied)
                local.deleteFile();
        }
        status_ = messages.joinIntoString ("\n");
        if (installers.isEmpty())
            stage_ = Stage::done;
        changed();
        if (onImported)
            onImported ({});
        run (installers, messages);
    }

    /** Procesa los instaladores en segundo plano uno por uno. */
    void run (juce::Array<juce::File> files, juce::StringArray messagesSoFar = {})
    {
        if (files.isEmpty() || isInstalling())
            return;
        juce::StringArray names;
        for (const auto& f : files)
            names.add (f.getFileNameWithoutExtension());
        names_ = names.size() == 1 ? names[0] : juce::String (names.size()) + ui::u8 (" elementos");
    #if JUCE_ANDROID
        // Si aún no hay runtime de Windows, primero se descarga e instala, y luego continúa la instalación (para que no haya que buscar y pulsar 'Descargar runtime' por separado)
        if (! bridge::windowsProgramRunner().has_value() && bridge::setup::status().stage != bridge::setup::Stage::failed)
        {
            waitingFiles_ = std::move (files);
            messages_ = std::move (messagesSoFar);
            stage_ = Stage::preparing;
            bridge::setup::start (true);
            startTimer (500);
            timerCallback();
            return;
        }
    #endif
        messages_ = messagesSoFar;
        startMs_ = juce::Time::getMillisecondCounterHiRes();
        stage_ = Stage::installing;
        startTimer (1000); // Muestra el tiempo transcurrido (para que no parezca que se detuvo)
        thread_ = std::make_unique<InstallThread> (std::move (files),
            [weak = juce::WeakReference<PluginInstaller> (this)] (juce::StringArray results, juce::Array<juce::File> found)
            {
                if (auto* self = weak.get())
                    self->finished (results, found);
            });
        thread_->startThread();
        timerCallback();
    }

private:
    void changed() { if (onChange) onChange(); }

    void finished (const juce::StringArray& results, const juce::Array<juce::File>& found)
    {
        stopTimer();
        messages_.addArray (results);
        status_ = messages_.joinIntoString ("\n");
        stage_ = Stage::done;
        if (thread_ != nullptr)
            thread_->stopThread (2000); // Enviando notificación y terminando
        changed();
        if (onImported)
            onImported (found);
        if (onInstallersDone)
            onInstallersDone();
    }

    juce::String elapsed() const
    {
        const auto secs = (int) ((juce::Time::getMillisecondCounterHiRes() - startMs_) / 1000.0);
        return juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2);
    }

    void timerCallback() override
    {
        auto lines = messages_;
        if (waitingFiles_.isEmpty())
        {
            if (! isInstalling())
            {
                stopTimer();
                return;
            }
            lines.add (ui::u8 ("Instalando… (sin ventana, puede tardar varios minutos) · ") + elapsed() + ui::u8 (" transcurrido"));
            status_ = lines.joinIntoString ("\n");
            changed();
            return;
        }
        const auto st = bridge::setup::status();
        if (bridge::windowsProgramRunner().has_value() || st.stage == bridge::setup::Stage::ready || st.stage == bridge::setup::Stage::failed)
        {
            stopTimer();
            auto files = std::move (waitingFiles_);
            waitingFiles_.clear();
            if (st.stage == bridge::setup::Stage::failed)
                lines.add (ui::u8 ("No se pudo descargar el runtime de Windows: ") + st.message + ui::u8 (" · Intentaremos descomprimir solo lo que se pueda"));
            run (std::move (files), std::move (lines));
            return;
        }
        lines.add (ui::u8 ("Descargando primero el runtime para ejecutar plugins de Windows · Cuando termine, continuará la instalación — ") + bridge::setup::describe (st));
        status_ = lines.joinIntoString ("\n");
        changed();
    }

    static juce::String displayName (const juce::URL& url)
    {
    #if JUCE_ANDROID
        if (auto doc = juce::AndroidDocument::fromDocument (url); doc.hasValue())
            return doc.getInfo().getName();
    #endif
        return url.getFileName();
    }

    struct InstallThread : public juce::Thread
    {
        InstallThread (juce::Array<juce::File> f, std::function<void (juce::StringArray, juce::Array<juce::File>)> done)
            : juce::Thread ("PocketDAW installer"), files (std::move (f)), onDone (std::move (done)) {}

        void run() override
        {
            juce::StringArray results;
            juce::Array<juce::File> found;
            for (const auto& f : files)
            {
                if (threadShouldExit())
                    break;
                const auto r = plugin_import::runInstaller (f, [this] { return threadShouldExit(); });
                results.add (r.message);
                found.addArray (r.plugins);
            #if JUCE_ANDROID
                // Registro para pruebas/consultas (carpeta de archivos externos de la app: se puede obtener con adb)
                if (const juce::File ext ("/storage/emulated/0/Android/data/com.pocketdaw.app/files"); ext.isDirectory())
                    ext.getChildFile ("installer-" + juce::Time::getCurrentTime().formatted ("%H%M%S") + ".txt")
                        .replaceWithText (r.message + "\n" + r.log.joinIntoString ("\n"));
            #endif
                if (! r.ok)
                    for (const auto& line : r.log)
                        DBG (line);
                if (f.isAChildOf (folders::cache().getChildFile ("setup")))
                    f.deleteFile();
            }
            juce::MessageManager::callAsync ([done = onDone, results, found] { done (results, found); });
        }

        juce::Array<juce::File> files;
        std::function<void (juce::StringArray, juce::Array<juce::File>)> onDone;
    };

    std::unique_ptr<InstallThread> thread_;
    Stage stage_ = Stage::idle;
    juce::Array<juce::File> waitingFiles_;
    juce::StringArray messages_;
    juce::String status_, names_;
    double startMs_ = 0.0;

    JUCE_DECLARE_WEAK_REFERENCEABLE (PluginInstaller)
};

/** Página para añadir plugins (dentro de la hoja): solo hay que elegir un archivo y termina. Muestra el progreso de los tres pasos, la lista de lo recibido y la opción de eliminar.
El trabajo lo realiza PluginInstaller (continúa incluso si se cierra la hoja). */
class PluginImportPage : public juce::Component, public ui::SheetContent
{
public:
    explicit PluginImportPage (PluginInstaller shared = nullptr)
        : own_ (shared == nullptr ? std::make_unique<PluginInstaller>() : nullptr), installer_ (shared == nullptr ? *own_ : *shared)
    {
        info_.setText (ui::u8 ("Solo hay que elegir un archivo de instalación y la app hace el resto. Descarga la versión para Windows desde el sitio web del fabricante del plugin (.exe · .msi · .zip · .vst3).\n"
"Si colocas aquí archivos de licencia, el plugin los encontrará en la carpeta de descargas."),
                       juce::dontSendNotification);
        info_.setFont (theme::font (theme::type::label));
        info_.setColour (juce::Label::textColourId, theme::textDim);
        info_.setJustificationType (juce::Justification::topLeft);
        info_.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (info_);

        ui::style (pick_, ui::Variant::primary);
        pick_.onClick = [this] { pickFiles(); };
        addAndMakeVisible (pick_);
    #if ! JUCE_ANDROID
        ui::style (pickFolder_, ui::Variant::secondary);
        pickFolder_.onClick = [this] { pickFolder(); };
        addAndMakeVisible (pickFolder_);
    #endif

        status_.setFont (theme::font (theme::type::label));
        status_.setColour (juce::Label::textColourId, theme::text);
        status_.setJustificationType (juce::Justification::topLeft);
        status_.setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (status_);

        model_.owner = this; // Antes de que la lista pregunte el número de filas
        list_.setModel (&model_);
        list_.setRowHeight (theme::size::row);
        list_.setColour (juce::ListBox::backgroundColourId, theme::surface);
        list_.setOutlineThickness (0);
        addAndMakeVisible (list_);

        installer_.onChange = [safe = juce::Component::SafePointer<PluginImportPage> (this)]
        {
            if (safe != nullptr)
                safe->showStatus();
        };
        showStatus();
        refresh();
    }

    int preferredHeight (int) override { return 560; }

    void refresh()
    {
        files_ = plugin_import::installed();
        list_.updateContent();
        list_.repaint();
    }

    PluginInstaller& installer() { return installer_; }
    juce::Button& pickButton() { return pick_; }
    int numInstalled() const { return files_.size(); }
    juce::String status() const { return installer_.status(); }
    bool isInstalling() const { return installer_.isInstalling(); }
    void importUrls (const juce::Array<juce::URL>& urls) { installer_.importUrls (urls); }

    /** Tres pasos: Preparar Windows · Instalar · Colocar en nueva pista (0 = aún no, 1 = en progreso, 2 = terminado) */
    std::array<int, 3> steps() const
    {
        const auto stage = installer_.stage();
        const auto ready = bridge::windowsProgramRunner().has_value();
        const auto installing = stage == PluginInstaller::Stage::installing, done = stage == PluginInstaller::Stage::done;
        return { ready || installing || done ? 2 : stage == PluginInstaller::Stage::preparing ? 1 : 0, installing ? 1 : done ? 2 : 0, done ? 2 : 0 };
    }

    void paint (juce::Graphics& g) override
    {
        // Tres pasos: los terminados tienen un check, los en progreso tienen un punto relleno
        static const char* names[] = { "Preparar plugins de Windows (solo la primera vez)", "Instalar", "Colocar en nueva pista" };
        const auto state = steps();
        auto r = stepArea_;
        const auto h = r.getHeight() / 3;
        for (size_t i = 0; i < 3; ++i)
        {
            auto line = r.removeFromTop (h);
            auto dot = line.removeFromLeft (h).toFloat().withSizeKeepingCentre (20.0f, 20.0f);
            if (state[i] == 2)
            {
                g.setColour (theme::primary);
                g.fillEllipse (dot);
                juce::Path tick;
                tick.startNewSubPath (dot.getX() + 5.5f, dot.getCentreY() + 0.5f);
                tick.lineTo (dot.getX() + 8.8f, dot.getBottom() - 6.0f);
                tick.lineTo (dot.getRight() - 5.0f, dot.getY() + 6.5f);
                g.setColour (theme::onPrimary);
                g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
            {
                g.setColour (state[i] == 1 ? theme::primary : theme::outline);
                g.drawEllipse (dot.reduced (1.0f), 2.0f);
                if (state[i] == 1)
                    g.fillEllipse (dot.reduced (6.0f));
                g.setColour (state[i] == 1 ? theme::text : theme::textDim);
                g.setFont (theme::small (theme::type::caption, true));
                if (state[i] == 0)
                    g.drawText (juce::String ((int) i + 1), dot, juce::Justification::centred);
            }
            g.setColour (state[i] == 0 ? theme::textDim : theme::text);
            g.setFont (theme::font (theme::type::body, state[i] == 1));
            g.drawText (ui::u8 (names[i]), line.withTrimmedLeft (theme::space::s), juce::Justification::centredLeft, true);
        }
        g.setColour (theme::textDim);
        g.setFont (theme::font (theme::type::label, true));
        g.drawText (ui::u8 ("Plugins recibidos"), listTitle_, juce::Justification::bottomLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (theme::space::l, theme::space::m);
        const auto low = getHeight() < 330; // Teléfono en horizontal: reducir la descripción para que los botones y pasos se vean primero
        info_.setVisible (! low);
        if (! low)
        {
            info_.setBounds (r.removeFromTop (getWidth() < 460 ? 76 : 58));
            r.removeFromTop (theme::space::s);
        }
        auto buttons = r.removeFromTop (theme::size::control);
        if (pickFolder_.isVisible())
        {
            pickFolder_.setBounds (buttons.removeFromRight (buttons.getWidth() / 2 - theme::space::xs));
            buttons.removeFromRight (theme::space::s);
        }
        pick_.setBounds (buttons);
        r.removeFromTop (theme::space::m);
        stepArea_ = r.removeFromTop (28 * 3);
        r.removeFromTop (theme::space::s);
        status_.setBounds (r.removeFromTop (status_.getText().isEmpty() ? 0 : 44));
        listTitle_ = r.removeFromTop (theme::space::xl);
        list_.setBounds (r);
    }

private:
    void showStatus()
    {
        // Los registros largos muestran solo las últimas dos líneas (las anteriores son trabajo pasado)
        auto lines = juce::StringArray::fromLines (installer_.status());
        lines.removeEmptyStrings();
        if (lines.size() > 2)
            lines.removeRange (0, lines.size() - 2);
        status_.setText (lines.joinIntoString ("\n"), juce::dontSendNotification);
        pick_.setEnabled (! installer_.isBusy());
        refresh();
        resized();
        repaint();
    }

    void pickFiles()
    {
        chooser_ = std::make_unique<juce::FileChooser> (ui::u8 ("Archivo de plugin"), juce::File(), "*");
        chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::canSelectMultipleItems,
                               [safe = juce::Component::SafePointer<PluginImportPage> (this)] (const juce::FileChooser& fc)
                               {
                                   if (safe != nullptr && ! fc.getURLResults().isEmpty())
                                       safe->importUrls (fc.getURLResults());
                               });
    }

    void pickFolder()
    {
        chooser_ = std::make_unique<juce::FileChooser> (ui::u8 ("Carpeta de paquete VST3"));
        chooser_->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                               [safe = juce::Component::SafePointer<PluginImportPage> (this)] (const juce::FileChooser& fc)
                               {
                                   if (safe != nullptr && ! fc.getURLResults().isEmpty())
                                       safe->importUrls (fc.getURLResults());
                               });
    }

    struct Model : public juce::ListBoxModel
    {
        PluginImportPage* owner = nullptr;

        int getNumRows() override { return owner != nullptr ? owner->files_.size() : 0; }

        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            // ListBox llama a dibujar más filas vacías de las que hay en la lista (números mayores que el número de filas)
            if (owner == nullptr || ! juce::isPositiveAndBelow (row, owner->files_.size()))
                return;
            const auto f = owner->files_[row];
            g.setColour (theme::text);
            g.setFont (theme::font (theme::type::body));
            g.drawText (f.getFileName(), theme::space::m, 0, w - 120, h, juce::Justification::centredLeft, true);
            g.setColour (theme::textDim);
            g.setFont (theme::small (theme::type::caption));
            g.drawText (bridge::archLabel (bridge::archOfPlugin (f)), w - 230, 0, 120, h, juce::Justification::centredRight);
            g.setColour (theme::red);
            g.setFont (theme::font (theme::type::label, true));
            // Los instalados dentro de Wine no se eliminan, solo se quitan de la lista
            g.drawText (plugin_import::isAppCopy (f) ? juce::String::fromUTF8 ("Eliminar") : juce::String::fromUTF8 ("Quitar"),
                        w - 96, 0, 84, h, juce::Justification::centredRight);
            g.setColour (theme::separator);
            g.fillRect (theme::space::m, h - 1, w - theme::space::m * 2, 1);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (owner == nullptr || ! juce::isPositiveAndBelow (row, owner->files_.size()) || e.x < owner->list_.getWidth() - 110)
                return;
            const auto f = owner->files_[row];
            if (plugin_import::isAppCopy (f))
            {
                f.isDirectory() ? f.deleteRecursively() : f.deleteFile();
                owner->installer_.setStatus (f.getFileName() + ui::u8 (" eliminado"));
            }
            else
            {
                bridge::forgetPluginLocation (f);
                owner->installer_.setStatus (f.getFileName() + ui::u8 (" quitado de la lista (el archivo instalado permanece)"));
            }
            owner->refresh();
            if (owner->installer_.onImported)
                owner->installer_.onImported ({});
        }
    };

    std::unique_ptr<PluginInstaller> own_;
    PluginInstaller& installer_;
    juce::Label info_, status_;
    juce::TextButton pick_ { ui::u8 ("Elegir archivo de instalación") }, pickFolder_ { ui::u8 ("Elegir carpeta VST3") };
    juce::ListBox list_;
    juce::Rectangle<int> stepArea_, listTitle_;
    juce::Array<juce::File> files_;
    Model model_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

/** Barra que aparece en la parte inferior de la pantalla durante la instalación (muestra el progreso incluso si se cierra la hoja y se hace otra cosa). Tocar = volver a abrir la pantalla de instalación. */
class InstallProgressBar : public juce::Component, private juce::Timer
{
public:
    explicit InstallProgressBar (PluginInstaller& i) : installer_ (i) { startTimerHz (2); }

    std::function<void()> onOpen;

    /** Si la hoja de instalación está abierta, la barra no es necesaria */
    std::function<bool()> sheetOpen;

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onOpen)
            onOpen();
    }

    void parentSizeChanged() override { place(); }
    void visibilityChanged() override { place(); }

    void place()
    {
        if (auto* p = getParentComponent())
            setBounds (p->getLocalBounds().withSizeKeepingCentre (juce::jmin (520, p->getWidth() - 32), 44).withY (p->getHeight() - 44 - 88 - 56));
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds();
        g.setColour (theme::surfaceHigh);
        g.fillRoundedRectangle (r.toFloat(), 14.0f);
        // Tarea sin fin conocido: tres puntos se iluminan en secuencia
        auto dots = r.removeFromLeft (52).toFloat();
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (theme::primary.withAlpha (i == phase_ % 3 ? 1.0f : 0.35f));
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ dots.getX() + 18.0f + (float) i * 11.0f, dots.getCentreY() }));
        }
        g.setColour (theme::text);
        g.setFont (theme::font (theme::type::label, true));
        g.drawText (installer_.headline(), r.withTrimmedRight (theme::space::m), juce::Justification::centredLeft, true);
    }

private:
    void timerCallback() override
    {
        const auto on = installer_.isBusy() && ! (sheetOpen != nullptr && sheetOpen());
        if (on != isVisible())
            setVisible (on);
        if (on)
        {
            ++phase_;
            repaint();
        }
    }

    PluginInstaller& installer_;
    int phase_ = 0;
};

} // namespace pd
