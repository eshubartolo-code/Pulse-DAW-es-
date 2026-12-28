#pragma once

#include "ProjectBrowser.h"
#include "Icons.h"
#include "Guide.h"

namespace pd
{

/** Una casilla de "Nuevo proyecto" en la pantalla de inicio: muestra en pequeñas filas qué pistas contiene. */
class TemplateTile : public juce::Button
{
public:
    TemplateTile (const juce::String& title, const juce::String& caption, juce::Array<juce::Colour> rows)
        : juce::Button (title), caption_ (caption), rows_ (std::move (rows))
    {
        setWantsKeyboardFocus (false);
        setTooltip (title + " - " + caption);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        theme::drawCard (g, r, down ? theme::raisedHi : over ? theme::raised.brighter (0.06f) : theme::raised, theme::corner::card);

        auto inner = r.reduced ((float) theme::space::m);
        // Vista previa de pistas: una fila por color, como barras de región redondeadas (canción vacía = una fila de puntos)
        auto preview = inner.removeFromTop (inner.getHeight() * 0.42f);
        if (rows_.isEmpty())
        {
            g.setColour (theme::lineStrong);
            const auto y = preview.getCentreY();
            for (float x = preview.getX(); x < preview.getRight(); x += 10.0f)
                g.fillRoundedRectangle (x, y - 1.5f, 6.0f, 3.0f, 1.5f);
        }
        else
        {
            const auto rowH = juce::jmin (10.0f, preview.getHeight() / (float) rows_.size() - 3.0f);
            const auto total = (rowH + 3.0f) * (float) rows_.size() - 3.0f;
            auto y = preview.getCentreY() - total / 2.0f;
            for (int i = 0; i < rows_.size(); ++i, y += rowH + 3.0f)
            {
                // Disposición de regiones distinta por fila (patrón fijo: igual cada vez que se dibuja)
                const float starts[] = { 0.0f, 0.0f, 0.25f, 0.5f };
                const float lengths[] = { 1.0f, 0.5f, 0.75f, 0.5f };
                const auto s = starts[i % 4], l = lengths[(i * 3 + 1) % 4];
                g.setColour (rows_[i]);
                g.fillRoundedRectangle (preview.getX() + preview.getWidth() * s, y,
                                        preview.getWidth() * juce::jmin (l, 1.0f - s), rowH, juce::jmin (3.0f, rowH / 2.0f));
            }
        }

        inner.removeFromTop ((float) theme::space::s);
        g.setColour (theme::text);
        g.setFont (theme::font (theme::type::body, true));
        g.drawText (getName(), inner.removeFromTop (20.0f), juce::Justification::centredLeft, true);
        g.setColour (theme::textDim);
        g.setFont (theme::small (theme::type::caption));
        g.drawFittedText (caption_, inner.toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }

private:
    juce::String caption_;
    juce::Array<juce::Colour> rows_;
};

/** Tarjeta "Continuar": el proyecto abierto ahora mismo, en grande. Toque = pantalla de trabajo. */
class ContinueCard : public juce::Component
{
public:
    ContinueCard()
    {
        ui::style (open_, ui::Variant::primary);
        ui::style (export_, ui::Variant::secondary);
        addAndMakeVisible (open_);
        addAndMakeVisible (export_);
        addAndMakeVisible (more_);
        open_.onClick = [this] { if (onOpen) onOpen(); };
        export_.onClick = [this] { if (onExport) onExport(); };
        more_.onClick = [this] { if (onMore) onMore(); };
        more_.setTooltip (ui::u8 ("Renombrar · Duplicar · Eliminar"));
    }

    std::function<void()> onOpen, onExport, onMore;
    juce::TextButton& openButton() { return open_; }
    juce::TextButton& exportButton() { return export_; }
    IconButton& moreButton() { return more_; }

