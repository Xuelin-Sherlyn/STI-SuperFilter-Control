#pragma once

#include <cstdint>
#include <string>
#include <vector>

// STI SuperFilter serial protocol, ported from the decompiled Java app.
//
// Physical layer : UART 19200 8N1, no flow control
// Frame format   : mini-XML terminated by CR LF
//                  <NAME OP="GT" LC="MS"/>
//                  <NAME OP="ST" LC="SM">0001 0002</NAME>
// Tag names      : 2 ASCII chars packed high byte first
// Data           : hexadecimal, space separated

namespace sti
{

// ---- Tag names (2 chars) ----
constexpr uint16_t kTagSystem = 21337;   // SY
constexpr uint16_t kTagTemp   = 21584;   // TP
constexpr uint16_t kTagPower  = 20567;   // PW
constexpr uint16_t kTagPwm    = 19780;   // MD
constexpr uint16_t kTagFault  = 17996;   // FL
constexpr uint16_t kTagRelay  = 21068;   // RL
constexpr uint16_t kTagLed    = 19524;   // LD
constexpr uint16_t kTagTime   = 21581;   // TM

// ---- Operations ----
constexpr uint16_t kOpGet   = 18260;   // GT
constexpr uint16_t kOpSet   = 21332;   // ST
constexpr uint16_t kOpClear = 17228;   // CL
constexpr uint16_t kOpReset = 21075;   // RS
constexpr uint16_t kOpOk    = 20299;   // OK

// ---- Attributes ----
constexpr uint16_t kAttOper = 20304;   // OP
constexpr uint16_t kAttLoca = 19523;   // LC

// ---- Locations ----
constexpr uint16_t kLocState  = 21325;   // SM
constexpr uint16_t kLocSetPt  = 21328;   // SP
constexpr uint16_t kLocStatus = 21332;   // ST
constexpr uint16_t kLocMeas   = 19795;   // MS
constexpr uint16_t kLocProg   = 20562;   // PR
constexpr uint16_t kLocEeprom = 17744;   // EP
constexpr uint16_t kLocComm   = 21315;   // SC
constexpr uint16_t kLocSystem = 21337;   // SY
constexpr uint16_t kLocCooler = 17228;   // CL
constexpr uint16_t kLocCoeff  = 17222;   // CF
constexpr uint16_t kLocBound  = 16974;   // BN
constexpr uint16_t kLocLimitU = 19533;   // LM
constexpr uint16_t kLocLimitL = 19534;   // LN
constexpr uint16_t kLocRun    = 17234;   // CR
constexpr uint16_t kLocTable  = 17236;   // CT
constexpr uint16_t kLocAcc    = 16707;   // AC

// ---- State machine ----
enum class Mode : uint16_t { Auto = 0, Manual = 1 };
enum class State : uint16_t
{
    Initial = 0,
    Cooldown = 1,
    Regulate = 2,
    Bypass = 3,
    Shutdown = 4
};

extern const wchar_t* const kModeNames[];
extern const wchar_t* const kStateNames[];

// ---- ADC conversion ----
constexpr float kAdcFullScale = 32768.0f;
constexpr float kAdcRef       = 5.0f;

float   AdcToFloat(int16_t v, float gain, float offset);
int16_t FloatToAdc(float v, float gain, float offset);
float   AdcToFloatSqrd(int16_t v, float scale);
int16_t FloatToAdcSqrd(float v, float scale);
uint16_t PeriodToAdc(float freq, float fdsp);
float AdcToFloatGain(int16_t value, float gain);
int16_t FloatToAdcGain(float value, float gain);
int16_t FloatToAdcConstant(float value, float kgain, float gain, float offset);
float AdcToFloatConstant(int16_t value, float kgain, float gain, float offset);
float   AdcToPeriod(uint16_t period, float fdsp);

constexpr float kGainTcsn = -0.46f;
constexpr float kOffTcsn  = 38.38f;
constexpr float kGainTcsw = -0.01559f;
constexpr float kOffTcsw  = 5.814f;
constexpr float kGainTrej = -0.0344f;
constexpr float kOffTrej  = 12.537f;
constexpr float kGainTamb = 0.01f;
constexpr float kOffTamb  = 0.0f;
constexpr float kGainVin  = 0.075f;
constexpr float kGainPm   = 0.0075f;
constexpr float kGainIm   = 0.1f;
constexpr float kGainIlna = 0.01f;

constexpr float kCelsiusOffset = 273.15f;
constexpr float kFdspNominal   = 29491200.0f;

// ---- Request builders ----
std::wstring WordToString(uint16_t word);
std::wstring BuildGet(uint16_t name, uint16_t loca);
std::wstring BuildSet(uint16_t name, uint16_t loca, const int16_t* data, size_t count);
std::wstring BuildClear(uint16_t name, uint16_t loca);
std::wstring BuildClearData(uint16_t name, uint16_t loca, const int16_t* data, size_t count);

std::wstring GetState();
std::wstring GetTempMeas();
std::wstring GetTempSetPt();
std::wstring GetPowerMeas();
std::wstring GetPowerSetPt();
std::wstring GetPwmMeas();
std::wstring GetPwmSp();

std::wstring SetState(Mode mode, State state);
std::wstring SetTemperature(float kelvin);
std::wstring SetPower(float watts);
std::wstring SetAutoFreq(bool on);
std::wstring SetPowerBounds(float pmMin, float pmMax, float vinMin, float vinMax,
                            float zmMin, float zmMax, float perrMin, float perrMax);
std::wstring SetTempBounds(float tcsnMin, float tcsnMax, float tcswMin, float tcswMax,
                           float trejMin, float trejMax, float tambMin, float tambMax,
                           float terrMin, float terrMax);
std::wstring SetLnaBounds(float intMin, float intMax, float extMin, float extMax);
std::wstring SetTempCoef(int16_t kxu, int16_t sxu, int16_t kxl, int16_t sxl);
std::wstring SetPowerCoef(int16_t ki, int16_t ci, int16_t kv, int16_t cv);
std::wstring SetCoolerCoef(const int16_t* d6);
std::wstring SetCoolerCoefConverted(float w2, float w1, float w0, float t2, float t1, float t0, float fdsp);
std::wstring SetCooldownTable(const int16_t* d5);
std::wstring SetCoolerLimit(float pmin, float pmax, float vmin, float vmax, float tmin, float tmax);
std::wstring SetPhaseLimit(float pmin, float pmax, float angMin, float angMax);

// ---- Fault record (FL GT <tag>) ----
struct FaultRecord
{
    int16_t type = -1;         // fault type index (see kFaultRecordTypes)
    int16_t state = -1;        // operating state at the fault
    int16_t count = 0;         // fault count (0 = no record)
    int16_t run_days = 0, run_hours = 0, run_sec = 0;
    int16_t sys_days = 0, sys_hours = 0;
    float   tamb_c = 0.0f, trej_c = 0.0f, tcsw_k = 0.0f, tcsn_k = 0.0f;
    float   vin_vdc = 0.0f, vm_vrms = 0.0f, im_arms = 0.0f, ilna_ma = 0.0f;
};

// ---- Decoded status ----
struct Status
{
    float tcsn_k = 0.0f;
    float tcsw_k = 0.0f;
    float trej_c = 0.0f;
    float tamb_c = 0.0f;

