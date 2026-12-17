#include "pch.h"
#include "sti_session.h"

namespace sti
{

Session& Session::Instance()
{
    static Session s;
    return s;
}

Session::~Session()
{
    StopPolling();
    m_serial.Close();
}

bool Session::Open(const std::wstring& portName)
{
    if (!m_serial.Open(portName)) return false;

    m_serial.onLine = [this](const std::wstring& line)
    {
        if (HandleLine(line)) { }
        if (onLine) onLine(line);
        if (onStatusUpdate) onStatusUpdate();
    };

    // Initial low-frequency queries.
    SendInitQueries();
    m_initStep = 0;

    // Begin polling.
    StartPolling();
    return true;
}

void Session::Close()
{
    StopPolling();
    m_serial.Close();
}

void Session::StopPolling()
{
    m_pollStop = true;
    if (m_pollThread.joinable())
    {
        m_pollThread.join();
    }
}

void Session::Send(const std::wstring& msg)
{
    if (!m_serial.IsOpen()) return;
    std::lock_guard<std::mutex> lk(m_qLock);
    if (IsWrite(msg)) m_writeQ.push_back(msg);
    else m_queryQ.push_back(msg);
}

void Session::SendNow(const std::wstring& msg)
{
    if (!m_serial.IsOpen()) return;
    m_serial.Send(msg);
    if (onTx) onTx(msg);
}

bool Session::IsWrite(const std::wstring& msg)
{
    return msg.find(L"OP=""ST""") != std::wstring::npos;
}

bool Session::HandleLine(const std::wstring& line)
{
    return DecodeTag(line, m_status);
}

void Session::SendInitQueries()
{
    Send(BuildGet(kTagPwm, kLocSetPt));
    Send(BuildGet(kTagPower, kLocCoeff));
    Send(BuildGet(kTagTime, kLocRun));
    Send(BuildGet(kTagPower, kLocLimitU));
    Send(BuildGet(kTagPower, kLocLimitL));
    Send(BuildGet(kTagTemp, kLocCoeff));
    Send(BuildGet(kTagRelay, kLocBound));
    Send(BuildGet(kTagTime, kLocAcc));
    Send(BuildGet(kTagFault, 20557));
    Send(BuildGet(kTagPwm, kLocBound));
    Send(BuildGet(kTagPwm, kLocCoeff));
}

void Session::SendPollQuery(int step)
{
    // Setpoints (PW SP, TP SP, PW BN, MD BN) are NOT polled: they are the
    // editable NumberBox values and are only read back after a Set.
    const int n = 11;
    int s = ((step % n) + n) % n;
    switch (s)
    {
    case 0: SendNow(GetState()); break;
    case 1: SendNow(GetTempMeas()); break;
    case 2: SendNow(GetPowerMeas()); break;
    case 3: SendNow(GetPwmMeas()); break;
    case 4: SendNow(BuildGet(kTagFault, kLocStatus)); break;
    case 5: SendNow(BuildGet(kTagRelay, kLocMeas)); break;
    case 6: SendNow(BuildGet(kTagLed, kLocStatus)); break;
    case 7: SendNow(BuildGet(kTagRelay, kLocStatus)); break;
    case 8: SendNow(BuildGet(kTagPower, kLocStatus)); break;
    case 9: SendNow(BuildGet(kTagTemp, kLocStatus)); break;
    case 10: SendNow(BuildGet(kTagPwm, kLocStatus)); break;
    }

    // Low-frequency queries (one per round, rotating).
    static const int lowN = 24;
    int l = ((step / n) % lowN + lowN) % lowN;
    switch (l)
    {
    case 0: SendNow(BuildGet(kTagTemp, kLocBound)); break;
    case 1: SendNow(BuildGet(kTagRelay, kLocBound)); break;
    case 2: SendNow(BuildGet(kTagPower, kLocLimitU)); break;
    case 3: SendNow(BuildGet(kTagPower, kLocLimitL)); break;
    case 4: SendNow(BuildGet(kTagTemp, kLocCoeff)); break;
    case 5: SendNow(BuildGet(kTagPower, kLocCoeff)); break;
    case 6: SendNow(BuildGet(kTagTime, kLocRun)); break;
    case 7: SendNow(BuildGet(kTagTime, kLocAcc)); break;
    case 8: SendNow(BuildGet(kTagFault, 20557)); break;
    case 9: SendNow(BuildGet(kTagFault, 20558)); break;    // Pm last
    case 10: SendNow(BuildGet(kTagFault, 21591)); break;   // Tcsw first
    case 11: SendNow(BuildGet(kTagFault, 21592)); break;   // Tcsw last
    case 12: SendNow(BuildGet(kTagFault, 21586)); break;   // Trej first
    case 13: SendNow(BuildGet(kTagFault, 21587)); break;   // Trej last
    case 14: SendNow(BuildGet(kTagFault, 21582)); break;   // Tcsn first
    case 15: SendNow(BuildGet(kTagFault, 21583)); break;   // Tcsn last
    case 16: SendNow(BuildGet(kTagFault, 18764)); break;   // Ilna first
    case 17: SendNow(BuildGet(kTagFault, 18765)); break;   // Ilna last
    case 18: SendNow(BuildGet(kTagFault, 22089)); break;   // Vin first
    case 19: SendNow(BuildGet(kTagFault, 22090)); break;   // Vin last
    case 20: SendNow(BuildGet(kTagFault, 17492)); break;   // Duty first
    case 21: SendNow(BuildGet(kTagFault, 17491)); break;   // Duty last
    case 22: SendNow(BuildGet(kTagPwm, kLocCoeff)); break;     // MD CF (freq coeffs)
    case 23: SendNow(BuildGet(kTagPower, kLocTable)); break;   // PW CT (cooldown table)
    }
}
void Session::StartPolling()
{
    if (m_pollThread.joinable()) return;
    m_pollStop = false;
    m_pollThread = std::thread(&Session::PollThread, this);
}

void Session::PollThread()
{
    while (!m_pollStop && m_serial.IsOpen())
    {
        bool held = false;
        {
            std::lock_guard<std::mutex> lk(m_holdLock);
            held = m_hardHold || (std::chrono::steady_clock::now() < m_holdUntil);
        }
        if (held)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // 1) Writes first.
        std::wstring writeMsg;
        {
            std::lock_guard<std::mutex> lk(m_qLock);
            if (!m_writeQ.empty())
            {
                writeMsg = m_writeQ.front();
                m_writeQ.pop_front();
            }
        }
        if (!writeMsg.empty())
        {
            SendNow(writeMsg);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // 2) Queued queries, then the round-robin poller, one per tick.
        std::wstring queryMsg;
        {
            std::lock_guard<std::mutex> lk(m_qLock);
            if (!m_queryQ.empty())
            {
                queryMsg = m_queryQ.front();
                m_queryQ.pop_front();
            }
        }
        if (!queryMsg.empty())
        {
            SendNow(queryMsg);
        }
        else
        {
            std::lock_guard<std::mutex> lk(m_pollLock);
            SendPollQuery(m_pollStep++);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}
void Session::HoldPolling(int ms)
{
    std::lock_guard<std::mutex> lk(m_holdLock);
    m_holdUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    if (ms > 0) m_hardHold = true;   // ReleasePolling() is required to resume
}

void Session::ReleasePolling()
{
    std::lock_guard<std::mutex> lk(m_holdLock);
    m_hardHold = false;
    m_holdUntil = std::chrono::steady_clock::now();
}

void Session::Tick()
{
}

} // namespace sti
