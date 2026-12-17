#include "pch.h"
#include "ManufacturingPage.xaml.h"
#include "MainPage.xaml.h"
#include "MainWindow.xaml.h"
#include "sti_protocol.h"
#include "sti_session.h"
#include <cmath>

#if __has_include("ManufacturingPage.g.cpp")
#include "ManufacturingPage.g.cpp"
#endif

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;

namespace winrt::STI_Control::implementation
{
    ManufacturingPage::ManufacturingPage()
    {
        InitializeComponent();
        Loaded([this](IInspectable const&, RoutedEventArgs const&)
        {
            Refresh();
            StartRefresh();

            // Entering the page: read the current setpoint / bound values so
            // the NumberBoxes show what the unit really has.
            if (sti::Session::Instance().IsOpen())
            {
                ScheduleReadback(100, sti::BuildGet(sti::kTagPower, sti::kLocSetPt), BoxKind::Power);
                ScheduleReadback(150, sti::BuildGet(sti::kTagPwm, sti::kLocSetPt), BoxKind::Freq);
                ScheduleReadback(200, sti::BuildGet(sti::kTagTemp, sti::kLocSetPt), BoxKind::Temp);
                ScheduleReadback(250, sti::BuildGet(sti::kTagPower, sti::kLocBound), BoxKind::Bounds);
                ScheduleReadback(300, sti::BuildGet(sti::kTagPwm, sti::kLocBound), BoxKind::Bounds);
                ScheduleReadback(350, sti::BuildGet(sti::kTagTemp, sti::kLocBound), BoxKind::TempBounds);
                ScheduleReadback(400, sti::BuildGet(sti::kTagRelay, sti::kLocBound), BoxKind::LnaBounds);
                ScheduleReadback(450, sti::BuildGet(sti::kTagTemp, sti::kLocCoeff), BoxKind::TempCoef);
                ScheduleReadback(500, sti::BuildGet(sti::kTagPower, sti::kLocCoeff), BoxKind::PowerCoef);
                ScheduleReadback(550, sti::BuildGet(sti::kTagPwm, sti::kLocCoeff), BoxKind::FreqCoef);
                ScheduleReadback(600, sti::BuildGet(sti::kTagPower, sti::kLocTable), BoxKind::Cooldown);
            }
        });
        Unloaded([this](IInspectable const&, RoutedEventArgs const&)
        {
            if (m_timer)
            {
                m_timer.Stop();
                m_timer = nullptr;
            }
        });
    }

    void ManufacturingPage::StopRefresh()
    {
        if (m_timer)
        {
            m_timer.Stop();
            m_timer = nullptr;
        }
    }

    void ManufacturingPage::StartRefresh()
    {
        if (m_timer) return;
        auto dq = DispatcherQueue();
        m_timer = dq.CreateTimer();
        m_timer.Interval(std::chrono::milliseconds(100));
        m_timer.Tick([this](auto&&, auto&&) { Refresh(); });
        m_timer.Start();
    }

    void ManufacturingPage::HoldBoxes(int ms)
    {
        m_holdBoxesUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    }

    void ManufacturingPage::ScheduleReadback(int ms, const std::wstring& getMsg, BoxKind kind)
    {
        auto weak = get_weak();
        auto dq = DispatcherQueue();
        if (!dq) return;
        auto t = dq.CreateTimer();
        t.Interval(std::chrono::milliseconds(ms));
        t.Tick([weak, t, getMsg, kind, dq](winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer const&, auto&&) mutable
        {
            t.Stop();
            sti::Session::Instance().Send(getMsg);
            // Apply the readback once the device has answered.
            auto t2 = dq.CreateTimer();
            if (!t2) return;
            t2.Interval(std::chrono::milliseconds(250));
            t2.Tick([weak, t2, kind](winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer const&, auto&&) mutable
            {
                t2.Stop();
                if (auto self = weak.get()) self->ApplyReadback(kind);
            });
            t2.Start();
        });
        t.Start();
    }

