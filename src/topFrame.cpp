//==========================================================================
// Name:            topFrame.cpp
//
// Purpose:         Implements simple wxWidgets application with GUI.
// Created:         Apr. 9, 2012
// Authors:         David Rowe, David Witten
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public
//  License for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//==========================================================================

#include <map>
#include <set>

#include <wx/display.h>
#include <wx/regex.h>
#include <wx/aui/tabmdi.h>
#include <wx/aui/dockart.h>
#include <wx/numformatter.h>

#include "topFrame.h"
#include "defines.h"

#if !wxCHECK_VERSION(3, 3, 0)
#include <set>
#endif // !wxCHECK_VERSION(3, 3, 0)

#include "gui/controls/DarkTabArt.h"
#include "gui/controls/DarkTheme.h"
#include "gui/controls/FlatControls.h"
#include "gui/controls/ModeButtons.h"
#include "gui/controls/StateBar.h"
#include "gui/controls/ColorsCombo.h"
#include "gui/controls/spectrum_scale.h"
#include "gui/util/NameOverrideAccessible.h"
#include "gui/util/LabelOverrideAccessible.h"
#include "gui/util/AppIcon.h"
#include "gui/util/BrowserWrapper.h"
#include "util/logging/ulog.h"

#if defined(__WXGTK__) && defined(HAS_GTK3)
#include <gtk/gtk.h>
#ifdef GDK_WINDOWING_WAYLAND
#include <gdk/gdkwayland.h>
#endif // GDK_WINDOWING_WAYLAND
#endif // defined(__WXGTK__) && defined(HAS_GTK3)

extern int g_playFileToMicInEventId;

wxPoint LeftOffsetContextMenuPosition(wxWindow* btn)
{
#if defined(__WXGTK__) && defined(HAS_GTK3) && defined(GDK_WINDOWING_WAYLAND)
    GdkDisplay* display = gdk_display_get_default();
    if (display != nullptr && GDK_IS_WAYLAND_DISPLAY(display))
    {
        return wxDefaultPosition;
    }
#endif // defined(__WXGTK__) && defined(HAS_GTK3) && defined(GDK_WINDOWING_WAYLAND)

    auto sz = btn->GetSize();
    return wxPoint(-sz.GetWidth() - 25, 0);
}

extern int g_recFileFromRadioEventId;
extern int g_recFileFromDecoderEventId;
extern int g_playFileFromRadioEventId;
extern int g_recFileFromModulatorEventId;
extern int g_txLevel;

#define MIC_SPKR_LEVEL_FORMAT_STR "%s%s"
#define DECIBEL_STR "dB"

#if !wxCHECK_VERSION(3, 3, 0)
// THIS IS VERY MUCH A HACK! wxTabFrame is not in the public interface and should
// not be here, even named as something else. Unfortunately this is needed to get
// the tab state loaded and saved on wxWidgets versions older than 3.3, which lack
// wxAuiNotebook::SaveLayout()/LoadLayout(). Here's hoping this interface remains stable.
//
// (Last retrieved from wxWidgets 3.0.5.1 on August 8, 2023.)
class wxTabFrameOurs : public wxWindow
{
public:

    wxTabFrameOurs()
    {
        m_tabs = NULL;
        m_rect = wxRect(0,0,200,200);
        m_tabCtrlHeight = 20;
    }

    ~wxTabFrameOurs()
    {
        wxDELETE(m_tabs);
    }

    void SetTabCtrlHeight(int h)
    {
        m_tabCtrlHeight = h;
    }

protected:
    void DoSetSize(int x, int y,
                   int width, int height,
                   int WXUNUSED(sizeFlags = wxSIZE_AUTO))
    {
        m_rect = wxRect(x, y, width, height);
        DoSizing();
    }

    void DoGetClientSize(int* x, int* y) const
    {
        *x = m_rect.width;
        *y = m_rect.height;
    }

public:
    bool Show( bool WXUNUSED(show = true) ) { return false; }

    void DoSizing()
    {
        if (!m_tabs)
            return;

        if (m_tabs->IsFrozen() || m_tabs->GetParent()->IsFrozen())
            return;

        m_tab_rect = wxRect(m_rect.x, m_rect.y, m_rect.width, m_tabCtrlHeight);
        if (m_tabs->GetFlags() & wxAUI_NB_BOTTOM)
        {
            m_tab_rect = wxRect (m_rect.x, m_rect.y + m_rect.height - m_tabCtrlHeight, m_rect.width, m_tabCtrlHeight);
            m_tabs->SetSize     (m_rect.x, m_rect.y + m_rect.height - m_tabCtrlHeight, m_rect.width, m_tabCtrlHeight);
            m_tabs->SetRect     (wxRect(0, 0, m_rect.width, m_tabCtrlHeight));
        }
        else //TODO: if (GetFlags() & wxAUI_NB_TOP)
        {
            m_tab_rect = wxRect (m_rect.x, m_rect.y, m_rect.width, m_tabCtrlHeight);
            m_tabs->SetSize     (m_rect.x, m_rect.y, m_rect.width, m_tabCtrlHeight);
            m_tabs->SetRect     (wxRect(0, 0,        m_rect.width, m_tabCtrlHeight));
        }
        // TODO: else if (GetFlags() & wxAUI_NB_LEFT){}
        // TODO: else if (GetFlags() & wxAUI_NB_RIGHT){}

        m_tabs->Refresh();
        m_tabs->Update();

        auto& pages = m_tabs->GetPages();
        size_t i, page_count = pages.GetCount();

        for (i = 0; i < page_count; ++i)
        {
            wxAuiNotebookPage& page = pages.Item(i);
            int border_space = m_tabs->GetArtProvider()->GetAdditionalBorderSpace(page.window);

            int height = m_rect.height - m_tabCtrlHeight - border_space;
            if ( height < 0 )
            {
                // avoid passing negative height to wxWindow::SetSize(), this
                // results in assert failures/GTK+ warnings
                height = 0;
            }
            int width = m_rect.width - 2 * border_space;
            if (width < 0)
                width = 0;

            if (m_tabs->GetFlags() & wxAUI_NB_BOTTOM)
            {
                page.window->SetSize(m_rect.x + border_space,
                                     m_rect.y + border_space,
                                     width,
                                     height);
            }
            else //TODO: if (GetFlags() & wxAUI_NB_TOP)
            {
                page.window->SetSize(m_rect.x + border_space,
                                     m_rect.y + m_tabCtrlHeight,
                                     width,
                                     height);
            }
            // TODO: else if (GetFlags() & wxAUI_NB_LEFT){}
            // TODO: else if (GetFlags() & wxAUI_NB_RIGHT){}
        }
    }

protected:
    void DoGetSize(int* x, int* y) const
    {
        if (x)
            *x = m_rect.GetWidth();
        if (y)
            *y = m_rect.GetHeight();
    }

public:
    void Update()
    {
        // does nothing
    }

    wxRect m_rect;
    wxRect m_tab_rect;
    wxAuiTabCtrl* m_tabs;
    int m_tabCtrlHeight;
};
#endif // !wxCHECK_VERSION(3, 3, 0)

// Shows that the edge between the spectrum and the waterfall can be dragged.
class GripDockArt : public wxAuiDefaultDockArt
{
public:
    void DrawSash(wxDC& dc, wxWindow* window, int orientation, const wxRect& rect) override
    {
        constexpr int LENGTH_DIP = 44;
        constexpr int THICKNESS_DIP = 4;

        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(DarkTheme::window()));
        dc.DrawRectangle(rect);

        // (wxVERTICAL: between panes beside each other.)
        wxSize grip = window->FromDIP(orientation == wxVERTICAL ? wxSize(THICKNESS_DIP, LENGTH_DIP) : wxSize(LENGTH_DIP, THICKNESS_DIP));
        grip.DecTo(rect.GetSize());
        dc.SetBrush(wxBrush(DarkTheme::mutedText()));
        dc.DrawRoundedRectangle(wxRect(grip).CentreIn(rect), window->FromDIP(THICKNESS_DIP) / 2.0);
    }
};

TabFreeAuiNotebook::TabFreeAuiNotebook(wxWindow *parent, wxWindowID id, const wxPoint &pos, const wxSize &size, long style)
        : wxAuiNotebook(parent, id, pos, size, style)
{
    constexpr int SASH_DIP = 10;

    auto art = new GripDockArt;
    art->SetMetric(wxAUI_DOCKART_SASH_SIZE, FromDIP(SASH_DIP));
    m_mgr.SetArtProvider(art);
    // Both change while it's dragged.
    m_mgr.SetFlags(m_mgr.GetFlags() | static_cast<unsigned int>(wxAUI_MGR_LIVE_RESIZE));
}

bool TabFreeAuiNotebook::AcceptsFocus() const { return false; }
bool TabFreeAuiNotebook::AcceptsFocusFromKeyboard() const { return false; }
bool TabFreeAuiNotebook::AcceptsFocusRecursively() const { return false; }

void TabFreeAuiNotebook::SplitAbove(size_t page, int heightDip)
{

    Split(page, wxTOP);

    // Split() goes by the notebook's size, which is next to nothing while the
    // window's still being set up, and the pane keeps the height it got. A
    // pane's never lower than its minimum, so that sets the height; then a
    // lower one, for the user to make it smaller by dragging its edge.
    for (int height : { heightDip, SPECTRUM_MIN_HEIGHT })
    {
        auto& panes = m_mgr.GetAllPanes();
        for (size_t index = 0; index < panes.GetCount(); index++)
        {
            if (panes[index].dock_direction == wxAUI_DOCK_TOP)
            {
                panes[index].MinSize(FromDIP(wxSize(1, height)));
            }
        }
        m_mgr.Update();
    }
}

int TabFreeAuiNotebook::HeightAboveDip()
{
    auto& panes = m_mgr.GetAllPanes();
    for (size_t index = 0; index < panes.GetCount(); index++)
    {
        if (panes[index].dock_direction == wxAUI_DOCK_TOP && panes[index].IsShown())
        {
            return ToDIP(panes[index].rect.GetHeight());
        }
    }
    return 0;
}

