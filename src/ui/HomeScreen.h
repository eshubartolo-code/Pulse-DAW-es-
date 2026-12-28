#pragma once

#include "ProjectBrowser.h"
#include "Icons.h"
#include "Guide.h"
#include "MoveInButton.h"
#include "UpdateButton.h"

namespace pd
{

/** Una casilla de "Crear nuevo" en la pantalla inicial: muestra con pequeñas líneas qué pistas contiene. */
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
        // Vista previa de pistas: una línea por color, barras redondeadas como regiones (una línea punteada si está vacía)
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
                // Distribución de regiones diferente por línea (patrón fijo: igual cada vez que se dibuja)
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

/** Tarjeta "Continuar": muestra ampliamente el proyecto abierto actualmente. Tocar = ir a la pantalla de trabajo. */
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
        more_.setTooltip (ui::u8 ("Cambiar nombre · Duplicar · Eliminar"));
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

        // Vista previa: imagen de la pantalla de trabajo (si no hay, banda de color de pista) + BPM
        auto strip = inner.removeFromLeft (juce::jmin (inner.getWidth() / 3, 240)).toFloat();
        thumbs::drawPreview (g, strip, shot_, info_, 10.0f);
        inner.removeFromLeft (theme::space::l);

        g.setColour (theme::textDim);
        g.setFont (theme::small (theme::type::label));
        auto text = inner;
        g.drawText (ui::u8 ("Continuar trabajo"), text.removeFromTop (18), juce::Justification::centredLeft, true);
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

/** Tarjeta de aviso superior en la pantalla inicial: una acción y su botón. Si se cierra con la X, no vuelve a aparecer. */
class NoticeCard : public juce::Component
{
public:
    /** closedFlag: nombre de la configuración donde se registra que se ha cerrado */
    NoticeCard (juce::Button& action, const char* closedFlag, bool accent) : action_ (action), closedFlag_ (closedFlag), accent_ (accent)
    {
        addAndMakeVisible (close_);
        close_.onClick = [this] { settings::setFlag (closedFlag_, true); if (onClose) onClose(); };
    }

    std::function<void()> onClose;
    juce::Button& closeButton() { return close_; }
    bool closed() const { return settings::flag (closedFlag_); }
    void setTexts (const juce::String& title, const juce::String& text) { title_ = title; text_ = text; repaint(); }

    /** Altura al colocarla con este ancho. Si el texto no cabe en una línea, salta de línea y baja el botón (para que no se corte el texto en móviles). */
    int heightFor (int width) const { return fitsInRow (width) ? rowHeight : words (width).bottom + theme::size::control + theme::space::l; }

    void paint (juce::Graphics& g) override
    {
        theme::drawCard (g, getLocalBounds().toFloat(), accent_ ? theme::primaryContainer : theme::raised, theme::corner::card);
        const auto w = words (getWidth());
        w.title.draw (g, w.titleArea);
        w.text.draw (g, w.textArea);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        close_.setBounds (r.reduced (theme::space::s, 0).removeFromRight (theme::size::touch).withSizeKeepingCentre (theme::size::touch, theme::size::touch));
        if (fitsInRow (getWidth()))
        {
            action_.setBounds (r.withTrimmedRight (theme::space::s + theme::size::touch).removeFromRight (actionWidth).withSizeKeepingCentre (actionWidth, theme::size::control));
            return;
        }
        close_.setTopRightPosition (getWidth() - theme::space::xs, theme::space::xs);
        action_.setBounds (r.reduced (theme::space::l).removeFromBottom (theme::size::control));
    }

private:
    static constexpr int rowHeight = 72, actionWidth = 104;

    struct Words
    {
        juce::TextLayout title, text;
        juce::Rectangle<float> titleArea, textArea;
        int bottom = 0;
    };

    juce::TextLayout laidOut (const juce::String& s, float size, bool bold, float width) const
    {
        juce::AttributedString a;
        a.append (s, theme::font (size, bold), accent_ ? theme::onPrimaryContainer : bold ? theme::text : theme::textDim);
        a.setLineSpacing (2.0f);
        juce::TextLayout l;
        l.createLayout (a, width);
        return l;
    }

