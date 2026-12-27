# explorer-guard: запасной Проводник

`ExplorerGuard.exe` следит за панелью задач. Если она пропала три раза за 90 секунд или её нет 25 секунд, запускается `explorer.exe` от Windows 10 из `C:\Program Files\ExplorerGuard`. Моды Windhawk для этой папки исключены.

Установка от администратора: `Install-ExplorerGuard.ps1 -ExplorerSource <папка с explorer.exe и en-US\explorer.exe.mui>`. Удаление: `-Uninstall`. Журнал: `%LOCALAPPDATA%\ExplorerGuard.log`.

Настоящий сбой Проводника с переключением пока не проверялся.
