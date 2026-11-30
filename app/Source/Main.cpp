/*
  PluginClean - audit and uninstall audio plug-ins (Mac AU / VST / VST3 / CLAP / AAX, Windows VST3 / VST2 / CLAP / AAX).
  A port of au_plugin_cleanup.py to a native app. Nothing is ever hard-deleted: everything goes to the Trash.
  MIT licence. (c) 2026 nrbessmer / Tully EDM Vibe
*/
#include <juce_gui_extra/juce_gui_extra.h>
#include "Scanner.h"
#include "Trash.h"
#include "Updates.h"
#include "TullyNeon.h"
#include "TullyLicence.h"
#include "BinaryData.h"

using namespace pc;

//==============================================================================
class Table : public juce::Component, public juce::TableListBoxModel
{
public:
    // how a column reads: Strong = the row's name, Dim = secondary, Num = versions/dates/sizes (right-aligned),
    // Badge = a coloured status pill, Link = a clickable address
    enum class Style { Text, Strong, Dim, Num, Badge, Link };
    struct Col { juce::String name; int width; bool stretch; Style style = Style::Text; };
    std::function<int()> rows;
    std::function<juce::String (int row, int col)> text;
    std::function<juce::Colour (int row)> colour;       // the row's text colour (Strong / Text columns)
    std::function<bool (int row)> checked;
    std::function<void (int row)> toggle;
    std::function<void (int col, bool fwd)> sort;
    std::function<void (int row, const juce::MouseEvent&)> menu;
    std::function<juce::Colour (int row)> dot;          // when set, column 1 shows a status dot instead of a tick box
    std::function<juce::Colour (int row)> badge;        // the colour of Badge columns (falls back to dot, then the row colour)
    std::function<void (int row)> open;                 // double-click a row
    int linkColumn = -1;                                // a single click in this column also opens

    explicit Table (std::vector<Col> c) : cols (std::move (c))
    {
        box.setModel (this);
        box.setRowHeight (32);
        box.setColour (juce::ListBox::backgroundColourId, neon::Pal::night0.withAlpha (0.75f));
        box.setColour (juce::ListBox::outlineColourId, neon::Pal::edge.withAlpha (0.6f));
        box.setOutlineThickness (1);
        box.setMultipleSelectionEnabled (true);
        box.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, neon::Pal::edge);
        box.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId, neon::Pal::edge);
        auto& h = box.getHeader();
        h.setLookAndFeel (&headerLnf);
        for (int i = 0; i < (int) cols.size(); ++i)
            h.addColumn (cols[(size_t) i].name, i + 1, cols[(size_t) i].width, 30, -1,
                         juce::TableHeaderComponent::defaultFlags & ~(i == 0 ? juce::TableHeaderComponent::sortable : 0));
        h.setStretchToFitActive (true);
        h.setSize (h.getWidth(), 34);
        box.setHeaderHeight (34);
        addAndMakeVisible (box);
    }
    ~Table() override { box.getHeader().setLookAndFeel (nullptr); }
    void resized() override { box.setBounds (getLocalBounds()); }
    void refresh() { box.updateContent(); box.repaint(); }
    juce::SparseSet<int> selection() const { return box.getSelectedRows(); }

    int getNumRows() override { return rows ? rows() : 0; }
    void paintRowBackground (juce::Graphics& g, int row, int w, int h, bool sel) override
    {
        g.fillAll (row % 2 ? juce::Colour (0xff1a212b) : juce::Colour (0xff151b23));
        if (sel)
        {
            g.fillAll (neon::Pal::blue.withAlpha (0.24f));
            g.setColour (neon::Pal::blue); g.fillRect (0, 0, 3, h);
        }
        g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (0, h - 1, w, 1);
    }
    void paintCell (juce::Graphics& g, int row, int col, int w, int h, bool) override
    {
        if (col == 1 && dot)
        {
            g.setColour (dot (row)); g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre ({ w * 0.5f, h * 0.5f }));
            return;
        }
        if (col == 1)
        {
            const bool on = checked && checked (row);
            auto b = juce::Rectangle<float> (16, 16).withCentre ({ w * 0.5f, h * 0.5f });
            g.setColour (on ? neon::Pal::blue : neon::Pal::night0); g.fillRoundedRectangle (b, 4.0f);
            g.setColour (on ? juce::Colours::white.withAlpha (0.45f) : neon::Pal::edge.brighter (0.2f)); g.drawRoundedRectangle (b, 4.0f, 1.2f);
            if (on) { juce::Path t; t.startNewSubPath (b.getX() + 3.5f, b.getCentreY()); t.lineTo (b.getX() + 7, b.getBottom() - 4); t.lineTo (b.getRight() - 3.5f, b.getY() + 4);
                      g.setColour (juce::Colours::white); g.strokePath (t, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
            return;
        }
        const auto s = text ? text (row, col) : juce::String();
        const auto style = juce::isPositiveAndBelow (col - 1, (int) cols.size()) ? cols[(size_t) col - 1].style : Style::Text;
        const auto rowColour = colour ? colour (row) : neon::Pal::text;
        const int pad = 10;
        switch (style)
        {
            case Style::Badge:
            {
                if (s.isEmpty()) return;
                const auto c = badge ? badge (row) : dot ? dot (row) : rowColour;
                const auto f = neon::font (12.0f, "Demi Bold");
                const float tw = juce::jmin ((float) w - 2 * pad, juce::GlyphArrangement::getStringWidth (f, s) + 18.0f);
                auto b = juce::Rectangle<float> ((float) pad - 2, (h - 20) * 0.5f, tw, 20.0f);
                g.setColour (c.withAlpha (0.16f)); g.fillRoundedRectangle (b, 10.0f);
                g.setColour (c.withAlpha (0.55f)); g.drawRoundedRectangle (b, 10.0f, 1.0f);
                g.setColour (c.brighter (0.15f)); g.setFont (f);
                g.drawText (s, b.reduced (8, 0), juce::Justification::centred, true);
                return;
            }
            case Style::Num:
                g.setColour (rowColour == neon::Pal::text ? neon::Pal::text.withAlpha (0.85f) : rowColour);
                g.setFont (neon::font (13.0f, "Medium"));
                g.drawText (s, pad, 0, w - 2 * pad, h, juce::Justification::centredRight, true);
                return;
            case Style::Link:
                g.setColour (neon::Pal::blue.brighter (0.5f)); g.setFont (neon::font (13.0f, "Medium"));
                g.drawText (s, pad, 0, w - 2 * pad, h, juce::Justification::centredLeft, true);
                return;
            case Style::Dim:
                g.setColour (neon::Pal::dim); g.setFont (neon::font (13.0f, "Regular"));
                g.drawText (s, pad, 0, w - 2 * pad, h, juce::Justification::centredLeft, true);
                return;
            case Style::Strong:
                g.setColour (rowColour); g.setFont (neon::font (14.0f, "Demi Bold"));
                g.drawText (s, pad, 0, w - 2 * pad, h, juce::Justification::centredLeft, true);
                return;
            case Style::Text:
            default:
                g.setColour (rowColour); g.setFont (neon::font (13.5f, "Medium"));
                g.drawText (s, pad, 0, w - 2 * pad, h, juce::Justification::centredLeft, true);
                return;
        }
    }
    void cellClicked (int row, int col, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (menu) menu (row, e); return; }
        if (col == linkColumn && open) { open (row); return; }
        if (col == 1 && toggle) { toggle (row); refresh(); }
    }
    void cellDoubleClicked (int row, int, const juce::MouseEvent&) override { if (open) open (row); }
    juce::String getCellTooltip (int row, int col) override { return text && col > 1 ? text (row, col) : juce::String(); }
    void sortOrderChanged (int col, bool fwd) override { if (sort) sort (col, fwd); refresh(); }
    void returnKeyPressed (int) override {}
    void deleteKeyPressed (int) override {}

    // the column header: quiet, upper-case, tracked labels on a solid strip, with a sort arrow
    struct HeaderLnf : public neon::LookAndFeel
    {
        HeaderLnf() : neon::LookAndFeel (neon::Pal::blue) {}
        void drawTableHeaderBackground (juce::Graphics& g, juce::TableHeaderComponent& h) override
        {
            g.fillAll (juce::Colour (0xff232c38));
            g.setColour (neon::Pal::edge); g.fillRect (0, h.getHeight() - 1, h.getWidth(), 1);
        }
        void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent&, const juce::String& name, int, int w, int h,
                                    bool over, bool, int flags) override
        {
            if (over) g.fillAll (juce::Colours::white.withAlpha (0.04f));
            g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (w - 1, 8, 1, h - 16);
            auto area = juce::Rectangle<int> (10, 0, w - 20, h);
            if ((flags & (juce::TableHeaderComponent::sortedForwards | juce::TableHeaderComponent::sortedBackwards)) != 0)
            {
                juce::Path p; const auto a = area.removeFromRight (12).toFloat().withSizeKeepingCentre (8, 5);
                if ((flags & juce::TableHeaderComponent::sortedForwards) != 0) p.addTriangle (a.getX(), a.getBottom(), a.getRight(), a.getBottom(), a.getCentreX(), a.getY());
                else p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
                g.setColour (neon::Pal::blue.brighter (0.4f)); g.fillPath (p);
            }
            g.setColour (neon::Pal::dim.brighter (0.25f));
            g.setFont (neon::font (11.5f, "Demi Bold").withExtraKerningFactor (0.08f));
            g.drawText (name.toUpperCase(), area, juce::Justification::centredLeft, true);
        }
    };
    HeaderLnf headerLnf;
    juce::TableListBox box;