    bool fitsInRow (int width) const
    {
        const auto room = (float) (width - theme::space::l - actionWidth - theme::size::touch - theme::space::s - theme::space::m);
        const auto one = [room] (const juce::TextLayout& l) { return l.getNumLines() <= 1 && l.getWidth() <= room; };
        return one (laidOut (title_, theme::type::title, true, room)) && one (laidOut (text_, theme::type::label, false, room));
    }

    Words words (int width) const
    {
        const auto row = fitsInRow (width);
        const auto left = (float) theme::space::l, gap = 4.0f;
        const auto titleWidth = (float) (width - theme::space::l - theme::size::touch - theme::space::xs - (row ? actionWidth : 0));
        const auto textWidth = row ? titleWidth : (float) (width - theme::space::l * 2);
        Words w;
        w.title = laidOut (title_, theme::type::title, true, titleWidth);
        w.text = laidOut (text_, theme::type::label, false, textWidth);
        const auto total = w.title.getHeight() + gap + w.text.getHeight();
        const auto top = row ? ((float) rowHeight - total) * 0.5f : (float) theme::space::l;
        w.titleArea = { left, top, titleWidth, w.title.getHeight() };
        w.textArea = { left, w.titleArea.getBottom() + gap, textWidth, w.text.getHeight() };
        w.bottom = juce::roundToInt (w.textArea.getBottom()) + theme::space::m;
        return w;
    }

    juce::Button& action_;
    const juce::String closedFlag_;
    const bool accent_;
    juce::String title_, text_;
    IconButton close_ { ui::u8 ("Cerrar"), icons::Kind::close };
};

/** Para quienes lo usan por primera vez: guía paso a paso para crear la primera canción en 5 minutos. No vuelve a aparecer si se prueba o se cierra. */
class WelcomeCard : public NoticeCard
{
public:
    WelcomeCard() : NoticeCard (start_, "welcomeClosed", true)
    {
        ui::style (start_, ui::Variant::primary);
        addAndMakeVisible (start_);
        start_.onClick = [this] { if (onStart) onStart(); };
        setTexts (ui::u8 ("¿Es tu primera vez?"), ui::u8 ("Sigue pulsando los botones uno a uno y tendrás tu primera canción en 5 minutos"));
    }

    std::function<void()> onStart;
    juce::Button& startButton() { return start_; }
    bool wanted() const { return ! closed() && ! guide::finished ("song"); }

private:
    juce::TextButton start_ { ui::u8 ("Empezar") };
};

/** Importa canciones del antiguo Pulse: solo aparece si hay canciones para importar. */
class MoveInCard : public NoticeCard
{
public:
    MoveInCard() : NoticeCard (bring_, "moveInClosed", true)
    {
        addAndMakeVisible (bring_);
    }

    MoveInButton& button() { return bring_; }
    bool wanted() const { return ! closed() && (bring_.offer().songs > 0 || bring_.state() == MoveInButton::State::bringing); }
    void refresh()
    {
        if (const auto& o = bring_.offer(); o.songs > 0)
            setTexts (ui::u8 ("¿Importar ") + juce::String (o.songs) + ui::u8 (" canciones del antiguo Pulse?"),
                      ui::u8 ("Vendrán también los sonidos, presets y voces (") + juce::File::descriptionOfSizeInBytes (o.bytes) + ")");
    }

private:
    MoveInButton bring_;
};

/** Desde el antiguo Pulse (versión pública): permite recibir y migrar al nuevo Pulse. Solo aparece si la nueva app está disponible y aún no instalada. */
class NewAppCard : public NoticeCard
{
public:
    NewAppCard() : NoticeCard (get_, "newAppClosed", true)
    {
        addAndMakeVisible (get_);
        setTexts (ui::u8 ("Ha llegado el nuevo Pulse"), ui::u8 ("Se instala por separado. Las canciones se transfieren tal cual a la nueva app y los plugins de Windows instalados siguen funcionando"));
        get_.onInstalled = [this] { offered = false; if (onClose) onClose(); updater::open (updater::other); };
    }