#if !wxCHECK_VERSION(3, 3, 0)
// SavePerspective and LoadPerspective below credit https://forums.kirix.com/viewtopicdafe.html?f=15&t=542
// with minor modifications to make it compile on modern wxWidgets.
wxString TabFreeAuiNotebook::SavePerspective() {
    // Build list of panes/tabs
    wxString tabs;
    wxAuiPaneInfoArray& all_panes = m_mgr.GetAllPanes();
     const size_t pane_count = all_panes.GetCount();

     for (size_t i = 0; i < pane_count; ++i)
     {
       wxAuiPaneInfo& pane = all_panes.Item(i);
       if (pane.name == wxT("dummy"))
             continue;

         wxTabFrameOurs* tabframe = (wxTabFrameOurs*)pane.window;

       if (!tabs.empty()) tabs += wxT("|");
       tabs += pane.name;
       tabs += wxT("=");
  
       // Add tabs, keyed by caption rather than position. Position (AddPage() call
       // order) isn't stable across app versions if a tab is ever added, removed, or
       // reordered, which would silently corrupt previously-saved layouts.
       size_t page_count = tabframe->m_tabs->GetPageCount();
       for (size_t p = 0; p < page_count; ++p)
       {
          wxAuiNotebookPage& page = tabframe->m_tabs->GetPage(p);
          const size_t page_idx = m_tabs.GetIdxFromWindow(page.window);

          if (p) tabs += wxT(",");

          if ((int)page_idx == m_curPage) tabs += wxT("*");
          else if ((int)p == tabframe->m_tabs->GetActivePage()) tabs += wxT("+");
          tabs += page.caption;
       }
    }
    tabs += wxT("@");

    // Add frame perspective
    tabs += m_mgr.SavePerspective();

    return tabs;
}

bool TabFreeAuiNotebook::LoadPerspective(const wxString& layout) {
    // Remove all tab ctrls (but still keep them in main index)
    const size_t tab_count = m_tabs.GetPageCount();
    std::set<wxString> readdedTabs;

    // Caption -> master index lookup, so saved entries resolve by tab identity
    // rather than by position (see SavePerspective()).
    std::map<wxString, size_t> captionToIdx;
    for (size_t i = 0; i < tab_count; ++i) {
        captionToIdx[m_tabs.GetPage(i).caption] = i;
    }

    for (size_t i = 0; i < tab_count; ++i) {
       wxWindow* wnd = m_tabs.GetWindowFromIdx(i);

       // find out which onscreen tab ctrl owns this tab
       wxAuiTabCtrl* ctrl;
       int ctrl_idx;
       if (!FindTab(wnd, &ctrl, &ctrl_idx))
          return false;

       // remove the tab from ctrl
       if (!ctrl->RemovePage(wnd))
          return false;
    }
    RemoveEmptyTabFrames();

    size_t sel_page = 0;

    // Creates a new (empty) tab group pane, docked at the bottom, named paneName.
    auto createTabGroup = [&](const wxString& paneName) -> wxAuiTabCtrl* {
        wxTabFrameOurs* new_tabs = new wxTabFrameOurs();
        new_tabs->m_tabs = new wxAuiTabCtrl(this, m_tabIdCounter++);
        new_tabs->m_tabs->SetArtProvider(m_tabs.GetArtProvider()->Clone());
        new_tabs->m_tabCtrlHeight = m_tabCtrlHeight;
        new_tabs->m_tabs->SetFlags(m_flags);

        wxAuiPaneInfo pane_info = wxAuiPaneInfo().Name(paneName).Bottom().CaptionVisible(false);
        m_mgr.AddPane(new_tabs, pane_info);

        return new_tabs->m_tabs;
    };

    wxString tabs = layout.BeforeFirst(wxT('@'));
    wxAuiTabCtrl *dest_tabs = nullptr; // last group known to hold >= 1 page
    bool anyEmptyGroupsCreated = false;
    while (1)
     {
       const wxString tab_part = tabs.BeforeFirst(wxT('|'));

       // if the string is empty, we're done parsing
         if (tab_part.empty())
             break;

       // Get pane name
       const wxString pane_name = tab_part.BeforeFirst(wxT('='));
       wxAuiTabCtrl* new_group = createTabGroup(pane_name);

       // Get list of tab id's and move them to pane
       wxString tab_list = tab_part.AfterFirst(wxT('='));
       ssize_t activePage = -1;
       while(1) {
          wxString tab = tab_list.BeforeFirst(wxT(','));
          if (tab.empty()) break;
          tab_list = tab_list.AfterFirst(wxT(','));

          // Check if this page has an 'active' marker
          const wxChar c = tab[0];
          if (c == wxT('+') || c == wxT('*')) {
             tab = tab.Mid(1);
          }

          auto captionIt = captionToIdx.find(tab);
          if (captionIt == captionToIdx.end()) continue; // tab no longer exists (e.g. removed in a newer version)
          const size_t tab_idx = captionIt->second;

          // Move tab to pane
          wxAuiNotebookPage& page = m_tabs.GetPage(tab_idx);
          const size_t newpage_idx = new_group->GetPageCount();
          new_group->InsertPage(page.window, page, newpage_idx);
          readdedTabs.insert(tab);

          if (c == wxT('+')) activePage = newpage_idx;
          else if ( c == wxT('*')) sel_page = tab_idx;
       }

       if (new_group->GetPageCount() == 0)
       {
           // None of this group's saved entries resolved to a current tab (e.g. an
           // old, pre-caption-keyed saved layout - see SavePerspective()). Leaving a
           // zero-page tab group behind confuses wxAuiNotebook's own drag-and-drop
           // handling (crashes with an assertion failure in GetPage() when the user
           // later drags a tab near it), so sweep it up below instead.
           anyEmptyGroupsCreated = true;
       }
       else
       {
           if (activePage >= 0) new_group->SetActivePage(activePage);
           new_group->DoShowHide();
           dest_tabs = new_group;
       }

       tabs = tabs.AfterFirst(wxT('|'));
    }

    if (anyEmptyGroupsCreated)
    {
        RemoveEmptyTabFrames();
    }

    // Load the frame perspective
    const wxString frames = layout.AfterFirst(wxT('@'));
    bool framesLoaded = m_mgr.LoadPerspective(frames);

    bool ok = true;
    if (dest_tabs == nullptr)
    {
        // Saved layout string parsed to zero tab groups (e.g. empty/corrupted). Rather
        // than crash on the dereference below, fall back to one default group holding
        // every tab, matching what a first-run/no-saved-layout state looks like.
        log_warn("Tab layout persistence: saved layout produced no tab groups; falling back to default layout.");
        dest_tabs = createTabGroup(wxT("default"));
        ok = false;
    }
    else if (!framesLoaded)
    {
        log_warn("Tab layout persistence: failed to restore frame perspective; layout may not match what was saved.");
        ok = false;
    }

    // Reinsert tabs that weren't persisted before
    for (size_t i = 0; i < tab_count; ++i) {
        wxAuiNotebookPage& page = m_tabs.GetPage(i);
        if (readdedTabs.find(page.caption) != readdedTabs.end())
        {
            continue;
        }
        const size_t newpage_idx = dest_tabs->GetPageCount();
        dest_tabs->InsertPage(page.window, page, newpage_idx);
    }

    // Force refresh of selection
    m_curPage = -1;
    SetSelection(sel_page);

    return ok;
}
#endif // !wxCHECK_VERSION(3, 3, 0)

//=========================================================================
// Code that lays out the main application window
//=========================================================================
TopFrame::TopFrame(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos, const wxSize& size, long style) : wxFrame(parent, id, title, pos, size, style)
{
    WXWIDGETS_SET_LAYOUT_DIRECTION;
    SetFreeDVIcons(this);
    
#if wxUSE_ACCESSIBILITY
    // Initialize accessibility logic
    SetAccessible(new NameOverrideAccessible([&]() {
        auto labelStr = GetLabel(); // note: should be equivalent to title.

        // Ensures NVDA reads back version numbers as "x point y ..." rather
        // than as a date.
        wxRegEx rePoint("\\.");
        // TRANSLATORS: Read aloud by screen readers in place of the "." in the version number.
        rePoint.ReplaceAll(&labelStr, _(" point "));
        
        return labelStr;
    }));
#endif // wxUSE_ACCESSIBILITY
    
    this->SetSizeHints(wxDefaultSize, wxDefaultSize);
    
    //=====================================================
    // Menubar Setup
    //=====================================================
    m_menubarMain = new wxMenuBar(wxMB_DOCKABLE);
    file = new wxMenu();

#if !defined(__WXGTK__)
    /* "On Top" isn't reliable on Linux, so there's no point in having it visible. */
    wxMenuItem* m_menuItemOnTop;
    m_menuItemOnTop = new wxMenuItem(file, wxID_ANY, wxString(_("Keep &On Top")) , _("Always keeps HamDV above other windows"), wxITEM_CHECK);
    file->Append(m_menuItemOnTop);
    this->Connect(m_menuItemOnTop->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnTop));
#endif // !defined(__WXGTK__)

    wxMenuItem* m_menuItemExit;
    m_menuItemExit = new wxMenuItem(file, wxID_EXIT, wxString(_("E&xit")) , _("Exit Program"), wxITEM_NORMAL);
    file->Append(m_menuItemExit);

    m_menubarMain->Append(file, _("&File"));

    settings = new wxMenu();

    // wxID_PREFERENCES causes wxWidgets to move this item into the application
    // menu on macOS automatically. On other platforms it stays in Settings.
    wxMenuItem* m_menuItemOptions;
#ifdef __WXMAC__
    m_menuItemOptions = new wxMenuItem(settings, wxID_PREFERENCES, wxString(_("&Edit Settings...\tCTRL-,")) , _("Miscellaneous HamDV configuration options"), wxITEM_NORMAL);
#else
    m_menuItemOptions = new wxMenuItem(settings, wxID_PREFERENCES, wxString(_("&Edit Settings...")) , _("Miscellaneous HamDV configuration options"), wxITEM_NORMAL);