    void setProject (const juce::File& f, const Session::ProjectInfo& info)
    {
        file_ = f;
        info_ = info;
        shot_ = thumbs::load (f);
        repaint();
    }

    bool isCompact() const { return getWidth() < 560; }
    bool hasPreview() const { return shot_.isValid(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        theme::drawCard (g, r, theme::raised, theme::corner::card);

        auto inner = getLocalBounds().reduced (theme::space::l);
        if (isCompact())
            inner.removeFromBottom (theme::size::control + theme::space::m);
        else
            inner.removeFromRight (buttonsWidth() + theme::space::l);

        // Vista previa: captura de la pantalla de trabajo (si no hay, banda de color de pistas) + BPM
        auto strip = inner.removeFromLeft (juce::jmin (inner.getWidth() / 3, 240)).toFloat();
        thumbs::drawPreview (g, strip, shot_, info_, 10.0f);
        inner.removeFromLeft (theme::space::l);

        g.setColour (theme::textDim);
        g.setFont (theme::small (theme::type::label));
        auto text = inner;
        g.drawText (ui::u8 ("Continuar el trabajo"), text.removeFromTop (18), juce::Justification::centredLeft, true);
        g.setColour (theme::text);
        g.setFont (theme::font (theme::type::headline, true));
        g.drawText (file_.getFileNameWithoutExtension(), text.removeFromTop (30), juce::Justification::centredLeft, true);
        text.removeFromTop (theme::space::xs);
        g.setColour (theme::textDim);
        g.setFont (theme::small (theme::type::label));
        juce::String meta;
        meta << ProjectCard::whenText (file_.getLastModificationTime()) << ui::u8 ("  ·  Pistas ") << info_.tracks;
        if (info_.bpm > 0.0)
            meta << ui::u8 ("  ·  ") << thumbs::bpmText (info_.bpm);
        g.drawText (meta, text.removeFromTop (18), juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (theme::space::l);
        if (isCompact())
        {
            auto row = r.removeFromBottom (theme::size::control);
            more_.setBounds (row.removeFromRight (theme::size::control));
            row.removeFromRight (theme::space::s);
            const auto w = (row.getWidth() - theme::space::s) / 2;
            open_.setBounds (row.removeFromLeft (w));
            row.removeFromLeft (theme::space::s);
            export_.setBounds (row);
            return;
        }
        auto col = r.removeFromRight (buttonsWidth()).withSizeKeepingCentre (buttonsWidth(), theme::size::control);
        more_.setBounds (col.removeFromRight (theme::size::control));
        col.removeFromRight (theme::space::s);
        export_.setBounds (col.removeFromRight (110));
        col.removeFromRight (theme::space::s);
        open_.setBounds (col);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onOpen)
            onOpen();
    }

private:
    static int buttonsWidth() { return 150 + theme::space::s + 110 + theme::space::s + theme::size::control; }

    juce::File file_;
    Session::ProjectInfo info_;
    juce::Image shot_;
    juce::TextButton open_ { ui::u8 ("Continuar") }, export_ { ui::u8 ("Exportar") };
    IconButton more_ { "More", icons::Kind::more };
};

/** Para quien abre la app por primera vez: le lleva a un tutorial para hacer su primera canción en 5 minutos. Una vez hecho o cerrado, no vuelve a salir. */
class WelcomeCard : public juce::Component
{
public:
    WelcomeCard()
    {
        ui::style (start_, ui::Variant::primary);
        addAndMakeVisible (start_);
        addAndMakeVisible (close_);
        start_.onClick = [this] { if (onStart) onStart(); };
        close_.onClick = [this] { settings::setFlag ("welcomeClosed", true); if (onClose) onClose(); };
    }

    std::function<void()> onStart, onClose;
    juce::Button& startButton() { return start_; }
    juce::Button& closeButton() { return close_; }
    static bool wanted() { return ! settings::flag ("welcomeClosed") && ! guide::finished ("song"); }

