#pragma once

#include "AppSettings.h"
#include "Components.h"
#include "Haptics.h"
#include "Icons.h"
#include "../engine/Session.h"
#include "../plugins/drums/PulseDrums.h"
#include "../plugins/sounds/Patch.h"

namespace pd
{

/** Ventana que aparece al pulsar + con el dedo (nueva pista). Arriba: cuatro casillas grandes (grabación · batería · archivo · banda). Abajo: elegir sonido — chips de categoría y lista.
    Al tocar un sonido se crea una pista con ese sonido y se escucha brevemente. La categoría que se ve primero es 'Recientes', así que los sonidos que más usas están a un toque después de +.
    Los menos usados (sintes open source · grupos · pistas de acordes) están en el menú 'Más'. */
class AddTrackPage : public juce::Component, public ui::SheetContent, private juce::ListBoxModel
{
public:
    struct Actions
    {
        std::function<void()> record, drums, files, band, more;
        std::function<void (const juce::String& id, const juce::String& name)> sound; // los kits de batería son "kit:<kit>"
    };

    explicit AddTrackPage (Actions a) : actions_ (std::move (a))
    {
        const auto u8 = ui::u8;
        addTile (u8 ("Grabación"), u8 ("Voz · Guitarra"), icons::Track::audio, theme::accent, actions_.record);
        addTile (u8 ("Batería"), u8 ("16 pads"), icons::Track::drums, trackPaletteColour (4), actions_.drums);
        addTile (u8 ("Archivo"), u8 ("Audio · MIDI"), icons::Track::file, trackPaletteColour (2), actions_.files);
        addTile (u8 ("Banda"), u8 ("Toca solo"), icons::Track::band, trackPaletteColour (5), actions_.band);

        addGroup ("recent", settings::recentSounds().isEmpty() ? u8 ("Recomendados") : u8 ("Recientes"));
        for (const auto& c : sounds::PatchBank::get().categories())
            addGroup (c.id, c.name);
        addGroup ("kits", u8 ("Kits de batería"));
        chipsView_.setViewedComponent (&chipsContent_, false);
        chipsView_.setScrollBarsShown (false, false, false, true);
        chipsView_.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::all);
        addAndMakeVisible (chipsView_);

        list_.setModel (this);
        list_.setRowHeight (rowHeight);
        list_.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list_.setOutlineThickness (0);
        addAndMakeVisible (list_);

        ui::style (more_, ui::Variant::ghost);
        more_.onClick = [this] { actions_.more(); };
        addAndMakeVisible (more_);
        showGroup ("recent");
    }

    int preferredHeight (int width) override { return tilesHeight (width) + 48 + 6 * rowHeight + moreHeight() + theme::space::l; }

    /** Despliega una categoría */
    void showGroup (const juce::String& id)
    {
        group_ = id;
        rows_.clear();
        const auto& bank = sounds::PatchBank::get();
        const auto kitName = [] (const juce::String& kit) -> juce::String
        {
            for (const auto& k : drums::PulseDrumsProcessor::presets())
                if (kit == juce::String::fromUTF8 (k.id))
                    return juce::String::fromUTF8 (k.name) + ui::u8 (" kit");
            return {};
        };
        if (id == "kits")
        {
            for (const auto& k : drums::PulseDrumsProcessor::presets())
                if (const auto kit = juce::String::fromUTF8 (k.id); ! kit.startsWith ("synth"))
                    rows_.push_back ({ "kit:" + kit, kitName (kit), drums::PulseDrumsProcessor::isRecorded (kit) ? ui::u8 ("Batería real grabada") : ui::u8 ("Batería electrónica") });
        }
        else if (id == "recent")
        {
            auto ids = settings::recentSounds();
            // Si no hay suficientes, rellenar con sonidos de uso común
            for (const auto* s : { "grand", "tine", "finger", "clean", "strings", "warmpad", "supersaw", "kit:studio" })
                if (ids.size() < 10)
                    ids.addIfNotAlreadyThere (s);
            for (const auto& s : ids)
            {
                if (s.startsWith ("kit:"))
                {
                    if (const auto name = kitName (s.substring (4)); name.isNotEmpty())
                        rows_.push_back ({ s, name, ui::u8 ("Kit de batería") });
                }
                else if (const auto* p = bank.find (s))
                    rows_.push_back ({ s, p->name, p->about });
            }
        }
        else
            for (const auto& p : bank.patches())
                if (p.category == id)
                    rows_.push_back ({ p.id, p.name, p.about });

        for (int i = 0; i < chips_.size(); ++i)
            chips_[i]->setToggleState (groups_[i] == id, juce::dontSendNotification);
        layoutChips();
        list_.updateContent();
        list_.setVerticalPosition (0.0); // scrollToEnsureRowIsOnscreen baja una fila cuando aún no hay tamaño (justo al crear la ventana)
        list_.repaint();
    }

    // Para pruebas
    int numTiles() const { return tiles_.size(); }
    juce::Button* tile (int i) const { return tiles_[i]; }
    int numRows() const { return (int) rows_.size(); }
    juce::String rowName (int i) const { return rows_[(size_t) i].name; }
    void chooseRow (int i)
    {
        if (! juce::isPositiveAndBelow (i, (int) rows_.size()))
            return;
        const auto r = rows_[(size_t) i]; // Al elegir se cierra esta ventana: copiar antes
        haptics::tick();
        const auto choose = actions_.sound;
        choose (r.id, r.name);
    }
    juce::ListBox& soundList() { return list_; }
    juce::Button& moreButton() { return more_; }