#endif // __WXMAC__
    settings->Append(m_menuItemOptions);

    wxMenuItem* m_menuItemSetupWizard;
    m_menuItemSetupWizard = new wxMenuItem(settings, wxID_ANY, wxString(_("Setup &Wizard...")), _("Re-run the HamDV Setup Wizard"), wxITEM_NORMAL);
    settings->Append(m_menuItemSetupWizard);

    settings->AppendSeparator();

    m_menuItemExportConfig = new wxMenuItem(settings, wxID_ANY, wxString(_("&Export Configuration...")) , _("Exports the current HamDV configuration to a file"), wxITEM_NORMAL);
    settings->Append(m_menuItemExportConfig);

    m_menuItemImportConfig = new wxMenuItem(settings, wxID_ANY, wxString(_("&Use Configuration...")) , _("Loads a HamDV configuration from a file"), wxITEM_NORMAL);
    settings->Append(m_menuItemImportConfig);

    wxMenuItem* m_menuItemLoadDefaultConfig;
    m_menuItemLoadDefaultConfig = new wxMenuItem(settings, wxID_ANY, wxString(_("Load &Default Configuration")) , _("Resets HamDV to its default configuration"), wxITEM_NORMAL);
    settings->Append(m_menuItemLoadDefaultConfig);

    m_menubarMain->Append(settings, _("&Settings"));

    tools = new wxMenu();

    wxMenuItem* m_menuItemFreeDVReporter;
    m_menuItemFreeDVReporter = new wxMenuItem(tools, wxID_ANY, wxString(_("FreeDV R&eporter")) , _("Opens browser window and displays FreeDV Reporter service."), wxITEM_NORMAL);
    tools->Append(m_menuItemFreeDVReporter);

    wxMenuItem* m_menuItemFilter;
    m_menuItemFilter = new wxMenuItem(tools, wxID_ANY, wxString(_("Filter &Audio...")) , _("Configures audio filtering"), wxITEM_NORMAL);
    tools->Append(m_menuItemFilter);

    tools->AppendSeparator();

    m_menuItemPlayFileFromRadio = new wxMenuItem(tools, wxID_ANY, wxString(_("Start &Play File - From Radio...")) , _("Pipes radio sound input from file"), wxITEM_NORMAL);
    g_playFileFromRadioEventId = m_menuItemPlayFileFromRadio->GetId();
    tools->Append(m_menuItemPlayFileFromRadio);
    m_menuItemLoopFileFromRadio = tools->AppendCheckItem(wxID_ANY, _("&Loop Played File"), _("Plays the file over and over until it's stopped"));

    m_menubarMain->Append(tools, _("&Tools"));

    help = new wxMenu();
    wxMenuItem* m_menuItemHelpUpdates;
    m_menuItemHelpUpdates = new wxMenuItem(help, wxID_ANY, wxString(_("&Check for Updates")) , _("Checks for updates to HamDV"), wxITEM_NORMAL);
    help->Append(m_menuItemHelpUpdates);
    m_menuItemHelpUpdates->Enable(false);
    
    wxMenuItem* m_menuItemAbout;
    m_menuItemAbout = new wxMenuItem(help, wxID_ABOUT, wxString(_("&About HamDV")) , _("About this program"), wxITEM_NORMAL);
    help->Append(m_menuItemAbout);

    wxMenuItem* m_menuItemHelpManual;
    m_menuItemHelpManual = new wxMenuItem(help, wxID_ANY, wxString(_("&User Manual...")), _("Loads the user manual"), wxITEM_NORMAL);
    help->Append(m_menuItemHelpManual);

    wxMenuItem* m_menuItemHelpGetAssistance;
    m_menuItemHelpGetAssistance = new wxMenuItem(help, wxID_ANY, wxString(_("&Get Assistance")), _("Gets assistance with HamDV setup"), wxITEM_NORMAL);
    help->Append(m_menuItemHelpGetAssistance);
        
    m_menubarMain->Append(help, _("&Help"));

    this->SetMenuBar(m_menubarMain);

    m_panel = new wxPanel(this);
    DarkTheme::apply(this, DarkTheme::window(), DarkTheme::text());
    DarkTheme::apply(m_panel, DarkTheme::window(), DarkTheme::text());

    // Every control's made in the order it's laid out, which is also the
    // order that Tab goes through them in.
    constexpr int GAP_DIP = 6;
    constexpr int RIGHT_COLUMN_DIP = 190;
#if !defined(__APPLE__)
    constexpr int FREQUENCY_WIDTH_DIP = 250; // room for "10489.540.000"
#endif // !defined(__APPLE__)
    constexpr int TRANSMIT_HEIGHT_DIP = 56;
    constexpr int BUTTON_HEIGHT_DIP = 38;
    constexpr int ACTION_WIDTH_DIP = 84;
    constexpr int LONG_ACTION_WIDTH_DIP = 124; // room for the labels these change to
    constexpr float LARGE_FONT_SCALE = 1.8f;
    constexpr float FREQUENCY_FONT_SCALE = 2.6f;
    constexpr float MEDIUM_FONT_SCALE = 1.4f;
    const int gap = FromDIP(GAP_DIP);
    const int sides = static_cast<int>(wxLEFT) | static_cast<int>(wxRIGHT);
    const int centred = wxALIGN_CENTER_VERTICAL;
    const int expanded = wxEXPAND;
    const wxFont normalFont = m_panel->GetFont();

    wxBoxSizer* rootSizer = new wxBoxSizer(wxVERTICAL);

    //=====================================================
    // Top: the digital voice modes (filled in by MainFrame) and the frequency
    //=====================================================
    wxBoxSizer* topSizer = new wxBoxSizer(wxHORIZONTAL);

    m_choiceMode = new ModeButtons(m_panel);
    // (It's what gives way when the window's narrow, for the frequency to
    // always be in full view.)
#if defined(__APPLE__)
    // (As tall as the frequency's card, which starts below its title.)
    constexpr int CARD_TITLE_DIP = 14;
    topSizer->Add(m_choiceMode, 1, expanded | static_cast<int>(wxTOP), FromDIP(CARD_TITLE_DIP));
#else
    topSizer->Add(m_choiceMode, 1, centred);
#endif // defined(__APPLE__)

    // Frequency text field (PSK Reporter)
    m_freqBox = new CardBox(m_panel, _("Radio Freq. (MHz)"));
    wxBoxSizer* reportFrequencySizer = new wxStaticBoxSizer(m_freqBox, wxHORIZONTAL);

    // The radio's own mode, in front of its frequency.
    // (Two dashes while it isn't known.)
    m_txtModeStatus = new wxStaticText(m_freqBox, wxID_ANY, wxT("--"), wxDefaultPosition, wxDefaultSize,
                                       static_cast<int>(wxALIGN_CENTRE_HORIZONTAL) | static_cast<int>(wxST_NO_AUTORESIZE));
    m_txtModeStatus->SetFont(normalFont.Bold().Scaled(MEDIUM_FONT_SCALE));
    m_txtModeStatus->Enable(false); // enabled only if Hamlib is turned on
    m_txtModeStatus->SetMinSize(wxSize(m_txtModeStatus->GetTextExtent("USB-D").x + gap, -1));

    // (Below it rather than in a column of its own, for the window to be as
    // narrow as it could.)
    m_btnFreqBack = new FlatButton(m_freqBox, _("Back"), wxBU_EXACTFIT);
    m_btnFreqBack->SetName("main.btnFreqBack");
    m_btnFreqBack->Disable();
    wxBoxSizer* radioModeSizer = new wxBoxSizer(wxVERTICAL);
    radioModeSizer->Add(m_txtModeStatus, 0, static_cast<int>(wxALIGN_CENTER_HORIZONTAL) | static_cast<int>(wxBOTTOM), gap / 2);
    radioModeSizer->Add(m_btnFreqBack, 0, expanded);
    reportFrequencySizer->Add(radioModeSizer, 0, centred | static_cast<int>(wxLEFT), gap);
    
    // A wxComboCtrl with our own list (rather than a native wxComboBox), so
    // that a frequency can be deleted from the open list: with Del on the
    // highlighted one, or from its right-click menu. The list keeps the
    // configured (ascending) order, and only an item actually clicked
    // changes the frequency -- not one the pointer just passed over.
    auto frequencyCombo = new FlatComboCtrl(m_freqBox, wxTE_PROCESS_ENTER);
    m_cboReportFrequency = frequencyCombo;
    MsgListPopup::Options freqListOptions;
    freqListOptions.sorted = false;
    freqListOptions.openAbove = false;
    freqListOptions.hoverPicks = false;
    m_reportFrequencyList = new MsgListPopup([this](int item) { OnReportFrequencyItemMenu(item); }, freqListOptions);
    m_cboReportFrequency->SetPopupControl(m_reportFrequencyList);
    m_reportFrequencyList->SetDeleteKeyCallback([this](int item) { OnReportFrequencyItemDelete(item); });
    m_reportFrequencyList->SetItemToolTipCallback([this](int item) { return ReportFrequencyItemToolTip(item); });
    m_cboReportFrequency->SetPopupMaxHeight(300);
    m_cboReportFrequency->SetFont(normalFont.Bold().Scaled(FREQUENCY_FONT_SCALE));
    frequencyCombo->ShowAsText();
#if defined(__APPLE__)
    frequencyCombo->SetRoomFor("10489.540.000");
#else
    m_cboReportFrequency->SetMinSize(wxSize(FromDIP(FREQUENCY_WIDTH_DIP), -1));