    void paint (juce::Graphics& g) override
    {
        theme::drawCard (g, getLocalBounds().toFloat(), theme::primaryContainer, theme::corner::card);
        auto r = getLocalBounds().reduced (theme::space::l, theme::space::m).withTrimmedRight (start_.getWidth() + close_.getWidth() + theme::space::m);
        g.setColour (theme::onPrimaryContainer);
        g.setFont (theme::font (theme::type::title, true));
        r = r.withSizeKeepingCentre (r.getWidth(), 46);
        g.drawText (ui::u8 ("¿Primera vez?"), r.removeFromTop (24), juce::Justification::centredLeft, true);
        g.setFont (theme::font (theme::type::label));
        g.drawText (ui::u8 ("Pulsa los botones uno a uno y tendrás tu primera canción en 5 minutos"), r, juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (theme::space::s, 0);
        close_.setBounds (r.removeFromRight (theme::size::touch).withSizeKeepingCentre (theme::size::touch, theme::size::touch));
        start_.setBounds (r.removeFromRight (getWidth() < 420 ? 84 : 104).withSizeKeepingCentre (getWidth() < 420 ? 84 : 104, theme::size::control));
    }

private:
    juce::TextButton start_ { ui::u8 ("Empezar") };
    IconButton close_ { ui::u8 ("Cerrar"), icons::Kind::close };
};

/** Pantalla de inicio: al abrir la app se empieza aquí.
    De arriba abajo: Continuar el trabajo · Nuevo proyecto (plantillas) · Todos los proyectos (buscar · ordenar · tarjetas). Al elegir un proyecto se va a la pantalla de trabajo.
    Se vuelve con el botón de inicio de la pantalla de trabajo (sitio de ≡) o con Atrás (al volver se guarda). */
class HomeScreen : public juce::Component
{
public:
    explicit HomeScreen (Session& s) : session_ (s)
    {
        setOpaque (true);

        title_.setText ("Pulse", juce::dontSendNotification);
        title_.setFont (theme::font (theme::type::headline, true));
        title_.setColour (juce::Label::textColourId, theme::text);
        addAndMakeVisible (title_);

        ui::style (guides_, ui::Variant::ghost);
        guides_.onClick = [this] { if (onGuides) onGuides(); };
        guides_.setTooltip (ui::u8 ("Te guía paso a paso señalando los botones de la pantalla"));
        addAndMakeVisible (guides_);
        welcome_.onStart = [this] { if (onFirstSong) onFirstSong(); };
        welcome_.onClose = [this] { layoutBody(); };
        body_.addChildComponent (welcome_);
        ui::style (audio_, ui::Variant::ghost);
        audio_.onClick = [this] { if (onAudioSettings) onAudioSettings(); };
        settings_.onClick = [this] { if (onSettings) onSettings(); };
        settings_.setTooltip (ui::u8 ("Ajustes"));
        addAndMakeVisible (audio_);
        addAndMakeVisible (settings_);

        view_.setViewedComponent (&body_, false);
        view_.setScrollBarsShown (true, false);
        view_.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::all);
        view_.setScrollBarThickness (6);
        addAndMakeVisible (view_);

        continue_.onOpen = [this] { enter(); };
        continue_.onExport = [this] { showExportMenu (continue_.exportButton()); };
        continue_.onMore = [this] { showCardMenu (session_.currentFile(), continue_.moreButton()); };
        body_.addAndMakeVisible (continue_);

        for (auto* l : { &newLabel_, &allLabel_ })
        {
            l->setFont (theme::font (theme::type::title, true));
            l->setColour (juce::Label::textColourId, theme::text);
            body_.addAndMakeVisible (*l);
        }
        newLabel_.setText (ui::u8 ("Nuevo proyecto"), juce::dontSendNotification);