    void resized() override
    {
        auto r = getLocalBounds().reduced (theme::space::m, 0);
        r.removeFromTop (theme::space::xs);
        // En pantallas bajas (teléfono en horizontal), las casillas grandes van a la izquierda en dos filas verticales y la lista a la derecha
        const auto low = getHeight() < 300 && getWidth() >= 480;
        auto tiles = low ? r.removeFromLeft (juce::jmin (260, r.getWidth() * 2 / 5)) : r.removeFromTop (tilesHeight (getWidth()) - theme::space::s);
        const auto cols = low || getWidth() < 420 ? 2 : 4;
        const auto rows = 4 / cols;
        if (low)
        {
            more_.setBounds (tiles.removeFromBottom (moreHeight()));
            r.removeFromLeft (theme::space::m);
        }
        const auto w = tiles.getWidth() / cols, h = tiles.getHeight() / rows;
        for (int i = 0; i < tiles_.size(); ++i)
            tiles_[i]->setBounds (tiles.getX() + (i % cols) * w, tiles.getY() + (i / cols) * h, w, h);
        if (! low)
        {
            r.removeFromTop (theme::space::s);
            more_.setBounds (r.removeFromBottom (moreHeight()));
        }
        chipsView_.setBounds (r.removeFromTop (44));
        layoutChips();
        list_.setBounds (r);
    }

private:
    static constexpr int rowHeight = 48;
    static int moreHeight() { return theme::density::pick (theme::size::touch, theme::size::control); }
    static int tilesHeight (int width) { return (width < 420 ? 2 * 68 : 76) + theme::space::s; }

    /** Una casilla grande: dibujo · nombre · qué es */
    struct Tile : public juce::Button
    {
        Tile (const juce::String& n, const juce::String& a, icons::Track k, juce::Colour c) : juce::Button (n), about (a), kind (k), colour (c) { setWantsKeyboardFocus (false); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (3.0f);
            g.setColour (theme::raised.interpolatedWith (theme::text, down ? 0.12f : over ? 0.06f : 0.0f));
            g.fillRoundedRectangle (r, 16.0f);
            r = r.reduced (12.0f, 8.0f);
            const auto box = r.removeFromLeft (28.0f).withSizeKeepingCentre (24.0f, 24.0f);
            icons::drawTrack (g, box, kind, colour);
            r.removeFromLeft (10.0f);
            g.setColour (theme::text);
            g.setFont (theme::font (theme::type::body, true));
            g.drawText (getButtonText(), r.removeFromTop (r.getHeight() * 0.55f), juce::Justification::bottomLeft, true);
            g.setColour (theme::textDim);
            g.setFont (theme::small (theme::type::caption));
            g.drawText (about, r, juce::Justification::topLeft, true);
        }
        juce::String about;
        icons::Track kind;
        juce::Colour colour;
    };

    void addTile (const juce::String& name, const juce::String& about, icons::Track kind, juce::Colour colour, std::function<void()>& action)
    {
        auto* t = tiles_.add (new Tile (name, about, kind, colour));
        t->setTitle (name + ", " + about);
        t->onClick = [&action] { haptics::tick(); const auto run = action; run(); };
        addAndMakeVisible (t);
    }

    void addGroup (const juce::String& id, const juce::String& name)
    {
        auto* chip = chips_.add (new ui::Chip (name));
        chip->setClickingTogglesState (false);
        chip->onClick = [this, id] { haptics::tick(); showGroup (id); };
        chipsContent_.addAndMakeVisible (chip);
        groups_.add (id);
    }

    void layoutChips()
    {
        int x = 0;
        const auto h = chipsView_.getHeight();
        for (auto* c : chips_)
        {
            const auto w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (theme::font (theme::type::label, true), c->getButtonText())) + (c->getToggleState() ? 48 : 28);
            c->setBounds (x, 0, w, h);
            x += w + 8;
        }
        chipsContent_.setSize (juce::jmax (x - 8, 0), h);
    }

    int getNumRows() override { return (int) rows_.size(); }
    juce::String getNameForRow (int row) override { return juce::isPositiveAndBelow (row, (int) rows_.size()) ? rows_[(size_t) row].name : juce::String(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool) override
    {
        if (! juce::isPositiveAndBelow (row, (int) rows_.size()))
            return;
        const auto& s = rows_[(size_t) row];
        auto r = juce::Rectangle<int> (width, height).reduced (theme::space::s, theme::space::xxs);
        icons::draw (g, icons::Kind::plus, r.removeFromRight (28).withSizeKeepingCentre (18, 18).toFloat(), theme::textDim);
        g.setColour (theme::text);
        g.setFont (theme::font (theme::type::label, true));
        g.drawText (s.name, r.removeFromTop (r.getHeight() / 2 + 1), juce::Justification::bottomLeft, true);
        g.setColour (theme::textDim);
        g.setFont (theme::small (theme::type::caption));
        g.drawText (s.about, r, juce::Justification::topLeft, true);
        g.setColour (theme::separator);
        g.fillRect (theme::space::s, height - 1, width - 2 * theme::space::s, 1);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent&) override { chooseRow (row); }

    struct Row { juce::String id, name, about; };
    Actions actions_;
    juce::OwnedArray<Tile> tiles_;
    juce::Viewport chipsView_;
    juce::Component chipsContent_;
    juce::OwnedArray<ui::Chip> chips_;
    juce::StringArray groups_;
    juce::String group_;
    std::vector<Row> rows_;
    juce::ListBox list_;
    juce::TextButton more_ { ui::u8 ("Más · Sintes open source · Grupos · Pistas de acordes") };
};

} // namespace pd
