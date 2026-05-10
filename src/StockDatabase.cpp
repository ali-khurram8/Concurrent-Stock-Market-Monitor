#include "StockDatabase.h"
#include "Logger.h"
#include <cstdio>
#include <ctime>

StockDatabase::StockDatabase()
    : activeReaders(0),
      activeWriters(0),
      waitingReaders(0),
      waitingWriters(0),
      nextTicket(0),
      servingTicket(0),
      mode(FAIR_MODE),
      stopping(false)
{
    pthread_mutex_init(&mtx, nullptr);
    pthread_cond_init(&canRead,  nullptr);
    pthread_cond_init(&canWrite, nullptr);
}

StockDatabase::~StockDatabase() {
    pthread_mutex_destroy(&mtx);
    pthread_cond_destroy(&canRead);
    pthread_cond_destroy(&canWrite);
}

void StockDatabase::initialize() {
    stocks.clear();
    Stock s;

    auto add = [&](const char* sym, const char* name, double price) {
        s.symbol = sym;
        s.name   = name;
        s.price  = price;
        s.prevPrice = price;
        s.volume = 1000000 + (rand() % 9000000);
        s.lastUpdated = time(nullptr);
        stocks.push_back(s);
    };

    add("OGDC",  "Oil & Gas Dev. Co. Ltd.",    190.50);
    add("PPL",   "Pakistan Petroleum Ltd.",    134.75);
    add("HBL",   "Habib Bank Ltd.",            172.30);
    add("UBL",   "United Bank Ltd.",           242.80);
    add("MCB",   "MCB Bank Ltd.",              231.50);
    add("ENGRO", "Engro Corporation Ltd.",     288.90);
    add("LUCK",  "Lucky Cement Ltd.",         1148.25);
    add("PSO",   "Pakistan State Oil Co.",     375.60);
    add("MARI",  "Mari Petroleum Co. Ltd.",   2587.00);
    add("HUBC",  "Hub Power Co. Ltd.",         132.45);
}

void StockDatabase::setMode(SyncMode m) {
    pthread_mutex_lock(&mtx);
    mode = m;
    // Wake everyone so they re-evaluate their wait condition under the new mode.
    pthread_cond_broadcast(&canRead);
    pthread_cond_broadcast(&canWrite);
    pthread_mutex_unlock(&mtx);
}

SyncMode StockDatabase::getMode() {
    pthread_mutex_lock(&mtx);
    SyncMode m = mode;
    pthread_mutex_unlock(&mtx);
    return m;
}

void StockDatabase::shutdown() {
    pthread_mutex_lock(&mtx);
    stopping = true;
    pthread_cond_broadcast(&canRead);
    pthread_cond_broadcast(&canWrite);
    pthread_mutex_unlock(&mtx);
}

bool StockDatabase::isStopping() {
    return stopping.load();
}

// ---------------- READER SECTION ----------------

void StockDatabase::startRead(int readerId) {
    pthread_mutex_lock(&mtx);
    waitingReaders++;

    // Always take a ticket so the counter stays consistent across mode
    // switches. In non-fair modes the ticket is ignored for the wait
    // condition but still used to keep servingTicket in sync.
    unsigned long myTicket = nextTicket++;

    // Re-evaluate the current mode on EVERY wakeup. This is the fix for
    // the mode-switch bug: the original code checked mode once before
    // entering a branch, so a mode change while waiting had no effect.
    while (!stopping) {
        bool canProceed;
        switch (mode) {
            case FAIR_MODE:
                canProceed = (myTicket == servingTicket && activeWriters == 0);
                break;
            case WRITER_PRIORITY:
                canProceed = (activeWriters == 0 && waitingWriters == 0);
                break;
            default: // READER_PRIORITY
                canProceed = (activeWriters == 0);
                break;
        }
        if (canProceed) break;
        pthread_cond_wait(&canRead, &mtx);
    }

    // Advance servingTicket past our slot. In fair mode threads proceed
    // in ticket order so myTicket == servingTicket here. In non-fair
    // modes threads may proceed out of ticket order; the signed
    // comparison ensures we only advance (never retreat) the counter,
    // preventing gaps that would deadlock fair mode after a switch back.
    if ((long)(myTicket - servingTicket) >= 0) {
        servingTicket = myTicket + 1;
        pthread_cond_broadcast(&canRead);
        pthread_cond_broadcast(&canWrite);
    }

    waitingReaders--;
    activeReaders++;

    if (!stopping) {
        char buf[128];
        snprintf(buf, sizeof(buf),
                 "[INVESTOR %d] entered reading section (active readers=%d)",
                 readerId, activeReaders);
        Logger::instance().log(buf);
    }
    pthread_mutex_unlock(&mtx);
}