    float pm_w = 0.0f;
    float ps_w = 0.0f;
    float vm_vrms = 0.0f;
    float im_arms = 0.0f;
    float vin_vdc = 0.0f;
    float gpwm_pct = 0.0f;
    float kpwm_pct = 0.0f;
    float zm_ohm = 1000.0f;

    float freq_hz = 0.0f;
    float fdsp_hz = 0.0f;

    Mode  mode = Mode::Auto;
    State state = State::Shutdown;
    bool  cooler_enabled = false;
    int   active_faults = 0;
    bool  connected = false;
    std::vector<int16_t> fault_flags;
    int   active_fault_index = -1;
    FaultRecord fault_first[7];      // [0]=Pm [1]=Tcsw [2]=Trej [3]=Tcsn [4]=Ilna [5]=Vin [6]=Duty
    FaultRecord fault_last[7];
    float ci = 0.0f;
    int16_t pwr_cf_raw[4] = { 0, 0, 0, 0 };   // PW CF raw: ki, ci, kv, cv
    float ki = 0.0f;
    float phase_deg = 0.0f;
    float irms_arms = 0.0f;
    float tcsn_min = 0.0f, tcsn_max = 0.0f;
    float tcsw_min = 0.0f, tcsw_max = 0.0f;
    float trej_min = 0.0f, trej_max = 0.0f;
    float tamb_min = 0.0f, tamb_max = 0.0f;
    float pmin_w = 0.0f, pmax_w = 0.0f;
    float freq_min = 0.0f, freq_max = 0.0f;
    // Cooler frequency coefficients (MD CF, 6 raw shorts)
    float mdcf_raw[6] = { 0, 0, 0, 0, 0, 0 };
    float terr_min = 0.0f, terr_max = 0.0f;
    float vin_min = 0.0f, vin_max = 0.0f;
    float zm_min = 0.0f, zm_max = 0.0f;
    float perr_min = 0.0f, perr_max = 0.0f;
    std::wstring firmware_version;
    std::wstring firmware_date;

