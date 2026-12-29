#include <Windows.h>

// Keep the SDK prototypes but do not inherit DECLSPEC_IMPORT: these names are
// implemented here and exported through winhttp.def.
#define _WINHTTP_INTERNAL_
#include <winhttp.h>

#include <string>

namespace {

struct SystemWinHttp {
    HMODULE module = nullptr;
    decltype(&::WinHttpCloseHandle) closeHandle = nullptr;
    decltype(&::WinHttpConnect) connect = nullptr;
    decltype(&::WinHttpOpen) open = nullptr;
    decltype(&::WinHttpOpenRequest) openRequest = nullptr;
    decltype(&::WinHttpQueryDataAvailable) queryDataAvailable = nullptr;
    decltype(&::WinHttpQueryHeaders) queryHeaders = nullptr;
    decltype(&::WinHttpReadData) readData = nullptr;
    decltype(&::WinHttpReceiveResponse) receiveResponse = nullptr;
    decltype(&::WinHttpSendRequest) sendRequest = nullptr;
    decltype(&::WinHttpSetOption) setOption = nullptr;
    decltype(&::WinHttpGetIEProxyConfigForCurrentUser) getIEProxyConfig = nullptr;
    decltype(&::WinHttpGetProxyForUrl) getProxyForUrl = nullptr;

    bool complete() const {
        return module != nullptr && closeHandle != nullptr && connect != nullptr && open != nullptr && openRequest != nullptr &&
               queryDataAvailable != nullptr && queryHeaders != nullptr && readData != nullptr && receiveResponse != nullptr && sendRequest != nullptr &&
               setOption != nullptr && getIEProxyConfig != nullptr && getProxyForUrl != nullptr;
    }
};

INIT_ONCE g_systemInitOnce = INIT_ONCE_STATIC_INIT;
SystemWinHttp g_system;

template <typename T>
bool LoadExport(HMODULE module, const char* name, T& destination) {
    destination = reinterpret_cast<T>(GetProcAddress(module, name));
    return destination != nullptr;
}

BOOL CALLBACK LoadSystemWinHttp(PINIT_ONCE, PVOID, PVOID*) {
    wchar_t systemDirectory[MAX_PATH];
    const UINT length = GetSystemDirectoryW(systemDirectory, _countof(systemDirectory));
    if (length == 0 || length >= _countof(systemDirectory) - 16) {
        return FALSE;
    }

    std::wstring path(systemDirectory, length);
    path += L"\\winhttp.dll";

    SystemWinHttp loaded;
    // The absolute path is essential: LoadLibraryW(L"winhttp.dll") would return
    // this proxy module again instead of the real system component.
    loaded.module = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (loaded.module == nullptr) {
        return FALSE;
    }

    const bool ok =
        LoadExport(loaded.module, "WinHttpCloseHandle", loaded.closeHandle) &&
        LoadExport(loaded.module, "WinHttpConnect", loaded.connect) &&
        LoadExport(loaded.module, "WinHttpOpen", loaded.open) &&
        LoadExport(loaded.module, "WinHttpOpenRequest", loaded.openRequest) &&
        LoadExport(loaded.module, "WinHttpQueryDataAvailable", loaded.queryDataAvailable) &&
        LoadExport(loaded.module, "WinHttpQueryHeaders", loaded.queryHeaders) &&
        LoadExport(loaded.module, "WinHttpReadData", loaded.readData) &&
        LoadExport(loaded.module, "WinHttpReceiveResponse", loaded.receiveResponse) &&
        LoadExport(loaded.module, "WinHttpSendRequest", loaded.sendRequest) &&
        LoadExport(loaded.module, "WinHttpSetOption", loaded.setOption) &&
        LoadExport(loaded.module, "WinHttpGetIEProxyConfigForCurrentUser", loaded.getIEProxyConfig) &&
        LoadExport(loaded.module, "WinHttpGetProxyForUrl", loaded.getProxyForUrl);

    if (!ok) {
        FreeLibrary(loaded.module);
        return FALSE;
    }

    g_system = loaded;
    return TRUE;
}

bool EnsureSystemWinHttp() {
    InitOnceExecuteOnce(&g_systemInitOnce, &LoadSystemWinHttp, nullptr, nullptr);
    if (!g_system.complete()) {
        SetLastError(ERROR_MOD_NOT_FOUND);
        return false;
    }
    return true;
}

}  // namespace