        const auto c = [] (int i) { return trackPaletteColour (i); };
        addTemplate (Session::ProjectTemplate::empty, ui::u8 ("Proyecto vacío"), ui::u8 ("Empieza con una pista de teclado"), {});
        addTemplate (Session::ProjectTemplate::beat, ui::u8 ("Beat"), ui::u8 ("Pad de batería · Bajo · Teclado"), { c (4), c (1), c (0) });
        addTemplate (Session::ProjectTemplate::band, ui::u8 ("Acompañamiento de banda"), ui::u8 ("Pulse Band: batería, bajo y teclado tocan solos"), { c (4), c (1), c (2) });
        addTemplate (Session::ProjectTemplate::recording, ui::u8 ("Grabación"), ui::u8 ("Pista de audio para voz/instrumentos + teclado"), { c (6), c (0) });
        addTemplate (Session::ProjectTemplate::demo, ui::u8 ("Demo"), ui::u8 ("Ejemplo de 4 pistas para escuchar ya"), { c (1), c (0), c (2), c (3) });
        addTemplate (Session::ProjectTemplate::canon, ui::u8 ("Demo VitaRM · Canon"), ui::u8 ("Canon de Pachelbel arreglado con el sintetizador VitaRM, 5 pistas 16 compases"), { c (4), c (1), c (2), c (3), c (0) });
        {
            auto* t = tiles_.add (new TemplateTile (ui::u8 ("Empezar desde archivo"), ui::u8 ("Audio · grabación · sonido de vídeo · MIDI · DAWproject"), { c (5) }));
            t->onClick = [this] { startFromFile(); };
            body_.addAndMakeVisible (t);
        }

        search_.setTextToShowWhenEmpty (ui::u8 ("Buscar proyectos"), theme::textDim);
        search_.setFont (theme::font (theme::type::body));
        search_.setIndents (theme::space::m, (theme::size::control - 18) / 2);
        search_.onTextChange = [this] { rebuild(); };
        search_.onFocus = [this] (bool f) { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<HomeScreen> (this), f] { if (safe != nullptr) safe->searchFocusChanged (f); }); };
        body_.addAndMakeVisible (search_);
        sort_.onChange = [this] (int) { rebuild(); };
        body_.addAndMakeVisible (sort_);

        empty_.setText (ui::u8 ("No se encontró el proyecto"), juce::dontSendNotification);
        empty_.setFont (theme::small (theme::type::label));
        empty_.setColour (juce::Label::textColourId, theme::textDim);
        body_.addChildComponent (empty_);
    }

    /** Ir a la pantalla de trabajo (cuando se abre o crea un proyecto). */
    std::function<void()> onEnter;
    std::function<void()> onSettings, onAudioSettings;
    /** Lista de tutoriales · Iniciar el tutorial de la primera canción */
    std::function<void()> onGuides, onFirstSong;
    /** Pantallas internas como Renombrar · Exportar (MainComponent las muestra como hojas superpuestas). */
    std::function<void (std::unique_ptr<ui::Sheet>)> showSheet;
    /** Abrir una canción nueva con archivos compartidos desde otra app (mismo camino que 'Empezar desde archivo'). after: tras leer los archivos */
    void openFiles (std::vector<FileTransfer::Picked> files, std::function<void()> after)
    {
        if (! files.empty())
            startFromFile (std::move (files), std::move (after));
    }
    /** Aviso corto. */
    std::function<void (const juce::String&)> notify;

    /** Volver a leer la lista (cada vez que se muestra). */
    void refresh()
    {
        files_ = session_.listProjects();
        infos_.clear();
        for (auto& f : files_)
            infos_.push_back (Session::readProjectInfo (f));
        continue_.setProject (session_.currentFile(), Session::readProjectInfo (session_.currentFile()));
        allLabel_.setText (ui::u8 ("Todos los proyectos (") + juce::String (files_.size()) + ")", juce::dontSendNotification);
        rebuild();
    }