    // Extended measurements
    float power_error_w = 0.0f;
    float lna_internal_a = 0.0f;
    float lna_external_a = 0.0f;
    float kv = 0.0f;
    float cv = 0.0f;
    int   relay_status = 0;
    int   led_status = 0;
    int   led_status2 = 0;
    int   run_hours = 0;
    int   accum_hours = 0;
    int   bootups = 0;
    // System status flags
    int   sys_lna_power = 0;
    int   sys_pwr_reg = 0;
    int   sys_pwr_active = 0;
    int   sys_pwr_duty = 0;
    int   sys_pwr_drive = 0;
    int   sys_auto_freq = 0;
    int   sys_tmpr_reg = 0;
    int   sys_tcsn_out = 0;
    int   sys_tcsw_out = 0;
    int   sys_trej_out = 0;
    int   sys_tamb_out = 0;
    int   cd_trej2 = 0, cd_trej1 = 0, cd_tcsw2 = 0, cd_tcsw1 = 0, cd_power = 0;
    // Cooler limit coefficients (PW LM/LN)
    float ktrej_lim = 0.0f, ctrej_lim = 0.0f;
    float kvin_lim = 0.0f, cvin_lim = 0.0f;
    float kph_lim = 0.0f, cph_lim = 0.0f;
    // Cooler loop setpoints (PW BN) - reuse pmin_w/pmax_w
    // LNA bounds (RL BN)
    float lna_min = 0.0f, lna_max = 0.0f;
    float lna_ext_min = 0.0f, lna_ext_max = 0.0f;
    // Temperature loop coefficients (TP CF)
    float tcoef0 = 0.0f, tcoef1 = 0.0f, tcoef2 = 0.0f, tcoef3 = 0.0f;
    // Fault record snapshot (FL GT <Frst/Last>)
    int   fr_type = -1;
    int   fr_state = -1;
    int   fr_count = 0;
    int   fr_run_days = 0, fr_run_hours = 0, fr_run_secs = 0;
    int   fr_acc_days = 0, fr_acc_hours = 0;
    float fr_tamb = 0.0f, fr_trej = 0.0f, fr_tcsw = 0.0f, fr_tcsn = 0.0f;
    float fr_vin = 0.0f, fr_vm = 0.0f, fr_im = 0.0f, fr_ilna = 0.0f;
    int   fw_crc = 0;
};

// Parse one line (no CR/LF). Returns true when the tag was understood.
bool DecodeTag(const std::wstring& line, Status& status);

} // namespace sti
