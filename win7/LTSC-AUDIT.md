# Аудит: что на этом ПК ещё от Windows 10 (2026-12-27)

Windows 10 IoT Enterprise LTSC 2021 (19044). Проверено по файлам, реестру и вызовам, без ручного прохода по экранам.

## Как устроен вид Windows 7 сейчас

Это не `Win7ify.ps1` из репо (папки `Program Files\Win7ify` и payload нет). На ПК:

- `C:\Windows\explorer.exe` — настоящий Проводник Windows 7 6.1.7600.16385 (оригинал Win10 лежит в `C:\Windows\explorer10`). Поэтому меню Пуск, панель задач, трей, часы, громкость, сеть, батарея, Alt+Tab, меню рабочего стола — от семёрки.
- Стекло: OpenGlass. Стиль: Aero11 + SecureUxTheme.
- Программы Win7 прямо в `System32` и `Windows`: notepad, mspaint, wordpad, StikyNot, magnify, osk, Narrator, soundrecorder, SnippingTool, psr, msconfig, Netplwiz, mblctr, UserAccountControlSettings, Utilman, DisplaySwitch, xpsrchvw, HelpPane, Media Player 12.
- Диспетчер задач: Win7 `C:\Windows\tm.exe`, вызов `taskmgr.exe` перенаправлен через `Image File Execution Options\taskmgr.exe` → `Debugger`. Сам `System32\Taskmgr.exe` остался от Win10.
- Курсоры: схема «Windows 7 Aero HD» (`optional/win7-cursors-hd`).
- Windhawk, включённые моды:

| Мод | Что делает |
|---|---|
| `aerexplorer` |  |
| `basic-themer` | Applies the Windows Basic theme to desktop windows |
| `cef-titlebar-enabler-universal` | Various tweaks for Spotify, including native frames, transparent windows, and more |
| `change-explorer-default-location` | Allows you to change what shell location or directory Explorer starts in. |
| `custom-cmd-startup-text` | Replace the version and copyright text that shows  |
| `disk-pie-chart` | Makes the graph in disk properties a pie chart again |
| `eradicate-immersive-menus` | Gets rid of immersive menus system-wide |
| `favorites-in-navpane` | Replaces Windows 10 Quick Access with Favorites in Navigation Pane |
| `fix-basic-caption-text` | Fixes non-DWM and UIRibbon frames having incorrect caption colors |
| `icon-resource-redirect` | Define alternative files for loading various resources (e.g. icons in imageres.dll) for simple theming without having to modify system files |
| `legacy-file-copy` | Restores the Windows 7 file copy dialog |
| `lines-in-mmc` | Adds dotted lines to the TreeView in Microsoft Management Console and Device Manager |
| `local@aerexplorer-mod` | Various tweaks for Windows Explorer to make it more like older versions. Supports 32-bit programs. |
| `local@aero-flyout-fix` | Applies thick borders to legacy system flyouts and make them float |
| `local@bch-windhawk` | BasicClassicHook is a theme changer that allows the switching of basic and classic in Control Panel. |
| `local@chatgpt-restored-frame` | Force native title bars and frames for various programs |
| `local@classic-winver-winbrand` | Allows you to restore the Winver dialog from various versions of Windows |
| `local@cpl-reborn` | Restores a bunch of stuff from older Control Panel versions in Windows |
| `local@device-install-ux` | Restores the Windows 7 "Driver Software Installation" dialog by emulating the umpnpmgr pipe protocol and launching Win7's newdev.dll. |
| `local@disable-async-logoff` | Bring back Windows 7's logoff sequence, switching to the 'logging off' screen after all apps have been closed |
| `local@disable-metro-osd` | Disables the Volume/Brightness Popup |
| `local@dwm-3d-experiment` | Restores Windows Vista-7-8.1 3D animations using DWM internal visuals |
| `local@dwm-thick-frames` | Makes all window borders with DWM thick again, like Windows 8.1 and before. |
| `local@explorer-nav-pane-classic-expander-margins` | Restores the margins used in Windows 7 and 8 for the namespace control tree (navigation pane) |
| `local@firefox-thin-borders` | Removes the wide left/right/bottom window borders Firefox 135+ keeps when it draws its own title bar (custom themes like Geckium) |
| `local@fix-bluetooth-bthprops-cpl` | A set of Bluetooth CPL patches that restores its functionality. |
| `local@fix-wmc-mojibake` | This mod fixes a bug in versions of Windows Media Center where the titlebar text becomes mojibake. |
| `local@functional-winver-item` | Makes the "About Windows" item in Explorer's menu function again |
| `local@helpandsupport-clientedge` | Adds ClientEdge to the Help and Support internal window, like Windows 7. |
| `local@kill-and-restore-uwp` | Removes UWP titlebars and restores UWP caption buttons. |
| `local@library-pane` | Restores the library information pane that shows atop library folders in Windows 7. |
| `local@mshtml-native-controls` | Bring back native controls in MSHTML (Internet Explorer and its WebViews) |
| `local@personalization-themes` | Combines all of the themes in Resources into one category, like Windows 7. |
| `local@restore-classic-app-error` | Restores the legacy app error dialogs from Windows XP - 7 |
| `local@restore-classic-wer-dialogs` | Restores the Windows Vista/7/8.x WER crash/hang dialog behavior on Windows 10. |
| `local@restore-win7-folder-thumbnail-skewing` | Makes the generated folder thumbnails in Windows Explorer skew like they did in Windows 7. |
| `local@restrict-restore-actions` | Protects the user by disabling the functionality and allowing the user to quit them before doing any major damage. |
| `local@sud-1607-fix` | Fixes the 1607 version of sud.dll (Default Programs CPL) to work on 19041 shell32.dll server-side |
| `local@themecpl-tweaks` | This mod allows for the Basic and Classic theme files to have their respective and fixes the color corner radius |
| `local@ultimate-themecpl-color` | Brings back Window Color and Appearance page in Personalization to life with set of patches included. |
| `local@w7-shell-ui-accent-overrider` | Overrides the accent to use DWM BlurBehind in shell parts |
| `local@w8ds-setter` | Sets the 'Win8DpiScaling' DWORD to be set as 1 when LogPixels is written to via the registry. |
| `local@waitbmp-loader` | Replaces the "Please wait" screen with a replica of Windows 7's. |
| `local@win7-battery-flyout-brightness` | Adds a Windows 7 style "Screen brightness" slider and an "Enable adaptive brightness" checkbox to the legacy battery flyout |
| `local@win7-file-open-save-toggle-bar-icon` | Restores the bitmap arrow glyph on the "Toggle Folders" button in open/save dialogs. |
| `local@win7-network-flyout-recreation-fix` | Local fork of babamohammed's 5.2.0: DPI-scaled "Connected"/"Connecting" labels, no flicker when clicking networks/buttons, username/password login for WPA2-Enterprise (PEAP-MSCHAPv2) networks, and crisp genuine Win7 icons (refresh, Home/Public/Work) at high DPI |
| `local@win7-style-uac-pos-acc` | Make UAC windows show on top of parent window |
| `local@wlrmdr-empty-fix` | Fix old wlrmdr.exe on Windows 10 will always put the "Empty" balloon on startup |
| `msg-box-font-fix` | Reverts message boxes to their behavior from before Windows 10 1709 |
| `native-titlebars-uwp-lite` | Enables native titlebars in UWP apps |
| `old-this-pc-commands` | Makes "Open Settings", "System properties", etc. in This PC use Control Panel instead of Settings |
| `restore-button-pulse-anim` | Restores the pulse animation that focused buttons played in Windows Vista/7 |
| `titlebar-for-everyone` | Force native title bars and frames for various programs |
| `transparent-screensaver-fix` | Allows transparent screensavers to see your desktop again |
| `uifile-override` | Override UIFILE resources |
| `uiribbon-insetting-fix` | Fixes issues with inset elements in some applications, such as those using Ribbon UI. |
| `win7-alttab-loader` | Loads Windows 7/8.x Alt+Tab on Windows 10. |
| `win7-language-switcher-restorer` | This mod restores the classic Windows 7 and Windows 8.1 language switcher on Windows 10 and 11 |
| `win7-login-fade` | Bring back the old logon screen and sleep fade effect |
| `win7-style-uac-dim` | Restores the desktop screenshot on the User Account Control screen |

