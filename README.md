# CRAY LDR MIX BLUEPRINT (VST3)

Sistema inteligente de análisis y recomendación de balance premezcla para Windows (VST3 x64, C++17 / JUCE 8).


## Alcance de las mediciones y limitaciones conocidas

- **Short-Term LUFS:** no se publica como válido hasta completar una ventana de 3 segundos.
- **Integrated LUFS:** se calcula a partir de bloques de 400 ms con gating absoluto y relativo. Las entradas mono se contabilizan como un solo canal; una señal dual-mono estéreo aporta ambos canales.
- **Pico inter-sample:** la implementación actual es una estimación por interpolación cúbica 4x. No debe interpretarse como un medidor True Peak certificado conforme a ITU-R BS.1770 ni sustituye un medidor de mastering dedicado.
- **Spread LUFS (P95-P10):** describe la dispersión de los bloques Short-Term válidos; no es EBU Loudness Range (LRA).
- **Perfiles de género:** son puntos de partida heurísticos para balance relativo. No representan objetivos normativos ni sustituyen la escucha y la referencia comercial.
- **Confianza:** depende de la duración activa de la entrada con menos tiempo analizado, la estabilidad y el número de señales evaluadas.

La compilación automatizada verifica compilación y tests unitarios. La validación final de routing y comportamiento debe realizarse en FL Studio 26 y Cubase 13 con proyectos reales; hasta completar esa prueba, no se declara compatibilidad DAW verificada.

## Arquitectura de Routing (FL Studio 26 y Cubase 13)
- **1 bus principal estéreo** (con salida silenciada por defecto mediante `muteMainOut` para evitar duplicar audio hacia el Master).
- **16 buses auxiliares estéreo independientes** (`Aux 1` a `Aux 16`), asignables manualmente a 18 funciones musicales.

### Routing rápido en FL Studio 26
1. Inserta **CRAY LDR MIX BLUEPRINT** en un canal dedicado del Mixer (p. ej. Insert 20).
2. En cada pista origen (Beat, Voz principal, Dobles, Coros, Adlibs...), haz clic derecho en la flecha de envío hacia el Insert 20 y elige **Sidechain to this track**.
3. Abre el icono de engranaje del plugin (*Fruity Wrapper → Processing → Connections*) y asigna cada envío a `Aux 1`, `Aux 2`, etc.

### Routing rápido en Cubase 13
1. Crea un **Group Channel** o **FX Channel** e inserta **CRAY LDR MIX BLUEPRINT**.
2. En los *Sends* de cada pista origen, selecciona `CRAY LDR MIX BLUEPRINT - Side-Chain 1`, `Side-Chain 2`, etc.

## Compilación local (Windows 10/11)
Requisitos: Visual Studio 2022 (Desktop C++), CMake >= 3.22 y Git (o `JUCE_DIR` apuntando a JUCE 8.0.6).

```powershell
cmake --preset win-vs2022-x64
cmake --build --preset win-vs2022-x64-release
ctest --preset win-vs2022-x64-test
```

El `.vst3` compilado se genera en:
`build/vs2022-x64/CrayLdrMixBlueprint_artefacts/Release/VST3/CRAY LDR MIX BLUEPRINT.vst3`
