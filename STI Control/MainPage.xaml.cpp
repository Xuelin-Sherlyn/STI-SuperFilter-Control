#include "pch.h"
#include "MainPage.xaml.h"
#include "ManufacturingPage.xaml.h"
#include "MainWindow.xaml.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include "sti_protocol.h"
#include "sti_session.h"
#include <shlobj.h>
#include <fstream>
#include <string>

#if __has_include("MainPage.g.cpp")
#include "MainPage.g.cpp"
#endif

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Windowing;
using namespace Microsoft::UI::Xaml::Controls;

namespace winrt::STI_Control::implementation
{
    static sti::Session& Sess() { return sti::Session::Instance(); }

    MainPage::MainPage()
    {
        InitializeComponent();

        // Populate state combo.
        {
            auto items = StateCombo().Items();
            for (int i = 0; i < 5; ++i) items.Append(winrt::box_value(winrt::hstring(sti::kStateNames[i])));
            StateCombo().SelectedIndex(0);
        }

        // Populate the port list.
        auto ports = sti::SerialPort::GetPorts();
        auto items = PortCombo().Items();
        for (auto const& p : ports)
        {
            items.Append(winrt::box_value(winrt::hstring(p)));
        }
        if (!ports.empty())
        {
            PortCombo().SelectedIndex(0);
        }

        LoadConfig();

        // The session is independent of the window; wire its callbacks once.
        auto& sess = Sess();
        auto weak = get_weak();
        sess.onLine = [weak](const std::wstring& line)
        {
            // Reader thread -> UI thread.
            if (auto self = weak.get())
            {
                self->DispatcherQueue().TryEnqueue([weak, line]()
                {
                    if (auto self = weak.get())
                    {
                        self->OnLineReceived(line);
                    }
                });
            }
        };
        sess.onTx = [weak](const std::wstring& msg)
        {
            if (auto self = weak.get())
            {
                self->DispatcherQueue().TryEnqueue([weak, msg]()
                {
                    if (auto self = weak.get())
                    {
                        self->Log(L"TX", msg);
                    }
                });
            }
        };

        // UI refresh timer is started from Loaded: at construction time the
        // page is not in the visual tree yet and DispatcherQueue() can be null.
        Loaded([this](IInspectable const&, RoutedEventArgs const&)
        {
            if (!m_timer) StartPolling();
        });
    }

    void MainPage::OnPortComboOpened(IInspectable const&, IInspectable const&)
    {
        // Re-scan the available COM ports every time the dropdown opens so
        // hot-plugged adapters show up without restarting.
        auto ports = sti::SerialPort::GetPorts();
        auto cur = PortCombo().SelectedItem();
        std::wstring current;
        if (cur) current = cur.as<winrt::hstring>().c_str();

        auto items = PortCombo().Items();
        items.Clear();
        for (auto const& p : ports)
        {
            items.Append(winrt::box_value(winrt::hstring(p)));
        }
        if (!current.empty())
        {
            for (uint32_t i = 0; i < items.Size(); ++i)
            {
                if (items.GetAt(i).as<winrt::hstring>() == winrt::hstring(current))
                {
                    PortCombo().SelectedIndex((int32_t)i);
                    return;
                }
            }
        }
        if (!ports.empty()) PortCombo().SelectedIndex(0);
    }

