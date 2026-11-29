#define CINTERFACE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <wchar.h>

#include "resource.h"
#include "EventToken.h"
#include "WebView2.h"

#define APP_DIR_NAME   L"BiorreactorSerpentin"
#define WINDOW_CLASS   L"BiorreactorSerpentinHostWnd"
#define WINDOW_TITLE   L"Biorreactor con serpent\u00edn helicoidal"
#define BG_COLOR_RGB   RGB(18, 18, 20)

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#define WM_WEBVIEW_FALLBACK (WM_APP + 1)

typedef HRESULT (STDAPICALLTYPE *PFN_CreateCoreWebView2EnvironmentWithOptions)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions *environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *environmentCreatedHandler);

typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(
    HWND hwnd,
    DWORD dwAttribute,
    LPCVOID pvAttribute,
    DWORD cbAttribute);

typedef BOOL (WINAPI *PFN_SetProcessDpiAwarenessContext)(HANDLE value);

/* Global state */
static HWND g_hwnd = NULL;
static HMODULE g_hWebView2Loader = NULL;
static HBRUSH g_hBgBrush = NULL;
static ICoreWebView2Controller *g_controller = NULL;
static ICoreWebView2 *g_webview = NULL;
static BOOL g_fallbackTriggered = FALSE;

static WCHAR g_appDir[MAX_PATH] = {0};
static WCHAR g_userDataDir[MAX_PATH] = {0};
static WCHAR g_htmlPath[MAX_PATH] = {0};
static WCHAR g_loaderPath[MAX_PATH] = {0};
static WCHAR g_browserProfileDir[MAX_PATH] = {0};

/* Forward declarations */
static void ResizeWebView(HWND hwnd);
static void LaunchBrowserFallback(void);

/* -------------------------------------------------------------------------
 * File & Resource Extraction
 * ------------------------------------------------------------------------- */
static BOOL EnsureDirectoryExists(const WCHAR *path) {
    int res = SHCreateDirectoryExW(NULL, path, NULL);
    return (res == ERROR_SUCCESS || res == ERROR_ALREADY_EXISTS || res == ERROR_FILE_EXISTS);
}

static BOOL ExtractResourceToFile(HINSTANCE hInst, WORD resId, const WCHAR *outPath) {
    HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return FALSE;

    DWORD resSize = SizeofResource(hInst, hRes);
    HGLOBAL hData = LoadResource(hInst, hRes);
    if (!hData) return FALSE;

    const void *pBytes = LockResource(hData);
    if (!pBytes || resSize == 0) return FALSE;

    /* Check existing file size before overwriting so in-use files are preserved */
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (GetFileAttributesExW(outPath, GetFileExInfoStandard, &fad)) {
        if (!(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            fad.nFileSizeHigh == 0 &&
            fad.nFileSizeLow == resSize) {
            return TRUE;
        }
    }

    HANDLE hFile = CreateFileW(
        outPath,
        GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);

    if (hFile == INVALID_HANDLE_VALUE) {
        /* If another instance holds the file open, tolerate existing file */
        if (GetFileAttributesExW(outPath, GetFileExInfoStandard, &fad)) {
            return TRUE;
        }
        return FALSE;
    }

    DWORD totalWritten = 0;
    const BYTE *ptr = (const BYTE *)pBytes;
    BOOL ok = TRUE;
    while (totalWritten < resSize) {
        DWORD written = 0;
        if (!WriteFile(hFile, ptr + totalWritten, resSize - totalWritten, &written, NULL)) {
            ok = FALSE;
            break;
        }
        totalWritten += written;
    }

    CloseHandle(hFile);
    return ok;
}

static BOOL PrepareLocalAssets(HINSTANCE hInst) {
    WCHAR localAppData[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, localAppData))) {
        if (GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH) == 0) {
            return FALSE;
        }
    }

    if (swprintf(g_appDir, MAX_PATH, L"%ls\\%ls", localAppData, APP_DIR_NAME) < 0) {
        return FALSE;
    }
    if (!EnsureDirectoryExists(g_appDir)) {
        return FALSE;
    }

    swprintf(g_userDataDir, MAX_PATH, L"%ls\\WebView2Data", g_appDir);
    swprintf(g_browserProfileDir, MAX_PATH, L"%ls\\BrowserProfile", g_appDir);
    swprintf(g_htmlPath, MAX_PATH, L"%ls\\BiorreactorSerpentin.html", g_appDir);
    swprintf(g_loaderPath, MAX_PATH, L"%ls\\WebView2Loader.dll", g_appDir);

    EnsureDirectoryExists(g_userDataDir);

    if (!ExtractResourceToFile(hInst, IDR_APP_HTML, g_htmlPath)) {
        return FALSE;
    }
    /* WebView2Loader.dll extraction failure is non-fatal: fallback can still run */
    ExtractResourceToFile(hInst, IDR_WEBVIEW2_LOADER, g_loaderPath);
    return TRUE;
}

