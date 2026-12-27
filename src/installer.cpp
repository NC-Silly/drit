#define INITGUID
#include <windows.h>
#include <shlobj.h>
#include <shlguid.h>
#include <objbase.h>
#include <string>
#include <vector>

#define ID_INSTALL 1001
#define ID_CANCEL 1002
#define ID_DESKTOP_COMBO 1003
#define ID_STATUS 1004

static const wchar_t* kVersion = L"0.01 (beta)";

static HFONT g_titleFont = nullptr;

static std::wstring getEnvVar(const wchar_t* name) {
    DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (size == 0) return {};
    std::wstring value(size, L'\0');
    DWORD written = GetEnvironmentVariableW(name, value.data(), size);
    if (written == 0) return {};
    value.resize(written);
    return value;
}

static bool fileExists(const std::wstring& path) {
    DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static std::wstring getModuleDirectory() {
    std::wstring path(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0) return {};
    path.resize(length);
    size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    return path.substr(0, slash);
}

static std::wstring findDritSource() {
    std::wstring dir = getModuleDirectory();
    std::vector<std::wstring> candidates;
    if (!dir.empty()) candidates.push_back(dir + L"\\drit.exe");
    candidates.push_back(L".\\drit.exe");
    if (!dir.empty()) {
        size_t slash = dir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) candidates.push_back(dir.substr(0, slash) + L"\\drit.exe");
    }
    for (const auto& candidate : candidates) {
        if (fileExists(candidate)) return candidate;
    }
    return {};
}

static std::wstring quoteCommand(const std::wstring& command) {
    if (command.find(L' ') == std::wstring::npos) return command;
    return L"\"" + command + L"\"";
}

static bool createDesktopShortcut(const std::wstring& targetPath, const std::wstring& workingDirectory, std::wstring& error) {
    wchar_t desktop[MAX_PATH];
    if (SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, desktop) != S_OK) {
        error = L"Could not find the Desktop folder.";
        return false;
    }

    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        error = L"COM initialization failed.";
        return false;
    }

    IShellLinkW* shellLink = nullptr;
    hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&shellLink));
    if (FAILED(hr) || shellLink == nullptr) {
        CoUninitialize();
        error = L"Could not create a shortcut object.";
        return false;
    }

    shellLink->SetPath(targetPath.c_str());
    shellLink->SetWorkingDirectory(workingDirectory.c_str());
    shellLink->SetDescription(L"Drit 0.01 (beta)");
    shellLink->SetIconLocation(targetPath.c_str(), 0);

    IPersistFile* persistFile = nullptr;
    hr = shellLink->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&persistFile));
    if (FAILED(hr) || persistFile == nullptr) {
        shellLink->Release();
        CoUninitialize();
        error = L"Could not save the shortcut.";
        return false;
    }

    std::wstring shortcutPath = std::wstring(desktop) + L"\\Drit.lnk";
    hr = persistFile->Save(shortcutPath.c_str(), TRUE);
    persistFile->Release();
    shellLink->Release();
    CoUninitialize();

    if (FAILED(hr)) {
        error = L"Could not create the Desktop shortcut.";
        return false;
    }
    return true;
}

static void setStatus(HWND window, const std::wstring& text) {
    SetWindowTextW(GetDlgItem(window, ID_STATUS), text.c_str());
}