#endif // defined(__APPLE__)
    reportFrequencySizer->Add(m_cboReportFrequency, 1, centred | sides, gap);

    topSizer->Add(reportFrequencySizer, 0, centred);
    rootSizer->Add(topSizer, 0, expanded | static_cast<int>(wxALL), gap);

    //=====================================================
    // What HamDV's doing (kept up to date by MainFrame)
    //=====================================================
    m_stateBar = new StateBar(m_panel);
    rootSizer->Add(m_stateBar, 0, expanded);

    //=====================================================
    // Centre: the station being heard, the graphs and the statistics
    //=====================================================
    wxBoxSizer* middleSizer = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* centerSizer = new wxBoxSizer(wxVERTICAL);

    wxStaticBox* stationBox = new CardBox(m_panel, _("Hearing"));
    wxStaticBoxSizer* stationSizer = new wxStaticBoxSizer(stationBox, wxHORIZONTAL);

    // The callsigns heard.
    const wxFont callsignFont = normalFont.Bold().Scaled(LARGE_FONT_SCALE);

    m_cboLastReportedCallsigns = new FlatComboCtrl(stationBox, wxCB_READONLY);
    m_BtnCallSignReset = new FlatButton(stationBox, _("&Clear"), wxBU_EXACTFIT);
    m_lastReportedCallsignListView = new wxListViewComboPopup(m_BtnCallSignReset);
    m_cboLastReportedCallsigns->SetPopupControl(m_lastReportedCallsignListView);
    m_cboLastReportedCallsigns->SetFont(callsignFont);
    m_cboLastReportedCallsigns->SetMinSize(FromDIP(wxSize(160, -1)));
    m_cboLastReportedCallsigns->SetPopupMinWidth(FromDIP(420));
    m_cboLastReportedCallsigns->SetPopupMaxHeight(150);
    
    m_lastReportedCallsignListView->SetFont(normalFont);
    m_lastReportedCallsignListView->InsertColumn(0, _("Callsign"), wxLIST_FORMAT_LEFT, 100);
    m_lastReportedCallsignListView->InsertColumn(1, _("Frequency"), wxLIST_FORMAT_RIGHT, 75);
    m_lastReportedCallsignListView->InsertColumn(2, _("Date/Time"), wxLIST_FORMAT_LEFT, 175);
    m_lastReportedCallsignListView->InsertColumn(3, _("SNR"), wxLIST_FORMAT_RIGHT, 50);

    stationSizer->Add(m_cboLastReportedCallsigns, 1, centred | sides, gap);
    // (Always there, for nothing to move when a station's heard.)
    m_btnQrz = new FlatButton(stationBox, wxT("QRZ"), wxBU_EXACTFIT);
    m_btnQrz->SetToolTip(_("Opens the page of the station shown here on qrz.com, in your web browser."));
    m_btnQrz->SetName("main.btnQrz");
    m_btnQrz->Disable();
    stationSizer->Add(m_btnQrz, 0, centred | static_cast<int>(wxRIGHT), gap);
    stationSizer->Add(m_BtnCallSignReset, 0, centred | static_cast<int>(wxRIGHT), 2 * gap);

    // The bands that station's been worked on. (Always as wide.)
    wxBoxSizer* workedSizer = new wxBoxSizer(wxVERTICAL);
    workedSizer->Add(new wxStaticText(stationBox, wxID_ANY, _("Worked")), 0);
    m_textWorked = new wxStaticText(stationBox, wxID_ANY, wxT("--"), wxDefaultPosition, wxDefaultSize,
                                    static_cast<int>(wxST_NO_AUTORESIZE) | static_cast<int>(wxST_ELLIPSIZE_END));
    m_textWorked->SetName("main.textWorked");
    m_textWorked->SetFont(normalFont.Bold());
    m_textWorked->SetMinSize(wxSize(m_textWorked->GetTextExtent("80m, 40m").x + gap, -1));
    workedSizer->Add(m_textWorked, 0);
    stationSizer->Add(workedSizer, 0, centred | static_cast<int>(wxRIGHT), gap);

    wxBoxSizer* syncSizer = new wxBoxSizer(wxVERTICAL);
    m_textSync = new wxStaticText(stationBox, wxID_ANY, _("Modem"));
    m_textSync->Disable();
    syncSizer->Add(m_textSync, 0);
    m_textCurrentDecodeMode = new wxStaticText(stationBox, wxID_ANY, wxString::Format(_("Mode: %s"), wxT("--")));
    m_textCurrentDecodeMode->SetForegroundColour(DarkTheme::mutedText());
    m_textCurrentDecodeMode->SetMinSize(FromDIP(wxSize(110, -1)));
    m_textCurrentDecodeMode->Disable();
    syncSizer->Add(m_textCurrentDecodeMode, 0);
    stationSizer->Add(syncSizer, 0, centred | static_cast<int>(wxRIGHT), gap);

    // S/N ratio: how good it is, and the number. (Its meter's beside the
    // spectrum, and how it's smoothed is in Settings.)
    wxBoxSizer* snrWordSizer = new wxBoxSizer(wxVERTICAL);
    snrWordSizer->Add(new wxStaticText(stationBox, wxID_ANY, _("SNR")), 0);
    m_textSNRWord = new wxStaticText(stationBox, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
    m_textSNRWord->SetFont(normalFont.Bold());
    int wordWidth = 0;
    for (int step = 0; step < 3; step++)
    {
        wordWidth = std::max(wordWidth, m_textSNRWord->GetTextExtent(snrWord_(step)).x);
    }
    m_textSNRWord->SetMinSize(wxSize(wordWidth + gap / 2, -1));
    snrWordSizer->Add(m_textSNRWord, 0);
    stationSizer->Add(snrWordSizer, 0, centred | static_cast<int>(wxRIGHT), gap);
    m_textSNR = new wxStaticText(stationBox, wxID_ANY, wxT("--"), wxDefaultPosition, wxDefaultSize,
                                 static_cast<int>(wxALIGN_CENTRE_HORIZONTAL) | static_cast<int>(wxST_NO_AUTORESIZE));
    m_textSNR->SetFont(normalFont.Bold().Scaled(LARGE_FONT_SCALE));
    m_textSNR->SetForegroundColour(DarkTheme::text());
    m_textSNR->SetMinSize(wxSize(m_textSNR->GetTextExtent("-15dB").x, -1));
    stationSizer->Add(m_textSNR, 0, centred | static_cast<int>(wxRIGHT), gap);

    centerSizer->Add(stationSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // Tabbed Notebook control containing display graphs
    long nb_style = wxAUI_NB_BOTTOM | wxAUI_NB_TAB_SPLIT | wxAUI_NB_TAB_MOVE | wxAUI_NB_SCROLL_BUTTONS;
    m_auiNbookCtrl = new TabFreeAuiNotebook(m_panel, wxID_ANY, wxDefaultPosition, wxDefaultSize, nb_style);
    m_auiNbookCtrl->SetArtProvider(new DarkTabArt);
    m_auiNbookCtrl->SetMinSize(FromDIP(wxSize(375, 300)));
    DarkTheme::apply(m_auiNbookCtrl, DarkTheme::window(), DarkTheme::text());
    wxAuiDockArt* dockArt = m_auiNbookCtrl->GetAuiManager().GetArtProvider();
    dockArt->SetColour(wxAUI_DOCKART_BACKGROUND_COLOUR, DarkTheme::window());
    dockArt->SetColour(wxAUI_DOCKART_SASH_COLOUR, DarkTheme::window());
    dockArt->SetColour(wxAUI_DOCKART_BORDER_COLOUR, DarkTheme::border());
    centerSizer->Add(m_auiNbookCtrl, 1, expanded);

    // Statistics, shown if chosen in Settings
    statsBox = new CardBox(m_panel, _("Stats"));
    wxStaticBoxSizer* statsSizer = new wxStaticBoxSizer(statsBox, wxHORIZONTAL);
    wxFlexGridSizer* statsGrid = new wxFlexGridSizer(4, 0, 2 * gap);
    auto addStatistic = [&](wxString const& label) {
        constexpr int WIDTH_DIP = 105;
        wxStaticText* text = new wxStaticText(statsBox, wxID_ANY, label);
        text->SetForegroundColour(DarkTheme::text());
        text->SetMinSize(wxSize(FromDIP(WIDTH_DIP), -1));
        statsGrid->Add(text, 0);
        return text;
    };
    m_textBits = addStatistic(wxString::Format(_("Bits: %d"), 0));
    m_textErrors = addStatistic(wxString::Format(_("Errs: %d"), 0));
    m_textBER = addStatistic(wxString::Format(_("BER: %4.3f"), 0.0));
    m_textResyncs = addStatistic(wxString::Format(_("Resyncs: %d"), 0));
    m_textClockOffset = addStatistic(wxString::Format(_("ClkOff: %+-d"), 0));
    m_textFreqOffset = addStatistic(wxString::Format(_("FrqOff: %3.1f"), 0.0));
    m_textSyncMetric = addStatistic(wxString::Format(_("Sync: %3.2f"), 0.0));
    m_textCodec2Var = addStatistic(wxString::Format(_("Var: %4.1f"), 0.0));
    statsSizer->Add(statsGrid, 1, centred | sides, gap);
    m_BtnBerReset = new FlatButton(statsBox, _("&Reset"), wxBU_EXACTFIT);
    statsSizer->Add(m_BtnBerReset, 0, centred | sides, gap);
    centerSizer->Add(statsSizer, 0, expanded | static_cast<int>(wxTOP), gap);

    middleSizer->Add(centerSizer, 1, expanded | static_cast<int>(wxALL), gap);

    //=====================================================
    // Right side: transmitting, and the levels
    //=====================================================
    wxBoxSizer* rightSizer = new wxBoxSizer(wxVERTICAL);
    rightSizer->SetMinSize(FromDIP(wxSize(RIGHT_COLUMN_DIP, -1)));

    // PTT: transmit while the one button's held, or until the other's clicked
    // again
    wxBoxSizer* pttSizer = new wxBoxSizer(wxHORIZONTAL);
    m_btnPttHold = new FlatButton(m_panel, _("PTT Hold"));
    m_btnPttHold->SetBackgroundColour(DarkTheme::transmitButton());
    m_btnPttHold->SetToolTip(_("Transmits for as long as you hold the mouse button down here."));
    m_btnPttHold->SetFont(normalFont.Bold());
    m_btnPttHold->SetMinSize(FromDIP(wxSize(1, TRANSMIT_HEIGHT_DIP)));
    m_btnPttHold->SetName("main.btnPttHold");
    m_btnPttHold->Disable();
    pttSizer->Add(m_btnPttHold, 1, expanded | static_cast<int>(wxRIGHT), gap);

    m_btnTogPTT = new FlatToggleButton(m_panel, _("PTT Lock"), DarkTheme::transmitButton());
    m_btnTogPTT->SetToolTip(_("Click to transmit, and click again to go back to receiving. Right-click for additional options."));
    m_btnTogPTT->SetFont(normalFont.Bold());
    m_btnTogPTT->SetMinSize(FromDIP(wxSize(1, TRANSMIT_HEIGHT_DIP)));
    pttSizer->Add(m_btnTogPTT, 1, expanded);
    rightSizer->Add(pttSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // Start/Stop signal processing (rx and tx)
    m_togBtnOnOff = new FlatToggleButton(m_panel, _("&Start Modem"), DarkTheme::startButton());
    m_togBtnOnOff->SetFont(normalFont.Bold());
    m_togBtnOnOff->SetToolTip(_("Begin/End receiving data."));
    m_togBtnOnOff->SetMinSize(FromDIP(wxSize(-1, BUTTON_HEIGHT_DIP)));
    rightSizer->Add(m_togBtnOnOff, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // Signal level
    m_levelBox = new CardBox(m_panel, _("From radio"));
    wxStaticBoxSizer* levelSizer = new wxStaticBoxSizer(m_levelBox, wxVERTICAL);

    // LED-style meter, 13x12px segments (see LEVEL_METER_* in defines.h).
    m_gaugeLevel = new LevelMeterLed(
        m_levelBox, wxID_ANY, -LEVEL_GAUGE_MIN_DB, 0.0f, LEVEL_METER_SEGMENT_DB,
        LEVEL_METER_AMBER_START_DBFS, LEVEL_METER_RED_START_DBFS, 13, 12);
    m_gaugeLevel->SetToolTip(_("RX: Peak level of radio's audio output, TX: Peak level of microphone audio from the sound card (before noise reduction and AGC, but with the Mic slider while its Auto is off)."));
    levelSizer->Add(m_gaugeLevel, 0, static_cast<int>(wxALIGN_CENTER_HORIZONTAL) | static_cast<int>(wxALL), gap);
    rightSizer->Add(levelSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // Transmit level
    m_txLevelBox = new CardBox(m_panel, _("TX &Level"));
    wxBoxSizer* txLevelSizer = new wxStaticBoxSizer(m_txLevelBox, wxVERTICAL);
    wxString fmtString = wxString::Format(MIC_SPKR_LEVEL_FORMAT_STR, wxNumberFormatter::ToString((double)0, 1), DECIBEL_STR);
    m_txtTxLevelNum = new wxStaticText(m_txLevelBox, wxID_ANY, fmtString, wxDefaultPosition, wxDefaultSize,
                                       static_cast<int>(wxALIGN_CENTRE_HORIZONTAL) | static_cast<int>(wxST_NO_AUTORESIZE));
    m_txtTxLevelNum->SetToolTip(_("Use mouse scroll wheel to adjust up or down\nRight click for more options"));
    m_txtTxLevelNum->SetForegroundColour(DarkTheme::text());
    m_sliderTxLevel = new wxSlider(m_txLevelBox, wxID_ANY, 0, TX_ATTENUATION_MIN, TX_ATTENUATION_MAX);
    m_sliderTxLevel->SetLineSize(2);
    m_sliderTxLevel->SetPageSize(10);
    m_sliderTxLevel->SetMinSize(FromDIP(wxSize(90, -1)));
    m_sliderTxLevel->SetToolTip(_("How strong the transmitted signal is. The mouse wheel adjusts it by 0.2 dB. Right click for more options"));
    m_sliderTxLevel->SetName("main.sliderTxLevel");
#if wxUSE_ACCESSIBILITY
    // (Read out in dB, like the speaker's.)
    m_sliderTxLevel->SetAccessible(new LabelOverrideAccessible([&]() {
        return m_txtTxLevelNum->GetLabel();
    }));
#endif // wxUSE_ACCESSIBILITY
    DarkTheme::apply(m_sliderTxLevel, DarkTheme::card(), DarkTheme::text());

    // Exact steps at both ends of the slider.
    wxBoxSizer* txBtnSizer = new wxBoxSizer(wxHORIZONTAL);
    auto addTxLevelButton = [&](wxString const& label, wxString const& toolTip) {
        constexpr int SIZE_DIP = 24;
        wxButton* button = new FlatButton(m_txLevelBox, label, wxBU_EXACTFIT);
        button->SetToolTip(toolTip);
        button->SetMinSize(FromDIP(wxSize(SIZE_DIP, SIZE_DIP)));
        txBtnSizer->Add(button, 0, centred);
        return button;
    };
    m_btnTxLevelM = addTxLevelButton(wxString::FromUTF8("\xE2\x88\x92"), _("Decrease output by 0.2dB"));
    txBtnSizer->Add(m_sliderTxLevel, 1, centred | sides, gap / 2);
    m_btnTxLevelP = addTxLevelButton(wxT("+"), _("Increase output by 0.2dB"));
    m_btnTxLevelM->MoveBeforeInTabOrder(m_sliderTxLevel);
    txLevelSizer->Add(txBtnSizer, 0, expanded);
    txLevelSizer->Add(m_txtTxLevelNum, 0, expanded | static_cast<int>(wxBOTTOM), gap / 2);
    rightSizer->Add(txLevelSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);
    
    // Speaker and microphone levels. Sliders are integer values, so we're
    // multiplying min/max by 10 here to allow 1 decimal precision.
    micSpeakerBox = new CardBox(m_panel, _("Speaker and Mic"));
    wxStaticBoxSizer* micSpeakerLevelSizer = new wxStaticBoxSizer(micSpeakerBox, wxVERTICAL);
    wxFlexGridSizer* micSpeakerGrid = new wxFlexGridSizer(3, 0, gap / 2);
    micSpeakerGrid->AddGrowableCol(1);
    // (Two rows take the height of a slider with its value below.)
    constexpr int SOUND_ROW_DIP = 24;
    auto addSoundSlider = [&](wxString const& label, wxString const& toolTip) {
        wxStaticText* name = new wxStaticText(micSpeakerBox, wxID_ANY, label);
        name->SetForegroundColour(DarkTheme::text());
        micSpeakerGrid->Add(name, 0, centred);
        wxSlider* slider = new wxSlider(micSpeakerBox, wxID_ANY, 0, -200, 200);
        slider->SetMinSize(FromDIP(wxSize(60, SOUND_ROW_DIP)));
        slider->SetToolTip(toolTip);
        DarkTheme::apply(slider, DarkTheme::card(), DarkTheme::text());
        micSpeakerGrid->Add(slider, 1, expanded);
        return slider;
    };
    m_sliderMicSpkrLevel = addSoundSlider(_("Speaker"), _("How loud you hear the other station"));
    m_sliderMicSpkrLevel->Enable(false);

#if wxUSE_ACCESSIBILITY
    // Add accessibility class so that the values are read back correctly.
    auto micSpkrSliderAccessibility = new LabelOverrideAccessible([&]() {
        return m_txtMicSpkrLevelNum->GetLabel();
    });
    m_sliderMicSpkrLevel->SetAccessible(micSpkrSliderAccessibility);
#endif // wxUSE_ACCESSIBILITY

    m_txtMicSpkrLevelNum = new wxStaticText(micSpeakerBox, wxID_ANY, fmtString, wxDefaultPosition, wxDefaultSize,
                                            static_cast<int>(wxALIGN_RIGHT) | static_cast<int>(wxST_NO_AUTORESIZE));
    m_txtMicSpkrLevelNum->SetMinSize(wxSize(m_txtMicSpkrLevelNum->GetTextExtent("-20.0dB").x, -1));
    m_txtMicSpkrLevelNum->SetForegroundColour(DarkTheme::text());
    micSpeakerGrid->Add(m_txtMicSpkrLevelNum, 0, centred | static_cast<int>(wxALIGN_RIGHT));

    m_sliderMicLevel = addSoundSlider(_("Mic"), wxString());
    m_sliderMicLevel->SetName("main.sliderMicLevel");
    m_ckboxMicAuto = new wxCheckBox(micSpeakerBox, wxID_ANY, _("Auto"));
    m_ckboxMicAuto->SetToolTip(_("Sets the microphone's level by itself (AGC). Turned off, the slider sets it. Loud peaks are limited either way."));
    m_ckboxMicAuto->SetName("main.ckboxMicAuto");
    DarkTheme::apply(m_ckboxMicAuto, DarkTheme::card(), DarkTheme::text());
    micSpeakerGrid->Add(m_ckboxMicAuto, 0, centred | static_cast<int>(wxALIGN_RIGHT));
    micSpeakerLevelSizer->Add(micSpeakerGrid, 0, expanded | sides, gap / 2);
    rightSizer->Add(micSpeakerLevelSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // Reporting quick options: FreeDV Reporter's for FreeDV's own mode, and
    // the HamDV map's for all of them.
    wxStaticBox* reportingBox = new CardBox(m_panel, _("Reporting"));
    wxStaticBoxSizer* reportingSizer = new wxStaticBoxSizer(reportingBox, wxVERTICAL);
    constexpr int REPORTING_WIDTH_DIP = 72;
    auto addReporting = [&](wxString const& site, bool litWhenUp, wxString const& toolTip, wxWindow* besideName = nullptr) {
        wxBoxSizer* row = new wxBoxSizer(wxHORIZONTAL);
        wxStaticText* name = new wxStaticText(reportingBox, wxID_ANY, site);
        name->SetForegroundColour(DarkTheme::text());
        row->Add(name, 1, centred);
        if (besideName != nullptr) row->Add(besideName, 0, expanded | static_cast<int>(wxRIGHT), gap / 2);
        wxToggleButton* button = new FlatToggleButton(reportingBox, _("Turn Off"), DarkTheme::button(), litWhenUp);
        button->SetToolTip(toolTip);
        button->SetMinSize(FromDIP(wxSize(REPORTING_WIDTH_DIP, -1)));
        row->Add(button, 0, centred);
        reportingSizer->Add(row, 0, expanded | sides | static_cast<int>(wxBOTTOM), gap);
        return button;
    };
    m_reporterHidden = addReporting(wxT("FreeDV"), true, _("Shows your station on FreeDV Reporter (qso.freedv.org) while using RADE V2, or hides it. Asks for your callsign and grid square if need be."));
    wxButton* openHamDVSite = new FlatButton(reportingBox, _("Open"), wxBU_EXACTFIT);
    openHamDVSite->SetToolTip(_("Opens hamdv.rfcake.com, the map of stations using HamDV's modes, in your web browser."));
    openHamDVSite->SetMinSize(wxSize(openHamDVSite->GetTextExtent(openHamDVSite->GetLabelText()).x + FromDIP(12), -1));
    openHamDVSite->SetName("main.btnOpenHamDVSite");
    openHamDVSite->Bind(wxEVT_BUTTON, [](wxCommandEvent&) { LaunchBrowser("https://hamdv.rfcake.com/"); });
    m_hamdvReporting = addReporting(wxT("HamDV"), false, _("Shows your station on the HamDV map, in every mode, RADE included. Asks for your callsign and grid square if need be."), openHamDVSite);
    wxBoxSizer* mapStatusRow = new wxBoxSizer(wxHORIZONTAL);
    wxStaticText* mapStatusName = new wxStaticText(reportingBox, wxID_ANY, _("On the map"));
    mapStatusName->SetForegroundColour(DarkTheme::text());
    mapStatusRow->Add(mapStatusName, 1, centred);
    m_mapStatusButton = new FlatButton(reportingBox, wxT("TRX"));
    m_mapStatusButton->SetToolTip(_("Shows on the HamDV map if you would like a call (CQ), would like to join the conversation (BK) or are only listening (RX), and turns HamDV reporting on if it's off. It does not transmit."));
    m_mapStatusButton->SetMinSize(FromDIP(wxSize(REPORTING_WIDTH_DIP, -1)));
    m_mapStatusButton->SetName("main.btnMapStatus");
    mapStatusRow->Add(m_mapStatusButton, 0, centred);
    reportingSizer->Add(mapStatusRow, 0, expanded | sides | static_cast<int>(wxBOTTOM), gap);
    rightSizer->Add(reportingSizer, 0, expanded | static_cast<int>(wxBOTTOM), gap);

    // What the spectrum shows
    wxStaticBox* spectrumBox = new CardBox(m_panel, _("Spectrum and waterfall"));
    wxStaticBoxSizer* spectrumSizer = new wxStaticBoxSizer(spectrumBox, wxVERTICAL);
    wxFlexGridSizer* spectrumGrid = new wxFlexGridSizer(2, 0, gap);
    spectrumGrid->AddGrowableCol(1);
    auto addSpectrumSlider = [&](wxString const& label, int value, int lowest, int highest, wxString const& toolTip) {
        wxStaticText* name = new wxStaticText(spectrumBox, wxID_ANY, label);
        name->SetForegroundColour(DarkTheme::text());
        spectrumGrid->Add(name, 0, centred);
        wxSlider* slider = new wxSlider(spectrumBox, wxID_ANY, value, lowest, highest);
        slider->SetToolTip(toolTip);
        slider->SetMinSize(FromDIP(wxSize(100, -1)));
        DarkTheme::apply(slider, DarkTheme::card(), DarkTheme::text());
        spectrumGrid->Add(slider, 1, expanded);
        return slider;
    };
    m_sliderSpectrumLevel = addSpectrumSlider(_("Level"), 0, SPECTRUM_MIN_SHIFT, SPECTRUM_MAX_SHIFT,
        _("Moves the spectrum up or down, and makes the waterfall brighter or darker. Turns Auto off. With Auto off, you can also drag the spectrum or the waterfall up or down."));
    m_sliderSpectrumRange = addSpectrumSlider(_("Range"), SPECTRUM_DEFAULT_RANGE, SPECTRUM_MIN_RANGE, SPECTRUM_MAX_RANGE,
        _("How many dB the spectrum and the waterfall's colors show. Further left makes weak signals stand out more."));
    wxStaticText* averageLabel = new wxStaticText(spectrumBox, wxID_ANY, _("Average"));
    averageLabel->SetForegroundColour(DarkTheme::text());
    spectrumGrid->Add(averageLabel, 0, centred);
    wxBoxSizer* averageSizer = new wxBoxSizer(wxHORIZONTAL);
    for (std::size_t index = 0; index < m_btnSpectrumAverage.size(); index++)
    {
        wxString number = wxString::Format("%d", SPECTRUM_AVERAGES[index]);
        wxToggleButton* button = new FlatToggleButton(spectrumBox, number, DarkTheme::button());
        button->SetToolTip(_("How many spectrums in a row to average. More makes a calmer line and a smoother waterfall."));
        button->SetMinSize(FromDIP(wxSize(24, -1)));
        button->SetName("main.btnSpectrumAverage" + number);
        averageSizer->Add(button, 1, index > 0 ? static_cast<int>(wxLEFT) : 0, gap / 2);
        m_btnSpectrumAverage[index] = button;
    }
    spectrumGrid->Add(averageSizer, 1, expanded | static_cast<int>(wxTOP) | static_cast<int>(wxBOTTOM), gap / 2);
    wxStaticText* colorsLabel = new wxStaticText(spectrumBox, wxID_ANY, _("Colors"));
    colorsLabel->SetForegroundColour(DarkTheme::text());
    spectrumGrid->Add(colorsLabel, 0, centred);
    m_cboSpectrumColors = new ColorsCombo(spectrumBox);
    m_cboSpectrumColors->SetToolTip(_("The colors of the waterfall"));
    m_cboSpectrumColors->SetMinSize(FromDIP(wxSize(60, 26)));
    m_btnSpectrumBand = new FlatToggleButton(spectrumBox, _("Band"), DarkTheme::button());
    m_btnSpectrumBand->SetToolTip(_("Shows the mode's width on the spectrum as a colored band. Turned off, it has a line at both ends."));
    m_btnSpectrumBand->SetMinSize(wxSize(m_btnSpectrumBand->GetTextExtent(m_btnSpectrumBand->GetLabelText()).x + FromDIP(12), -1));
    m_btnSpectrumBand->SetName("main.btnSpectrumBand");
    wxBoxSizer* colorsSizer = new wxBoxSizer(wxHORIZONTAL);
    colorsSizer->Add(m_cboSpectrumColors, 1, expanded);
    colorsSizer->Add(m_btnSpectrumBand, 0, expanded | static_cast<int>(wxLEFT), gap / 2);
    spectrumGrid->Add(colorsSizer, 1, expanded | static_cast<int>(wxBOTTOM), gap / 2);
    spectrumSizer->Add(spectrumGrid, 0, expanded | sides, gap);
    m_ckboxSpectrumAuto = new wxCheckBox(spectrumBox, wxID_ANY, _("Auto level"));
    m_ckboxSpectrumAuto->SetToolTip(_("Adjusts the spectrum and the waterfall's colors to the noise. Turned off, they stay as they are, and Level changes them."));
    DarkTheme::apply(m_ckboxSpectrumAuto, DarkTheme::card(), DarkTheme::text());
    m_btnSpectrumAdjust = new FlatButton(spectrumBox, _("Adjust now"), wxBU_EXACTFIT);
    m_btnSpectrumAdjust->SetToolTip(_("Adjusts the spectrum and the waterfall's colors to what's being received, once, and keeps them there. Turns Auto off."));
    wxBoxSizer* autoSizer = new wxBoxSizer(wxHORIZONTAL);
    autoSizer->Add(m_ckboxSpectrumAuto, 1, centred);
    autoSizer->Add(m_btnSpectrumAdjust, 0, centred | static_cast<int>(wxLEFT), gap);
    spectrumSizer->Add(autoSizer, 0, expanded | sides | static_cast<int>(wxBOTTOM), gap);
    rightSizer->Add(spectrumSizer, 0, expanded);

    middleSizer->Add(rightSizer, 0, expanded | static_cast<int>(wxTOP) | static_cast<int>(wxRIGHT) | static_cast<int>(wxBOTTOM), gap);
    rootSizer->Add(middleSizer, 1, expanded);

    //=====================================================
    // Bottom: everything else that's done while operating
    //=====================================================
    wxBoxSizer* actionSizer = new wxBoxSizer(wxHORIZONTAL);
    auto addAction = [&](wxAnyButton* button, wxString const& toolTip, int widthDip) {
        if (!toolTip.IsEmpty())
        {
            button->SetToolTip(toolTip);
        }
        // (Translations can need more.)
        wxSize size = FromDIP(wxSize(widthDip, BUTTON_HEIGHT_DIP));
        size.IncTo(button->GetBestSize());
        button->SetMinSize(size);
        actionSizer->Add(button, 0, expanded | static_cast<int>(wxRIGHT), gap);
    };

    m_btnTogTune = new FlatToggleButton(m_panel, _("&Tune"), DarkTheme::button());
    addAction(m_btnTogTune, _("Emits 1500 Hz carrier to enable rig/antenna tuning.\nRight click for more options"), ACTION_WIDTH_DIP);
    m_btnTogTune->Enable(false);

    m_togBtnVoiceKeyer = new FlatToggleButton(m_panel, _("Start Voice &Keyer"), DarkTheme::button());
    addAction(m_togBtnVoiceKeyer, _("Toggle Voice Keyer. Right-click for additional options."), LONG_ACTION_WIDTH_DIP);

    m_togBtnAnalog = new FlatToggleButton(m_panel, _("Switch to A&nalog"), DarkTheme::button());
    addAction(m_togBtnAnalog, _("Toggle analog/digital operation."), LONG_ACTION_WIDTH_DIP);

    m_audioRecord = new FlatToggleButton(m_panel, _("Record"), DarkTheme::button());
    addAction(m_audioRecord, _("Records incoming over the air signals as well as anything transmitted."), ACTION_WIDTH_DIP);

    m_logQSO = new FlatButton(m_panel, _("Log QSO"));
    addAction(m_logQSO, _("Logs most recent QSO."), ACTION_WIDTH_DIP);
    m_logQSO->Disable();

    m_btnCenterRx = new FlatButton(m_panel, _("C&enter RX"));
    addAction(m_btnCenterRx, wxEmptyString, ACTION_WIDTH_DIP);

    // Who'd like to join the conversation, according to the HamDV map.
    m_textWouldLikeToJoin = new wxStaticText(m_panel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                             static_cast<int>(wxALIGN_RIGHT) | static_cast<int>(wxST_NO_AUTORESIZE));
    m_textWouldLikeToJoin->SetFont(normalFont.Bold());
    m_textWouldLikeToJoin->SetForegroundColour(wxColour(0x7f, 0xe3, 0xff));
    m_textWouldLikeToJoin->SetName("main.textWouldLikeToJoin");
    actionSizer->Add(m_textWouldLikeToJoin, 1, centred | static_cast<int>(wxRIGHT), gap);

    rootSizer->Add(actionSizer, 0, expanded | static_cast<int>(wxLEFT) | static_cast<int>(wxBOTTOM), gap);
    
    m_panel->SetSizerAndFit(rootSizer);
    this->Layout();

    m_statusBar1 = this->CreateStatusBar(1, wxSTB_DEFAULT_STYLE, wxID_ANY);
    DarkTheme::apply(m_statusBar1, DarkTheme::window(), DarkTheme::mutedText());
    m_playbackBar = new PlaybackBar(m_statusBar1);

    //=====================================================
    // End of layout
    //=====================================================
    
    //-------------------
    // Window names, used by GUI test scripts to find controls (see test/gui).
    //-------------------
    SetName("main");
    m_textSNR->SetName("main.textSNR");
    m_textSNRWord->SetName("main.textSNRWord");
    m_levelBox->SetName("main.boxLevel");
    m_gaugeLevel->SetName("main.gaugeLevel");
    m_textSync->SetName("main.textSync");
    m_textCurrentDecodeMode->SetName("main.textCurrentDecodeMode");
    m_btnCenterRx->SetName("main.btnCenterRx");
    m_audioRecord->SetName("main.btnRecord");
    m_logQSO->SetName("main.btnLogQSO");
    m_reporterHidden->SetName("main.btnReporterHidden");
    m_hamdvReporting->SetName("main.btnHamDVReporting");
    m_ckboxSpectrumAuto->SetName("main.ckboxSpectrumAuto");
    m_btnSpectrumAdjust->SetName("main.btnSpectrumAdjust");
    m_sliderSpectrumLevel->SetName("main.sliderSpectrumLevel");
    m_sliderSpectrumRange->SetName("main.sliderSpectrumRange");
    m_cboSpectrumColors->SetName("main.cboSpectrumColors");
    m_BtnBerReset->SetName("main.btnBerReset");
    m_textBits->SetName("main.textBits");
    m_textErrors->SetName("main.textErrors");
    m_textBER->SetName("main.textBER");
    m_textResyncs->SetName("main.textResyncs");
    m_textClockOffset->SetName("main.textClockOffset");
    m_textFreqOffset->SetName("main.textFreqOffset");
    m_textSyncMetric->SetName("main.textSyncMetric");
    m_textCodec2Var->SetName("main.textCodec2Var");
    m_auiNbookCtrl->SetName("main.notebook");
    m_txtModeStatus->SetName("main.textModeStatus");
    m_BtnCallSignReset->SetName("main.btnCallSignReset");
    m_cboLastReportedCallsigns->SetName("main.cboLastReportedCallsigns");
    m_lastReportedCallsignListView->SetName("main.listLastReportedCallsigns");
    m_btnTxLevelM->SetName("main.btnTxLevelDecr");
    m_btnTxLevelP->SetName("main.btnTxLevelIncr");
    m_txtTxLevelNum->SetName("main.textTxLevel");
    m_sliderMicSpkrLevel->SetName("main.sliderMicSpkrLevel");
    m_txtMicSpkrLevelNum->SetName("main.textMicSpkrLevel");
    m_cboReportFrequency->SetName("main.cboReportFrequency");
    m_reportFrequencyList->SetName("main.lbReportFrequencies");
    m_choiceMode->SetName("main.choiceMode");
    m_stateBar->SetName("main.stateBar");
    m_togBtnOnOff->SetName("main.btnOnOff");
    m_togBtnAnalog->SetName("main.btnAnalog");
    m_btnTogTune->SetName("main.btnTune");
    m_togBtnVoiceKeyer->SetName("main.btnVoiceKeyer");
    m_btnTogPTT->SetName("main.btnPTT");
    m_txLevelBox->SetName("main.boxTxLevel");
    micSpeakerBox->SetName("main.boxMicSpkrLevel");
    m_freqBox->SetName("main.boxReportFrequency");

    //-------------------
    // Connect Events
    //-------------------
    this->Connect(wxEVT_CLOSE_WINDOW, wxCloseEventHandler(TopFrame::topFrame_OnClose));
    this->Connect(wxEVT_PAINT, wxPaintEventHandler(TopFrame::topFrame_OnPaint));
    this->Connect(wxEVT_SIZE, wxSizeEventHandler(TopFrame::topFrame_OnSize));
    this->Connect(wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::topFrame_OnUpdateUI));
    this->Connect(wxEVT_ACTIVATE, wxActivateEventHandler(TopFrame::OnActivateWindow));
    this->Connect(wxEVT_SYS_COLOUR_CHANGED, wxSysColourChangedEventHandler(TopFrame::OnSystemColorChanged));
    this->Connect(m_menuItemExit->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnExit));

    this->Connect(m_menuItemFreeDVReporter->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsFreeDVReporter));
    this->Connect(m_menuItemFreeDVReporter->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsFreeDVReporterUI));
    this->Connect(m_menuItemSetupWizard->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsSetupWizard));
    this->Connect(m_menuItemSetupWizard->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsSetupWizardUI));
    this->Connect(m_menuItemFilter->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsFilter));
    this->Connect(m_menuItemFilter->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsFilterUI));
    this->Connect(wxID_PREFERENCES, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsOptions));
    this->Connect(wxID_PREFERENCES, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsOptionsUI));

    this->Connect(m_menuItemPlayFileFromRadio->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnPlayFileFromRadio));

    this->Connect(m_menuItemLoopFileFromRadio->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnLoopFileFromRadio));

    this->Connect(m_menuItemExportConfig->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsExportConfig));
    this->Connect(m_menuItemExportConfig->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsExportConfigUI));
    this->Connect(m_menuItemImportConfig->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsImportConfig));
    this->Connect(m_menuItemImportConfig->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsImportConfigUI));
    this->Connect(m_menuItemLoadDefaultConfig->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsLoadDefaultConfig));
    this->Connect(m_menuItemLoadDefaultConfig->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsLoadDefaultConfigUI));

    this->Connect(m_menuItemHelpUpdates->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpCheckUpdates));
    this->Connect(m_menuItemHelpUpdates->GetId(), wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnHelpCheckUpdatesUI));
    this->Connect(m_menuItemAbout->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpAbout));
    this->Connect(m_menuItemHelpManual->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpManual));
    this->Connect(m_menuItemHelpGetAssistance->GetId(), wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelp));
    
    

    m_audioRecord->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnRecord), NULL, this);

    m_logQSO->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnLogQSO), NULL, this);
    
    m_choiceMode->Connect(wxEVT_COMMAND_CHOICE_SELECTED, wxCommandEventHandler(TopFrame::OnChooseMode), NULL, this);
    m_togBtnOnOff->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnOnOff), NULL, this);
    m_togBtnAnalog->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnAnalogClick), NULL, this);
    m_togBtnVoiceKeyer->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnVoiceKeyerClick), NULL, this);
    m_btnTogPTT->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnPTT), NULL, this);

