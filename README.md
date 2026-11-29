<div align="center">
  <img src="app_icon.ico" alt="P-Sight Logo" width="110" />
  <h1>P-Sight</h1>
  <p><strong>Overlay de mira personalizada, liviano y portable para Windows.</strong></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Windows%2010%2F11%20(64--bit)-0078D6?style=for-the-badge&logo=windows&logoColor=white" alt="Windows" />
    <img src="https://img.shields.io/badge/Language-C%2B%2B%20(Win32%20%2B%20GDI%2B)-00599C?style=for-the-badge&logo=cplusplus&logoColor=white" alt="C++" />
    <img src="https://img.shields.io/badge/Version-1.0-2EA043?style=for-the-badge" alt="Version 1.0" />
  </p>
</div>

---

## ✨ Características

- **Ultraliviano y portable:** Un único archivo `.exe` compilado de forma estática, sin dependencias ni instaladores.
- **Renderizado nítido (GDI+):** Transparencia real por píxel (`UpdateLayeredWindow`) con antialiasing para círculos suaves a cualquier escala.
- **Personalización completa en tiempo real:**
  - **Dimensiones:** Separación, Largo, Grosor y Grosor de contorno (`0.1` a `2.0 px`).
  - **Elementos independientes:** Activá o desactivá **Patitas**, **Círculo** (sincronizado con el extremo de las patitas) y **Punto central** como prefieras.
  - **Contorno negro independiente:** Bordes separables para patitas/círculo y punto central (con prioridad de dibujado para el punto).
- **Selector de color avanzado:** Paleta HSV desplegable + código `#HEX` sincronizado en vivo.
- **Interfaz adaptable:** Alterná entre **Modo Oscuro** y **Modo Claro** (incluyendo la barra de título en Windows 11).
- **Guardado automático:** Tus ajustes y tema preferido se guardan automáticamente en el Registro de Windows.

---

## ⌨️ Atajos de teclado

Los atajos funcionan de forma global, incluso dentro de juegos en modo *Ventana sin bordes (Borderless)*:

| Tecla | Acción |
| :---: | :--- |
| **`F7`** | Mostrar / Ocultar el menú de configuración |
| **`F8`** | Mostrar / Ocultar la mira en pantalla |
| **`F9`** | Cerrar **P-Sight** por completo |

---

## 📥 Descarga y uso

1. Andá a la sección de [**Releases**](../../releases) a la derecha del repositorio.
2. Descargá **`P-Sight.exe`** de la última versión.
3. Ejecutalo directamente (no requiere instalación).

> **Nota:** Para que el overlay se vea sobre tus juegos, asegurate de tener el juego en modo **Pantalla completa en ventana / Sin bordes (Borderless Windowed)**.

---

## 🛠️ Compilar desde el código fuente

Requiere **MinGW-w64 / WinLibs (`g++` y `windres`)** en Windows:

```powershell
# 1. Compilar el recurso del ícono
windres resource.rc -O coff -o resource.res

# 2. Compilar el ejecutable portable
g++ crosshair.cpp resource.res -o P-Sight.exe -lgdi32 -lgdiplus -ldwmapi -ladvapi32 -mwindows -static