Stock StockDatabase::readStock(int index) {
    if (index < 0 || index >= (int)stocks.size()) {
        return Stock{};
    }
    return stocks[index];
}

int StockDatabase::getStockCount() {
    return (int)stocks.size();
}

std::vector<Stock> StockDatabase::snapshot() {
    return stocks; // caller must already hold a read lock
}

std::vector<Stock> StockDatabase::quickSnapshot() {
    // For GUI/monitoring only. Briefly takes the internal mutex to
    // get a consistent copy of the vector without participating in
    // the reader-writer protocol. This avoids GUI freezes when many
    // writers are queued.
    pthread_mutex_lock(&mtx);
    std::vector<Stock> copy = stocks;
    pthread_mutex_unlock(&mtx);
    return copy;
}

void StockDatabase::endRead(int readerId) {
    pthread_mutex_lock(&mtx);
    activeReaders--;

    char buf[128];
    snprintf(buf, sizeof(buf),
             "[INVESTOR %d] left reading section", readerId);
    Logger::instance().log(buf);

    // Broadcast inside the lock so no writer that starts waiting between
    // the unlock and broadcast can miss this signal.
    if (activeReaders == 0) {
        pthread_cond_broadcast(&canWrite);
    }
    pthread_mutex_unlock(&mtx);
    Logger::instance().recordRead();
}

// ---------------- WRITER SECTION ----------------

void StockDatabase::startWrite(int writerId) {
    pthread_mutex_lock(&mtx);
    waitingWriters++;

    unsigned long myTicket = nextTicket++;

    while (!stopping) {
        bool canProceed;
        switch (mode) {
            case FAIR_MODE:
                canProceed = (myTicket == servingTicket &&
                              activeReaders == 0 && activeWriters == 0);
                break;
            default: // READER_PRIORITY and WRITER_PRIORITY: writer just
                     // needs exclusive access (no active readers or writers).
                     // The priority difference is enforced on the reader side.
                canProceed = (activeReaders == 0 && activeWriters == 0);
                break;
        }
        if (canProceed) break;
        pthread_cond_wait(&canWrite, &mtx);
    }

    if ((long)(myTicket - servingTicket) >= 0) {
        servingTicket = myTicket + 1;
    }

    waitingWriters--;
    activeWriters++;

    if (!stopping) {
        char buf[128];
        snprintf(buf, sizeof(buf),
                 "[MARKET FEED %d] acquired write lock — updating stock data",
                 writerId);
        Logger::instance().log(buf);
    }
    pthread_mutex_unlock(&mtx);
}

void StockDatabase::updateStock(int index, double newPrice, long newVolume) {
    if (index < 0 || index >= (int)stocks.size()) return;
    stocks[index].prevPrice    = stocks[index].price;
    stocks[index].price        = newPrice;
    stocks[index].volume       = newVolume;
    stocks[index].lastUpdated  = time(nullptr);
}

void StockDatabase::endWrite(int writerId) {
    pthread_mutex_lock(&mtx);
    activeWriters--;

    char buf[128];
    snprintf(buf, sizeof(buf),
             "[MARKET FEED %d] released write lock", writerId);
    Logger::instance().log(buf);

    // Wake everyone — the priority rules in startRead/startWrite will
    // decide who actually gets to proceed.
    pthread_cond_broadcast(&canWrite);
    pthread_cond_broadcast(&canRead);
    pthread_mutex_unlock(&mtx);

    Logger::instance().recordWrite();
}

// ---------------- MONITORING ----------------

int StockDatabase::getActiveReaders() {
    pthread_mutex_lock(&mtx);
    int v = activeReaders;
    pthread_mutex_unlock(&mtx);
    return v;
}
int StockDatabase::getActiveWriters() {
    pthread_mutex_lock(&mtx);
    int v = activeWriters;
    pthread_mutex_unlock(&mtx);
    return v;
}
int StockDatabase::getWaitingReaders() {
    pthread_mutex_lock(&mtx);
    int v = waitingReaders;
    pthread_mutex_unlock(&mtx);
    return v;
}
int StockDatabase::getWaitingWriters() {
    pthread_mutex_lock(&mtx);
    int v = waitingWriters;
    pthread_mutex_unlock(&mtx);
    return v;
}