    // ---- Para pruebas ----
    int numCards() const { return cards_.size(); }
    ProjectCard* card (int i) const { return cards_[i]; }
    int numTemplates() const { return tiles_.size(); }
    TemplateTile* templateTile (int i) const { return tiles_[i]; }
    ContinueCard& continueCard() { return continue_; }
    WelcomeCard& welcomeCard() { return welcome_; }
    juce::Button& guidesButton() { return guides_; }
    juce::TextEditor& searchBox() { return search_; }
    ui::Segmented& sortControl() { return sort_; }
    juce::Viewport& viewport() { return view_; }

    void paint (juce::Graphics& g) override { g.fillAll (theme::background); }

    void resized() override
    {
        using namespace theme;
        auto r = getLocalBounds();
        const auto pad = narrow() ? space::l : space::xl;
        auto top = r.removeFromTop (size::header + space::s).reduced (pad, space::s);
        settings_.setBounds (top.removeFromRight (size::touch).withSizeKeepingCentre (size::touch, size::touch));
        top.removeFromRight (space::xs);
        audio_.setBounds (top.removeFromRight (80).withSizeKeepingCentre (80, size::control));
        guides_.setBounds (top.removeFromRight (104).withSizeKeepingCentre (104, size::control));
        title_.setBounds (top);
        view_.setBounds (r);
        layoutBody();
    }

private:
    bool narrow() const { return getWidth() < 600; }

    void addTemplate (Session::ProjectTemplate kind, const juce::String& title, const juce::String& caption, juce::Array<juce::Colour> rows)
    {
        auto* t = tiles_.add (new TemplateTile (title, caption, std::move (rows)));
        t->onClick = [this, kind] { create (kind); };
        body_.addAndMakeVisible (t);
    }

    void layoutBody()
    {
        using namespace theme;
        const auto pad = narrow() ? space::l : space::xl;
        const auto width = juce::jmax (1, view_.getWidth() - view_.getScrollBarThickness());
        const auto inner = width - pad * 2;
        int y = space::s;

        welcome_.setVisible (WelcomeCard::wanted());
        if (welcome_.isVisible())
        {
            welcome_.setBounds (pad, y, inner, 72);
            y += 72 + space::m;
        }

        const auto continueH = narrow() ? 168 : 120;
        continue_.setBounds (pad, y, inner, continueH);
        y += continueH + space::xl;

        newLabel_.setBounds (pad, y, inner, 24);
        y += 24 + space::s;
        // Casillas de plantilla: tantas por fila como quepan, repartidas por filas si hay varias (con siete: 4 + 3, para que no quede una sola en la última fila)
        const auto maxCols = juce::jlimit (2, tiles_.size(), (inner + space::m) / (150 + space::m));
        const auto rows = (tiles_.size() + maxCols - 1) / maxCols;
        const auto cols = juce::jmax (2, (tiles_.size() + rows - 1) / rows);
        const auto tileW = (inner - space::m * (cols - 1)) / cols;
        const auto tileH = 128;
        for (int i = 0; i < tiles_.size(); ++i)
            tiles_[i]->setBounds (pad + (i % cols) * (tileW + space::m), y + (i / cols) * (tileH + space::m), tileW, tileH);
        y += ((tiles_.size() + cols - 1) / cols) * (tileH + space::m) + space::l;

        allLabel_.setBounds (pad, y, inner, 24);
        y += 24 + space::s;
        if (narrow())
        {
            search_.setBounds (pad, y, inner, size::control);
            y += size::control + space::s;
            sort_.setBounds (pad, y, juce::jmin (inner, 220), size::compact);
            y += size::compact + space::m;
        }
        else
        {
            sort_.setBounds (pad + inner - 160, y, 160, size::control);
            search_.setBounds (pad, y, juce::jmin (420, inner - 160 - space::m), size::control);
            y += size::control + space::m;
        }

        const auto cardCols = juce::jmax (1, (inner + space::m) / (200 + space::m));
        const auto cardW = (inner - space::m * (cardCols - 1)) / cardCols;
        const auto cardH = 140;
        for (int i = 0; i < cards_.size(); ++i)
            cards_[i]->setBounds (pad + (i % cardCols) * (cardW + space::m), y + (i / cardCols) * (cardH + space::m), cardW, cardH);
        empty_.setVisible (cards_.isEmpty());
        empty_.setBounds (pad, y, inner, size::row);
        y += cards_.isEmpty() ? size::row : ((cards_.size() + cardCols - 1) / cardCols) * (cardH + space::m);

        // Mientras se pulsa el campo de búsqueda, dejar espacio abajo como el teclado en pantalla para poder subir el campo por encima del teclado
        const auto keyboardRoom = searchFocused_ ? view_.getHeight() : 0;
        body_.setSize (width, juce::jmax (view_.getHeight(), y + space::xl + keyboardRoom));
    }

public:
    /** Dispositivos con teclado en pantalla: al pulsar el campo de búsqueda se sube el campo a la parte superior (el teclado cubre la mitad inferior y tapa el campo). */
    bool liftSearchForKeyboard =
       #if JUCE_ANDROID || JUCE_IOS
        true;
       #else
        false;
       #endif

