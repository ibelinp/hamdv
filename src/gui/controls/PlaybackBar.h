//=========================================================================
// Name:            PlaybackBar.h
// Purpose:         Controls for the file that's played in place of the radio.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
//  License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//=========================================================================
#ifndef PLAYBACK_BAR_H
#define PLAYBACK_BAR_H

#include <functional>

#include <wx/wx.h>

// Lies over a status bar, for which it shows its messages.
class PlaybackBar : public wxPanel
{
public:
    explicit PlaybackBar(wxStatusBar* statusBar);

    std::function<void()> onOpen;
    std::function<void()> onPlayPause;
    std::function<void()> onStop;
    std::function<void(double)> onSeek; // seconds from the start
    std::function<void(bool)> onLoop;

    void Open(wxString const& fileName, double totalSecs, bool canSeek);
    void Close();
    bool IsOpen() const { return isOpen_; }

    void SetPlaying(bool isPlaying);
    void SetPosition(double secs);
    void SetLooped(bool isLooped);

    // Shown instead of the file's name, unless it's empty.
    void SetMessage(wxString const& message);

private:
    wxStatusBar* statusBar_;
    wxButton* open_;
    wxButton* playPause_;
    wxButton* stop_;
    wxSlider* position_;
    wxStaticText* time_;
    wxCheckBox* loop_;
    wxStaticText* name_;
    wxString fileName_;
    wxString message_;
    double totalSecs_ = 0;
    bool isOpen_ = false;

    void fit_();
    void enableControls_(bool canSeek);
    void showName_();
    void showTime_(double secs);
};

#endif // PLAYBACK_BAR_H