    UpdateButton& button() { return get_; }
    bool offered = false;
    bool wanted() const { return offered && ! closed(); }

private:
    UpdateButton get_ { updater::other };
};

/** Pantalla inicial: aquí comienza todo al abrir la app.
    De arriba a abajo: Continuar trabajo · Crear nuevo (plantillas) · Todos los proyectos (buscar · ordenar · tarjetas). Al seleccionar un proyecto se va a la pantalla de trabajo.
    Se regresa mediante el botón de inicio (≡) de la pantalla de trabajo o el botón atrás (guarda al regresar). */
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
        for (NoticeCard* card : { (NoticeCard*) &welcome_, (NoticeCard*) &moveIn_, (NoticeCard*) &newApp_ })
        {
            card->onClose = [this] { layoutBody(); };
            body_.addChildComponent (*card);
        }
        moveIn_.button().onChange = [this] { moveIn_.refresh(); layoutBody(); };
        moveIn_.button().onBrought = [this] { refresh(); };
        moveIn_.button().onMessage = newApp_.button().onMessage = [this] (const juce::String& text) { say (text); };
        ui::style (audio_, ui::Variant::ghost);
        audio_.onClick = [this] { if (onAudioSettings) onAudioSettings(); };
        settings_.onClick = [this] { if (onSettings) onSettings(); };
        settings_.setTooltip (ui::u8 ("Configuración"));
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
        newLabel_.setText (ui::u8 ("Crear nuevo"), juce::dontSendNotification);

        const auto c = [] (int i) { return trackPaletteColour (i); };
        addTemplate (Session::ProjectTemplate::empty, ui::u8 ("Canción vacía"), ui::u8 ("Empieza con una sola pista de teclado"), {});
        addTemplate (Session::ProjectTemplate::beat, ui::u8 ("Beat"), ui::u8 ("Pad de batería · Bajo · Teclado"), { c (4), c (1), c (0) });
        addTemplate (Session::ProjectTemplate::band, ui::u8 ("Acompañamiento de banda"), ui::u8 ("El baterista, bajo y teclado de Pulse Band tocan automáticamente"), { c (4), c (1), c (2) });
        addTemplate (Session::ProjectTemplate::recording, ui::u8 ("Grabación"), ui::u8 ("Pista de audio para voz/instrumentos + teclado"), { c (6), c (0) });
        addTemplate (Session::ProjectTemplate::demo, ui::u8 ("Canción de demo"), ui::u8 ("Ejemplo de 4 pistas para escuchar inmediatamente"), { c (1), c (0), c (2), c (3) });
        addTemplate (Session::ProjectTemplate::canon, ui::u8 ("Demo de sinte · Canon"), ui::u8 ("Canon de Pachelbel arreglado para 5 pistas y 16 compases con Pulse Wave Synth"), { c (4), c (1), c (2), c (3), c (0) });
        {
            auto* t = tiles_.add (new TemplateTile (ui::u8 ("Empezar desde archivo"), ui::u8 ("Audio · Grabación · Sonido de video · MIDI · DAWproject"), { c (5) }));
            t->onClick = [this] { startFromFile(); };
            body_.addAndMakeVisible (t);
        }