private:
    std::vector<Col> cols;
};

//==============================================================================
class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent()
        : plugTable ({ { "", 44, false }, { "Plug-in", 240, true, Table::Style::Strong }, { "Vendor", 180, false, Table::Style::Dim },
                       { "Function", 220, true, Table::Style::Dim }, { "Formats", 130, false }, { "Version", 100, false, Table::Style::Num },
                       { "Date", 105, false, Table::Style::Num } }),
          hitTable ({ { "", 44, false }, { "Type", 100, false, Table::Style::Dim }, { "Match", 96, false, Table::Style::Badge },
                      { "Path", 430, true, Table::Style::Text }, { "Size", 90, false, Table::Style::Num }, { "Why", 280, true, Table::Style::Dim } }),
          updTable ({ { "", 34, false }, { "Plug-in", 190, true, Table::Style::Strong }, { "Vendor", 140, false, Table::Style::Dim },
                      { "Installed", 90, false, Table::Style::Num }, { "Latest", 90, false, Table::Style::Num },
                      { "Status", 160, false, Table::Style::Badge }, { "Link", 170, false, Table::Style::Link }, { "What to do", 420, true, Table::Style::Dim } })
    {
        setLookAndFeel (&lnf);
        logo = juce::ImageCache::getFromMemory (BinaryData::TullyLogo_png, BinaryData::TullyLogo_pngSize);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &plugTable, &hitTable, &updTable, &status, &rescanBtn, &nextBtn, &backBtn, &removeBtn,
                                                                             &dryRun, &vendorBox, &sortBox, &legend, &adminBtn, &title, &updatesBtn, &openBtn, &stopBtn, &runBtn })
            addAndMakeVisible (c);
        dryRun.setToggleState (true, juce::dontSendNotification);
        dryRun.setTooltip ("Dry run: show what would be removed and touch nothing. Turns itself back on after every real removal.");
        status.setFont (neon::font (13.0f)); status.setColour (juce::Label::textColourId, neon::Pal::dim);
        legend.setFont (neon::font (12.0f)); legend.setColour (juce::Label::textColourId, neon::Pal::dim);
        legend.setText (juce::String::fromUTF8 ("green = proven  \xc2\xb7  amber = likely  \xc2\xb7  red = shared vendor folder  \xc2\xb7  grey = belongs to a plug-in you keep"), juce::dontSendNotification);
        title.setFont (neon::font (15.0f, "Demi Bold")); title.setColour (juce::Label::textColourId, neon::Pal::text);
        sortBox.addItemList ({ "Alphabetical", "By function", "By vendor", "Newest first" }, 1);
        sortBox.setSelectedId (1, juce::dontSendNotification);
        sortBox.onChange = [this] { const int c[] = { 2, 4, 3, 7 }; sortPlugins (c[sortBox.getSelectedId() - 1], sortBox.getSelectedId() != 4); plugTable.refresh(); };
        vendorBox.setTextWhenNothingSelected ("Select all by vendor...");
        vendorBox.onChange = [this] { const auto v = vendorBox.getText().upToLastOccurrenceOf ("  (", false, false); vendorBox.setSelectedId (0, juce::dontSendNotification); if (v.isNotEmpty()) setVendor (v, true); };
        rescanBtn.onClick = [this] { startScan(); };
        nextBtn.onClick = [this] { startSweep(); };
        backBtn.onClick = [this] { showStage (1); };
        removeBtn.onClick = [this] { doRemove(); };
        adminBtn.setTooltip ("Windows: some plug-ins live in Program Files and can only be removed as administrator. This starts PluginClean again with administrator rights.");
        adminBtn.onClick = [] { if (relaunchElevated()) juce::JUCEApplication::quit(); };
        removeBtn.setColour (juce::TextButton::buttonColourId, neon::Pal::pink.withAlpha (0.75f));
        nextBtn.setColour (juce::TextButton::buttonColourId, neon::Pal::blue);
        updatesBtn.setTooltip ("Searches the web for the newest version of each ticked plug-in (or every plug-in when none is ticked), and says what to do to update.");
        updatesBtn.onClick = [this] { startUpdateCheck(); };
        stopBtn.onClick = [this] { cancel = true; };
        openBtn.onClick = [this] { for (int i = 0; i < updTable.selection().size(); ++i) openLink (updTable.selection()[i]); };
        runBtn.setTooltip ("Runs the update for the highlighted plug-ins: opens the vendor's updater app when it is installed (Native Access, Arturia Software Center, Slate Digital Connect...), otherwise the plug-in's page to download the new installer.");
        runBtn.setColour (juce::TextButton::buttonColourId, neon::Pal::blue);
        runBtn.onClick = [this] { runUpdates(); };

        // updates table
        updTable.rows = [this] { const juce::ScopedLock sl (updLock); return (int) updates.size(); };
        updTable.dot = [this] (int r) -> juce::Colour
        {
            const juce::ScopedLock sl (updLock);
            if (! juce::isPositiveAndBelow (r, (int) updates.size())) return neon::Pal::dim;
            switch (updates[(size_t) r].state) { case UpState::Update: return neon::Pal::amber; case UpState::Current: return neon::Pal::green; case UpState::Check: return neon::Pal::blue; default: return neon::Pal::dim; }
        };
        updTable.colour = [this] (int r) { const juce::ScopedLock sl (updLock); return juce::isPositiveAndBelow (r, (int) updates.size()) && updates[(size_t) r].state == UpState::Update ? neon::Pal::amber : neon::Pal::text; };
        updTable.text = [this] (int r, int c) -> juce::String
        {
            const juce::ScopedLock sl (updLock);
            if (! juce::isPositiveAndBelow (r, (int) updates.size())) return {};
            const auto& u = updates[(size_t) r];
            const auto dash = juce::String::fromUTF8 ("\xe2\x80\x94");
            switch (c) { case 2: return u.name; case 3: return u.vendor; case 4: return u.installed.isEmpty() ? dash : u.installed;
                         case 5: return u.latest.isEmpty() ? dash : u.latest + (u.exact ? "" : "?");
                         case 6: return upStateName (u.state); case 7: return u.source.isNotEmpty() ? u.source : hostOf (u.link); case 8: return u.todo; default: return {}; }
        };
        updTable.open = [this] (int r) { openLink (r); };
        updTable.linkColumn = 7;
        updTable.sort = [this] (int c, bool fwd) { sortUpdates (c, fwd); };

        // plug-in table
        plugTable.rows = [this] { return (int) plugins.size(); };
        plugTable.checked = [this] (int r) { return juce::isPositiveAndBelow (r, (int) plugins.size()) && plugins[(size_t) r].checked; };
        plugTable.toggle = [this] (int r) { if (juce::isPositiveAndBelow (r, (int) plugins.size())) plugins[(size_t) r].checked = ! plugins[(size_t) r].checked; updateStatus(); };
        plugTable.colour = [this] (int r) { return juce::isPositiveAndBelow (r, (int) plugins.size()) && plugins[(size_t) r].weakName() ? neon::Pal::amber : neon::Pal::text; };
        plugTable.text = [this] (int r, int c) -> juce::String
        {
            if (! juce::isPositiveAndBelow (r, (int) plugins.size())) return {};
            const auto& p = plugins[(size_t) r];
            switch (c) { case 2: return p.name; case 3: return p.vendor; case 4: return p.purpose; case 5: return p.formats();
                         case 6: return UpdateChecker::installedVersion (p); case 7: return p.dateStr(); default: return {}; }
        };
        plugTable.sort = [this] (int c, bool fwd) { sortPlugins (c, fwd); };
        plugTable.menu = [this] (int r, const juce::MouseEvent&) { rowMenu (r); };
        plugTable.box.addKeyListener (&spaceKey);
        spaceKey.onSpace = [this] { for (int i = 0; i < plugTable.selection().size(); ++i) { const int r = plugTable.selection()[i]; if (juce::isPositiveAndBelow (r, (int) plugins.size())) plugins[(size_t) r].checked = ! plugins[(size_t) r].checked; } plugTable.refresh(); updateStatus(); };

        // removal table
        hitTable.rows = [this] { return (int) hits.size(); };
        hitTable.checked = [this] (int r) { return juce::isPositiveAndBelow (r, (int) hits.size()) && hits[(size_t) r].checked; };
        hitTable.toggle = [this] (int r) { toggleHit (r); };
        hitTable.badge = [this] (int r) -> juce::Colour
        {
            if (! juce::isPositiveAndBelow (r, (int) hits.size())) return neon::Pal::text;
            switch (hits[(size_t) r].conf) { case Conf::Exact: return neon::Pal::green; case Conf::Likely: return neon::Pal::amber; case Conf::Shared: return juce::Colour (0xffff6b6b); default: return neon::Pal::dim; }
        };
        hitTable.text = [this] (int r, int c) -> juce::String
        {
            if (! juce::isPositiveAndBelow (r, (int) hits.size())) return {};
            const auto& h = hits[(size_t) r];
            switch (c) { case 2: return h.kind; case 3: return confName (h.conf); case 4: return h.path.getFullPathName();
                         case 5: return (h.sizePartial ? juce::String::fromUTF8 ("\xe2\x89\xa5 ") : juce::String()) + humanSize (h.size); case 6: return h.reason; default: return {}; }
        };
        hitTable.sort = [this] (int c, bool fwd) { sortHits (c, fwd); };

        setSize (1120, 720);
        showStage (1);
        tully::addActivation (*this);   // purchase activation ($29), the same as the plug-ins
        juce::MessageManager::callAsync ([this] { startScan(); });
    }
    ~MainComponent() override { cancel = true; if (worker.joinable()) worker.join(); stopTimer(); setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        neon::paintBackdrop (g, getLocalBounds(), neon::Pal::blue, backdrop);
        neon::paintHeader (g, { 0, 0, getWidth(), 72 }, logo, "Plugin Clean", "audit + uninstall audio plug-ins  -  everything goes to the Trash   v" + juce::String (PLUGINCLEAN_VERSION),
                           neon::Pal::blue, getWidth() - 20);
        neon::glassPanel (g, panel.toFloat(), neon::Pal::blue, {});
    }

    void resized() override
    {
        auto b = getLocalBounds(); b.removeFromTop (72); b = b.reduced (14);
        auto top = b.removeFromTop (30); b.removeFromTop (8);
        auto bottom = b.removeFromBottom (32); b.removeFromBottom (8);
        panel = b;
        title.setBounds (top.removeFromLeft (220));
        if (stage == 3) legend.setBounds (top);
        else if (stage == 1) { vendorBox.setBounds (top.removeFromRight (280)); top.removeFromRight (10); sortBox.setBounds (top.removeFromRight (160)); }
        else legend.setBounds (top);
        plugTable.setBounds (b.reduced (6)); hitTable.setBounds (b.reduced (6)); updTable.setBounds (b.reduced (6));
        auto r = bottom;
        if (stage == 1) { nextBtn.setBounds (r.removeFromRight (120)); r.removeFromRight (12); dryRun.setBounds (r.removeFromRight (100)); r.removeFromRight (8); rescanBtn.setBounds (r.removeFromRight (100));
                          r.removeFromRight (8); updatesBtn.setBounds (r.removeFromRight (170)); }
        else if (stage == 3) { runBtn.setBounds (r.removeFromRight (120)); r.removeFromRight (12); openBtn.setBounds (r.removeFromRight (110)); r.removeFromRight (8); stopBtn.setBounds (r.removeFromRight (90)); r.removeFromRight (8); backBtn.setBounds (r.removeFromRight (90)); }
        else { removeBtn.setBounds (r.removeFromRight (120)); r.removeFromRight (12); dryRun.setBounds (r.removeFromRight (100)); r.removeFromRight (8); backBtn.setBounds (r.removeFromRight (100)); }
        if (stage != 3) { r.removeFromRight (8); stopBtn.setBounds (r.removeFromRight (90)); }   // shown while a scan / search runs
        r.removeFromRight (8);
        adminBtn.setBounds (r.removeFromRight (190));
        status.setBounds (r);
    }

