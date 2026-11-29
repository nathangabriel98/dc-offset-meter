#include "PluginEditor.h"
#include <cmath>

namespace
{
    // ---------------- colours ----------------
    const juce::Colour colBackground { 0xff121417 };
    const juce::Colour colPanel      { 0xff1c1f24 };
    const juce::Colour colPanelEdge  { 0xff2a2e35 };
    const juce::Colour colText       { 0xffe8eaed };
    const juce::Colour colDim        { 0xff8b929c };
    const juce::Colour colGrid       { 0xff2f343c };
    const juce::Colour colGreen      { 0xff3ecf8e };
    const juce::Colour colAmber      { 0xfff5b041 };
    const juce::Colour colRed        { 0xffef5350 };
    const juce::Colour colChannel[2] { juce::Colour (0xff64b5f6), juce::Colour (0xffce93d8) };

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::Font uiFont (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::Font monoFont (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size,
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    // Symmetric log mapping of a DC value (fraction of FS) to [-1, 1].
    // |DC| <= 0.001 % maps to 0; decades 0.01 / 0.1 / 1 / 10 % map to 0.25 / 0.5 / 0.75 / 1.
    constexpr double scaleFloorPercent = 1.0e-3;
    constexpr double scaleDecades = 4.0;

    float symlog (double fraction)
    {
        const double p = std::abs (fraction) * 100.0;
        if (! (p > scaleFloorPercent))
            return 0.0f;
        const double v = juce::jmin (1.0, std::log10 (p / scaleFloorPercent) / scaleDecades);
        return (float) (fraction < 0.0 ? -v : v);
    }

    int severity (double absFraction)
    {
        if (absFraction < DCOffsetMeterEditor::thresholdLow)  return 0;
        if (absFraction < DCOffsetMeterEditor::thresholdHigh) return 1;
        return 2;
    }

    juce::Colour severityColour (int s)
    {
        return s == 0 ? colGreen : (s == 1 ? colAmber : colRed);
    }

    juce::String formatPercent (double fraction, bool withSign = true)
    {
        double p = fraction * 100.0;
        const int decimals = std::abs (p) < 10.0 ? 4 : 2;
        if (std::abs (p) < 0.5 * std::pow (10.0, -decimals))
            p = 0.0; // avoid "-0.0000"
        juce::String s = juce::String (std::abs (p), decimals);
        if (withSign)
            s = (p < 0.0 ? "-" : "+") + s;
        return s + " %";
    }

    juce::String formatDb (double fraction)
    {
        const double a = std::abs (fraction);
        if (a < 1.0e-10)
            return u8 ("-\xe2\x88\x9e dBFS"); // -inf
        return juce::String (20.0 * std::log10 (a), 1) + " dBFS";
    }

    juce::String formatTime (double seconds)
    {
        const int total = (int) seconds;
        const int h = total / 3600, m = (total / 60) % 60, s = total % 60;
        if (h > 0)
            return juce::String::formatted ("%d:%02d:%02d", h, m, s);
        return juce::String::formatted ("%02d:%02d", m, s);
    }
}

//==============================================================================
DCOffsetMeterEditor::DCOffsetMeterEditor (DCOffsetMeterProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    resetButton.setButtonText ("Reset");
    resetButton.setTooltip (u8 ("Setzt den integrierten Mittelwert und das Maximum zurück"));
    resetButton.setColour (juce::TextButton::buttonColourId, colPanelEdge);
    resetButton.setColour (juce::TextButton::textColourOffId, colText);
    resetButton.onClick = [this] { proc.requestReset(); };
    addAndMakeVisible (resetButton);

    resetOnPlayToggle.setButtonText (u8 ("Reset bei Play-Start"));
    resetOnPlayToggle.setColour (juce::ToggleButton::textColourId, colText);
    resetOnPlayToggle.setColour (juce::ToggleButton::tickColourId, colGreen);
    resetOnPlayToggle.setColour (juce::ToggleButton::tickDisabledColourId, colDim);
    addAndMakeVisible (resetOnPlayToggle);
    resetOnPlayAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, "resetOnPlay", resetOnPlayToggle);

    setSize (780, 560);
    startTimerHz (30);
}

DCOffsetMeterEditor::~DCOffsetMeterEditor()
{
    stopTimer();
}

void DCOffsetMeterEditor::timerCallback()
{
    repaint();
}

void DCOffsetMeterEditor::resized()
{
    auto r = getLocalBounds().reduced (16);
    headerArea = r.removeFromTop (48);
    r.removeFromTop (10);
    rowArea[0] = r.removeFromTop (112);
    r.removeFromTop (10);
    rowArea[1] = r.removeFromTop (112);
    r.removeFromTop (10);
    footerArea = r.removeFromBottom (32);
    r.removeFromBottom (10);
    historyArea = r;

    auto f = footerArea;
    resetButton.setBounds (f.removeFromLeft (96).reduced (0, 2));
    f.removeFromLeft (12);
    resetOnPlayToggle.setBounds (f.removeFromLeft (190));
}

//==============================================================================
void DCOffsetMeterEditor::paint (juce::Graphics& g)
{
    g.fillAll (colBackground);

    drawHeader (g, headerArea);

    const bool mono = proc.numActiveChannels.load() < 2;
    if (mono)
    {
        drawChannelRow (g, rowArea[0], 0, "M");
        auto r = rowArea[1].toFloat();
        g.setColour (colPanel.withAlpha (0.5f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (colDim);
        g.setFont (uiFont (14.0f));
        g.drawText (u8 ("Mono-Spur – nur ein Kanal"), rowArea[1], juce::Justification::centred);
    }
    else
    {
        drawChannelRow (g, rowArea[0], 0, "L");
        drawChannelRow (g, rowArea[1], 1, "R");
    }

    drawHistory (g, historyArea);
    drawFooterInfo (g, footerArea);
}

void DCOffsetMeterEditor::drawHeader (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area;
    g.setColour (colText);
    g.setFont (uiFont (22.0f, true));
    g.drawText ("DC OFFSET METER", r.removeFromLeft (260), juce::Justification::centredLeft);

    g.setColour (colDim);
    g.setFont (uiFont (12.5f));
    g.drawText (u8 ("Gleichanteil in % Full Scale"), r.removeFromLeft (200), juce::Justification::centredLeft);

    // ---- status pill ----
    const int numCh = juce::jmax (1, proc.numActiveChannels.load());
    const double tInt = proc.integratedSeconds.load();
    const bool useIntegrated = tInt >= 2.0;

    double worst = 0.0;
    for (int ch = 0; ch < numCh; ++ch)
    {
        const auto& v = proc.values[(size_t) ch];
        const double x = useIntegrated ? v.integrated.load() : v.shortTerm.load();
        worst = juce::jmax (worst, std::abs (x));
    }

    juce::String text;
    juce::Colour c;
    if (tInt <= 0.0)
    {
        text = u8 ("Warte auf Audio …");
        c = colDim;
    }
    else
    {
        const int s = severity (worst);
        c = severityColour (s);
        text = s == 0 ? u8 ("Kein relevanter DC-Offset")
             : s == 1 ? u8 ("Geringer DC-Offset")
                      : u8 ("DC-Offset vorhanden – DC-Filter empfohlen");
    }

    g.setFont (uiFont (14.0f, true));
    const int textW = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text);
    auto pill = area.removeFromRight (textW + 44).withSizeKeepingCentre (textW + 44, 32).toFloat();
    g.setColour (c.withAlpha (0.15f));
    g.fillRoundedRectangle (pill, 16.0f);
    g.setColour (c.withAlpha (0.6f));
    g.drawRoundedRectangle (pill, 16.0f, 1.0f);
    g.setColour (c);
    g.fillEllipse (pill.getX() + 13.0f, pill.getCentreY() - 5.0f, 10.0f, 10.0f);
    g.setColour (colText);
    g.drawText (text, pill.withTrimmedLeft (30.0f).toNearestInt(), juce::Justification::centredLeft);
}

void DCOffsetMeterEditor::drawChannelRow (juce::Graphics& g, juce::Rectangle<int> area, int ch,
                                          const juce::String& label)
{
    const auto& v = proc.values[(size_t) ch];
    const double st = v.shortTerm.load();
    const double it = v.integrated.load();
    const double mx = v.maxAbsShort.load();
    const juce::Colour chCol = colChannel[ch];

    auto rf = area.toFloat();
    g.setColour (colPanel);
    g.fillRoundedRectangle (rf, 8.0f);
    g.setColour (colPanelEdge);
    g.drawRoundedRectangle (rf.reduced (0.5f), 8.0f, 1.0f);

    auto r = area.reduced (14, 10);

    // channel badge
    auto badge = r.removeFromLeft (34).withSizeKeepingCentre (30, 30).toFloat();
    g.setColour (chCol.withAlpha (0.18f));
    g.fillEllipse (badge);
    g.setColour (chCol);
    g.setFont (uiFont (16.0f, true));
    g.drawText (label, badge.toNearestInt(), juce::Justification::centred);
    r.removeFromLeft (10);

    // numbers
    auto nums = r.removeFromLeft (250);
    g.setColour (colDim);
    g.setFont (uiFont (11.0f, true));
    g.drawText ("INTEGRIERT", nums.removeFromTop (14), juce::Justification::centredLeft);

    const int sevI = severity (std::abs (it));
    g.setColour (proc.integratedSeconds.load() > 0.0f ? severityColour (sevI) : colDim);
    g.setFont (monoFont (28.0f, true));
    g.drawText (formatPercent (it), nums.removeFromTop (34), juce::Justification::centredLeft);

    g.setColour (colText);
    g.setFont (monoFont (13.0f));
    g.drawText (formatDb (it), nums.removeFromTop (18), juce::Justification::centredLeft);

    nums.removeFromTop (4);
    auto line = nums.removeFromTop (16);
    g.setColour (colDim);
    g.setFont (uiFont (11.5f));
    g.drawText ("Kurzzeit", line.removeFromLeft (56), juce::Justification::centredLeft);
    g.setColour (colText);
    g.setFont (monoFont (12.0f));
    g.drawText (formatPercent (st), line.removeFromLeft (92), juce::Justification::centredLeft);
    g.setColour (colDim);
    g.setFont (uiFont (11.5f));
    g.drawText ("Max", line.removeFromLeft (30), juce::Justification::centredLeft);
    g.setColour (colText);
    g.setFont (monoFont (12.0f));
    g.drawText (formatPercent (mx, false), line, juce::Justification::centredLeft);

    r.removeFromLeft (8);
    drawBar (g, r.toFloat(), st, it);
}

void DCOffsetMeterEditor::drawBar (juce::Graphics& g, juce::Rectangle<float> r, double shortTerm, double integrated)
{
    auto labels = r.removeFromBottom (18.0f);
    r.removeFromBottom (4.0f);
    auto track = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 46.0f));

