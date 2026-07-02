# GitCAD

Система контроля версий для 3D-моделей и чертежей — Git + GitHub, но для CAD.

## Сборка

​```bash
cmake -S . -B build
cmake --build build
​```

## Использование (MVP)

​```bash
../build/cli/Debug/gitcad.exe init
../build/cli/Debug/gitcad.exe hash-object file.txt
​```

## Структура проекта

- `core/` — библиотека ядра (ObjectStore, Index, CommitGraph, RefStore)
- `cli/` — исполняемый файл командной строки