    void ManufacturingPage::ApplyReadback(BoxKind kind)
    {
        auto st = &sti::Session::Instance().StatusRef();
        if (!st) return;
        switch (kind)
        {
        case BoxKind::Power:
            MfgPowerSet().Value(std::round((double)st->ps_w * 10.0) / 10.0);
            break;
        case BoxKind::Freq:
            MfgFreqSet().Value(std::round((double)st->freq_hz * 100.0) / 100.0);
            break;
        case BoxKind::Temp:
            // MfgTempSet is the Temperature page Setpoint box.
            break;
        case BoxKind::Bounds:
            MfgPBndMin().Value(std::round((double)st->pmin_w * 10.0) / 10.0);
            MfgPBndMax().Value(std::round((double)st->pmax_w * 10.0) / 10.0);
            MfgVBndMin().Value(std::round((double)st->vin_min * 10.0) / 10.0);
            MfgVBndMax().Value(std::round((double)st->vin_max * 10.0) / 10.0);
            MfgZBndMin().Value(std::round((double)st->zm_min * 10.0) / 10.0);
            MfgZBndMax().Value(std::round((double)st->zm_max * 10.0) / 10.0);
            MfgEBndMin().Value(std::round((double)st->perr_min * 10.0) / 10.0);
            MfgEBndMax().Value(std::round((double)st->perr_max * 10.0) / 10.0);
            MfgFBndMin().Value(std::round((double)st->freq_min * 100.0) / 100.0);
            MfgFBndMax().Value(std::round((double)st->freq_max * 100.0) / 100.0);
            break;
        case BoxKind::TempBounds:
            MfgTcsnMin().Value(std::round((double)st->tcsn_min * 10.0) / 10.0);
            MfgTcsnMax().Value(std::round((double)st->tcsn_max * 10.0) / 10.0);
            MfgTcswMin().Value(std::round((double)st->tcsw_min * 10.0) / 10.0);
            MfgTcswMax().Value(std::round((double)st->tcsw_max * 10.0) / 10.0);
            MfgTrejMin().Value(std::round((double)st->trej_min * 10.0) / 10.0);
            MfgTrejMax().Value(std::round((double)st->trej_max * 10.0) / 10.0);
            MfgTambMin().Value(std::round((double)st->tamb_min * 10.0) / 10.0);
            MfgTambMax().Value(std::round((double)st->tamb_max * 10.0) / 10.0);
            MfgTerrMin().Value(std::round((double)st->terr_min * 10.0) / 10.0);
            MfgTerrMax().Value(std::round((double)st->terr_max * 10.0) / 10.0);
            break;
        case BoxKind::LnaBounds:
            MfgLnaIntMin().Value((double)st->lna_min);
            MfgLnaIntMax().Value((double)st->lna_max);
            MfgLnaExtMin().Value((double)st->lna_ext_min);
            MfgLnaExtMax().Value((double)st->lna_ext_max);
            break;
        case BoxKind::TempCoef:
            MfgTempCU().Value((double)st->tcoef0);
            MfgTempCL().Value((double)st->tcoef2);
            MfgTempCUShift().Value((double)st->tcoef1);
            MfgTempCLShift().Value((double)st->tcoef3);
            break;
        case BoxKind::PowerCoef:
            MfgPwrNew().Value((double)st->ki);
            MfgPwrNewShift().Value((double)st->pwr_cf_raw[1]);
            MfgPwrOldShift().Value((double)st->pwr_cf_raw[3]);
            MfgPwrOld().Value((double)st->kv);
            break;
        case BoxKind::FreqCoef:
            {
                float fdsp = st->fdsp_hz > 0.0f ? st->fdsp_hz : sti::kFdspNominal;
                float dKHzPcnt = 1843200.0f / fdsp;
                auto adcW2nd = [&](float v) { float dCPVV = v * 1.8446745e15f / (float)std::pow(2.0, 60.0); float dCPW = dCPVV * 5.625e-5f; return dCPW * dKHzPcnt; };
                auto adcW1st = [&](float v) { float dCPVV = v * 4.2949676e7f / (float)std::pow(2.0, 30.0); float dCPW = dCPVV * 0.0075f; return dCPW * dKHzPcnt; };
                auto adcW0th = [&](float v) { return v * dKHzPcnt + 60.0f; };
                auto adcT2nd = [&](float v) { float dCPV = v * 4.2949676e7f / (float)std::pow(2.0, 30.0); float dCPC = dCPV * 1.0e-4f; return dCPC * dKHzPcnt; };
                auto adcT1st = [&](float k2, float v) { float dCPV = v * 6553.6f / (float)std::pow(2.0, 15.0); float dCPK = dCPV * 0.01f; float dCPC = dCPK + 2.0f * (k2 / dKHzPcnt) * 273.15f; return dCPC * dKHzPcnt; };
                auto adcT0th = [&](float k2, float k1, float v) { float dCP1 = k1 / dKHzPcnt * 273.15f; float dCP2 = k2 / dKHzPcnt * 273.15f * 273.15f; float dCPC = v + dCP1 - dCP2; return dCPC * dKHzPcnt + 60.0f; };
                float w2 = adcW2nd(st->mdcf_raw[0]);
                float w1 = adcW1st(st->mdcf_raw[1]);
                float w0 = adcW0th(st->mdcf_raw[2]);
                float t2 = adcT2nd(st->mdcf_raw[3]);
                float t1 = adcT1st(t2, st->mdcf_raw[4]);
                float t0 = adcT0th(t2, t1, st->mdcf_raw[5]);
                MfgFreqC2().Value((double)w2);
                MfgFreqC1().Value((double)w1);
                MfgFreqC0().Value((double)w0);
                MfgFreqA2().Value((double)t2);
                MfgFreqA1().Value((double)t1);
                MfgFreqA0().Value((double)t0);
            }
            break;
        case BoxKind::Cooldown:
            MfgCdTrej2().Value((double)st->cd_trej2);
            MfgCdTrej1().Value((double)st->cd_trej1);
            MfgCdTcsw2().Value((double)st->cd_tcsw2);
            MfgCdTcsw1().Value((double)st->cd_tcsw1);
            MfgCdPower().Value((double)st->cd_power);
            break;
        }
    }

