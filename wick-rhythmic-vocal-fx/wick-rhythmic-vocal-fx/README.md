# Wick Music Rhythmic Vocal FX

Plugin **VST3** (Windows + macOS) de tartamudeo vocal para FL Studio y cualquier DAW con VST3.
Captura una voz, elige la palabra, define repeticiones y ritmo, y arrastra el stutter terminado a tu sesión.

## Uso
1. Pon el plugin en el canal de la voz, pulsa **CAPTURE** y reproduce la voz; pulsa **STOP** (se recorta solo).
2. Ajusta la selección de la palabra arrastrando sobre la forma de onda (doble clic = auto-recorte).
3. **REPEATS** 2/4/8, **RATE** 1/32–1/4 (sigue el BPM del host), **FADE IN**, **PAN** (Off/Ping/Ramp + Width), FX: **PHONE**, **CHORUS**, **BACKVERB**.
4. **PREVIEW** para oírlo, **DRAG TO DAW** para arrastrar el WAV (o **SAVE WAV**).

## Compilar en tu GitHub (Windows + macOS)
```bash
git init && git add . && git commit -m "Wick Rhythmic Vocal FX"
git branch -M main
git remote add origin https://github.com/TU_USUARIO/wick-rhythmic-vocal-fx.git
git push -u origin main
```
GitHub Actions compila solo. Descarga los `.zip` en **Actions → Build VST3 → Artifacts**.
Para publicar una release: `git tag v1.0.0 && git push --tags`.

## Instalar
- **Windows:** copia la carpeta `.vst3` a `C:\Program Files\Common Files\VST3\` y reescanea plugins en FL Studio.
- **macOS:** copia a `/Library/Audio/Plug-Ins/VST3/`. Si lo bloquea Gatekeeper: `xattr -cr "<ruta>.vst3"`.

## Compilar en local
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Colores/estética: `Source/WickLookAndFeel.h` (namespace `Theme`).
