#pragma once

// =====================================================================
// Паттерн SINGLETON + COMPOSITE (уровни логирования)
// Централизованная потокобезопасная служба журналирования.
// Пишет в консоль и в файл, защищая вывод мьютексом.
// =====================================================================

#include <string>
#include <mutex>
#include <fstream>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>
#include "Singleton.hpp"

namespace core {

enum class LogLevel { Trace = 0, Info, Warn, Error, Fatal };

class Logger : public Singleton<Logger> {
    friend class Singleton<Logger>;
public:
    void init(const std::string& file = "particle_vulkan.log", LogLevel min = LogLevel::Info) {
        std::lock_guard<std::mutex> lock(mtx_);
        minLevel_ = min;
        file_.open(file, std::ios::app);
    }

    void log(LogLevel level, const std::string& msg) {
        if (level < minLevel_) return;
        std::lock_guard<std::mutex> lock(mtx_);
        std::ostringstream oss;
        auto now = std::chrono::system_clock::now();
        auto t = std::chrono::system_clock::to_time_t(now);
        oss << "[" << std::put_time(std::localtime(&t), "%H:%M:%S") << "] "
            << tag(level) << " " << msg;
        std::cout << oss.str() << std::endl;
        if (file_.is_open()) file_ << oss.str() << std::endl;
    }

    void trace(const std::string& m) { log(LogLevel::Trace, m); }
    void info(const std::string& m)  { log(LogLevel::Info, m); }
    void warn(const std::string& m)  { log(LogLevel::Warn, m); }
    void error(const std::string& m) { log(LogLevel::Error, m); }
    void fatal(const std::string& m) { log(LogLevel::Fatal, m); }

private:
    Logger() = default;
    ~Logger() { if (file_.is_open()) file_.close(); }

    static const char* tag(LogLevel l) {
        switch (l) {
            case LogLevel::Trace: return "[TRACE]";
            case LogLevel::Info:  return "[INFO ]";
            case LogLevel::Warn:  return "[WARN ]";
            case LogLevel::Error: return "[ERROR]";
            case LogLevel::Fatal: return "[FATAL]";
        }
        return "[?]";
    }

    std::mutex mtx_;
    std::ofstream file_;
    LogLevel minLevel_ = LogLevel::Info;
};

// Удобный доступ через макрос
#define LOG_INFO(msg)  ::core::Logger::instance().info(msg)
#define LOG_WARN(msg)  ::core::Logger::instance().warn(msg)
#define LOG_ERROR(msg) ::core::Logger::instance().error(msg)

} // namespace core
