#include "Logger.h"
#include <ctime>
#include <cstdio>
#include <iostream>

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

Logger::Logger()
    : sumReadWait(0.0), sumWriteWait(0.0),
      readSamples(0), writeSamples(0),
      reads(0), writes(0)
{
    pthread_mutex_init(&mtx, nullptr);
}

Logger::~Logger() {
    close();
    pthread_mutex_destroy(&mtx);
}

void Logger::init(const std::string& filePath) {
    pthread_mutex_lock(&mtx);
    if (file.is_open()) file.close();
    file.open(filePath, std::ios::out | std::ios::app);
    pthread_mutex_unlock(&mtx);
}

void Logger::log(const std::string& message) {
    pthread_mutex_lock(&mtx);

    time_t now = time(nullptr);
    struct tm* tmInfo = localtime(&now);
    char ts[32];
    strftime(ts, sizeof(ts), "%H:%M:%S", tmInfo);

    std::string line = std::string("[") + ts + "] " + message;

    pending.push(line);
    // Cap memory queue size for the GUI
    while (pending.size() > 500) pending.pop();

    if (file.is_open()) {
        file << line << "\n";
        file.flush();
    }
    pthread_mutex_unlock(&mtx);
}

std::vector<std::string> Logger::drain() {
    std::vector<std::string> out;
    pthread_mutex_lock(&mtx);
    while (!pending.empty()) {
        out.push_back(pending.front());
        pending.pop();
    }
    pthread_mutex_unlock(&mtx);
    return out;
}

void Logger::recordReadWait(double seconds) {
    pthread_mutex_lock(&mtx);
    sumReadWait += seconds;
    readSamples++;
    pthread_mutex_unlock(&mtx);
}

void Logger::recordWriteWait(double seconds) {
    pthread_mutex_lock(&mtx);
    sumWriteWait += seconds;
    writeSamples++;
    pthread_mutex_unlock(&mtx);
}

void Logger::recordRead() {
    pthread_mutex_lock(&mtx);
    reads++;
    pthread_mutex_unlock(&mtx);
}

void Logger::recordWrite() {
    pthread_mutex_lock(&mtx);
    writes++;
    pthread_mutex_unlock(&mtx);
}

double Logger::avgReadWait() {
    pthread_mutex_lock(&mtx);
    double v = (readSamples == 0) ? 0.0 : (sumReadWait / readSamples);
    pthread_mutex_unlock(&mtx);
    return v;
}

double Logger::avgWriteWait() {
    pthread_mutex_lock(&mtx);
    double v = (writeSamples == 0) ? 0.0 : (sumWriteWait / writeSamples);
    pthread_mutex_unlock(&mtx);
    return v;
}

long Logger::totalReads() {
    pthread_mutex_lock(&mtx);
    long v = reads;
    pthread_mutex_unlock(&mtx);
    return v;
}

long Logger::totalWrites() {
    pthread_mutex_lock(&mtx);
    long v = writes;
    pthread_mutex_unlock(&mtx);
    return v;
}

void Logger::close() {
    pthread_mutex_lock(&mtx);
    if (file.is_open()) file.close();
    pthread_mutex_unlock(&mtx);
}
