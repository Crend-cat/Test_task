# Стрибог-256

## Описание

Консольное приложение на языке C для вычисления хэш-значений файлов алгоритмом Стрибог-256 (ГОСТ Р 34.11-2012) с использованием Windows CryptoAPI 1.0 и CryptoPro CSP.

Реализован дополнительный пункт задания со звёздочкой: обработка всех файлов каталога вместо файлов только вида `text_i`.

## Среда разработки

- ОС: Windows.
- Язык: C.
- IDE: CLion 2026.
- Компилятор: MSVC из Visual Studio 2022 Community.
- Интерфейс хэширования: Windows CryptoAPI 1.0.

## Сборка



Для сборки на необходимы Visual Studio 2022 с компонентом MSVC или MinGW и CryptoPro SDK. Для запуска готового `.exe` необходим установленный и настроенный CryptoPro CSP.

Установка Cmake и автоматическое добавление в PATH.
```powershell
winget install --id Kitware.CMake -e
```
Для добавления Cmake в PATH необходимо закрыть терминал и заново его открыть.



Выполните поиск в PowerShell из корневой папки проекта:
```powershell
Get-Command gcc, mingw32-make -ErrorAction SilentlyContinue |
    Select-Object Name, Source

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (Test-Path $vswhere) {
    & $vswhere -latest -products '*' -version '[17.0,18.0)' `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
}
```

Если найдена Visual Studio 2022 с компонентами C++ (MSVC)
```powershell
if (Test-Path .\build-msvc) { Remove-Item -Recurse -Force .\build-msvc }
cmake -S . -B build-msvc -G "Visual Studio 17 2022" -A x64
cmake --build build-msvc --config Release --parallel
```

Если найдены и GCC, и mingw32-make (MinGW)
```powershell
if (Test-Path .\build-mingw) { Remove-Item -Recurse -Force .\build-mingw }
$gcc = (Get-Command gcc -ErrorAction Stop).Source
cmake -S . -B build-mingw -G "MinGW Makefiles" "-DCMAKE_C_COMPILER=$gcc" -DCMAKE_BUILD_TYPE=Release
cmake --build build-mingw --parallel
```

## Запуск

Для MSVC
```powershell
Set-Location .\build-msvc\Release
.\Test_task.exe
```
Для MinGW
```powershell
Set-Location .\build-mingw
.\Test_task.exe
```

Программа определяет собственный каталог по расположению `.exe`. Обрабатываются файлы, находящиеся рядом с исполняемым файлом. Папки пропускаются.

## Исследование производительности 

Для проверки использовался тестовый набор из 364 файлов разных расширений и разного наполнения. Максимальный размер файла 109МБ.

Проведено сравнение времени выполнения при разных размерах буфера чтения и передачи данных в `CryptHashData()`.

| Размер буфера, байт | Среднее время, с |
|--------------------:|-----------------:|
|                  16 |         8,499317 |
|                  64 |         4,441752 |
|                 128 |         3,767758 |
|                 256 |         3,333252 |
|               1 024 |         3,070983 |
|               4 096 |         2,847801 |
|              16 384 |         2,612485 |
|              65 536 |         2,569981 |
|             262 144 |         2,535990 |

По результатам проведённых измерений на тестовом наборе наименьшее среднее время среди проверенных вариантов показал буфер 262 144 байта — 2,536 с. На данный момент размер буфера 1024 байт.


## Затраченное время (примерно)

Общее время — 10,5 часов
Изучение теории — 3 часа
Реализация и отладка — 7,5 часов