#if defined(__WXGTK__)
    // wxGTK fires wxEVT_CONTEXT_MENU on button-press for these widgets,
    // causing GTK to dismiss PopupMenu on button release; use RIGHT_UP
    // instead. MSW/OSX are unaffected (MSW generates the event on
    // button-up already; OSX uses ctrl-click), so this is GTK-specific.
    // Confirmed present on both wxGTK 3.2 and 3.3+, unlike the windowless
    // widget case below, so no version gate here.
    m_togBtnVoiceKeyer->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTogBtnVoiceKeyerRightClick(ctx); });
    m_btnTogPTT->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTogBtnPTTRightClick(ctx); });
#else
    m_togBtnVoiceKeyer->Connect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTogBtnVoiceKeyerRightClick), NULL, this);
    m_btnTogPTT->Connect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTogBtnPTTRightClick), NULL, this);
#endif

    m_BtnCallSignReset->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnCallSignReset), NULL, this);
    m_BtnBerReset->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnBerReset), NULL, this);
    m_btnCenterRx->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnCenterRx), NULL, this);

        
    m_btnTxLevelM->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTxLevelDecr), NULL, this);
    m_btnTxLevelP->Connect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTxLevelIncr), NULL, this);

    m_txLevelBox->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);
    m_sliderTxLevel->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);
    m_txtTxLevelNum->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);
    m_btnTxLevelM->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);
    m_btnTxLevelP->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);
    m_btnTogTune->Connect(wxEVT_MOUSEWHEEL, wxMouseEventHandler(TopFrame::OnTxLevelMouseWheel), NULL, this);

    // Right-click menu on the frequency box (adding it to the list), in
    // place of the text entry's own. GTK opens the entry's menu on
    // button-press, so take the press and show ours on release.
    for (wxWindow* window : { static_cast<wxWindow*>(m_cboReportFrequency),
                              static_cast<wxWindow*>(m_cboReportFrequency->GetTextCtrl()) })
    {
#if defined(__WXGTK__)
        window->Bind(wxEVT_RIGHT_DOWN, [](wxMouseEvent&) { });
        window->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnReportFrequencyContextMenu(ctx); });
