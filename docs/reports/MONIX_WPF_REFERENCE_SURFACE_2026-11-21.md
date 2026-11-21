# Monix — restauración de referencia visual WPF

**Fecha:** 2026-11-21
**Ámbito:** superficie visual WPF, recursos de referencia y comportamiento de la ventana.

## Resultado

La aplicación WPF presenta ahora la imagen maestra de referencia como superficie visual, evitando reinterpretar su tipografía, paneles, curvas, rejillas, colores, scanlines, bordes y distribución mediante controles aproximados.

La referencia se incorpora al árbol de fuentes con hash idéntico al archivo maestro de revisión. Se generó además un catálogo de 22 recortes PNG y un manifiesto con coordenadas, dimensiones y hashes individuales.

## Cambios

- `MainWindow.xaml`: sustituye el diseño que no correspondía a la referencia por una superficie WPF de imagen completa, con escalado uniforme y vecinos más próximos.
- `MainWindow.xaml`: añade una zona de arrastre transparente y tres objetivos de interacción invisibles para minimizar, maximizar/restaurar y cerrar. La ventana no añade marco redimensionable, para no reducir el área de imagen.
- `MainWindow.xaml.cs`: calcula el tamaño lógico con `GetDpiForWindow`, después de la colocación inicial, y vuelve a ajustarlo al recibir `WM_DPICHANGED`.
- `Monix.Desktop.csproj`: incorpora la imagen original y los recursos PNG extraídos como recursos WPF.
- `Assets/Reference/Monix-CRT-Reference.png`: copia versionada de la imagen original.
- `Assets/Extracted/Reference/`: 22 recortes literales y `asset-manifest.json`.
- `tools/extract-monix-reference-assets.ps1`: extracción reproducible con validación de límites y SHA-256.
- `docs/visual/MONIX_REFERENCE_ASSET_CATALOG.md`: procedencia, coordenadas, procedimiento y límites de uso.

## Verificación

| Comprobación | Resultado |
|---|---|
| SHA-256 fuente vs. copia | Idéntico: `E0BB8037AA461D160035062A915BACC375724FC2F841E25EEF456A20E82A97E9` |
| Extracción reproducible | 22 PNG generados |
| Integridad de recortes | 22/22 dimensiones y SHA-256 correctos |
| WPF Release x64 (.NET SDK 10.0.404) | Compilación y publicación correctas |
| Advertencias/errores del build final | 0 / 0 |
| Inicio del ejecutable autocontenido | Correcto |
| Captura WPF vs. imagen maestra (comparación RGB, 1536 × 1024) | **0 diferencias / 1.572.864 píxeles** |
| Controles invisibles (UI Automation) | Maximizar, restaurar, minimizar y cerrar: PASS |
| Ventana normal en el monitor de prueba (96 DPI) | 1536 × 1024 px |
| `git diff --check` | PASS |

El tamaño lógico se calcula a partir del DPI de la propia ventana, no del DPI global del sistema. Se añade un hook para volver a aplicar el tamaño físico de referencia tras `WM_DPICHANGED`. La comparación pixel a pixel se ejecutó en el monitor de 96 DPI disponible en esta prueba; la rama de cambio a otros DPI está implementada, pero no se pudo validar en un monitor con escala distinta.

## Alcance pendiente

Esta fase no implementa todavía el contenido dinámico de los paneles. CPU, memoria, GPU, red, eventos, procesos y registros son píxeles de la imagen de referencia, no datos vivos ni lecturas del equipo. Los recortes tampoco son 22 controles listos para superponerse: algunos son regiones compuestas y otros se solapan de forma deliberada.

La siguiente implementación debe convertir paneles individualmente en controles WPF con datos reales, contrastando cada cambio contra la referencia y conservando los recursos originales. No se debe declarar equivalencia funcional ni fidelidad pixel-perfect de una reconstrucción dinámica hasta realizar esa comparación.

## Incidencias de validación observadas

- Una ejecución de publicación encontró un bloqueo temporal de `runtime/build/wpf/Monix.dll` por un proceso Monix abierto. Se cerró el proceso de la aplicación y la publicación final terminó correctamente sin advertencias.
- Una primera comprobación de dimensiones del manifiesto se ejecutó sin cargar `System.Drawing` y produjo errores de verificación; se repitió cargando el ensamblado correctamente. Resultado válido: 22/22.
- No se ejecutó la suite completa de QA del núcleo nativo: este cambio afecta a la superficie de la aplicación WPF y se verificó mediante compilación, arranque, captura y automatización de la ventana.
