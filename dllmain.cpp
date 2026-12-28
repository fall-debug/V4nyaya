#include <windows.h>
#include <psapi.h>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <iomanip>

#pragma comment(lib, "psapi.lib")

struct FeaturePatch {
    std::string name;
    bool enabled;
    std::string aob;
    std::vector<unsigned char> patchBytes;
    uintptr_t foundAddr = 0;
};

std::string g_AsiDir;

std::string GetAsiDirectory(HMODULE hModule) {
    char path[MAX_PATH] = { 0 };
    if (GetModuleFileNameA(hModule, path, MAX_PATH)) {
        std::string fullPath(path);
        size_t pos = fullPath.find_last_of("\\/");
        if (pos != std::string::npos) {
            return fullPath.substr(0, pos + 1);
        }
    }
    return "";
}

void WriteLog(const std::string& msg) {
    std::ofstream logFile(g_AsiDir + "mh2_aob_log.txt", std::ios::app);
    if (logFile.is_open()) {
        logFile << msg << std::endl;
    }
}

std::string ToHex(uintptr_t val) {
    std::stringstream ss;
    ss << "0x" << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << val;
    return ss.str();
}

std::string ReadIniString(const char* section, const char* key, const char* defVal, const std::string& iniPath) {
    char buf[512] = { 0 };
    GetPrivateProfileStringA(section, key, defVal, buf, sizeof(buf), iniPath.c_str());
    return std::string(buf);
}

bool ReadIniBool(const char* section, const char* key, bool defVal, const std::string& iniPath) {
    return GetPrivateProfileIntA(section, key, defVal ? 1 : 0, iniPath.c_str()) != 0;
}

std::vector<unsigned char> ParseHexBytes(const std::string& hexStr) {
    std::vector<unsigned char> res;
    std::stringstream ss(hexStr);
    std::string word;
    while (ss >> word) {
        if (word != "?" && word != "??") {
            res.push_back(static_cast<unsigned char>(std::stoi(word, nullptr, 16)));
        }
    }
    return res;
}

uintptr_t ScanAoB(const std::string& aobPattern) {
    std::vector<int> bytes;
    std::stringstream ss(aobPattern);
    std::string word;

    while (ss >> word) {
        if (word == "?" || word == "??") {
            bytes.push_back(-1);
        } else {
            bytes.push_back(std::stoi(word, nullptr, 16));
        }
    }

    if (bytes.empty()) return 0;

    MODULEINFO modInfo = { 0 };
    HMODULE hMod = GetModuleHandleA(NULL);
    if (!GetModuleInformation(GetCurrentProcess(), hMod, &modInfo, sizeof(MODULEINFO))) {
        return 0;
    }

    uintptr_t base = (uintptr_t)modInfo.lpBaseOfDll;
    uintptr_t size = (uintptr_t)modInfo.SizeOfImage;
    size_t len = bytes.size();

    for (uintptr_t i = 0; i < size - len; i++) {
        bool found = true;
        for (size_t j = 0; j < len; j++) {
            if (bytes[j] != -1 && bytes[j] != *(unsigned char*)(base + i + j)) {
                found = false;
                break;
            }
        }
        if (found) return base + i;
    }
    return 0;
}

bool ApplyPatch(uintptr_t address, const std::vector<unsigned char>& patchBytes) {
    if (address == 0 || patchBytes.empty()) return false;
    DWORD oldProtect;
    size_t len = patchBytes.size();
    if (VirtualProtect((LPVOID)address, len, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        memcpy((LPVOID)address, patchBytes.data(), len);
        VirtualProtect((LPVOID)address, len, oldProtect, &oldProtect);
        return true;
    }
    return false;
}

DWORD WINAPI MainThread(LPVOID lpParam) {
    HMODULE hModule = (HMODULE)lpParam;
    g_AsiDir = GetAsiDirectory(hModule);

    std::ofstream clearLog(g_AsiDir + "mh2_aob_log.txt", std::ios::trunc);
    clearLog.close();

    std::string iniPath = g_AsiDir + "MH2comeback.ini";
    WriteLog("[FALL-DEBUG MH2 COMEBACK v4] Anti-FC Mode (Zero GetAsyncKeyState) dimulai...");
    WriteLog("[PATH] Membaca INI dari: " + iniPath);

    int delayMs = GetPrivateProfileIntA("Settings", "ScanDelayMs", 3000, iniPath.c_str());
    Sleep(delayMs);

    std::vector<FeaturePatch> features = {
        {
            "God Mode & No Fall",
            ReadIniBool("Features", "GodMode", true, iniPath),
            ReadIniString("AoB_Extracted", "GodModeAoB", "D8 66 ?? D9 5E ?? D9 05", iniPath),
            ParseHexBytes(ReadIniString("AoB_Extracted", "GodModePatch", "90 90 90 90 90 90", iniPath))
        },
        {
            "Unlimited Ammo & No Reload",
            ReadIniBool("Features", "UnlimitedAmmo", true, iniPath),
            ReadIniString("AoB_Extracted", "AmmoAoB", "FF 4E ?? 8D 5D 18 78 CE", iniPath),
            ParseHexBytes(ReadIniString("AoB_Extracted", "AmmoPatch", "90 90 90", iniPath))
        },
        {
            "Infinite Stamina & Breath",
            ReadIniBool("Features", "InfiniteStamina", true, iniPath),
            ReadIniString("AoB_Extracted", "StaminaAoB", "D9 9E ?? ?? ?? ?? D9 86 68 05 00 00", iniPath),
            ParseHexBytes(ReadIniString("AoB_Extracted", "StaminaPatch", "90 90 90 90 90 90", iniPath))
        },
        {
            "One-Hit Kill Execution",
            ReadIniBool("Features", "OneHitKill", false, iniPath),
            ReadIniString("AoB_Extracted", "OneHitAoB", "D9 5F ?? 8B 0D FC 38 69 00", iniPath),
            ParseHexBytes(ReadIniString("AoB_Extracted", "OneHitPatch", "90 90 90", iniPath))
        },
        {
            "Shadow Invisibility (Stealth)",
            ReadIniBool("Features", "Stealth", false, iniPath),
            ReadIniString("AoB_Extracted", "StealthAoB", "89 86 ?? ?? ?? ?? 8B 4E 70 83 E1 07", iniPath),
            ParseHexBytes(ReadIniString("AoB_Extracted", "StealthPatch", "90 90 90 90 90 90", iniPath))
        }
    };

    for (auto& fp : features) {
        if (!fp.enabled) {
            WriteLog("[SKIP] " + fp.name + " -> Dimatikan di MH2comeback.ini (=0)");
            continue;
        }

        fp.foundAddr = ScanAoB(fp.aob);
        if (fp.foundAddr != 0) {
            if (ApplyPatch(fp.foundAddr, fp.patchBytes)) {
                WriteLog("[OK] " + fp.name + " -> AKTIF di " + ToHex(fp.foundAddr));
            } else {
                WriteLog("[ERR] " + fp.name + " -> Gagal VirtualProtect di " + ToHex(fp.foundAddr));
            }
        } else {
            WriteLog("[MISS] " + fp.name + " -> Pola AoB tidak ditemukan");
        }
    }

    WriteLog("[DONE] Selesai! Thread latar belakang ditutup bersih (Anti-FC).");
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        CreateThread(nullptr, 0, MainThread, hModule, 0, nullptr);
    }
    return TRUE;
}
