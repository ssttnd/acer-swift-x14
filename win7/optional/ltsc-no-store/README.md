# Windows без Microsoft Store (LTSC)

На Windows 10 IoT Enterprise LTSC 2021 нет Microsoft Store и обработчиков ссылок
`ms-windows-store:` / `ms-appinstaller:`. Из-за этого две проблемы.

## Падение OpenWith.exe на ссылках Store

Когда программа открывает ссылку `ms-windows-store:` (например, кнопка «Обновить» в Claude
из Store открывает `ms-windows-store://downloadsandupdates`), Windows не находит
обработчик, запускает OpenWith.exe, и тот падает с «OpenWith.exe has stopped working».

```powershell
.\Install-StoreLinkHandler.ps1
```

Скрипт регистрирует для текущего пользователя обработчик `store-link-to-browser.vbs`.
Если в ссылке есть ID приложения, открывается его страница на apps.microsoft.com, а ссылка на
обновления ведёт на claude.ai/download. Права администратора не нужны. Если Store установлен,
скрипт ничего не делает. Удаление: `.\Install-StoreLinkHandler.ps1 -Uninstall`.

## Claude из Store не обновляется

У сборки Claude из Microsoft Store встроенный автообновлятор выключен (обновления идут через
Store), а Store нет. `Reinstall-Claude.ps1` меняет её на сборку с claude.ai/download, которая
обновляется сама:

1. скачивает установщик и проверяет подпись Anthropic;
2. закрывает Claude и делает бэкап данных;
3. ставит новую сборку (старую удаляет только после того, как новая встала);
4. удаляет сборку из Store (может спросить права администратора);
5. переносит настройки, вход и сессии в новую сборку и запускает её.

Данные Claude лежат в `%LOCALAPPDATA%\Claude-Data\<семейство пакета>`, у сборки из Store это
`anthropicpbc.claude_fnn82j28hfe8t`, у сборки с сайта `claude_pzs8sxrjxfjjc`. Исходная папка
не удаляется. Бэкап и журнал: `%LOCALAPPDATA%\Win7ify\claude-reinstall`.

Запускать из обычного окна PowerShell, не изнутри Claude: Claude на время работы закрывается.

```powershell
powershell -ExecutionPolicy Bypass -File .\Reinstall-Claude.ps1
```

Грабли, найденные при прогоне 2026-12-27:

- часть процессов Claude Code (`claude.exe` из `Claude-Data`) не даёт себя убить: «Access is
  denied». Скрипт их пропускает;
- `taskkill` пишет в stderr, а при `$ErrorActionPreference = 'Stop'` PowerShell 5.1 считает
  это ошибкой, поэтому вывод `taskkill` гасится через `cmd /c ... 2>nul`;
- задача планировщика по умолчанию не стартует от батареи (`Queued`): нужны
  `-AllowStartIfOnBatteries -DontStopIfGoingOnBatteries`.

Рамка окна Win7 (Windhawk-мод `chatgpt-restored-frame`) цепляется к имени `Claude.exe`, оно у
обеих сборок одинаковое, так что после переустановки рамка остаётся.