    const float cx = track.getCentreX();
    const float half = track.getWidth() * 0.5f;
    auto xAt = [&] (float pos) { return cx + pos * half; };

    // severity zones
    const struct { float a, b; juce::Colour c; } zones[] = {
        { 0.00f, 0.25f, colGreen }, { 0.25f, 0.50f, colAmber }, { 0.50f, 1.00f, colRed } };

    for (const auto& z : zones)
    {
        g.setColour (z.c.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xAt (z.a),  track.getY(), xAt (z.b),  track.getBottom()));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xAt (-z.b), track.getY(), xAt (-z.a), track.getBottom()));
    }

    // ticks
    g.setFont (monoFont (10.5f));
    const char* tickText[] = { "0.01", "0.1", "1", "10" };
    for (int i = 0; i < 4; ++i)
    {
        const float pos = 0.25f * (float) (i + 1);
        for (int sgn : { -1, 1 })
        {
            const float x = xAt ((float) sgn * pos);
            g.setColour (colGrid);
            g.drawVerticalLine ((int) std::round (x), track.getY(), track.getBottom());
            g.setColour (colDim);
            const juce::String t = (sgn < 0 ? "-" : "+") + juce::String (tickText[i]);
            auto lb = juce::Rectangle<float> (x - 24.0f, labels.getY(), 48.0f, labels.getHeight());
            if (i == 3)
                lb = juce::Rectangle<float> (sgn < 0 ? x : x - 40.0f, labels.getY(), 40.0f, labels.getHeight());
            g.drawText (t, lb, i == 3 ? (sgn < 0 ? juce::Justification::centredLeft : juce::Justification::centredRight)
                                      : juce::Justification::centred);
        }
    }
    g.setColour (colDim);
    g.drawText ("0", juce::Rectangle<float> (cx - 20.0f, labels.getY(), 40.0f, labels.getHeight()), juce::Justification::centred);
    g.setColour (colText.withAlpha (0.5f));
    g.drawVerticalLine ((int) std::round (cx), track.getY() - 3.0f, track.getBottom() + 3.0f);

    // short-term bar
    const float ps = symlog (shortTerm);
    const auto barCol = severityColour (severity (std::abs (shortTerm)));
    auto bar = track.reduced (0.0f, track.getHeight() * 0.28f);
    const float x0 = cx, x1 = xAt (ps);
    g.setColour (barCol.withAlpha (0.85f));
    g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x0, x1), bar.getY(),
                                                                         juce::jmax (x0, x1) + 0.0f, bar.getBottom()), 2.0f);

    // integrated marker
    if (proc.integratedSeconds.load() > 0.0f)
    {
        const float xi = xAt (symlog (integrated));
        g.setColour (colText);
        g.fillRect (xi - 1.0f, track.getY(), 2.0f, track.getHeight());
        juce::Path tri;
        tri.addTriangle (xi - 6.0f, track.getY() - 7.0f, xi + 6.0f, track.getY() - 7.0f, xi, track.getY());
        g.fillPath (tri);
    }

    g.setColour (colPanelEdge);
    g.drawRect (track, 1.0f);
}

