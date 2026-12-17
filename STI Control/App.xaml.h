#pragma once

#include "App.xaml.g.h"

namespace winrt::STI_Control::implementation
{
    struct App : AppT<App>
    {
        App();

        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

    private:
        static winrt::Microsoft::UI::Xaml::Window window;
        HWND m_hWnd = { nullptr };
    public:
        static HWND GetMainWindowHwndHandle();
        void setMainWindowIcon(HWND hWnd);
        void CenterWindowOnScreen(HWND hWnd);
    };
}