/* -------------------------------------------------------------------------
 * DWM Dark Title Bar & DPI Helpers
 * ------------------------------------------------------------------------- */
static void EnableDarkTitleBar(HWND hwnd) {
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (!hDwm) return;

    PFN_DwmSetWindowAttribute pfnDwm =
        (PFN_DwmSetWindowAttribute)(void *)GetProcAddress(hDwm, "DwmSetWindowAttribute");
    if (pfnDwm) {
        BOOL dark = TRUE;
        if (FAILED(pfnDwm(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark)))) {
            /* Windows 10 pre-20H1 fallback attribute ID */
            pfnDwm(hwnd, 19, &dark, sizeof(dark));
        }
    }
    FreeLibrary(hDwm);
}

static void EnablePerMonitorDpiV2(void) {
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (!hUser32) return;
    PFN_SetProcessDpiAwarenessContext pfnDpi =
        (PFN_SetProcessDpiAwarenessContext)(void *)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
    if (pfnDpi) {
        /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 = (HANDLE)-4 */
        pfnDpi((HANDLE)(INT_PTR)-4);
    }
}

/* -------------------------------------------------------------------------
 * Fallback Launcher (Edge / Chrome --app mode, then ShellExecuteW)
 * ------------------------------------------------------------------------- */
static BOOL FileExistsW(const WCHAR *path) {
    DWORD attr = GetFileAttributesW(path);
    return (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY));
}

