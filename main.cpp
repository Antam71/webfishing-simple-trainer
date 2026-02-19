#include <windows.h>
#include <vector>
#include <d3d11.h>
#include <TlHelp32.h>

// LIBRARIES
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

// --- GLOBALS (Simplified) ---
uintptr_t moduleBase = 0;
ID3D11Device* g_pd3dDevice = NULL;
ID3D11DeviceContext* g_pd3dDeviceContext = NULL;
IDXGISwapChain* g_pSwapChain = NULL;
ID3D11RenderTargetView* g_mainRenderTargetView = NULL;

// In a DLL, we can just use direct pointers!
uintptr_t GetPlayerBase() {
    // v1.12 Pointer Chain: webfishing.exe + 0278E178 -> 78, 18, 108, 10, 58, 20, 0
    uintptr_t addr = *(uintptr_t*)(moduleBase + 0x0278E178);
    if (!addr) return 0;

    std::vector<unsigned int> offsets = { 0x78, 0x18, 0x108, 0x10, 0x58, 0x20 };
    for (unsigned int o : offsets) {
        addr = *(uintptr_t*)(addr + o);
        if (!addr) return 0;
    }
    return addr + 0x0; // The final offset is 0
}

void RenderTrainerUI(bool* p_open) {
    ImGui::Begin("WEBFISHING INTERNAL v1.12", p_open, ImGuiWindowFlags_AlwaysAutoResize);

    uintptr_t pBase = GetPlayerBase();
    if (!pBase) {
        ImGui::TextColored(ImVec4(1, 1, 0, 1), "WAITING FOR WORLD LOAD...");
    }
    else {
        ImGui::Text("STATUS: INJECTED & ACTIVE");
        ImGui::Separator();

        static double money = 1000000.0;
        ImGui::InputDouble("Money", &money);
        if (ImGui::Button("Set Money")) {
            *(double*)(pBase + 0xC8) = money;
        }

        if (ImGui::Button("Max Rod (99)")) {
            *(int*)(pBase + 0x290) = 99;
            *(int*)(pBase + 0x2C0) = 99;
        }

        if (ImGui::Button("999 Bait")) {
            *(int*)(pBase + 0x368) = 999;
        }
    }

    ImGui::End();
}

// Standard Win32 Window Logic
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    if (msg == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

// THE MAIN THREAD
DWORD WINAPI MainThread(HMODULE hModule) {
    moduleBase = (uintptr_t)GetModuleHandle(L"webfishing.exe");

    // Create a hidden window for ImGui to live in
    WNDCLASSEX wc = { sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L, hModule, NULL, NULL, NULL, NULL, L"InternalTrainer", NULL };
    RegisterClassEx(&wc);
    HWND hwnd = CreateWindow(wc.lpszClassName, L"WEBFISHING MENU", WS_OVERLAPPEDWINDOW, 100, 100, 450, 350, NULL, NULL, wc.hInstance, NULL);

    // DX11 Init
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, NULL, &g_pd3dDeviceContext);

    ID3D11Texture2D* pBackBuffer; g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, NULL, &g_mainRenderTargetView);
    pBackBuffer->Release();

    IMGUI_CHECKVERSION(); ImGui::CreateContext();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    ShowWindow(hwnd, SW_SHOWDEFAULT);

    bool running = true;
    while (running) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg); DispatchMessage(&msg);
            if (msg.message == WM_QUIT) running = false;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        RenderTrainerUI(&running);

        ImGui::Render();
        const float clear_color[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, NULL);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);

        if (GetAsyncKeyState(VK_END) & 1) running = false; // Press END to uninject
    }

    // Cleanup and Eject
    ImGui_ImplDX11_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext();
    FreeLibraryAndExitThread(hModule, 0);
    return 0;
}

// DLL ENTRY POINT
BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)MainThread, hModule, 0, NULL);
    }
    return TRUE;
}
