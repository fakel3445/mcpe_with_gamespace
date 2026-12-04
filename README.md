# MCPE для Windows c Gamespace
## Как собрать ?
 - Установите Microsoft Visual Studio 2012
 - Откройте проект и настройте конфигурацию сборки
 - Соберите проект, файл MinecraftWin32.exe будет находится в projects/win32/Release (или DebugDEMO или Debug )

## Проблемы с запуском
### Ошибка и за не найденной библиотеки
 - Решение: Переместите файлы libpng12.dll и zlib1.dll из папки lib/bin в туже папку где находится исполняемый файл
### Ошибка и за не найденных файлов
 - Решение: Переместите папку data в папку projects
 > [!WARNING]
> Во всех сборках до 111, при игре в мире присутствуют утечки памяти.
> Рекомендуем каждые 15-30 минут перезаходить в мир.
## Управление
 - W - Веперд
 - A - Влево
 - S - Вправо
 - D - Назад
 - Q - Выбросить
 - T - Чат
 - E - Инвентарь
 - F2 - Скриншот
 - F3 - Координаты и отладочная информация
 - F7 - Изометрический скриншот
 ## Команды
 - /gamemode <0/1>
 - /give <item_id> <count> <data>
 - /time set <day/noon/night/midnight/ticks>
 - /time add <ticks>
 - /spawn
 - /heal
 - /kill
 - /clear
 - /pos
 - /say
 - /tp <x> <y> <z>
 - /difficulty <peaceful/easy/normal/hard>
 - /we
 - /help