public:
    bool scanned() const { return ! busy && ! plugins.empty(); }
    void tickSome (int n) { for (int i = 0; i < n && i < (int) plugins.size(); ++i) plugins[(size_t) (i * 3) % plugins.size()].checked = true; plugTable.refresh(); updateStatus(); }
private:
    struct SpaceKey : public juce::KeyListener
    {
        std::function<void()> onSpace;
        bool keyPressed (const juce::KeyPress& k, juce::Component*) override { if (k == juce::KeyPress::spaceKey && onSpace) { onSpace(); return true; } return false; }
    };

    void showStage (int s)
    {
        stage = s;
        plugTable.setVisible (s == 1); hitTable.setVisible (s == 2); updTable.setVisible (s == 3);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &rescanBtn, &nextBtn, &vendorBox, &sortBox, &updatesBtn }) c->setVisible (s == 1);
        for (juce::Component* c : std::initializer_list<juce::Component*> { &removeBtn }) c->setVisible (s == 2);
        dryRun.setVisible (s != 3); backBtn.setVisible (s != 1); legend.setVisible (s != 1);
        openBtn.setVisible (s == 3); stopBtn.setVisible (s == 3 || busy); runBtn.setVisible (s == 3);
        legend.setText (s == 3 ? juce::String::fromUTF8 ("amber = update available  \xc2\xb7  green = up to date  \xc2\xb7  blue = check the link  \xc2\xb7  grey = not found.   \"?\" = found by web search: confirm on the link.  Double-click a row to open it.")
                               : juce::String::fromUTF8 ("green = proven  \xc2\xb7  amber = likely  \xc2\xb7  red = shared vendor folder  \xc2\xb7  grey = belongs to a plug-in you keep"), juce::dontSendNotification);
       #if JUCE_WINDOWS
        adminBtn.setVisible (! isElevated());
       #else
        adminBtn.setVisible (false);
       #endif
        title.setText (s == 1 ? "Installed plug-ins" : s == 2 ? "Files to remove" : "Updates", juce::dontSendNotification);
        if (s == 1) { refreshVendors(); updateStatus(); } else if (s == 2) updateHitStatus();
        resized(); repaint();
    }

    // ---- background work: the UI never spins
    bool runAsync (std::function<void()> work, std::function<void()> done, const juce::String& first)
    {
        if (busy) { tellBusy(); return false; }
        busy = true; cancel = false; setProgress ({}); status.setText (first, juce::dontSendNotification);
        stopBtn.setVisible (true); resized();
        if (worker.joinable()) worker.join();
        onDone = std::move (done);
        worker = std::thread ([this, work] { work(); finished = true; });
        startTimerHz (15);
        return true;
    }
    void tellBusy()
    {
        status.setText (juce::String::fromUTF8 ("Still working on the last task \xe2\x80\x94 wait for it to finish, or press Stop."), juce::dontSendNotification);
    }
    void timerCallback() override
    {
        { const juce::ScopedLock sl (progLock); if (progressText.isNotEmpty()) status.setText (progressText, juce::dontSendNotification); }
        if (stage == 3 && updDirty.exchange (false)) updTable.refresh();
        if (finished.exchange (false))
        {
            stopTimer(); if (worker.joinable()) worker.join(); busy = false;
            stopBtn.setVisible (stage == 3); resized();
            if (onDone) onDone();
        }
    }
    void setProgress (const juce::String& s) { const juce::ScopedLock sl (progLock); progressText = s; }

    void startScan()
    {
        auto result = std::make_shared<std::vector<Plugin>>();
        runAsync ([this, result] { *result = scan ([this] (const juce::String& s) { setProgress (s); }, cancel); },
                  [this, result]
                  {
                      if (cancel && ! plugins.empty()) { setProgress ({}); status.setText ("Scan stopped - showing the previous list.", juce::dontSendNotification); return; }
                      plugins = std::move (*result); sortPlugins (2, true); showStage (1); plugTable.refresh();
                      if (cancel) status.setText ("Scan stopped - the list may be incomplete. Press Rescan for the full list.", juce::dontSendNotification);
                  }, "Scanning plug-in folders...");
    }

    void startSweep()
    {
        juce::StringArray weak; int n = 0;
        for (auto& p : plugins) if (p.checked) { ++n; if (p.weakName()) weak.add (p.name); }
        if (n == 0) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Nothing selected", "Tick the box next to at least one plug-in."); return; }
        if (busy) { tellBusy(); return; }
        auto go = [this]
        {
            auto result = std::make_shared<std::vector<Hit>>();
            auto snapshot = std::make_shared<std::vector<Plugin>> (plugins);
            runAsync ([this, result, snapshot] { *result = findRelated (*snapshot, [this] (const juce::String& s) { setProgress ("Searching - " + s + "..."); }, &cancel); },
                      [this, result]
                      {
                          if (cancel) { setProgress ({}); status.setText ("Search stopped - nothing was changed.", juce::dontSendNotification); return; }
                          hits = std::move (*result); showStage (2); hitTable.refresh();
                      }, "Searching...");
        };
        if (weak.isEmpty()) { go(); return; }
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Short names",
            "These names are too short to match support files reliably:\n\n" + weak.joinIntoString (", ") + "\n\nOnly the plug-in bundles themselves will be found. Continue?",
            "Continue", "Cancel", this, juce::ModalCallbackFunction::create ([go] (int r) { if (r == 1) go(); }));
    }

    // ---- updates
    void startUpdateCheck()
    {
        if (busy) { tellBusy(); return; }   // before clearing the list or switching page: the running task keeps its rows
        auto list = std::make_shared<std::vector<Plugin>>();
        for (auto& p : plugins) if (p.checked) list->push_back (p);
        if (list->empty())   // nothing ticked: the highlighted rows
            for (int i = 0; i < plugTable.selection().size(); ++i)
                if (const int r = plugTable.selection()[i]; juce::isPositiveAndBelow (r, (int) plugins.size())) list->push_back (plugins[(size_t) r]);
        const bool all = list->empty();
        if (all) *list = plugins;
        if (list->empty()) return;
        const int n = (int) list->size();
        if (n > 20 && ! confirmedLong)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Check " + juce::String (n) + " plug-ins?",
                "Each plug-in is one web search, and searches are paced so the search sites keep answering: checking " + juce::String (n)
                + " plug-ins takes about " + juce::String (juce::jmax (1, n * 8 / 60)) + " minutes. You can keep using your computer, and press Stop at any time: finished rows are remembered for a week, so the next check carries on where this one stopped.\n\n"
                  "To check only some, tick or highlight them first.",
                "Check all", "Cancel", this, juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1) { confirmedLong = true; startUpdateCheck(); confirmedLong = false; } }));
            return;
        }
        { const juce::ScopedLock sl (updLock); updates.clear(); }
        showStage (3); updTable.refresh();
        runAsync ([this, list]
                  {
                      UpdateChecker uc;
                      uc.note = [this] (const juce::String& s) { setProgress (s); };
                      uc.run (*list, [this] (int i, int total, const juce::String& nm) { setProgress ("Checking " + juce::String (i + 1) + " of " + juce::String (total) + ": " + nm + "..."); },
                              [this] (const UpdateInfo& u) { const juce::ScopedLock sl (updLock); updates.push_back (u); updDirty = true; }, cancel);
                  },
                  [this, all]
                  {
                      sortUpdates (1, true); updTable.refresh();
                      int up = 0, cur = 0, unk = 0; { const juce::ScopedLock sl (updLock); for (auto& u : updates) { up += u.state == UpState::Update; cur += u.state == UpState::Current; unk += u.state != UpState::Update && u.state != UpState::Current; } }
                      setProgress ({});
                      status.setText (juce::String (up) + " update(s) available  " + juce::String::fromUTF8 ("\xc2\xb7  ") + juce::String (cur) + " up to date  " + juce::String::fromUTF8 ("\xc2\xb7  ")
                                      + juce::String (unk) + " to check by hand" + (cancel ? juce::String ("  (stopped)") : juce::String()), juce::dontSendNotification);
                  },
                  all ? "Checking all " + juce::String (n) + " plug-ins (tick or highlight some first to check only those)..." : "Checking " + juce::String (n) + " plug-in(s)...");
    }
    // Update: the vendor's updater app when it is installed, else the plug-in's page (where the new installer is)
    void runUpdates()
    {
        juce::StringArray opened; std::set<juce::String> apps;
        auto sel = updTable.selection();
        if (sel.isEmpty())   // nothing highlighted: every row with an update
        {
            const juce::ScopedLock sl (updLock);
            for (int r = 0; r < (int) updates.size(); ++r) if (updates[(size_t) r].state == UpState::Update) sel.addRange ({ r, r + 1 });
        }
        if (sel.isEmpty()) { status.setText ("Highlight the plug-ins to update (or run Check for updates first).", juce::dontSendNotification); return; }
        for (int i = 0; i < sel.size(); ++i)
        {
            UpdateInfo u; { const juce::ScopedLock sl (updLock); if (! juce::isPositiveAndBelow (sel[i], (int) updates.size())) continue; u = updates[(size_t) sel[i]]; }
            if (u.manager.isNotEmpty())
            {
                if (apps.insert (u.manager).second && juce::File (u.manager).startAsProcess()) opened.add (juce::File (u.manager).getFileNameWithoutExtension());
            }
            else if (u.link.startsWith ("http")) { juce::URL (u.link).launchInDefaultBrowser(); opened.add (u.name); }
        }
        status.setText (opened.isEmpty() ? juce::String ("Nothing to open.") : "Opened: " + opened.joinIntoString (", ") + juce::String::fromUTF8 (" \xe2\x80\x94 quit your DAW before installing."), juce::dontSendNotification);
    }
    void openLink (int r)
    {
        juce::String link; { const juce::ScopedLock sl (updLock); if (juce::isPositiveAndBelow (r, (int) updates.size())) link = updates[(size_t) r].link; }
        if (link.startsWith ("https://") || link.startsWith ("http://")) juce::URL (link).launchInDefaultBrowser();
    }
    void sortUpdates (int col, bool fwd)
    {
        const juce::ScopedLock sl (updLock);
        auto ord = [] (UpState s) { return s == UpState::Update ? 0 : s == UpState::Check ? 1 : s == UpState::Current ? 3 : 2; };
        auto lt = [&] (const UpdateInfo& a, const UpdateInfo& b)
        {
            switch (col)
            {
                case 2: return a.name.compareIgnoreCase (b.name) < 0;
                case 3: return a.vendor.compareIgnoreCase (b.vendor) != 0 ? a.vendor.compareIgnoreCase (b.vendor) < 0 : a.name.compareIgnoreCase (b.name) < 0;
                default: return ord (a.state) != ord (b.state) ? ord (a.state) < ord (b.state) : a.name.compareIgnoreCase (b.name) < 0;
            }
        };
        std::stable_sort (updates.begin(), updates.end(), [&] (const UpdateInfo& a, const UpdateInfo& b) { return fwd ? lt (a, b) : lt (b, a); });
    }

    // ---- selection
    void refreshVendors()
    {
        std::map<juce::String, int> counts; for (auto& p : plugins) counts[p.vendor]++;
        vendorBox.clear (juce::dontSendNotification);
        int id = 1;
        std::vector<std::pair<juce::String, int>> v (counts.begin(), counts.end());
        std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.first.compareIgnoreCase (b.first) < 0; });
        for (auto& [name, n] : v) vendorBox.addItem (name + "  (" + juce::String (n) + ")", id++);
    }
    void setVendor (const juce::String& vendor, bool on)
    {
        int n = 0; for (auto& p : plugins) if (p.vendor == vendor && p.checked != on) { p.checked = on; ++n; }
        plugTable.refresh(); updateStatus();
        status.setText (juce::String (on ? "Selected " : "Deselected ") + juce::String (n) + " plug-in(s) from " + vendor + juce::String::fromUTF8 ("  \xc2\xb7  ") + juce::String (countChecked()) + " selected in total", juce::dontSendNotification);
    }
    void rowMenu (int r)
    {
        if (! juce::isPositiveAndBelow (r, (int) plugins.size())) return;
        const auto vendor = plugins[(size_t) r].vendor;
        int same = 0, on = 0; for (auto& p : plugins) if (p.vendor == vendor) { ++same; on += p.checked; }
        juce::PopupMenu m;
        m.addItem (1, "Select all " + juce::String (same) + " by " + vendor, on < same);
        m.addItem (2, "Deselect all by " + vendor, on > 0);
        m.addSeparator(); m.addItem (3, "Clear entire selection");
        m.showMenuAsync ({}, [this, vendor] (int c) { if (c == 1) setVendor (vendor, true); if (c == 2) setVendor (vendor, false); if (c == 3) { for (auto& p : plugins) p.checked = false; plugTable.refresh(); updateStatus(); } });
    }
    int countChecked() const { int n = 0; for (auto& p : plugins) n += p.checked; return n; }
    void updateStatus()
    {
        size_t nb = 0; for (auto& p : plugins) nb += p.bundles.size();
        status.setText (juce::String ((int) plugins.size()) + " plug-ins / " + juce::String ((int) nb) + juce::String::fromUTF8 (" bundles  \xc2\xb7  ") + juce::String (countChecked()) + " selected", juce::dontSendNotification);
    }
    void sortPlugins (int col, bool fwd)
    {
        auto lt = [col] (const Plugin& a, const Plugin& b)
        {
            switch (col)
            {
                case 1: return a.checked != b.checked ? a.checked : a.name.compareIgnoreCase (b.name) < 0;
                case 3: return a.vendor.compareIgnoreCase (b.vendor) != 0 ? a.vendor.compareIgnoreCase (b.vendor) < 0 : a.name.compareIgnoreCase (b.name) < 0;
                case 4: return a.purpose.compareIgnoreCase (b.purpose) != 0 ? a.purpose.compareIgnoreCase (b.purpose) < 0 : a.name.compareIgnoreCase (b.name) < 0;
                case 5: return a.formats() != b.formats() ? a.formats() < b.formats() : a.name.compareIgnoreCase (b.name) < 0;
                case 7: return a.modified < b.modified;
                case 6: return verCompare (UpdateChecker::installedVersion (a), UpdateChecker::installedVersion (b)) < 0;
                default: return a.name.compareIgnoreCase (b.name) < 0;
            }
        };
        std::stable_sort (plugins.begin(), plugins.end(), [&] (const Plugin& a, const Plugin& b) { return fwd ? lt (a, b) : lt (b, a); });
    }

    // ---- removal list
    void toggleHit (int r)
    {
        if (! juce::isPositiveAndBelow (r, (int) hits.size())) return;
        auto& h = hits[(size_t) r];
        if (! h.checked && h.conf == Conf::Conflict)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Risky removal", h.path.getFullPathName() + "\n\n" + h.reason + "\n\nTick it anyway?",
                "Tick it", "Cancel", this, juce::ModalCallbackFunction::create ([this, r] (int res) { if (res == 1 && juce::isPositiveAndBelow (r, (int) hits.size())) { hits[(size_t) r].checked = true; hitTable.refresh(); updateHitStatus(); } }));
            return;
        }
        h.checked = ! h.checked; updateHitStatus();
    }
    void sortHits (int col, bool fwd)
    {
        auto ord = [] (Conf c) { return c == Conf::Exact ? 0 : c == Conf::Likely ? 1 : c == Conf::Shared ? 2 : 3; };
        auto lt = [&] (const Hit& a, const Hit& b)
        {
            const auto pa = a.path.getFullPathName(), pb = b.path.getFullPathName();
            switch (col)
            {
                case 1: return a.checked != b.checked ? a.checked : pa.compareIgnoreCase (pb) < 0;
                case 2: return a.kind != b.kind ? a.kind < b.kind : pa.compareIgnoreCase (pb) < 0;
                case 5: return a.size < b.size;
                case 6: return a.reason.compareIgnoreCase (b.reason) != 0 ? a.reason.compareIgnoreCase (b.reason) < 0 : pa.compareIgnoreCase (pb) < 0;
                case 4: return pa.compareIgnoreCase (pb) < 0;
                default: return ord (a.conf) != ord (b.conf) ? ord (a.conf) < ord (b.conf) : (a.kind != b.kind ? a.kind < b.kind : pa.compareIgnoreCase (pb) < 0);
            }
        };
        std::stable_sort (hits.begin(), hits.end(), [&] (const Hit& a, const Hit& b) { return fwd ? lt (a, b) : lt (b, a); });
    }
    void updateHitStatus()
    {
        int on = 0, risky = 0; juce::int64 sz = 0;
        for (auto& h : hits) if (h.checked) { ++on; sz += h.size; if (h.conf == Conf::Shared || h.conf == Conf::Conflict) ++risky; }
        auto t = juce::String ((int) hits.size()) + juce::String::fromUTF8 (" candidates  \xc2\xb7  ") + juce::String (on) + juce::String::fromUTF8 (" ticked  \xc2\xb7  ") + humanSize (sz);
        if (risky) t << juce::String::fromUTF8 ("   \xe2\x9a\xa0 ") << risky << " risky";
        status.setText (t, juce::dontSendNotification);
    }

    void doRemove()
    {
        if (busy) { tellBusy(); return; }
        if (! tully::licence().ok()) { tully::addActivation (*this); return; }   // scanning is free to look at; removing needs the licence
        juce::Array<juce::File> chosen; juce::int64 total = 0; int risky = 0;
        for (auto& h : hits) if (h.checked) { chosen.add (h.path); total += h.size; if (h.conf == Conf::Shared || h.conf == Conf::Conflict) ++risky; }
        if (chosen.isEmpty()) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Nothing ticked", "No files are selected."); return; }
        if (dryRun.getToggleState())
        {
            juce::StringArray preview; for (int i = 0; i < juce::jmin (30, chosen.size()); ++i) preview.add (chosen[i].getFullPathName());
            juce::String more = chosen.size() > 30 ? juce::String::fromUTF8 ("\n\xe2\x80\xa6 and ") + juce::String (chosen.size() - 30) + " more" : juce::String();
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Dry run",
                juce::String (chosen.size()) + " item(s) would be removed, freeing about " + humanSize (total) + ".\n\n" + preview.joinIntoString ("\n") + more
                + juce::String::fromUTF8 ("\n\nNothing has been touched. Your ticks are still set \xe2\x80\x94 untick 'Dry run' and press Remove to go ahead."));
            return;
        }
        const juce::String warn = risky ? "\n\n" + juce::String (risky) + " item(s) are shared. Removing them can break plug-ins you keep." : juce::String();
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Remove",
            "Move " + juce::String (chosen.size()) + " item(s) to the " + trashName() + "?\nThis frees about " + humanSize (total) + "." + warn
           #if JUCE_MAC
            + "\n\nItems under /Library need your password (macOS asks once for all of them)."
           #endif
            , "Move to " + trashName(), "Cancel", this, juce::ModalCallbackFunction::create ([this, chosen] (int r) { if (r == 1) reallyRemove (chosen); }));
    }
    static juce::String trashName()
    {
       #if JUCE_WINDOWS
        return "Recycle Bin";
       #else
        return "Trash";
       #endif
    }

    // the moves (and the macOS password prompt) run on the worker thread, so the window never freezes
    void reallyRemove (juce::Array<juce::File> chosen)
    {
        struct Out { bool ok = false; juce::String detail; TrashResult res; };
        auto out = std::make_shared<Out>();
        runAsync ([out, chosen]
                  {
                      std::tie (out->ok, out->detail) = trashWorks();
                      if (out->ok) out->res = moveToTrash (chosen);
                  },
                  [this, out, chosen] { removalDone (chosen, out->ok, out->detail, out->res); },
                  "Moving " + juce::String (chosen.size()) + " item(s) to the " + trashName() + "...");
    }
    void removalDone (const juce::Array<juce::File>& chosen, bool ok, const juce::String& detail, const TrashResult& res)
    {
        if (! ok)
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "The " + trashName() + " is not working",
                "A preflight test could not move a throwaway file to the " + trashName() + " on this computer.\n\n" + detail + "\n\nNothing has been touched.");
            status.setText (juce::String::fromUTF8 ("Preflight failed \xe2\x80\x94 nothing removed."), juce::dontSendNotification);
            return;
        }
        juce::Array<juce::File> kept; for (auto& h : hits) if (! h.checked) kept.add (h.path);
        const auto log = writeLog (res.moved, res.failed, kept);
        juce::String msg = res.moved.isEmpty() ? juce::String ("Nothing was moved.") : "Verified " + juce::String (res.moved.size()) + " of " + juce::String (chosen.size()) + " item(s) moved to the " + trashName() + ".";
        if (! res.failed.isEmpty())
        {
            msg << "\n\n" << res.failed.size() << " could NOT be removed:";
            for (int i = 0; i < juce::jmin (5, res.failed.size()); ++i) msg << juce::String::fromUTF8 ("\n  \xe2\x80\xa2 ") << res.failed[i].substring (0, 140);
            if (res.failed.size() > 5) msg << juce::String::fromUTF8 ("\n  \xe2\x80\xa6 and ") << (res.failed.size() - 5) << " more (see the log)";
        }
        if (log != juce::File()) msg << "\n\nLog:\n" << log.getFullPathName();
        msg << "\n\nRestart your DAW and let it rescan plug-ins. Until you empty the " << trashName() << ", you can put things back.";
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Done", msg);
        dryRun.setToggleState (true, juce::dontSendNotification);   // re-arms after every live removal
        std::set<juce::String> gone; for (auto& f : res.moved) gone.insert (f.getFullPathName());
        hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (const Hit& h) { return gone.count (h.path.getFullPathName()) > 0; }), hits.end());
        for (auto& p : plugins) p.bundles.erase (std::remove_if (p.bundles.begin(), p.bundles.end(), [&] (const SubBundle& b) { return gone.count (b.path.getFullPathName()) > 0; }), p.bundles.end());
        plugins.erase (std::remove_if (plugins.begin(), plugins.end(), [] (const Plugin& p) { return p.bundles.empty(); }), plugins.end());
        showStage (1); plugTable.refresh();
    }

    neon::LookAndFeel lnf { neon::Pal::blue };
    neon::BackdropCache backdrop;
    juce::Image logo;
    Table plugTable, hitTable, updTable;
    juce::Label status, legend, title;
    juce::TextButton rescanBtn { "Rescan" }, nextBtn { juce::String::fromUTF8 ("Next \xe2\x80\xba") }, backBtn { juce::String::fromUTF8 ("\xe2\x80\xb9 Back") },
                     removeBtn { "Remove" }, adminBtn { "RUN AS ADMINISTRATOR" },
                     updatesBtn { "Check for updates" }, openBtn { "Open link" }, stopBtn { "Stop" }, runBtn { "Update" };
    juce::ToggleButton dryRun { "Dry run" };
    juce::ComboBox vendorBox, sortBox;
    SpaceKey spaceKey;
    juce::Rectangle<int> panel;
    std::vector<Plugin> plugins;
    std::vector<Hit> hits;
    std::vector<UpdateInfo> updates; juce::CriticalSection updLock; std::atomic<bool> updDirty { false };
    bool confirmedLong = false;
    int stage = 1;
    std::thread worker;
    std::atomic<bool> busy { false }, finished { false }, cancel { false };
    std::function<void()> onDone;
    juce::CriticalSection progLock; juce::String progressText;
};

