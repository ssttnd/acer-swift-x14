# Get Programs и Windows Update в стиле Windows 7

Одна программа `Win7Programs.exe` с двумя страницами. Образец: страница «Get Programs» («Install a
program from the network») из Панели управления Windows 7, самый близкий к магазину приложений
раздел той системы. Интерфейс на английском.

- **Get Programs**: поиск, установка, удаление и обновление программ через `winget`. Поиск в Microsoft
  Store отдельным пунктом: условия Store программа принимает только после согласия пользователя.
  Лицензия и адрес загрузки показываются перед установкой.
- **Windows Update**: поиск, установка и журнал обновлений через открытый интерфейс Windows Update Agent.
  Родная страница из сборки (`wucltux.dll` 7.3) на Windows 10 пишет «service is not running»:
  она обращается к внутреннему интерфейсу службы, который здесь не отвечает.

Обе страницы открываются прямо в окне Панели управления: `ShellPages.dll` добавляет их в Проводник как
обычные разделы (адресная строка, «Назад», «Вперёд»), а содержимое рисует `Win7Programs.exe` в дочернем окне.
Get Programs лежит в Control Panel > Programs. Для сборки DLL нужен компилятор из Windhawk; без него
программа открывается в своём окне. Установка обновлений идёт в отдельном окне с правами администратора.

Нужен `winget` (App Installer). На LTSC ставится из выпуска на github.com/microsoft/winget-cli
вместе с `DesktopAppInstaller_Dependencies.zip`.

```powershell
.\Install-Win7Programs.ps1
```

Ставит exe в `C:\Program Files\Win7Programs` (один запрос UAC), добавляет ярлыки в «Пуск», открывает у
себя ссылки `ms-windows-store:` и пункт Windows Update Панели управления.
Удаление: `-Uninstall`.

Ключи: `/window` (в своём окне), `/update`, `/installed`, `/search <текст>`.

Не проверено вживую: установка и удаление программ, установка обновлений.
