#include <xtl.h>
#include <stdio.h>

#define CONFIG_PATH "Hdd:\\stretch.ini"

typedef struct _XVIDEO_MODE {
    DWORD dwDisplayWidth;
    DWORD dwDisplayHeight;
    BOOL  fIsInterlaced;
    BOOL  fIsWideScreen;
    BOOL  fIsHiDef;
    float RefreshRate;
    DWORD VideoStandard;
    DWORD Reserved[5];
} XVIDEO_MODE, *PXVIDEO_MODE;

extern "C" {
    VOID NTAPI VdSetDisplayMode(DWORD Mode, DWORD Flags, DWORD Width, DWORD Height, PXVIDEO_MODE VideoMode);
}

typedef VOID (NTAPI *pfnVdSetDisplayMode)(DWORD, DWORD, DWORD, DWORD, PXVIDEO_MODE);
pfnVdSetDisplayMode OriginalVdSetDisplayMode = NULL;

// Текущий режим (1 = Full Stretch, 2 = Soft Stretch, 3 = Off)
int g_StretchMode = 1;

// Чтение настройки из файла Hdd:\stretch.ini
void LoadConfig() {
    FILE* file = NULL;
    if (fopen_s(&file, CONFIG_PATH, "r") == 0 && file != NULL) {
        fscanf_s(file, "StretchMode=%d", &g_StretchMode);
        fclose(file);
    }
}

VOID NTAPI HookedVdSetDisplayMode(DWORD Mode, DWORD Flags, DWORD Width, DWORD Height, PXVIDEO_MODE VideoMode) {
    if (g_StretchMode == 1) {
        // Максимальный растяг на весь экран
        if (VideoMode != NULL) VideoMode->fIsWideScreen = TRUE;
        Flags &= ~0x00000002; // Снятие флага 4:3 PillarBox
    } 
    else if (g_StretchMode == 2) {
        // Мягкий растяг (только снятие ограничения 4:3 без форсирования флага)
        Flags &= ~0x00000002;
    }
    // Если g_StretchMode == 3, ничего не меняем (остаётся оригинал)

    if (OriginalVdSetDisplayMode != NULL) {
        OriginalVdSetDisplayMode(Mode, Flags, Width, Height, VideoMode);
    }
}

VOID PatchKernelImport(HANDLE hModule, DWORD dwNewFunction) {
    PIMAGE_DOS_HEADER pDosHeader = (PIMAGE_DOS_HEADER)hModule;
    if (pDosHeader->e_magic != IMAGE_DOS_SIGNATURE) return;

    PIMAGE_NT_HEADERS pNtHeaders = (PIMAGE_NT_HEADERS)((BYTE*)hModule + pDosHeader->e_lfanew);
    if (pNtHeaders->Signature != IMAGE_NT_SIGNATURE) return;

    DWORD dwImportRVA = pNtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (dwImportRVA == 0) return;

    PIMAGE_IMPORT_DESCRIPTOR pImportDesc = (PIMAGE_IMPORT_DESCRIPTOR)((BYTE*)hModule + dwImportRVA);

    while (pImportDesc->Name != 0) {
        LPCSTR szModName = (LPCSTR)((BYTE*)hModule + pImportDesc->Name);
        if (_stricmp(szModName, "xboxkrnl.exe") == 0) {
            PIMAGE_THUNK_DATA pThunk = (PIMAGE_THUNK_DATA)((BYTE*)hModule + pImportDesc->FirstThunk);
            while (pThunk->u1.Function != 0) {
                if (pThunk->u1.Function == (DWORD)VdSetDisplayMode) {
                    DWORD dwOldProtect;
                    VirtualProtect(&pThunk->u1.Function, sizeof(DWORD), PAGE_READWRITE, &dwOldProtect);
                    pThunk->u1.Function = dwNewFunction;
                    VirtualProtect(&pThunk->u1.Function, sizeof(DWORD), dwOldProtect, &dwOldProtect);
                }
                pThunk++;
            }
        }
        pImportDesc++;
    }
}

DWORD WINAPI PluginThread(LPVOID lpParam) {
    DWORD dwLastTitleId = 0;

    while (TRUE) {
        DWORD dwCurrentTitleId = XamGetCurrentTitleId();
        if (dwCurrentTitleId != dwLastTitleId && dwCurrentTitleId != 0) {
            dwLastTitleId = dwCurrentTitleId;
            LoadConfig(); // Перечитываем конфиг при каждом запуске игры
            Sleep(500);

            HANDLE hGame = GetModuleHandle(NULL);
            if (hGame != NULL) {
                PatchKernelImport(hGame, (DWORD)HookedVdSetDisplayMode);
            }
        }
        Sleep(1000);
    }
    return 0;
}

BOOL APIENTRY DllMain(HANDLE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        OriginalVdSetDisplayMode = VdSetDisplayMode;
        LoadConfig();
        HANDLE hThread = CreateThread(NULL, 0, PluginThread, NULL, 0, NULL);
        if (hThread != NULL) CloseHandle(hThread);
    }
    return TRUE;
}
