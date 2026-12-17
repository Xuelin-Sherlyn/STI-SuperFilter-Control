#include "pch.h"
#include "sti_serial.h"

namespace sti
{

SerialPort::~SerialPort()
{
    Close();
}

std::vector<std::wstring> SerialPort::GetPorts()
{
    std::vector<std::wstring> ports;
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"HARDWARE\\DEVICEMAP\\SERIALCOMM",
                      0, KEY_READ, &key) != ERROR_SUCCESS)
    {
        return ports;
    }

    for (DWORD i = 0;; ++i)
    {
        wchar_t name[256];
        DWORD nameLen = 256;
        DWORD type = 0;
        wchar_t value[256];
        DWORD valueLen = sizeof(value);
        DWORD err = RegEnumValueW(key, i, name, &nameLen, nullptr, &type,
                                  (LPBYTE)value, &valueLen);
        if (err == ERROR_NO_MORE_ITEMS) break;
        if (err != ERROR_SUCCESS) continue;
        if (type == REG_SZ)
        {
            ports.push_back(value);
        }
    }
    RegCloseKey(key);
    return ports;
}

bool SerialPort::Open(const std::wstring& portName)
{
    Close();

    std::wstring path = L"\\\\.\\" + portName;
    m_handle = CreateFileW(path.c_str(),
                           GENERIC_READ | GENERIC_WRITE,
                           0,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (m_handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(m_handle, &dcb))
    {
        Close();
        return false;
    }
    dcb.BaudRate = CBR_19200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;

    if (!SetCommState(m_handle, &dcb))
    {
        Close();
        return false;
    }

    COMMTIMEOUTS timeouts{};
    timeouts.ReadIntervalTimeout = 20;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 0;
    timeouts.WriteTotalTimeoutConstant = 500;
    SetCommTimeouts(m_handle, &timeouts);

    m_stop = false;
    m_thread = std::thread(&SerialPort::ReaderThread, this);
    return true;
}

void SerialPort::Close()
{
    m_stop = true;
    if (m_thread.joinable())
    {
        m_thread.join();
    }
    if (m_handle != INVALID_HANDLE_VALUE)
    {
        CloseHandle(m_handle);
        m_handle = INVALID_HANDLE_VALUE;
    }
}

bool SerialPort::Send(const std::wstring& line)
{
    if (m_handle == INVALID_HANDLE_VALUE) return false;

    std::wstring payload = line + L"\r\n";
    std::vector<char> bytes(payload.size());
    for (size_t i = 0; i < payload.size(); ++i)
    {
        bytes[i] = (char)payload[i];
    }

    std::lock_guard<std::mutex> lock(m_txLock);
    DWORD written = 0;
    return WriteFile(m_handle, bytes.data(), (DWORD)bytes.size(), &written, nullptr)
           && written == bytes.size();
}

void SerialPort::ReaderThread()
{
    std::wstring acc;
    char buf[256];

    while (!m_stop)
    {
        DWORD got = 0;
        if (!ReadFile(m_handle, buf, sizeof(buf), &got, nullptr) || got == 0)
        {
            Sleep(5);
            continue;
        }

        for (DWORD i = 0; i < got; ++i)
        {
            wchar_t c = (wchar_t)(unsigned char)buf[i];
            if (c == L'\r' || c == L'\n')
            {
                if (acc.empty()) continue;
                if (onLine)
                {
                    onLine(acc);
                }
                acc.clear();
            }
            else if (acc.size() < 512)
            {
                acc.push_back(c);
            }
        }
    }
}

} // namespace sti
