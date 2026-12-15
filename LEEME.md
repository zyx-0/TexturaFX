# TexturaFX v0.3 - secuenciador de efectos de 32 pasos, 8 carriles

## Archivos (reemplaza/anade todos en tu repo)
- CMakeLists.txt
- Source/PluginProcessor.h / .cpp
- Source/FactoryPresets.cpp   (NUEVO)
- Source/PluginEditor.h / .cpp
- Source/CustomLookAndFeel.h
El workflow .github/workflows/build.yml no cambia.

## Carriles
FILTER (LP/BP/HP) - STUTTER (rate, reverse) - PULSAR (tremolo/gate sync) - TAPE (drive, stop, wow, dust)
CHORUS (3 voces) - RESONATOR (combs afinados: key + chord + octave) - DELAY (envio) - NEBULA (reverb, envio)
Clic en el nombre del carril (o pintar en el) = muestra sus knobs abajo.

## Presets
Flechas < > en la cabecera, o clic en el nombre para abrir el navegador:
buscar por nombre, estilo, tonalidad o efecto. SAVE AS... guarda en
%APPDATA%\TexturaFX\Presets  (boton FOLDER para abrirla).

## Uso
- Rejilla: clic/arrastre pinta o borra (el 1er clic decide). Clic derecho borra.
- Barras MOD: dibuja la curva; clic derecho = neutro. Selector: Filter / Delay Tone / Both.
- Con FL parado el reloj corre solo para poder probar. 32 pasos = 2 compases.