    void searchFocusChanged (bool focused)
    {
        if (! liftSearchForKeyboard || focused == searchFocused_)
            return;
        searchFocused_ = focused;
        layoutBody();
        if (focused)
            view_.setViewPosition (0, juce::jmax (0, allLabel_.getY() - theme::space::s));
    }
private:

    void rebuild()
    {
        cards_.clear();
        const auto query = search_.getText().trim();
        juce::Array<int> order;
        for (int i = 0; i < files_.size(); ++i)
            if (query.isEmpty() || files_[i].getFileNameWithoutExtension().containsIgnoreCase (query))
                order.add (i);
        if (sort_.selected() == 1)
            std::sort (order.begin(), order.end(), [this] (int a, int b)
            {
                return files_[a].getFileNameWithoutExtension().compareNatural (files_[b].getFileNameWithoutExtension()) < 0;
            });

        for (auto i : order)
        {
            auto* c = cards_.add (new ProjectCard (files_[i], infos_[(size_t) i], files_[i] == session_.currentFile()));
            // Si la lista se reconstruye durante el manejo táctil de una tarjeta, esa tarjeta se borra; por eso se hace después de que termine el manejo
            c->onOpen = [this] (ProjectCard& card)
            {
                juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<HomeScreen> (this), f = card.file()]
                                                 { if (safe) safe->open (f); });
            };
            c->onMore = [this] (ProjectCard& card) { showCardMenu (card.file(), card.moreButton()); };
            body_.addAndMakeVisible (c);
        }
        if (getWidth() > 0)
            layoutBody();
    }

    void enter()
    {
        if (onEnter)
            onEnter();
    }

    void open (const juce::File& f)
    {
        if (f == session_.currentFile() || session_.open (f))
            enter();
        else
            say (ui::u8 ("No se pudo abrir el archivo."));
    }

    void create (Session::ProjectTemplate kind)
    {
        session_.newProject (kind);
        enter();
    }

    /** Empezar desde archivo: audio · grabación del móvil · sonido de vídeo · MIDI · LMMS se añaden a una canción nueva; las canciones de otras DAW (DAWproject) se abren tal cual.
        El tipo se conoce por el archivo. Si se cancela la elección, no cambia nada.
        given: archivos ya determinados (compartidos desde otra app). after se llama una vez tras terminar la lectura (limpiar archivos temporales). */
    void startFromFile (std::vector<FileTransfer::Picked> given = {}, std::function<void()> after = {})
    {
        const auto previous = session_.currentFile();
        auto made = std::make_shared<juce::File>();
        // Crear la canción vacía después de elegir el archivo (si se cancela la elección, no cambia nada)
        transfer_.beforeUse = [this, made]
        {
            session_.newProject (Session::ProjectTemplate::empty);
            *made = session_.currentFile();
            for (auto* t : session_.tracks()) // Eliminar la pista de teclado predeterminada (las pistas vienen del archivo)
                session_.deleteTrack (*t);
            session_.undoManager().clearUndoHistory();
        };
        auto done = [this, previous, made, after] (bool ok, const juce::String& message)
        {
            if (after)
                after();
            if (ok)
            {
                session_.save();
                // El nombre de la canción es el del primer archivo (para no acumular "Untitled 7"). Si hay uno con el mismo nombre, se numera
                if (const auto name = transfer_.firstName(); name.isNotEmpty() && session_.currentFile() == *made)
                    for (int i = 1; i < 100; ++i)
                        if (session_.renameProject (session_.currentFile(), i == 1 ? name : name + " " + juce::String (i)))
                            break;
                enter();
                say (message);
                return;
            }
            // Si no se pudo añadir, volver a la canción original y borrar la canción vacía creada
            if (previous.existsAsFile() && *made != juce::File() && session_.open (previous))
                session_.deleteProject (*made);
            refresh();
            say (message);
        };
        if (given.empty())
            transfer_.importFiles (0.0, done);
        else
            transfer_.importPicked (std::move (given), 0.0, done);
    }

    void showCardMenu (const juce::File& f, juce::Component& target)
    {
        juce::PopupMenu m;
        m.addSectionHeader (f.getFileNameWithoutExtension());
        m.addItem (ui::u8 ("Abrir"), [this, f] { open (f); });
        m.addItem (ui::u8 ("Renombrar…"), [this, f] { rename (f); });
        m.addItem (ui::u8 ("Duplicar"), [this, f]
        {
            const auto copy = session_.duplicateProject (f);
            if (copy.existsAsFile())
                thumbs::copy (f, copy, false);
            refresh();
            say (copy.existsAsFile() ? copy.getFileNameWithoutExtension() + ui::u8 (": creado.") : ui::u8 ("No se pudo duplicar."));
        });
        m.addSeparator();
        m.addItem (ui::u8 ("Eliminar…"), [this, f] { confirmDelete (f); });
        ui::showMenu (m, juce::PopupMenu::Options().withTargetComponent (&target).withStandardItemHeight (theme::size::row));
    }

    void rename (const juce::File& f)
    {
        auto page = std::make_unique<ProjectRenamePage> (f.getFileNameWithoutExtension());
        auto* p = page.get();
        auto sheet = std::make_unique<ui::Sheet> (ui::u8 ("Renombrar"), std::move (page));
        auto* s = sheet.get();
        sheet->setAction (ui::u8 ("Listo"), [this, f, p, s]
        {
            const auto target = f.getSiblingFile (juce::File::createLegalFileName (p->text().trim()) + f.getFileExtension());
            const auto ok = session_.renameProject (f, p->text());
            if (ok && target != f && target.existsAsFile())
                thumbs::copy (f, target, true);
            s->close();
            refresh();
            say (ok ? ui::u8 ("Nombre cambiado.") : ui::u8 ("Ya existe un proyecto con ese nombre."));
        });
        if (showSheet)
            showSheet (std::move (sheet));
    }

    void confirmDelete (const juce::File& f)
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (ui::u8 ("Eliminar proyecto"))
                                          .withMessage (f.getFileNameWithoutExtension() + ui::u8 (": ¿Eliminar? No se puede deshacer."))
                                          .withButton (ui::u8 ("Eliminar"), 1)
                                          .withButton (ui::u8 ("Cancelar"), 0)
                                          .withAssociatedComponent (this),
                                      [safe = juce::Component::SafePointer<HomeScreen> (this), f] (int result)
                                      {
                                          if (safe != nullptr && result == 1)
                                              safe->deleteProject (f);
                                      });
    }

    void deleteProject (const juce::File& f)
    {
        // Si la canción está abierta, abrir primero otra (la más reciente; si no hay, crear una canción vacía)
        if (f == session_.currentFile())
        {
            bool moved = false;
            for (auto& other : session_.listProjects())
                if (other != f && session_.open (other))
                {
                    moved = true;
                    break;
                }
            if (! moved)
                session_.newProject (Session::ProjectTemplate::empty);
        }
        const auto ok = session_.deleteProject (f);
        refresh();
        say (ok ? ui::u8 ("Eliminado.") : ui::u8 ("No se pudo eliminar."));
    }

    void showExportMenu (juce::Component& target)
    {
        juce::PopupMenu m;
        m.addItem (ui::u8 ("Audio (WAV · FLAC · OGG · stems)…"), [this] { showExportPage(); });
        m.addItem (ui::u8 ("Archivo MIDI (todas las pistas)…"), [this] { transfer_.exportMidi (nullptr, [this] (bool, const juce::String& msg) { say (msg); }); });
        m.addSectionHeader (ui::u8 ("A otra DAW"));
        m.addItem (ui::u8 ("DAWproject (Bitwig · Studio One · Cubase)…"), [this] { transfer_.exportForDaw (false, [this] (bool, const juce::String& msg) { say (msg); }); });
        m.addItem (ui::u8 ("Proyecto Reaper (.rpp + audio)…"), [this] { transfer_.exportForDaw (true, [this] (bool, const juce::String& msg) { say (msg); }); });
        ui::showMenu (m, juce::PopupMenu::Options().withTargetComponent (&target).withStandardItemHeight (theme::size::row));
    }

    void showExportPage()
    {
        auto page = std::make_unique<ExportPage> (notices::forSession (session_));
        auto* p = page.get();
        auto sheet = std::make_unique<ui::Sheet> (ui::u8 ("Exportar audio"), std::move (page));
        auto* s = sheet.get();
        p->onShowNotices = [s] (const std::vector<notices::Item>& items)
        {
            s->push (ui::u8 ("Aviso de licencias de instrumentos"), std::make_unique<notices::NoticePage> (items));
        };
        sheet->setAction (ui::u8 ("Exportar"), [this, p, s]
        {
            const auto o = p->chosen();
            const auto stems = p->stems();
            s->close();
            transfer_.exportAudio (o, stems, [this] (bool, const juce::String& msg) { say (msg); });
        });
        if (showSheet)
            showSheet (std::move (sheet));
    }

    void say (const juce::String& message)
    {
        if (notify && message.isNotEmpty())
            notify (message);
    }

    Session& session_;
    juce::Label title_;
    juce::TextButton audio_ { ui::u8 ("Audio") }, guides_ { ui::u8 ("Tutorial") };
    WelcomeCard welcome_;
    IconButton settings_ { "Settings", icons::Kind::settings };
    juce::Viewport view_;
    juce::Component body_;
    ContinueCard continue_;
    juce::Label newLabel_, allLabel_, empty_;
    juce::OwnedArray<TemplateTile> tiles_;
    struct SearchBox : juce::TextEditor
    {
        std::function<void (bool)> onFocus;
        void focusGained (FocusChangeType t) override { juce::TextEditor::focusGained (t); if (onFocus) onFocus (true); }
        void focusLost (FocusChangeType t) override { juce::TextEditor::focusLost (t); if (onFocus) onFocus (false); }
    };
    SearchBox search_;
    bool searchFocused_ = false;
    ui::Segmented sort_ { juce::StringArray { juce::String::fromUTF8 ("Recientes"), juce::String::fromUTF8 ("Nombre") } };
    juce::Array<juce::File> files_;
    std::vector<Session::ProjectInfo> infos_;
    juce::OwnedArray<ProjectCard> cards_;
    FileTransfer transfer_ { session_ };
};

} // namespace pd
