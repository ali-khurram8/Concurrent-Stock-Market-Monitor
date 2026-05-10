#ifndef STOCK_DATABASE_H
#define STOCK_DATABASE_H

#include <string>
#include <vector>
#include <pthread.h>
#include <atomic>
#include <ctime>

// Represents a single stock in the market
struct Stock {
    std::string symbol;     // e.g. "AAPL"
    std::string name;       // e.g. "Apple Inc."
    double price;           // current price
    double prevPrice;       // previous price (for trend)
    long volume;            // trading volume
    time_t lastUpdated;     // timestamp of last update
};

// Synchronization mode
enum SyncMode {
    READER_PRIORITY = 0,
    WRITER_PRIORITY = 1,
    FAIR_MODE       = 2
};

// Shared stock database with reader-writer synchronization.
//
// Design notes:
//   All synchronization state is protected by a SINGLE mutex `mtx`.
//   Two condition variables (`canRead`, `canWrite`) are used to block
//   threads when they cannot proceed. This is the standard textbook
//   "monitor" implementation of the Reader-Writer problem and avoids
//   the cross-mutex unlock bug that can occur when one thread locks
//   a mutex and a different thread later tries to release it.
//
//   Fairness is implemented by tracking arrival order via a ticket
//   counter rather than via a separate ticket mutex.
class StockDatabase {
public:
    StockDatabase();
    ~StockDatabase();

    // Initialize with a default set of stocks
    void initialize();

    // Reader operations
    void startRead(int readerId);
    Stock readStock(int index);
    int  getStockCount();
    std::vector<Stock> snapshot();   // caller must already hold a read lock
    void endRead(int readerId);

    // Lightweight snapshot for GUI/monitoring use only — does NOT
    // participate in the reader-writer protocol. Briefly takes the
    // internal mutex, copies the vector, and returns. This prevents
    // the GUI thread from being blocked by a long line of writers
    // and freezing the application.
    std::vector<Stock> quickSnapshot();

    // Writer operations
    void startWrite(int writerId);
    void updateStock(int index, double newPrice, long newVolume);
    void endWrite(int writerId);

    // Mode control
    void setMode(SyncMode m);
    SyncMode getMode();

    // Wakes up everyone — used during shutdown so blocked threads
    // can observe the running flag and exit cleanly.
    void shutdown();
    bool isStopping();

    // Stats / monitoring (thread-safe)
    int  getActiveReaders();
    int  getActiveWriters();
    int  getWaitingReaders();
    int  getWaitingWriters();

private:
    std::vector<Stock> stocks;

    pthread_mutex_t mtx;        // single mutex protects ALL state below
    pthread_cond_t  canRead;    // signaled when readers may proceed
    pthread_cond_t  canWrite;   // signaled when a writer may proceed

    int activeReaders;
    int activeWriters;
    int waitingReaders;
    int waitingWriters;

    // Fair-mode ticketing
    unsigned long nextTicket;
    unsigned long servingTicket;

    SyncMode mode;
    std::atomic<bool> stopping;
};

#endif
