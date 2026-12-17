# TrainingDiary: переносимые Release-сборки

## Требования

CMake 3.21+, компилятор C++17, Qt 6.4+ (Core, Gui, Widgets, Sql, Network). Для одинакового окружения CI использует Qt 6.8.2. На Windows — MSVC 2022 x64. На Linux нужны компилятор, заголовки OpenGL и системные графические библиотеки. В CMake включены AUTOMOC, AUTOUIC (`qt_standard_project_setup`) и AUTORCC: добавьте каждый новый исходник, moc-заголовок, `.ui` или `.qrc` в список цели. Для новых файлов предусмотрен `cmake/TrainingDiaryExtraSources.cmake`, например `target_sources(TrainingDiary PRIVATE diaryplatform.cpp diaryplatform.h)`.

## Windows: собрать и упаковать

В PowerShell, где доступен CMake, укажите путь к Qt MSVC x64 (замените пример своим):
```powershell
$qt = 'C:/Qt/6.8.2/msvc2022_64'
cmake -S . -B build-win -A x64 "-DCMAKE_PREFIX_PATH=$qt"
cmake --build build-win --config Release
ctest --test-dir build-win -C Release --output-on-failure
cmake --install build-win --config Release --prefix "$PWD/install-win"
./scripts/package-windows.ps1 -Exe "$PWD/install-win/bin/TrainingDiary.exe" -QtDir $qt -Out "$PWD/TrainingDiary-windows-x64"
Compress-Archive -Path ./TrainingDiary-windows-x64 -DestinationPath TrainingDiary-windows-x64.zip
```

Перенесите весь ZIP, а не только `.exe`. После распаковки откройте `TrainingDiary.exe`. В пакете проверяются Qt DLL, `platforms/qwindows.dll`, `platforms/qoffscreen.dll` и `sqldrivers/qsqlite.dll`. Если на целевой Windows отсутствует необходимый runtime MSVC, установите [официальный VC++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). Проверка приложения на чистой Windows выполняется отдельной CI-задачей.

## Linux: собрать и упаковать

```bash
QT="$HOME/Qt/6.8.2/gcc_64"
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT"
cmake --build build-linux --parallel 2
ctest --test-dir build-linux --output-on-failure
cmake --install build-linux --prefix "$PWD/install-linux"
python3 scripts/package-linux.py --binary install-linux/bin/TrainingDiary --qt "$QT" --out TrainingDiary-linux-x86_64
tar -czf TrainingDiary-linux-x86_64.tar.gz TrainingDiary-linux-x86_64
```

Распакуйте архив целиком и запустите `./TrainingDiary-linux-x86_64/TrainingDiary` из терминала или файлового менеджера. Скрипт находит Qt в соседнем `lib/`, не требует установки Qt SDK и не меняет системные настройки. Панель в окружении с X11/XWayland использует `qxcb`, а автопроверка в контейнере — также `qoffscreen`. Пакет сохраняет зависимости от glibc и графического стека целевой системы; это не обещание работы на любой версии Linux. Список внешних библиотек записывается в `system-libraries.txt`. Базовая CI-цель — Ubuntu 24.04 x86-64 с указанными в workflow системными библиотеками.

## Проверка и доказательства

- CI собирает ZIP Windows и tar.gz Linux, а затем проверяет их на отдельных раннерах без установки Qt. Протоколы и реальные снимки публикуются как артефакты выполнения, только если тесты действительно дошли до формирования файлов.
- Linux: `QT_QPA_PLATFORM=offscreen QT_DEBUG_PLUGINS=1 ./TrainingDiary --smoke /tmp/TrainingDiary-linux.png`. Для интерактивного показа запустите без `--smoke`.
- Windows: задайте `$env:QT_QPA_PLATFORM = 'offscreen'` и запустите `./TrainingDiary.exe --smoke "$PWD/TrainingDiary-windows.png"`. Для обычного показа сбросьте эту переменную.
- Тест добавляет тестовую тренировку в изолированное хранилище, проверяет размер выборки и сохраняет PNG. При отдельном прогоне с `QT_DEBUG_PLUGINS=1` лог подтверждает загрузку SQL-плагина из комплекта.
- Справка: [CMake deployment Qt](https://doc.qt.io/qt-6.8/cmake-deployment.html), [Qt for Linux — Deployment](https://doc.qt.io/qt-6.8/linux-deployment.html), [Qt for Windows — Deployment](https://doc.qt.io/qt-6.8/windows-deployment.html).
