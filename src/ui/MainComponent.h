#pragma once
#include "StemSplitSheet.h"
#include "TouchMargin.h"
#include  <juce_opengl/juce_opengl.h >
#include  "../engine/Session.h "
#include  "FileTransfer.h "
#include  "../input/Actions.h "
#include  "ControlBar.h "
#include  "EditorPanel.h "
#include  "KeyboardPanel.h "
#include  "MixerView.h "
#include  "PluginsArea.h "
#include  "ProjectBrowser.h "
#include  "HomeScreen.h "
#include  "ThumbBar.h "
#include  "ExpressionStrip.h "
#include  "InputMode.h "
#include  "Haptics.h "
#include  "SidePanels.h "
#include  "SoundPreview.h "
#include  "TracksArea.h "
#include  "ViewBar.h "
#include  "FloatingWindow.h "
#include  "LicenceNotices.h "
#include  "Motion.h "
#include  "MidiLearnUi.h "
#include  "Guide.h "
#include  "PluginImport.h "

namespace pd
{

/** Disposición de la pantalla de trabajo.
  ┌ Barra de control (Proyecto · Deshacer · Transporte · LCD · Bucle · Metrónomo · Configuración) ┐
  │ [Navegador/Inspector] │ Área de Pistas (Barra de menú + Pistas)                         │
  │                     ├─ Asa (Arrastrar para cambiar altura, Tocar = Maximizar) ──────────────────┤
  │                     │ Área inferior: Editor · Plugins · Mezclador · Teclado (uno de ellos)       │
  └ Barra de vista (Navegador · Inspector | Editor · Plugins · Mezclador · Teclado) ─────────┘
Los atajos de teclado se convierten aquí en Actions y se envían a la última área tocada (Pistas o Editor). */
class MainComponent : public juce::Component, public juce::DragAndDropContainer, public ActionTarget, private Session::Listener, private juce::Timer
{
public:
enum class Panel { none, editor, plugins, mixer, keyboard };
enum class Side { none, browser, inspector };
explicit MainComponent (Session&);
 /** Se llama a esto para que la ventana reconstruya toda la pantalla cuando cambia el estilo. */
 std::function<void()> onRestyle;
 ~MainComponent() override;
 bool perform (Action) override;
 bool keyPressed (const juce::KeyPress&) override;
 /** Al tocar un espacio vacío, JUCE da el foco al primer componente que 'acepta foco' dentro de ese área. Si es un campo de texto,
     el teclado en pantalla se abre automáticamente (antes, solo deslizar el dedo en el inicio activaba 'Buscar proyecto').
     El campo de texto solo debe recibir foco al ser presionado directamente: al tocar un espacio vacío, el foco sube a esta pantalla (y el teclado se cierra). */
 std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override
 {
     struct NoAutoTextFocus : juce::KeyboardFocusTraverser
     {
         juce::Component* getDefaultComponent (juce::Component* parent) override
         {
             auto* c = juce::KeyboardFocusTraverser::getDefaultComponent (parent);
             return dynamic_cast<juce::TextEditor*> (c) != nullptr ? nullptr : c;
         }
     };
     return std::make_unique<NoAutoTextFocus>();
 }
 void paint (juce::Graphics&) override;
 void paintOverChildren (juce::Graphics&) override;
 void resized() override;
 void mouseDown (const juce::MouseEvent&) override;
 void mouseDrag (const juce::MouseEvent&) override;
 void mouseDoubleClick (const juce::MouseEvent&) override;
 void mouseUp (const juce::MouseEvent&) override;
 void showPanel (Panel);
 void hidePanel() { showPanel (Panel::none); }
 bool isPanelVisible() const { return panel_ != Panel::none; }
 Panel currentPanel() const { return panel_; }
 void showSide (Side);
 Side currentSide() const { return side_; }
 /** Ventana superpuesta en la pantalla (edición completa de plugins, etc.). nullptr para cerrar. */
 void showOverlay (std::unique_ptr<juce::Component>);
 /** Botón atrás de Android. Devuelve true si se ha manejado. */
 bool backPressed();
 /** Hoja de configuración de audio (superposición dentro de la app). */
 void showAudioSettings();
 /** Hoja de configuración (engranaje). */
 void showSettingsMenu();
 // ---- Para pruebas ----
 TracksArea& tracksArea() { return tracks_; }
 ArrangeView& arrange() { return tracks_.arrange(); }
 StemProgressBar& stemProgressBar() { return stemProgress_; }
 /** Activar márgenes táctiles (TouchMargin): activado por defecto en Android, se activa en pruebas en PC. */
 void setTouchMargins (bool on) { touchMargins_ = on; if (on) ui::TouchMargin::installAll (*this); }
 EditorPanel& editorPanel() { return editor_; }
 PianoRoll& pianoRoll() { return editor_.roll(); }
 MixerView& mixer() { return mixer_; }
 PluginsArea& pluginsArea() { return plugins_; }
 BrowserPanel& browser() { return browser_; }
 KeyboardPanel& keyboardPanel() { return keyboard_; }
 InspectorPanel& inspector() { return inspector_; }
 ControlBar& controlBar() { return controlBar_; }
 InputModeTracker& inputMode() { return inputMode_; }
 ViewBar& viewBar() { return viewBar_; }
 ThumbBar& thumbBar() { return thumbBar_; }
 ExpressionStrip& expressionStrip() { return expressionStrip_; }
 /** Hoja de proyecto (Lista · Nuevo · Abrir · Guardar · Importar · Exportar). */
 void showProjects();
 /** Pantalla de inicio (Lista de proyectos · Crear nuevo). La canción en curso se guarda y la reproducción se detiene. */
 void showHome();
 /** Captura la imagen de vista previa del proyecto actual (para la tarjeta de la pantalla de inicio). */
 void captureThumbnail();
 /** Cierra la pantalla de inicio y vuelve a la pantalla de trabajo. */
 void closeHome();
 bool homeShown() const { return home_ != nullptr && home_->isVisible(); }
 HomeScreen* home() { return home_.get(); }
 /** Ventana "Añadir pista" (botón +). */
 void showAddTrack();
 /** Lista de cambios de tempo y tonalidad del proyecto (pista global). */
 void showTempoTrack();
 void showWhatsNew(); // Novedades
 /** Si es la primera vez que se abre después de una actualización, recomienda ver las 'Novedades' (una sola vez). */
 void offerWhatsNew();
 void showSync(); // Sincronizar con otros dispositivos (Ableton Link)
 void showTempoPad(); // Tempo: Escribir · Ajustar uno a uno · Marcar el tempo
 /** Hoja para elegir acordes en la pista de acordes (índice -1 = nuevo acorde en ese compás). */
 void showChordSheet (double beat, int index);
 /** Hoja de envíos de bus de la pista (incluye creación de buses libres). */
 void showBusSends (te::AudioTrack&);
 void showSessionPlayer (te::MidiClip&);
 void showStemSplit (te::AudioClipBase&);
 /** Detectar y ajustar la velocidad de la región de audio (seguir tempo del proyecto o de la región). */
 void showClipTempo (te::AudioClipBase&);
 /** Abre el efecto del bus en la pantalla de plugins. */
 void openEffect (te::AudioTrack&, const juce::String& id);
 void openBus (Session::Bus);
 /** Abre y procesa lo recibido de otra app: dirección tras iniciar sesión · audio · archivos de plugins. */
 void openShared (const juce::StringArray&);
 void importSharedSounds (const juce::StringArray& uris);
 /** Archivos como canción: en la pantalla de inicio crea una nueva, si ya se está creando se añade a esa (las canciones de otros DAW siempre se abren por separado). after: después de leer todo */
 void openSongs (const juce::Array<juce::File>&, std::function<void()> after);
 /** Hoja para añadir plugins: solo hay que elegir el archivo de instalación y se prepara, instala y añade a la pista automáticamente. */
 void showPluginImport (const juce::StringArray& sharedFiles = {});
 /** Añade el plugin recién instalado a una nueva pista (si es un solo instrumento lo hace directamente, si son varios abre una lista). */
 void pluginsReady (const juce::Array<juce::PluginDescription>&);
 PluginInstaller& pluginInstaller() { return installer_; }
 /** Puente de PC (ejecutar en PC con iLok, etc.) */
 void showPcBridge();
 /** Asistente de masterización (menú "Masterizar" del master del mezclador · menú de exportación del proyecto). */
 void showMastering();
 /** Hoja de exportación a audio. */
 void showExport();
 /** Lista de tutoriales · Iniciar uno · Detener. */
 void showGuides();
 void startGuide (const juce::String& id);
 void endGuide();
 GuideOverlay* guideOverlay() { return guide_.get(); }
 juce::Component* overlay() { return overlay_.get(); }
 bool isMaximized() const { return maximized_; }
 /** En pantallas pequeñas, la pantalla de plugins está usando toda la ventana en solitario */
 bool pluginHasWholeWindow() const { return soloPlugin(); }
 bool isRenderingWithGpu() const { return gl_.isAttached(); }
 /** La app pasó a segundo plano / volvió. Suelta el renderizado por GPU antes de que la pantalla desaparezca (App::suspended). */
 void setAway (bool away);
 bool isAway() const { return away_; }
 /** Prueba: mantiene el renderizado por GPU incluso al ir a segundo plano (como hasta la 0.21. El escenario 8 soporta ambos). */
 static bool keepGpuWhenAway;
 void toggleMaximized() { setMaximized (! maximized_); }
 /** Asa entre las pistas superiores y el área inferior (también se usa en pruebas). */
 juce::Rectangle<int> handleArea() const;
private:
/** Cuando un campo de texto tiene el foco, al tocar en otro lugar (espacio vacío que no acepta foco · imagen · lista) el foco se devuelve a esta pantalla para
cerrar el teclado en pantalla. JUCE mantiene el foco si el padre del elemento tocado contiene el campo de texto. */
struct DropTextFocus : juce::MouseListener
{
explicit DropTextFocus (MainComponent& m) : main (m) { juce::Desktop::getInstance().addGlobalMouseListener (this); }
~DropTextFocus() override { juce::Desktop::getInstance().removeGlobalMouseListener (this); }
void mouseDown (const juce::MouseEvent& e) override
{
auto focused = juce::Component::getCurrentlyFocusedComponent();
auto* text = dynamic_cast<juce::TextEditor*> (focused);
auto* hit = e.eventComponent;
if (text == nullptr || hit == nullptr || hit == text || text->isParentOf (hit) || ! main.isParentOf (hit))
return;
if (dynamic_cast<juce::TextEditor*> (hit) != nullptr)
return;
main.grabKeyboardFocus();
}
MainComponent& main;
};
DropTextFocus dropTextFocus_ { *this };
/** Notifica si el sonido se interrumpe durante varios segundos durante la reproducción (cada 1 segundo). */
 void watchDropouts();
 int lastXruns_ = -1, dropoutSeconds_ = 0;
 double lastDropoutNotice_ = -1.0e9;
 void selectionChanged() override { browser_.focusChanged(); }
 void editReplaced() override { browser_.projectReplaced(); repaint(); }
 void updateVisibility();
 /** Si la pantalla es baja y ancha (como un teléfono en horizontal), convierte la barra de vista en un riel vertical a la izquierda (gana espacio vertical equivalente a la altura de la barra inferior). */
 bool railMode() const { return getHeight() < 520 && getWidth() >= getHeight() * 1.45; }
 juce::Rectangle<int> middleArea() const;
 /** En pantallas bajas (teléfono en horizontal) cuando se ve la pantalla de plugins en grande: oculta todas las barras y ocupa toda la ventana. */
 bool soloPlugin() const;
 /** Ancho de la barra del pulgar (0 si está desactivada o es estrecha como un teléfono en vertical) y su lado de acoplamiento. */
 int thumbWidth() const;
 bool thumbOnRight() const;
 int sideWidth() const;
 /** Si hay una ventana superpuesta, oculta la pantalla de plugins acoplada (la pantalla OpenGL se ve a través de lo dibujado encima),
     y en Android, la pantalla de la app se renderiza con GPU solo cuando la pantalla de plugins OpenGL no es visible.
     Para evitar que dos pantallas OpenGL se superpongan, siempre se sigue el orden: 'soltar → cambiar visibilidad → acoplar'. */
 void updateCovering();
 void updateRenderer() { updateCovering(); }
 bool coveredNow() const;
 bool wantsGpu();
 void dropGpuIfNeeded();
 void setMaximized (bool);
 Session& session_;
 KeyMap keyMap_ = KeyMap::defaults();
 ControlBar controlBar_;
 ViewBar viewBar_;
 ThumbBar thumbBar_;
 ExpressionStrip expressionStrip_;
 /** Diagnóstico táctil (activado en configuración): registra en la parte superior a qué componente fue cada evento de dedo o ratón. */
 struct TouchProbe : public juce::Component
 {
     TouchProbe() { setInterceptsMouseClicks (false, false); setAlwaysOnTop (true); }
     void mouseDown (const juce::MouseEvent& e) override { note ("down", e); }
     void mouseDrag (const juce::MouseEvent& e) override { if (++drags_ % 8 == 0) note ("drag", e); }
     void mouseUp (const juce::MouseEvent& e) override { note ("up", e); }
     void note (const char* what, const juce::MouseEvent& e)
     {
         juce::String line;
         line << what << (e.source.isTouch() ? " touch#" + juce::String (e.source.getIndex()) : juce::String (" mouse")) << "  "
              << typeid (*e.eventComponent).name() << " '" << e.eventComponent->getName() << "'  "
              << e.getScreenPosition().toString();
         lines_.add (line);
         while (lines_.size() > 6)
             lines_.remove (0);
         repaint();
     }
     void paint (juce::Graphics& g) override
     {
         g.fillAll (juce::Colours::black.withAlpha (0.75f));
         g.setColour (juce::Colours::white);
         g.setFont (theme::small (12.0f));
         g.drawMultiLineText (lines_.joinIntoString ("\n"), 8, 16, getWidth() - 16);
     }
     juce::StringArray lines_;
     int drags_ = 0;
 };
 std::unique_ptr<TouchProbe> touchProbe_;
public:
/** Activar y desactivar el diagnóstico táctil (sigue el valor de la configuración). */
void updateTouchDiagnostics();
private:
TracksArea tracks_;
EditorPanel editor_;
PluginsArea plugins_;
MixerView mixer_;
KeyboardPanel keyboard_;
BrowserPanel browser_;
haptics:: MetronomePulse pulse_; // Vibración del metrónomo
ui::FoldStrip thumbStrip_ { {}, icons::Kind::chevronRight }; // Barra del pulgar plegada (borde lateral)
ui::Snackbar snackbar_;
StemProgressBar stemProgress_ { session_  };
SoundPreview addedPreview_ { session_ }; // Reproduce brevemente el sonido elegido en "Añadir pista"
PluginInstaller installer_;
InstallProgressBar installProgress_ { installer_ };
#if JUCE_ANDROID
bool touchMargins_ = true;
#else
bool touchMargins_ = juce::SystemStats::getEnvironmentVariable ( "PD_TOUCH_MARGINS ", {}).isNotEmpty();
#endif
MidiLearnBanner learnBanner_ { session_ };
bool thumbFolded_ = false;
public:
void setThumbFolded (bool);
/** Notificación breve en la parte inferior. */
void notify (const juce::String & text) { snackbar_.show (text); }
int freezeTicks_ = 0;
InputModeTracker inputMode_;
int bottomRowHeight() const;
ui::Snackbar & snackbar() { return snackbar_; }
MidiLearnBanner & midiLearnBanner() { return learnBanner_; }
/** Desacoplar Splice en ventana pequeña / Volver a acoplar. */
void popOutSplice();
void dockSplice();
ui::FloatingWindow spliceWindow() { return spliceWindow_.get(); }
bool sideShown (Side s) const { return side_ == s; }
/** Aviso de licencia para instrumentos usados por primera vez (una vez por grupo, con opción 'no volver a mostrar'). Devuelve true si se mostró. */
 bool checkFirstUseNotices();
 bool firstUseNoticesEnabled_ = true; // Se desactiva en pruebas para evaluar por separado
 /** Mientras se arrastra un sample, la ventana pequeña de Splice se vuelve semitransparente y permite el paso del toque (para poder soltarlo en una pista debajo de la ventana). */
 void dragOperationStarted (const juce::DragAndDropTarget::SourceDetails&) override
 {
     if (spliceWindow_ != nullptr)
     {
         spliceWindow_->setAlpha (0.35f);
         spliceWindow_->setInterceptsMouseClicks (false, false);
     }
 }
 void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override
 {
     if (spliceWindow_ != nullptr)
     {
         spliceWindow_->setAlpha (1.0f);
         spliceWindow_->setInterceptsMouseClicks (true, true);
     }
 }
 juce::Rectangle<int> floatingSpliceBounds() const;
 bool thumbFolded() const { return thumbFolded_; }
 ui::FoldStrip& thumbStrip() { return thumbStrip_; }
private:
void timerCallback() override;
/** Cuando el sistema solicita reducir el uso de memoria (onTrimMemory). level: valor TRIM_MEMORY_* de Android. */
void releaseMemory (int level);
ui::ScrollGuard scrollGuard_;
InspectorPanel inspector_;
InspectorView inspectorView_ { inspector_ };
std::unique_ptr<juce::Component> overlay_;
std::unique_ptr<GuideOverlay> guide_;
std::unique_ptr<HomeScreen> home_;
bool workSeen_ = false;
std::unique_ptr<ui::FloatingWindow> spliceWindow_;
void raiseFloating();
juce::OpenGLContext gl_;
/* Eleva la prioridad del hilo de renderizado por GPU al nivel de renderizado de pantalla (Android).
Si se deja en la prioridad predeterminada, el planificador lo asigna a un núcleo pequeño, lo que hace que un solo fotograma tarde cientos de ms y, durante ese tiempo,
el hilo de mensajes (procesamiento táctil) también se bloquea. */
struct RenderPriority final : juce::OpenGLRenderer
{
void newOpenGLContextCreated() override { raised = false; }
void renderOpenGL() override;
void openGLContextClosing() override {}
bool raised = false;
} renderPriority_;
void renderProbeTick();
int probePhase_ = 0, probeStep_ = 0;
bool probeForceSoftware_ = false;
bool away_ = false;
double probeSum_[2] {}, probeMax_[2] {}, probeFrame_[2] {};
double hapticLatencyMs_ = -1.0;
juce::String shownRecordError_;
FileTransfer transfer_ { session_ };
void report (bool ok, const juce::String& message);
Panel panel_ = Panel::editor;
 Side side_ = Side::none;
 // Movimiento de apertura y cierre: 0 = cerrado, 1 = totalmente abierto. Mientras se cierra, sigue dibujando lo que se veía justo antes
 ui::Tween panelOpen_ { 1.0f }, sideOpen_ { 0.0f }, panelFade_ { 1.0f };
 Panel shownPanel_ = Panel::editor;
 Side shownSide_ = Side::none;
 ui::RippleLayer ripple_;
 int fullSideWidth() const;
 void applyShown();
 float panelFraction_ = 0.46f;
 float fractionBeforeDetail_ = 0.0f;
 bool maximized_ = false, autoMaximized_ = false;
 /** Teléfono en horizontal: como la altura es insuficiente, la pantalla de edición de notas, el mezclador y un instrumento o efecto abierto ocupan toda la pantalla desde el principio (al tocar el asa, se divide con las pistas).
     La lista de plugins se mantiene dividida: es una pantalla para seleccionar pistas. */
 bool phoneSideways() const { return getHeight() < 420 && getWidth() > getHeight(); }
 bool wantsWholePhone (Panel p) const { return p == Panel::editor || p == Panel::mixer || (p == Panel::plugins && plugins_.detail() != nullptr); }
 bool splitSideways_ = false; // En el teléfono en horizontal, el usuario lo dividió manualmente con las pistas (se mantiene así al girar)
 bool wasSideways_ = false, fillsPhone_ = false; // fillsPhone_: se agrandó automáticamente al girar (diferente a si el usuario lo agrandó con el asa)
 void fitPanelToPhone();
 float dragStartFraction_ = 0.0f;
 bool draggingHandle_ = false;
 enum class Area { arrange, editor } lastArea_ = Area::arrange;
 // Para que sea fácil de agarrar con el dedo (en pantallas grandes es más delgada, el área de agarre es 10px más ancha arriba y abajo)
 static int handleHeight() { return theme::density::pick (20, 14); }
};
} // namespace pd