## Проверено: уже как в семёрке

Оболочка и трей (Проводник Win7), OSD громкости/яркости отключён (`disable-metro-osd`), Alt+Tab (`win7-alttab-loader`), UAC (`win7-style-uac-*`), Панель управления (`cpl-reborn`, `themecpl-*`, `personalization-themes`), окна ошибок (`restore-classic-*`), установка драйверов (`device-install-ux`), «О программе» (`classic-winver-winbrand`), заголовки UWP (`kill-and-restore-uwp`, `native-titlebars-uwp-lite`), экран блокировки выключен (`NoLockScreen=1`), Win+Shift+S → «Ножницы» Win7 (`optional/win7-snip-hotkey`), тема светлая (`SystemMode=Light`).

## Исправлено в этом проходе

- «Записки»: App Paths `StikyNot.exe` вёл в несуществующую `Program Files\Winaero Tools\Sticky Notes`, теперь на `C:\Windows\System32\StikyNot.exe` (Win7).
- Средство просмотра фотографий Windows зарегистрировано для jpg/png/gif/bmp/ico (`optional/photo-viewer`). В Win7 картинки открывал он, здесь стоял Paint. Сделать его программой по умолчанию: Панель управления → Программы по умолчанию → Задание программ по умолчанию → Средство просмотра фотографий Windows (скрипт этого сделать не может, Windows защищает выбор хешем).

## Осталось от Windows 10

| Что | Почему не исправлено | Что нужно |
|---|---|---|
| Калькулятор: `calc.exe` 10.0.19041 — заглушка, которая запускает приложение из Store; на LTSC его нет, калькулятор не открывается | нет файла Win7 | `calc.exe` + `en-US\calc.exe.mui` из Windows 7 x64 |
| Диалог «Открыть с помощью» (OpenWith.exe, плиточный; падает на ссылках без обработчика) | классический диалог в shell32 Win10 убран | отдельная замена (мод Windhawk или своя программа) |
| Параметры Windows и Центр обновления (SystemSettings) | в Win10 нет Win32-аналога Центра обновления | оставить; обновления на LTSC всё равно ставятся вручную |
| Уведомления приложений (toast) | Проводник Win7 их не показывает, они пропадают | мод, превращающий toast в всплывающую подсказку трея |
| Экран входа (LogonUI) | вид Win10, только эффекты от `win7-login-fade` | замена ресурсов LogonUI — риск не войти в систему |
| sndvol, msinfo32, resmon, cleanmgr, dxdiag, regedit, sdclt, isoburn, MdSched, winver.exe | версии Win10, но окна классические и выглядят почти как в Win7 | по желанию — файлы из Windows 7 |

Файлов Windows 7 (образа или распакованной папки) на диске нет. Если положить образ Windows 7 x64, можно взять из него калькулятор (модуль `05-Extract.ps1` умеет вытаскивать файлы из образа).