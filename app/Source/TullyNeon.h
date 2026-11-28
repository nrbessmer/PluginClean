/*
  ==============================================================================
    Tully EDM Vibe - TullyNeon.h  (slate edition, Nov 2026)
    (c)(p) 2026 Tully EDM Vibe

    The shared look for every Tully EDM Vibe plugin. Since Nov 2026 every plugin
    wears VocalScribe 4's "slate" look: a blue-grey gradient, soft rounded panels
    with quiet wide-tracked titles, orange-ring knobs, blue pills and toggles,
    Avenir Next type. The API (namespace neon, Pal, glassPanel, paintHeader,
    paintBackdrop, glowText, strokeGlow, LookAndFeel) is unchanged from the old
    neon look, so a plugin restyles by swapping this one file.

      * neon::LookAndFeel   slate knobs / pills / toggles / combo boxes / menus /
                            tooltips; also makes Avenir Next the plugin's default font
      * neon::paintBackdrop slate gradient with a soft light from the upper left
      * neon::glassPanel    rounded slate panel, hairline edge, muted tracked title
      * neon::glowText      clean text (no bloom)
      * neon::paintHeader   wordmark header: light first word, bold rest, version line

    Header-only, JUCE modules only.
  ==============================================================================
*/
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace neon
{
    namespace Pal
    {
        // dark fills (meters, scopes, fields) keep their role: they stay dark
        const juce::Colour night0 { 0xff10151c };   // deepest field
        const juce::Colour night1 { 0xff1d242e };   // backdrop, bottom
        const juce::Colour glass  { 0xff18202a };   // panels
        const juce::Colour glassHi{ 0xff2c3644 };   // controls (pills)
        const juce::Colour edge   { 0xff46536a };   // hairlines
        const juce::Colour text   { 0xffe9eef4 };
        const juce::Colour dim    { 0xff9ba7b6 };
        // accents, softened to sit on slate
        const juce::Colour pink   { 0xffe36aa6 };
        const juce::Colour cyan   { 0xff3fb7c9 };
        const juce::Colour amber  { 0xfff2a33a };
        const juce::Colour violet { 0xff8d86e6 };
        const juce::Colour green  { 0xff93dc7e };
        const juce::Colour gold   { 0xffd8c25a };
        // slate-only
        const juce::Colour bgTop  { 0xff3c4859 };
        const juce::Colour blue   { 0xff4c8ad6 };
        const juce::Colour orange { 0xfff2a33a };
    }

    // Avenir Next on the Mac (VocalScribe's face), Segoe UI on Windows
    inline juce::String faceName()
    {
       #if JUCE_MAC
        return "Avenir Next";
       #elif JUCE_WINDOWS
        return "Segoe UI";
       #else
        return juce::Font::getDefaultSansSerifFontName();
       #endif
    }
    inline juce::Font font (float h, const char* style = "Medium")
    {
       #if JUCE_MAC
        return juce::Font (juce::FontOptions().withName (faceName()).withStyle (style).withHeight (h));
       #else
        const juce::String s (style);
        const bool bold = s.containsIgnoreCase ("bold") || s.containsIgnoreCase ("heavy");
        return juce::Font (juce::FontOptions().withName (faceName()).withHeight (h).withStyle (bold ? "Bold" : "Regular"));
       #endif
    }

    //==========================================================================
    // a clean stroke with a faint halo (the slate look has no neon bloom)
    inline void strokeGlow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float width, float glow = 1.0f)
    {
        using PST = juce::PathStrokeType;
        g.setColour (c.withAlpha (0.12f * juce::jmin (1.5f, glow))); g.strokePath (p, PST (width * 2.4f, PST::curved, PST::rounded));
        g.setColour (c); g.strokePath (p, PST (width, PST::curved, PST::rounded));
    }

    inline void glowText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c,
                          float size, juce::Justification j = juce::Justification::centredLeft, bool bold = true, float = 1.0f)
    {
        g.setFont (font (size, bold ? "Demi Bold" : "Medium").withExtraKerningFactor (0.06f));
        g.setColour (c.interpolatedWith (juce::Colours::white, 0.12f));
        g.drawText (t, r, j, false);
    }

    //==========================================================================
    // Backdrop, cached per size
    class BackdropCache
    {
    public:
        const juce::Image& get (int w, int h, juce::Colour accent)
        {
            if (img.isValid() && img.getWidth() == w && img.getHeight() == h && accent == lastAccent) return img;
            lastAccent = accent;
            img = juce::Image (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), true);
            juce::Graphics g (img);
            const float W = (float) w, H = (float) h;
            g.setGradientFill (juce::ColourGradient (Pal::bgTop, 0, 0, Pal::night1, 0, H, false));
            g.fillAll();
            juce::ColourGradient light (juce::Colours::white.withAlpha (0.07f), W * 0.3f, H * 0.15f,
                                        juce::Colours::transparentWhite, W * 0.9f, H * 0.15f, true);
            g.setGradientFill (light); g.fillRect (0.0f, 0.0f, W, H);
            // a whisper of the product colour low down, so each plugin keeps a hint of its own hue
            juce::ColourGradient tint (accent.withAlpha (0.05f), W * 0.5f, H * 1.1f, juce::Colours::transparentBlack, W * 0.5f, H * 0.45f, true);
            g.setGradientFill (tint); g.fillRect (0.0f, 0.0f, W, H);
            return img;
        }
    private:
        juce::Image img; juce::Colour lastAccent;
    };

    inline void paintBackdrop (juce::Graphics& g, juce::Rectangle<int> area, juce::Colour accent, BackdropCache& cache)
    {
        g.drawImageAt (cache.get (area.getWidth(), area.getHeight(), accent), area.getX(), area.getY());
    }

    //==========================================================================
    // rounded slate panel; optional quiet title (muted, wide tracked), as in VocalScribe
    inline void glassPanel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour /*accent*/,
                            const juce::String& title = {}, float radius = 9.0f, float alpha = 0.72f)
    {
        const float rad = juce::jmin (radius, 8.0f);
        g.setColour (Pal::glass.withAlpha (juce::jlimit (0.45f, 0.9f, alpha * 0.86f))); g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colours::white.withAlpha (0.09f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        if (title.isNotEmpty())
        {
            g.setFont (font (11.0f, "Demi Bold").withExtraKerningFactor (0.14f));
            g.setColour (Pal::dim);
            g.drawText (title.toUpperCase(), (int) r.getX() + 14, (int) r.getY() + 7, (int) r.getWidth() - 26, 18, juce::Justification::left);
        }
    }

    // wordmark header: the first word light, the rest bold (VOCAL SCRIBE style), then the subtitle;
    // a version/brand line sits under it. textRight: x where header text must stop (a preset bar sits there)
    inline void paintHeader (juce::Graphics& g, juce::Rectangle<int> area, const juce::Image& logo,
                             const juce::String& title, const juce::String& subtitle, juce::Colour /*accent*/, int textRight = 0)
    {
        auto r = area.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a3441), 0, r.getY(), juce::Colour (0xff222a35), 0, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        const float h = r.getHeight();
        const float right = (float) (textRight > 0 ? textRight : area.getRight()) - 10.0f;
        float tx = r.getX() + 18;
        if (logo.isValid())
        {
            const float ls = juce::jmin (h - 14, 52.0f);
            g.setOpacity (1.0f);   // drawImage takes the current colour's alpha: the faint rule above would fade the logo
            g.drawImageWithin (logo, (int) tx, (int) (r.getCentreY() - ls * 0.5f), (int) ls, (int) ls, juce::RectanglePlacement::centred);
            tx += ls + 14;
        }
        // fit the wordmark into the room left of textRight
        const auto up = title.toUpperCase().trim();
        const int sp = up.indexOfChar (' ');
        const auto w1 = sp > 0 ? up.substring (0, sp) : juce::String();
        const auto w2 = sp > 0 ? up.substring (sp + 1) : up;
        float size = juce::jmin (27.0f, h * 0.40f);
        auto f1 = font (size, "Ultra Light").withExtraKerningFactor (0.16f);
        auto f2 = font (size, "Demi Bold").withExtraKerningFactor (0.16f);
        auto width = [&] { return (w1.isNotEmpty() ? juce::GlyphArrangement::getStringWidth (f1, w1) + size * 0.35f : 0.0f)
                                  + juce::GlyphArrangement::getStringWidth (f2, w2); };
        while (size > 14.0f && tx + width() > right)
        {
            size -= 1.0f;
            f1 = font (size, "Ultra Light").withExtraKerningFactor (0.16f);
            f2 = font (size, "Demi Bold").withExtraKerningFactor (0.16f);
        }
        const float ty = r.getY() + h * 0.10f, th = h * 0.50f;
        float x = tx;
        g.setColour (Pal::text);
        if (w1.isNotEmpty())
        {
            g.setFont (f1); g.drawText (w1, juce::Rectangle<float> (x, ty, 600, th), juce::Justification::centredLeft);
            x += juce::GlyphArrangement::getStringWidth (f1, w1) + size * 0.35f;
        }
        g.setFont (f2); g.drawText (w2, juce::Rectangle<float> (x, ty, 600, th), juce::Justification::centredLeft);

        g.setFont (font (10.5f, "Demi Bold").withExtraKerningFactor (0.16f)); g.setColour (Pal::dim);
        const int by = (int) (r.getY() + h * 0.64f);
        g.drawText ("TULLY EDM VIBE", (int) tx + 1, by, 120, 14, juce::Justification::left);
        if (subtitle.isNotEmpty())
        {
            const int sx = (int) tx + 124;
            const int sw = juce::jmin (380, (int) right - sx);
            if (sw > 30)
            {
                g.setFont (font (11.5f, "Regular")); g.setColour (Pal::dim.withAlpha (0.9f));
                g.drawText (subtitle, sx, by, sw, 14, juce::Justification::left, true);
            }
        }
    }

    //==========================================================================
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        explicit LookAndFeel (juce::Colour accentColour = Pal::cyan)
        {
            // every plain juce::Font in this plugin now draws in the slate face
            juce::LookAndFeel::getDefaultLookAndFeel().setDefaultSansSerifTypefaceName (faceName());
            setDefaultSansSerifTypefaceName (faceName());
            setAccent (accentColour);
        }

        // the product's own colour; knobs stay orange and switches blue, as in VocalScribe
        void setAccent (juce::Colour accentColour)
        {
            using namespace juce;
            accent = accentColour;
            setColourScheme ({ Pal::night1, Pal::glass, Pal::night0, Pal::edge, Pal::text,
                               Pal::blue.withAlpha (0.6f), Colours::white, Pal::blue, Pal::text });
            setColour (ResizableWindow::backgroundColourId, Pal::night1);
            setColour (Slider::rotarySliderFillColourId, Pal::orange);
            setColour (Slider::rotarySliderOutlineColourId, Pal::night0);
            setColour (Slider::thumbColourId, Pal::text);
            setColour (Slider::trackColourId, Pal::orange);
            setColour (Slider::backgroundColourId, Pal::night0);
            setColour (Slider::textBoxTextColourId, Pal::dim);
            setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
            setColour (ComboBox::backgroundColourId, Pal::night0);
            setColour (ComboBox::outlineColourId, Pal::edge);
            setColour (ComboBox::textColourId, Pal::text);
            setColour (ComboBox::arrowColourId, Pal::dim);
            setColour (PopupMenu::backgroundColourId, Pal::glass);
            setColour (PopupMenu::textColourId, Pal::text);
            setColour (PopupMenu::highlightedBackgroundColourId, Pal::blue);
            setColour (PopupMenu::highlightedTextColourId, Colours::white);
            setColour (PopupMenu::headerTextColourId, Pal::orange);
            setColour (TextButton::buttonColourId, Pal::glassHi);
            setColour (TextButton::buttonOnColourId, Pal::blue);
            setColour (TextButton::textColourOffId, Pal::text);
            setColour (TextButton::textColourOnId, Colours::white);
            setColour (ToggleButton::textColourId, Pal::dim);
            setColour (ToggleButton::tickColourId, Pal::blue);
            setColour (ToggleButton::tickDisabledColourId, Pal::edge);
            setColour (TooltipWindow::backgroundColourId, Pal::glass);
            setColour (TooltipWindow::textColourId, Pal::text);
            setColour (TooltipWindow::outlineColourId, Pal::edge);
            setColour (BubbleComponent::backgroundColourId, Pal::night0);
            setColour (BubbleComponent::outlineColourId, Pal::orange);
            setColour (Label::textColourId, Pal::text);
            setColour (TextEditor::backgroundColourId, Pal::night0);
            setColour (TextEditor::outlineColourId, Pal::edge.withAlpha (0.7f));
            setColour (TextEditor::focusedOutlineColourId, Pal::blue);
            setColour (TextEditor::textColourId, Pal::text);
            setColour (TextEditor::highlightColourId, Pal::blue.withAlpha (0.45f));
            setColour (CaretComponent::caretColourId, Pal::orange);
            setColour (ScrollBar::thumbColourId, Pal::edge);
            setColour (HyperlinkButton::textColourId, Pal::dim);
            setColour (ProgressBar::foregroundColourId, Pal::blue);
            setColour (ProgressBar::backgroundColourId, Pal::night0);
            setColour (ListBox::backgroundColourId, Pal::night0);
            setColour (ListBox::outlineColourId, Pal::edge);
        }

        juce::Colour accent;

        //----------------------------------------------------------------------
        // dark cap, thin dark track, the value in an orange ring, a white pointer line
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float start, float end, juce::Slider& s) override
        {
            auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
            const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
            if (r < 6.0f) return;
            const auto c = b.getCentre();
            const bool hot = s.isMouseOverOrDragging(), on = s.isEnabled();
            const float th = juce::jmax (2.5f, r * 0.12f), ar = r - th * 0.5f;
            const float capR = ar - th * 1.6f;
            if (capR > 2.0f)
            {
                auto cap = juce::Rectangle<float> (capR * 2, capR * 2).withCentre (c);
                g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (cap.translated (0, 1.5f));
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff36414f), c.x, cap.getY(), juce::Colour (0xff161c24), c.x, cap.getBottom(), false));
                g.fillEllipse (cap);
                g.setColour (juce::Colours::white.withAlpha (hot ? 0.22f : 0.12f)); g.drawEllipse (cap.reduced (0.5f), 1.0f);
            }
            juce::Path track; track.addCentredArc (c.x, c.y, ar, ar, 0, start, end, true);
            g.setColour (juce::Colour (0xff0f141a)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
            const float to = start + pos * (end - start), from = bip ? start + 0.5f * (end - start) : start;
            if (std::abs (to - from) > 0.002f)
            {
                juce::Path v; v.addCentredArc (c.x, c.y, ar, ar, 0, juce::jmin (from, to), juce::jmax (from, to), true);
                const auto col = on ? s.findColour (juce::Slider::rotarySliderFillColourId) : Pal::edge;
                if (hot) { g.setColour (col.withAlpha (0.25f)); g.strokePath (v, juce::PathStrokeType (th + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
                g.setColour (col); g.strokePath (v, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            const float pr = juce::jmax (capR, r * 0.5f);
            const float p0 = pr * 0.35f, p1 = pr * 0.85f;
            g.setColour (on ? Pal::text : Pal::edge);
            g.drawLine (c.x + p0 * std::sin (to), c.y - p0 * std::cos (to), c.x + p1 * std::sin (to), c.y - p1 * std::cos (to), 2.0f);
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle style, juce::Slider& s) override
        {
            if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearVertical
                && style != juce::Slider::LinearBar && style != juce::Slider::LinearBarVertical)
            {
                LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
                return;
            }
            const auto c = s.isEnabled() ? s.findColour (juce::Slider::trackColourId) : Pal::edge;
            const bool vert = style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical;
            auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            if (vert)
            {
                const float cx = r.getCentreX();
                g.setColour (Pal::night0); g.fillRoundedRectangle (cx - 2.5f, r.getY(), 5.0f, r.getHeight(), 2.5f);
                g.setColour (c); g.fillRoundedRectangle (cx - 2.5f, pos, 5.0f, r.getBottom() - pos, 2.5f);
                g.setColour (Pal::text); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ cx, pos }));
            }
            else
            {
                const float cy = r.getCentreY();
                g.setColour (Pal::night0); g.fillRoundedRectangle (r.getX(), cy - 2.5f, r.getWidth(), 5.0f, 2.5f);
                g.setColour (c); g.fillRoundedRectangle (r.getX(), cy - 2.5f, juce::jmax (0.0f, pos - r.getX()), 5.0f, 2.5f);
                g.setColour (Pal::text); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ pos, cy }));
            }
        }

        //----------------------------------------------------------------------
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (1.0f);
            const float rad = juce::jmin (r.getHeight() * 0.5f, 12.0f);
            const bool on = b.getToggleState();
            auto col = on ? b.findColour (juce::TextButton::buttonOnColourId) : (bg.isTransparent() ? Pal::glassHi : bg);
            if (! b.isEnabled()) col = col.withMultipliedSaturation (0.4f).withMultipliedAlpha (0.6f);
            else if (down) col = col.darker (0.15f);
            else if (over) col = col.brighter (0.12f);
            g.setGradientFill (juce::ColourGradient (col.brighter (0.06f), 0, r.getY(), col.darker (0.12f), 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            g.setColour (juce::Colours::white.withAlpha (on ? 0.30f : 0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int h) override
        {
            return font (h < 24 ? 11.5f : 13.0f, "Demi Bold").withExtraKerningFactor (0.06f);
        }

        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            auto r = b.getLocalBounds().toFloat();
            const float s = juce::jmin (15.0f, r.getHeight() - 4.0f);
            auto box = juce::Rectangle<float> (s * 1.8f, s).withY (r.getCentreY() - s * 0.5f).withX (r.getX() + 1);
            const bool on = b.getToggleState();
            const auto tick = b.findColour (juce::ToggleButton::tickColourId);
            g.setColour (on ? tick : Pal::night0); g.fillRoundedRectangle (box, s * 0.5f);
            g.setColour (over ? Pal::dim : Pal::edge); g.drawRoundedRectangle (box, s * 0.5f, 1.0f);
            g.setColour (on ? juce::Colours::white : Pal::dim);
            g.fillEllipse (juce::Rectangle<float> (s - 5, s - 5).withCentre ({ on ? box.getRight() - s * 0.5f : box.getX() + s * 0.5f, box.getCentreY() }));
            g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
            g.setFont (font (juce::jmin (13.0f, r.getHeight() * 0.62f)));
            g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (box.getRight() + 7).toNearestInt(), juce::Justification::centredLeft, 2);
        }

        //----------------------------------------------------------------------
        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
            g.setColour (box.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.0f);
            g.setColour (box.isMouseOver (true) ? Pal::dim : Pal::edge.brighter (0.15f)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
            juce::Path a; const float ax = (float) w - 12.0f, ay = (float) h * 0.5f;
            a.startNewSubPath (ax - 4, ay - 2); a.lineTo (ax, ay + 2.5f); a.lineTo (ax + 4, ay - 2);
            g.setColour (box.findColour (juce::ComboBox::arrowColourId));
            g.strokePath (a, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
        {
            l.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
            l.setFont (getComboBoxFont (box));
        }
        juce::Font getComboBoxFont (juce::ComboBox& b) override { return font (b.getHeight() < 22 ? 12.0f : 13.5f); }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (Pal::glass);
            g.setColour (Pal::edge); g.drawRect (0, 0, w, h, 1);
        }
        juce::Font getPopupMenuFont() override { return font (14.0f); }

        void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
        {
            auto r = juce::Rectangle<float> ((float) w, (float) h);
            g.setColour (Pal::glass); g.fillRoundedRectangle (r, 5.0f);
            g.setColour (Pal::edge); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
            juce::AttributedString s; s.setJustification (juce::Justification::centredLeft);
            s.append (text, font (13.0f), Pal::text);
            juce::TextLayout tl; tl.createLayoutWithBalancedLineLengths (s, (float) w - 16.0f);
            tl.draw (g, r.reduced (8.0f, 4.0f));
        }

        juce::Label* createSliderTextBox (juce::Slider& s) override
        {
            auto* l = LookAndFeel_V4::createSliderTextBox (s);
            l->setFont (font (11.0f));
            l->setColour (juce::Label::textColourId, Pal::dim);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            return l;
        }
        juce::Font getSliderPopupFont (juce::Slider&) override { return font (13.0f, "Demi Bold"); }

        void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                            int thumbStart, int thumbSize, bool over, bool) override
        {
            auto t = vertical ? juce::Rectangle<float> ((float) x + 2, (float) thumbStart, (float) w - 4, (float) thumbSize)
                              : juce::Rectangle<float> ((float) thumbStart, (float) y + 2, (float) thumbSize, (float) h - 4);
            g.setColour (Pal::edge.brighter (over ? 0.3f : 0.0f)); g.fillRoundedRectangle (t, 3.0f);
        }
    };
}
