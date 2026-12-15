# OBS Studio — Modern Live DAW Workspace & Marshall Gateway
### *Midas MR18 & Marshall CODE 50 Edition*

[![OBS Studio](https://img.shields.io/badge/OBS%20Studio-30.0%2B%20%7C%2031.0%2B%20%7C%2032.0%2B%20%7C%2033.0%2B-blue.svg)](https://obsproject.com/)
[![Language](https://img.shields.io/badge/Language-C%2B%2B20-orange.svg)](https://isocpp.org/)
[![Framework](https://img.shields.io/badge/GUI-Qt%206.8%2B%20%2F%20QWidgets-green.svg)](https://www.qt.io/)
[![MIDI](https://img.shields.io/badge/Hardware-WinMM%20USB%20MIDI-gold.svg)]()
[![Platform](https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg)]()
[![License](https://img.shields.io/badge/License-GPL--2.0-red.svg)](LICENSE)

*Read this in: [English](#english) | [Español](#español)*

---

<a name="english"></a>
## English

### Overview

**`obs-daw-workspace`** is a native C++20 / Qt6 plugin for **OBS Studio** that transforms the traditional OBS audio mixer into a modern, high-performance **Live Digital Audio Workstation (DAW) Console**.

Built for live performers, streamers, musicians, and broadcast engineers using multi-channel digital consoles (such as the **Midas MR18**, **Behringer XR18 / X32**) and guitar modeling amplifiers (such as the **Marshall CODE 50 / CODE Series**).

---

### Key Screenshots

| OBS Live DAW Console Dock (Bottom Tray) | Marshall CODE 50 Full Gateway Live Rig |
|:---:|:---:|
| ![OBS Live DAW Dock](docs/screenshots/01_obs_live_daw_dock.png) | ![Marshall CODE 50 Gateway](docs/screenshots/05_marshall_code_full_gateway.png) |

| Studio DAW Full Floating Console (100mm Faders) | MIDAS MR18 Presets & Templates Manager |
|:---:|:---:|
| ![DAW Full Studio Console](docs/screenshots/03_daw_full_studio_console.png) | ![MIDAS Template Manager](docs/screenshots/07_midas_template_manager.png) |

---

### Core Features

#### 1. Dual-Interface Architecture (Adaptive Geometry)
* **Bottom Tray Mode (Compact Horizontal Mixer):**
  * Automatically engages when docked in the bottom panel of OBS (height < 280–320px).
  * Horizontal channel strips featuring smooth faders, integrated stereo peak/RMS VU meters, digital dB readouts, mute (`M`), solo (`S`), headphone monitor toggle (`🎧`), and track color tags.
  * Compact **`[FX: N]`** popup button: opens the full VST/FX insert rack without consuming permanent vertical screen space.
  * Clean, de-cluttered toolbar: no redundant OBS recording/streaming buttons. Features audio monitor output selector, quick CODE 50 status, and 1-click **`[ ⛶ Undock / Full Window ]`**.
* **Full Studio DAW Console (Floating / Fullscreen Mode):**
  * Automatically expands when undocked or resized to height ≥ 320px (or via `F10`).
  * Professional 100mm vertical faders (-60 dB to +6 dB scale; double-click resets to unity 0.0 dB).
  * High-resolution stereo VU meters and rotary pan/gain knobs.
  * Permanent **8-slot Inline VST/FX Insert Rack** with 1-click plugin opening and native drag-and-drop reordering/copying.
  * Independent **Master Bus** on the right with vertical fader, stereo master metering, and mute.

#### 2. Marshall CODE 50 Live Rig & Gateway Re-creation
* **Official OBS Dock (`obs_marshall_code_dock`):** Registerable as a dedicated dock in OBS *Panels (Docks)* menu, dockable as a tab next to the mixer or undocked onto a secondary display.
* **Complete Marshall Gateway App Integration:**
  * **7-Block Interactive Rig Chain:** `[PRE-FX] -> [PRE-AMP] -> [MOD] -> [DELAY] -> [REVERB] -> [POWER AMP] -> [CABINET]` with LED bypass toggles.
  * **270° Gauge Rotary Knobs:** High-contrast illuminated arcs and central digital readouts matching Marshall hardware faceplates.
  * **Pre-FX Pedals:** Compressor, Distortion, Guv'nor, O.D., Auto Wah, and Pitch Shifter with dynamic parameter labels.
  * **14 Pre-Amp Models:** JTM45, Bluesbreaker, Plexi 1959, JCM800 2203, JCM2000 DSL, JVM410H, Silver Jubilee, Clean American, Acoustic Sim, etc.
  * **Integrated Guitar Tuner:** Note indicator, cents needle, and 1-click audio mute (`CC 64`) for silent on-stage tuning.
  * **Direct 75-Byte SysEx Hardware Writer:** Write edited presets permanently into amplifier flash memory slots (00 to 99) offline without an internet connection.
* **Scraped Community Patch Database (3,202 Patches):**
  * Bundled database scraped from [marshallcode.tools](https://marshallcode.tools/) (709 KB embedded in Qt resource binary).
  * Live search by Song Title, Artist, or Patch ID. Quick filter buttons for popular artists (*Casiopea, AC/DC, Jimi Hendrix, Metallica, Pink Floyd, Van Halen, SRV, GNR, Queen, Iron Maiden*).
  * **1-Click Test ("⚡ PROBAR"):** Transmits MIDI CC commands directly to the amplifier AND decodes parameters into the UI knobs and models in real time.
* **Non-Blocking WinMM USB MIDI Controller:**
  * Auto-reconnect background timer (1500 ms).
  * Web MIDI port-contention detection: displays clear diagnostics (`⚠️ Port Busy`) if Google Chrome or Edge has locked the exclusive WinMM port.

#### 3. Midas MR18 & Multi-Channel Management
* **Zero Scene Tampering:** Templates and presets manage AUDIO SOURCES only. Never creates, renames, or pollutes your OBS scene list.
* **Smart Input Replacement:** Switching templates cleanly replaces previous inputs, completely preventing channel accumulation.
* **Multi-Channel Selection (Shift / Ctrl / Ctrl+A):**
  * `Shift + Click`: Range selection across channel strips.
  * `Ctrl + Click`: Toggle individual channel selection.
  * `Ctrl + A`: Select all channels.
  * Selected strips light up with an electric cyan studio glow (`#00D4FF`).
* **1-Click Batch Delete:** Press `Delete` / `Supr` or click `[ ✕ Delete Selected (N) ]` to delete all selected audio inputs in a single step with a single confirmation prompt.
* **Interactive Color Picker (`QColorDialog`):** Click any channel color tag to choose custom colors. Persisted permanently in source settings (`daw_track_color`).
* **In-Place Channel Renaming:** Double-click any channel name to rename (`obs_source_set_name`).
* **Factory Templates for Midas MR18:**
  * `MIDAS MR18 - 18 Ch Banda Completa` (18 channels: Kick, Snare, Hi-Hat, Toms, Overheads, Bass DI/Mic, CODE 50 Guitars L/R, Keys L/R, Lead/Backing Vox, Talkback, Metronome).
  * `MIDAS MR18 - 8 Ch Acústico / Voces`.
  * `MIDAS MR18 + CODE 50 Live Streaming`.
  * Export (`.json`) and Import (`.json`) to share templates between setups.

---

### Building from Source

#### Prerequisites
* Windows 10/11 64-bit
* Visual Studio 2022 (MSVC 19.3x / C++20 toolset)
* CMake 3.22 or higher
* Qt 6.8+ (Core, Gui, Widgets, Network)
* OBS Studio 30+ installed (`C:/Program Files/obs-studio`)

#### Build Steps
```powershell
### Compilación y Despliegue

```powershell
# 1. Clonar el repositorio
git clone https://github.com/bertolucci1/OBS-MIXER-DAW.git
cd OBS-MIXER-DAW

# 2. Configurar con CMake
cmake -B build -S . -G "Visual Studio 17 2022" -A x64

# 3. Compilar en Release
cmake --build build --config Release

# 4. Desplegar a la carpeta de plugins de OBS
$dll = "build/Release/OBS-MIXER-DAW.dll"
$dest = "$env:APPDATA/obs-studio/plugins/obs-daw-workspace/bin/64bit"
New-Item -ItemType Directory -Path $dest -Force
Copy-Item $dll -Destination "$dest/OBS-MIXER-DAW.dll" -Force

```

#### Deployment
```powershell
# Deploy to OBS Studio user plugins directory
$dll = "build/Release/obs-daw-workspace.dll"
$dest = "$env:APPDATA/obs-studio/plugins/obs-daw-workspace/bin/64bit"
New-Item -ItemType Directory -Path $dest -Force
Copy-Item $dll -Destination "$dest/obs-daw-workspace.dll" -Force
```

---

<a name="español"></a>
## Español

### Descripción General

**`obs-daw-workspace`** es un plugin nativo en C++20 / Qt6 para **OBS Studio** que transforma por completo el mezclador de audio clásico en una **Consola de Mezcla Digital (DAW) de Producción en Vivo**.

Diseñado bajo la filosofía de **mínimos clics (1-Click Workflow)** para resolver la fricción de gestionar audio en vivo, pensado para consolas digitales multicanal (**Midas MR18**, **Behringer XR18 / X32**) y amplificadores digitales por USB MIDI (**Marshall CODE 50 / serie CODE**).

---

### Capturas del Plugin

| Consola Acoplada en Bandeja Inferior | App Marshall CODE 50 Gateway Completa |
|:---:|:---:|
| ![OBS Live DAW Dock](docs/screenshots/01_obs_live_daw_dock.png) | ![Marshall CODE 50 Gateway](docs/screenshots/05_marshall_code_full_gateway.png) |

| Consola de Estudio Completa (Faders 100mm) | Gestor de Plantillas MIDAS MR18 |
|:---:|:---:|
| ![DAW Full Studio Console](docs/screenshots/03_daw_full_studio_console.png) | ![MIDAS Template Manager](docs/screenshots/07_midas_template_manager.png) |

---

### Características Principales

#### 1. Arquitectura de Doble Interfaz Adaptativa
* **Modo Bandeja Inferior (Mezclador Horizontal Compacto):**
  * Se activa automáticamente al estar acoplado abajo en OBS (altura < 280–320px).
  * Tiras horizontales con fader horizontal suave, vúmetro estéreo integrado de respuesta ultra-rápida, lectura digital en dB, mute (`M`), solo (`S`), conmutador de retorno/auriculares (`🎧`) y color de canal.
  * Botón **`[FX: N]`**: despliega un popup flotante con el rack completo de plugins VST sin comer espacio vertical permanente en la pantalla.
  * Barra superior limpia sin botones redundantes de OBS; con selector de dispositivo de monitoreo (Bluetooth / Auriculares / Retorno ASIO) y botón **`[ ⛶ Desacoplar / Pantalla Completa ]`**.
* **Modo Ventana Grande (Consola Full Studio DAW):**
  * Se expande automáticamente al desacoplar el dock o pulsar `F10`.
  * Faders verticales de 100 mm (escala de -60 dB a +6 dB; doble clic restablece a 0.0 dB).
  * Vúmetros estéreo de alta resolución y perillas rotatorias de paneo y ganancia.
  * **Rack de 8 Slots de Inserción VST/FX visibles** con apertura en 1 clic y drag & drop para reordenar o clonar efectos.
  * **Master Bus independiente** a la derecha con fader de 100 mm, vúmetro master y mute.

#### 2. Editor Marshall CODE 50 y Gateway Integrado
* **Dock Oficial en OBS (`obs_marshall_code_dock`):** Disponible en el menú *Paneles* de OBS para acoplar como pestaña o desacoplar en un segundo monitor.
* **Recreación Completa de la App Marshall Gateway:**
  * **Cadena de Rig de 7 Bloques:** `[PRE-FX] -> [PRE-AMP] -> [MOD] -> [DELAY] -> [REVERB] -> [POWER AMP] -> [CABINET]` con conmutadores LED On/Bypass.
  * **Perillas Circulares Gauge 270°:** Con arcos iluminados y lecturas digitales centrales fieles a los amplificadores Marshall.
  * **Pedales PRE-FX:** Compresor, Distorsión, Guv'nor, O.D., Auto Wah y Pitch Shifter con etiquetas de parámetros dinámicas.
  * **14 Modelos de Preamplificador:** JTM45, Bluesbreaker, Plexi 1959, JCM800 2203, JCM2000 DSL, JVM410H, Silver Jubilee, Clean American, Acoustic Sim, etc.
  * **Afinador de Guitarra Integrado:** Con aguja de afinación en cents, nota musical y botón de **MUTE AUDIO (`CC 64`)** para afinar en silencio en vivo.
  * **Escritura Directa SysEx de 75 Bytes:** Guarda presets con nombre personalizado directamente en las ranuras de memoria flash física del amplificador (00 al 99) de forma offline.
* **Base de Datos de 3.202 Patches Comunitarios:**
  * Scrapeada de [marshallcode.tools](https://marshallcode.tools/) e indexada directamente dentro del binario del plugin (709 KB en Qt resources).
  * Búsqueda en tiempo real por Canción, Artista o ID numérico. Botones de filtro rápido (*Casiopea, AC/DC, Jimi Hendrix, Metallica, Pink Floyd, Van Halen, SRV, GNR, Queen, Iron Maiden*).
  * **Botón 1-Clic "⚡ PROBAR":** Envía la secuencia MIDI CC al amplificador por USB Y decodifica los valores en pantalla actualizando todas las perillas y modelos en tiempo real.
* **Controlador USB MIDI WinMM No-Bloqueante:**
  * Auto-reconexión periódica (1500 ms) al conectar el cable USB o encender el amplificador.
  * Diagnóstico de contención de puertos: detecta si Google Chrome o Edge tienen bloqueado el puerto por Web MIDI y avisa con badge amarillo explicativo (`⚠️ Port Busy`).

#### 3. Control Multicanal para MIDAS MR18
* **Cero Modificación de Escenas:** Las plantillas trabajan exclusivamente sobre las fuentes de audio. Jamás crean, duplican ni alteran tu lista de escenas en OBS.
* **Reemplazo Automático de Canales:** Al cambiar de plantilla, limpia los canales previos de la consola DAW para evitar que se acumulen 20+ pistas, dejando únicamente las pistas del template indexadas desde `CH 01`.
* **Selección Múltiple (Shift / Ctrl / Ctrl+A):**
  * `Shift + Clic`: Selección continua por rango de canales.
  * `Ctrl + Clic`: Selección individual discontinua.
  * `Ctrl + A`: Seleccionar todos los canales.
  * Borde con resaltado cian brillante (`#00D4FF`) en todas las pistas seleccionadas.
* **Eliminación por Lotes en 1 Clic:** Presiona la tecla `Supr` / `Delete` o haz clic en `[ ✕ Eliminar Seleccionados (N) ]` para borrar todas las entradas seleccionadas con una única confirmación.
* **Selector de Color Interactivo (`QColorDialog`):** Haz clic en la pastilla de color para asignar cualquier color personalizado. Se guarda en la configuración privada de OBS (`daw_track_color`) y persiste tras reiniciar.
* **Renombrado In-Place:** Doble clic en el nombre de la pista para renombrarla (`obs_source_set_name`).
* **Plantillas de Fábrica para MIDAS MR18:**
  * `MIDAS MR18 - 18 Ch Banda Completa` (18 canales con instrumentos, colores, ruteo y retornos).
  * `MIDAS MR18 - 8 Ch Acústico / Voces`.
  * `MIDAS MR18 + CODE 50 Live Streaming`.
  * Exportar (`.json`) e Importar (`.json`) para transferir setups entre computadoras.

---

### Compilación y Despliegue

```powershell
# 1. Clonar el repositorio
git clone https://github.com/bertolucci1/OBS-MIXER-DAW.git
cd OBS-MIXER-DAW

# 2. Configurar con CMake
cmake -B build -S . -G "Visual Studio 17 2022" -A x64

# 3. Compilar en Release
cmake --build build --config Release

# 4. Desplegar a la carpeta de plugins de OBS
$dll = "build/Release/OBS-MIXER-DAW.dll"
$dest = "$env:APPDATA/obs-studio/plugins/obs-daw-workspace/bin/64bit"
New-Item -ItemType Directory -Path $dest -Force
Copy-Item $dll -Destination "$dest/OBS-MIXER-DAW.dll" -Force
```

---

### Estructura del Proyecto

```
obs-daw-workspace/
├── CMakeLists.txt                # Configuración de compilación CMake (C++20 / Qt6 / libobs)
├── README.md                     # Documentación completa (Español / English)
├── docs/
│   └── screenshots/              # Capturas de pantalla en alta resolución para el repositorio
│       ├── 01_obs_live_daw_dock.png
│       ├── 02_obs_minimal_mixer_tray.png
│       ├── 03_daw_full_studio_console.png
│       ├── 05_marshall_code_full_gateway.png
│       └── 07_midas_template_manager.png
└── src/
    ├── obs-daw-plugin.cpp        # Punto de entrada de libobs y registro de docks
    ├── daw-main-workspace.hpp    # Contenedor principal del DAW y lógica de conmutación
    ├── daw-main-workspace.cpp
    ├── daw-channel-strip.hpp     # Tira de canal vertical de estudio (Fader 100mm, VU meter)
    ├── daw-channel-strip.cpp
    ├── daw-compact-strip.hpp     # Tira de canal horizontal para bandeja inferior
    ├── daw-compact-strip.cpp
    ├── daw-insert-rack.hpp       # Rack de 8 slots de inserción VST con drag & drop
    ├── daw-insert-rack.cpp
    ├── daw-plugin-picker.hpp     # Menú emergente de inserción rápida de VSTs y efectos
    ├── daw-plugin-picker.cpp
    ├── daw-meter-widget.hpp      # Vúmetro LED de alta precisión (Horizontal y Vertical)
    ├── daw-meter-widget.cpp
    ├── daw-fader-math.hpp        # Mapeo logarítmico de faders (-60 dB a +6 dB)
    ├── marshall-code-controller.hpp # Driver WinMM USB MIDI, parser CC y SysEx 75-byte
    ├── marshall-code-controller.cpp
    ├── marshall-code-editor.hpp  # App Marshall Gateway completa (cadena 7 bloques, perillas 270°)
    ├── marshall-code-editor.cpp
    ├── marshall-code-patches.json# Base de datos de 3.202 patches de marshallcode.tools
    ├── presets_gen.inc           # Definición de los 100 presets de fábrica de Marshall CODE
    ├── daw-template-manager.hpp  # Gestor de plantillas MIDAS MR18 (importación/exportación JSON)
    ├── daw-template-manager.cpp
    ├── daw-resources.qrc         # Archivo de recursos de Qt (hoja de estilos QSS y patches)
    └── daw-theme.qss             # Hoja de estilos Dark Studio de alta fidelidad
```

---

### Licencia

Distribuido bajo la licencia **GNU General Public License v2.0 (GPL-2.0)** para máxima compatibilidad con el ecosistema de [OBS Studio](https://github.com/obsproject/obs-studio).
