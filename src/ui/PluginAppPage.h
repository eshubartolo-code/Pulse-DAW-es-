#pragma once

#include "Components.h"
#include "UpdateButton.h"

namespace pd
{

/** Para usar plugins de Windows (versión cerrada): se descarga e instala la app (versión pública) que ejecuta los plugins. La app descargada de la tienda solo indica dónde obtenerla. */
class PluginAppPage : public ui::FormList
{
public:
    explicit PluginAppPage (std::function<void()> onInstalled)
    {
        text_.setText (ui::u8 ("Los plugins de Windows los ejecuta la app 'Pulse Pública' que se instala junto con esta. Si instalas plugins en esa app, aparecerán tal cual en la lista de aquí. Es una app gratuita con todo el código fuente abierto."), juce::dontSendNotification);
        text_.setFont (theme::font (theme::type::body));
        text_.setColour (juce::Label::textColourId, theme::text);
        text_.setJustificationType (juce::Justification::topLeft);
        addTall (text_, 100);

        message_.setFont (theme::small (theme::type::caption));
        message_.setColour (juce::Label::textColourId, theme::textDim);
        message_.setJustificationType (juce::Justification::centredRight);

        get_.onMessage = [this] (const juce::String& m) { message_.setText (m, juce::dontSendNotification); };
        get_.onInstalled = [onInstalled = std::move (onInstalled)] { updater::open (updater::other); if (onInstalled) onInstalled(); };

        addRow (ui::u8 ("Pulse Pública"), get_, 130, ui::u8 ("Solo hay que descargarla una vez"));
        addWide (message_);
    }

    UpdateButton& button() { return get_; }

private:
    juce::Label text_, message_;
    UpdateButton get_ { updater::other };
};

} // namespace pd
