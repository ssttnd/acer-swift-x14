# Disk Defragmenter в стиле Windows 7

Окно вместо «Optimize Drives» из Windows 10: расписание, список дисков, Analyze disk и Defragment disk.
Интерфейс на английском. Своего дефрагментатора внутри нет, работу делает системный `defrag.exe`:

- **Analyze disk**: `defrag /A`, на диске ничего не меняется;
- **Defragment disk** для жёстких дисков: `defrag /D`;
- **Optimize disk** для SSD: `defrag /L`, то есть только TRIM, без дефрагментации.

Расписание хранится в штатной задаче `\Microsoft\Windows\Defrag\ScheduledDefrag`. Вариант
«Automatic (weekly maintenance)» возвращает её обычную настройку. Работа от батареи задачей запрещена.

```powershell
.\Install-DiskDefragmenter.ps1
```

Ставит exe в `C:\Program Files\DiskDefragmenter` (один запрос UAC), переводит на него ярлыки в «Пуске»
и кнопку на вкладке Tools в свойствах диска. Удаление: `-Uninstall`. Сам `dfrgui.exe` не меняется,
поэтому набранное вручную `dfrgui` откроет окно Windows 10.

Проверено на SSD. На жёстком диске и на компьютере с несколькими дисками не проверялось.
