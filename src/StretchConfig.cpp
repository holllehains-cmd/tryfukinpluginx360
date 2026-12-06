#include <xtl.h>
#include <stdio.h>

#define CONFIG_PATH "Hdd:\\stretch.ini"

// Функция сохранения выбранного режима в файл
void SaveConfig(int mode) {
    FILE* file = NULL;
    if (fopen_s(&file, CONFIG_PATH, "w") == 0 && file != NULL) {
        fprintf(file, "StretchMode=%d\n", mode);
        fclose(file);
    }
}

// Точка входа обычного XEX-приложения
void __cdecl main() {
    LPCWSTR wszButtons[3] = {
        L"1. Full Stretch (На весь экран 16:9)",
        L"2. Soft Stretch (Убрать только полосы)",
        L"3. Off (Родные пропорции 4:3)"
    };

    MESSAGEBOX_RESULT result;
    XOVERLAPPED overlapped;
    ZeroMemory(&overlapped, sizeof(XOVERLAPPED));

    // Открываем системное меню выбора поверх экрана
    DWORD dwRet = XShowMessageBoxUI(
        0,
        L"Xbox 360 Stretch Configurator",
        L"Выберите режим растягивания картинки для игр.\nНастройка сохранится в Hdd:\\stretch.ini:",
        3,
        wszButtons,
        0,
        XMB_ALERTICON,
        &result,
        &overlapped
    );

    if (dwRet == ERROR_IO_PENDING) {
        while (!XHasOverlappedIoCompleted(&overlapped)) {
            Sleep(50);
        }

        // Если пользователь выбрал вариант (не нажал B / Назад)
        if (result.dwButtonPressed < 3) {
            SaveConfig(result.dwButtonPressed + 1);

            LPCWSTR wszOk[1] = { L"Готово (Выход в дашборд)" };
            ZeroMemory(&overlapped, sizeof(XOVERLAPPED));
            XShowMessageBoxUI(
                0,
                L"Сохранено!",
                L"Настройки успешно записаны в Hdd:\\stretch.ini.\nТеперь можно запускать любую игру.",
                1,
                wszOk,
                0,
                XMB_NOICON,
                &result,
                &overlapped
            );
            while (!XHasOverlappedIoCompleted(&overlapped)) {
                Sleep(50);
            }
        }
    }

    // Возвращаемся обратно в Aurora / Freestyle / Дашборд
    XLaunchNewImage(XLAUNCH_KEYWORD_DEFAULT_APP, 0);
}
