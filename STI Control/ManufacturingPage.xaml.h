#pragma once

#include "ManufacturingPage.g.h"
#include <chrono>

namespace winrt::STI_Control::implementation
{
    struct ManufacturingPage : ManufacturingPageT<ManufacturingPage>
    {
        ManufacturingPage();

        void OnBackClick(winrt::Windows::Foundation::IInspectable const&,
                         Microsoft::UI::Xaml::RoutedEventArgs const&);
        // Stop the 100ms refresh timer (called from MainWindow::Closed).
        void StopRefresh();
        void OnMfgSetPowerClick(winrt::Windows::Foundation::IInspectable const&,
                                Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetFreqClick(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetTempClick(winrt::Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetPBoundsClick(winrt::Windows::Foundation::IInspectable const&,
                                  Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetTempBoundsClick(winrt::Windows::Foundation::IInspectable const&,
                                     Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetLnaBoundsClick(winrt::Windows::Foundation::IInspectable const&,
                                    Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetTempCoefClick(winrt::Windows::Foundation::IInspectable const&,
                                   Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetPowerCoefClick(winrt::Windows::Foundation::IInspectable const&,
                                    Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetFreqCoefClick(winrt::Windows::Foundation::IInspectable const&,
                                   Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetCooldownClick(winrt::Windows::Foundation::IInspectable const&,
                                   Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetLimitsClick(winrt::Windows::Foundation::IInspectable const&,
                                 Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnMfgSetPhaseLimitClick(winrt::Windows::Foundation::IInspectable const&,
                                     Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        void Refresh();
        void StartRefresh();
        // After a Set, do not let the device readback overwrite the boxes for a while.
        void HoldBoxes(int ms);
        enum class BoxKind { Power, Freq, Temp, Bounds, TempBounds, LnaBounds, TempCoef, PowerCoef, FreqCoef, Cooldown };
        void ScheduleReadback(int ms, const std::wstring& getMsg, BoxKind kind);
        void ApplyReadback(BoxKind kind);
        std::chrono::steady_clock::time_point m_holdBoxesUntil{};
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer{ nullptr };
    };
}

namespace winrt::STI_Control::factory_implementation
{
    struct ManufacturingPage : ManufacturingPageT<ManufacturingPage, implementation::ManufacturingPage>
    {
    };
}
