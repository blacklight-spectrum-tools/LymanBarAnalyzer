#pragma once
#include <JuceHeader.h>
#include "../Palette.h"
#include "Skin.h"

/**
    Boton de escucha Mono / Side (la unica funcion de Lyman que toca el audio).

    - Mantener presionado = escuchar; al soltar regresa solo a estereo.
    - Clic derecho o Shift + clic = se queda fijo (otro igual lo suelta).
    - El modo (Mono o Side) se elige en el engrane.
    - Mueve el parametro "listen", asi que tambien se puede ligar a un pad MIDI.
*/
class ListenButton : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit ListenButton (juce::AudioProcessorValueTreeState& state) : apvts (state)
    {
        setTooltip ("Hold to listen in mono (or Side, from the settings menu). "
                    "Right-click or Shift+click to lock it. Turns itself off on export.");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    bool isOn() const        { return apvts.getRawParameterValue ("listen")->load() > 0.5f; }
    bool isSideMode() const  { return apvts.getRawParameterValue ("listenMode")->load() > 0.5f; }
    bool isLatched() const   { return latched; }

    // El editor lo llama ~30 veces por segundo: redibuja solo si algo cambio
    // (por ejemplo, si lo prendio un pad MIDI)
    void refresh()
    {
        const int now = (isOn() ? 1 : 0) | (isSideMode() ? 2 : 0) | (latched ? 4 : 0);
        if (now != lastShown)
        {
            lastShown = now;
            if (! isOn()) latched = false;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        // Acrilico de la serie. Encendido = ambar (es lo unico que cambia el sonido)
        auto r = getLocalBounds().toFloat();
        const float s = r.getHeight() / 84.0f;
        auto body = r.reduced (6.0f * s);
        const bool on = isOn();

        Skin::drawAcrylic (g, body, on, false, isMouseOver() && ! on, false);
        if (on)
        {
            g.setColour (Palette::warn.withAlpha (0.42f));
            g.fillRoundedRectangle (body.reduced (2.0f * s), 12.0f * s);
        }

        g.setColour (on ? Skin::litText : Skin::unlitText);
        g.setFont (Skin::grotesk (body.getHeight() * 0.56f));
        g.drawText (isSideMode() ? "SIDE" : "MONO", body, juce::Justification::centred, false);

        // Candado chiquito cuando esta fijo
        if (latched && on)
            g.fillRoundedRectangle (body.getRight() - 9.0f * s * 3.0f, body.getY() + 12.0f * s, 12.0f * s, 12.0f * s, 3.0f * s);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || e.mods.isShiftDown())
        {
            latched = ! (latched && isOn());
            set (latched);
            return;
        }
        latched = false;
        set (true);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! latched && ! e.mods.isPopupMenu())
            set (false);
    }

private:
    void set (bool on)
    {
        if (auto* p = apvts.getParameter ("listen"))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (on ? 1.0f : 0.0f);
            p->endChangeGesture();
        }
        refresh();
        repaint();
    }

    juce::AudioProcessorValueTreeState& apvts;
    bool latched = false;
    int  lastShown = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ListenButton)
};
