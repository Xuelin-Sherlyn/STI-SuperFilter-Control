#pragma once

#include "MainWindow.g.h"
#include "MainPage.xaml.h"
#include "ManufacturingPage.xaml.h"

namespace winrt::STI_Control::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();
        ~MainWindow();

        winrt::hstring mTitle() { return L"STI SuperFilter Control"; };

        // Page switching without Frame navigation (keeps both pages alive).
        static void ShowMainPageStatic() { if (auto s = s_instance.get()) s->ShowMainPage(); }
        static void ShowManufacturingPageStatic() { if (auto s = s_instance.get()) s->ShowManufacturingPage(); }

    private:
        void InitializeTitleBar();
        void UpdateTitleBarTheme();
        void ShowMainPage();
        void ShowManufacturingPage();

        static winrt::weak_ref<winrt::STI_Control::implementation::MainWindow> s_instance;
        winrt::STI_Control::MainPage m_mainPage{ nullptr };
        winrt::STI_Control::ManufacturingPage m_mfgPage{ nullptr };
    };
}

namespace winrt::STI_Control::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
