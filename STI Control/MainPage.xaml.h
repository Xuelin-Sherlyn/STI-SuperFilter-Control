#pragma once

#include "MainPage.g.h"
#include "sti_protocol.h"
#include "sti_session.h"
#include <functional>

namespace winrt::STI_Control::implementation
{
    struct MainPage : MainPageT<MainPage>
    {
        MainPage();

        void OnOpenClick(winrt::Windows::Foundation::IInspectable const&,
                         Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetTempClick(winrt::Windows::Foundation::IInspectable const&,
                            Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetPowerClick(winrt::Windows::Foundation::IInspectable const&,
                             Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnStartClick(winrt::Windows::Foundation::IInspectable const&,
                          Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnStopClick(winrt::Windows::Foundation::IInspectable const&,
                         Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnClearClick(winrt::Windows::Foundation::IInspectable const&,
                          Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnPortComboOpened(winrt::Windows::Foundation::IInspectable const&,
                               winrt::Windows::Foundation::IInspectable const&);
        void OnModeAutoChecked(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnModeManualChecked(winrt::Windows::Foundation::IInspectable const&,
                                 Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnClearFaultsClick(winrt::Windows::Foundation::IInspectable const&,
                                Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnApplyStateClick(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetFreqClick(winrt::Windows::Foundation::IInspectable const&,
                            Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetRelayClick(winrt::Windows::Foundation::IInspectable const&,
                             Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetLedClick(winrt::Windows::Foundation::IInspectable const&,
                           Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnSetCdPowerClick(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAutoFreqChanged(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnManufacturingClick(winrt::Windows::Foundation::IInspectable const&,
                                  Microsoft::UI::Xaml::RoutedEventArgs const&);

    public:
        static std::wstring ConfigPath();
        // Stop the UI refresh timer (called from MainWindow::Closed).
        void StopPolling();
        void LoadConfig();
        void SaveConfig();
    private:
        void Send(const std::wstring& msg);
        void Log(const std::wstring& dir, const std::wstring& text);
        void AppendLog(const std::wstring& line);
        void RefreshUi();
        void StartPolling();
        void OnLineReceived(const std::wstring& line);

        // Rolling history for the chart.
        static constexpr size_t kHistory = 240;
        std::vector<float> m_tempHistory;
        std::vector<float> m_powerHistory;
        std::vector<float> m_trejHistory;
        std::vector<float> m_phaseHistory;
        void UpdateChart();

        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{ nullptr };
        int m_lastLed1 = -1;
        int m_lastRelay = -1;
        bool m_lastAutoFreq = false;
        int m_lastMode = -1;
        int m_lastState = -1;
        float m_lastCdPower = -1.0f;
        int m_lastLed2 = -1;
        bool m_suppressLedSync = false;
        bool m_suppressModeSync = false;
        bool m_loadingConfig = false;
    };
}

namespace winrt::STI_Control::factory_implementation
{
    struct MainPage : MainPageT<MainPage, implementation::MainPage>
    {
    };
}
