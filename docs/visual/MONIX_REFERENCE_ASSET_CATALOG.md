# Monix — referencia visual y catálogo de extracción

## Fuente maestra

- Archivo incluido en el proyecto: `src/windows/desktop/Monix.Desktop/Assets/Reference/Monix-CRT-Reference.png`
- Resolución de origen: **1536 × 1024 px**.
- Procedencia dentro del repositorio: `runtime/build/reference-review/reference-original-1536.png`.
- SHA-256 de la fuente y de la copia versionada: `E0BB8037AA461D160035062A915BACC375724FC2F841E25EEF456A20E82A97E9`.

La copia versionada tiene el mismo SHA-256 que el archivo fuente. No se ha redibujado, reinterpretado ni generado una variante de la imagen.

## Extracción reproducible

Ejecutar desde la raíz del repositorio:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\extract-monix-reference-assets.ps1
```

El extractor utiliza `System.Drawing.Bitmap.Clone(Rectangle, PixelFormat)` y guarda cada región como PNG. No aplica reescalado, recoloración, eliminación de fondo, clave de transparencia ni generación de contenido.

Destino:

`src/windows/desktop/Monix.Desktop/Assets/Extracted/Reference/`

El archivo `asset-manifest.json` conserva para cada región:
- Nombre del recurso.
- Archivo fuente.
- Coordenadas de origen `x/y`.
- Anchura y altura originales.
- SHA-256 del PNG extraído.
- Método de extracción.

## Regiones extraídas

Las coordenadas se expresan en píxeles de la imagen maestra, con origen en la esquina superior izquierda.

| Recurso | x | y | Anchura | Altura |
|---|---:|---:|---:|---:|
| 00-title-strip | 28 | 24 | 1480 | 52 |
| 01-left-navigation | 31 | 82 | 246 | 298 |
| 02-left-core-status | 31 | 390 | 207 | 181 |
| 03-left-system-info | 31 | 578 | 207 | 183 |
| 04-overview-metric-cards | 277 | 82 | 789 | 225 |
| 05-performance-graph | 277 | 309 | 789 | 229 |
| 06-top-processes | 277 | 540 | 531 | 216 |
| 07-gpu-frame-time | 810 | 540 | 257 | 131 |
| 08-memory-usage | 810 | 672 | 257 | 84 |
| 09-event-stream | 1069 | 81 | 429 | 343 |
| 10-system-status | 1069 | 426 | 429 | 176 |
| 11-disk-usage | 1069 | 604 | 429 | 153 |
| 12-log-console | 277 | 759 | 1221 | 178 |
| 13-status-footer | 30 | 941 | 1476 | 63 |
| 14-monix-pixel-mark | 72 | 814 | 140 | 111 |
| 15-selected-navigation-row | 58 | 134 | 205 | 31 |
| 16-cpu-metric-card | 294 | 130 | 175 | 163 |
| 17-memory-metric-card | 478 | 130 | 199 | 163 |
| 18-gpu-metric-card | 678 | 130 | 181 | 163 |
| 19-network-metric-card | 863 | 130 | 181 | 163 |
| 20-performance-plot-area | 337 | 355 | 535 | 149 |
| 21-gpu-frame-time-plot | 848 | 613 | 204 | 47 |

**Importante:** son recortes literales de regiones de la fuente. Algunos se solapan deliberadamente (por ejemplo, el bloque general de métricas y cada tarjeta individual). No deben componerse todos unos encima de otros. Se mantienen como referencias y recursos reutilizables.

## Estado de la interfaz WPF

La ventana WPF presenta ahora la imagen maestra original como superficie visual. Esto evita sustituir elementos visibles por iconos, fuentes, gráficas, bordes o efectos aproximados.

- La imagen se muestra completa, con proporción 3:2.
- Se usa `BitmapScalingMode=NearestNeighbor`.
- El tamaño lógico inicial se calcula con `GetDpiForWindow` después de la colocación inicial, y se vuelve a ajustar al recibir `WM_DPICHANGED`, para conservar el tamaño físico de referencia.
- La barra superior tiene una zona de arrastre transparente.
- Los botones invisibles de minimizar, maximizar y cerrar se superponen a los símbolos existentes; no dibujan símbolos nuevos ni cubren el arte con efectos de estado.

## Validación ejecutada

- Extracción repetida: **22 PNG generados**.
- Manifiesto: **22/22 recursos** con dimensiones y SHA-256 comprobados.
- Copia de la imagen maestra: SHA-256 idéntico al original.
- Publicación WPF Release x64 con .NET SDK 10.0.404: correcta.
- Arranque del ejecutable autocontenido: correcto.
- Captura WPF comparada contra la fuente maestra: **0 diferencias RGB en 1.572.864 píxeles**.
- UI Automation: minimizar, maximizar, restaurar y cerrar: PASS.
- Captura de ventana: composición completa visible, sin el recorte que aparecía en la implementación anterior.
- Automatización UI: el botón invisible `Close Monix` cierra la ventana correctamente.

## Alcance y siguiente fase

Esta fase garantiza la fidelidad de la superficie visual de referencia y deja una biblioteca de 22 recortes con procedencia verificable. **Todavía no convierte cada panel de la imagen en controles WPF dinámicos.** Los valores, las listas, las gráficas y los registros que aparecen en la imagen siguen siendo parte de la referencia estática; no son lecturas actuales del equipo.

La siguiente fase debe sustituir regiones de forma individual por controles WPF enlazados a datos reales, conservando los recursos originales allí donde sea posible. Los recortes son referencias verificables; algunos contienen texto, fondos, líneas y efectos mezclados, por lo que no se deben tratar como iconos aislados.

Para glifos o iconos que no puedan separarse sin alterar sus píxeles, no se debe inventar un sustituto ni eliminar el fondo a ciegas: se documentará la limitación y se conservará el recorte original hasta disponer de una extracción verificable.