static BOOL FindDedicatedBrowser(WCHAR *outExe, DWORD maxChars) {
    WCHAR pf86[MAX_PATH] = {0};
    WCHAR pf64[MAX_PATH] = {0};
    WCHAR localApp[MAX_PATH] = {0};

    GetEnvironmentVariableW(L"ProgramFiles(x86)", pf86, MAX_PATH);
    GetEnvironmentVariableW(L"ProgramFiles", pf64, MAX_PATH);
    GetEnvironmentVariableW(L"LOCALAPPDATA", localApp, MAX_PATH);

    const WCHAR *candidates[6];
    WCHAR buf[6][MAX_PATH];
    int count = 0;

    if (pf86[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Microsoft\\Edge\\Application\\msedge.exe", pf86);
        candidates[count] = buf[count];
        count++;
    }
    if (pf64[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Microsoft\\Edge\\Application\\msedge.exe", pf64);
        candidates[count] = buf[count];
        count++;
    }
    if (localApp[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Microsoft\\Edge\\Application\\msedge.exe", localApp);
        candidates[count] = buf[count];
        count++;
    }
    if (pf64[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Google\\Chrome\\Application\\chrome.exe", pf64);
        candidates[count] = buf[count];
        count++;
    }
    if (pf86[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Google\\Chrome\\Application\\chrome.exe", pf86);
        candidates[count] = buf[count];
        count++;
    }
    if (localApp[0]) {
        swprintf(buf[count], MAX_PATH, L"%ls\\Google\\Chrome\\Application\\chrome.exe", localApp);
        candidates[count] = buf[count];
        count++;
    }

    for (int i = 0; i < count; i++) {
        if (FileExistsW(candidates[i])) {
            wcsncpy(outExe, candidates[i], maxChars - 1);
            outExe[maxChars - 1] = L'\0';
            return TRUE;
        }
    }

    if (SearchPathW(NULL, L"msedge.exe", NULL, maxChars, outExe, NULL) > 0) return TRUE;
    if (SearchPathW(NULL, L"chrome.exe", NULL, maxChars, outExe, NULL) > 0) return TRUE;
    return FALSE;
}

static void LaunchBrowserFallback(void) {
    if (g_fallbackTriggered) return;
    g_fallbackTriggered = TRUE;

    WCHAR fileUri[2048] = {0};
    DWORD uriLen = (DWORD)(sizeof(fileUri) / sizeof(fileUri[0]));
    if (FAILED(UrlCreateFromPathW(g_htmlPath, fileUri, &uriLen, 0))) {
        swprintf(fileUri, uriLen, L"file:///%ls", g_htmlPath);
    }

    WCHAR browserExe[MAX_PATH] = {0};
    BOOL launched = FALSE;

    if (FindDedicatedBrowser(browserExe, MAX_PATH)) {
        EnsureDirectoryExists(g_browserProfileDir);
        WCHAR cmdLine[4096] = {0};
        swprintf(
            cmdLine,
            sizeof(cmdLine) / sizeof(cmdLine[0]),
            L"\"%ls\" --app=\"%ls\" --user-data-dir=\"%ls\"",
            browserExe,
            fileUri,
            g_browserProfileDir);

        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si));
        ZeroMemory(&pi, sizeof(pi));
        si.cb = sizeof(si);

        if (CreateProcessW(
                browserExe,
                cmdLine,
                NULL,
                NULL,
                FALSE,
                0,
                NULL,
                g_appDir,
                &si,
                &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            launched = TRUE;
        }
    }

    if (!launched) {
        ShellExecuteW(NULL, L"open", g_htmlPath, NULL, g_appDir, SW_SHOWNORMAL);
    }

    if (g_hwnd) {
        PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
    } else {
        PostQuitMessage(0);
    }
}

/* -------------------------------------------------------------------------
 * WebView2 COM Handlers in Pure C (CINTERFACE + COBJMACROS)
 * ------------------------------------------------------------------------- */
typedef struct {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler iface;
    LONG refCount;
} ControllerCompletedHandler;

typedef struct {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler iface;
    LONG refCount;
} EnvironmentCompletedHandler;

static HRESULT STDMETHODCALLTYPE CtrlHandler_QueryInterface(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This,
    REFIID riid,
    void **ppvObject) {
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppvObject = This;
        ICoreWebView2CreateCoreWebView2ControllerCompletedHandler_AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE CtrlHandler_AddRef(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    ControllerCompletedHandler *self = (ControllerCompletedHandler *)This;
    return (ULONG)InterlockedIncrement(&self->refCount);
}

static ULONG STDMETHODCALLTYPE CtrlHandler_Release(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This) {
    ControllerCompletedHandler *self = (ControllerCompletedHandler *)This;
    return (ULONG)InterlockedDecrement(&self->refCount);
}

static HRESULT STDMETHODCALLTYPE CtrlHandler_Invoke(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This,
    HRESULT errorCode,
    ICoreWebView2Controller *controller) {
    (void)This;
    if (FAILED(errorCode) || !controller) {
        PostMessageW(g_hwnd, WM_WEBVIEW_FALLBACK, 0, 0);
        return S_OK;
    }

    g_controller = controller;
    ICoreWebView2Controller_AddRef(g_controller);

    if (SUCCEEDED(ICoreWebView2Controller_get_CoreWebView2(g_controller, &g_webview)) && g_webview) {
        ICoreWebView2Settings *settings = NULL;
        if (SUCCEEDED(ICoreWebView2_get_Settings(g_webview, &settings)) && settings) {
            ICoreWebView2Settings_put_IsScriptEnabled(settings, TRUE);
            ICoreWebView2Settings_put_AreDefaultScriptDialogsEnabled(settings, TRUE);
            ICoreWebView2Settings_put_AreDefaultContextMenusEnabled(settings, TRUE);
            ICoreWebView2Settings_put_IsStatusBarEnabled(settings, FALSE);
            ICoreWebView2Settings_put_IsZoomControlEnabled(settings, TRUE);
            ICoreWebView2Settings_Release(settings);
        }

        ResizeWebView(g_hwnd);
        ICoreWebView2Controller_put_IsVisible(g_controller, TRUE);

        WCHAR fileUri[2048] = {0};
        DWORD uriLen = (DWORD)(sizeof(fileUri) / sizeof(fileUri[0]));
        if (SUCCEEDED(UrlCreateFromPathW(g_htmlPath, fileUri, &uriLen, 0))) {
            ICoreWebView2_Navigate(g_webview, fileUri);
        } else {
            swprintf(fileUri, uriLen, L"file:///%ls", g_htmlPath);
            ICoreWebView2_Navigate(g_webview, fileUri);
        }
    } else {
        PostMessageW(g_hwnd, WM_WEBVIEW_FALLBACK, 0, 0);
    }

    return S_OK;
}

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_ctrlVtbl = {
    CtrlHandler_QueryInterface,
    CtrlHandler_AddRef,
    CtrlHandler_Release,
    CtrlHandler_Invoke
};

static ControllerCompletedHandler g_ctrlHandler = {
    { &g_ctrlVtbl },
    1
};

static HRESULT STDMETHODCALLTYPE EnvHandler_QueryInterface(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This,
    REFIID riid,
    void **ppvObject) {
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppvObject = This;
        ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler_AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE EnvHandler_AddRef(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    EnvironmentCompletedHandler *self = (EnvironmentCompletedHandler *)This;
    return (ULONG)InterlockedIncrement(&self->refCount);
}

static ULONG STDMETHODCALLTYPE EnvHandler_Release(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This) {
    EnvironmentCompletedHandler *self = (EnvironmentCompletedHandler *)This;
    return (ULONG)InterlockedDecrement(&self->refCount);
}

static HRESULT STDMETHODCALLTYPE EnvHandler_Invoke(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This,
    HRESULT errorCode,
    ICoreWebView2Environment *env) {
    (void)This;
    if (FAILED(errorCode) || !env) {
        PostMessageW(g_hwnd, WM_WEBVIEW_FALLBACK, 0, 0);
        return S_OK;
    }

    HRESULT hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        env,
        g_hwnd,
        &g_ctrlHandler.iface);

    if (FAILED(hr)) {
        PostMessageW(g_hwnd, WM_WEBVIEW_FALLBACK, 0, 0);
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_envVtbl = {
    EnvHandler_QueryInterface,
    EnvHandler_AddRef,
    EnvHandler_Release,
    EnvHandler_Invoke
};

static EnvironmentCompletedHandler g_envHandler = {
    { &g_envVtbl },
    1
};

/* -------------------------------------------------------------------------
 * WebView2 Lifecycle & Window Procedure
 * ------------------------------------------------------------------------- */
static void ResizeWebView(HWND hwnd) {
    if (!g_controller) return;
    RECT bounds;
    if (GetClientRect(hwnd, &bounds)) {
        ICoreWebView2Controller_put_Bounds(g_controller, bounds);
    }
}

static BOOL InitWebView2(void) {
    g_hWebView2Loader = LoadLibraryW(g_loaderPath);
    if (!g_hWebView2Loader) {
        return FALSE;
    }

    PFN_CreateCoreWebView2EnvironmentWithOptions pfnCreateEnv =
        (PFN_CreateCoreWebView2EnvironmentWithOptions)(void *)GetProcAddress(
            g_hWebView2Loader,
            "CreateCoreWebView2EnvironmentWithOptions");

    if (!pfnCreateEnv) {
        return FALSE;
    }

    HRESULT hr = pfnCreateEnv(NULL, g_userDataDir, NULL, &g_envHandler.iface);
    return SUCCEEDED(hr);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            ResizeWebView(hwnd);
            return 0;

        case WM_DPICHANGED: {
            RECT *suggested = (RECT *)lParam;
            if (suggested) {
                SetWindowPos(
                    hwnd,
                    NULL,
                    suggested->left,
                    suggested->top,
                    suggested->right - suggested->left,
                    suggested->bottom - suggested->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
                ResizeWebView(hwnd);
            }
            return 0;
        }

        case WM_WEBVIEW_FALLBACK:
            LaunchBrowserFallback();
            return 0;

        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wParam;
            RECT rc;
            GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, g_hBgBrush);
            return 1;
        }

        case WM_DESTROY:
            if (g_webview) {
                ICoreWebView2_Release(g_webview);
                g_webview = NULL;
            }
            if (g_controller) {
                ICoreWebView2Controller_Close(g_controller);
                ICoreWebView2Controller_Release(g_controller);
                g_controller = NULL;
            }
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)pCmdLine;

    EnablePerMonitorDpiV2();

    HRESULT hrCom = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hrCom)) {
        return 1;
    }

    if (!PrepareLocalAssets(hInstance)) {
        CoUninitialize();
        return 1;
    }

    g_hBgBrush = CreateSolidBrush(BG_COLOR_RGB);

    HICON hIconBig = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APPICON));
    HICON hIconSmall = (HICON)LoadImageW(
        hInstance,
        MAKEINTRESOURCEW(IDI_APPICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = hIconBig;
    wc.hIconSm = hIconSmall ? hIconSmall : hIconBig;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g_hBgBrush;
    wc.lpszClassName = WINDOW_CLASS;

    if (!RegisterClassExW(&wc)) {
        if (g_hBgBrush) DeleteObject(g_hBgBrush);
        CoUninitialize();
        return 1;
    }

    RECT workArea = { 0, 0, 1440, 900 };
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int waWidth = workArea.right - workArea.left;
    int waHeight = workArea.bottom - workArea.top;

    int winWidth = (waWidth * 90) / 100;
    int winHeight = (waHeight * 90) / 100;
    if (winWidth > 1440) winWidth = 1440;
    if (winHeight > 940) winHeight = 940;
    if (winWidth < 960 && waWidth >= 960) winWidth = 960;
    if (winHeight < 640 && waHeight >= 640) winHeight = 640;

    int winX = workArea.left + (waWidth - winWidth) / 2;
    int winY = workArea.top + (waHeight - winHeight) / 2;

    g_hwnd = CreateWindowExW(
        0,
        WINDOW_CLASS,
        WINDOW_TITLE,
        WS_OVERLAPPEDWINDOW,
        winX,
        winY,
        winWidth,
        winHeight,
        NULL,
        NULL,
        hInstance,
        NULL);

    if (!g_hwnd) {
        if (g_hBgBrush) DeleteObject(g_hBgBrush);
        CoUninitialize();
        return 1;
    }

    EnableDarkTitleBar(g_hwnd);
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    if (!InitWebView2()) {
        LaunchBrowserFallback();
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_hWebView2Loader) {
        FreeLibrary(g_hWebView2Loader);
        g_hWebView2Loader = NULL;
    }
    if (g_hBgBrush) {
        DeleteObject(g_hBgBrush);
        g_hBgBrush = NULL;
    }

    CoUninitialize();
    return (int)msg.wParam;
}
