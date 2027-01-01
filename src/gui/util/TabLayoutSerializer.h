#ifndef TAB_LAYOUT_SERIALIZER_H
#define TAB_LAYOUT_SERIALIZER_H

#include <wx/version.h>

// wxAuiNotebook::SaveLayout()/LoadLayout() and the wxAuiBookSerializer/
// wxAuiBookDeserializer interfaces they use were only added in wxWidgets 3.3,
// so tab layout persistence is unavailable when building against older
// wxWidgets (e.g. as still packaged by some Linux distributions).
#if wxCHECK_VERSION(3, 3, 0)

#include <vector>
#include <wx/aui/auibook.h>
#include <wx/aui/serializer.h>
#include <wx/string.h>

// Saves the layout of a wxAuiNotebook's tab controls (i.e. how the tabs are
// split and ordered) to a single wxString suitable for storing in the
// application configuration.
class TabLayoutSerializer : public wxAuiBookSerializer
{
public:
    wxString GetLayout() const { return m_layout; }

    virtual void BeforeSaveNotebook(const wxString& name) override;
    virtual void SaveNotebookTabControl(const wxAuiTabLayoutInfo& tab) override;

private:
    wxString m_layout;
};

// Restores a wxAuiNotebook tab layout previously saved by TabLayoutSerializer.
class TabLayoutDeserializer : public wxAuiBookDeserializer
{
public:
    explicit TabLayoutDeserializer(const wxString& layout);
    TabLayoutDeserializer(const wxString& layout, int removedPage, int pageCountBefore);

    virtual std::vector<wxAuiTabLayoutInfo> LoadNotebookTabs(const wxString& name) override;

private:
    wxString m_layout;
    int m_removedPage = -1;
    int m_pageCountBefore = 0;
};

// Pages are saved by their index, so a layout from a version with one page
// more, which has since been removed, needs the later ones' moved down.
// Returns other layouts as they are, and none (for the default one to be used)
// if only that page was in the middle.
std::vector<wxAuiTabLayoutInfo> withoutRemovedPage(std::vector<wxAuiTabLayoutInfo> const& tabs, int removed, int pageCountBefore);

#endif // wxCHECK_VERSION(3, 3, 0)

#endif // TAB_LAYOUT_SERIALIZER_H
