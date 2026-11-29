# Biorreactor Serpentín

Aplicación web y PWA para simular un biorreactor con serpentín helicoidal. Incluye HTML autónomo y host nativo para Windows x64.

## Descargas

- [Ejecutable Windows x64](./public/BiorreactorSerpentin.exe?raw=true)
- [Paquete portátil](./public/BiorreactorSerpentin-Portable.zip?raw=true)
- [HTML autónomo](./public/BiorreactorSerpentin.html?raw=true)

El host requiere Windows x64 y WebView2 Runtime. El ejecutable no está firmado; SmartScreen puede mostrar una advertencia. Si descargaste el archivo de este repositorio, selecciona **Más información → Ejecutar de todas formas**. En equipos administrados esta opción puede estar bloqueada.

## Abrir sin EXE

Requiere Python 3.7 o posterior. Desde la carpeta del proyecto ejecuta:

```bash
python run.py
```

Se abrirá la aplicación en el navegador. Deja la ventana de terminal abierta y pulsa Ctrl+C para cerrarla. El lanzador usa la biblioteca estándar de Python y sirve la interfaz y los cálculos web existentes.

## Desarrollo

Requisitos: Node.js y npm.

```bash
npm install
npm run dev
npm run lint
npm run build
```

## Compilar para Windows

En Debian/Ubuntu se requieren MinGW-w64, binutils, icoutils, ImageMagick, zip, unzip, curl y Python 3. El script descarga el SDK WebView2 de NuGet.

```bash
bash native/build.sh
```

## Estructura

- `src/`: interfaz React/TypeScript.
- `native/`: host Win32/WebView2 y script de compilación.
- `public/`: HTML, iconos y archivos descargables.

Licencia y contacto: no especificados.
