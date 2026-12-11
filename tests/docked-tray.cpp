#include "../windows-oct-dock.cpp"

#include <cstdio>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>

void RenderLayout() {
    auto deadline = GetTickCount64() + 500;
    do {
        MSG message;
        while (GetTickCount64() < deadline && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        Sleep(10);
    } while (GetTickCount64() < deadline);
}

int TestDockedTray(wuxc::Canvas const& root) {
    wuxc::Canvas panel;
    panel.Width(1000);
    panel.Height(80);
    wuxc::Canvas::SetLeft(panel, 20);
    root.Children().Append(panel);

    wuxc::Grid row;
    panel.Children().Append(row);

    wuxc::Canvas trayHost;
    wuxc::Canvas::SetLeft(trayHost, 80);
    panel.Children().Append(trayHost);

    wuxc::Canvas traySlot;
    wuxc::Canvas::SetLeft(traySlot, 550);
    trayHost.Children().Append(traySlot);

    wuxc::Grid tray;
    tray.Width(240);
    tray.Height(80);
    wuxc::Canvas::SetLeft(tray, 50);  // The tray starts at x=700 inside the island.
    traySlot.Children().Append(tray);
    RenderLayout();

    auto frameVisual = wuxh::ElementCompositionPreview::GetElementVisual(root);
    auto slotVisual = wuxh::ElementCompositionPreview::GetElementVisual(traySlot);
    slotVisual.ParentForTransform(frameVisual);

    g_settings.tray = Show::Dock;
    g_size.dividerSpace = 20;
    g_trayFrames.push_back({winrt::make_weak(tray.as<wux::FrameworkElement>()),
                            false, false, false, true});

    Plate plate;
    plate.frame = winrt::make_weak(root.as<wux::FrameworkElement>());
    plate.panel = winrt::make_weak(panel.as<wuxc::Panel>());
    plate.row = winrt::make_weak(row.as<wux::UIElement>());
    plate.trayDivider = wuxc::Border();
    plate.baseLeft = 100;

    for (int layoutPass = 1; layoutPass <= 2; ++layoutPass) {
        plate.baseWidth = 490;
        MeasureDockedTray(plate, 10);
        PlaceDockedTray(plate);
        RenderLayout();

        if (slotVisual.ParentForTransform()) {
            std::fprintf(stderr, "Layout pass %d: tray still skips its layout parent\n", layoutPass);
            return 1;
        }
        wf::Numerics::float3 translation{};
        wuxh::ElementCompositionPreview::GetElementVisual(tray).Properties().TryGetVector3(
            L"Translation", translation);
        float left = 700 + translation.x;
        if (std::fabs(left - 620) > 0.25f) {
            std::fprintf(stderr, "Layout pass %d: expected tray at x=620, got x=%.1f\n",
                         layoutPass, left);
            return 1;
        }
    }

    slotVisual.ParentForTransform(frameVisual);
    tray.Width(242);
    root.UpdateLayout();
    RenderLayout();
    if (slotVisual.ParentForTransform()) {
        std::fputs("Tray switched back to the alternate parent after layout\n", stderr);
        return 1;
    }

    auto properties = wuxh::ElementCompositionPreview::GetElementVisual(tray).Properties();
    wf::Numerics::float3 beforeHide{}, afterHide{};
    properties.TryGetVector3(L"Translation", beforeHide);
    plate.hideY = 30;
    SetTranslation(panel, 0, plate.hideY);
    PlaceDockedTray(plate);
    properties.TryGetVector3(L"Translation", afterHide);
    if (std::fabs(beforeHide.y - afterHide.y) > 0.25f) {
        std::fputs("The tray's slide was applied again inside the sliding panel\n", stderr);
        return 1;
    }

    g_settings.tray = Show::Visible;
    MeasureDockedTray(plate, 10);
    if (slotVisual.ParentForTransform() != frameVisual) {
        std::fputs("Tray did not recover its Windows transform parent after leaving the dock\n", stderr);
        return 1;
    }
    std::puts("Tray stays at x=620, keeps its layout parent, and restores the Windows override on exit");
    return 0;
}

int main() {
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        auto manager = wuxh::WindowsXamlManager::InitializeForCurrentThread();
        constexpr int width = 1200;
        constexpr int height = 90;
        int offscreen = GetSystemMetrics(SM_XVIRTUALSCREEN) - width;
        HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"Static", L"Dock layout test", WS_POPUP,
                                      offscreen, 0, width, height,
                                      nullptr, nullptr, nullptr, nullptr);
        if (!window) winrt::throw_last_error();
        wuxh::DesktopWindowXamlSource island;
        auto native = island.as<IDesktopWindowXamlSourceNative>();
        winrt::check_hresult(native->AttachToWindow(window));
        HWND child;
        winrt::check_hresult(native->get_WindowHandle(&child));
        wuxc::Canvas root;
        island.Content(root);
        if (!SetWindowPos(child, nullptr, 0, 0, width, height,
                          SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW)) {
            winrt::throw_last_error();
        }
        ShowWindow(window, SW_SHOWNOACTIVATE);
        int result = TestDockedTray(root);
        g_trayFrames.clear();
        island.Close();
        DestroyWindow(window);
        manager.Close();
        return result;
    } catch (winrt::hresult_error const& error) {
        std::fprintf(stderr, "XAML test setup failed: %s\n", winrt::to_string(error.message()).c_str());
        return 2;
    }
}
