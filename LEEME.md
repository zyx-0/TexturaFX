# TexturaFX v0.2 - Secuenciador de efectos de 32 pasos

## Archivos que cambian respecto a v0.1
- CMakeLists.txt            (reemplazar)
- Source/PluginProcessor.h  (reemplazar)
- Source/PluginProcessor.cpp(reemplazar)
- Source/PluginEditor.h     (NUEVO)
- Source/PluginEditor.cpp   (NUEVO)
- Source/CustomLookAndFeel.h(NUEVO)
El workflow .github/workflows/build.yml no cambia.

## Uso
- Clic y arrastre en la rejilla: pinta/borra (el primer clic decide). Clic derecho: borra.
- Barras MOD: dibuja la curva. Clic derecho en una barra la devuelve a neutro (linea punteada).
- Selector del carril MOD: elige si modula Filter, Delay Tone o ambos (cantidad = Mod Amount).
- Dado: patron aleatorio. CLEAR: vacia la rejilla.
- Con FL Studio parado el reloj corre solo (a 120 bpm o el ultimo tempo) para que puedas probar.
- 32 pasos = 2 compases de semicorcheas (8 negras), sincronizado al ppq del DAW.