static bool installDrit(HWND window, int desktopChoice) {
    std::wstring source = findDritSource();
    if (source.empty()) {
        setStatus(window, L"drit.exe was not found next to this installer.");
        return false;
    }

    std::wstring localAppData = getEnvVar(L"LOCALAPPDATA");
    if (localAppData.empty()) {
        setStatus(window, L"Could not find LOCALAPPDATA.");
        return false;
    }

    std::wstring installDir = localAppData + L"\\Programs\\Drit";
    int directoryResult = SHCreateDirectoryExW(nullptr, installDir.c_str(), nullptr);
    if (directoryResult != ERROR_SUCCESS && directoryResult != ERROR_ALREADY_EXISTS) {
        setStatus(window, L"Could not create the install folder.");
        return false;
    }

    std::wstring destination = installDir + L"\\drit.exe";
    if (!CopyFileW(source.c_str(), destination.c_str(), FALSE)) {
        setStatus(window, L"Could not copy drit.exe to the install folder.");
        return false;
    }

    // Also place a copy in WindowsApps so the drit command works in existing prompts.
    std::wstring windowsApps = localAppData + L"\\Microsoft\\WindowsApps";
    if (fileExists(windowsApps) || GetFileAttributesW(windowsApps.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::wstring windowsAppsDestination = windowsApps + L"\\drit.exe";
        CopyFileW(destination.c_str(), windowsAppsDestination.c_str(), FALSE);
    }

    bool desktopRequested = desktopChoice == 0;
    if (desktopRequested) {
        std::wstring shortcutError;
        if (!createDesktopShortcut(destination, installDir, shortcutError)) {
            setStatus(window, L"Installed to " + installDir + L".\n" + shortcutError);
            return true;
        }
    }

    if (desktopRequested) {
        setStatus(window, L"Installed to " + installDir + L".\nDesktop shortcut created.");
    } else {
        setStatus(window, L"Installed to " + installDir + L".\nNo Desktop shortcut was added.");
    }
    return true;
}

static LRESULT CALLBACK installerProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE: {
            g_titleFont = CreateFontW(-20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");

            HWND title = CreateWindowExW(0, L"Static", L"drit.installer", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                         24, 20, 420, 32, window, nullptr, nullptr, nullptr);
            SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(g_titleFont), TRUE);

            HWND version = CreateWindowExW(0, L"Static", L"Drit 0.01 (beta)", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                           24, 58, 420, 22, window, nullptr, nullptr, nullptr);
            SendMessageW(version, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND description = CreateWindowExW(0, L"Static",
                                              L"Install Drit for the current user and choose whether to add a Desktop shortcut.",
                                              WS_CHILD | WS_VISIBLE | SS_LEFT, 24, 92, 420, 40, window, nullptr, nullptr, nullptr);
            SendMessageW(description, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND desktopLabel = CreateWindowExW(0, L"Static", L"Add to Desktop:", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                               24, 150, 120, 22, window, nullptr, nullptr, nullptr);
            SendMessageW(desktopLabel, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND combo = CreateWindowExW(0, L"ComboBox", nullptr, CBS_DROPDOWNLIST | WS_CHILD | WS_VISIBLE | WS_VSCROLL,
                                         150, 146, 120, 200, window, reinterpret_cast<HMENU>(ID_DESKTOP_COMBO), nullptr, nullptr);
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Yes"));
            SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"No"));
            SendMessageW(combo, CB_SETCURSEL, 0, 0);
            SendMessageW(combo, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND install = CreateWindowExW(0, L"Button", L"Install", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                           24, 210, 110, 32, window, reinterpret_cast<HMENU>(ID_INSTALL), nullptr, nullptr);
            SendMessageW(install, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND cancel = CreateWindowExW(0, L"Button", L"Cancel", WS_CHILD | WS_VISIBLE,
                                          146, 210, 110, 32, window, reinterpret_cast<HMENU>(ID_CANCEL), nullptr, nullptr);
            SendMessageW(cancel, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);

            HWND status = CreateWindowExW(0, L"Static", L"Ready.", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                          24, 260, 420, 44, window, reinterpret_cast<HMENU>(ID_STATUS), nullptr, nullptr);
            SendMessageW(status, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            return 0;
        }

        case WM_COMMAND: {
            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == ID_INSTALL) {
                HWND combo = GetDlgItem(window, ID_DESKTOP_COMBO);
                int choice = static_cast<int>(SendMessageW(combo, CB_GETCURSEL, 0, 0));
                installDrit(window, choice);
                return 0;
            }
            if (HIWORD(wParam) == BN_CLICKED && LOWORD(wParam) == ID_CANCEL) {
                DestroyWindow(window);
                return 0;
            }
            return 0;
        }

        case WM_DESTROY:
            if (g_titleFont) DeleteObject(g_titleFont);
            g_titleFont = nullptr;
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previousInstance, LPSTR commandLine, int showCommand) {
    (void)previousInstance;
    (void)commandLine;

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = installerProcedure;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    windowClass.lpszClassName = L"DritInstallerWindow";
    if (!RegisterClassExW(&windowClass)) return 1;

    RECT rectangle{0, 0, 480, 320};
    AdjustWindowRect(&rectangle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    int width = rectangle.right - rectangle.left;
    int height = rectangle.bottom - rectangle.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;

    HWND window = CreateWindowExW(0, windowClass.lpszClassName, L"drit.installer", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                  x, y, width, height, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
