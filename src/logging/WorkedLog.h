//==========================================================================
// Name:            WorkedLog.h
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

#ifndef WORKED_LOG_H
#define WORKED_LOG_H

#include <map>
#include <set>
#include <string>
#include <vector>

class WorkedLog
{
public:
    void clear() { bands_.clear(); }
    bool empty() const { return bands_.empty(); }

    // Everything in an ADIF file. Contacts in it without a callsign, or with
    // neither a band nor a frequency in one, are passed over.
    void addAdif(std::string const& text);

    // band: as in ADIF, e.g. "20m".
    void add(std::string const& callsign, std::string const& band);

    // The bands it's been worked on, longest wavelength first.
    std::vector<std::string> bandsWorked(std::string const& callsign) const;

private:
    std::map<std::string, std::set<int>> bands_; // as AdifRecord::BandIndex()

    // K1ABC/P, k1abc/m and K1ABC are the same station.
    static std::string stationOf_(std::string const& callsign);
};

#endif // WORKED_LOG_H
