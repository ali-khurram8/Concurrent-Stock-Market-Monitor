#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <queue>
#include <pthread.h>
#include <fstream>

// Thread-safe logger that writes to a file AND keeps a rolling
// in-memory queue that the GUI reads to update its log panel.
class Logger {
public:
    static Logger& instance();

    void init(const std::string& filePath);
    void log(const std::string& message);

    // GUI calls this periodically and drains queued lines.
    std::vector<std::string> drain();

    // Performance stat helpers
    void recordReadWait(double seconds);
    void recordWriteWait(double seconds);
    void recordRead();
    void recordWrite();

    double avgReadWait();
    double avgWriteWait();
    long   totalReads();
    long   totalWrites();

    void close();

private:
    Logger();
    ~Logger();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    pthread_mutex_t mtx;
    std::queue<std::string> pending;
    std::ofstream file;

    // stats
    double sumReadWait;
    double sumWriteWait;
    long   readSamples;
    long   writeSamples;
    long   reads;
    long   writes;
};

#endif
