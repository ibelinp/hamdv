#include <chrono>
#include <string>
#include <vector>

#include "../AdifRecord.h"
#include "../WorkedLog.h"
#include "../../test/UnitTestCommon.h"

namespace {

using Bands = std::vector<std::string>;

bool nothingWorkedAtFirst()
{
    WorkedLog log;
    return log.empty() && log.bandsWorked("K1ABC").empty() && log.bandsWorked("").empty();
}

bool bandsInOrderAndOnce()
{
    WorkedLog log;
    log.add("K1ABC", "20m");
    log.add("K1ABC", "40M");
    log.add("K1ABC", "20m");
    log.add("K1ABC", "no band");
    log.add("", "10m");
    return log.bandsWorked("K1ABC") == Bands{ "40m", "20m" } && log.bandsWorked("K1AB").empty();
}

bool sameStationPortable()
{
    WorkedLog log;
    log.add("k1abc/p", "20m");
    log.add("EA8/K1ABC", "15m");
    return log.bandsWorked("K1ABC") == Bands{ "20m" } && log.bandsWorked("K1ABC/MM") == Bands{ "20m" } &&
           log.bandsWorked("EA8/K1ABC/QRP") == Bands{ "15m" };
}

bool readsOtherPrograms()
{
    WorkedLog log;
    log.addAdif("Exported <by> a program\r\n<ADIF_VER:5>3.1.4\r\n<CALL:5>WRONG<BAND:3>10m<EOH>\r\n"
                "<CALL:5>K1ABC <BAND:3>20M <MODE:3>SSB <EOR>\r\n"
                "<call:5:S>K1ABC<freq:5:N>7.177<eor>"
                "<call:6>VK5DGR<comment:11>a <eor> b<c<band:3>80m<freq:6>14.236<eor>"
                "<call:5>W1ABC<eor>"            // no band
                "<band:3>20m<eor>"              // no callsign
                "<call:4>W1AW<band:3>15m");     // cut off
    return log.bandsWorked("K1ABC") == Bands{ "40m", "20m" } && log.bandsWorked("VK5DGR") == Bands{ "80m" } &&
           log.bandsWorked("W1ABC").empty() && log.bandsWorked("W1AW").empty() && log.bandsWorked("WRONG").empty();
}

bool survivesBrokenFiles()
{
    WorkedLog log;
    for (const char* text : { "", "<", "<call", "<call:>x", "<call:99999999999999999999>K1ABC<eor>", "<call:-5>K1ABC<eor>",
                              "<freq:4>1e99<call:5>K1ABC<eor>", "<freq:3>nan<call:5>K1ABC<eor>", "<:3>abc<eor>" })
    {
        log.addAdif(text);
    }
    return log.empty();
}

bool readsItsOwnRecords()
{
    AdifRecord record(std::chrono::system_clock::now(), "K1ABC", "", "N4IP", "", 14236000, "", "", "J\xc3\xb6rg", "");
    WorkedLog log;
    log.addAdif(AdifRecord::Header("1.0") + record.toRecord() + "\n" + record.toRecord() + "\n");
    return log.bandsWorked("K1ABC") == Bands{ "20m" };
}

} // namespace

int main()
{
    executeTestCase("nothingWorkedAtFirst", nothingWorkedAtFirst);
    executeTestCase("bandsInOrderAndOnce", bandsInOrderAndOnce);
    executeTestCase("sameStationPortable", sameStationPortable);
    executeTestCase("readsOtherPrograms", readsOtherPrograms);
    executeTestCase("survivesBrokenFiles", survivesBrokenFiles);
    executeTestCase("readsItsOwnRecords", readsItsOwnRecords);
    return 0;
}
