# AetherTune VST3 (Windows x64)

Afinador vocal automático ligero en formato **VST3** para Windows con estética **pastel rosa**, perillas futuristas estilo cyberpunk y detalles **cyber sigilism**.

## Controles incluidos
- **Speed** (0–100%): Velocidad de corrección (de afinación natural a hard-tune robótico).
- **Humanizer** (0–100%): Suaviza las notas sostenidas para conservar expresión humana.
- **Vibrato** (0–100%): Agrega vibrato vocal suave (5.4 Hz) tras el ataque de cada nota.
- **Presets vocales**: `Low Male`, `Tenor`, `Alto Tenor`, `Alto`, `Soprano`, `Wide Vocal`.
- **Key & Scale**: Cuantización precisa a escala cromática, mayor, menor, pentatónica menor o menor armónica.

## Cómo compilar el VST3 y el instalador en GitHub
1. Descomprime este archivo ZIP.
2. Crea un repositorio nuevo en GitHub (puede ser público o privado).
3. Sube **todos los archivos** (asegúrate de incluir la carpeta oculta `.github/workflows/build-windows.yml`).
4. Ve a la pestaña **Actions** en tu repositorio de GitHub.
5. GitHub Actions ejecutará automáticamente **Build Windows VST3 & Installer** en Windows.
   - Si no inicia solo, pulsa **Run workflow**.
6. Al terminar (aprox. 3–5 minutos), entra al workflow completado y en **Artifacts** descarga:
   - `AetherTune-VST3-Win64` (archivo `.vst3` listo para copiar).
   - `AetherTune-Windows-Installer` (instalador automático `AetherTune_Setup_Win64.exe`).

## Notas de compatibilidad con vocales
- Soporta pistas **mono → mono**, **mono → stereo** y **stereo → stereo**.
- Incluye filtro paso-alto (65 Hz) interno solo para el detector de tono (elimina golpes y graves falsos).
- Usa algoritmo **YIN + interpolación parabólica + filtro de mediana de 3 cuadros** para evitar saltos de octava.
- Durante consonantes sin tono (`s`, `t`, `k`, respiración) cruza suavemente a la señal alineada para mantener la voz cristalina.
