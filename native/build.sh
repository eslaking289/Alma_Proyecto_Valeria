#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
NATIVE_DIR="$ROOT_DIR/native"
PUBLIC_DIR="$ROOT_DIR/public"
SOURCE_HTML="$PUBLIC_DIR/assets/aistudio/Biorreactor_v8_2_Bento_ea2de3ff.html"
ICON_SVG="$PUBLIC_DIR/icon.svg"
APP_NAME="BiorreactorSerpentin"

echo "==> [1/6] Verificando herramientas de compilación cruzada..."
for tool in x86_64-w64-mingw32-gcc-win32 x86_64-w64-mingw32-windres x86_64-w64-mingw32-objdump icotool convert zip unzip curl python3; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Error: falta la herramienta requerida '$tool'." >&2
    exit 1
  fi
done

mkdir -p "$NATIVE_DIR/build" "$NATIVE_DIR/webview2" "$PUBLIC_DIR"

echo "==> [2/6] Verificando WebView2 SDK oficial (NuGet Microsoft.Web.WebView2)..."
if [[ ! -f "$NATIVE_DIR/WebView2.h" || ! -f "$NATIVE_DIR/WebView2Loader.dll" ]]; then
  NUPKG="$NATIVE_DIR/webview2/Microsoft.Web.WebView2.nupkg"
  curl -fsSL -o "$NUPKG" "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2"
  unzip -q -o "$NUPKG" "build/native/include/WebView2.h" "build/native/x64/WebView2Loader.dll" -d "$NATIVE_DIR/webview2"
  cp "$NATIVE_DIR/webview2/build/native/include/WebView2.h" "$NATIVE_DIR/WebView2.h"
  cp "$NATIVE_DIR/webview2/build/native/x64/WebView2Loader.dll" "$NATIVE_DIR/WebView2Loader.dll"
fi

if [[ ! -f "$NATIVE_DIR/EventToken.h" ]]; then
  cat > "$NATIVE_DIR/EventToken.h" << 'EOF'
#ifndef EVENTTOKEN_BRIDGE_H
#define EVENTTOKEN_BRIDGE_H
#include <eventtoken.h>
#endif
EOF
fi

echo "==> [3/6] Generando íconos multirresolución (.ico y PWA PNG)..."
for size in 256 48 32 16; do
  convert -background none -density 384 "$ICON_SVG" -resize "${size}x${size}" "$NATIVE_DIR/build/icon_${size}.png"
done
icotool -c -o "$NATIVE_DIR/app.ico" \
  "$NATIVE_DIR/build/icon_256.png" \
  "$NATIVE_DIR/build/icon_48.png" \
  "$NATIVE_DIR/build/icon_32.png" \
  "$NATIVE_DIR/build/icon_16.png"

cp "$NATIVE_DIR/app.ico" "$PUBLIC_DIR/favicon.ico"
convert -background none -density 384 "$ICON_SVG" -resize 192x192 "$PUBLIC_DIR/pwa-192x192.png"
convert -background none -density 384 "$ICON_SVG" -resize 512x512 "$PUBLIC_DIR/pwa-512x512.png"
convert -background "#121214" -density 384 "$ICON_SVG" -resize 384x384 -gravity center -extent 512x512 "$PUBLIC_DIR/pwa-maskable-512x512.png"
convert -background "#121214" -density 384 "$ICON_SVG" -resize 180x180 "$PUBLIC_DIR/apple-touch-icon.png"

echo "==> [4/6] Preparando HTML autónomo sin conexión..."
python3 - "$SOURCE_HTML" "$NATIVE_DIR/app.html" "$PUBLIC_DIR/${APP_NAME}.html" << 'PYEOF'
import re, sys

src_path, native_html_path, public_html_path = sys.argv[1], sys.argv[2], sys.argv[3]
with open(src_path, "r", encoding="utf-8") as f:
    html = f.read()

# Eliminar enlaces externos de fuentes para garantizar operación 100% sin conexión
offline_html = re.sub(
    r'<link[^>]+href="https://fonts\.(?:googleapis|gstatic)\.com[^"]*"[^>]*>',
    "",
    html,
    flags=re.IGNORECASE,
)
offline_html = re.sub(
    r'<link[^>]+rel="preconnect"[^>]*>',
    "",
    offline_html,
    flags=re.IGNORECASE,
)

