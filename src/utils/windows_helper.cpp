#include "common.h"
#include <sstream>
#include <iomanip>
#include <filesystem>

#ifdef _WIN32
#include <shlobj.h>
#include <userenv.h>
#ifdef _MSC_VER
#pragma comment(lib, "userenv.lib")
#endif
#endif

namespace SysMon {

std::string getLastErrorString(DWORD errorCode) {
#ifdef _WIN32
    if (errorCode == 0) {
        errorCode = GetLastError();
    }
    
    LPSTR messageBuffer = nullptr;
    size_t size = FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, errorCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPSTR)&messageBuffer, 0, nullptr);
    
    std::string message(messageBuffer, size);
    LocalFree(messageBuffer);
    
    // Remove trailing newline
    if (!message.empty() && message.back() == '\n') {
        message.pop_back();
        if (!message.empty() && message.back() == '\r') {
            message.pop_back();
        }
    }
    
    return message;
#else
    return "Error code: " + std::to_string(errorCode);
#endif
}

std::string getCurrentTimestampString() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    
    std::ostringstream oss;
    oss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    return oss.str();
}

std::string expandEnvironmentPath(const std::string& path) {
#ifdef _WIN32
    if (path.find('%') == std::string::npos) {
        return path;
    }
    
    DWORD bufferSize = ExpandEnvironmentStringsA(path.c_str(), nullptr, 0);
    if (bufferSize == 0) {
        return path;
    }
    
    std::string expanded(bufferSize - 1, '\0');
    DWORD result = ExpandEnvironmentStringsA(path.c_str(), &expanded[0], bufferSize);
    
    if (result == 0 || result > bufferSize) {
        return path;
    }
    
    return expanded;
#else
    // Simple Unix-style environment variable expansion
    std::string result = path;
    size_t pos = 0;
    while ((pos = result.find('$', pos)) != std::string::npos) {
        if (pos + 1 < result.length() && result[pos + 1] == '{') {
            size_t end = result.find('}', pos + 2);
            if (end != std::string::npos) {
                std::string varName = result.substr(pos + 2, end - pos - 2);
                const char* value = getenv(varName.c_str());
                if (value) {
                    result.replace(pos, end - pos + 1, value);
                    pos += strlen(value);
                } else {
                    pos = end + 1;
                }
            } else {
                pos++;
            }
        } else {
            pos++;
        }
    }
    return result;
#endif
}

bool createDirectoryRecursive(const std::string& path) {
    try {
        return std::filesystem::create_directories(path);
    } catch (const std::exception&) {
        return false;
    }
}

bool fileExists(const std::string& path) {
    try {
        return std::filesystem::exists(path);
    } catch (const std::exception&) {
        return false;
    }
}

uint64_t getFileSize(const std::string& path) {
    try {
        return static_cast<uint64_t>(std::filesystem::file_size(path));
    } catch (const std::exception&) {
        return 0;
    }
}

std::string getExecutablePath() {
#ifdef _WIN32
    char path[MAX_PATH];
    DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        return std::string(path, length);
    }
    return "";
#else
    char path[PATH_MAX];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (length != -1) {
        path[length] = '\0';
        return std::string(path);
    }
    return "";
#endif
}

std::string getExecutableDirectory() {
    std::string exePath = getExecutablePath();
    if (exePath.empty()) {
        return "";
    }
    
    try {
        std::filesystem::path path(exePath);
        return path.parent_path().string();
    } catch (const std::exception&) {
        return "";
    }
}

#ifdef _WIN32
std::string getWindowsVersion() {
    std::ostringstream oss;
    
    if (IsWindows10OrGreater()) {
        oss << "Windows 10+";
    } else if (IsWindows8Point1OrGreater()) {
        oss << "Windows 8.1";
    } else if (IsWindows8OrGreater()) {
        oss << "Windows 8";
    } else if (IsWindows7OrGreater()) {
        oss << "Windows 7";
    } else {
        oss << "Windows (Unknown version)";
    }
    
    return oss.str();
}

std::string getComputerName() {
    char computerName[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(computerName);
    
    if (GetComputerNameA(computerName, &size)) {
        return std::string(computerName);
    }
    
    return "Unknown";
}

std::string getCurrentUserName() {
    char userName[UNLEN + 1];
    DWORD size = sizeof(userName);
    
    if (GetUserNameA(userName, &size)) {
        return std::string(userName);
    }
    
    return "Unknown";
}

bool isRunningAsAdministrator() {
    BOOL isAdmin = FALSE;
    PSID administratorsGroup = nullptr;
    
    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    
    if (AllocateAndInitializeSid(&ntAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0,
                                &administratorsGroup)) {
        CheckTokenMembership(nullptr, administratorsGroup, &isAdmin);
        FreeSid(administratorsGroup);
    }
    
    return isAdmin != FALSE;
}

bool enableDebugPrivilege() {
    HANDLE tokenHandle = nullptr;
    TOKEN_PRIVILEGES tokenPrivileges;
    LUID luid;
    
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tokenHandle)) {
        return false;
    }
    
    if (!LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &luid)) {
        CloseHandle(tokenHandle);
        return false;
    }
    
    tokenPrivileges.PrivilegeCount = 1;
    tokenPrivileges.Privileges[0].Luid = luid;
    tokenPrivileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    
    bool result = AdjustTokenPrivileges(tokenHandle, FALSE, &tokenPrivileges, 
                                       sizeof(TOKEN_PRIVILEGES), nullptr, nullptr);
    
    CloseHandle(tokenHandle);
    return result;
}

DWORD getParentProcessId(DWORD processId) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);
    DWORD parentPid = 0;
    
    if (Process32First(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == processId) {
                parentPid = entry.th32ParentProcessID;
                break;
            }
        } while (Process32Next(snapshot, &entry));
    }
    
    CloseHandle(snapshot);
    return parentPid;
}

std::string getProcessImageName(DWORD processId) {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (hProcess == nullptr) {
        return "";
    }
    
    WCHAR path[MAX_PATH];
    DWORD size = MAX_PATH;
    
    std::string result;
    if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
        // Convert wide string to regular string
        int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, path, -1, nullptr, 0, nullptr, nullptr);
        if (sizeNeeded > 0) {
            result.resize(sizeNeeded - 1);
            WideCharToMultiByte(CP_UTF8, 0, path, -1, &result[0], sizeNeeded, nullptr, nullptr);
        }
    }
    
    CloseHandle(hProcess);
    return result;
}
#endif

} // namespace SysMon