#pragma once

#include <windows.h>
#include <string>
#include <functional>
#include <thread>
#include <atomic>
#include <mutex>

namespace sti
{

// Simple blocking-serial wrapper: 19200 8N1, no flow control, CRLF framing.
class SerialPort
{
public:
    SerialPort() = default;
    ~SerialPort();

    bool Open(const std::wstring& portName);
    void Close();
    bool IsOpen() const { return m_handle != INVALID_HANDLE_VALUE; }

    bool Send(const std::wstring& line);

    // Called on the reader thread.
    std::function<void(const std::wstring&)> onLine;

    static std::vector<std::wstring> GetPorts();

private:
    void ReaderThread();

    HANDLE m_handle = INVALID_HANDLE_VALUE;
    std::thread m_thread;
    std::atomic<bool> m_stop{ false };
    std::mutex m_txLock;
};

} // namespace sti