#else
        window->Bind(wxEVT_CONTEXT_MENU, [this](wxContextMenuEvent& ctx) { OnReportFrequencyContextMenu(ctx); });
#endif
    }

#if wxCHECK_VERSION(3, 3, 0) && defined(__WXGTK__)
    // wxGTK 3.3+ fires wxEVT_CONTEXT_MENU on button-press for these widget types,
    // causing GTK to dismiss PopupMenu on button release; use RIGHT_UP instead.
    // MSW/OSX are unaffected (MSW generates the event on button-up already;
    // OSX uses ctrl-click), so this is GTK-specific.
    m_txLevelBox->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTxLevelContextMenu(ctx); });
    m_sliderTxLevel->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTxLevelContextMenu(ctx); });
    m_txtTxLevelNum->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTxLevelContextMenu(ctx); });
    m_btnTogTune->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent&) { wxContextMenuEvent ctx; OnTuneAttenContextMenu(ctx); });
#else
    // wxGTK < 3.3 does not generate RIGHT_UP for windowless widget types
    // (wxStaticBox, wxStaticText); CONTEXT_MENU works without the dismiss issue.
    // (Also used as-is on MSW/OSX regardless of wx version -- see above.)
    m_txLevelBox->Connect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTxLevelContextMenu), NULL, this);
    m_txtTxLevelNum->Connect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTxLevelContextMenu), NULL, this);
    m_btnTogTune->Connect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTuneAttenContextMenu), NULL, this);