void DCOffsetMeterEditor::drawHistory (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto rf = area.toFloat();
    g.setColour (colPanel);
    g.fillRoundedRectangle (rf, 8.0f);
    g.setColour (colPanelEdge);
    g.drawRoundedRectangle (rf.reduced (0.5f), 8.0f, 1.0f);

    auto r = area.reduced (12, 10);
    auto title = r.removeFromTop (16);
    g.setColour (colDim);
    g.setFont (uiFont (11.0f, true));
    g.drawText (u8 ("VERLAUF KURZZEIT-DC (60 s, % FS, log. Skala)"), title, juce::Justification::centredLeft);

    const bool mono = proc.numActiveChannels.load() < 2;
    {
        auto lg = title;
        for (int ch = mono ? 0 : 1; ch >= 0; --ch)
        {
            auto item = lg.removeFromRight (34);
            g.setColour (colChannel[ch]);
            g.fillRect (item.getX(), item.getCentreY() - 1, 14, 3);
            g.setFont (uiFont (11.0f, true));
            g.drawText (mono ? "M" : (ch == 0 ? "L" : "R"), item.withTrimmedLeft (18), juce::Justification::centredLeft);
        }
    }

    r.removeFromTop (4);
    auto xLabels = r.removeFromBottom (14);
    auto yLabels = r.removeFromLeft (52);
    auto plot = r.toFloat();

    const float cy = plot.getCentreY();
    const float halfH = plot.getHeight() * 0.5f;
    auto yAt = [&] (float pos) { return cy - pos * halfH; };

    // zones
    const struct { float a, b; juce::Colour c; } zones[] = {
        { 0.00f, 0.25f, colGreen }, { 0.25f, 0.50f, colAmber }, { 0.50f, 1.00f, colRed } };
    for (const auto& z : zones)
    {
        g.setColour (z.c.withAlpha (0.07f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (plot.getX(), yAt (z.b), plot.getRight(), yAt (z.a)));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (plot.getX(), yAt (-z.a), plot.getRight(), yAt (-z.b)));
    }

    // grid + y labels
    g.setFont (monoFont (10.0f));
    const char* tickText[] = { "0.01", "0.1", "1" };
    for (int i = 0; i < 3; ++i)
    {
        const float pos = 0.25f * (float) (i + 1);
        for (int sgn : { -1, 1 })
        {
            const float y = yAt ((float) sgn * pos);
            g.setColour (colGrid);
            g.drawHorizontalLine ((int) std::round (y), plot.getX(), plot.getRight());
            g.setColour (colDim);
            g.drawText ((sgn < 0 ? "-" : "+") + juce::String (tickText[i]),
                        juce::Rectangle<float> ((float) yLabels.getX(), y - 7.0f, (float) yLabels.getWidth() - 6.0f, 14.0f),
                        juce::Justification::centredRight);
        }
    }
    g.setColour (colText.withAlpha (0.45f));
    g.drawHorizontalLine ((int) std::round (cy), plot.getX(), plot.getRight());
    g.setColour (colDim);
    g.drawText ("0", juce::Rectangle<float> ((float) yLabels.getX(), cy - 7.0f, (float) yLabels.getWidth() - 6.0f, 14.0f),
                juce::Justification::centredRight);

    // vertical time grid every 10 s
    for (int s = 0; s <= 60; s += 10)
    {
        const float x = plot.getRight() - plot.getWidth() * (float) s / 60.0f;
        g.setColour (colGrid.withAlpha (0.6f));
        if (s > 0 && s < 60)
            g.drawVerticalLine ((int) std::round (x), plot.getY(), plot.getBottom());
        g.setColour (colDim);
        const juce::String t = s == 0 ? u8 ("jetzt") : ("-" + juce::String (s) + " s");
        auto lb = juce::Rectangle<float> (x - 25.0f, (float) xLabels.getY(), 50.0f, (float) xLabels.getHeight());
        auto just = juce::Justification::centred;
        if (s == 0)  { lb = lb.withX (x - 50.0f); just = juce::Justification::centredRight; }
        if (s == 60) { lb = lb.withX (x);         just = juce::Justification::centredLeft; }
        g.drawText (t, lb, just);
    }

    // curves
    const int w = proc.historyWriteIndex.load (std::memory_order_acquire);
    const int L = DCOffsetMeterProcessor::historyLength;
    const int count = juce::jmin (w, L);
    if (count >= 2)
    {
        g.saveState();
        g.reduceClipRegion (plot.toNearestInt());
        for (int ch = mono ? 0 : 1; ch >= 0; --ch)
        {
            juce::Path p;
            for (int i = 0; i < count; ++i)
            {
                const int idx = (w - count + i) % L;
                const float v = proc.history[(size_t) ch][(size_t) idx].load (std::memory_order_relaxed);
                const float x = plot.getRight() - plot.getWidth() * (float) (count - 1 - i) / (float) (L - 1);
                const float y = yAt (symlog (v));
                if (i == 0) p.startNewSubPath (x, y);
                else        p.lineTo (x, y);
            }
            g.setColour (colChannel[ch]);
            g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        }
        g.restoreState();
    }
}

void DCOffsetMeterEditor::drawFooterInfo (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto r = area.withTrimmedLeft (96 + 12 + 190 + 12);

    const juce::String info = u8 ("Integrationszeit ") + formatTime (proc.integratedSeconds.load());
    g.setFont (uiFont (12.5f));
    g.setColour (colText);
    g.drawText (info, r.removeFromLeft (170), juce::Justification::centredLeft);

    // legend
    struct Item { juce::Colour c; const char* t; };
    const Item items[] = { { colRed, "\xe2\x89\xa5 0.1 %" }, { colAmber, "< 0.1 %" }, { colGreen, "< 0.01 %" } };
    g.setFont (uiFont (11.5f));
    for (const auto& it : items)
    {
        const juce::String t = juce::String::fromUTF8 (it.t);
        auto item = r.removeFromRight (juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), t) + 26);
        g.setColour (it.c);
        g.fillEllipse ((float) item.getX() + 4.0f, (float) item.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (colDim);
        g.drawText (t, item.withTrimmedLeft (16), juce::Justification::centredLeft);
    }
}
