//==========================================================================
// Name:            WorkedLog.cpp
// Purpose:         Which stations have been worked, and on which bands.
// Created:         January 1, 2027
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

#include "WorkedLog.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

#include "AdifRecord.h"

void WorkedLog::add(std::string const& callsign, std::string const& band)
{
    int index = AdifRecord::BandIndex(band);
    std::string station = stationOf_(callsign);
    if (index >= 0 && !station.empty())
    {
        bands_[station].insert(index);
    }
}

std::vector<std::string> WorkedLog::bandsWorked(std::string const& callsign) const
{
    std::vector<std::string> result;
    auto found = bands_.find(stationOf_(callsign));
    if (found != bands_.end())
    {
        for (int index : found->second) result.push_back(AdifRecord::BandName(index));
    }
    return result;
}

std::string WorkedLog::stationOf_(std::string const& callsign)
{
    std::string station;
    for (char c : callsign)
    {
        if (!std::isspace((unsigned char)c)) station += (char)std::toupper((unsigned char)c);
    }

    // (Not what's in front, e.g. EA8/K1ABC: that's somewhere else.)
    for (const char* suffix : { "/P", "/M", "/MM", "/AM", "/A", "/QRP" })
    {
        std::string end(suffix);
        if (station.size() > end.size() && station.compare(station.size() - end.size(), end.size(), end) == 0)
        {
            station.resize(station.size() - end.size());
            break;
        }
    }
    return station;
}

void WorkedLog::addAdif(std::string const& text)
{
    std::string call;
    std::string band;
    std::string frequency;

    size_t pos = 0;
    while ((pos = text.find('<', pos)) != std::string::npos)
    {
        size_t end = text.find('>', pos);
        if (end == std::string::npos) break;

        // name, or name:length, or name:length:type
        std::string tag = text.substr(pos + 1, end - pos - 1);
        for (auto& c : tag) c = (char)std::toupper((unsigned char)c);
        size_t colon = tag.find(':');
        if (colon == std::string::npos)
        {
            if (tag == "EOR")
            {
                if (AdifRecord::BandIndex(band) < 0)
                {
                    constexpr double MAX_MHZ = 1e7;
                    double mhz = std::strtod(frequency.c_str(), nullptr);
                    band = mhz > 0 && mhz < MAX_MHZ ? AdifRecord::BandForFrequency((uint64_t)(mhz * 1e6 + 0.5)) : "";
                }
                add(call, band);
            }

            // (Stray text in angle brackets, e.g. in the header, is neither.)
            if (tag == "EOR" || tag == "EOH")
            {
                call.clear();
                band.clear();
                frequency.clear();
            }
            pos = tag == "EOR" || tag == "EOH" ? end + 1 : pos + 1;
            continue;
        }

        const char* digits = tag.c_str() + colon + 1;
        char* digitsEnd = nullptr;
        unsigned long length = std::strtoul(digits, &digitsEnd, 10);
        if (!std::isdigit((unsigned char)*digits) || (*digitsEnd != '\0' && *digitsEnd != ':'))
        {
            pos++;
            continue;
        }
        pos = end + 1;
        length = std::min<unsigned long>(length, text.size() - pos);

        std::string name = tag.substr(0, colon);
        if (name == "CALL") call = text.substr(pos, length);
        else if (name == "BAND") band = text.substr(pos, length);
        else if (name == "FREQ") frequency = text.substr(pos, length);
        pos += length;
    }
}
