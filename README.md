# CristianPlugins

Plugin de audio para macOS (AU + VST3) con:

- **Opto Leveler** estilo CLA-2A: *Peak Reduction*, *Gain*, modo Compress/Limit, release dependiente del programa.
- **De-esser** con frecuencia ajustable.
- **EQ** de 3 bandas (Low shelf, Mid con frecuencia, High shelf).
- **Saturación** (tanh con sobremuestreo 2x), Drive y Sat Mix.
- Input / Output / Mix (paralelo), medidor de reducción de ganancia.

Cadena: Input → EQ → De-esser → Opto Leveler → Gain → Saturación → Output → Mix.

## Compilar en GitHub (sin instalar nada)
1. Sube esta carpeta a un repositorio nuevo en tu GitHub (rama `main`).
2. Ve a la pestaña **Actions** → se ejecuta *Build CristianPlugins (macOS)*.
3. Al terminar, descarga el artefacto **CristianPlugins-macOS** (zip con `.vst3` y `.component`).

## Instalar
- `CristianPlugins.component` → `~/Library/Audio/Plug-Ins/Components/` (**este es el formato que usa Logic Pro**)
- `CristianPlugins.vst3` → `~/Library/Audio/Plug-Ins/VST3/` (para Ableton, Reaper, etc.)

Al ser un build sin firma de desarrollador, macOS puede bloquearlo: en Terminal
`xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/CristianPlugins.component`
(igual para el .vst3). Luego reinicia Logic; si no aparece, ejecuta
`killall -9 AudioComponentRegistrar` y vuelve a abrirlo (la validación se hace sola).

## Compilar en tu Mac
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
