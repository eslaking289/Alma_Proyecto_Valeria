# Biorreactor Serpentín

Simulador interactivo de fermentación aeróbica y diseño térmico de biorreactor con serpentín helicoidal, empaquetado como aplicación web progresiva (PWA) y ejecutable nativo ligero para **Windows de 64 bits**, sin instalar Node.js ni Electron en el equipo de destino.

![Lenguaje principal](https://img.shields.io/github/languages/top/eslaking289/Alma_Proyecto_Valeria)

---

## Descarga directa de la aplicación

| Formato | Descripción | Descarga directa (GitHub) | Enlace web alternativo |
| --- | --- | --- | --- |
| **Windows 64 bits (`.exe`)** | Ejecutable nativo en C (Win32 + WebView2), ~714 KB, funciona 100 % sin conexión | [Descargar `BiorreactorSerpentin.exe`](./public/BiorreactorSerpentin.exe?raw=true) | [Descargar desde web](https://ais-pre-zzja23x3xptwc7wj4gxulr-286150560857.us-west1.run.app/BiorreactorSerpentin.exe) |
| **Paquete portátil (`.zip`)** | Incluye `BiorreactorSerpentin.exe`, HTML autónomo, `README.md` y guía `LEEME.txt` | [Descargar `BiorreactorSerpentin-Portable.zip`](./public/BiorreactorSerpentin-Portable.zip?raw=true) | [Descargar desde web](https://ais-pre-zzja23x3xptwc7wj4gxulr-286150560857.us-west1.run.app/BiorreactorSerpentin-Portable.zip) |
| **Documento único (`.html`)** | Versión autónoma sin conexión compatible con Windows, macOS y Linux | [Descargar `BiorreactorSerpentin.html`](./public/BiorreactorSerpentin.html?raw=true) | [Descargar desde web](https://ais-pre-zzja23x3xptwc7wj4gxulr-286150560857.us-west1.run.app/BiorreactorSerpentin.html) |
| **Aplicación Web / PWA** | Acceso directo en navegador con soporte de instalación sin conexión | — | [Abrir aplicación web](https://ais-pre-zzja23x3xptwc7wj4gxulr-286150560857.us-west1.run.app) |

---

## Características principales

- **Simulador completo sin conexión (v8.2):** Esquema isométrico, métricas KPI, parámetros avanzados (`Np`, `Cmm` o curva Doran Fig. 8.32, circuitos en paralelo, caudal disponible, estequiometría `CHαOβNδ` y sustrato propio, método de crecimiento `μ·X`, evaporación y ambiente, corrección por curvatura Jeschke/Ito), gráfica interactiva de **Sensibilidad** y tabla de **Verificación** (Problema 9.13 de Doran y casos precargados).
- **Host nativo Windows x64 ligero (`Win32 C + WebView2`):** Compilado con `-O2 -s -mwindows -municode` en ~714 KB frente a ~200 MB de Electron.
- **Recursos incrustados en un solo `.exe`:**
  - HTML completo y `WebView2Loader.dll` (x64) embebidos como `RT_RCDATA`.
  - Ícono multirresolución (`256x256`, `48x48`, `32x32`, `16x16`), manifiesto `PerMonitorV2` (Common Controls v6) y bloque `VERSIONINFO`.
- **Tolerancia a fallos en Windows:**
  - Extrae los recursos en `%LOCALAPPDATA%\BiorreactorSerpentin\` verificando antes el tamaño existente (`GetFileAttributesExW`) para evitar sobrescrituras innecesarias.
  - Barra de título oscura mediante `dwmapi.dll` (`DwmSetWindowAttribute`) y reajuste automático ante `WM_SIZE` y `WM_DPICHANGED`.
  - Respaldo automático hacia `msedge.exe` o `chrome.exe` en modo ventana dedicada (`--app="file:///..."`) o apertura en el navegador predeterminado (`ShellExecuteW`) si WebView2 Runtime no está presente.
- **PWA instalable:** Caché local mediante Service Worker (`vite-plugin-pwa`) e interfaz web enfocada en el simulador (las descargas para escritorio se distribuyen desde este `README.md`).

---

## Compilación cruzada (Linux -> Windows `.exe`)

### Requisitos del sistema (Debian / Ubuntu)

```bash
sudo apt-get update
sudo apt-get install -y gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 icoutils imagemagick librsvg2-bin zip unzip curl python3
```

### Generar el ejecutable y los artefactos portátiles

```bash
bash native/build.sh
```

El script automatizado realiza los siguientes pasos:
1. Descarga `WebView2.h` y `WebView2Loader.dll` (x64) del paquete oficial `Microsoft.Web.WebView2` de NuGet y crea el puente `native/EventToken.h` para compatibilidad con sistemas de archivos sensibles a mayúsculas en Linux.
2. Genera el ícono multirresolución `native/app.ico` e íconos PNG para la PWA a partir de `public/icon.svg`.
3. Prepara la versión HTML 100 % sin conexión eliminando referencias a fuentes externas.
4. Compila `native/resource.rc` con `x86_64-w64-mingw32-windres` y enlaza `native/main.c` con `x86_64-w64-mingw32-gcc-win32` generando `public/BiorreactorSerpentin.exe`.
5. Empaqueta `public/BiorreactorSerpentin-Portable.zip` con el `.exe`, el `.html`, `README.md` y `LEEME.txt`.

---

## Desarrollo web y pruebas

```bash
# Instalar dependencias
npm install

# Iniciar servidor de desarrollo (puerto 3000)
npm run dev

# Verificar tipos y compilar versión de producción
npm run lint
npm run build
```

---

## Estructura del proyecto

```text
.
├── README.md                              # Documentación para GitHub y enlaces directos de descarga
├── native/
│   ├── build.sh                           # Script reproducible de compilación cruzada a Windows x64
│   ├── main.c                             # Host nativo Win32 C + WebView2 con fallback automático
│   ├── resource.rc / resource.h           # Incrustación de HTML, WebView2Loader.dll, ícono y versión
│   ├── app.manifest                       # Manifiesto Windows 10/11 + DPI PerMonitorV2
│   └── EventToken.h                       # Puente de cabecera para compilación cruzada en Linux
├── public/
│   ├── BiorreactorSerpentin.exe           # Ejecutable nativo Windows x64
│   ├── BiorreactorSerpentin-Portable.zip  # Paquete portátil completo
│   ├── BiorreactorSerpentin.html          # Simulador autónomo en un solo archivo HTML
│   └── icon.svg / pwa-*.png               # Íconos vectoriales y PWA
└── src/
    ├── App.tsx                            # Cabecera de navegación y visor del simulador
    └── hooks/usePWAInstall.ts             # Gestión del evento beforeinstallprompt y modo standalone
```

## Firma digital y SmartScreen

El ejecutable actual no está firmado. El flujo manual `.github/workflows/sign-windows.yml` firma el binario y lo publica en `audit/cleanup-improvements` cuando GitHub Actions tiene los secretos `WINDOWS_SIGNING_CERTIFICATE_BASE64` (un PFX codificado en Base64) y `WINDOWS_SIGNING_CERTIFICATE_PASSWORD`. Se necesita un certificado de firma emitido por una autoridad de confianza; uno autofirmado no elimina la advertencia. SmartScreen podría seguir mostrando avisos mientras el editor y el archivo reúnen reputación.

## Aviso de Microsoft Defender SmartScreen

El ejecutable distribuido no está firmado. En la primera descarga, Windows puede mostrar «Windows protegió su PC». Si descargaste el archivo desde este repositorio y verificaste que sea el EXE esperado, selecciona **Más información → Ejecutar de todas formas**. Esta decisión se aplica a ese archivo en esa computadora; no desactives SmartScreen globalmente. En equipos administrados, la política de la organización puede impedir continuar. [Más información sobre la reputación de SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation).

## Licencia y contacto

- Licencia: [COMPLETAR].
- Autor o contacto: [COMPLETAR].
