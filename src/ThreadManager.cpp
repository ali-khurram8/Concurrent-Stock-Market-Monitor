#include "ThreadManager.h"
#include "Logger.h"
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sys/time.h>

ThreadManager::ThreadManager(StockDatabase* db)
    : db(db), numReaders(0), numWriters(0), running(false) {}

ThreadManager::~ThreadManager() {
    stop();
}

void ThreadManager::start(int nReaders, int nWriters) {
    if (running) return;
    numReaders = nReaders;
    numWriters = nWriters;
    running = true;

    char buf[160];
    snprintf(buf, sizeof(buf),
             "===== SIMULATION STARTED: %d investors, %d market feeds =====",
             numReaders, numWriters);
    Logger::instance().log(buf);

    readers.resize(numReaders);
    writers.resize(numWriters);

    for (int i = 0; i < numReaders; ++i) {
        ThreadArg* a = new ThreadArg{i + 1, this};
        args.push_back(a);
        pthread_create(&readers[i], nullptr, &ThreadManager::readerEntry, a);
    }
    for (int i = 0; i < numWriters; ++i) {
        ThreadArg* a = new ThreadArg{i + 1, this};
        args.push_back(a);
        pthread_create(&writers[i], nullptr, &ThreadManager::writerEntry, a);
    }
}

void ThreadManager::stop() {
    if (!running) return;
    running = false;

    // Wake up any threads currently blocked in pthread_cond_wait inside
    // startRead/startWrite so they can observe `running == false` and exit.
    db->shutdown();

    for (size_t i = 0; i < readers.size(); ++i) {
        pthread_join(readers[i], nullptr);
    }
    for (size_t i = 0; i < writers.size(); ++i) {
        pthread_join(writers[i], nullptr);
    }
    readers.clear();
    writers.clear();
    for (auto* a : args) delete a;
    args.clear();

    Logger::instance().log("===== SIMULATION STOPPED =====");
}

// helper: get monotonic seconds
static double nowSec() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return tv.tv_sec + tv.tv_usec / 1e6;
}

// helper: per-thread random
static unsigned int seedFor(int id, char tag) {
    return (unsigned int)(time(nullptr) ^ (id * 2654435761u) ^ (tag << 16));
}

void* ThreadManager::readerEntry(void* arg) {
    ThreadArg* a = (ThreadArg*)arg;
    int id = a->id;
    ThreadManager* mgr = a->mgr;
    StockDatabase* db = mgr->db;

    unsigned int seed = seedFor(id, 'R');

    while (mgr->running) {
        // simulate user "thinking" between reads
        usleep((400 + rand_r(&seed) % 1200) * 1000);
        if (!mgr->running) break;

        double t0 = nowSec();
        db->startRead(id);

        // If shutdown raced with us, just bail (we already incremented
        // activeReaders, so endRead must still be called to balance it).
        if (db->isStopping()) {
            db->endRead(id);
            break;
        }

        double waited = nowSec() - t0;
        Logger::instance().recordReadWait(waited);

        // Read action: pick a stock and "view" it
        int n = db->getStockCount();
        if (n > 0) {
            int idx = rand_r(&seed) % n;
            Stock s = db->readStock(idx);
            char buf[192];
            snprintf(buf, sizeof(buf),
                     "[INVESTOR %d] viewing %s (%s) — price=Rs.%.2f vol=%ld",
                     id, s.symbol.c_str(), s.name.c_str(), s.price, s.volume);
            Logger::instance().log(buf);
        }

        // simulate read duration
        usleep((200 + rand_r(&seed) % 600) * 1000);

        db->endRead(id);
    }
    return nullptr;
}

void* ThreadManager::writerEntry(void* arg) {
    ThreadArg* a = (ThreadArg*)arg;
    int id = a->id;
    ThreadManager* mgr = a->mgr;
    StockDatabase* db = mgr->db;

    unsigned int seed = seedFor(id, 'W');

    while (mgr->running) {
        // writers update less frequently than readers read
        usleep((800 + rand_r(&seed) % 1500) * 1000);
        if (!mgr->running) break;

        double t0 = nowSec();
        db->startWrite(id);

        if (db->isStopping()) {
            db->endWrite(id);
            break;
        }

        double waited = nowSec() - t0;
        Logger::instance().recordWriteWait(waited);

        int n = db->getStockCount();
        if (n > 0) {
            int idx = rand_r(&seed) % n;
            Stock s = db->readStock(idx);
            // jitter price by -3% to +3%
            double pct = (((int)(rand_r(&seed) % 600) - 300) / 100.0); // -3.00 .. +3.00
            double newPrice = s.price * (1.0 + pct / 100.0);
            if (newPrice < 0.01) newPrice = 0.01;
            long volDelta = (rand_r(&seed) % 200000) - 50000;
            long newVol = s.volume + volDelta;
            if (newVol < 0) newVol = 0;

            db->updateStock(idx, newPrice, newVol);

            char buf[192];
            snprintf(buf, sizeof(buf),
                     "[MARKET FEED %d] updated %s: Rs.%.2f -> Rs.%.2f (%.2f%%)",
                     id, s.symbol.c_str(), s.price, newPrice, pct);
            Logger::instance().log(buf);
        }

        // simulate write duration
        usleep((300 + rand_r(&seed) % 500) * 1000);

        db->endWrite(id);
    }
    return nullptr;
}
