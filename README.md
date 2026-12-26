# HARMONY STUDIO by Joseph Tineo (versión 0.1)

## Arquitectura
voz del DAW -> detector YIN -> marcas de periodo -> TD-PSOLA por voz/capa -> mezcla y pan
-> reverb + delay -> protección de pico. Interfaz separada; se comunica por APVTS y atómicos.

- Source/Engine: motor en C++ puro (tonalidad, detección, armonía, humanización, coro)
- Source/PluginProcessor: plugin JUCE, parámetros, efectos, bypass
- Source/GUI: interfaz
- Tests: pruebas del motor

## Compilar sin instalar nada (GitHub)
1. Crea un repositorio en github.com y sube TODO el contenido de esta carpeta, incluida `.github`.
2. Pestaña Actions -> "Compilar VST3" -> Run workflow.
3. Al terminar, descarga el artefacto HarmonyStudio-Windows.

## Compilar en tu PC
Visual Studio 2022 ("Desarrollo para el escritorio con C++"), CMake y Git:

    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release
    ctest --test-dir build -C Release

## Instalar
Copia la carpeta `Harmony Studio.vst3` a `C:\Program Files\Common Files\VST3\`.
REAPER: Options > Preferences > VST > Re-scan. FL Studio: Plugin Manager > Find installed plugins.

## Uso
Inserta el plugin en la pista de la voz (una sola persona, sin música ni reverb previa).
Elige tonalidad y escala (manual es lo más fiable), los intervalos de las voces 2-4 y ajusta el mezclador.
Los deslizadores junto a cada voz cambian su formant (carácter vocal). "Real Human Choir" añade capas.

## Estado
Probado (solo motor, Linux, voz sintética): armonía por escala, afinación, sin NaN ni clipping.
NO probado: compilación del plugin JUCE, Windows, REAPER, FL Studio, voces reales.

Pendiente: presets (18 + propios), EQ/compresor/de-esser/saturación por voz, efectos individuales,
MIDI de acordes, escala personalizada en la interfaz, modos ECO/NORMAL/STUDIO, respiración,
medidor con indicador de clip, instalador.

Licencia: JUCE tiene sus propias condiciones; revísalas antes de vender el plugin.
