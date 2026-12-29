# alphateam-decomp

[English](README.md) · [Форматы](docs/FORMATS.md) · [Принятые решения](DECISIONS.md)

Открытый проект на C++17 по изучению форматов и движка LEGO Alpha Team для Windows 2000 года. Первый работающий инструмент показывает каркас окружения и маркеры объектов. На Windows x64 проверена карта `M1010.PUZ` с 12 объектами и 1 878 треугольниками окружения.

Полная игровая логика, материалы, персонажи, анимация и меню пока в разработке. В репозитории нет ресурсов игры. Используйте собственный экземпляр.

## Проверка без диска

Нужны компилятор C++17, CMake 3.20+ и Python 3.11+. Команды запускаются из корня репозитория.

```sh
cmake -S . -B build/core -DDESKTOP=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
python -m unittest discover -s tests
```

## Запуск на Windows x64

1. Распакуйте [три архива SDK](README.md#windows-x64-viewer) в `build/sdk/`. Готовую папку с теми же пакетами можно указать параметром `-SdkRoot`.
2. Если уже есть папка с Etc.pac, Fin.pac, Map.pac и Audio.pac, укажите её в командах ниже. Для извлечения из проверенного издания InstallShield 6 скопируйте содержимое диска в `iso/` и выполните `python tools/extract.py`. Скрипт заменяет одноимённые файлы в `extracted_game/`.
3. Выполните в PowerShell следующие команды.

```powershell
./tools/build-windows.ps1 -GameData ./extracted_game
./build/windows/alpha.exe ./extracted_game M1010.PUZ
```

Стрелки сдвигают проекцию. Пробел, щелчок левой кнопкой в любой точке или A на контроллере подают сигнал панели. Маркеры панели и двери меняют цвет. Esc закрывает окно. Это проверка гипотезы о передаче сигнала между объектами.

## Работа с данными

- `python tools/pack.py` проверяет таблицы архивов.
- `python -m pip install -r requirements.txt` устанавливает Pillow для `python tools/validate.py`. Проверка сохраняет локальные WAV и тексты в `build/assets/`.
- `python tools/inspect_pe.py` анализирует импорты и строки без запуска оригинальных DLL. Нужны `iso/` и `extracted_game/`.

[Лицензия MIT](LICENSE) распространяется на новый код. Игровые материалы и товарные знаки принадлежат их правообладателям. Проект независимый. Не добавляйте файлы игры, дампы и установщики в Git или обсуждения.
