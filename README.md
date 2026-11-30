<div align="center">
  <img src="app_icon.ico" alt="P-Sight Logo" width="110" />
  <h1>P-Sight</h1>
  <p><strong>Overlay de mira personalizada, ultraliviano y portable para Windows.</strong></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Windows%2010%2F11%20(64--bit)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
    <img src="https://img.shields.io/badge/Language-C%2B%2B%20(Win32%20%2B%20GDI%2B)-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++" />
    <img src="https://img.shields.io/badge/Version-1.1-2EA043?style=for-the-badge" alt="Version 1.1" />
    <img src="https://img.shields.io/badge/License-MIT-F59E0B?style=for-the-badge" alt="MIT License" />
  </p>
</div>

---

## ✨ Características

- **Ultraliviano y portable:** Un único archivo `.exe` compilado de forma estática, sin dependencias externas, instaladores ni impacto en FPS (0% de uso de CPU en reposo).
- **Perfiles dinámicos (hasta 5):** Creá, eliminá y renombrá tus perfiles directamente desde la interfaz (máximo 12 caracteres) para alternar rápido entre distintos juegos.
- **Códigos compartibles (`PS1-...`):** Copiá y pegá configuraciones de mira al portapapeles con un clic para compartirlas con tus amigos sin pisar el nombre de tu perfil.
- **Vista previa 1:1 en vivo:** Previsualizá cada ajuste dentro del menú alternando entre fondo oscuro y claro sutil para comprobar el contraste. Mientras el menú está abierto, el overlay en pantalla se oculta y aparece automáticamente al minimizar (`F7`).
- **Renderizado nítido (GDI+):** Transparencia real por píxel (`UpdateLayeredWindow`) con antialiasing para círculos suaves a cualquier escala.
- **Personalización completa:**
  - **Dimensiones:** Separación (`0–25 px`), Largo (`0–30 px`), Grosor (`1–6 px`) y Grosor de contorno (`0.1–2.0 px`).
  - **Elementos independientes:** Activá o desactivá **Patitas**, **Círculo** (sincronizado con el extremo de las patitas) y **Punto central** de forma independiente.
  - **Contornos separables:** Borde negro independiente para patitas/círculo y punto central.
- **Selector de color avanzado:** Paleta HSV desplegable + código `#HEX` sincronizado en tiempo real.
- **Interfaz adaptable y persistente:** Alterná entre **Modo Oscuro** y **Modo Claro** (incluyendo la barra de título en Windows 11). Todos tus perfiles y preferencias se guardan automáticamente en el Registro de Windows (`HKCU\Software\P-Sight`).

---

## ⌨️ Atajos de teclado

Los atajos funcionan de forma global, incluso dentro de juegos en modo *Ventana sin bordes (Borderless)*:

| Tecla | Acción |
| :---: | :--- |
| **`F7`** | Alternar entre el menú de edición y la mira en pantalla |
| **`F8`** | Mostrar / Ocultar la mira en pantalla |
| **`F9`** | Cerrar **P-Sight** por completo |

---

## 📥 Descarga y uso

1. Entrá a la sección de [**Releases**](../../releases) a la derecha del repositorio.
2. Descargá **`P-Sight.exe`** de la última versión.
3. Ejecutalo directamente (no requiere instalación).

> **Uso en juegos:** Para que el overlay se dibuje sobre tus juegos sin inyectar código ni interferir con sistemas anti-cheat, configurá el juego en modo **Pantalla completa en ventana / Sin bordes (Borderless Windowed)**.

> **Aviso de Windows SmartScreen:** Al descargar ejecutables nuevos desde GitHub sin firma comercial, Windows puede mostrar el aviso *"Windows protegió tu PC"*. Hacé clic en **Más información** → **Ejecutar de todas formas** (o tildá **Desbloquear** en *Propiedades* del archivo). Todo el código fuente es abierto y auditable en este repositorio.

---

## 🔐 Seguridad y Firma de Código

**P-Sight** es un overlay visual puro construido exclusivamente con APIs nativas de Windows (`Win32` + `GDI+`): no lee ni modifica memoria de otros procesos, no inyecta DLLs ni intercepta entradas de teclado o mouse.

*Free code signing provided by [SignPath.io](https://signpath.io/), using a certificate by [SignPath Foundation](https://signpath.org/).*

---

## 🛠️ Compilar desde el código fuente

Requiere **MinGW-w64 / WinLibs (`g++` y `windres`)** en Windows:

```powershell
# 1. Compilar el recurso del ícono
windres resource.rc -O coff -o resource.res

# 2. Compilar el ejecutable portable
g++ crosshair.cpp resource.res -o P-Sight.exe -lgdi32 -lgdiplus -ldwmapi -ladvapi32 -mwindows -static
