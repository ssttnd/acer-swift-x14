# XPS Viewer на Classic 7

Classic 7 подменяет 64-битный `xpsrchvw.exe` версией из Windows 7. Ей нужна `XpsSvcs.dll`, которой в
Windows 10 нет, поэтому любой документ «cannot open» (ошибка 0x80070505). 32-битная программа осталась
родной, но её английский текст тоже подменён, и она падает (0x80073b01).

Скрипт кладёт родную 32-битную программу в `C:\Program Files\XPS Viewer` вместе с подходящим текстом
(берётся британский английский из WinSxS и помечается как en-US) и направляет туда `.xps`, `.oxps` и ярлык.

```powershell
Add-WindowsCapability -Online -Name 'XPS.Viewer~~~~0.0.1.0'   # если компонент не установлен
.\Install-XpsViewer.ps1
```

Удаление: `-Uninstall`. Файлы Microsoft в репозиторий не кладём.
