//=========================================================================
// Name:            radio_sound_device.h
// Purpose:         Tells radios' sound devices from the others by their names.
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
#ifndef RADIO_SOUND_DEVICE_H
#define RADIO_SOUND_DEVICE_H

#include <wx/intl.h>
#include <wx/string.h>

// A device's name for comparing with others: upper case, with single spaces
// (Windows has "USB AUDIO  CODEC" and PulseAudio has "USB_Audio_CODEC").
inline wxString comparableDeviceName(wxString const& name)
{
    wxString result;
    for (wxUniChar ch : name.Upper())
    {
        if (ch == '_') ch = ' ';
        if (ch != ' ' || !result.EndsWith(" ")) result += ch;
    }
    return result;
}

// (Not "USB Audio Device", which some interfaces are called, as plenty of
// headsets are too.)
inline bool isProbablyRadio(wxString const& name)
{
    wxString text = comparableDeviceName(name);
    if (text.Contains("MONITOR")) return false; // of what's played, on Linux
    for (const char* known : { "USB AUDIO CODEC", "DAX AUDIO", "DAX RX", "DAX TX", "DAX MIC", "QMX TRANSCEIVER", "DIGIRIG", "SIGNALINK" })
    {
        if (text.Contains(known)) return true;
    }
    return false;
}

// How it's listed.
inline wxString deviceLabel(wxString const& name, wxString const& displayName)
{
    // TRANSLATORS: %s is the name of a sound device.
    return isProbablyRadio(name + " " + displayName) ? wxString::Format(_("%s (probably your radio)"), displayName) : displayName;
}

#endif // RADIO_SOUND_DEVICE_H