        search_.setTextToShowWhenEmpty (ui::u8 ("Buscar proyecto"), theme::textDim);
        search_.setFont (theme::font (theme::type::body));
        search_.setIndents (theme::space::m, (theme::size::control - 18) / 2);
        search_.onTextChange = [this] { rebuild(); };
        search_.onFocus = [this] (bool f) { juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<HomeScreen> (this), f] { if (safe != nullptr) safe->searchFocusChanged (f); }); };
        body_.addAndMakeVisible (search_);
        sort_.onChange = [this] (int) { rebuild(); };
        body_.addAndMakeVisible (sort_);

        empty_.setText (ui::u8 ("No hay proyectos que coincidan"), juce::dontSendNotification);
        empty_.setFont (theme::small (theme::type::label));
        empty_.setColour (juce::Label::textColourId, theme::textDim);
        body_.addChildComponent (empty_);
    }

    /** Ir a la pantalla de trabajo (cuando se abre o crea un proyecto). */
    std::function<void()> onEnter;
    std::function<void()> onSettings, onAudioSettings;
    /** Lista de tutoriales · Inicio del tutorial de la primera canción */
    std::function<void()> onGuides, onFirstSong;
    /** Pantallas internas como cambiar nombre o exportar (MainComponent las muestra superpuestas). */
    std::function<void (std::unique_ptr<ui::Sheet>)> showSheet;
    /** Abre una nueva canción con archivos compartidos desde otra app (misma ruta que 'Empezar desde archivo'). after: después de leer los archivos */
    void openFiles (std::vector<FileTransfer::Picked> files, std::function<void()> after)
    {
        if (! files.empty())
            startFromFile (std::move (files), std::move (after));
    }
    /** Notificación breve. */
    std::function<void (const juce::String&)> notify;

    /** Vuelve a cargar la lista (cada vez que se muestra). */
    void refresh()
    {
        files_ = session_.listProjects();
        infos_.clear();
        for (auto& f : files_)
            infos_.push_back (Session::readProjectInfo (f));
        continue_.setProject (session_.currentFile(), Session::readProjectInfo (session_.currentFile()));
        allLabel_.setText (ui::u8 ("Todos los proyectos (") + juce::String (files_.size()) + ")", juce::dontSendNotification);
        // Comprobar si hay canciones en el antiguo Pulse: buscar solo una vez al abrir la app (luego desde configuración)
        if (! edition::gplParts && ! std::exchange (lookedForOld_, true) && ! moveIn_.closed())
            moveIn_.button().look();
        rebuild();
    }

    /** Hay una nueva app disponible (solo versión pública): mostrar la tarjeta */
    void offerNewApp()
    {
        newApp_.offered = true;
        if (getWidth() > 0)
            layoutBody();
    }

    // ---- Para pruebas ----
    int numCards() const { return cards_.size(); }
    ProjectCard* card (int i) const { return cards_[i]; }
    int numTemplates() const { return tiles_.size(); }
    TemplateTile* templateTile (int i) const { return tiles_[i]; }
    ContinueCard& continueCard() { return continue_; }
    WelcomeCard& welcomeCard() { return welcome_; }
    MoveInCard& moveInCard() { return moveIn_; }
    NewAppCard& newAppCard() { return newApp_; }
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

        // Solo una tarjeta de aviso a la vez: prioridad a las canciones para importar
        const std::pair<NoticeCard*, bool> cards[] = { { &moveIn_, moveIn_.wanted() }, { &newApp_, newApp_.wanted() }, { &welcome_, welcome_.wanted() } };
        auto shown = false;
        for (const auto& [card, wanted] : cards)
        {
            card->setVisible (wanted && ! shown);
            if (! card->isVisible())
                continue;
            shown = true;
            const auto h = card->heightFor (inner);
            card->setBounds (pad, y, inner, h);
            card->resized(); // La posición del botón cambia aunque solo cambie el texto
            y += h + space::m;
        }

        const auto continueH = narrow() ? 168 : 120;
        continue_.setBounds (pad, y, inner, continueH);
        y += continueH + space::xl;

        newLabel_.setBounds (pad, y, inner, 24);
        y += 24 + space::s;
        // Casillas de plantillas: tantas como quepan en una línea, distribuidas uniformemente si hay varias líneas (ej. 7 -> 4 + 3, para no dejar solo uno en la última)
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

        // Mientras se pulsa la casilla de búsqueda, dejar espacio abajo para el teclado en pantalla y poder subir la casilla
        const auto keyboardRoom = searchFocused_ ? view_.getHeight() : 0;
        body_.setSize (width, juce::jmax (view_.getHeight(), y + space::xl + keyboardRoom));
    }