# Integrar los nuevos paneles de Sensibilidad y Verificación en la cuadrícula Bento
bento_extra_css = (
    '.panel[hidden][data-tab="sens"],.panel[hidden][data-tab="ver"]{display:block!important}'
    '.vrow{display:flex;flex-wrap:wrap;gap:8px;align-items:center;margin:8px 0 12px;font-size:12.5px}'
    '.vrow select{flex:1 1 220px;min-width:0}'
    '.vrow input{width:78px;background:var(--anatomy-card);color:var(--anatomy-strong);border:1px solid var(--anatomy-lo);border-radius:4px;padding:6px 8px;min-height:36px;font:inherit;font-variant-numeric:tabular-nums}'
    '.vt{width:100%;border-collapse:collapse;margin:8px 0 12px;font-size:12.5px;font-variant-numeric:tabular-nums}'
    '.vt th,.vt td{padding:7px 8px;border-bottom:1px solid var(--anatomy-faint);text-align:left}'
    '.vt th{color:var(--anatomy-muted);font-size:11px;text-transform:uppercase;letter-spacing:.06em;font-weight:600}'
    '.vt td:not(:first-child),.vt th:not(:first-child){text-align:right}'
    '#sens h4,#ver h4{margin:0 0 6px;font-size:12px;text-transform:uppercase;letter-spacing:.08em;color:var(--anatomy-muted);font-weight:600}'
    '@media(min-width:980px){'
    '.app{grid-template-areas:"top top stage stage" "k1 k2 stage stage" "k3 k4 stage stage" "k5 k6 stage stage" "sys sys sys sys" "par par calc calc" "sens sens ver ver"}'
    '.panel[data-tab="sens"]{grid-area:sens}.panel[data-tab="ver"]{grid-area:ver}}'
)
offline_html = offline_html.replace("</style></head>", f"{bento_extra_css}</style></head>", 1)

# Inicializar los paneles Sensibilidad y Verificación en el modo Bento y mantener la gráfica sincronizada
bento_init_hook = (
    "document.querySelector('.tab[data-tab=\"sens\"]')?.click();"
    "document.querySelector('.tab[data-tab=\"ver\"]')?.click();"
    "document.querySelector('.tab[data-tab=\"par\"]')?.click();"
    "window.addEventListener('biorreactor:cambio',()=>{const s=document.querySelector('#sMin');if(s)s.dispatchEvent(new Event('input'));});"
)
offline_html = offline_html.replace(
    "document.querySelector('.tab[data-tab=\"par\"]')?.click();",
    bento_init_hook,
    1,
)

for out_path in (native_html_path, public_html_path):
    with open(out_path, "w", encoding="utf-8") as f:
        f.write(offline_html)
PYEOF

echo "==> [5/6] Compilando recursos y binario nativo x64 ($APP_NAME.exe)..."
x86_64-w64-mingw32-windres \
  --preprocessor=x86_64-w64-mingw32-gcc-win32 \
  --preprocessor-arg=-E \
  --preprocessor-arg=-xc \
  --preprocessor-arg=-DRC_INVOKED \
  -I "$NATIVE_DIR" \
  -i "$NATIVE_DIR/resource.rc" \
  -O coff \
  -o "$NATIVE_DIR/build/resource.o"

x86_64-w64-mingw32-gcc-win32 \
  -O2 -s -Wall -Wextra \
  -mwindows -municode \
  -I "$NATIVE_DIR" \
  "$NATIVE_DIR/main.c" \
  "$NATIVE_DIR/build/resource.o" \
  -o "$PUBLIC_DIR/${APP_NAME}.exe" \
  -lole32 -luuid -lshell32 -lshlwapi -lgdi32 -luser32 -lkernel32

echo "==> [6/6] Empaquetando archivo portátil (.zip)..."
STAGE_ZIP_DIR="$NATIVE_DIR/build/portable"
rm -rf "$STAGE_ZIP_DIR"
mkdir -p "$STAGE_ZIP_DIR"
cp "$PUBLIC_DIR/${APP_NAME}.exe" "$STAGE_ZIP_DIR/${APP_NAME}.exe"
cp "$PUBLIC_DIR/${APP_NAME}.html" "$STAGE_ZIP_DIR/${APP_NAME}.html"
if [[ -f "$ROOT_DIR/README.md" ]]; then
  cp "$ROOT_DIR/README.md" "$STAGE_ZIP_DIR/README.md"
fi
cat > "$STAGE_ZIP_DIR/LEEME.txt" << 'EOF'
Biorreactor con serpentín helicoidal — Edición portátil sin conexión
===================================================================

1. Ejecuta BiorreactorSerpentin.exe en Windows 10 o Windows 11 (64 bits).
   - No requiere instalación ni Node.js ni Electron.
   - Si WebView2 Runtime está disponible (integrado en Windows 10/11), se abre en ventana nativa.
   - Si WebView2 no está disponible, utiliza automáticamente Microsoft Edge o Google Chrome
     en modo ventana dedicada, o abre BiorreactorSerpentin.html en el navegador predeterminado.

2. También puedes abrir BiorreactorSerpentin.html directamente en cualquier navegador moderno
   en Windows, macOS o Linux sin conexión a internet.
EOF

rm -f "$PUBLIC_DIR/${APP_NAME}-Portable.zip"
(
  cd "$STAGE_ZIP_DIR"
  FILES=("${APP_NAME}.exe" "${APP_NAME}.html" "LEEME.txt")
  if [[ -f "README.md" ]]; then
    FILES+=("README.md")
  fi
  zip -q -9 "$PUBLIC_DIR/${APP_NAME}-Portable.zip" "${FILES[@]}"
)

echo "==> Compilación completada:"
ls -lh "$PUBLIC_DIR/${APP_NAME}.exe" "$PUBLIC_DIR/${APP_NAME}-Portable.zip" "$PUBLIC_DIR/${APP_NAME}.html"