#endif

    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_TOP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_BOTTOM, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_LINEUP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_LINEDOWN, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_PAGEUP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_PAGEDOWN, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_THUMBTRACK, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_THUMBRELEASE, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_BOTTOM, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_CHANGED, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_SCROLL_TOP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Connect(wxEVT_MIDDLE_DOWN, wxMouseEventHandler(TopFrame::OnResetMicSpkrLevel), NULL, this);
    m_txtMicSpkrLevelNum->Connect(wxEVT_MIDDLE_DOWN, wxMouseEventHandler(TopFrame::OnResetMicSpkrLevel), NULL, this);

    m_cboReportFrequency->Connect(wxEVT_TEXT_ENTER, wxCommandEventHandler(TopFrame::OnChangeReportFrequency), NULL, this);
    m_cboReportFrequency->Connect(wxEVT_TEXT, wxCommandEventHandler(TopFrame::OnChangeReportFrequencyVerify), NULL, this);
    // A frequency picked from the list applies at once, as wxEVT_COMBOBOX
    // did for the native combo (typing waits for Enter or leaving the box).
    m_cboReportFrequency->Connect(wxEVT_COMBOBOX_CLOSEUP, wxCommandEventHandler(TopFrame::OnChangeReportFrequency), NULL, this);
    m_cboReportFrequency->Connect(wxEVT_SET_FOCUS, wxFocusEventHandler(TopFrame::OnReportFrequencySetFocus), NULL, this);
    m_cboReportFrequency->Connect(wxEVT_KILL_FOCUS, wxFocusEventHandler(TopFrame::OnReportFrequencyKillFocus), NULL, this);
    
    m_cboLastReportedCallsigns->Connect(wxEVT_COMBOBOX_DROPDOWN, wxCommandEventHandler(TopFrame::OnOpenCallsignList), NULL, this);
    m_cboLastReportedCallsigns->Connect(wxEVT_COMBOBOX_CLOSEUP, wxCommandEventHandler(TopFrame::OnCloseCallsignList), NULL, this);
    m_cboLastReportedCallsigns->Connect(wxEVT_RIGHT_DOWN, wxMouseEventHandler(TopFrame::OnRightClickCallsignList), NULL, this);

    m_reporterHidden->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnToggleReporterVisibility), NULL, this);
    m_hamdvReporting->Bind(wxEVT_TOGGLEBUTTON, &TopFrame::OnToggleHamDVReporting, this);
    m_mapStatusButton->Bind(wxEVT_BUTTON, &TopFrame::OnMapStatus, this);

    m_btnTogTune->Connect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnTune), NULL, this);
}