    std::wstring MainPage::ConfigPath()
    {
        wchar_t* base = nullptr;
        SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base);
        std::wstring dir = base;
        CoTaskMemFree(base);
        dir += L"\\StiControl";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir + L"\\config.json";
    }

    void MainPage::LoadConfig()
    {
        std::ifstream in(ConfigPath().c_str());
        m_loadingConfig = true;
        if (!in) return;
        std::string line;
        while (std::getline(in, line))
        {
            auto p = line.find(':');
            if (p == std::string::npos) continue;
            std::string key = line.substr(0, p);
            std::string val = line.substr(p + 1);
            auto trim = [](std::string s) {
                size_t a = s.find_first_not_of(" \t\"");
                if (a == std::string::npos) return std::string();
                size_t b = s.find_last_not_of(" \t\",");
                return s.substr(a, b - a + 1);
            };
            val = trim(val);
            if (key.find("port") != std::string::npos)
            {
                auto items = PortCombo().Items();
                for (uint32_t i = 0; i < items.Size(); ++i)
                    if (items.GetAt(i).as<winrt::hstring>() == winrt::to_hstring(val))
                    {
                        PortCombo().SelectedIndex((int32_t)i);
                        break;
                    }
            }
            else if (key.find("temp_k") != std::string::npos) TempBox().Value(std::round(atof(val.c_str()) * 10.0) / 10.0);
            else if (key.find("power_w") != std::string::npos) PowerBox().Value(std::round(atof(val.c_str()) * 10.0) / 10.0);
            else if (key.find("freq_hz") != std::string::npos) FreqBox().Value(std::round(atof(val.c_str()) * 10.0) / 10.0);
            else if (key.find("mode") != std::string::npos)
            {
                bool manual = (val == "manual");
                ModeManualRadio().IsChecked(manual);
                ModeAutoRadio().IsChecked(!manual);
                // Remember the configured mode so the first poll from the
                // device does not immediately overwrite the restored choice.
                m_lastMode = manual ? 1 : 0;
            }
            else if (key.find("autofreq") != std::string::npos)
            {
                AutoFreqBox().IsChecked(val == "true");
            }
        }
        m_loadingConfig = false;
    }

    void MainPage::SaveConfig()
    {
        std::ofstream out(ConfigPath());
        if (!out) return;
        std::string port;
        std::wstring portW;
        if (auto sel = PortCombo().SelectedItem()) portW = sel.as<winrt::hstring>().c_str();
        for (wchar_t ch : portW) port.push_back((char)ch);
        out << "{\n";
        out << "  \"port\": \"" << port << "\",\n";
        out << "  \"temp_k\": " << std::round((double)TempBox().Value() * 10.0) / 10.0 << ",\n";
        out << "  \"power_w\": " << std::round((double)PowerBox().Value() * 10.0) / 10.0 << ",\n";
        out << "  \"freq_hz\": " << std::round((double)FreqBox().Value() * 10.0) / 10.0 << ",\n";
        out << "  \"mode\": \"" << (ModeManualRadio().IsChecked().GetBoolean() ? "manual" : "auto") << "\",\n";
        out << "  \"autofreq\": " << (AutoFreqBox().IsChecked().GetBoolean() ? "true" : "false") << "\n";
        out << "}\n";
    }

    void MainPage::OnManufacturingClick(IInspectable const&, RoutedEventArgs const&)
{
    // Password gate, matching the original STI application's "TACIT" password.
    ContentDialog dlg;
    dlg.XamlRoot(this->XamlRoot());
    dlg.Title(winrt::box_value(L"Manufacturing View"));
    dlg.Content(winrt::box_value(L"Enter the password for this unit."));
    TextBox pw;
    pw.PlaceholderText(L"Password");
    dlg.Content(pw);
    dlg.PrimaryButtonText(L"OK");
    dlg.CloseButtonText(L"Cancel");
    dlg.DefaultButton(ContentDialogButton::Primary);

    auto weak = get_weak();
    dlg.PrimaryButtonClick([weak, pw](ContentDialog const&, ContentDialogButtonClickEventArgs const&) mutable
    {
        auto self = weak.get();
        if (!self) return;
        if (pw.Text() != L"TACIT")
        {
            self->AppendLog(L"Manufacturing: wrong password");
            return;
        }
        winrt::STI_Control::implementation::MainWindow::ShowManufacturingPageStatic();
    });
    dlg.ShowAsync();
}
void MainPage::OnOpenClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (Sess().IsOpen())
        {
            Sess().Close();
            if (m_timer) m_timer.Stop();
            OpenButton().Content(winrt::box_value(L"Open"));
            ConnStatus().Text(L"closed");
            ConnStatus().Foreground(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(winrt::Windows::UI::Color{ 0xFF, 0x80, 0x80, 0x80 }));
            return;
        }

        auto sel = PortCombo().SelectedItem();
        if (!sel) return;
        std::wstring port = sel.as<winrt::hstring>().c_str();

        if (!Sess().Open(port))
        {
            AppendLog(L"open failed");
            return;
        }

        OpenButton().Content(winrt::box_value(L"Close"));
        std::wstring statusText = L"open " + port + L" @ 19200";
        ConnStatus().Text(winrt::hstring(statusText));
        ConnStatus().Foreground(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(winrt::Windows::UI::Color{ 0xFF, 0x20, 0x80, 0x20 }));
        Send(sti::GetState());
        Send(sti::BuildGet(sti::kTagPower, sti::kLocBound));
        Send(sti::BuildGet(sti::kTagTemp, sti::kLocBound));
        Send(sti::BuildGet(sti::kTagSystem, sti::kLocProg));
        StartPolling();
    }

    void MainPage::StopPolling()
    {
        if (m_timer)
        {
            m_timer.Stop();
            m_timer = nullptr;
        }
    }

    void MainPage::StartPolling()
    {
        // UI refresh timer: data comes from the shared Session (which polls
        // on its own background thread), so this only redraws the page.
        if (m_timer) return;
        auto dq = DispatcherQueue();
        if (!dq) return;
        m_timer = dq.CreateTimer();
        m_timer.Interval(std::chrono::milliseconds(50));
        m_timer.Tick([this](winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer const&,
                            winrt::Windows::Foundation::IInspectable const&)
        {
            RefreshUi();
        });
        m_timer.Start();
    }

    void MainPage::Send(const std::wstring& msg)
    {
        Sess().Send(msg);
        Log(L"TX", msg);
    }

    void MainPage::OnSetTempClick(IInspectable const&, RoutedEventArgs const&)
    {
        Send(sti::SetTemperature((float)TempBox().Value()));
    }

    void MainPage::OnAutoFreqChanged(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_loadingConfig) return;
        bool on = AutoFreqBox().IsChecked().GetBoolean();
        if (on == m_lastAutoFreq) return;
        m_lastAutoFreq = on;
        Send(sti::SetAutoFreq(on));
    }

    void MainPage::OnSetPowerClick(IInspectable const&, RoutedEventArgs const&)
    {
        Send(sti::SetPower((float)PowerBox().Value()));
    }

    void MainPage::OnStartClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (ModeManualRadio().IsChecked().GetBoolean())
        {
            // Manual start: enter Initial in Manual mode, then push the frequency
            // setpoint and power setpoint; the firmware starts the loop once both
            // are present (it will not auto-adjust the frequency in Manual).
            Send(sti::SetState(sti::Mode::Manual, sti::State::Initial));
            Sleep(250);

            float freq = (float)FreqBox().Value();
            uint16_t period = sti::PeriodToAdc(freq, Sess().StatusRef().fdsp_hz > 0 ? Sess().StatusRef().fdsp_hz : sti::kFdspNominal);
            int16_t fd[2] = { (int16_t)period, (int16_t)period };
            Send(sti::BuildSet(sti::kTagPwm, sti::kLocSetPt, fd, 2));
            Sleep(150);

            float pw = (float)PowerBox().Value();
            if (pw > 0.0f)
            {
                Send(sti::SetPower(pw));
                Sleep(150);
            }

            Send(sti::SetTemperature((float)TempBox().Value()));
            return;
        }
        // Auto path: start in Manual + Initial (the firmware only accepts the
        // transition to Initial in Manual), push the setpoints, then switch to
        // Auto which lets the firmware run its own cool-down sequence.
        Send(sti::SetState(sti::Mode::Manual, sti::State::Initial));
        Sleep(250);
        {
            float freq = (float)FreqBox().Value();
            uint16_t period = sti::PeriodToAdc(freq, Sess().StatusRef().fdsp_hz > 0 ? Sess().StatusRef().fdsp_hz : sti::kFdspNominal);
            int16_t fd[2] = { (int16_t)period, (int16_t)period };
            Send(sti::BuildSet(sti::kTagPwm, sti::kLocSetPt, fd, 2));
        }
        Sleep(150);
        float pw = (float)PowerBox().Value();
        if (pw > 0.0f)
        {
            Send(sti::SetPower(pw));
            Sleep(150);
        }
        Send(sti::SetTemperature((float)TempBox().Value()));
        Sleep(200);
        Send(sti::SetState(sti::Mode::Auto, sti::State::Initial));
    }

    void MainPage::OnStopClick(IInspectable const&, RoutedEventArgs const&)
    {
        Send(sti::SetPower(0.0f));
        Send(sti::SetState(sti::Mode::Manual, sti::State::Shutdown));
    }

    void MainPage::OnClearClick(IInspectable const&, RoutedEventArgs const&)
    {
        LogBox().Text(L"");
    }

    void MainPage::OnModeAutoChecked(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_loadingConfig) return;
        if (m_suppressModeSync) return;
        // Only switch the mode. Never turn an idle unit (Initial/Shutdown)
        // into something the firmware would start on its own.
        auto st = Sess().StatusRef().state;
        if (st == sti::State::Initial || st == sti::State::Shutdown) st = sti::State::Shutdown;
        auto d = std::array<int16_t, 2>{ (int16_t)sti::Mode::Auto, (int16_t)st };
        Send(sti::BuildSet(sti::kTagTemp, sti::kLocState, d.data(), 2));
    }

    void MainPage::OnModeManualChecked(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_loadingConfig) return;
        if (m_suppressModeSync) return;
        auto st = Sess().StatusRef().state;
        if (st == sti::State::Initial || st == sti::State::Shutdown) st = sti::State::Shutdown;
        auto d = std::array<int16_t, 2>{ (int16_t)sti::Mode::Manual, (int16_t)st };
        Send(sti::BuildSet(sti::kTagTemp, sti::kLocState, d.data(), 2));
    }

    void MainPage::OnClearFaultsClick(IInspectable const&, RoutedEventArgs const&)
    {
        // v2 has 7 fault rows (Pm..Duty): 1 = clear.
        int16_t d[7] = { 1, 1, 1, 1, 1, 1, 1 };
        Send(sti::BuildClearData(sti::kTagFault, sti::kLocStatus, d, 7));
    }

    void MainPage::OnApplyStateClick(IInspectable const&, RoutedEventArgs const&)
    {
        int idx = StateCombo().SelectedIndex();
        if (idx < 0 || idx > 4) return;
        auto d = std::array<int16_t, 2>{ (int16_t)sti::Mode::Manual, (int16_t)idx };
        Send(sti::BuildSet(sti::kTagTemp, sti::kLocState, d.data(), 2));
    }

    void MainPage::OnSetRelayClick(IInspectable const&, RoutedEventArgs const&)
    {
        // Relay payload is 4 shorts: [0] is unused, the three relays occupy [1..3].
        int16_t d[4];
        d[0] = 0;
        d[1] = Relay1Box().IsChecked().GetBoolean() ? 1 : 0;
        d[2] = Relay2Box().IsChecked().GetBoolean() ? 1 : 0;
        d[3] = Relay3Box().IsChecked().GetBoolean() ? 1 : 0;
        Send(sti::BuildSet(sti::kTagRelay, sti::kLocStatus, d, 4));
    }

    void MainPage::OnSetLedClick(IInspectable const&, RoutedEventArgs const&)
    {
        int16_t d[2];
        d[0] = Led1Box().IsChecked().GetBoolean() ? 1 : 0;
        d[1] = Led2Box().IsChecked().GetBoolean() ? 1 : 0;
        Send(sti::BuildSet(sti::kTagLed, sti::kLocStatus, d, 2));
    }

    void MainPage::OnSetCdPowerClick(IInspectable const&, RoutedEventArgs const&)
    {
        float w = (float)CdPowerBox().Value();
        int16_t d[5] = { 0, 0, 0, 0, (int16_t)w };
        Send(sti::BuildSet(sti::kTagPower, sti::kLocTable, d, 5));
    }

    void MainPage::OnSetFreqClick(IInspectable const&, RoutedEventArgs const&)
    {
        float f = (float)FreqBox().Value();
        uint16_t period = sti::PeriodToAdc(f, Sess().StatusRef().fdsp_hz > 0 ? Sess().StatusRef().fdsp_hz : sti::kFdspNominal);
        int16_t d[2] = { (int16_t)period, (int16_t)period };
        Send(sti::BuildSet(sti::kTagPwm, sti::kLocSetPt, d, 2));
    }

    void MainPage::OnLineReceived(const std::wstring& line)
    {
        Log(L"RX", line);
        RefreshUi();
    }

    void MainPage::RefreshUi()
    {
        if (!Sess().IsOpen()) return;
        wchar_t buf[128];

        swprintf_s(buf, L"%.2f K", Sess().StatusRef().tcsn_k);
        ColdText().Text(buf);

        swprintf_s(buf, L"%.2f K", Sess().StatusRef().tcsw_k);
        WideText().Text(buf);

        swprintf_s(buf, L"%.1f W", Sess().StatusRef().pm_w);
        PowerText().Text(buf);

        swprintf_s(buf, L"%.1f W", Sess().StatusRef().ps_w);
        PowerSetText().Text(buf);

        int st = (int)Sess().StatusRef().state;
        if (st < 0 || st > 4) st = 4;
        StateText().Text(sti::kStateNames[st]);

        int md = (int)Sess().StatusRef().mode;
        if (md < 0 || md > 1) md = 0;
        ModeText().Text(sti::kModeNames[md]);

        swprintf_s(buf, L"%.2f Vrms / %.1f Vdc", Sess().StatusRef().vm_vrms, Sess().StatusRef().vin_vdc);
        VoltText().Text(buf);

        swprintf_s(buf, L"%.2f Arms", Sess().StatusRef().im_arms);
        AmpText().Text(buf);

        if (Sess().StatusRef().freq_hz > 0.0f)
        {
            swprintf_s(buf, L"%.2f Hz", Sess().StatusRef().freq_hz);
            FreqText().Text(buf);
        }
        else
        {
            FreqText().Text(L"-");
        }

        swprintf_s(buf, L"%.1f \u00B0C", Sess().StatusRef().trej_c);
        RejText().Text(buf);

        swprintf_s(buf, L"%.1f \u00B0C", Sess().StatusRef().tamb_c);
        TambText().Text(buf);

        {
            static const wchar_t* const kFaultNames[] = { L"Pm", L"Tcsw", L"Trej", L"Tcsn", L"Ilna", L"Vin", L"Duty" };
            static const int kFaultRow[] = { 2, -1, 4, 5, 1, 6, 3, 0 };
            int row = -1;
            int idx = Sess().StatusRef().active_fault_index;
            if (idx >= 0 && idx < 8) row = kFaultRow[idx];
            FaultText().Text((row >= 0 && row < 7) ? winrt::hstring(kFaultNames[row]) : winrt::hstring(L"OK"));
        }


        // Recorded fault flags (FL ST data[0..5]): show the names of the
        // faults the unit has latched.
        {
            static const wchar_t* const kRecNames[] = { L"Pm", L"Tcsw", L"Trej", L"Tcsn", L"Ilna", L"Vin", L"Duty" };
            std::wstring rec;
            auto& fl = Sess().StatusRef().fault_flags;
            for (int i = 0; i < 7 && i < (int)fl.size(); ++i)
            {
                if (fl[i] != 0) { if (!rec.empty()) rec += L", "; rec += kRecNames[i]; }
            }
            FaultRecText().Text(rec.empty() ? L"-" : winrt::hstring(rec));
        }

        // Fault first / last record of the active fault (FL GT 20557.. etc.)
        {
            static const wchar_t* const kRowNames[] = { L"Pm", L"Tcsw", L"Trej", L"Tcsn", L"Ilna", L"Vin", L"Duty" };
            static const wchar_t* const kRowState[] = { L"Initial", L"Cooldown", L"Regulate", L"Bypass", L"Shutdown" };
            int row = -1;
            {
                int idx = Sess().StatusRef().active_fault_index;
                static const int kFaultRow[] = { 2, -1, 4, 5, 1, 6, 3, 0 };
                if (idx >= 0 && idx < 8) row = kFaultRow[idx];
            }
            auto fmt = [&](const sti::FaultRecord& fr) -> std::wstring
            {
                if (fr.count == 0 || row < 0) return L"-";
                wchar_t b[256];
                const wchar_t* stName = (fr.state >= 0 && fr.state < 5) ? kRowState[fr.state] : L"?";
                swprintf_s(b, L"%s @%s n=%d  run %d:%02d:%02d  Tamb %.1f  Trej %.1f  Tcsw %.1f  Tcsn %.1f  Vin %.1f  Ilna %.0f",
                    kRowNames[row], stName, (int)fr.count,
                    (int)(fr.run_days * 24 + fr.run_hours), (int)(fr.run_sec / 60), (int)(fr.run_sec % 60),
                    fr.tamb_c, fr.trej_c, fr.tcsw_k, fr.tcsn_k, fr.vin_vdc, fr.ilna_ma);
                return b;
            };
            if (row >= 0 && row < 7)
            {
                FaultFirstText().Text(fmt(Sess().StatusRef().fault_first[row]));
                FaultLastText().Text(fmt(Sess().StatusRef().fault_last[row]));
            }
            else
            {
                FaultFirstText().Text(L"-");
                FaultLastText().Text(L"-");
            }
        }
        if (!Sess().StatusRef().firmware_version.empty())
        {
            std::wstring fw = Sess().StatusRef().firmware_version;
            if (!Sess().StatusRef().firmware_date.empty()) fw += L" (" + Sess().StatusRef().firmware_date + L")";
            FwText().Text(winrt::hstring(fw));
        }
        else
        {
            FwText().Text(L"-");
        }

        if (Sess().StatusRef().state != sti::State::Shutdown && Sess().StatusRef().cooler_enabled != m_lastAutoFreq)
        {
            m_lastAutoFreq = Sess().StatusRef().cooler_enabled;
            AutoFreqBox().IsChecked(Sess().StatusRef().cooler_enabled);
        }
        if (Sess().StatusRef().state != sti::State::Shutdown && (int)Sess().StatusRef().mode != m_lastMode)
        {
            m_lastMode = (int)Sess().StatusRef().mode;
            m_suppressModeSync = true;
            ModeAutoRadio().IsChecked(Sess().StatusRef().mode == sti::Mode::Auto);
            ModeManualRadio().IsChecked(Sess().StatusRef().mode == sti::Mode::Manual);
            m_suppressModeSync = false;
        }
        if (!m_suppressLedSync)
        {
            if (Sess().StatusRef().relay_status != m_lastRelay)
            {
                m_lastRelay = Sess().StatusRef().relay_status;
                Relay1Box().IsChecked((Sess().StatusRef().relay_status & 1) != 0);
                Relay2Box().IsChecked((Sess().StatusRef().relay_status & 2) != 0);
                Relay3Box().IsChecked((Sess().StatusRef().relay_status & 4) != 0);
            }
        }
        if (!m_suppressLedSync)
        {
            if (Sess().StatusRef().led_status != m_lastLed1) { m_lastLed1 = Sess().StatusRef().led_status; Led1Box().IsChecked(Sess().StatusRef().led_status != 0); }
            if (Sess().StatusRef().led_status2 != m_lastLed2) { m_lastLed2 = Sess().StatusRef().led_status2; Led2Box().IsChecked(Sess().StatusRef().led_status2 != 0); }
        }

        // State combo and cooldown power follow the device too (a rejected Set
        // simply shows the device value again).
        if ((int)Sess().StatusRef().state != m_lastState && StateCombo().FocusState() == winrt::Microsoft::UI::Xaml::FocusState::Unfocused)
        {
            m_lastState = (int)Sess().StatusRef().state;
            int si = (int)Sess().StatusRef().state;
            if (si >= 0 && si <= 4) StateCombo().SelectedIndex(si);
        }
        if (std::fabs(Sess().StatusRef().cd_power - m_lastCdPower) > 0.01f && CdPowerBox().FocusState() == winrt::Microsoft::UI::Xaml::FocusState::Unfocused)
        {
            m_lastCdPower = (float)Sess().StatusRef().cd_power;
            CdPowerBox().Value(std::round((double)Sess().StatusRef().cd_power * 10.0) / 10.0);
        }

        swprintf_s(buf, L"%.1f\u00B0  Irms %.2f A", Sess().StatusRef().phase_deg, Sess().StatusRef().irms_arms);
        PhaseText().Text(buf);

        // System status flags: green = on, gray = off
        auto setFlag = [](winrt::Microsoft::UI::Xaml::Controls::TextBlock const& tb, int on)
        {
            tb.Foreground(winrt::Microsoft::UI::Xaml::Media::SolidColorBrush(
                on ? winrt::Windows::UI::Color{ 0xFF, 0x20, 0x90, 0x20 }
                   : winrt::Windows::UI::Color{ 0xFF, 0x90, 0x90, 0x90 }));
        };
        setFlag(SysLna(), Sess().StatusRef().sys_lna_power);
        setFlag(SysPwrReg(), Sess().StatusRef().sys_pwr_reg);
        setFlag(SysPwrAct(), Sess().StatusRef().sys_pwr_active);
        setFlag(SysPwrDuty(), Sess().StatusRef().sys_pwr_duty);
        setFlag(SysPwrDrv(), Sess().StatusRef().sys_pwr_drive);
        setFlag(SysAutoFreq(), Sess().StatusRef().sys_auto_freq);
        setFlag(SysTmprReg(), Sess().StatusRef().sys_tmpr_reg);
        setFlag(SysTcsnOut(), Sess().StatusRef().sys_tcsn_out);
        setFlag(SysTcswOut(), Sess().StatusRef().sys_tcsw_out);
        setFlag(SysTrejOut(), Sess().StatusRef().sys_trej_out);
        setFlag(SysTambOut(), Sess().StatusRef().sys_tamb_out);

        swprintf_s(buf, L"Kt %.3f Ct %.1f / Kv %.3f Cv %.1f", Sess().StatusRef().ktrej_lim, Sess().StatusRef().ctrej_lim, Sess().StatusRef().kvin_lim, Sess().StatusRef().cvin_lim);
        CoolerLimText().Text(buf);

        swprintf_s(buf, L"%.0f - %.0f mA", Sess().StatusRef().lna_min, Sess().StatusRef().lna_max);
        LnaLimText().Text(buf);
        swprintf_s(buf, L"%.0f - %.0f mA", Sess().StatusRef().lna_ext_min, Sess().StatusRef().lna_ext_max);
        LnaLimExtText().Text(buf);

        swprintf_s(buf, L"%d %d %d %d", (int)Sess().StatusRef().tcoef0, (int)Sess().StatusRef().tcoef1, (int)Sess().StatusRef().tcoef2, (int)Sess().StatusRef().tcoef3);
        TempCoefText().Text(buf);

        swprintf_s(buf, L"0x%08X", (unsigned)Sess().StatusRef().fw_crc);
        FwCrcText().Text(buf);

        swprintf_s(buf, L"Ki %.3f Ci %.1f Kv %.3f Cv %.1f", Sess().StatusRef().ki, Sess().StatusRef().ci, Sess().StatusRef().kv, Sess().StatusRef().cv);
        PwCoefText().Text(buf);

        swprintf_s(buf, L"%.0f - %.0f W", Sess().StatusRef().pmin_w, Sess().StatusRef().pmax_w);
        PowerBndText().Text(buf);

        swprintf_s(buf, L"%.1f - %.1f K", Sess().StatusRef().tcsn_min, Sess().StatusRef().tcsn_max);
        TempBndText().Text(buf);

        swprintf_s(buf, L"%.1f%% / %.1f%%", Sess().StatusRef().gpwm_pct, Sess().StatusRef().kpwm_pct);
        DriveText().Text(buf);

        swprintf_s(buf, L"%.1f ohm", Sess().StatusRef().zm_ohm);
        ZmText().Text(buf);

        swprintf_s(buf, L"%.1f W", Sess().StatusRef().ps_w - Sess().StatusRef().pm_w);
        PerrText().Text(buf);

        swprintf_s(buf, L"%.2f / %.2f mA", Sess().StatusRef().lna_internal_a, Sess().StatusRef().lna_external_a);
        LnaText().Text(buf);

        swprintf_s(buf, L"R%d / L%d", Sess().StatusRef().relay_status, Sess().StatusRef().led_status);
        RelayText().Text(buf);

        swprintf_s(buf, L"%d h", Sess().StatusRef().run_hours);
        RunTimeText().Text(buf);

        swprintf_s(buf, L"%d h", Sess().StatusRef().accum_hours);
        AccumTimeText().Text(buf);

        swprintf_s(buf, L"%d", Sess().StatusRef().bootups);
        BootupsText().Text(buf);

        swprintf_s(buf, L"%d %d %d %d %d", Sess().StatusRef().cd_trej2, Sess().StatusRef().cd_trej1, Sess().StatusRef().cd_tcsw2, Sess().StatusRef().cd_tcsw1, Sess().StatusRef().cd_power);
        CdTableText().Text(buf);

        UpdateChart();
    }

    void MainPage::UpdateChart()
    {
        // Keep the last kHistory samples.
        m_tempHistory.push_back(Sess().StatusRef().tcsn_k);
        m_powerHistory.push_back(Sess().StatusRef().pm_w);
        m_trejHistory.push_back(Sess().StatusRef().trej_c);
        m_phaseHistory.push_back(Sess().StatusRef().phase_deg);
        if (m_tempHistory.size() > kHistory) m_tempHistory.erase(m_tempHistory.begin());
        if (m_powerHistory.size() > kHistory) m_powerHistory.erase(m_powerHistory.begin());
        if (m_trejHistory.size() > kHistory) m_trejHistory.erase(m_trejHistory.begin());
        if (m_phaseHistory.size() > kHistory) m_phaseHistory.erase(m_phaseHistory.begin());

        auto canvas = ChartCanvas();
        double w = canvas.ActualWidth();
        double h = canvas.ActualHeight();
        if (w <= 0 || h <= 0 || m_tempHistory.size() < 2) return;

        // Temperature 0..150 K -> bottom..top
        // Power 0..250 W -> bottom..top
        auto build = [&](const std::vector<float>& data, float maxVal)
        {
            winrt::Microsoft::UI::Xaml::Media::PointCollection pts;
            size_t n = data.size();
            for (size_t i = 0; i < n; ++i)
            {
                double x = w * (double)i / (double)(kHistory - 1);
                double y = h - (h * (double)data[i] / (double)maxVal);
                if (y < 0) y = 0;
                if (y > h) y = h;
                pts.Append(winrt::Windows::Foundation::Point((float)x, (float)y));
            }
            return pts;
        };

        TempLine().Points(build(m_tempHistory, 150.0f));
        PowerLine().Points(build(m_powerHistory, 250.0f));
        RejLine().Points(build(m_trejHistory, 100.0f));
        PhaseLine().Points(build(m_phaseHistory, 90.0f));
    }

    void MainPage::Log(const std::wstring& dir, const std::wstring& text)
    {
        if (!LogBox()) return;
        wchar_t prefix[64];
        SYSTEMTIME t;
        GetLocalTime(&t);
        swprintf_s(prefix, L"[%02u:%02u:%02u] %s  ", t.wHour, t.wMinute, t.wSecond, dir.c_str());

        std::wstring line = prefix + text + L"\r\n";
        LogBox().Text(LogBox().Text() + winrt::hstring(line));

        // Keep the log bounded.
        if (LogBox().Text().size() > 20000)
        {
            LogBox().Text(L"");
        }
        LogBox().SelectionStart((int32_t)LogBox().Text().size());
    }

    void MainPage::AppendLog(const std::wstring& line)
    {
        LogBox().Text(LogBox().Text() + winrt::hstring(line + L"\r\n"));
    }
}
