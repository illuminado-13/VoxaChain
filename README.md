# VoxaChain — Suite Vocal Urbana Open-Source (C++20 / JUCE 8)

Suite modular de procesamiento vocal nativa (sin WebView) inspirada en el flujo de trabajo de las cadenas vocales modernas para música urbana (Reggaetón, Trap, R&B, Pop, Drill, Afro, Dembow, Dancehall, Rap, Corrido y Bachata).

## Suite de 7 Plugins Incluidos
Todos se compilan desde el mismo motor DSP compartido (`Source/DSP/`):
1. **`VoxaChain`** — Cadena vocal completa (los 8 módulos integrados).
2. **`VoxaTune`** — Afinador en tiempo real + *Graph Mode*.
3. **`VoxaHarmony`** — Armonías automáticas diatónicas.
4. **`VoxaEq`** — EQ tonal vocal + EQ gráfico interactivo sobre FFT en vivo + *Air Sheen*.
5. **`VoxaDyn`** — Compresión (3 caracteres), De-Esser, Gate, Tape, Color + Preamp (6 modelos).
6. **`VoxaSpace`** — Reverb (4 tipos) + Tape Delay sincronizado (Ping-Pong) + *Smart Ducking*.
7. **`VoxaFlavor`** — 13 FX creativos + cadena **Multi-FX de 3 slots reordenables (*drag & drop*)**.

## Módulos y Características
- **Pre-FX Pitch Detection (YIN):** Detecta el tono antes del preamp/EQ para mantener estabilidad al ecualizar.
- **Doble motor de afinación:**
  - Calidad de estudio con **Signalsmith Stretch 1.4.0** (MIT) preservando formantes.
  - Modo **`LOW LAT`** granular de baja latencia (~8 ms) para grabar monitoreando afinado.
  - Reporte dinámico de latencia al DAW (`setLatencySamples`).
- **Graph Mode:** Curva en vivo (entrada vs. afinada), activación/desactivación por nota (`C..B`) y ajuste manual en semitonos.
- **6 Preamps analógicos:** `Tube 610`, `Iron 73`, `Punch 512`, `Air 250`, `FET 76`, `Opto 737` con `BODY` y `BRIGHT`.
- **Air Sheen:** 5 frecuencias (`2.5k`, `5k`, `10k`, `20k`, `40k`).
- **EQ vocal + Gráfico interactivo:** Clic para añadir banda (hasta 8), arrastrar Hz/dB, rueda del mouse para Q, doble clic para eliminar.
- **Dinámica:** `Z-Curve`, `Punch`, `Clean` + `Tape`, `Color`, De-Esser (3–8 kHz), Gate y medidor GR.
- **Space:** Reverb (`Hall`, `Plate`, `Room`, `Chamber`) + Delay sincronizado al BPM (`1/16`–`1/1`, `Ping-Pong`), *Wet Only* y **Smart Ducking**.
- **138 Presets de fábrica originales:**
  - 88 presets vocales (40 `LEAD`, 20 `DUBS / BACKS`, 28 `VOCAL FX` en 11 géneros).
  - 50 recetas **Multi-FX** de 3 slots.
  - Guardado de presets y recetas de usuario en JSON.
- **Interfaz nativa redimensionable (70%–160%)**, comparador `A/B`, `BYPASS`, `LOW LAT`, limitador suave opcional y medidores IN/GR/OUT.

## Cómo compilar en Windows (VST3 + Standalone)
Requisitos: **Visual Studio 2022** (carga *Desarrollo para el escritorio con C++*) + **CMake 3.24+** + **Git**.

```powershell
.\scripts\build_windows.ps1
```

Los plugins `.vst3` se generan en `build-win\*_artefacts\Release\VST3\`. Cópialos a:
`C:\Program Files\Common Files\VST3\`

### Alternativa sin instalar Visual Studio
Sube este proyecto a GitHub y ejecuta el workflow `.github/workflows/build.yml` (*Actions → Build VoxaChain VST3 Suite*) para descargar el artefacto compilado `VoxaChain-Windows-VST3`.

## Cómo compilar y probar en Linux
```bash
chmod +x scripts/build_linux.sh
./scripts/build_linux.sh
```

## Estructura
```
Source/
├── DSP/       # Los 8 módulos + VocalChainEngine (puro C++20, sin dependencias de UI)
├── Core/      # Parámetros APVTS, 138 presets de fábrica y PresetManager JSON
├── UI/        # LookAndFeel nativo, SpectrumEqView, PitchGraphView, MultiFxRackView
└── Plugins/   # VoxaChain (cadena completa) + wrapper genérico para los 6 plugins sueltos
Tests/
└── DspTests.cpp
```

## Próximos pasos recomendados (v1.1 / v2.0)
- **Sobremuestreo 2x/4x** con `juce::dsp::Oversampling` en `PreampModule` (activable cuando `LOW LAT` está apagado).
- **Graph Mode con grabación de línea temporal (ARA / timeline)** para editar nota por nota sobre clips de audio completos.
- **Crossfade dual-engine sin saltos** entre `LOW LAT` y `Studio` (Signalsmith Stretch) al conmutar en reproducción.
- **Soporte AAX** (requiere SDK y firma de desarrollador de Avid).

## Licencia
GPL-3.0-or-later (compatible con JUCE 8 open-source y Signalsmith Stretch MIT).
