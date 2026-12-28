# Ярлыки для программ из Microsoft Store

Панель задач Windows 7 ищет у программы ярлык в меню «Пуск». У программ из Store его нет, поэтому в списке по правой кнопке
не было имени программы и пункта «Pin this program to taskbar». Скрипт создаёт такой ярлык (или дописывает к готовому
идентификатор программы):

    .\New-StoreShortcut.ps1 -Package SpotifyAB.SpotifyMusic -Name Spotify