extern "C" {

BOOL WINAPI WinHttpCloseHandle(HINTERNET internet) {
    return EnsureSystemWinHttp() ? g_system.closeHandle(internet) : FALSE;
}

HINTERNET WINAPI WinHttpConnect(HINTERNET session, LPCWSTR serverName, INTERNET_PORT serverPort, DWORD reserved) {
    return EnsureSystemWinHttp() ? g_system.connect(session, serverName, serverPort, reserved) : nullptr;
}

BOOL WINAPI WinHttpGetIEProxyConfigForCurrentUser(WINHTTP_CURRENT_USER_IE_PROXY_CONFIG* proxyConfig) {
    return EnsureSystemWinHttp() ? g_system.getIEProxyConfig(proxyConfig) : FALSE;
}

BOOL WINAPI WinHttpGetProxyForUrl(HINTERNET session, LPCWSTR url, WINHTTP_AUTOPROXY_OPTIONS* autoProxyOptions, WINHTTP_PROXY_INFO* proxyInfo) {
    return EnsureSystemWinHttp() ? g_system.getProxyForUrl(session, url, autoProxyOptions, proxyInfo) : FALSE;
}

HINTERNET WINAPI WinHttpOpen(LPCWSTR agent, DWORD accessType, LPCWSTR proxy, LPCWSTR proxyBypass, DWORD flags) {
    return EnsureSystemWinHttp() ? g_system.open(agent, accessType, proxy, proxyBypass, flags) : nullptr;
}

HINTERNET WINAPI WinHttpOpenRequest(HINTERNET connect, LPCWSTR verb, LPCWSTR objectName, LPCWSTR version, LPCWSTR referrer,
                                    LPCWSTR* acceptTypes, DWORD flags) {
    return EnsureSystemWinHttp() ? g_system.openRequest(connect, verb, objectName, version, referrer, acceptTypes, flags) : nullptr;
}

BOOL WINAPI WinHttpQueryDataAvailable(HINTERNET request, LPDWORD numberOfBytesAvailable) {
    return EnsureSystemWinHttp() ? g_system.queryDataAvailable(request, numberOfBytesAvailable) : FALSE;
}

BOOL WINAPI WinHttpQueryHeaders(HINTERNET request, DWORD infoLevel, LPCWSTR name, LPVOID buffer,
                                LPDWORD bufferLength, LPDWORD index) {
    return EnsureSystemWinHttp() ? g_system.queryHeaders(request, infoLevel, name, buffer, bufferLength, index) : FALSE;
}

BOOL WINAPI WinHttpReadData(HINTERNET request, LPVOID buffer, DWORD numberOfBytesToRead, LPDWORD numberOfBytesRead) {
    return EnsureSystemWinHttp() ? g_system.readData(request, buffer, numberOfBytesToRead, numberOfBytesRead) : FALSE;
}

BOOL WINAPI WinHttpReceiveResponse(HINTERNET request, LPVOID reserved) {
    return EnsureSystemWinHttp() ? g_system.receiveResponse(request, reserved) : FALSE;
}

BOOL WINAPI WinHttpSendRequest(HINTERNET request, LPCWSTR headers, DWORD headersLength, LPVOID optional, DWORD optionalLength,
                               DWORD totalLength, DWORD_PTR context) {
    return EnsureSystemWinHttp() ? g_system.sendRequest(request, headers, headersLength, optional, optionalLength, totalLength, context) : FALSE;
}

BOOL WINAPI WinHttpSetOption(HINTERNET internet, DWORD option, LPVOID buffer, DWORD bufferLength) {
    return EnsureSystemWinHttp() ? g_system.setOption(internet, option, buffer, bufferLength) : FALSE;
}

}  // extern "C"
