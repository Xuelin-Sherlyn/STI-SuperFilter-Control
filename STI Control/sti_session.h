#pragma once

#include "sti_protocol.h"
#include "sti_serial.h"

#include <string>
#include <deque>
#include <atomic>
#include <functional>
#include <chrono>
#include <mutex>

namespace sti
{

// Owns the serial port, the latest device status and the polling timers.
// Independent of any window/page lifetime, so pages can come and go.
class Session
{
public:
    static Session& Instance();

    bool Open(const std::wstring& portName);
    void Close();
    bool IsOpen() const { return m_serial.IsOpen(); }

    // Sends a frame on the open port (no-op when closed).
    void Send(const std::wstring& msg);

    // Marked true whenever Send() or a received frame happens.
    void Tick();

    // Pause polling for a while (used while a write command is in flight).
    void HoldPolling(int ms);
    // Resume polling immediately (clears a hold or a wait).
    void ReleasePolling();

    const Status& GetStatus() const { return m_status; }
    Status& StatusRef() { return m_status; }

    // Reader-thread line callback (forwarded to UI via the owner).
    std::function<void(const std::wstring&)> onLine;

    // TX log hook (so the page can append to its log box).
    std::function<void(const std::wstring&)> onTx;

    // Called from the polling tick; the page can wire a DispatcherQueueTimer
    // to call Tick(). For the store app we poll from a standalone thread.
    void StartPolling();
    void StopPolling();

    // Handle a received line: parse into m_status, fire onStatusUpdate.
    bool HandleLine(const std::wstring& line);
    std::function<void()> onStatusUpdate;

private:
    Session() = default;
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    void PollThread();
    void SendInitQueries();
    void SendPollQuery(int step);

    SerialPort m_serial;
    Status m_status;

    // All outgoing traffic goes through one sender thread:
    // writes (OP=ST) are queued separately and sent with priority.
    std::deque<std::wstring> m_writeQ;
    std::deque<std::wstring> m_queryQ;
    std::mutex m_qLock;
    static bool IsWrite(const std::wstring& msg);
    void SendNow(const std::wstring& msg);

    std::thread m_pollThread;
    std::mutex m_holdLock;
    std::chrono::steady_clock::time_point m_holdUntil{ std::chrono::steady_clock::now() };
    bool m_hardHold = false;
    std::atomic<bool> m_pollStop{ false };
    std::mutex m_pollLock;
    int m_pollStep = 0;
    int m_initStep = 0;
};

} // namespace sti
