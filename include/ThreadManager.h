#ifndef THREAD_MANAGER_H
#define THREAD_MANAGER_H

#include "StockDatabase.h"
#include <pthread.h>
#include <vector>
#include <atomic>

// ThreadManager spawns reader (investor) and writer (market data feed)
// threads and manages their lifecycle. Threads loop until 'running' is
// set to false.
class ThreadManager {
public:
    ThreadManager(StockDatabase* db);
    ~ThreadManager();

    // Spawn `numReaders` readers and `numWriters` writers.
    void start(int numReaders, int numWriters);

    // Signal all threads to stop and join them.
    void stop();

    bool isRunning() const { return running; }

    int  readerCount() const { return numReaders; }
    int  writerCount() const { return numWriters; }

private:
    static void* readerEntry(void* arg);
    static void* writerEntry(void* arg);

    struct ThreadArg {
        int id;
        ThreadManager* mgr;
    };

    StockDatabase* db;
    std::vector<pthread_t> readers;
    std::vector<pthread_t> writers;
    std::vector<ThreadArg*> args;

    int numReaders;
    int numWriters;
    std::atomic<bool> running;
};

#endif