public:
    /** Dispositivos con teclado en pantalla: al pulsar la casilla de búsqueda, subirla hacia arriba (el teclado cubre la mitad inferior y la oculta). */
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
            // Si se reconstruye la lista mientras se procesa el toque en una tarjeta, esa tarjeta se borraría; hacerlo después de terminar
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
        {
            enter();
            say (session_.takeRecoveryMessage()); // Si se recuperó desde copia de seguridad o se cambiaron instrumentos no presentes en esta app
        }
        else
            say (ui::u8 ("No se pudo abrir el archivo."));
    }

    void create (Session::ProjectTemplate kind)
    {
        session_.newProject (kind);
        enter();
    }

    /** Empezar desde archivo: Audio · Grabación móvil · Sonido de video · MIDI · LMMS se insertan en una nueva canción; las canciones de otros DAW (DAWproject) se abren tal cual.
        El tipo se detecta mirando el archivo. Si se cancela la selección, no cambia nada.
        given: archivos ya seleccionados (compartidos desde otra app). after se ejecuta una vez tras terminar la lectura (limpieza de archivos temporales). */
    void startFromFile (std::vector<FileTransfer::Picked> given = {}, std::function<void()> after = {})
    {
        const auto previous = session_.currentFile();
        auto made = std::make_shared<juce::File>();
        // Crear canción vacía después de elegir el archivo (si se cancela, no cambia nada)
        transfer_.beforeUse = [this, made]
        {
            session_.newProject (Session::ProjectTemplate::empty);
            *made = session_.currentFile();
            for (auto* t : session_.tracks()) // Borrar la pista de teclado predeterminada (las pistas vendrán del archivo)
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
                // Nombre de la canción basado en el primer archivo (para evitar acumular "Untitled 7"). Si existe mismo nombre, añadir número
                if (const auto name = transfer_.firstName(); name.isNotEmpty() && session_.currentFile() == *made)
                    for (int i = 1; i < 100; ++i)
                        if (session_.renameProject (session_.currentFile(), i == 1 ? name : name + " " + juce::String (i)))
                            break;
                enter();
                say (message);
                return;
            }
            // Si falló la importación, volver a la canción original y borrar la vacía creada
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
        m.addItem (ui::u8 ("Cambiar nombre…"), [this, f] { rename (f); });
        m.addItem (ui::u8 ("Duplicar"), [this, f]
        {
            const auto copy = session_.duplicateProject (f);
            if (copy.existsAsFile())
                thumbs::copy (f, copy, false);
            refresh();
            say (copy.existsAsFile() ? copy.getFileNameWithoutExtension() + ui::u8 (" creado.") : ui::u8 ("No se pudo duplicar."));
        });
        m.addSeparator();
        m.addItem (ui::u8 ("Eliminar…"), [this, f] { confirmDelete (f); });
        ui::showMenu (m, juce::PopupMenu::Options().withTargetComponent (&target).withStandardItemHeight (theme::size::row));
    }

    void rename (const juce::File& f)
    {
        auto page = std::make_unique<ProjectRenamePage> (f.getFileNameWithoutExtension());
        auto* p = page.get();
        auto sheet = std::make_unique<ui::Sheet> (ui::u8 ("Cambiar nombre"), std::move (page));
        auto* s = sheet.get();
        sheet->setAction (ui::u8 ("Hecho"), [this, f, p, s]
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
                                          .withMessage (f.getFileNameWithoutExtension() + ui::u8 (" ¿Eliminar? Esta acción no se puede deshacer."))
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
        // Si es la canción abierta, abrir primero otra (la más reciente, o crear una vacía si no hay ninguna)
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
        m.addItem (ui::u8 ("Audio (WAV · FLAC · OGG · Stems)…"), [this] { showExportPage(); });
        m.addItem (ui::u8 ("Archivo MIDI (todas las pistas)…"), [this] { transfer_.exportMidi (nullptr, [this] (bool, const juce::String& msg) { say (msg); }); });
        juce::PopupMenu song;
        transfer_.addScoreItems (song, {}, [this] (bool, const juce::String& msg) { say (msg); });
        m.addSubMenu (ui::u8 ("Archivo de canción (notas y letra)"), song);
        m.addSectionHeader (ui::u8 ("A otro DAW"));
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
            s->push (ui::u8 ("Aviso de licencia de instrumentos"), std::make_unique<notices::NoticePage> (items));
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
    MoveInCard moveIn_;
    NewAppCard newApp_;
    bool lookedForOld_ = false;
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
    ui::Segmented sort_ { juce::StringArray { juce::String::fromUTF8 ("Reciente"), juce::String::fromUTF8 ("Nombre") } };
    juce::Array<juce::File> files_;
    std::vector<Session::ProjectInfo> infos_;
    juce::OwnedArray<ProjectCard> cards_;
    FileTransfer transfer_ { session_ };
};

} // namespace pd