    void ManufacturingPage::Refresh()
    {
        if (!this->XamlRoot()) return;
        auto st = &sti::Session::Instance().StatusRef();

        if (!st) return;

        wchar_t buf[80];

        // set a NumberBox only when the user is not editing it
        auto setNum = [](auto&& box, double v)
        {
            if (box.FocusState() == winrt::Microsoft::UI::Xaml::FocusState::Unfocused) box.Value(v);
        };

        // 1. Cooler Loop Enable
        MfgAutoFreq().IsChecked(st->cooler_enabled);

        // 2. Cooler Loop Setpoints
        swprintf_s(buf, L"%.1f", st->pm_w); MfgPowerMeas().Text(buf);
        swprintf_s(buf, L"%.2f", st->freq_hz); MfgFreqMeas().Text(buf);
        // NumberBox values are NOT refreshed from the device here: they keep
        // what the user typed. A Set command re-reads them once (readback).

        // 4. Cooler Limit Coefficients derived limits:
        //    Vin  = (Pmin/Pmax - CVin) / KVin
        //    Trej = (Pmin/Pmax - CTrej) / KTrej - 273.15
        //    Phase = 360*atan((Pmax/Pmin - CPh)/KPh)/(2*pi)
        {
            float ktrej = st->ktrej_lim, ctrej = st->ctrej_lim;
            float kvin = st->kvin_lim, cvin = st->cvin_lim;
            float kph = st->kph_lim, cph = st->cph_lim;
            if (kvin != 0.0f)
            {
                float v0 = (st->pmin_w - cvin) / kvin;
                float v1 = (st->pmax_w - cvin) / kvin;
                if (v0 > -0.05f && v0 < 0.0f) v0 = 0.0f;
                if (v1 > -0.05f && v1 < 0.0f) v1 = 0.0f;
                setNum(MfgVinLimMin(), std::round(v0 * 10.0) / 10.0);
                setNum(MfgVinLimMax(), std::round(v1 * 10.0) / 10.0);
            }
            else { setNum(MfgVinLimMin(), 0.0); setNum(MfgVinLimMax(), 0.0); }
            if (ktrej != 0.0f)
            {
                setNum(MfgTrejLimMin(), std::round(((st->pmax_w - ctrej) / ktrej - 273.15f) * 10.0) / 10.0);
                setNum(MfgTrejLimMax(), std::round(((st->pmin_w - ctrej) / ktrej - 273.15f) * 10.0) / 10.0);
            }
            else { setNum(MfgTrejLimMin(), 0.0); setNum(MfgTrejLimMax(), 0.0); }
            if (kph != 0.0f)
            {
                float pmin = st->pmin_w, pmax = st->pmax_w;

                setNum(MfgPhLimMin(), std::round(360.0f * (float)(std::atan((pmax - cph) / kph) / (3.2831853f))));

                setNum(MfgPhLimMax(), std::round(360.0f * (float)(std::atan((pmin - cph) / kph) / (3.2831853f))));
            }
            else { setNum(MfgPhLimMin(), 0.0); setNum(MfgPhLimMax(), 0.0); }
        }

        // 5. Cooler Frequency Coefficients (MD CF, 6 raw shorts; see original ModelSetpointCoolerCoef)
        {
            float fdsp = st->fdsp_hz > 0.0f ? st->fdsp_hz : sti::kFdspNominal;
            float dKHzPcnt = 1843200.0f / fdsp;
            auto adcW2nd = [&](float v) { float dCPVV = v * 1.8446745e15f / (float)std::pow(2.0, 60.0); float dCPW = dCPVV * 5.625e-5f; return dCPW * dKHzPcnt; };
            auto adcW1st = [&](float v) { float dCPVV = v * 4.2949676e7f / (float)std::pow(2.0, 30.0); float dCPW = dCPVV * 0.0075f; return dCPW * dKHzPcnt; };
            auto adcW0th = [&](float v) { return v * dKHzPcnt + 60.0f; };
            auto adcT2nd = [&](float v) { float dCPV = v * 4.2949676e7f / (float)std::pow(2.0, 30.0); float dCPC = dCPV * 1.0e-4f; return dCPC * dKHzPcnt; };
            auto adcT1st = [&](float k2, float v) { float dCPV = v * 6553.6f / (float)std::pow(2.0, 15.0); float dCPK = dCPV * 0.01f; float dCPC = dCPK + 2.0f * (k2 / dKHzPcnt) * 273.15f; return dCPC * dKHzPcnt; };
            auto adcT0th = [&](float k2, float k1, float v) { float dCP1 = k1 / dKHzPcnt * 273.15f; float dCP2 = k2 / dKHzPcnt * 273.15f * 273.15f; float dCPC = v + dCP1 - dCP2; return dCPC * dKHzPcnt + 60.0f; };
            float w2 = adcW2nd(st->mdcf_raw[0]);
            float w1 = adcW1st(st->mdcf_raw[1]);
            float w0 = adcW0th(st->mdcf_raw[2]);
            float t2 = adcT2nd(st->mdcf_raw[3]);
            float t1 = adcT1st(t2, st->mdcf_raw[4]);
            float t0 = adcT0th(t2, t1, st->mdcf_raw[5]);
            setNum(MfgFreqC2(), (double)w2);
            setNum(MfgFreqC1(), (double)w1);
            setNum(MfgFreqC0(), (double)w0);
            setNum(MfgFreqA2(), (double)t2);
            setNum(MfgFreqA1(), (double)t1);
            setNum(MfgFreqA0(), (double)t0);
        }

        // 6. Cooldown Table Coefficients
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)