TopFrame::~TopFrame()
{
    //-------------------
    // Disconnect Events
    //-------------------   
    this->Disconnect(wxEVT_CLOSE_WINDOW, wxCloseEventHandler(TopFrame::topFrame_OnClose));
    this->Disconnect(wxEVT_PAINT, wxPaintEventHandler(TopFrame::topFrame_OnPaint));
    this->Disconnect(wxEVT_SIZE, wxSizeEventHandler(TopFrame::topFrame_OnSize));
    this->Disconnect(wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::topFrame_OnUpdateUI));
    this->Disconnect(wxEVT_ACTIVATE, wxActivateEventHandler(TopFrame::OnActivateWindow));
    this->Disconnect(ID_EXIT, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnExit));
    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsSetupWizard));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsSetupWizardUI));
    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsFilter));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsFilterUI));
    this->Disconnect(wxID_PREFERENCES, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsOptions));
    this->Disconnect(wxID_PREFERENCES, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsOptionsUI));

    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnPlayFileFromRadio));

    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsExportConfig));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsExportConfigUI));
    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsImportConfig));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsImportConfigUI));
    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnToolsLoadDefaultConfig));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnToolsLoadDefaultConfigUI));

    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpCheckUpdates));
    this->Disconnect(wxID_ANY, wxEVT_UPDATE_UI, wxUpdateUIEventHandler(TopFrame::OnHelpCheckUpdatesUI));
    this->Disconnect(ID_ABOUT, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpAbout));
    this->Disconnect(wxID_ANY, wxEVT_COMMAND_MENU_SELECTED, wxCommandEventHandler(TopFrame::OnHelpManual));
    
    m_choiceMode->Disconnect(wxEVT_COMMAND_CHOICE_SELECTED, wxCommandEventHandler(TopFrame::OnChooseMode), NULL, this);
    m_togBtnOnOff->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnOnOff), NULL, this);
    m_togBtnAnalog->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnAnalogClick), NULL, this);
    m_togBtnVoiceKeyer->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnVoiceKeyerClick), NULL, this);
    m_btnTogPTT->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnPTT), NULL, this);
#if !defined(__WXGTK__)
    m_togBtnVoiceKeyer->Disconnect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTogBtnVoiceKeyerRightClick), NULL, this);
    m_btnTogPTT->Disconnect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTogBtnPTTRightClick), NULL, this);
#endif
    
    m_btnCenterRx->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnCenterRx), NULL, this);

    m_audioRecord->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnRecord), NULL, this);
    
    m_logQSO->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnLogQSO), NULL, this);
        
    m_btnTxLevelM->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTxLevelDecr), NULL, this);
    m_btnTxLevelP->Disconnect(wxEVT_COMMAND_BUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTxLevelIncr), NULL, this);
#if !(wxCHECK_VERSION(3, 3, 0) && defined(__WXGTK__))
    m_txLevelBox->Disconnect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTxLevelContextMenu), NULL, this);
    m_txtTxLevelNum->Disconnect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTxLevelContextMenu), NULL, this);
    m_btnTogTune->Disconnect(wxEVT_CONTEXT_MENU, wxContextMenuEventHandler(TopFrame::OnTuneAttenContextMenu), NULL, this);
#endif

    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_TOP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_BOTTOM, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_LINEUP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_LINEDOWN, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_PAGEUP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_PAGEDOWN, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_THUMBTRACK, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_THUMBRELEASE, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_BOTTOM, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_CHANGED, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_SCROLL_TOP, wxScrollEventHandler(TopFrame::OnChangeMicSpkrLevel), NULL, this);
    m_sliderMicSpkrLevel->Disconnect(wxEVT_MIDDLE_DOWN, wxMouseEventHandler(TopFrame::OnResetMicSpkrLevel), NULL, this);
    m_txtMicSpkrLevelNum->Disconnect(wxEVT_MIDDLE_DOWN, wxMouseEventHandler(TopFrame::OnResetMicSpkrLevel), NULL, this);
    
    m_cboReportFrequency->Disconnect(wxEVT_TEXT_ENTER, wxCommandEventHandler(TopFrame::OnChangeReportFrequency), NULL, this);
    m_cboReportFrequency->Disconnect(wxEVT_TEXT, wxCommandEventHandler(TopFrame::OnChangeReportFrequencyVerify), NULL, this);
    m_cboReportFrequency->Disconnect(wxEVT_COMBOBOX_CLOSEUP, wxCommandEventHandler(TopFrame::OnChangeReportFrequency), NULL, this);
    
    m_cboReportFrequency->Disconnect(wxEVT_SET_FOCUS, wxFocusEventHandler(TopFrame::OnReportFrequencySetFocus), NULL, this);
    m_cboReportFrequency->Disconnect(wxEVT_KILL_FOCUS, wxFocusEventHandler(TopFrame::OnReportFrequencyKillFocus), NULL, this);

    m_cboLastReportedCallsigns->Disconnect(wxEVT_RIGHT_DOWN, wxMouseEventHandler(TopFrame::OnRightClickCallsignList), NULL, this);
    m_cboLastReportedCallsigns->Disconnect(wxEVT_COMBOBOX_DROPDOWN, wxCommandEventHandler(TopFrame::OnOpenCallsignList), NULL, this);
    m_cboLastReportedCallsigns->Disconnect(wxEVT_COMBOBOX_CLOSEUP, wxCommandEventHandler(TopFrame::OnCloseCallsignList), NULL, this);

    m_reporterHidden->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnToggleReporterVisibility), NULL, this);

    m_btnTogTune->Disconnect(wxEVT_COMMAND_TOGGLEBUTTON_CLICKED, wxCommandEventHandler(TopFrame::OnTogBtnTune), NULL, this);
}

wxString TopFrame::snrWord_(int step)
{
    return step < 0 ? wxString() : step == 0 ? _("Weak") : step == 1 ? _("Good") : _("Strong");
}

void TopFrame::fitWindow_()
{
    int display = wxDisplay::GetFromWindow(this);
    wxRect area = wxDisplay(display == wxNOT_FOUND ? 0 : display).GetClientArea();
    int borders = GetSize().x - GetClientSize().x;
    int width = std::min(m_panel->GetSizer()->CalcMin().x + borders, area.width);

    SetMinSize(wxSize(width, -1));
    if (GetSize().x < width && !IsMaximized() && !IsIconized())
    {
        // (Onto the display, if that takes it over the right edge.)
        wxPoint position = GetPosition();
        int left = std::max(area.x, std::min(position.x, area.GetRight() + 1 - width));
        SetSize(left, position.y, width, GetSize().y);
    }
}

void TopFrame::showSnrWord_(int step)
{
    wxString word = snrWord_(step);
    if (word != m_textSNRWord->GetLabelText())
    {
        wxColour colour = step == 0 ? DarkTheme::warningText() : DarkTheme::goodText();
        m_textSNRWord->SetForegroundColour(colour);
        m_textSNRWord->SetLabelText(word);
    }
}

void TopFrame::showLevelWord_(int step)
{
    m_levelBox->SetStatus(
        step < 0 ? wxString() : step == 0 ? _("Low") : step == 1 ? _("Good") : _("Too loud"),
        step == 0 ? DarkTheme::warningText() : step == 1 ? DarkTheme::goodText() : DarkTheme::errorText());
}

void TopFrame::showSpectrumAveraging_(int index)
{
    for (int button = 0; button < (int)m_btnSpectrumAverage.size(); button++)
    {
        m_btnSpectrumAverage[button]->SetValue(button == index);
    }
}

// The spectrum's tab moves to a group of its own above the others', so that
// it and the waterfall are both on show. (Tabs can still be dragged around.)
void TopFrame::showAboveOtherGraphs_(wxWindow* graph, int heightDip)
{
    int page = m_auiNbookCtrl->GetPageIndex(graph);
    if (page != wxNOT_FOUND)
    {
        static_cast<TabFreeAuiNotebook*>(m_auiNbookCtrl)->SplitAbove(page, heightDip);
    }
}

void TopFrame::darkenGraphs_()
{
    for (size_t page = 0; page < m_auiNbookCtrl->GetPageCount(); page++)
    {
        DarkTheme::apply(m_auiNbookCtrl->GetPage(page), DarkTheme::window(), DarkTheme::mutedText());
    }
}

void TopFrame::setVoiceKeyerButtonLabel_(wxString filename)
{
    wxString vkLabel = _("Start Voice &Keyer");
    int vkLabelWidth = 0;
    int filenameWidth = 0;
    int tmp = 0;
    
    wxSize buttonSize = m_togBtnVoiceKeyer->GetSize();
    vkLabelWidth = buttonSize.GetWidth() * 0.95;
    m_togBtnVoiceKeyer->GetTextExtent(filename, &filenameWidth, &tmp);
        
    // Truncate filename as required to ensure button isn't made wider than needed.
    bool isTruncated = false;
    while (filename.size() > 1 && filenameWidth > vkLabelWidth)
    {
        isTruncated = true;
        filename = filename.Mid(0, filename.size() - 1);
        
        wxString tmpString = filename + wxT("...");
        m_togBtnVoiceKeyer->GetTextExtent(tmpString, &filenameWidth, &tmp);
    }
    
    if (filename.size() > 0)
    {
        m_togBtnVoiceKeyer->SetLabel(vkLabel + wxT("\n") + filename + (isTruncated ? wxT("...") : wxT("")));
    }
    else
    {
        m_togBtnVoiceKeyer->SetLabel(vkLabel);
    }
    
    // Resize button height as needed.
    wxSize currentSize = m_togBtnVoiceKeyer->GetSize();
    wxSize bestSize = m_togBtnVoiceKeyer->GetBestSize();
    currentSize.SetHeight(bestSize.GetHeight());
    m_togBtnVoiceKeyer->SetSize(currentSize);
    m_togBtnVoiceKeyer->Refresh();
    
    // XXX - wxWidgets doesn't handle button height changes properly until the user resizes 
    // the window (even if only by a pixel or two). As a really hacky workaround, we 
    // emulate this behavior when changing the button height.
    wxSize winSize = GetSize();
    SetSize(winSize.GetWidth(), winSize.GetHeight());
    SetSize(winSize.GetWidth(), winSize.GetHeight() - 1);
    SetSize(winSize.GetWidth(), winSize.GetHeight());
        
    log_info("Set voice keyer button label to %s", (const char*)m_togBtnVoiceKeyer->GetLabel().ToUTF8());
}
