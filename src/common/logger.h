#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <share.h>
#include <cstdio>
#include <cstdarg>
#include <string>

namespace km {

class Logger {
public:
    static Logger& Instance() {
        static Logger inst;
        return inst;
    }

    void Init(const std::wstring& logPath) {
        AcquireSRWLockExclusive(&lock_);
        if (file_) {
            fclose(file_);
            file_ = nullptr;
        }
        path_ = logPath;
        file_ = _wfsopen(path_.c_str(), L"wb", _SH_DENYNO);
        if (file_) {
            // Write UTF-8 BOM for clean viewing in Windows editors
            static const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
            fwrite(bom, 1, 3, file_);
            fflush(file_);
        }
        ReleaseSRWLockExclusive(&lock_);
    }

    void Shutdown() {
        AcquireSRWLockExclusive(&lock_);
        if (file_) {
            fflush(file_);
            fclose(file_);
            file_ = nullptr;
        }
        ReleaseSRWLockExclusive(&lock_);
    }

    void Log(const char* level, const char* fmt, ...) {
        SYSTEMTIME st{};
        GetLocalTime(&st);

        char msgBuf[2048];
        va_list args;
        va_start(args, fmt);
        vsnprintf(msgBuf, sizeof(msgBuf), fmt, args);
        va_end(args);

        char lineBuf[2200];
        int len = snprintf(
            lineBuf, sizeof(lineBuf),
            "[%04u-%02u-%02u %02u:%02u:%02u.%03u] [%s] [T:%lu] %s\r\n",
            st.wYear, st.wMonth, st.wDay,
            st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
            level, GetCurrentThreadId(), msgBuf);

        AcquireSRWLockExclusive(&lock_);
        if (file_ && len > 0) {
            fwrite(lineBuf, 1, (size_t)len, file_);
            fflush(file_);
        }
        ReleaseSRWLockExclusive(&lock_);
    }

    const std::wstring& Path() const { return path_; }

private:
    Logger() = default;
    ~Logger() { Shutdown(); }

    SRWLOCK lock_ = SRWLOCK_INIT;
    FILE* file_ = nullptr;
    std::wstring path_;
};

#define KM_LOG_INFO(fmt, ...)  km::Logger::Instance().Log("INFO",  fmt, ##__VA_ARGS__)
#define KM_LOG_WARN(fmt, ...)  km::Logger::Instance().Log("WARN",  fmt, ##__VA_ARGS__)
#define KM_LOG_ERROR(fmt, ...) km::Logger::Instance().Log("ERROR", fmt, ##__VA_ARGS__)

inline std::wstring GetModuleDirectory(HMODULE hMod) {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD n = GetModuleFileNameW(hMod, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    std::wstring s(buf, n);
    size_t pos = s.find_last_of(L"\\/");
    if (pos != std::wstring::npos) s.resize(pos);
    return s;
}

inline std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return {};
    std::string out(need, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), out.data(), need, nullptr, nullptr);
    return out;
}

inline std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (need <= 0) return {};
    std::wstring out(need, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), need);
    return out;
}

} // namespace km
