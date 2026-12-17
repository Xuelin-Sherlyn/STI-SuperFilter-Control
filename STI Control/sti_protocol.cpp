#include "pch.h"
#include "sti_protocol.h"

#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace sti
{

const wchar_t* const kModeNames[]  = { L"Automatic", L"Manual" };
const wchar_t* const kStateNames[] = { L"Initial", L"Cooldown", L"Regulate", L"Bypass", L"Shutdown" };

// ---------------------------------------------------------------------------
// Conversion
// ---------------------------------------------------------------------------
float AdcToFloat(int16_t v, float gain, float offset)
{
    float m = kAdcRef * (float)v / kAdcFullScale;
    return (m - offset) / gain;
}

int16_t FloatToAdc(float v, float gain, float offset)
{
    float m = gain * v + offset;
    m = kAdcFullScale * (m / kAdcRef);
    if (m > 32767.0f) m = 32767.0f;
    if (m < -32767.0f) m = -32767.0f;
    return (int16_t)std::lround(m);
}

float AdcToFloatSqrd(int16_t v, float scale)
{
    float m = kAdcRef * (float)v / kAdcFullScale;
    m *= m;
    return std::fabs(m / scale);
}

int16_t FloatToAdcSqrd(float v, float scale)
{
    float m = std::sqrt(std::fabs(v * scale));
    m = 6553.6f * m;
    if (m > 32767.0f) m = 32767.0f;
    if (m < 0.0f) m = 0.0f;
    return (int16_t)std::lround(m);
}

uint16_t PeriodToAdc(float freq, float fdsp)
{
    if (freq < 1.0f) freq = 1.0f;
    float p = fdsp / (2.0f * (freq * 256.0f)) - 1.0f;
    return (uint16_t)std::lround(p);
}

float AdcToFloatGain(int16_t value, float gain)
{
    return (float)value * (gain * 6553.6f) / 322122.56f;
}

float AdcToFloatConstant(int16_t value, float kgain, float gain, float offset)
{
    return (float)value * 16384.0f / 322122.56f + offset * kgain / gain;
}

// Inverse of AdcToFloatGain / AdcToFloatConstant (see ModelSetpointCoolerLimitVer2).
int16_t FloatToAdcGain(float value, float gain)
{
    float conversion = std::round(value / (gain * 6553.6f) * 322122.56f);
    if (conversion > 32767.0f) conversion = 32767.0f;
    if (conversion < -32767.0f) conversion = -32767.0f;
    return (int16_t)conversion;
}

int16_t FloatToAdcConstant(float value, float kgain, float gain, float offset)
{
    float conversion = std::round((value - offset * kgain / gain) * 322122.56f / 16384.0f);
    if (conversion > 32767.0f) conversion = 32767.0f;
    if (conversion < -32767.0f) conversion = -32767.0f;
    return (int16_t)conversion;
}

float AdcToPeriod(uint16_t period, float fdsp)
{
    return fdsp / ((float)period + 1.0f) / 2.0f / 256.0f;
}

// ---------------------------------------------------------------------------
// Request builders
// ---------------------------------------------------------------------------
std::wstring WordToString(uint16_t word)
{
    std::wstring s;
    uint8_t hi = (uint8_t)(word >> 8);
    uint8_t lo = (uint8_t)(word & 0x7F);
    if (hi) s.push_back((wchar_t)hi);
    if (lo) s.push_back((wchar_t)lo);
    return s;
}

std::wstring BuildGet(uint16_t name, uint16_t loca)
{
    std::wstring s = L"<";
    s += WordToString(name);
    s += L" ";
    s += WordToString(kAttOper);
    s += L"=\"";
    s += WordToString(kOpGet);
    s += L"\" ";
    s += WordToString(kAttLoca);
    s += L"=\"";
    s += WordToString(loca);
    s += L"\"/>";
    return s;
}

std::wstring BuildSet(uint16_t name, uint16_t loca, const int16_t* data, size_t count)
{
    std::wstring s = L"<";
    s += WordToString(name);
    s += L" ";
    s += WordToString(kAttOper);
    s += L"=\"";
    s += WordToString(kOpSet);
    s += L"\" ";
    s += WordToString(kAttLoca);
    s += L"=\"";
    s += WordToString(loca);
    s += L"\">";

    for (size_t i = 0; i < count; ++i)
    {
        if (i) s += L" ";
        wchar_t buf[8] = {0};
        swprintf_s(buf, L"%04X", (uint16_t)data[i]);
        s += buf;
    }

    s += L"</";
    s += WordToString(name);
    s += L">";
    return s;
}

std::wstring BuildClear(uint16_t name, uint16_t loca)
{
    std::wstring s = L"<";
    s += WordToString(name);
    s += L" ";
    s += WordToString(kAttOper);
    s += L"=\"";
    s += WordToString(kOpClear);
    s += L"\" ";
    s += WordToString(kAttLoca);
    s += L"=\"";
    s += WordToString(loca);
    s += L"\"/>";
    return s;
}

// Clear with a data payload: <NAME OP="CL" LC="loca">d0 d1 ...</NAME>
std::wstring BuildClearData(uint16_t name, uint16_t loca, const int16_t* data, size_t count)
{
    std::wstring s = L"<";
    s += WordToString(name);
    s += L" ";
    s += WordToString(kAttOper);
    s += L"=\"";
    s += WordToString(kOpClear);
    s += L"\" ";
    s += WordToString(kAttLoca);
    s += L"=\"";
    s += WordToString(loca);
    s += L"\">";
    for (size_t i = 0; i < count; ++i)
    {
        if (i) s += L" ";
        wchar_t buf[8] = {0};
        swprintf_s(buf, L"%04X", (uint16_t)data[i]);
        s += buf;
    }
    s += L"</";
    s += WordToString(name);
    s += L">";
    return s;
}

std::wstring GetState()      { return BuildGet(kTagTemp,  kLocState); }
std::wstring GetTempMeas()   { return BuildGet(kTagTemp,  kLocMeas); }
std::wstring GetTempSetPt()  { return BuildGet(kTagTemp,  kLocSetPt); }
std::wstring GetPowerMeas()  { return BuildGet(kTagPower, kLocMeas); }
std::wstring GetPowerSetPt() { return BuildGet(kTagPower, kLocSetPt); }
std::wstring GetPwmMeas()    { return BuildGet(kTagPwm,   kLocMeas); }
std::wstring GetPwmSp()      { return BuildGet(kTagPwm,   kLocSetPt); }

std::wstring SetState(Mode mode, State state)
{
    int16_t d[2] = { (int16_t)mode, (int16_t)state };
    return BuildSet(kTagTemp, kLocState, d, 2);
}

std::wstring SetTemperature(float kelvin)
{
    int16_t d[1] = { FloatToAdc(kelvin, kGainTcsn, kOffTcsn) };
    return BuildSet(kTagTemp, kLocSetPt, d, 1);
}

std::wstring SetPower(float watts)
{
    int16_t d[1] = { FloatToAdcSqrd(watts, kGainPm) };
    return BuildSet(kTagPower, kLocSetPt, d, 1);
}

std::wstring SetAutoFreq(bool on)
{
    int16_t d[1] = { (int16_t)(on ? 1 : 0) };
    return BuildSet(kTagPwm, kLocStatus, d, 1);
}


// Power bounds (PW BN, 8 values): Pm, Vin, Zm, and the +- power error bound.
// Encodings follow the original ModelSetpointCoolerBoundVer2.setValueAt.
std::wstring SetPowerBounds(float pmMin, float pmMax, float vinMin, float vinMax,
                            float zmMin, float zmMax, float perrMin, float perrMax)
{
    auto err = [](float perr) -> int16_t
    {
        long long v = FloatToAdcSqrd(std::fabs(perr), kGainPm);
        long long x = (v * v) >> 16;
        if (x > 32767) x = 32767;
        return (int16_t)x;
    };
    int16_t d[8];
    d[0] = FloatToAdcSqrd(pmMin, kGainPm);
    d[1] = FloatToAdcSqrd(pmMax, kGainPm);
    d[2] = FloatToAdc(vinMin, kGainVin, 0.0f);
    d[3] = FloatToAdc(vinMax, kGainVin, 0.0f);
    d[4] = FloatToAdc(zmMin, 0.234375f, 0.0f);
    d[5] = FloatToAdc(zmMax, 0.234375f, 0.0f);
    d[6] = (int16_t)(-err(perrMin));
    d[7] = err(perrMax);
    return BuildSet(kTagPower, kLocBound, d, 8);
}

// Temperature bounds (TP BN, 10 values) -- see ModelSetpointTemperatureBnds.
std::wstring SetTempBounds(float tcsnMin, float tcsnMax, float tcswMin, float tcswMax,
                           float trejMin, float trejMax, float tambMin, float tambMax,
                           float terrMin, float terrMax)
{
    int16_t d[10];
    d[0] = FloatToAdc(tcsnMin, -0.46f, 38.38f);
    d[1] = FloatToAdc(tcsnMax, -0.46f, 38.38f);
    d[2] = FloatToAdc(tcswMin, -0.01559f, 5.814f);
    d[3] = FloatToAdc(tcswMax, -0.01559f, 5.814f);
    d[4] = FloatToAdc(trejMin + 273.15f, -0.0344f, 12.537f);
    d[5] = FloatToAdc(trejMax + 273.15f, -0.0344f, 12.537f);
    d[6] = FloatToAdc(tambMin + 273.15f, 0.01f, 0.0f);
    d[7] = FloatToAdc(tambMax + 273.15f, 0.01f, 0.0f);
    {
        int16_t x = FloatToAdc(std::fabs(terrMin), 0.46f, 0.0f);
        d[8] = (int16_t)(-x);
        x = FloatToAdc(std::fabs(terrMax), 0.46f, 0.0f);
        d[9] = x;
    }
    return BuildSet(kTagTemp, kLocBound, d, 10);
}

// LNA bounds (RL BN, 6 values) -- see ModelSetpointLNA.
std::wstring SetLnaBounds(float intMin, float intMax, float extMin, float extMax)
{
    int16_t d[6] = { FloatToAdc(intMin, 0.01f, 0.0f), FloatToAdc(intMax, 0.01f, 0.0f),
                     FloatToAdc(extMin, 0.01f, 0.0f), FloatToAdc(extMax, 0.01f, 0.0f), 0, 32767 };
    return BuildSet(kTagRelay, kLocBound, d, 6);
}

// Temperature loop coefficients (TP CF, 4 raw shorts: Kxu, Sxu, Kxl, Sxl).
std::wstring SetTempCoef(int16_t kxu, int16_t sxu, int16_t kxl, int16_t sxl)
{
    int16_t d[4] = { kxu, sxu, kxl, sxl };
    return BuildSet(kTagTemp, kLocCoeff, d, 4);
}

// Power loop coefficients (PW CF, 4 raw shorts: Ki, Ci, Kv, Cv).
std::wstring SetPowerCoef(int16_t ki, int16_t ci, int16_t kv, int16_t cv)
{
    int16_t d[4] = { ki, ci, kv, cv };
    return BuildSet(kTagPower, kLocCoeff, d, 4);
}

// Cooler frequency coefficients (MD CF, 6 raw shorts).
std::wstring SetCoolerCoef(const int16_t* d6)
{
    int16_t d[6] = { d6[0], d6[1], d6[2], d6[3], d6[4], d6[5] };
    return BuildSet(kTagPwm, kLocCoeff, d, 6);
}

// Cooler frequency coefficient inverse conversions (see ModelSetpointCoolerCoef).
static int16_t floatToADCW2nd(float v, float dKHzPcnt)
{
    float d = (v / dKHzPcnt) / 5.625e-5f;
    float a = (float)std::pow(2.0, 60.0) * d / 1.8446745e15f;
    if (a > 32767.0f) a = 32767.0f;
    if (a < -32767.0f) a = -32767.0f;
    return (int16_t)std::lround(a);
}
static int16_t floatToADCW1st(float v, float dKHzPcnt)
{
    float d = (v / dKHzPcnt) / 0.0075f;
    float a = (float)std::pow(2.0, 30.0) * d / 4.2949676e7f;
    if (a > 32767.0f) a = 32767.0f;
    if (a < -32767.0f) a = -32767.0f;
    return (int16_t)std::lround(a);
}
static int16_t floatToADCW0th(float v, float dKHzPcnt)
{
    float w = (v - 60.0f) / dKHzPcnt;
    if (w > 32767.0f) w = 32767.0f;
    if (w < -32767.0f) w = -32767.0f;
    return (int16_t)std::lround(w);
}
static int16_t floatToADCT2nd(float v, float dKHzPcnt)
{
    float k = v / dKHzPcnt;
    float d = k / 1.0e-4f;
    float a = (float)std::pow(2.0, 30.0) * d / 4.2949676e7f;
    if (a > 32767.0f) a = 32767.0f;
    if (a < -32767.0f) a = -32767.0f;
    return (int16_t)std::lround(a);
}
static int16_t floatToADCT1st(float k2, float v, float dKHzPcnt)
{
    float k = v / dKHzPcnt - 2.0f * (k2 / dKHzPcnt) * 273.15f;
    float d = k / 0.01f;
    float a = (float)std::pow(2.0, 15.0) * d / 6553.6f;
    if (a > 32767.0f) a = 32767.0f;
    if (a < -32767.0f) a = -32767.0f;
    return (int16_t)std::lround(a);
}
static int16_t floatToADCT0th(float k2, float k1, float v, float dKHzPcnt)
{
    float dCPC = (v - 60.0f) / dKHzPcnt;
    float dCP1 = k1 / dKHzPcnt * 273.15f;
    float dCP2 = k2 / dKHzPcnt * 273.15f * 273.15f;
    float a = dCPC - dCP1 + dCP2;
    if (a > 32767.0f) a = 32767.0f;
    if (a < -32767.0f) a = -32767.0f;
    return (int16_t)std::lround(a);
}

// Convert the 6 displayed frequency coefficients (w2,w1,w0,t2,t1,t0) back to raw.
std::wstring SetCoolerCoefConverted(float w2, float w1, float w0, float t2, float t1, float t0, float fdsp)
{
    float dKHzPcnt = 1843200.0f / (fdsp > 0.0f ? fdsp : 29491200.0f);
    int16_t d[6] = { floatToADCW2nd(w2, dKHzPcnt), floatToADCW1st(w1, dKHzPcnt), floatToADCW0th(w0, dKHzPcnt),
                     floatToADCT2nd(t2, dKHzPcnt), floatToADCT1st(t2, t1, dKHzPcnt), floatToADCT0th(t2, t1, t0, dKHzPcnt) };
    return BuildSet(kTagPwm, kLocCoeff, d, 6);
}

// Cooldown table (PW CT, 5 raw shorts).
std::wstring SetCooldownTable(const int16_t* d5)
{
    int16_t d[5] = { d5[0], d5[1], d5[2], d5[3], d5[4] };
    return BuildSet(kTagPower, kLocTable, d, 5);
}

// Cooler limits (PW LM, 8 values): Vin limit + Trej limit (setLimits).
std::wstring SetCoolerLimit(float pmin, float pmax, float vmin, float vmax, float tmin, float tmax)
{
    if (vmin < 0.0f) vmin = 0.0f;
    if (vmax < vmin) vmax = vmin;
    float kvin = (pmax - pmin) / (vmax - vmin);
    float cvin = pmax - kvin * vmax;
    if (tmax < tmin) tmax = tmin;
    float ktrej = (pmin - pmax) / (tmax - tmin);
    float ctrej = (pmin * (tmin + 273.15f) - pmax * (tmax + 273.15f)) / (tmin - tmax);
    int16_t d[8];
    d[0] = FloatToAdcGain(ktrej, -0.0344f);
    d[1] = FloatToAdcConstant(ctrej, ktrej, -0.0344f, 12.537f);
    d[2] = FloatToAdc(tmin + 273.15f, -0.0344f, 12.537f);
    d[3] = FloatToAdc(tmax + 273.15f, -0.0344f, 12.537f);
    d[4] = FloatToAdcGain(kvin, 0.075f);
    d[5] = FloatToAdcConstant(cvin, kvin, 0.075f, 0.0f);
    d[6] = FloatToAdc(vmin, 0.075f, 0.0f);
    d[7] = FloatToAdc(vmax, 0.075f, 0.0f);
    return BuildSet(kTagPower, kLocLimitU, d, 8);
}

// Phase limit (PW LN, 2 values): setLinits.
std::wstring SetPhaseLimit(float pmin, float pmax, float angMin, float angMax)
{
    if (angMin < 1.0f) angMin = 1.0f;
    if (angMax > 89.0f) angMax = 89.0f;
    if (angMax < angMin) angMax = angMin;
    float tanMin = std::tan(3.14159265358979f * 2.0f * angMin / 360.0f);
    float tanMax = std::tan(3.14159265358979f * 2.0f * angMax / 360.0f);
    float kph = (pmax - pmin) / (tanMin - tanMax);
    float cph = (pmax / tanMin - pmin / tanMax) / (1.0f / tanMin - 1.0f / tanMax);
    int16_t d[2] = { FloatToAdcGain(kph, 2.5f), FloatToAdcConstant(cph, kph, 1.0f, 0.0f) };
    return BuildSet(kTagPower, kLocLimitL, d, 2);
}
// ---------------------------------------------------------------------------
// Parsing
// ---------------------------------------------------------------------------
namespace
{
std::wstring Extract(const std::wstring& s, const std::wstring& key)
{
    size_t i = s.find(key);
    if (i == std::wstring::npos) return L"";
    i += key.size();
    size_t j = s.find(L'"', i);
    if (j == std::wstring::npos || j - i < 2) return L"";
    return s.substr(i, 2);
}

std::vector<int16_t> ExtractData(const std::wstring& s)
{
    std::vector<int16_t> out;
    size_t gt = s.find(L'>');
    if (gt == std::wstring::npos) return out;
    size_t lt = s.find(L'<', gt + 1);
    if (lt == std::wstring::npos) lt = s.size();

    std::wstring body = s.substr(gt + 1, lt - gt - 1);
    size_t i = 0;
    while (i < body.size())
    {
        while (i < body.size() && (body[i] == L' ' || body[i] == L'\t')) ++i;
        if (i >= body.size()) break;
        wchar_t* end = nullptr;
        long v = wcstol(body.c_str() + i, &end, 16);
        if (end == body.c_str() + i) break;
        out.push_back((int16_t)v);
        i = (size_t)(end - body.c_str());
    }
    return out;
}
} // namespace

bool DecodeTag(const std::wstring& line, Status& status)
{
    if (line.size() < 4 || line[0] != L'<' || line[1] == L'/') return false;

    const std::wstring tag = line.substr(1, 2);
    const std::wstring op = Extract(line, L"OP=\"");
    const std::wstring lc = Extract(line, L"LC=\"");
    const std::vector<int16_t> data = ExtractData(line);

    // Empty write acknowledgement: <TP OP="ST" LC="SM"/>
    if (op == L"ST" && data.empty()) return true;

    if (tag == L"TP")
    {
        if (op == L"GT" && lc == L"MS" && data.size() >= 4)
        {
            status.tcsn_k = AdcToFloat(data[0], kGainTcsn, kOffTcsn);
            status.tcsw_k = AdcToFloat(data[1], kGainTcsw, kOffTcsw);
            status.trej_c = AdcToFloat(data[2], kGainTrej, kOffTrej) - kCelsiusOffset;
            status.tamb_c = AdcToFloat(data[3], kGainTamb, kOffTamb) - kCelsiusOffset;
            return true;
        }
        if (op == L"GT" && lc == L"SM" && data.size() >= 2)
        {
            status.mode  = (Mode)data[0];
            status.state = (State)data[1];
            return true;
        }
        if (op == L"GT" && lc == L"SP" && data.size() >= 1)
        {
            return true;
        }
        if (op == L"GT" && lc == L"BN" && data.size() >= 8)
        {
            status.tcsn_min = AdcToFloat(data[0], kGainTcsn, kOffTcsn);
            status.tcsn_max = AdcToFloat(data[1], kGainTcsn, kOffTcsn);
            status.tcsw_min = AdcToFloat(data[2], kGainTcsw, kOffTcsw);
            status.tcsw_max = AdcToFloat(data[3], kGainTcsw, kOffTcsw);
            status.trej_min = AdcToFloat(data[4], kGainTrej, kOffTrej) - kCelsiusOffset;
            status.trej_max = AdcToFloat(data[5], kGainTrej, kOffTrej) - kCelsiusOffset;
            status.tamb_min = AdcToFloat(data[6], kGainTamb, kOffTamb) - kCelsiusOffset;
            status.tamb_max = AdcToFloat(data[7], kGainTamb, kOffTamb) - kCelsiusOffset;
            if (data.size() >= 10)
            {
                status.terr_min = AdcToFloat(data[8], 0.46f, 0.0f);
                status.terr_max = AdcToFloat(data[9], 0.46f, 0.0f);
            }
            return true;
        }
        if (op == L"GT" && lc == L"ST" && data.size() >= 5)
        {
            status.sys_tmpr_reg = data[0];
            status.sys_tcsn_out = data[1];
            status.sys_tcsw_out = data[2];
            status.sys_trej_out = data[3];
            status.sys_tamb_out = data[4];
            return true;
        }
        if (op == L"GT" && lc == L"CF" && data.size() >= 4)
        {
            // Raw integer coefficients: upper coef, upper shift, lower coef, lower shift.
            status.tcoef0 = (float)data[0];
            status.tcoef1 = (float)data[1];
            status.tcoef2 = (float)data[2];
            status.tcoef3 = (float)data[3];
            return true;
        }
    }
    else if (tag == L"PW")
    {
        if (op == L"GT" && lc == L"MS" && data.size() >= 9)
        {
            status.pm_w    = AdcToFloatSqrd(data[0], kGainPm);
            status.vm_vrms = AdcToFloat(data[1], kGainVin, 0.0f);
            status.im_arms = AdcToFloat(data[2], kGainIm, 0.0f);
            status.vin_vdc = AdcToFloat(data[3], kGainVin, 0.0f);
            status.ps_w    = AdcToFloatSqrd(data[8], kGainPm);
            status.gpwm_pct = data[4] / 32768.0f * 100.0f;
            status.kpwm_pct = (data[9] - 16384) / 16384.0f * 100.0f;
            status.zm_ohm = status.im_arms > 0.0f ? status.vm_vrms / status.im_arms : 1000.0f;
            status.power_error_w = status.ps_w - status.pm_w;

            float ki = data[0] / 16384.0f;
            float ireal = ki * AdcToFloat(data[5], kGainIm, 0.0f) + status.ci;
            float imag  = ki * AdcToFloat(data[6], kGainIm, 0.0f) + status.ci;
            if (ireal < 0.0f) ireal = 0.0f;
            if (imag < 0.0f) imag = 0.0f;
            status.phase_deg = ireal == 0.0f ? 90.0f
                : (float)(360.0 * std::atan2(imag, ireal) / (3.14159265358979323846 * 2.0));
            status.irms_arms = std::sqrt((ireal * ireal + imag * imag) / 2.0f);
            return true;
        }
        if (op == L"GT" && lc == L"SP" && data.size() >= 1)
        {
            status.ps_w = AdcToFloatSqrd(data[0], kGainPm);
            return true;
        }
        if (op == L"GT" && lc == L"BN" && data.size() >= 8)
        {
            status.pmin_w = AdcToFloatSqrd(data[0], kGainPm);
            status.pmax_w = AdcToFloatSqrd(data[1], kGainPm);
            status.vin_min = AdcToFloat(data[2], kGainVin, 0.0f);
            status.vin_max = AdcToFloat(data[3], kGainVin, 0.0f);
            status.zm_min = AdcToFloat(data[4], 0.234375f, 0.0f);
            status.zm_max = AdcToFloat(data[5], 0.234375f, 0.0f);
            status.perr_min = AdcToFloatSqrd(data[6], kGainPm);
            status.perr_max = AdcToFloatSqrd(data[7], kGainPm);
            return true;
        }
        if (op == L"GT" && lc == L"BN" && data.size() >= 2)
        {
            status.pmin_w = AdcToFloatSqrd(data[0], kGainPm);
            status.pmax_w = AdcToFloatSqrd(data[1], kGainPm);
            return true;
        }
        if (op == L"GT" && lc == L"CF" && data.size() >= 4)
        {
            status.pwr_cf_raw[0] = data[0];
            status.pwr_cf_raw[1] = data[1];
            status.pwr_cf_raw[2] = data[2];
            status.pwr_cf_raw[3] = data[3];
            status.ki = data[0] / 16384.0f;
            status.ci = AdcToFloat(data[1], kGainIm, 0.0f);
            status.kv = data[2] / 16384.0f;
            status.cv = AdcToFloat(data[3], kGainVin, 0.0f);
            return true;
        }
        if (op == L"GT" && lc == L"CT" && data.size() >= 5)
        {
            status.cd_trej2 = data[0];
            status.cd_trej1 = data[1];
            status.cd_tcsw2 = data[2];
            status.cd_tcsw1 = data[3];
            status.cd_power = data[4];
            return true;
        }
        if (op == L"GT" && lc == L"ST" && data.size() >= 4)
        {
            status.sys_pwr_reg    = data[0];
            status.sys_pwr_active = data[1];
            status.sys_pwr_duty   = data[2];
            status.sys_pwr_drive  = data[3];
            return true;
        }
        if (op == L"GT" && lc == L"LM" && data.size() >= 6)
        {
            // [0..1] KTrej/CTrej, [4..5] KVin/CVin
            status.ktrej_lim = AdcToFloatGain(data[0], -0.0344f);
            status.ctrej_lim = AdcToFloatConstant(data[1], status.ktrej_lim, -0.0344f, 12.537f);
            status.kvin_lim  = AdcToFloatGain(data[4], 0.075f);
            status.cvin_lim  = AdcToFloatConstant(data[5], status.kvin_lim, 0.075f, 0.0f);
            return true;
        }
        if (op == L"GT" && lc == L"LN" && data.size() >= 2)
        {
            status.kph_lim = AdcToFloatGain(data[0], 2.5f);
            status.cph_lim = AdcToFloatConstant(data[1], status.kph_lim, 1.0f, 0.0f);
            return true;
        }
    }
    else if (tag == L"MD")
    {
        if (op == L"GT" && lc == L"MS" && data.size() >= 2)
        {
            if (status.fdsp_hz <= 0.0f) status.fdsp_hz = kFdspNominal;
            status.freq_hz = AdcToPeriod((uint16_t)data[1], status.fdsp_hz);
            return true;
        }
        if (op == L"GT" && lc == L"SP" && data.size() >= 3)
        {
            status.fdsp_hz = data[2] * 65536.0f;
            return true;
        }
        if (op == L"GT" && lc == L"ST" && data.size() >= 1)
        {
            status.cooler_enabled = data[0] != 0;
            status.sys_auto_freq = data[0];
            return true;
        }
        if (op == L"GT" && lc == L"BN" && data.size() >= 2)
        {
            if (status.fdsp_hz <= 0.0f) status.fdsp_hz = kFdspNominal;
            status.freq_max = AdcToPeriod((uint16_t)data[0], status.fdsp_hz);
            status.freq_min = AdcToPeriod((uint16_t)data[1], status.fdsp_hz);
            return true;
        }
        if (op == L"GT" && lc == L"CF" && data.size() >= 6)
        {
            for (int i = 0; i < 6; ++i) status.mdcf_raw[i] = (float)data[i];
            return true;
        }
    }
    else if (tag == L"RL")
    {
        if (op == L"GT" && lc == L"MS" && data.size() >= 2)
        {
            status.lna_internal_a = AdcToFloat(data[0], kGainIlna, 0.0f);
            status.lna_external_a = AdcToFloat(data[1], kGainIlna, 0.0f);
            return true;
        }
        if (op == L"GT" && lc == L"ST" && data.size() >= 4)
        {
            // [0] is unused; the three relays are [1..3], packed into bits
            status.relay_status = (data[1] ? 1 : 0) | (data[2] ? 2 : 0) | (data[3] ? 4 : 0);
            status.sys_lna_power = data[3];
            return true;
        }
        if (op == L"GT" && lc == L"BN" && data.size() >= 4)
        {
            // [0..1] internal LNA min/max, [2..3] external LNA min/max (mA)
            status.lna_min = AdcToFloat(data[0], kGainIlna, 0.0f);
            status.lna_max = AdcToFloat(data[1], kGainIlna, 0.0f);
            status.lna_ext_min = AdcToFloat(data[2], kGainIlna, 0.0f);
            status.lna_ext_max = AdcToFloat(data[3], kGainIlna, 0.0f);
            return true;
        }
    }
    else if (tag == L"LD")
    {
        if (op == L"GT" && lc == L"ST" && data.size() >= 1)
        {
            status.led_status = data[0];
            if (data.size() >= 2) status.led_status2 = data[1];
            return true;
        }
    }
    else if (tag == L"TM")
    {
        if (op == L"GT" && lc == L"CR" && data.size() >= 4)
        {
            status.run_hours = data[0] * 24 + data[1];
            return true;
        }
        if (op == L"GT" && lc == L"AC" && data.size() >= 4)
        {
            status.accum_hours = data[0] * 24 + data[1];
            return true;
        }
    }
    else if (tag == L"FL")
    {
        // Fault record queries: FL OP="GT" LC="<tag>" with 16 values
        // (see ModelFaultRecord).
        static const struct { int first; int last; } kRecTags[7] =
        {
            { 20557, 20558 },   // Pm
            { 21591, 21592 },   // Tcsw
            { 21586, 21587 },   // Trej
            { 21582, 21583 },   // Tcsn
            { 18764, 18765 },   // Ilna
            { 22089, 22090 },   // Vin
            { 17492, 17491 },   // Duty
        };
        if (op == L"GT" && data.size() >= 16)
        {
            for (int r = 0; r < 7; ++r)
            {
                int which = -1;
                if (lc == WordToString((uint16_t)kRecTags[r].first)) which = 0;
                else if (lc == WordToString((uint16_t)kRecTags[r].last)) which = 1;
                if (which < 0) continue;
                FaultRecord& fr = (which == 0) ? status.fault_first[r] : status.fault_last[r];
                fr.type      = data[0];
                fr.state     = data[1];
                fr.count     = data[2];
                fr.run_days  = data[3];
                fr.run_hours = data[4];
                fr.run_sec   = data[5];
                fr.sys_days  = data[6];
                fr.sys_hours = data[7];
                fr.tamb_c = AdcToFloat(data[8], 0.01f, 0.0f) - 273.15f;
                fr.trej_c = AdcToFloat(data[9], -0.0344f, 12.537f) - 273.15f;
                fr.tcsw_k = AdcToFloat(data[10], -0.01559f, 5.814f);
                fr.tcsn_k = AdcToFloat(data[11], -0.46f, 38.38f);
                fr.vin_vdc = AdcToFloat(data[12], 0.075f, 0.0f);
                fr.vm_vrms = AdcToFloat(data[13], 0.075f, 0.0f);
                fr.im_arms = AdcToFloat(data[14], 0.1f, 0.0f);
                fr.ilna_ma = AdcToFloat(data[15], 0.01f, 0.0f);
                return true;
            }
        }
        if (op == L"GT" && lc == L"ST" && data.size() >= 1)
        {
            // data[0..6] = recorded flags (7 rows incl. Duty).
            // (ModelFaultStatusVer2: SizeFault = 8, ActvPos = 7; faultRow maps type -> row).
            status.fault_flags = data;
            status.active_fault_index = data.size() >= 8 ? data[7] : -1;
            status.active_faults = (status.active_fault_index >= 0) ? 1 : 0;
            return true;
        }
    }
    else if (tag == L"SY")
    {
        if (op == L"GT" && lc == L"ST" && data.size() >= 2)
        {
            status.bootups = data[0];
            return true;
        }
        if (op == L"OK")
        {
            status.connected = true;
            return true;
        }
        if (op == L"GT" && lc == L"PR" && data.size() >= 6)
        {
            wchar_t buf[64];
            swprintf_s(buf, L"%d.%d.%d", data[0], data[1], data[2]);
            status.firmware_version = buf;
            swprintf_s(buf, L"%d/%d/%d", data[3], data[4], data[5]);
            status.firmware_date = buf;
            return true;
        }
    }

    return false;
}

} // namespace sti
