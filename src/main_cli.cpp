// =====================================================================
//  CLI Fallback — Concurrent Stock Market Monitoring System
//
//  Use this version if you cannot install GTK on your machine.
//  Compile with:
//      make cli
//  (or manually: g++ -std=c++14 -Iinclude src/*.cpp -o stock_monitor_cli -lpthread,
//   but exclude src/main.cpp from that command since it requires GTK)
// =====================================================================

#include <iostream>
#include <unistd.h>
#include <ctime>
#include <cstdlib>
#include <iomanip>

#include "StockDatabase.h"
#include "ThreadManager.h"
#include "Logger.h"

static const int MAX_READERS = 30;
static const int MAX_WRITERS = 10;

static const char* CLR_RESET  = "\033[0m";
static const char* CLR_BOLD   = "\033[1m";
static const char* CLR_GREEN  = "\033[32m";
static const char* CLR_RED    = "\033[31m";
static const char* CLR_YELLOW = "\033[33m";
static const char* CLR_CYAN   = "\033[36m";
static const char* CLR_GRAY   = "\033[90m";
static const char* CLR_CLEAR  = "\033[2J\033[H";

static void printDashboard(StockDatabase* db, ThreadManager* tm) {
    std::cout << CLR_CLEAR;
    std::cout << CLR_BOLD << CLR_CYAN
              << "==============================================================\n"
              << "    Concurrent Stock Market Monitoring System (CLI mode)     \n"
              << "    CS-2006 Operating Systems — Reader-Writer Synchronization \n"
              << "==============================================================\n"
              << CLR_RESET;

    const char* modeName = "Fair";
    switch (db->getMode()) {
        case READER_PRIORITY: modeName = "Reader Priority"; break;
        case WRITER_PRIORITY: modeName = "Writer Priority"; break;
        case FAIR_MODE:       modeName = "Fair Scheduling"; break;
    }

    std::cout << CLR_BOLD << "Mode: " << CLR_RESET << modeName
              << "    " << CLR_BOLD << "Readers: " << CLR_RESET << tm->readerCount()
              << "    " << CLR_BOLD << "Writers: " << CLR_RESET << tm->writerCount()
              << "\n\n";

    std::cout << CLR_BOLD << "Live Stats:\n" << CLR_RESET;
    std::cout << "  " << CLR_GREEN  << "Active Readers : " << CLR_RESET << db->getActiveReaders()
              << "    " << CLR_RED << "Active Writers : " << CLR_RESET << db->getActiveWriters()
              << "\n";
    std::cout << "  " << CLR_YELLOW << "Waiting Readers: " << CLR_RESET << db->getWaitingReaders()
              << "    " << CLR_YELLOW << "Waiting Writers: " << CLR_RESET << db->getWaitingWriters()
              << "\n";
    std::cout << "  " << CLR_BOLD << "Total Reads: " << CLR_RESET << Logger::instance().totalReads()
              << "    " << CLR_BOLD << "Total Writes: " << CLR_RESET << Logger::instance().totalWrites()
              << "\n";
    std::cout << "  " << CLR_BOLD << "Avg Read Wait : " << CLR_RESET
              << std::fixed << std::setprecision(4) << Logger::instance().avgReadWait() << "s"
              << "    " << CLR_BOLD << "Avg Write Wait: " << CLR_RESET
              << Logger::instance().avgWriteWait() << "s\n\n";

    auto snap = db->quickSnapshot();

    std::cout << CLR_BOLD << "Stock Market Data:\n" << CLR_RESET;
    std::cout << CLR_GRAY
              << "  Symbol  Company                Price       Change            Volume    \n"
              << "  ------  --------------------   ---------   ---------------   ----------\n"
              << CLR_RESET;
    for (const auto& s : snap) {
        double change = s.price - s.prevPrice;
        double pct    = (s.prevPrice > 0) ? (change / s.prevPrice) * 100.0 : 0.0;
        const char* clr = (change > 0.0001) ? CLR_GREEN
                       : (change < -0.0001) ? CLR_RED
                       : CLR_GRAY;
        std::cout << "  " << std::setw(6) << std::left << s.symbol
                  << "  " << std::setw(20) << std::left << s.name.substr(0, 20)
                  << "   Rs." << std::setw(8) << std::right << std::fixed << std::setprecision(2) << s.price
                  << "   " << clr << std::setw(15) << std::right;
        char buf[32];
        snprintf(buf, sizeof(buf), "%+.2f (%+.2f%%)", change, pct);
        std::cout << buf << CLR_RESET
                  << "   " << std::setw(10) << std::right << s.volume << "\n";
    }

    std::cout << "\n" << CLR_BOLD << "Recent log (latest 8 lines):\n" << CLR_RESET;
    auto lines = Logger::instance().drain();
    int start = (int)lines.size() - 8;
    if (start < 0) start = 0;
    for (int i = start; i < (int)lines.size(); ++i) {
        std::cout << "  " << CLR_GRAY << lines[i] << CLR_RESET << "\n";
    }
    std::cout << "\n[Press Ctrl+C to stop]\n";
    std::cout.flush();
}

int main() {
    srand((unsigned)time(nullptr));
    Logger::instance().init("logs/simulation.log");

    int r = 0, w = 0, m = 0;
    std::cout << "=== Concurrent Stock Market Monitoring System (CLI) ===\n\n";
    std::cout << "Number of investor threads (readers, 1-" << MAX_READERS << "): ";
    std::cin >> r;
    std::cout << "Number of market feed threads (writers, 1-" << MAX_WRITERS << "): ";
    std::cin >> w;
    std::cout << "Mode (0=Reader Priority, 1=Writer Priority, 2=Fair): ";
    std::cin >> m;

    if (r < 1 || r > MAX_READERS) r = 6;
    if (w < 1 || w > MAX_WRITERS) w = 2;
    if (m < 0 || m > 2) m = 2;

    StockDatabase db;
    db.initialize();
    db.setMode((SyncMode)m);

    ThreadManager tm(&db);
    tm.start(r, w);

    while (true) {
        printDashboard(&db, &tm);
        usleep(500 * 1000);
    }

    tm.stop();
    return 0;
}