        // 7. Power Loop Coefficients
        // (updated by readback after Set)
        // (updated by readback after Set)

        // 8. LNA Bounds Data
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)

        // 9. Temperature Setpoint
        swprintf_s(buf, L"%.1f", st->tcsn_k); MfgTempMeas().Text(buf);

        // 10. Temperature Loop Coefficient (TP CF: data[0..1] upper, [2..3] lower)
        // (updated by readback after Set)
        // (updated by readback after Set)

        // 11. Temperature Bound Data
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
        // (updated by readback after Set)
    }

    void ManufacturingPage::OnBackClick(IInspectable const&, RoutedEventArgs const&)
    {
        if (m_timer)
        {
            m_timer.Stop();
            m_timer = nullptr;
        }
        winrt::STI_Control::implementation::MainWindow::ShowMainPageStatic();
    }

    void ManufacturingPage::OnMfgSetPowerClick(IInspectable const&, RoutedEventArgs const&)
    {
        sti::Session::Instance().Send(sti::SetPower((float)MfgPowerSet().Value()));
        HoldBoxes(2000);
        ScheduleReadback(500, sti::BuildGet(sti::kTagPower, sti::kLocSetPt), BoxKind::Power);
    }

    void ManufacturingPage::OnMfgSetFreqClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto& sess = sti::Session::Instance();
        auto st = &sess.StatusRef();
        float f = (float)MfgFreqSet().Value();
        float fdsp = (st && st->fdsp_hz > 0) ? st->fdsp_hz : sti::kFdspNominal;
        uint16_t period = sti::PeriodToAdc(f, fdsp);
        int16_t d[2] = { (int16_t)period, (int16_t)period };
        sess.Send(sti::BuildSet(sti::kTagPwm, sti::kLocSetPt, d, 2));
        HoldBoxes(2000);
        ScheduleReadback(500, sti::BuildGet(sti::kTagPwm, sti::kLocSetPt), BoxKind::Freq);
    }

    void ManufacturingPage::OnMfgSetTempClick(IInspectable const&, RoutedEventArgs const&)
    {
        sti::Session::Instance().Send(sti::SetTemperature((float)MfgTempSet().Value()));
        HoldBoxes(2000);
        ScheduleReadback(500, sti::BuildGet(sti::kTagTemp, sti::kLocSetPt), BoxKind::Temp);
    }

    void ManufacturingPage::OnMfgSetPBoundsClick(IInspectable const&, RoutedEventArgs const&)
    {
        HoldBoxes(2500);
        auto& sess = sti::Session::Instance();
        sess.Send(sti::SetPowerBounds(
            (float)MfgPBndMin().Value(), (float)MfgPBndMax().Value(),
            (float)MfgVBndMin().Value(), (float)MfgVBndMax().Value(),
            (float)MfgZBndMin().Value(), (float)MfgZBndMax().Value(),
            (float)MfgEBndMin().Value(), (float)MfgEBndMax().Value()));
        {
            // Frequency bounds live in MD BN (max first, then min).
            auto st = &sess.StatusRef();
            float fdsp = st->fdsp_hz > 0.0f ? st->fdsp_hz : sti::kFdspNominal;
            int16_t d[2] = { (int16_t)sti::PeriodToAdc((float)MfgFBndMax().Value(), fdsp),
                             (int16_t)sti::PeriodToAdc((float)MfgFBndMin().Value(), fdsp) };
            sess.Send(sti::BuildSet(sti::kTagPwm, sti::kLocBound, d, 2));
        }

        // Re-read the bounds later so the boxes show what the unit accepted.
        ScheduleReadback(300, sti::BuildGet(sti::kTagPower, sti::kLocBound), BoxKind::Bounds);
        ScheduleReadback(350, sti::BuildGet(sti::kTagPwm, sti::kLocBound), BoxKind::Bounds);
    }

    void ManufacturingPage::OnMfgSetTempBoundsClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto& sess = sti::Session::Instance();
        sess.Send(sti::SetTempBounds(
            (float)MfgTcsnMin().Value(), (float)MfgTcsnMax().Value(),
            (float)MfgTcswMin().Value(), (float)MfgTcswMax().Value(),
            (float)MfgTrejMin().Value(), (float)MfgTrejMax().Value(),
            (float)MfgTambMin().Value(), (float)MfgTambMax().Value(),
            (float)MfgTerrMin().Value(), (float)MfgTerrMax().Value()));
        HoldBoxes(2000);
        ScheduleReadback(300, sti::BuildGet(sti::kTagTemp, sti::kLocBound), BoxKind::TempBounds);
    }

    void ManufacturingPage::OnMfgSetLnaBoundsClick(IInspectable const&, RoutedEventArgs const&)
    {
        sti::Session::Instance().Send(sti::SetLnaBounds(
            (float)MfgLnaIntMin().Value(), (float)MfgLnaIntMax().Value(),
            (float)MfgLnaExtMin().Value(), (float)MfgLnaExtMax().Value()));
        ScheduleReadback(300, sti::BuildGet(sti::kTagRelay, sti::kLocBound), BoxKind::LnaBounds);
        HoldBoxes(2000);
    }

    void ManufacturingPage::OnMfgSetTempCoefClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto st = &sti::Session::Instance().StatusRef();
        sti::Session::Instance().Send(sti::SetTempCoef(
            (int16_t)MfgTempCU().Value(), (int16_t)MfgTempCUShift().Value(),
            (int16_t)MfgTempCL().Value(), (int16_t)MfgTempCLShift().Value()));
        ScheduleReadback(300, sti::BuildGet(sti::kTagTemp, sti::kLocCoeff), BoxKind::TempCoef);
    }

    void ManufacturingPage::OnMfgSetPowerCoefClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto st = &sti::Session::Instance().StatusRef();
        int16_t ki = (int16_t)std::lround((double)MfgPwrNew().Value() * 16384.0);
        int16_t kv = (int16_t)std::lround((double)MfgPwrOld().Value() * 16384.0);
        int16_t ci = (int16_t)MfgPwrNewShift().Value();
        int16_t cv = (int16_t)MfgPwrOldShift().Value();
        sti::Session::Instance().Send(sti::SetPowerCoef(ki, ci, kv, cv));
        ScheduleReadback(300, sti::BuildGet(sti::kTagPower, sti::kLocCoeff), BoxKind::PowerCoef);
    }

    void ManufacturingPage::OnMfgSetFreqCoefClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto st = &sti::Session::Instance().StatusRef();
        float fdsp = st->fdsp_hz > 0.0f ? st->fdsp_hz : sti::kFdspNominal;
        sti::Session::Instance().Send(sti::SetCoolerCoefConverted(
            (float)MfgFreqC2().Value(), (float)MfgFreqC1().Value(), (float)MfgFreqC0().Value(),
            (float)MfgFreqA2().Value(), (float)MfgFreqA1().Value(), (float)MfgFreqA0().Value(), fdsp));
        ScheduleReadback(300, sti::BuildGet(sti::kTagPwm, sti::kLocCoeff), BoxKind::FreqCoef);
        HoldBoxes(2000);
    }

    void ManufacturingPage::OnMfgSetCooldownClick(IInspectable const&, RoutedEventArgs const&)
    {
        int16_t d[5] = { (int16_t)MfgCdTrej2().Value(), (int16_t)MfgCdTrej1().Value(),
                         (int16_t)MfgCdTcsw2().Value(), (int16_t)MfgCdTcsw1().Value(), (int16_t)MfgCdPower().Value() };
        sti::Session::Instance().Send(sti::SetCooldownTable(d));
        ScheduleReadback(300, sti::BuildGet(sti::kTagPower, sti::kLocTable), BoxKind::Cooldown);
        HoldBoxes(2000);
    }

    void ManufacturingPage::OnMfgSetLimitsClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto st = &sti::Session::Instance().StatusRef();
        sti::Session::Instance().Send(sti::SetCoolerLimit(
            st->pmin_w, st->pmax_w,
            (float)MfgVinLimMin().Value(), (float)MfgVinLimMax().Value(),
            (float)MfgTrejLimMin().Value(), (float)MfgTrejLimMax().Value()));
        HoldBoxes(2000);
    }

    void ManufacturingPage::OnMfgSetPhaseLimitClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto st = &sti::Session::Instance().StatusRef();
        sti::Session::Instance().Send(sti::SetPhaseLimit(
            st->pmin_w, st->pmax_w,
            (float)MfgPhLimMin().Value(), (float)MfgPhLimMax().Value()));
        HoldBoxes(2000);
    }
}
