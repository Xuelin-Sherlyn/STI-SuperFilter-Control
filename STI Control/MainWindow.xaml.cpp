#include "pch.h"
#include "MainWindow.xaml.h"
#include "sti_session.h"

#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#include <microsoft.ui.xaml.window.h>
#include <winrt/Microsoft.UI.Windowing.h>
#endif
#include <winrt/Windows.UI.Xaml.Interop.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Windowing;
using namespace Microsoft::UI::Xaml::Controls;

namespace winrt::STI_Control::implementation
{
    winrt::weak_ref<winrt::STI_Control::implementation::MainWindow> MainWindow::s_instance{ nullptr };

    MainWindow::MainWindow()
    {
        InitializeComponent();
        InitializeTitleBar();

        s_instance = get_weak();

        // Own both pages so page switches do not destroy the measuring state.
        m_mainPage = winrt::make_self<MainPage>().as<winrt::STI_Control::MainPage>();
        m_mfgPage = winrt::make_self<ManufacturingPage>().as<winrt::STI_Control::ManufacturingPage>();

        ShowMainPage();

        Closed([this](auto&&, auto&&)
        {
            // Shut the serial session down first: it must not depend on
            // whether saving page settings succeeds.
            sti::Session::Instance().Close();

            // Stop the UI timers of both pages before the XAML tree is torn
            // down: a still-running timer would touch already-destroyed XAML.
            if (m_mainPage)
            {
                auto mp = winrt::get_self<winrt::STI_Control::implementation::MainPage>(m_mainPage);
                if (mp)
                {
                    mp->StopPolling();
                    mp->SaveConfig();
                }
            }
            if (m_mfgPage)
            {
                auto mfg = winrt::get_self<winrt::STI_Control::implementation::ManufacturingPage>(m_mfgPage);
                if (mfg) mfg->StopRefresh();
            }

            // Detach the pages from the XAML tree while it is still alive, so
            // neither of them is destroyed later during App/Window teardown.
            MainContent().Content(nullptr);
            m_mainPage = nullptr;
            m_mfgPage = nullptr;
        });
    }

    MainWindow::~MainWindow()
    {
        sti::Session::Instance().Close();   // belt-and-braces: Closed may not run on some exit paths
        s_instance = nullptr;
    }

    void MainWindow::ShowMainPage()
    {
        if (m_mainPage) MainContent().Content(m_mainPage);
    }

    void MainWindow::ShowManufacturingPage()
    {
        if (m_mfgPage) MainContent().Content(m_mfgPage);
    }

    void MainWindow::InitializeTitleBar()
    {
        Window window = this->try_as<Window>();
        if (!window) return;
        window.ExtendsContentIntoTitleBar(true);
        window.SetTitleBar(AppTitleBar());

        if (AppWindowTitleBar::IsCustomizationSupported())
        {
            auto appWindow = this->AppWindow();
            auto titleBar = appWindow.TitleBar();

            auto transparent = winrt::Windows::UI::Colors::Transparent();
            titleBar.ButtonBackgroundColor(transparent);
            titleBar.ButtonInactiveBackgroundColor(transparent);

            UpdateTitleBarTheme();

            if (auto root = window.Content().try_as<FrameworkElement>())
            {
                root.ActualThemeChanged([this](FrameworkElement const&, IInspectable const&)
                {
                    UpdateTitleBarTheme();
                });
            }
        }
    }

    void MainWindow::UpdateTitleBarTheme()
    {
        Window window = this->try_as<Window>();
        if (!window) return;
        auto root = window.Content().try_as<FrameworkElement>();
        if (!root) return;

        auto appWindow = this->AppWindow();
        auto titleBar = appWindow.TitleBar();
        if (!AppWindowTitleBar::IsCustomizationSupported()) return;

        auto isDark = (root.ActualTheme() == ElementTheme::Dark);
        auto fg = isDark ? winrt::Windows::UI::Colors::White() : winrt::Windows::UI::Colors::Black();

        titleBar.ButtonForegroundColor(fg);
        titleBar.ButtonHoverForegroundColor(fg);
        titleBar.ButtonPressedForegroundColor(fg);
        titleBar.ButtonHoverBackgroundColor(winrt::Windows::UI::Colors::Transparent());
        titleBar.ButtonPressedBackgroundColor(isDark
            ? winrt::Windows::UI::Color{ 0x22, 0xFF, 0xFF, 0xFF }
            : winrt::Windows::UI::Color{ 0x22, 0x00, 0x00, 0x00 });
        titleBar.ButtonInactiveForegroundColor(isDark
            ? winrt::Windows::UI::Color{ 0x88, 0xFF, 0xFF, 0xFF }
            : winrt::Windows::UI::Color{ 0x88, 0x00, 0x00, 0x00 });
        titleBar.ButtonInactiveBackgroundColor(winrt::Windows::UI::Colors::Transparent());
        titleBar.ButtonBackgroundColor(winrt::Windows::UI::Colors::Transparent());
    }
}
