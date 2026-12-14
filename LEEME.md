# TexturaFX v0.1

## Compilar en Windows (local)
Requisitos: Visual Studio 2022 (carga "Desarrollo de escritorio con C++"), CMake y Git.

    cmake -B build
    cmake --build build --config Release

El plugin queda en: build\TexturaFX_artefacts\Release\VST3\TexturaFX.vst3
Copialo a: C:\Program Files\Common Files\VST3\

## Compilar sin instalar nada (GitHub Actions)
Sube la carpeta a un repo de GitHub. En la pestana Actions, cada push compila
y deja el .vst3 descargable en "Artifacts".

## En FL Studio
Options > Manage plugins > Find installed plugins (Start scan).
Aparecera en el navegador de plugins como TexturaFX (efecto).
Con el plugin cargado, cierra FL antes de recompilar o el archivo estara bloqueado.
