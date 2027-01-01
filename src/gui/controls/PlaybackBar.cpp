//=========================================================================
// Name:            PlaybackBar.cpp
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
#include "PlaybackBar.h"

#include <algorithm>
#include <cmath>

#include "DarkTheme.h"
#include "FlatControls.h"

namespace
{
    constexpr int STEPS_PER_SEC = 10; // the slider's

    wxString timeText(double secs, bool hasHours)
    {
        int whole = (int)secs;
        return hasHours ? wxString::Format("%d:%02d:%02d", whole / 3600, whole / 60 % 60, whole % 60) :
            wxString::Format("%d:%02d", whole / 60, whole % 60);
    }
}

PlaybackBar::PlaybackBar(wxStatusBar* statusBar)
    : wxPanel(statusBar, wxID_ANY)
    , statusBar_(statusBar)
{
    constexpr int HEIGHT_DIP = 20;
    constexpr int BUTTON_WIDTH_DIP = 54;
    constexpr int SLIDER_WIDTH_DIP = 260;
    constexpr int GAP_DIP = 6;

    SetBackgroundColour(DarkTheme::window());
    SetName("main.playbackBar");

    wxBoxSizer* sizer = new wxBoxSizer(wxHORIZONTAL);
    const int centred = wxALIGN_CENTER_VERTICAL;
    const int onRight = static_cast<int>(wxRIGHT) | centred;
    int gap = FromDIP(GAP_DIP);
    sizer->AddSpacer(gap);

    auto addButton = [&](wxString const& label, wxString const& name) {
        wxButton* button = new FlatButton(this, label, wxBU_EXACTFIT);
        button->SetMinSize(FromDIP(wxSize(BUTTON_WIDTH_DIP, HEIGHT_DIP)));
        button->SetName(name);
        sizer->Add(button, 0, onRight, gap);
        return button;
    };
    open_ = addButton(_("Open..."), "main.btnPlaybackOpen");
    open_->SetToolTip(_("Plays a recording as if it came from the radio"));
    playPause_ = addButton(_("Play"), "main.btnPlaybackPlayPause");
    stop_ = addButton(_("Stop"), "main.btnPlaybackStop");
    stop_->SetToolTip(_("Closes the file and goes back to the radio"));

    position_ = new wxSlider(this, wxID_ANY, 0, 0, 1);
    position_->SetMinSize(FromDIP(wxSize(SLIDER_WIDTH_DIP, HEIGHT_DIP)));
    position_->SetToolTip(_("Drag to go to another part of the file"));
    position_->SetName("main.sliderPlayback");
    DarkTheme::apply(position_, DarkTheme::window(), DarkTheme::text());
    sizer->Add(position_, 0, onRight, gap);

    time_ = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
    time_->SetForegroundColour(DarkTheme::text());
    time_->SetName("main.textPlaybackTime");
    // Always room for hours, so that nothing moves from one file to the next.
    time_->SetMinSize(wxSize(time_->GetTextExtent("0:00:00 / 0:00:00").x + FromDIP(4), -1));
    sizer->Add(time_, 0, onRight, gap);

    loop_ = new wxCheckBox(this, wxID_ANY, _("Loop"));
    loop_->SetToolTip(_("Plays the file over and over until it's stopped"));
    loop_->SetName("main.ckboxPlaybackLoop");
    DarkTheme::apply(loop_, DarkTheme::window(), DarkTheme::text());
    sizer->Add(loop_, 0, onRight, 2 * gap);

    name_ = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
        static_cast<int>(wxST_NO_AUTORESIZE) | static_cast<int>(wxST_ELLIPSIZE_MIDDLE));
    name_->SetForegroundColour(DarkTheme::mutedText());
    name_->SetName("main.textPlaybackName");
    name_->SetMinSize(wxSize(1, -1));
    sizer->Add(name_, 1, onRight, gap);
    SetSizer(sizer);

    open_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { if (onOpen) onOpen(); });
    playPause_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { if (onPlayPause) onPlayPause(); });
    stop_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { if (onStop) onStop(); });
    loop_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& event) { if (onLoop) onLoop(event.IsChecked()); });
    position_->Bind(wxEVT_SLIDER, [this](wxCommandEvent&) {
        double secs = (double)position_->GetValue() / STEPS_PER_SEC;
        showTime_(secs);
        if (onSeek) onSeek(secs);
    });
    statusBar_->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) { fit_(); event.Skip(); });

    enableControls_(false);
    fit_();
}

void PlaybackBar::Open(wxString const& fileName, double totalSecs, bool canSeek)
{
    fileName_ = fileName;
    totalSecs_ = totalSecs;
    isOpen_ = true;
    position_->SetRange(0, std::max(1, (int)(totalSecs * STEPS_PER_SEC)));
    enableControls_(canSeek);
    SetPosition(0);
    showName_();
}

void PlaybackBar::enableControls_(bool canSeek)
{
    playPause_->Enable(isOpen_);
    stop_->Enable(isOpen_);
    position_->Enable(isOpen_ && canSeek);
}

void PlaybackBar::Close()
{
    isOpen_ = false;
    fileName_.clear();
    totalSecs_ = 0;
    SetPlaying(false);
    position_->SetValue(0);
    time_->SetLabel(wxEmptyString);
    enableControls_(false);
    showName_();
}

void PlaybackBar::SetPlaying(bool isPlaying)
{
    wxString label = isPlaying ? _("Pause") : _("Play");
    if (playPause_->GetLabel() != label) playPause_->SetLabel(label);
}

void PlaybackBar::SetPosition(double secs)
{
    secs = std::clamp(secs, 0.0, totalSecs_);
    int value = (int)std::lround(secs * STEPS_PER_SEC);
    if (position_->GetValue() != value) position_->SetValue(value);
    showTime_(secs);
}

void PlaybackBar::SetLooped(bool isLooped)
{
    loop_->SetValue(isLooped);
}

void PlaybackBar::SetMessage(wxString const& message)
{
    message_ = message;
    showName_();
}

void PlaybackBar::showTime_(double secs)
{
    bool hasHours = totalSecs_ >= 3600;
    wxString text = timeText(secs, hasHours) + " / " + timeText(totalSecs_, hasHours);
    if (time_->GetLabel() != text) time_->SetLabel(text);
}

void PlaybackBar::showName_()
{
    wxString text = message_.empty() ? fileName_ : message_;
    if (name_->GetLabelText() == text) return;
    name_->SetLabelText(text);
    name_->SetToolTip(text);
}

void PlaybackBar::fit_()
{
    wxRect field;
    if (!statusBar_->GetFieldRect(0, field)) field = statusBar_->GetClientRect();
    // (All of its height, for the controls.)
    SetSize(field.x, 0, field.width, statusBar_->GetClientSize().GetHeight());
    Layout();
}