//==============================================================================
class PluginCleanApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "PluginClean"; }
    const juce::String getApplicationVersion() override { return PLUGINCLEAN_VERSION; }
    // one copy at a time, except the administrator copy started by RUN AS ADMINISTRATOR (this copy is still closing then)
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameters().contains ("--elevated"); }
    void initialise (const juce::String& cmd) override
    {
        tully::licence ("PluginClean");
        if (cmd.contains ("--selftest")) { selfTest(); return; }
        if (cmd.contains ("--shot"))
        {   // --shot out.png: the window after a scan, for the product page
            auto mc = std::make_unique<MainComponent>();
            const auto until = juce::Time::getMillisecondCounter() + 60000;
            while (juce::Time::getMillisecondCounter() < until && ! mc->scanned()) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
            mc->tickSome (5);
            auto img = mc->createComponentSnapshot (mc->getLocalBounds(), true, 2.0f);
            juce::File f (cmd.fromFirstOccurrenceOf ("--shot", false, false).trim().unquoted()); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
            setApplicationReturnValue (0); quit(); return;
        }
       #if JUCE_MAC
        if (isElevated()) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Do not run PluginClean as root",
            "As root the Trash is root's own and Finder automation fails. Start it normally: macOS asks for your password when it is needed."); }
       #endif
        window = std::make_unique<Window>();
    }
    void shutdown() override { window.reset(); }
    void systemRequestedQuit() override { quit(); }

    // --selftest: scan and score without touching anything; prints what a sweep would find for the first plug-in
    void selfTest()
    {
        std::atomic<bool> c { false };
        auto ps = pc::scan ({}, c);
        printf ("scan: %d plug-ins\n", (int) ps.size());
        for (size_t i = 0; i < juce::jmin<size_t> (8, ps.size()); ++i) printf ("  %-30s %-22s %-12s %s\n", ps[i].name.toRawUTF8(), ps[i].vendor.toRawUTF8(), ps[i].formats().toRawUTF8(), ps[i].purpose.toRawUTF8());
        const auto pick = juce::SystemStats::getEnvironmentVariable ("PC_PICK", "");
        for (auto& p : ps) if (pick.isNotEmpty() && p.name.containsIgnoreCase (pick)) p.checked = true;
        if (pick.isNotEmpty())
        {
            auto hs = pc::findRelated (ps, {});
            printf ("sweep for '%s': %d candidates\n", pick.toRawUTF8(), (int) hs.size());
            for (auto& h : hs) printf ("  [%s] %-8s %-9s %s  (%s)\n", h.checked ? "x" : " ", h.kind.toRawUTF8(), pc::confName (h.conf).toRawUTF8(), h.path.getFullPathName().toRawUTF8(), h.reason.toRawUTF8());
        }
        const auto upd = juce::SystemStats::getEnvironmentVariable ("PC_UPDATES", "");
        if (upd.isNotEmpty())
        {
            std::vector<pc::Plugin> sel;
            for (auto& p : ps) for (auto w : juce::StringArray::fromTokens (upd, ",", ""))
                if (w == "*" || p.name.containsIgnoreCase (w) || p.vendor.containsIgnoreCase (w)) { sel.push_back (p); break; }
            pc::UpdateChecker uc;
            for (auto& u : uc.run (sel, {}, {}, c))
                printf ("  %-26s %-22s installed %-10s latest %-10s %-18s %s\n      %s\n", u.name.toRawUTF8(), u.vendor.substring (0, 22).toRawUTF8(), u.installed.toRawUTF8(),
                        u.latest.toRawUTF8(), pc::upStateName (u.state).toRawUTF8(), u.link.toRawUTF8(), u.todo.toRawUTF8());
        }
        fflush (stdout);
        setApplicationReturnValue (0); quit();
    }

    class Window : public juce::DocumentWindow
    {
    public:
        Window() : DocumentWindow ("PluginClean", neon::Pal::night1, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, true); setResizeLimits (900, 560, 2400, 1600);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
private:
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (PluginCleanApp)
