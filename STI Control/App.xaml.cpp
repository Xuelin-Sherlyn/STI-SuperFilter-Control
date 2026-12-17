#include "pch.h"
#include "resource.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include <microsoft.ui.xaml.window.h>
#include <winrt/Microsoft.Windows.AppNotifications.h>
#include <winrt/Microsoft.UI.Windowing.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::Windows::AppNotifications;

// To learn more about WinUI, the WinUI project structure,
// and more about our project templates, see: http://aka.ms/winui-project-info.

namespace winrt::STI_Control::implementation
{
    /// <summary>
    /// Initializes the singleton application object.  This is the first line of authored code
    /// executed, and as such is the logical equivalent of main() or WinMain().
    /// </summary>
    App::App()
    {
        // Xaml objects should not call InitializeComponent during construction.
        // See https://github.com/microsoft/cppwinrt/tree/master/nuget#initializecomponent

#if defined _DEBUG && !defined DISABLE_XAML_GENERATED_BREAK_ON_UNHANDLED_EXCEPTION
        UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& e)
        {
            if (IsDebuggerPresent())
            {
                auto errorMessage = e.Message();
                __debugbreak();
            }
        });
#endif
    }

    /// <summary>
    Window App::window{ nullptr };

    /// Invoked when the application is launched.
    /// </summary>
    /// <param name="e">Details about the launch request and process.</param>
    void App::OnLaunched([[maybe_unused]] LaunchActivatedEventArgs const& e)
    {
        window = make<MainWindow>();
        window.Activate();
        m_hWnd = GetMainWindowHwndHandle();
        setMainWindowIcon(m_hWnd);

        // Give the window a bit more room: the stop/start row must not be
        // clipped at the default size.
        {
            auto appWindow = window.AppWindow();
            auto size = appWindow.Size();
            appWindow.Resize({ size.Width, size.Height + 150 });
        }

        CenterWindowOnScreen(m_hWnd);
    }

    HWND App::GetMainWindowHwndHandle()
    {
        auto windowNative{ App::window.try_as<::IWindowNative>() };
        HWND hWnd{ nullptr };
        if (!windowNative || FAILED(windowNative->get_WindowHandle(&hWnd)))
            return 0;
        return hWnd;
    }

    void App::setMainWindowIcon(HWND hWnd)
    {
        if (hWnd != NULL)
        {
            HICON hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_ICON1));
            SendMessageW(hWnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
            SendMessageW(hWnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
        }
        else
            return;
    }

    void App::CenterWindowOnScreen(HWND hWnd)
    {
        if (!hWnd) return;

        // 获取窗口所在的显示器
        HMONITOR hMonitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo = { sizeof(monitorInfo) };

        if (!GetMonitorInfo(hMonitor, &monitorInfo)) {
            // 失败时回退到主显示器
            monitorInfo.rcWork = {
                0, 0,
                GetSystemMetrics(SM_CXSCREEN),
                GetSystemMetrics(SM_CYSCREEN)
            };
        }

        // 获取工作区域（排除任务栏）
        RECT workArea = monitorInfo.rcWork;
        int workWidth = workArea.right - workArea.left;
        int workHeight = workArea.bottom - workArea.top;

        // 获取窗口尺寸
        RECT windowRect;
        GetWindowRect(hWnd, &windowRect);
        int windowWidth = windowRect.right - windowRect.left;
        int windowHeight = windowRect.bottom - windowRect.top;

        // 计算居中位置（在工作区域内）
        int x = workArea.left + (workWidth - windowWidth) / 2;
        int y = workArea.top + (workHeight - windowHeight) / 2;

        // 设置窗口位置
        SetWindowPos(
            hWnd,
            nullptr,
            x, y,
            0, 0,
            SWP_NOSIZE | SWP_NOZORDER
        );
    }
}
