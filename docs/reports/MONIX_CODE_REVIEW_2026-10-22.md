# Monix — Revisión estática del código

**Fecha:** 2026-10-22

> **Estado de remediación:** este informe conserva los hallazgos originales como registro de la revisión. Desde esa revisión se corrigieron los defectos de autenticación local, transporte/validación del actualizador (excepto la firma del paquete), EventBus nativo, parsers numéricos indicados, serialización de eventos, pipeline, Universal, filesystem, plataforma Windows, ciclo de vida Vulkan, telemetría/logging, carga de rutas Unicode, scripts de publicación/instalación y las pruebas de regresión asociadas. La lista no implica que todos los hallazgos de este informe estén resueltos; los pendientes y límites de validación conocidos se detallan debajo.

El serializador de ajustes también se separó en `SettingPresentation.cpp`, `SettingWriter.cpp` y `SettingReader.cpp`; la carga ahora indexa las definiciones por clave de configuración en vez de recorrer el registro en cada lectura. Esta reorganización y optimización localizada aún requieren una compilación nativa de Windows; el informe y su ledger mantienen las rutas y observaciones originales como evidencia histórica.

`UltraPipeline` separa ahora el mutex de serialización de eventos del mutex de estado/métricas. Los validadores, filtros y stores se ejecutan sin bloquear lecturas de métricas ni estado; se conserva el procesamiento serial de eventos. Se añadió una prueba de contención para este contrato; esto es una optimización localizada, no una medición de rendimiento global.

En la primera tanda de 100 archivos propios se ejecutó `cppcheck` con reglas de rendimiento; se usaron además reglas de estilo como cribado de candidatos. Se hicieron cambios concretos en 17 archivos: se quitaron copias de cadenas de solo lectura, se reservó capacidad para el escape CSV, se evitó una copia adicional de `Snapshot`, se eliminaron una asignación redundante y una comprobación de rango ya garantizada, y se hicieron estáticos varios helpers que no usan estado de instancia. No se alteraron los demás archivos solo para aumentar el contador: varias alertas eran falsos positivos por análisis aislado de headers, y el parámetro `HttpBridge::Config` es demasiado pequeño para beneficiarse de pasar por referencia. La comprobación completa con MSVC sigue pendiente.

### Validación posterior a las correcciones

- Suites ejecutadas: Universal (**32 aprobadas**), eventos core (**51 aprobadas**), filesystem (**40 aprobadas**) y fases 45–49 (**89 aprobadas**). Las pruebas de filesystem incluyen las detecciones por polling y pasan al configurar explícitamente la política para observar el directorio temporal de test.
- Compilaron unidades enfocadas de Universal, UltraPipeline, deduplicador y hasher; también se compiló `FilesystemTests.cpp`. `publish.ps1` pasó el análisis sintáctico y `LoginOverlay.cpp` compiló sin diagnósticos en la comprobación enfocada.
- `git diff --check` pasó. No se ejecutó un build integral de Monix en Windows en este entorno.
- **Ajustes visuales posteriores:** se retiraron datos de ejemplo que se presentaban como métricas, procesos, flujos de red, alertas, logs, estados de shader o análisis reales; los paneles muestran estados vacíos hasta recibir datos. Modern usa tipografía proporcional y superficies redondeadas, y Win98 conserva sus controles clásicos con tipografía de interfaz proporcional. Estos cambios aún no se validan mediante build nativo ni captura de pantalla en runtime.
- **Pendiente:** autenticar criptográficamente el paquete de actualización requiere definir y aprovisionar una clave pública confiable e integrar la firma en el proceso de publicación; HTTPS por sí solo no lo sustituye.
- **Pendiente:** los proveedores Linux siguen siendo stubs y SCRAM/SettingsInput conservan observaciones funcionales o visuales que requieren implementación o validación de producto. También quedan observaciones del informe no cubiertas por las suites enfocadas. No se afirma que la revisión completa esté remediada.

**Alcance solicitado:** código propio y pruebas; excluye `Monix/Monix/third_party/`, `Monix/Monix/Shaders/`, artefactos de `build/`, el vendorizado `Monix/Monix/src/native/vulkan-headers/`, las cabeceras BSD externas `Monix/Monix/login/loginclass.h` y `login_cap.h`, y las cabeceras Khronos externas/generadas `Monix/Monix/src/native/GL/glext.h` y `Monix/Monix/src/native/KHR/khrplatform.h`. Estas dos últimas se excluyen por su propio contenido: `glext.h` se identifica como generado desde el registro OpenGL de Khronos y ambos llevan copyright/licencia del Khronos Group.

## Estado y cobertura

El inventario bruto por extensiones de código y configuración contabiliza 707 archivos rastreados y 112.147 líneas: 382 `.hpp`, 311 `.cpp`, 4 `.h`, 2 `.c`, 2 `.ps1`, 2 `.bat`, 1 `.asm`, 1 `.rc`, 1 `.cs` y 1 `.ini`. Se excluyen del alcance los dos headers externos Khronos anteriores (13.373 líneas en conjunto), por lo que el alcance efectivo es de 705 archivos y 98.774 líneas. La distribución principal bruta es `Monix/` (448), `src/` (228) y `tests/` (31). El inventario incluye `monix.ini`, `login_tty.c` (se mantiene dentro del alcance porque no pude establecer su procedencia con certeza) y los tests nativos dentro de `Monix/Monix/src/native/tests`.

**Estado: lectura individual completa; se han leído y documentado 705 de 705 archivos dentro del alcance efectivo.** Dos archivos externos Khronos permanecen en el ledger como excluidos, no como revisados. La revisión es estática: no es una certificación de ausencia de defectos, y los casos condicionales o dependientes de contratos externos están identificados como tales. El número de líneas es el inventario de trabajo, no el número de líneas auditadas. El registro por archivo está en [MONIX_CODE_REVIEW_FILE_LEDGER_2026-10-22.csv](./MONIX_CODE_REVIEW_FILE_LEDGER_2026-10-22.csv); registra también las exclusiones. Los resultados siguientes son hallazgos concretos, no una certificación de que no existan otros.

## Hallazgos

### 1. El actualizador acepta HTTP y no autentica criptográficamente el paquete

- **Severidad:** Alta, condicionada a la configuración y al servidor usado
- **Archivos:** `Monix/Monix/src/native/updater/AutoUpdater.cpp`, líneas 85–97, 403–425 y 484–497; `Monix/Monix/src/native/app/update/UpdateCheck.cpp`, líneas 20–27 y 60–67; `Monix/Monix/src/native/config/MonixConfig.hpp`, líneas 328–329
- **Confianza:** Alta en la ausencia de controles en el código inspeccionado; exposición efectiva condicionada al valor de `update_server` y a la respuesta del servidor.
- **Problema:** `HttpsGet` activa `WINHTTP_FLAG_SECURE` solo para URLs HTTPS y no rechaza el esquema HTTP. La configuración `update_server` se copia al actualizador sin validar el esquema. Después de descargar, el código comprueba que el contenido comience con `PK` y que el ZIP contenga `Monix.exe`, pero no verifica una firma digital ni un hash autenticado.
- **Impacto:** si se configura un servidor HTTP o un endpoint/URL de descarga controlable, un atacante capaz de interceptar o alterar esa ruta podría sustituir el paquete. El valor predeterminado declarado en el código es HTTPS, por lo que la exposición no se afirma para todas las instalaciones.
- **Corrección recomendada:** rechazar cualquier esquema que no sea HTTPS y verificar una firma de paquete con una clave pública confiable integrada en la aplicación antes de extraer o ejecutar el actualizador.

### 2. `Event()` devuelve una referencia a estado protegido tras liberar el mutex

- **Severidad:** Media; defecto latente en el contrato de la API
- **Archivo:** `Monix/Monix/src/native/events/EventBus.hpp`, líneas 90–95
- **Confianza:** Alta
- **Problema:** `Event()` devuelve una referencia a un elemento de `events_` (un `std::deque`). El `lock_guard` se destruye al retornar, por lo que la referencia queda expuesta sin el mutex. Cuando `Emit()` excede `maxEvents_`, ejecuta `pop_front()`; una referencia retenida al evento expulsado queda inválida.
- **Impacto:** uso de referencia inválida o carrera de datos si un consumidor conserva o lee la referencia mientras el bus se modifica. No se encontró un consumidor de este método en el código nativo actual; las pruebas de `src/core/eventbus` cubren otra implementación.
- **Corrección recomendada:** devolver una copia (o un valor opcional que contenga una copia), o diseñar un mecanismo de acceso cuya vida útil quede protegida por el bloqueo.

### 3. La autenticación guarda SHA-256 sin sal y puede guardar la contraseña en texto plano

- **Severidad:** Alta si falla la inicialización de BCrypt; Media para el almacenamiento SHA-256 normal
- **Archivo:** `Monix/Monix/login/AuthManager.hpp`, líneas 60–65, 140–172
- **Confianza:** Alta
- **Problema:** `HashPassword()` usa SHA-256 directamente, sin sal ni función de derivación de contraseña con factor de trabajo. Además, si `BCryptOpenAlgorithmProvider` o `BCryptCreateHash` falla, devuelve la contraseña original; el flujo de primer inicio guarda ese resultado en `auth_hash` mediante `SaveConfig()`.
- **Impacto:** quien obtenga el archivo de configuración puede probar contraseñas fuera de línea con un hash rápido; bajo los errores BCrypt indicados, la contraseña se guarda directamente en el archivo.
- **Corrección recomendada:** fallar de forma cerrada si BCrypt no puede inicializarse y usar una función de derivación adecuada para contraseñas con sal aleatoria y parámetros de coste (por ejemplo, PBKDF2 mediante BCrypt). No guardar ni comparar contraseñas en texto plano.

## Informes anteriores contrastados

- `docs/BUG_AUDIT.md` documenta 561 hallazgos históricos y estima duplicados; esa cifra no se trata aquí como 561 defectos confirmados en el árbol actual.
- `docs/reports/MONIX_AUDIT_BATCH_001_200_2026-10-01.md` define sus 200 entradas como candidatos pendientes de confirmar, no como bugs ya demostrados.
- `docs/reports/MONIX_STABILIZATION_REPORT_2026-10-01.md` registra cambios y validaciones previos. Sus resultados de build/tests pertenecen al commit y entorno allí indicados, no certifican por sí solos este árbol.
- La afirmación histórica de `docs/BUG_AUDIT.md` de que TLS está desactivado en `AutoUpdater.cpp` no describe exactamente el código actual: ahora se activa `WINHTTP_FLAG_SECURE` para HTTPS, aunque el cliente todavía acepta HTTP y el paquete no tiene verificación criptográfica de autenticidad.

## Validación y límites

- Se intentó ejecutar `Monix/Monix/build.ps1`, pero PowerShell lo bloqueó porque la política de ejecución del sistema deshabilita scripts. No se modificó ni eludió esa política.
- En la revisión inicial no se ejecutaron el build ni las pruebas porque PowerShell bloqueó el script de build. La validación posterior enfocada se resume al inicio; el build integral y el efecto real de WinHTTP siguen requiriendo validación en Windows.
- El árbol ya contenía un cambio en `Monix/Monix/monix.ini`; se dejó intacto. Las correcciones posteriores modificaron código y pruebas, sin crear commits.

## Prioridad recomendada

1. Exigir HTTPS y verificar la firma del paquete antes de instalar actualizaciones.
2. Eliminar el fallback a texto plano y adoptar almacenamiento de contraseñas con sal y coste adecuado.
3. Cambiar `Event()` para no exponer una referencia desprotegida.
4. Completar la revisión archivo por archivo y ejecutar build/tests en un Windows con las herramientas requeridas.

### Corrección de una conclusión anterior

La afirmación de este informe de que las longitudes `1` en `URL_COMPONENTS` impedían `WinHttpCrackUrl` era incorrecta y queda retirada. La [documentación oficial de WinHttpCrackUrl](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/nf-winhttp-winhttpcrackurl) especifica que cuando el puntero de un componente es `NULL` y su longitud no es cero, WinHTTP devuelve un puntero al componente dentro de la URL original y escribe su longitud. Por ello, las asignaciones no nulas en `AutoUpdater.cpp:68-76` son compatibles con ese contrato y no constituyen un hallazgo.

## Hallazgos adicionales de la revisión por áreas

Las observaciones de esta sección proceden de inspecciones de áreas concretas. Las rutas y líneas son las citadas por los revisores; los hallazgos marcados como riesgo requieren confirmar el flujo de ejecución o la configuración.

### Bugs y errores funcionales

| Prioridad | Archivo y líneas | Evidencia e impacto |
|---|---|---|
| Alta | `Monix/Monix/src/native/vulkan_renderer.cpp:121-261,299` | `initialize()` puede fallar después de adquirir recursos, pero `shutdown()` retorna si `initialized_` es falso; se filtran el DLL y recursos parciales. |
| Alta | `Monix/Monix/src/native/renderer_vk/vk/image/VkImage.cpp:90-96` | Ante fallo de `vkCreateImageView`, se libera la memoria enlazada antes de destruir la imagen; viola el orden de vida de recursos Vulkan. |
| Alta | `Monix/Monix/src/native/renderer_vk/vk/buffer/VkBuffer.cpp:114-130`; `.../vk/upload/VkUploadTexture.cpp:60-63,93` | Si falla el mapeo, `uploadBuffer` retorna sin copiar, pero el caller sigue la subida y acaba indicando éxito. Puede enviar datos de staging sin inicializar o antiguos. |
| Alta | `Monix/Monix/src/native/vulkan_renderer.cpp:536,589-594` | Se resetea la fence antes del cierre del frame; si `vkEndCommandBuffer` falla, no se vuelve a señalizar. El siguiente `beginFrame()` puede esperar indefinidamente o hasta timeout. |
| Media | `Monix/Monix/src/native/renderer_vk/vk/upload/VkUploadTexture.cpp:34-41`; `Monix/Monix/src/native/vulkan_renderer.cpp:323-326` | Si solo uno de los recursos de subida llega a crearse, se retorna antes de activar `uploadCreated_`; la limpieza de apagado omite el recurso parcial. |
| Media | `Monix/Monix/src/native/telemetry/PipelineOrchestrator.hpp:72,77`; `.../normalization/Normalizer.hpp:50-91`; `.../normalization/Validator.hpp:65-115` | Se normalizan los valores antes de validarlos; los valores originales fuera de rango desaparecen y `validationIssues` no informa qué se corrigió. Brecha de diagnóstico/integridad de datos. |
| Media | `Monix/Monix/src/native/telemetry/snapshot/SnapshotPoller.cpp:44,68-73`; `.../collectors/sys/OsKernelCollector.cpp:94,126,630-631` | El snapshot se copia del anterior y `driverListSampleValid` no se reinicia en cada tick, aunque ese recolector solo se ejecuta cada cuatro muestras. Un `true` previo puede presentarse como válido en una muestra nueva no recolectada. |
| Media | `Monix/Monix/src/native/scram/ScramEngine.cpp:69-82`; `.../ScramEngine.hpp:63` | El debounce de dos muestras incrementa por finding, no por tick. Dos reglas que generen una clave idéntica en la misma evaluación pueden satisfacer el umbral en un solo tick. |
| Media | `Monix/Monix/src/native/telemetry/state/TimelineRing.hpp:15-25` | Acepta capacidad cero y después calcula módulo por `capacity_` en `Push()`/`Current()`, produciendo división por cero. |
| Media | `src/core/events/EventSerializer.cpp:38-49,82-90,105-135,158-172,195-213`; `src/core/events/EventDeserializer.cpp:18-20,32-39,84-98,112-179,148,193-199,222-232,243-248,262-278,284-292,307-320` | Lectura completa de serializer y deserializer confirma pérdida de precisión numérica, campos del modelo omitidos, timestamps ISO-8601 que no encajan con el parseo numérico descrito en la deserialización, escapes Unicode incompletos, parser que acepta sufijos y lectura numérica sin límite NUL garantizado en la sobrecarga con longitud. Faltan pruebas de ida y vuelta para fijar cada incompatibilidad observable. |
| Media | `src/core/events/EventDeserializer.cpp:307-320` | El parser no exige consumir toda la entrada y puede aceptar datos basura después del objeto raíz. |
| Media | `src/core/integration/UltraPipeline.cpp:92-94,147-163` | El callback se invoca bajo `mu_`; si consulta estado o vuelve a entrar a la tubería, puede bloquearse al intentar tomar el mismo mutex no recursivo. |
| Media | `Monix/Monix/src/native/app/input/SettingsInput.cpp:58-69` | Las filas del hit-test de bordes se calculan por debajo del límite inferior de `contentArea`; las acciones podrían no ser alcanzables con el puntero. Falta validación visual. |
| Media | `Monix/Monix/src/native/core/TextUtils.cpp:197-220`; `.../settings/serialization/SettingSerializer.cpp:575-613` | Los parsers numéricos no verifican el índice final consumido; una entrada como `50xyz` puede aceptarse como `50`, ocultando errores de configuración. |
| Media | `Monix/Monix/src/native/app/update/UpdateCheck.cpp:60-67`; `.../updater/AutoUpdater.cpp:265-266,421-425` | Si falta `download_url`, se usa como descarga `htmlUrl`, que corresponde al endpoint JSON de versión. La comprobación de cabecera ZIP rechaza la instalación aunque la actualización se haya anunciado. |
| Media | `Monix/Monix/src/native/logging/LogSink.cpp:181-207` | `PushLog` actualiza el vector bajo `stateMutex_`, pero vuelve a acceder a él después de soltar el lock; llamadas concurrentes pueden invalidar los datos durante su serialización. |
| Media | `Monix/Monix/src/native/logging/LogManager.cpp:54-68`; `.../logging/LogSink.cpp:181-202` | La deduplicación incrementa `repeatCount` y `sequenceId`, devuelve `false` y evita que `PushLog` reconcilie la copia de UI; la vista/exportación puede quedar desactualizada. |
| Media | `src/native/kernel/KernelDiagnostics.cpp:182-193` | La autoprueba abre `kernel_diag_test.tmp` con `CREATE_ALWAYS` y después lo elimina; si ya existía, puede truncar y borrar un archivo del usuario en el directorio actual. |
| Media | `Monix/Monix/publish.ps1:67,72-75` | El arreglo de argumentos sustituye el valor de `--target` por el nombre del ejecutable versionado y deja el ejecutable base como argumento posicional; puede crear la release con target incorrecto y omitir el asset versionado. |
| Media | `Monix/Monix/publish.ps1:13,29-44` | La ruta de build se resuelve desde el script, pero la verificación posterior de `build\Monix.exe` ocurre tras restaurar el directorio de invocación; ejecutar el script desde otra carpeta puede reportar un artefacto inexistente. |
| Media | `Monix/Monix/installer/uninstall.bat:9,19-22`; `.../installer/install.bat:9-13` | La desinstalación elimina recursivamente `%LOCALAPPDATA%\Monix`, que incluye configuración y logs. No hay aviso ni conservación de datos. |
| Media | `Monix/Monix/login/AuthManager.hpp:50-67` | Si no hay contraseña guardada, la entrada vacía autentica directamente; la función permite omitir la creación de contraseña en el primer uso. Hay que confirmar la interacción real del login. |
| Baja/Media | `src/core/integration/UltraPipeline.cpp:137-145` | Con almacenamiento activado, `events_stored` se incrementa aunque `store_` no esté configurado; la métrica puede afirmar una persistencia que no ocurrió. |

### Incompatibilidades, brechas y validación

| Archivo y líneas | Observación |
|---|---|
| `Monix/Monix/src/native/events/EventBus.hpp:3-11,46-52,102` | Usa `std::remove_if` y `std::min` sin incluir `<algorithm>`; la cabecera depende del orden de inclusión y puede fallar al compilar de forma aislada. |
| `Monix/Monix/src/native/events/EventBus.hpp:186-188` | `SetMaxEvents` acepta valores negativos; el recorte de `Emit()` puede continuar intentando `pop_front()` cuando el deque ya está vacío. |
| `Monix/Monix/src/native/scram/ScramEngine.cpp:10-12`; `.../ScramEngine.hpp:54,60-61` | `AddRule()` escribe y varios accesores leen `rules_`/estado sin el mutex empleado por `Evaluate()`. Es una carrera si esas APIs se usan desde distintos hilos; no se confirmó ese uso concurrente. |
| `Monix/Monix/src/native/scram/ScramEngine.cpp:29-46,58-59` | La fase llamada “calibración” solo cuenta llamadas y retrasa la evaluación; no acumula baseline en este motor. Los mensajes de calibración pueden prometer una operación que no sucede. |
| `Monix/Monix/src/native/logging/LogManager.cpp:8-17` | El cálculo de nanosegundos multiplica el contador QPC por mil millones antes de dividir por la frecuencia; puede desbordarse `uint64_t` y producir timestamps incorrectos. |
| `Monix/Monix/src/native/logging/LogManager.hpp:107-114`; `.../logging/LogManager.cpp:45-47` | `HealthManager()` expone referencias después de liberar el mutex, mientras `Push()` modifica los limitadores. Riesgo de carrera si se accede concurrentemente. |
| `Monix/Monix/src/native/MonixApp.cpp:112-114`; `.../logging/LogManager.cpp:35-37,107-109` | Se registra y copia `SetOnSound`, pero `LogManager::Push` no llama al callback; la reproducción asociada a logs queda inactiva por esta ruta. |
| `Monix/Monix/src/native/ui/render/panels/scram/RenderScram.cpp:3-6` | `DrawScramView` solo dibuja un panel con `"..."`; la vista SCRAM no presenta contenido funcional en este renderer. |
| `Monix/Monix/src/native/ui/Win98AssetLoader.cpp:17-18` | `file.string()` se entrega a `stbi_load`; en Windows una ruta Unicode fuera de la página de códigos activa puede no abrirse correctamente. |
| `Monix/Monix/src/native/telemetry/snapshot/SnapshotPoller.cpp:630-631`; `.../scram/ScramEngine.cpp:24` | El muestreo selectivo y la evaluación necesitan casos de regresión explícitos para tick no muestreado, duplicados en un mismo tick, errores y recuperación; los informes previos no reemplazan esas pruebas ejecutadas. |
| `tests/core/collectors/failureinject/Phases45_49Tests.cpp:550-556,587-603,617-618,657-675,701-702,740-761` | Varios casos terminan en `ASSERT_TRUE(true)` o prueban valores locales triviales en lugar de invocar los componentes prometidos por sus nombres; pueden pasar con la funcionalidad real ausente. |
| `tests/core/eventbus/EventBusTests.cpp:687-712` | El test espera la entrega hasta 30 segundos, pero no falla si el contador no alcanza `accepted`; después declara éxito de todos modos. |
| `tests/core/validation/ValidationTests.cpp:41,699,713`; `tests/core/eventbus/EventBusTests.cpp:42,170`; `tests/core/events/EventCoreTests.cpp:42,260,428` | Las macros `ASSERT_NEAR` comparan `abs(a-b) > e`; si el resultado es NaN, esa condición es falsa y la aserción puede pasar. |
| `tests/core/collectors/filesystem/FilesystemTests.cpp:560-565` | El test llama directamente a `std::filesystem::weakly_canonical`, no al normalizador de Monix; no prueba el contrato del producto. |
| `Monix/Monix/src/native/tests/renderer_vk/test_runtime.cpp:438-477` | La comprobación de capas Vulkan devuelve éxito si falta Vulkan o la función de enumeración, y no valida los códigos de retorno; es diagnóstico opcional, no prueba efectiva de enumeración. |
| `Monix/Monix/src/native/tests/thirdparty/ThemeManifestTests.cpp:9-15,20-45` | Usa una ruta temporal fija y elimina su directorio compartido; ejecuciones paralelas pueden pisarse o borrar datos de otra ejecución. Tampoco se verifica con claridad el éxito de escritura del fixture. |

### Riesgos de seguridad y manejo de errores

| Prioridad | Archivo y líneas | Evidencia e impacto |
|---|---|---|
| Alta, exposición condicionada | `Monix/Monix/src/native/updater/AutoUpdater.cpp:85-97,421-425,464-480` | El cliente acepta HTTP y el paquete solo se identifica como ZIP con un `Monix.exe`; no se encontró firma/hash autenticado en el flujo. Si el origen o la URL permiten HTTP o son comprometidos, podría sustituirse el ejecutable. |
| Alta | `Monix/Monix/login/AuthManager.hpp:145-172` | SHA-256 sin sal ni factor de coste permite ataques de diccionario offline si se filtra la configuración. Si falla `BCryptOpenAlgorithmProvider` o `BCryptCreateHash`, `HashPassword()` devuelve la contraseña en claro y `SaveConfig()` la escribe como `auth_hash`. |
| Media | `Monix/Monix/src/native/updater/AutoUpdater.cpp:140-145` | El cuerpo HTTP se acumula en memoria sin límite visible; una respuesta desmesurada consume memoria del proceso. |
| Baja/Media | `Monix/Monix/build.ps1:819-824` | Se descargan y extraen paquetes NuGet sin verificación de hash visible en el tramo revisado; riesgo de cadena de suministro, no evidencia de paquete comprometido. |
| Baja/Media | `Monix/Monix/installer/install.bat:35-40` | Se silencian errores de copias opcionales y después se informa que todos los componentes se copiaron; puede dejar una instalación incompleta sin diagnóstico fiable. |

### Cosas sin sentido o de calidad técnica insuficiente

- La vista SCRAM `"..."`, la calibración que solo espera cinco llamadas y los tests vacíos indican contratos o funciones anunciadas sin implementación/verificación equivalente.
- Las métricas que cuentan eventos como persistidos sin un almacén, las actualizaciones deduplicadas que no se propagan a la UI y un callback de sonido que nunca se invoca contradicen el resultado que sugieren sus APIs.
- Las pruebas diagnósticas `tests/core/collectors/service/diag_test.cpp:8-20` y `tests/core/collectors/driver/driver_timing.cpp:24-46` imprimen resultados y retornan código 0 sin propagar fallos; si se usan en automatización, pueden reportar falsos pases.
- `Monix/Monix/src/native/telemetry/export/` ofrece superficies de red/documentación de exportación; estas rutas requieren validación de límites de entrada, errores de socket y pruebas de integración antes de considerar fiables las promesas de arquitectura. No se declara aquí una vulnerabilidad concreta de esas superficies porque no se leyeron íntegramente.

## Cobertura real de la ampliación

Los cuatro revisores de áreas declararon explícitamente que **no completaron una lectura manual de todos los archivos asignados**. Entre las muestras completas reportadas figuran `main.cpp`, algunos archivos de renderer Vulkan, once archivos de telemetría/SCRAM y varios tests/scripts; numerosos grupos quedaron parciales o pendientes. Por ello este documento amplía el análisis, pero **no satisface todavía el requisito de cobertura línea por línea de cada archivo**.

La ejecución está bloqueada además por la política de PowerShell del entorno: `build.ps1` no se pudo iniciar. No se cambió la política. Ningún hallazgo dependiente de runtime se presenta como reproducido.

### Registro de revisión individual — primer lote

Estos seis archivos se leyeron completos en este lote. “Leído completo” indica cobertura de lectura del archivo, no que se haya verificado su integración con todos sus consumidores ni que se hayan ejecutado pruebas. La evaluación final de compatibilidad permanece abierta donde se señala.

| Archivo | Líneas leídas | Documentación individual |
|---|---:|---|
| `Monix/Monix/monix.ini` | 81 | Configuración vigente documentada: valores de runtime y `update_server=https://127.0.0.1:8080`. Ese destino loopback parece de desarrollo y requiere cotejo con el endpoint de producción antes de llamarlo bug. El archivo ya estaba modificado al iniciar la revisión y no se tocó. |
| `Monix/Monix/login/AuthManager.hpp` | 182 | Se documentan autenticación vacía en primer inicio (50–55), persistencia/errores de `SaveConfig` (61–65, 115–143), SHA-256 sin sal y fallback a contraseña en claro (145–172), y resultados de BCrypt no comprobados (`BCryptHashData`/`BCryptFinishHash`). |
| `Monix/Monix/src/native/events/EventBus.hpp` | 229 | Se documentan `Event()` con referencia desprotegida (90–95), límite negativo aceptado por `SetMaxEvents` (186–188), falta de `<algorithm>` para `remove_if`/`min` y `RecentEvents` con conteo negativo que puede solicitar una reserva enorme. |
| `Monix/Monix/src/native/telemetry/state/TimelineRing.hpp` | 53 | Se documentan capacidad cero que provoca indexación/módulo inválidos (15–25) y `Current()` que devuelve un elemento por defecto sin comprobar que exista una muestra (23–26). |
| `Monix/Monix/src/native/scram/ScramEngine.hpp` | 76 | Se documentan accesores no sincronizados a `rules_`, `phase_` y `calibrationSamples_` (54, 60–61), condicionados al acceso concurrente. El contrato de calibración se coteja con el `.cpp`. |
| `Monix/Monix/src/native/scram/ScramEngine.cpp` | 134 | Se documenta que la calibración solo retrasa la evaluación, sin calcular baseline (24–46), y que el debounce por finding permite alcanzar dos hallazgos idénticos en el mismo tick (69–82). |

Tras el primer lote, el CSV marcaba los otros 701 archivos como **Pendiente**; no se consideran revisados ni libres de hallazgos. El registro se actualiza por lote conforme se completa la lectura y documentación individual.

### Registro de revisión individual — segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/updater/AutoUpdater.cpp` | 1–581 | Hallazgos: transporte HTTP aceptado y paquete sin autenticación; `CancelPendingCheck()` cambia el estado pero solo hace `join`, sin interrumpir la operación; el parseo de versiones permite cadenas parciales/malformadas. |
| `Monix/Monix/src/native/updater/AutoUpdater.hpp` | 1–68 | Sin hallazgo autónomo en esta lectura; contratos de cancelación y concurrencia documentados con la implementación. |
| `Monix/Monix/src/native/updater/Version.hpp` | 1–10 | Sin hallazgos en esta lectura; macros numéricas y cadena `v3.2.0` concuerdan. Confirmar actualización durante el proceso de release. |
| `Monix/Monix/src/native/app/update/UpdateCheck.cpp` | 1–142 | Hallazgos: fallback a endpoint JSON como URL del ZIP si falta `download_url`; solicitud manual puede cambiar el estado de presentación de una comprobación ya en curso (requiere prueba de concurrencia/orden). |
| `Monix/Monix/src/native/app/update/UpdateDialog.cpp` | 1–96 | Riesgo: handler de click accede al estado sin el mismo lock que el handler de teclado; confirmar confinamiento al hilo UI antes de clasificar como carrera. |
| `Monix/Monix/src/native/telemetry/state/ChangeSet.hpp` | 1–62 | Hallazgo: `ChangeEvent::attribute` es un `const char*` no propietario; datos temporales pueden dejar referencias colgantes. |
| `Monix/Monix/src/native/telemetry/state/EntityTracker.cpp` | 1–91 | Hallazgos: clavea por PID pese a identidad con hora de creación; compara solo CPU/RAM/estado; delta y transiciones de ciclo de vida declaradas no se actualizan completamente. |
| `Monix/Monix/src/native/telemetry/state/EntityTracker.hpp` | 1–66 | Hallazgo de contrato compartido con `.cpp`: delta/lifecycle declarados pero no materializados; además depende de inclusiones transitivas para `std::set` y `std::wstring`. |
| `Monix/Monix/src/native/telemetry/state/IChangeDetector.hpp` | 1–27 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/state/ProcessChangeDetector.hpp` | 1–33 | Sin hallazgos en esta lectura; usar tracker con estado propio es coherente con ignorar el snapshot previo en esa interfaz. |
| `Monix/Monix/src/native/telemetry/state/StateStore.cpp` | 1–25 | Sin hallazgos en esta lectura; la primera muestra establece baseline y no aporta evidencia suficiente para llamarlo error. |
| `Monix/Monix/src/native/telemetry/state/StateStore.hpp` | 1–44 | Sin hallazgos en esta lectura; captura el snapshot previo antes de insertar el actual. |
| `Monix/Monix/src/native/telemetry/state/UeoCorrelator.hpp` | 1–108 | Hallazgos: `Flush()` accede a `front()` sin comprobar vacío; reglas de señales pueden atribuir causalidad a procesos no relacionados; resta timestamps unsigned asume orden monótono; falta include directo de `<utility>`. |
| `Monix/Monix/src/native/logging/DiagLog.hpp` | 1–58 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/logging/LogEntry.hpp` | 1–55 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/logging/LogManager.cpp` | 1–187 | Hallazgos: deduplicación aumenta el contador pero devuelve `false`, evitando persistir la repetición; callback `onSound_` se copia pero no se invoca. El cálculo QPC→ns requiere revisión de overflow y el mirror de UI requiere cotejo con `LogSink.cpp`. |
| `Monix/Monix/src/native/logging/LogManager.hpp` | 1–172 | Riesgo: `HealthManager()` devuelve una referencia tras liberar el lock; impacto concurrente depende del tipo devuelto y usos fuera del lote. |
| `Monix/Monix/src/native/logging/LogSink.cpp` | 1–250 | Hallazgos: acceso al vector mirror fuera del lock; lotes pendientes se descartan si falla escritura/apertura; rotación no vuelve a comprobar tamaño del archivo secundario creado en el mismo segundo; codificación de salida JSONL no fija UTF-8 explícitamente. |
| `Monix/Monix/src/native/logging/LogSink.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/logging/NotificationQueue.cpp` | 1–96 | Riesgo de carrera: el callback de sonido se consulta bajo mutex, pero campo público se vuelve a leer e invocar fuera del lock; verificar reemplazos concurrentes. |
| `Monix/Monix/src/native/logging/NotificationQueue.hpp` | 1–47 | Sin hallazgos adicionales; declaración del callback documentada junto a la implementación. |
| `Monix/Monix/src/native/logging/SoundPlayer.cpp` | 1–73 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/logging/SoundPlayer.hpp` | 1–35 | Sin hallazgos en esta lectura. |
| `src/core/events/Action.hpp` | 1–16 | Sin hallazgos en esta lectura. |
| `src/core/events/ActorRef.cpp` | 1–34 | Hallazgo: `ActorKindFromString()` pasa un puntero nulo a `strcmp` sin validar; comportamiento indefinido. |
| `src/core/events/ActorRef.hpp` | 1–39 | Sin hallazgos en esta lectura. |
| `src/core/events/Correlation.hpp` | 1–28 | Sin hallazgos autónomos; incluye campos de correlación que el deserializador no asigna. |
| `src/core/events/EntityRef.cpp` | 1–40 | Hallazgo: `EntityKindFromString()` pasa un puntero nulo a `strcmp` sin validar; comportamiento indefinido. |
| `src/core/events/EntityRef.hpp` | 1–37 | Sin hallazgos en esta lectura. |
| `src/core/events/Event.hpp` | 1–65 | Sin hallazgos autónomos; incluye `monotonic_time`, campo que el deserializador no asigna. |
| `src/core/events/EventBuilder.cpp` | 1–136 | Sin hallazgos en esta lectura; `build()` valida/completa timestamps. El deserializador no comparte completamente esa validación. |
| `src/core/events/EventBuilder.hpp` | 1–45 | Sin hallazgos en esta lectura. |
| `src/core/events/EventDeserializer.cpp` | 1–323 | Hallazgos: lectura numérica sin límite NUL garantizado en la sobrecarga con longitud explícita; parser JSON permisivo y no valida consumo total; pérdida de precisión/rango en números; omite campos del modelo; no aplica validación temporal del builder; escapes Unicode incompletos. |

Estos 33 archivos se suman a los seis del lote inicial: **39 de 707** tienen ahora una entrada de lectura individual. El resto permanece pendiente en el CSV.

### Registro de revisión individual — tercer lote

Se verificaron los conteos de líneas con el contenido actual del árbol. En particular, se corrigieron conteos iniciales de `src/core/eventbus/`: los archivos sí se leyeron completos, pero el primer resumen había contado líneas no vacías en lugar de líneas físicas. A continuación, las líneas son rangos físicos desde la línea 1 hasta EOF.

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/eventbus/BackpressureController.cpp` | 1–63 | Sin hallazgos. |
| `src/core/eventbus/BackpressureController.hpp` | 1–40 | Sin hallazgos. |
| `src/core/eventbus/DeadLetterQueue.cpp` | 1–27 | Sin hallazgos. |
| `src/core/eventbus/DeadLetterQueue.hpp` | 1–36 | Sin hallazgos. |
| `src/core/eventbus/EventBus.cpp` | 1–187 | Hallazgos: ignora filtro por prioridad; expulsiones no contabilizadas; profundidad de cola obsoleta; `retry_count` registra el máximo configurado; `drain()` puede detener con eventos pendientes y cero workers. |
| `src/core/eventbus/EventBus.hpp` | 1–77 | Sin hallazgos en esta lectura. |
| `src/core/eventbus/EventBusConfig.hpp` | 1–27 | Hallazgos: capacidad cero y número de workers cero permiten estados degenerados descritos con `EventQueue`/`EventBus`. |
| `src/core/eventbus/EventBusErrors.cpp` | 1–74 | Sin hallazgos. |
| `src/core/eventbus/EventBusErrors.hpp` | 1–56 | Sin hallazgos. |
| `src/core/eventbus/EventBusHealth.hpp` | 1–28 | Sin hallazgos. |
| `src/core/eventbus/EventBusMetrics.cpp` | 1–109 | Hallazgo: tasas de ingestión y despacho expuestas no se calculan; participa en profundidad obsoleta. |
| `src/core/eventbus/EventBusMetrics.hpp` | 1–78 | Sin hallazgos. |
| `src/core/eventbus/EventFilter.cpp` | 1–53 | Sin hallazgos. |
| `src/core/eventbus/EventFilter.hpp` | 1–38 | Hallazgo: define filtro de prioridad que no consume `EventBus`. |
| `src/core/eventbus/EventProducer.hpp` | 1–30 | Sin hallazgos. |
| `src/core/eventbus/EventQueue.cpp` | 1–127 | Hallazgos: capacidad cero causa `pop_front()` vacío o bloqueo; expulsiones incrementan contador interno no reflejado en métricas del bus. |
| `src/core/eventbus/EventQueue.hpp` | 1–55 | Sin hallazgos. |
| `src/core/eventbus/EventSubscription.cpp` | 1–16 | Sin hallazgos. |
| `src/core/eventbus/EventSubscription.hpp` | 1–33 | Sin hallazgos. |
| `src/core/validation/EventSchema.cpp` | 1–46 | Sin hallazgos en esta lectura. |
| `src/core/validation/EventSchema.hpp` | 1–63 | Sin hallazgos adicionales; contrato de campos cotejado con validadores. |
| `src/core/validation/EventSchemaRegistry.cpp` | 1–34 | Hallazgos: busca por tipo ignorando versión; devuelve puntero cuya vida útil no queda protegida tras liberar el mutex. |
| `src/core/validation/EventSchemaRegistry.hpp` | 1–23 | Sin hallazgos adicionales. |
| `src/core/validation/EventValidationPipeline.cpp` | 1–73 | Hallazgo de interacción: validadores posteriores pueden recibir eventos con errores no fatales; el validador semántico puede registrar su ID antes de que se decida el resultado. |
| `src/core/validation/EventValidationPipeline.hpp` | 1–36 | Riesgo de vida útil: guarda punteros no propietarios a registries externos. |
| `src/core/validation/IEventValidator.hpp` | 1–18 | Sin hallazgos en esta lectura. |
| `src/core/validation/IntegrityValidator.cpp` | 1–132 | Hallazgos: canonicalización omite campos y no escapa cadenas; `verify_integrity` calcula un hash pero no lo compara con valor esperado en este flujo. |
| `src/core/validation/IntegrityValidator.hpp` | 1–29 | Sin hallazgos adicionales en la declaración. |
| `src/core/validation/QuarantineManager.cpp` | 1–106 | Hallazgos: límites cero pueden borrar de contenedores vacíos; `purgeExpired` no elimina agregados expirados. |
| `src/core/validation/QuarantineManager.hpp` | 1–67 | Permite límites cero y retención sin normalización; habilita la ruta inválida descrita en `.cpp`. |
| `src/core/validation/SchemaValidator.cpp` | 1–91 | Hallazgos: no valida todos los campos requeridos/payload parcial; `DropPolicy::Reject` se reporta como warning que no invalida. |
| `src/core/validation/SchemaValidator.hpp` | 1–16 | Sin hallazgos adicionales en esta lectura. |
| `src/core/validation/SemanticValidator.cpp` | 1–133 | Hallazgo: el conjunto de IDs vistos crece sin límite/caducidad aparente en el flujo revisado. |
| `src/core/validation/SemanticValidator.hpp` | 1–25 | Sin hallazgos independientes; declara el conjunto no acotado descrito con `.cpp`. |
| `tests/core/collectors/CollectorConfigTests.cpp` | 1–712 | Hallazgos de calidad de test: prueba tautológica de `default_value`, concurrencia con aserciones débiles, rendimiento sin umbral; faltan casos de límites/configuración. |
| `tests/core/collectors/CollectorTests.cpp` | 1–782 | Hallazgos: test de unregister no comprueba `stop()`; tests concurrentes aceptan resultados demasiado amplios. |
| `tests/core/collectors/config/ConfigCollectorTests.cpp` | 1–476 | Falso positivo: `ASSERT_TRUE` dentro de callback `void` no falla el test externo y no se comprueba `event_count`; otros tests no exigen un efecto observable y dependen del registro real. |
| `tests/core/collectors/device/DeviceCollectorTests.cpp` | 1–849 | Hallazgos: algunas pruebas etiquetadas como detección solo conservan datos prellenados; filtros pueden pasar si falla `start`; eventos se comprueban con cardinalidad laxa y faltan flags. |
| `tests/core/collectors/driver/DriverCollectorTests.cpp` | 1–332 | Hallazgos: `eventsEmitted() >= before` no exige emisión; fixtures dependen de drivers/permisos del host; config tests solo verifican almacenamiento de flags. |
| `tests/core/collectors/network/NetworkCollectorTests.cpp` | 1–807 | Hallazgos: prueba de correlación no verifica el callback y deja variable sin uso; tests de filtro pueden pasar si `start` falla; cobertura parcial de flags y enumeración. |

Estos 40 archivos se suman a los 39 de los dos lotes anteriores: **79 de 707** están documentados individualmente; **628 siguen pendientes** en el registro.

### Registro de revisión individual — cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/validation/SourceRegistry.cpp` | 1–21 | Sin hallazgos. |
| `src/core/validation/SourceRegistry.hpp` | 1–22 | Sin hallazgos. |
| `src/core/validation/StructuralValidator.cpp` | 1–54 | Hallazgo: produce issue `Error` por provenance ausente, pero el estado solo se hace `Invalid` por `Fatal`; puede devolver válido con issue de error. |
| `src/core/validation/StructuralValidator.hpp` | 1–15 | Sin hallazgos. |
| `src/core/validation/ValidationContext.hpp` | 1–18 | Sin hallazgos. |
| `src/core/validation/ValidationMetrics.cpp` | 1–104 | Sin hallazgos en esta lectura. |
| `src/core/validation/ValidationMetrics.hpp` | 1–63 | Hallazgo: el tracker expone `validation_failures` sin vía visible para actualizar el contador. |
| `src/core/validation/ValidationPolicy.cpp` | 1–53 | Sin hallazgos. |
| `src/core/validation/ValidationPolicy.hpp` | 1–27 | Sin hallazgos. |
| `src/core/validation/ValidationResult.cpp` | 1–39 | Hallazgo: `mergeFrom` deriva estado de `other.status`, no de sus issues; puede fusionar un issue `Fatal` con estado `Valid` y seguir reportando válido. |
| `src/core/validation/ValidationResult.hpp` | 1–34 | Sin hallazgos adicionales; API cotejada con `.cpp`. |
| `src/core/validation/ValidationTypes.cpp` | 1–83 | Sin hallazgos. |
| `src/core/validation/ValidationTypes.hpp` | 1–89 | Sin hallazgos. |
| `src/core/events/EventDeserializer.hpp` | 1–17 | Sin hallazgos en la declaración. |
| `src/core/events/EventErrors.cpp` | 1–53 | Sin hallazgos. |
| `src/core/events/EventErrors.hpp` | 1–44 | Sin hallazgos. |
| `src/core/events/EventFactory.cpp` | 1–93 | Riesgo: extrae `Event` de un `variant` con `std::get`; si `build()` devuelve error, lanza `bad_variant_access` en vez de propagarlo. |
| `src/core/events/EventFactory.hpp` | 1–47 | Sin hallazgos en declaraciones. |
| `src/core/events/EventFlags.hpp` | 1–34 | Sin hallazgos. |
| `src/core/events/EventId.cpp` | 1–115 | Hallazgo menor: `fromString` quita guiones antes de validar; acepta formatos de UUID no canónicos. |
| `src/core/events/EventId.hpp` | 1–33 | Sin hallazgos en la interfaz. |
| `src/core/events/EventSerializer.cpp` | 1–261 | Hallazgos: omite `ActorRef::session_id`, `Correlation::session_id/request_id` y `Event::monotonic_time`; precisión fija de seis decimales; serializa timestamps aunque `EventTime` sea inválido; confirmar aceptación de NaN/infinito en pruebas. |
| `src/core/events/EventSerializer.hpp` | 1–20 | Sin hallazgos en la interfaz. |
| `tests/core/events/EventCoreTests.cpp` | 1–781 | `ASSERT_NEAR` acepta NaN; round-trip omite comparar varios campos que configura; benchmark de serialización descarta resultado del parser y pasa sin comprobar validez. |
| `tests/core/eventbus/EventBusTests.cpp` | 1–858 | Hallazgos de test: contador de intentos no atómico leído desde otro hilo; espera DLQ sin sincronización suficiente; `DropOldest` y shutdown no verifican contenido; benchmark pasa aunque no se complete entrega; macro `ASSERT_NEAR` acepta NaN. |
| `tests/core/universal/UniversalTests.cpp` | 1–726 | Hallazgos de cobertura: test de umbral simula las decisiones en el propio test; `runScenario` ignora resultados de observe/emit; determinismo compara dos corridas sin salida de referencia completa. |
| `tests/core/validation/ValidationTests.cpp` | 1–1014 | Hallazgos: `ASSERT_NEAR` acepta NaN; test “unknown_warn” no exige warning; test de integridad solo comprueba estado; test pipeline no demuestra el punto de corte; benchmarks sin umbrales salvo cuarentena. |
| `Monix/Monix/src/native/main.cpp` | 1–57 | Sin hallazgos documentados en esta lectura completa; archivo es corto y la revisión no conserva evidencia de un defecto. |
| `Monix/Monix/src/native/AppWindowProc.cpp` | 1–88 | Sin hallazgos documentados en esta lectura completa; el despacho/bloqueo visible no acredita por sí solo un defecto. |
| `Monix/Monix/src/native/renderer_vk/core/VulkanShutdownManager.hpp` | 1–140 | Sin hallazgo confirmado; no se clasificó el avance de fases/cálculo de duración sin contrato esperado suficiente. |
| `Monix/Monix/src/native/renderer_vk/core/VulkanDeviceLostRecovery.hpp` | 1–149 | Riesgo medio: `canAttemptRecovery()` aplica el cooldown predeterminado de 5 s también inmediatamente después de `recordLost()`, lo que puede retrasar el primer intento; confirmar orden/contrato de llamadas. |

Estos 31 archivos se suman a los 79 anteriores: **110 de 707** tienen ahora documentación individual; **597 continúan pendientes** en el CSV.

### Registro de revisión individual — quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/events/EventPayload.cpp` | 1–88 | Hallazgo: conversiones `int64_t` ↔ `uint64_t` permiten wrap de negativos o valores fuera de rango; el payload no limita cantidad/tamaño de entradas. |
| `src/core/events/EventPayload.hpp` | 1–59 | Hallazgo: `EventMetadata::kMaxValueSize` se declara pero no queda aplicada en la API de `set`; no se impide valor/string sobredimensionado. |
| `src/core/events/EventSeverity.cpp` | 1–31 | Hallazgo menor: `EventSeverityFromString(nullptr)` invoca `strcmp` con puntero nulo; valores desconocidos se convierten silenciosamente a `Info`. |
| `src/core/events/EventSeverity.hpp` | 1–20 | Sin hallazgos en la definición de enum/interfaz. |
| `src/core/events/EventTime.cpp` | 1–29 | Riesgo: `ingestion - occurrence` opera en entero con signo y puede desbordarse; también devuelve latencia negativa si ingestion antecede occurrence. |
| `src/core/events/EventTime.hpp` | 1–29 | Ambigüedad de unidad: `Timestamp` no codifica ms/ns, aunque se exponen constructores de tiempo para ambas unidades. |
| `src/core/events/EventType.hpp` | 1–27 | Sin hallazgo confirmado; `numeric_id` no participa en igualdad, que compara solo namespace/name; requiere contrato externo para juzgarlo. |
| `src/core/events/Provenance.cpp` | 1–27 | Hallazgo menor: `ProvenanceKindFromString(nullptr)` puede fallar en `strcmp`; cadenas desconocidas se convierten silenciosamente a `NativeObservation`. |
| `src/core/events/Provenance.hpp` | 1–32 | Sin hallazgos en la definición/interfaz. |
| `src/core/events/SourceRef.cpp` | 1–32 | Hallazgo menor: `SourceKindFromString(nullptr)` puede fallar en `strcmp`; cadenas desconocidas devuelven `Unknown` sin señal de error. |
| `src/core/events/SourceRef.hpp` | 1–33 | Sin hallazgos en la definición/interfaz. |

Estos 11 archivos se suman a los 110 anteriores: **121 de 707** tienen ahora documentación individual; **586 continúan pendientes** en el CSV.

### Registro de revisión individual — sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/universal/Representation.hpp` | 1–66 | Sin hallazgo confirmado en las estructuras; la validez/consistencia de tiempos y valores queda a cargo de sus productores. |
| `src/core/universal/State.hpp` | 1–38 | Sin hallazgos en las estructuras. |
| `src/core/universal/Universal.cpp` | 1–336 | Hallazgos: `observe()` no comprueba `isRaw()` pese al contrato explícito (114–117); acepta valor `NaN`/infinito para `Representation` (37–54); duración de cierre resta timestamps signed y puede desbordarse (257–258). |
| `src/core/universal/Universal.hpp` | 1–126 | Sin hallazgo adicional; el contrato `observe()` exige evento raw y el `.cpp` no lo valida. Los handlers se documentan correctamente como ejecutados fuera del lock. |

Estos 4 archivos se suman a los 121 anteriores: **125 de 707** tienen ahora documentación individual; **582 continúan pendientes** en el CSV.

### Registro de revisión individual — séptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/platform/PlatformFactory.cpp` | 1–76 | Incompatibilidad: en macOS se identifica plataforma como macOS pero crea proveedores Linux (11–17, 23–37); en Linux anuncia enumeración de red (69) aunque `createNetworkProvider()` devuelve null fuera de Windows (39–43). |
| `src/core/platform/PlatformInterfaces.cpp` | 1–46 | Sin hallazgos confirmados en las validaciones/formatos de modelos. |
| `src/core/platform/PlatformInterfaces.hpp` | 1–128 | Brecha de API: anuncia `supports_file_system_watching`, pero `IFileSystemProvider` no ofrece operaciones de watch (72–79); verificar si la capacidad se refiere a otro subsistema. |
| `src/core/platform/linux/LinuxPlatform.cpp` | 1–16 | Funcionalidad sin implementar: todos los métodos de proceso y filesystem devuelven resultados vacíos/false/0 (6–14), pese a que la factory anuncia varias capacidades como disponibles. |
| `src/core/platform/linux/LinuxPlatform.hpp` | 1–24 | Sin hallazgo adicional; declara interfaces cuyos métodos `.cpp` son stubs. |
| `src/core/platform/windows/WindowsPlatform.cpp` | 1–179 | Hallazgos: conversión UTF-16→UTF-8 reserva `size-1` bytes y luego solicita a Win32 escribir `size` incluyendo NUL (29–30); rutas usan APIs `A` dependientes de la code page (87–88 y filesystem); enumeración de adaptadores no repite consulta si el buffer inicial de 15 KB retorna `ERROR_BUFFER_OVERFLOW` (134–137). `isProcessRunning` basado solo en abrir handle puede confundir acceso denegado con proceso inexistente (72–79). |
| `src/core/platform/windows/WindowsPlatform.hpp` | 1–36 | Sin hallazgos en declaraciones. |
| `src/core/collectors/CollectorCapabilities.hpp` | 1–36 | Sin hallazgos en esta lectura. |
| `src/core/collectors/CollectorConfig.cpp` | 1–325 | Hallazgo medio: `merge()` bloquea primero `this`, luego `other`; se autointerbloquea si `this == &other` y dos llamadas en orden opuesto pueden deadlock (304–306). Riesgos no confirmados: omite errores de tipo adicionales tras el primero (292) y conversiones desde puntero nulo (17, 37), pues no se define contrato para ambos casos. |
| `src/core/collectors/CollectorConfig.hpp` | 1–121 | Sin hallazgos en esta lectura. |
| `src/core/collectors/CollectorErrors.cpp` | 1–23 | Sin hallazgos. |
| `src/core/collectors/CollectorErrors.hpp` | 1–25 | Sin hallazgos. |
| `src/core/collectors/CollectorInfo.hpp` | 1–18 | Sin hallazgos. |
| `src/core/collectors/CollectorManager.cpp` | 1–145 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/CollectorManager.hpp` | 1–49 | Sin hallazgos. |
| `src/core/collectors/CollectorMetrics.cpp` | 1–63 | Sin hallazgos confirmados; la semántica de `collection_rate` (43–46) requiere contrato sobre si es tasa global o por ejecución. |
| `src/core/collectors/CollectorMetrics.hpp` | 1–46 | Sin hallazgos. |

Estos 17 archivos se suman a los 125 anteriores: **142 de 707** tienen ahora documentación individual; **565 continúan pendientes** en el CSV.

### Registro de revisión individual — octavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/integration/UltraPipeline.cpp` | 1–223 | Hallazgo medio: ejecuta validador, filtro, store y callback mientras conserva `mu_` (92–149); callbacks reentrantes al pipeline provocan deadlock y callbacks lentos bloquean toda operación. Las etapas de análisis declaradas no se ejecutan; `analysis_callback_`, `analysis_events` y latencia media nunca se actualizan (88–89, 148 y métricas). |
| `src/core/integration/UltraPipeline.hpp` | 1–130 | Brecha declarativa: define callbacks/métricas/etapas de análisis y `analysis_generated`, pero implementación no los usa; revisar objetivo contractual. |
| `src/core/security/SecretDetector.cpp` | 1–209 | Hallazgos: `redactField()` aplica únicamente la política del primer patrón coincidente (181–184), por lo que puede dejar sin cubrir un secreto coincidente que requiera redacción más estricta; `DetectedSecret` conserva el valor original completo (117, 134); reporta posición 0 y longitud del texto completo, no del match (119–120, 136–137); regex inválida se silencia como “no match” con `catch (...)` (200–205); `Hash` usa `std::hash` no criptográfico/estable (176). |
| `src/core/security/SecretDetector.hpp` | 1–123 | Riesgo de privacidad en interfaz: resultado expone `original_value` (50), y flags para excluir contenido de archivo/línea de comandos (71–72) no cuentan con contexto en la API de escaneo para hacerse cumplir en este objeto. |

Estos 4 archivos se suman a los 142 anteriores: **146 de 707** tienen ahora documentación individual; **561 continúan pendientes** en el CSV.

### Registro de revisión individual — noveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/native/kernel/KernelDiagnostics.cpp` | 1–410 | Hallazgos: resultados de runners y pruebas integradas siempre emiten eventos con severidad `Info`, incluso al fallar (163–164, 404–405); múltiples índices no implementados se clasifican como `Pass` con detalle “infrastructure” (197, 212, 226, 245, 275, 310, 327, 350, 381, 395), generando falsos positivos de diagnóstico. |
| `src/native/kernel/KernelDiagnostics.hpp` | 1–54 | Hallazgo: `SetTestResult` solo activa flags globales para Fatal/fallo crítico y nunca los recalcula al sobrescribir el resultado con un valor menos grave; `HasFatal()`/`HasCriticalFail()` pueden quedar obsoletos (22–28, 49–50). |
| `src/native/kernel/KernelEvent.hpp` | 1–113 | Hallazgos: `NextId`, `Count`, `Last` y `Events` leen/entregan datos sin mutex frente a `Emit`/`Clear` concurrentes (58–65); además `Emit` guarda punteros `const char*` sin ownership, que pueden quedar colgantes si el caller entrega memoria temporal (50–54, campos 45–46). |
| `src/native/kernel/KernelSelfTest.cpp` | 1–476 | Hallazgo alto de tests: `RunVoidTest` invoca cualquier prueba `void` y devuelve `true` incondicionalmente (94–96); todas esas pruebas se reportan Pass aunque internamente hayan fallado si no hay otro mecanismo leído que propague fallo. |
| `src/native/kernel/KernelSelfTest.hpp` | 1–47 | Sin hallazgos adicionales en la estructura/interfaz de grupos y runners. |
| `src/native/kernel/KernelState.hpp` | 1–37 | Sin hallazgos en enums/estructura. |
| `src/native/telemetry/Collectors.hpp` | 1–44 | Sin hallazgos confirmados en declaraciones; interfaz deliberadamente Windows-specific por incluir `windows.h` y tipos Win32. |
| `src/native/telemetry/Snapshot.hpp` | 1–399 | Sin hallazgos funcionales confirmados en esta lectura de modelo. La gran superficie de campos requiere cotejo con colectores/consumidores para juzgar cobertura, defaults y unidades. |

Estos 8 archivos se suman a los 146 anteriores: **154 de 707** tienen ahora documentación individual; **553 continúan pendientes** en el CSV.

### Registro de revisión individual — décimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/CollectorRegistry.cpp` | 1–59 | Sin hallazgos en esta lectura. |
| `src/core/collectors/CollectorRegistry.hpp` | 1–30 | Sin hallazgos en esta lectura. |
| `src/core/collectors/CollectorStatus.cpp` | 1–57 | Sin hallazgos en esta lectura. |
| `src/core/collectors/CollectorStatus.hpp` | 1–33 | Sin hallazgos en esta lectura. |
| `src/core/collectors/ICollector.hpp` | 1–31 | Sin hallazgos en esta lectura. |
| `src/core/collectors/activity/ActivityModel.cpp` | 1–230 | Sin hallazgos en esta lectura. |
| `src/core/collectors/activity/ActivityModel.hpp` | 1–114 | Sin hallazgos en esta lectura. |
| `src/core/collectors/activityview/ActivityView.cpp` | 1–151 | Hallazgo medio: `isComplete()` interpreta `ended_ms > 0` como finalización; `addEvent()` asigna el timestamp del evento a `ended_ms`, por lo que un evento normal con timestamp positivo marca completa la actividad y `activeActivities()` la excluye (30–31, 85–96, 111–114). |
| `src/core/collectors/activityview/ActivityView.hpp` | 1–65 | Sin hallazgos en declaraciones. |
| `src/core/collectors/camera/CameraAdapter.cpp` | 1–338 | Hallazgo medio: `setCallback()` actualiza `callback_` bajo mutex, pero `emit()` consulta/invoca la misma `std::function` sin lock (106–108, 331–335); concurrentemente existe data race y comportamiento indefinido. |

Estos 10 archivos se suman a los 154 anteriores: **164 de 707** tienen ahora documentación individual; **543 continúan pendientes** en el CSV.

### Registro de revisión individual — undécimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `tests/core/collectors/service/diag_test.cpp` | 1–21 | Deficiencia de test: imprime el resultado de `start()` y datos del collector, pero siempre devuelve 0 (12–20); una falla de inicio o de recolección no hace fallar el proceso de test. |
| `tests/core/collectors/service/enum_test.cpp` | 1–29 | Deficiencia de test: ignora el resultado de la primera llamada de tamaño y la segunda enumeración; falla de enumeración tras abrir SCM se informa en stdout/stderr pero devuelve 0 (12–17, 28). |

Estos 2 archivos se suman a los 164 anteriores: **166 de 707** tienen ahora documentación individual; **541 continúan pendientes** en el CSV.

### Registro de revisión individual — duodécimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `tests/core/collectors/camera/Phases30_33Tests.cpp` | 1–520 | Cobertura débil: `test_cam_metadata_only` solo verifica el texto de `action`, no que el evento no contenga otros datos (107–116). |
| `tests/core/collectors/circuit/Phases23_26Tests.cpp` | 1–508 | Cobertura débil: half-open ignora resultado de `allowRequest` (107–120); test de PID reuse no crea ni comprueba reutilización de PID (225–237). |
| `tests/core/collectors/driver/driver_api_timing.cpp` | 1–39 | Error alto en test utilitario: trata `lpcbNeeded` (bytes) como cantidad de punteros al iterar `bases`, fuera del tamaño del vector (17–24, 31–35). |
| `tests/core/collectors/driver/driver_timing.cpp` | 1–47 | Riesgo de compilación: usa `std::vector` sin incluir `<vector>` directamente (16); además presenta bytes requeridos como si fueran cantidad de elementos (18–20). |
| `tests/core/collectors/driver/name_check.cpp` | 1–48 | Diagnóstico sin aserciones ni resultado pass/fail; ignora resultados del Registro y `EnumDeviceDrivers`, de modo que fallos pueden parecer resultado vacío válido (10–47). |
| `tests/core/collectors/failureinject/Phases45_49Tests.cpp` | 1–1069 | Cobertura débil: múltiples casos de funciones críticas se reducen a `ASSERT_TRUE(true)` (550–557, 587–604, 617–619, 657–676, 701–703, 740–763); otras pruebas solo revisan condiciones preliminares, no cuarentena/correlación/redacción efectiva (505–516, 560–578, 817–827); benchmark mide `isValid()` y umbral fijo, no pipeline (765–776). |
| `tests/core/collectors/filesystem/FilesystemScopeTests.cpp` | 1–676 | Cobertura débil: test del límite no excede el límite (385–398); el de loop no crea enlace cíclico (372–381); test llamado symlink/inode solo repite ruta textual (487–518). |
| `tests/core/collectors/filesystem/FilesystemTests.cpp` | 1–785 | Cobertura débil: SHA-256 solo comprueba longitud/repetibilidad, no vector conocido (354–370); path normalization verifica `weakly_canonical`, no collector (560–566); integración usa sleeps fijos, no comprueba `start()` y permite un solo evento para crear/borrar (432–467, 471–512, 516–554); benchmarks sin umbral (615–648). |

Estos 8 archivos se suman a los 166 anteriores: **174 de 707** tienen ahora documentación individual; **533 continúan pendientes** en el CSV.

### Registro de revisión individual — decimotercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/app/input/DevShell.cpp` | 1–162 | Riesgo bajo: la consola agrega comandos y resultados a `history` sin límite (23–103, 139), así que su uso continuado puede hacer crecer memoria sin cota. Hallazgo bajo: ignora el retorno de `GlobalMemoryStatusEx` y muestra campos como válidos si la consulta falla (68–73). |
| `Monix/Monix/src/native/app/input/HitTest.cpp` | 1–129 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/app/input/KeyDown.cpp` | 1–147 | Sin hallazgos confirmados en esta lectura; límites de índice se cotejaron localmente en el método, pero no se infiere contrato de menús externo. |
| `Monix/Monix/src/native/app/input/MouseInput.cpp` | 1–197 | Sin hallazgos confirmados en esta lectura. |

Estos 4 archivos se suman a los 174 anteriores: **178 de 707** tienen ahora documentación individual; **529 continúan pendientes** en el CSV.

### Registro de revisión individual — decimocuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/camera/CameraAdapter.hpp` | 1–129 | Riesgo bajo, no confirmado: usa `std::atomic` sin incluir `<atomic>` directamente (126); compilación dependería de inclusiones transitivas. |
| `src/core/collectors/circuit/CircuitBreaker.cpp` | 1–212 | Hallazgos medios: `allowRequest` lee `config_.enabled` antes del mutex mientras `setConfig` escribe con lock (63–66, 85–88), posible data race; `emit` llama callback con mutex mantenido (88–95, 133–145, 208), callback reentrante puede provocar deadlock. |
| `src/core/collectors/circuit/CircuitBreaker.hpp` | 1–101 | Sin hallazgos en esta lectura. |
| `src/core/collectors/config/ConfigCollector.cpp` | 1–460 | Hallazgos medios: seguimiento de claves mezcla identidades de Run/RunOnce usando `key_path = vname` (247, 355); enumeración vacía ante errores de apertura del registro puede interpretarse como eliminaciones (175, 204, 236, 262, 297, 322, 396–412); ventana de deduplicación cero causa división por cero y el set no se limpia (433–436); callback se escribe bajo lock y se lee sin él (48–50, 456); `takeSnapshot` lee `config_` sin lock mientras `setConfig` lo escribe (53–55, 344–349); no llama `enumerateDriversConfig` aunque existe `track_drivers` (290, 342–350). |
| `src/core/collectors/config/ConfigCollector.hpp` | 1–101 | Riesgo medio: `config()` devuelve referencia a `config_` sin proteger su vida/lectura frente a `setConfig` concurrente (54; implementación relacionada: `.cpp:53–58`). |
| `src/core/collectors/config/ConfigTypes.cpp` | 1–113 | Sin hallazgos en esta lectura. |
| `src/core/collectors/config/ConfigTypes.hpp` | 1–79 | Sin hallazgos en esta lectura. |
| `src/core/collectors/context/DetectionContext.cpp` | 1–137 | Sin hallazgos en esta lectura. |
| `src/core/collectors/context/DetectionContext.hpp` | 1–157 | Sin hallazgos en esta lectura. |
| `src/core/collectors/correlation/EventCorrelation.cpp` | 1–251 | Hallazgo medio: `addEvent` sobrescribe mapa por ID y añade índices sin retirar asociaciones previas; reinsertar ID puede dejar duplicados/referencias obsoletas (39–54). Riesgo de compilación bajo: usa `std::numeric_limits` sin incluir `<limits>` directamente (165–175), puede depender de inclusión transitiva. |

Estos 10 archivos se suman a los 178 anteriores: **188 de 707** tienen ahora documentación individual; **519 continúan pendientes** en el CSV.

### Registro de revisión individual — decimoquinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/external/ExternalObservation.hpp` | 1–144 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/failureinject/FailureInjector.cpp` | 1–209 | Hallazgo medio: `executeInjection` mantiene `mu_` al invocar `error_callback_`; callback reentrante puede deadlockear (154, 190–191). Incertidumbre: el simulador marca muchas inyecciones como `Recovered` sin ejecutar recuperación real (197–203), posiblemente comportamiento deliberado. |
| `src/core/collectors/failureinject/FailureInjector.hpp` | 1–136 | Sin hallazgos confirmados. |
| `src/core/collectors/filesystem/FilesystemCoalescer.cpp` | 1–67 | Sin hallazgos confirmados. |
| `src/core/collectors/filesystem/FilesystemCoalescer.hpp` | 1–29 | Sin hallazgos confirmados. |
| `src/core/collectors/filesystem/FilesystemCollector.cpp` | 1–202 | Incertidumbres: watcher puede arrancar con configuración vacía (39–53, 176–199); callback/config se leen y escriben sin sincronización local (72–73, 96–109). El impacto depende de contratos/configuración fuera del archivo. |
| `src/core/collectors/filesystem/FilesystemCollector.hpp` | 1–52 | Sin hallazgos confirmados. |
| `src/core/collectors/filesystem/FilesystemDeduplicator.cpp` | 1–44 | Hallazgo medio: entradas vencidas no se eliminan automáticamente; claves únicas acumuladas hacen crecer `entries_` durante la operación (14–25, 34–36). |
| `src/core/collectors/filesystem/FilesystemDeduplicator.hpp` | 1–32 | Sin hallazgos confirmados. |
| `src/core/collectors/filesystem/FilesystemHasher.cpp` | 1–116 | Hallazgos: fallo de lectura tras bytes parciales puede finalizar hash del prefijo como resultado aparentemente válido (76–89); longitud `size_t` se convierte a `ULONG` sin comprobar rango (32–34), truncando archivos grandes en Windows de 64 bits. |

Estos 10 archivos se suman a los 188 anteriores: **198 de 707** tienen ahora documentación individual; **509 continúan pendientes** en el CSV.

### Registro de revisión individual — decimosexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `tests/core/collectors/health/HealthTests.cpp` | 1–578 | Debilidad baja: mínimos `>=` permiten notificaciones duplicadas sin fallar (199–200, 277). Sin error real confirmado en esta lectura. |
| `tests/core/collectors/process/ProcessCollectorTests.cpp` | 1–923 | Debilidades bajas: comparaciones unsigned con cero siempre verdaderas (261, 274, 287); varias pruebas no verifican evento (455, 483, 681, 715), y las pruebas de start/terminate ignoran si `CreateProcessW` tuvo éxito (668–681, 702–715). |
| `tests/core/collectors/ruleengine/Phases40_44Tests.cpp` | 1–797 | Debilidad baja: dos condiciones se configuran pero la aserción exige solo un resultado (120–143); pruebas de rendimiento/estrés dependen de límites temporales sensibles al entorno (479–560, 591–620, 640–683). |
| `tests/core/collectors/script/ScriptCollectorTests.cpp` | 1–839 | Debilidad baja: `test_unknown_interpreter_ignored` solo comprueba una llamada al callback, no clasificación `Other` anunciada (354–371). |
| `tests/core/collectors/sensor/SensorCollectorTests.cpp` | 1–540 | Debilidad baja: `test_collector_poll` solo comprueba el bool de retorno, no resultado/efecto (422–427). |
| `tests/core/collectors/service/ServiceCollectorTests.cpp` | 1–396 | Debilidad baja: `test_collector_events_emitted` exige solo que contador no disminuya; pasa aunque no emita eventos (205–211). |

Estos 6 archivos se suman a los 198 anteriores: **204 de 707** tienen ahora documentación individual; **503 continúan pendientes** en el CSV.

### Registro de revisión individual — decimoséptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/app/input/CoreMonitorInput.cpp` | 1–351 | Sin hallazgo confirmado en la lectura de este archivo. La acción rotulada “SCRAM REAL” se limita a estado/log/toast en este archivo (120–140); no se atribuye un defecto sin conocer si la activación se realiza en otro componente. |
| `Monix/Monix/src/native/app/input/SettingsInput.cpp` | 1–499 | Brecha de manejo de errores, severidad baja: importación ignora errores de creación/copia y continúa con rescan (294–302); borrado ignora error de `remove` y limpia selección/rescan (314–320, 421–427); apertura del explorador ignora retorno de `ShellExecuteW` (329). El usuario no recibe señal de fallo en estas rutas. |

Estos 2 archivos se suman a los 204 anteriores: **206 de 707** tienen ahora documentación individual; **501 continúan pendientes** en el CSV.

### Registro de revisión individual — decimoctavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/app/lifecycle/WindowEvents.cpp` | 1–51 | Sin hallazgos confirmados en esta lectura. Las funciones reciben parámetros conforme a los mensajes Win32 que atienden; no clasifico la falta de guards de esos parámetros como defecto aislado. |

Este archivo se suma a los 206 anteriores: **207 de 707** tienen ahora documentación individual; **500 continúan pendientes** en el CSV.

### Registro de revisión individual — decimonoveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/app/lifecycle/DemoLogs.cpp` | 1–79 | Hallazgo bajo de UX/funcionalidad: genera 20 entradas con selección modular que puede repetir elementos; no garantiza cubrir todos los tipos aunque el toast lo afirma (71–78). |
| `Monix/Monix/src/native/app/lifecycle/DemoLogs.hpp` | 1–5 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/app/lifecycle/PaintFrame.cpp` | 1–48 | Hallazgo bajo de medición: los campos `frameRenderMs`/`framePresentMs` no particionan de forma consistente el trabajo del render OpenGL y fallback GDI (40–46); depende de que se espere esa separación semántica. |
| `Monix/Monix/src/native/app/lifecycle/RendererBootstrap.cpp` | 1–359 | Hallazgo medio: con readback vacío o `beginFrame()` fallido, no presenta frame, pero incrementa contador y devuelve `true` (269–313, 330–332), impidiendo fallback del caller. Hallazgo bajo-mediano: marca disponibilidad antes de completar init/preset; fallos posteriores no reintentan por retornos tempranos (18–19, 53–54, 89–109). Incertidumbre: tamaño de readback múltiplo de 4 (292, 300–303). |
| `Monix/Monix/src/native/app/lifecycle/RendererBootstrap.hpp` | 1–7 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/app/lifecycle/ViewportAnim.cpp` | 1–100 | Riesgo medio, condicional: lee `config_` sin `configMutex_` (30–32, 69, 78–82); si otro hilo escribe esos escalares concurrentemente, hay data race y UB; no se demuestra concurrencia en este archivo. |

Estos 6 archivos se suman a los 207 anteriores: **213 de 707** tienen ahora documentación individual; **494 continúan pendientes** en el CSV.

### Registro de revisión individual — vigésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/OpenGlState.hpp` | 1–45 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/RenderState.hpp` | 1–53 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/api/RendererTypes.hpp` | 1–52 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/api/ShaderRenderer.cpp` | 1–680 | Hallazgo medio: `setParameter` modifica `parameters_`, pero `render` no consulta ni pasa esos valores al backend (306–318); configuración de parámetro no afecta el render en la implementación auditada. |
| `Monix/Monix/src/native/renderer_vk/api/ShaderRenderer.hpp` | 1–88 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/compiler/CompiledPreset.hpp` | 1–36 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/compiler/ShaderCache.cpp` | 1–389 | Hallazgos medios: `serialize` no escapa strings JSON y parser termina en comilla sin procesar escapes (18–26, 42–51); valores con comillas/backslashes pueden corromper manifiesto. Cálculo de tamaño para expulsión suma solo `.spv`, aunque también borra reflexión/manifiesto (337, 348–355), subestimando uso de caché. |
| `Monix/Monix/src/native/renderer_vk/compiler/ShaderCache.hpp` | 1–97 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/compiler/ShaderReflection.cpp` | 1–319 | Hallazgos medios: tamaño/offset de miembros uniformes usa solo tipo y descarta longitud de array (69–76, 87–95); `fromSlangJson` no interpreta JSON y aun así marca `fallbackSourceReflection=false` si no está vacío (310–316). |
| `Monix/Monix/src/native/renderer_vk/compiler/ShaderReflection.hpp` | 1–70 | Sin hallazgos en esta lectura. |

Estos 10 archivos se suman a los 213 anteriores: **223 de 707** tienen ahora documentación individual; **484 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimoprimer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/filesystem/FilesystemHasher.hpp` | 1–17 | Sin hallazgos. |
| `src/core/collectors/filesystem/FilesystemScope.cpp` | 1–298 | Hallazgos: ignora `max_entries_per_directory` (231–235); cuenta visitas repetidas contra límites (85–96); filtros sensibles a mayúsculas en Windows (134–157); `HiddenFilePolicy::Auto` siempre incluye (191–201; intención no determinada); exclusión temporal compara prefijo sin límite de componente (274–275); `HiddenFilePolicyFromString(nullptr)` sería indefinido si se permite null (24–29; contrato incierto). |
| `src/core/collectors/filesystem/FilesystemScope.hpp` | 1–80 | Sin hallazgo independiente; el límite por directorio no aplicado está en `.cpp`. |
| `src/core/collectors/filesystem/FilesystemTypes.cpp` | 1–93 | Incertidumbre: `FileHashModeFromString()` construye `std::string` desde puntero sin guard null (61–62); contrato no establecido. |
| `src/core/collectors/filesystem/FilesystemTypes.hpp` | 1–86 | Sin hallazgos. |
| `src/core/collectors/filesystem/FilesystemWatcher.cpp` | 1–435 | Hallazgos altos: ignora `ERROR_IO_PENDING` y puede reutilizar `OVERLAPPED`/buffer antes de completar I/O (222–240); `stop()` cierra handles antes de join (170–185); no activa subtree pese a `recursive` (222–225). Hallazgos medios: callback bajo lock y `setCallback` sin sincronización (20–21, 246–250, 430–431); clasifica archivo/directorio por extensión (255–256, 275–291); informa `FileNameLength` como tamaño (381); modificación de directorio como creación (393–395); índices de handles y rutas divergen si falla apertura de una ruta anterior (235–238). Incertidumbre: renombrados se reportan separados (397–405), sin contrato para emparejarlos. |
| `src/core/collectors/filesystem/FilesystemWatcher.hpp` | 1–74 | Sin hallazgos independientes. |
| `src/core/collectors/forensic/ForensicMode.cpp` | 1–234 | Hallazgo medio: `memory_limit_mb * 1024 * 1024` puede desbordarse para valores grandes (221), haciendo que el control de límite acepte consumo superior al configurado. |
| `src/core/collectors/forensic/ForensicMode.hpp` | 1–95 | Sin hallazgos. |
| `src/core/collectors/forensic/HashIntegrity.cpp` | 1–303 | Hallazgos medios: `computeHash` y `computeHashChunked` invocan callbacks manteniendo `mu_`, posible deadlock reentrante (197–212, 230–247, 296–300); conversiones de bytes/chunk a `ULONG` sin validar rango (126, 162). Comportamiento con intención incierta: `shouldHash` siempre false para `OnDemand`/`Suspicious` e ignora ruta (100–106). |

Estos 10 archivos se suman a los 223 anteriores: **233 de 707** tienen ahora documentación individual; **474 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimosegundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/forensic/HashIntegrity.hpp` | 1–114 | Sin hallazgos confirmados. |
| `src/core/collectors/health/CollectorHealth.cpp` | 1–112 | Riesgo medio de data race: `setCallback` escribe `callback_` bajo `mu_`, pero `emitHealth` la lee/ejecuta sin lock (10–12, 99–108). |
| `src/core/collectors/health/CollectorHealth.hpp` | 1–54 | Sin hallazgos confirmados. |
| `src/core/collectors/health/HealthTypes.cpp` | 1–105 | Sin hallazgos confirmados. |
| `src/core/collectors/health/HealthTypes.hpp` | 1–83 | Sin hallazgos confirmados. |
| `src/core/collectors/health/ObservationGap.cpp` | 1–156 | Hallazgos medios: callback `emitGap` puede reentrar mientras `collectorStarted` mantiene mutex (29–57, 52, 129–140); callback de salud escrito con lock pero leído sin él (10–18, 144–152); rama `Failed` inalcanzable por transiciones expuestas (34–36). |
| `src/core/collectors/health/ObservationGap.hpp` | 1–66 | Sin hallazgos independientes. |
| `src/core/collectors/health/RestartPolicy.cpp` | 1–134 | Riesgo medio/alto: `isValid()` deja pasar NaN; constructor y `setConfig` no validan, y el backoff puede convertir NaN a `int64_t` (8–13, 38–43, 51–57). Incertidumbre semántica: `restartCount()` cuenta fallos incluso con reinicio deshabilitado/rechazado (63–64, 103–108). |
| `src/core/collectors/health/RestartPolicy.hpp` | 1–78 | Sin hallazgos confirmados. |
| `src/core/collectors/inspector/EventInspector.cpp` | 1–138 | Sin hallazgos confirmados. |

Estos 10 archivos se suman a los 233 anteriores: **243 de 707** tienen ahora documentación individual; **464 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimotercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `tests/core/collectors/snapshot/SnapshotEngineTests.cpp` | 1–419 | Debilidad baja: `test_snapshot_not_realtime` acepta cualquiera de tres orígenes y no ejercita polling/distinción anunciada (326–335). |
| `tests/core/collectors/storage/Phases34_39Tests.cpp` | 1–615 | Debilidades bajas: pruebas de corrupción/recovery no ejecutan esos escenarios (118–136); prueba volumen acepta cero eventos (89); timeline comprueba orden solo del primer par (465–478). Defecto moderado del test: indexa `visible[0]` sin comprobar vector no vacío (355–368). |
| `tests/core/collectors/storage/StorageCollectorTests.cpp` | 1–816 | Debilidad baja: `test_enumerate_volumes` exige que el host tenga unidad `C:` (467–485), dependencia ambiental no portable. |
| `tests/core/collectors/storm/Phases27_29Tests.cpp` | 1–525 | Debilidades bajas: prueba fatal no verifica veredicto Fatal (198–204); tormenta no comprueba pérdidas/límite de cola (110–125); cuarentena acepta cero (217–229); agregación no verifica agrupar cinco eventos (247–260); poll no comprueba un evento de cada adaptador (430–442). |
| `tests/core/collectors/usersession/UserSessionCollectorTests.cpp` | 1–528 | Debilidades bajas: prueba de sesión consola solo busca cualquiera activa (225–241); polling permite incremento (313–325); correlación solo valida IDs (358–371); comparación duplicada (374–384); callback solo cuenta llamadas, no argumentos (330–345). Moderada: test de permiso denegado no simula denegación (406–415). |

Estos 5 archivos se suman a los 243 anteriores: **248 de 707** tienen ahora documentación individual; **459 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimocuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/Collectors.cpp` | 1 | Archivo de una línea sin lógica; sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/Collectors.hpp` | 1–57 | Sin hallazgos. |
| `Monix/Monix/src/native/telemetry/PipelineOrchestrator.hpp` | 1–134 | Sin hallazgos confirmados en declaración/contrato. |
| `Monix/Monix/src/native/telemetry/Snapshot.hpp` | 1–462 | Sin hallazgos confirmados en la estructura de snapshot. |
| `Monix/Monix/src/native/telemetry/TelemetryBaselines.hpp` | 1–209 | Sin hallazgos confirmados. |
| `Monix/Monix/src/native/telemetry/TelemetryBridge.hpp` | 1–151 | Incertidumbre de compilación: usa `strlen` sin incluir directamente `<cstring>`/`<string.h>` (101); podría depender de inclusión transitiva. |
| `Monix/Monix/src/native/telemetry/TelemetryEvents.hpp` | 1–237 | Hallazgo medio: tras pasar a `Degraded`, un éxito pone a cero fallos, pero solo restaura estado desde `Stale` o `Error`, pudiendo quedar degradado indefinidamente (72–77, 89). Incertidumbre: resta timestamps unsigned asumiendo monotonicidad (67–69). |
| `Monix/Monix/src/native/telemetry/collectors/audio/AudioCollector.cpp` | 1–113 | Hallazgos: SCM se abre con derecho `SC_MANAGER_QUERY_LOCK_STATUS`, insuficiente para `OpenServiceW` con `SC_MANAGER_CONNECT` (97–102); actualiza `audioSystemMuted` pero no `audioMasterMuted` (28–33; campos del snapshot). |
| `Monix/Monix/src/native/telemetry/collectors/audio/AudioCollector.hpp` | 1–9 | Sin hallazgos. |
| `Monix/Monix/src/native/telemetry/collectors/fs/FilesystemCollector.cpp` | 1–179 | Hallazgos medios: ADS se cuenta por nombre de stream sin comprobar `StreamSize` (45–57, 176); etiqueta/serial/dirty bit se consultan siempre en `C:\`, no en volumen real del sistema (126–139). |

Estos 10 archivos se suman a los 248 anteriores: **258 de 707** tienen ahora documentación individual; **449 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimoquinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/correlation/EventCorrelation.hpp` | 1–87 | Sin hallazgos en esta lectura. |
| `src/core/collectors/device/DeviceCollector.cpp` | 1–257 | Hallazgos medios: `max_devices == 0` puede borrar `begin()` de log vacío (192–195); `dedup_window_ms == 0` divide por cero (218); estado/callback/métricas accedidos sin sincronización coherente (32–58, 135–137, 197–199); `dedup_keys_` crece sin purga (202–240). Los riesgos de data race dependen de concurrencia. |
| `src/core/collectors/device/DeviceCollector.hpp` | 1–84 | Sin hallazgos en esta lectura. |
| `src/core/collectors/device/DeviceTypes.cpp` | 1–222 | Hallazgo condicional medio: mapeos `class_01`/`class_04`/`class_06` serían incorrectos si esos sufijos representan códigos estándar USB (51–63). |
| `src/core/collectors/device/DeviceTypes.hpp` | 1–89 | Sin hallazgos en esta lectura. |
| `src/core/collectors/driver/DriverCollector.cpp` | 1–327 | Hallazgos medios: `Start` se usa como estado actual y dispositivos no enumerados pueden seguir en `Running` (130–135, 229–238); error al abrir clave se confunde con lista vacía y puede emitir `Unloaded` para todos (96–98, 244–283); versión permanece vacía pese a abrir Enumerations (168–179); dedup window cero divide por cero (302–303); flags track remapean tipos en lugar de suprimir eventos (312–316). |
| `src/core/collectors/driver/DriverCollector.hpp` | 1–72 | Sin hallazgos en esta lectura. |
| `src/core/collectors/driver/DriverTypes.cpp` | 1–59 | Sin hallazgos en esta lectura. |
| `src/core/collectors/driver/DriverTypes.hpp` | 1–53 | Sin hallazgos en esta lectura. |
| `src/core/collectors/external/ExternalObservation.cpp` | 1–223 | Riesgo alto condicional: `poll()` retiene puntero crudo fuera del lock, posible use-after-free concurrente con unregister/clear (118–130). Riesgos medios condicionales: métodos de adapters/callbacks llamados bajo lock pueden deadlockear por reentrada (78–113, 206–220); callback actualizado con lock pero leído sin lock (58–61, 132–135). |

Estos 10 archivos se suman a los 258 anteriores: **268 de 707** tienen ahora documentación individual; **439 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimosexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/MonixApp.cpp` | 1–406 | Riesgo medio condicional: combinación de `privateFontLoaded_`, lista no vacía e índice de fuente negativo puede acceder fuera de rango (214–221). Riesgos bajos: no distingue `GetMessageW == -1` de terminación normal (381–386); operaciones `filesystem` de shader pueden lanzar durante arranque (170–180). |
| `Monix/Monix/src/native/MonixApp.hpp` | 1–388 | Riesgo bajo de autosuficiencia: usa `std::array` sin incluir `<array>` directamente (288, 298), posible dependencia transitiva. |
| `Monix/Monix/src/native/TelemetryInternal.hpp` | 1–27 | Riesgo medio de memoria: no valida éxito/longitud devuelta por `GetTempPathA` antes de construir `std::string` desde el buffer (20–22); en rutas demasiado largas podría faltar terminador. |
| `Monix/Monix/src/native/TelemetryThread.cpp` | 1–35 | Riesgo medio condicional: en `WM_NCCREATE` convierte y dereferencia `lpCreateParams` sin null-check (22–26). |
| `Monix/Monix/src/native/app/actions/Hotkeys.cpp` | 1–147 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/app/actions/TaskActions.cpp` | 1–226 | Hallazgos medios: comprobar ruta consultada no liga identidad a proceso antes de actuar, por posible reutilización del PID (73–104); `std::clamp` puede recibir límites invertidos con rectángulo menor que menú (46–47). Riesgo bajo: vacía portapapeles antes de `GlobalLock` y no comprueba `SetClipboardData`, posible portapapeles borrado/fuga y éxito falso (109–123, 165). |
| `Monix/Monix/src/native/app/bootstrap/AppConstants.hpp` | 1–19 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/app/bootstrap/CliParser.cpp` | 1–33 | Riesgo bajo de validación: parámetros ausentes se ignoran; `_wtoi` no diferencia texto inválido de cero ni rechaza negativos explícitamente (15–27). |
| `Monix/Monix/src/native/app/bootstrap/CliParser.hpp` | 1–22 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/app/input/CharInput.cpp` | 1–57 | Riesgo bajo Unicode: edita texto UTF-16 por unidad `wchar_t`, retroceso puede dejar sustituto incompleto (5–11, 22–29). Riesgo bajo condicional: tema Core Monitor retorna antes de procesar `HandleShaderSearchChar` (39–53). |

Estos 10 archivos se suman a los 268 anteriores: **278 de 707** tienen ahora documentación individual; **429 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimoséptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/inspector/EventInspector.hpp` | 1–89 | Sin hallazgos confirmados. |
| `src/core/collectors/integrity_storage/IntegrityStorage.cpp` | 1–134 | Hallazgo bajo: al marcar `Missing`, `verifyAll` no actualiza `verified_at_ms` (95–101). |
| `src/core/collectors/integrity_storage/IntegrityStorage.hpp` | 1–69 | Sin hallazgos confirmados. |
| `src/core/collectors/livestream/LiveStream.cpp` | 1–161 | Hallazgo medio: invoca callback manteniendo `mu_`, posible deadlock reentrante (44–60). Hallazgo bajo: expand/collapse solo actualizan `visible_`; reconstruir filtro desde `events_` pierde estado de expansión (64–79, 97–115). Incertidumbre: pause/resume/follow cambian estado, pero no detienen entrega (82–95). |
| `src/core/collectors/livestream/LiveStream.hpp` | 1–91 | Sin hallazgos confirmados. |
| `src/core/collectors/network/NetworkCollector.cpp` | 1–283 | Hallazgos medios: claves dedup omiten interfaz/métrica/protocolo y colisionan eventos distintos (121–137, 142–160); ventanas discretas fallan cerca de límites (261–273); claves antiguas no se purgan durante ejecución (42, 51, 261–273). Hallazgo bajo: `isDefault()` acepta destino vacío aunque `isValid()` lo invalida (151–156). Riesgos de concurrencia en callback/estructuras, condicionales al uso concurrente (35–60, 150–181, 276–279). |
| `src/core/collectors/network/NetworkCollector.hpp` | 1–89 | Sin hallazgos confirmados. |
| `src/core/collectors/network/NetworkTypes.cpp` | 1–188 | Hallazgo medio: `ConnectionStateName` y `ConnectionStateFromName` no son inversos para estados como `SynSent`/`SYN_SENT` (73–105). |
| `src/core/collectors/network/NetworkTypes.hpp` | 1–134 | Sin hallazgos confirmados. |
| `src/core/collectors/noise/NoiseControl.cpp` | 1–181 | Hallazgos medios: evento inválido incrementa filtered pero devuelve `Pass`, contradiciendo contadores/verdict (71–75, 167–169); políticas Coalescing/Aggregation/Backpressure/Priority no ejecutan acción en `evaluate` (10–18, 94–109). |

Estos 10 archivos se suman a los 278 anteriores: **288 de 707** tienen ahora documentación individual; **419 continúan pendientes** en el CSV.

### Registro de revisión individual — vigesimoctavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/noise/NoiseControl.hpp` | 1–128 | Hallazgo de portabilidad/autosuficiencia: usa `std::atomic` sin incluir `<atomic>` directamente (3–8, 114–115); puede depender de inclusiones transitivas. |
| `src/core/collectors/process/ProcessCollector.cpp` | 1–214 | Riesgos de concurrencia condicionales: callback se ejecuta bajo `mu_` y puede provocar deadlock reentrante (127–150); getters leen contenedores sin el mutex y `setCallback()` compite con su lectura (75, 84, 92, 96, 132–150). Hallazgo funcional: `STILL_ACTIVE` no significa proceso suspendido (180). |
| `src/core/collectors/process/ProcessCollector.hpp` | 1–74 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/process/ProcessIdentity.cpp` | 1–59 | Hallazgo de identidad: la composición de `creation_time_ms` pierde 16 bits al desplazarla 32 posiciones dentro de 64 bits (16–18); puede colisionar para el mismo PID con fechas separadas por múltiplos de 2^32 ms. |
| `src/core/collectors/process/ProcessIdentity.hpp` | 1–45 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/process/ProcessSnapshot.cpp` | 1–349 | Hallazgo funcional: `detectArch()` detecta la arquitectura del colector, no necesariamente la del proceso objetivo (144, 214). Incertidumbre: `currentProcessInfo()` usa nombre e identidad sintéticos (308–319); no se determinó si es helper de pruebas. |
| `src/core/collectors/process/ProcessSnapshot.hpp` | 1–51 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/process/ProcessTypes.cpp` | 1–71 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/process/ProcessTypes.hpp` | 1–78 | Sin hallazgos confirmados en esta lectura. |
| `src/core/collectors/quarantine/QuarantineIntegration.cpp` | 1–231 | Robustez: `setConfig()` no valida límites cero que pueden llevar a `erase(begin())` en contenedores vacíos (46–47, 80–82, 133–146). Riesgo de concurrencia condicional: setters protegen callbacks, pero `validate()`/`quarantine()` los leen sin sincronización (68–77, 112–113, 163–164). |

### Registro de revisión individual — vigesimonoveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/logging/export/LogExport.cpp` | 1–98 | Riesgo condicional de carrera: lecturas de `state_.session.id` antes de `stateMutex_` (32, 64); depende de si el estado puede cambiar concurrentemente. |
| `Monix/Monix/src/native/logging/export/LogExport.hpp` | 1–10 | Posible inconsistencia de API: declara funciones libres que no coinciden a primera vista con los métodos definidos por sus `.cpp` (7–8); no se confirma fallo de enlace sin inspeccionar adaptadores externos. |
| `Monix/Monix/src/native/logging/history/HistoryAppend.cpp` | 1–34 | Sin defecto confirmado; posible inconsistencia con la API declarada en el encabezado. |
| `Monix/Monix/src/native/logging/history/HistoryAppend.hpp` | 1–10 | Posible inconsistencia de API: declara `AppendHistoryPoint` (8); el resultado de enlace depende de implementaciones/adaptadores no inspeccionados. |
| `Monix/Monix/src/native/logging/history/LogHistoryLoader.cpp` | 1–154 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/logging/history/LogHistoryLoader.hpp` | 1–5 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/logging/notify/Notifications.cpp` | 1–41 | Sin defecto confirmado; posible inconsistencia de API con el encabezado. |
| `Monix/Monix/src/native/logging/notify/Notifications.hpp` | 1–13 | Posible inconsistencia de API: declara `QueueNotification`/`SetToast` (10–11); no se confirma fallo sin verificar otros adaptadores. |
| `Monix/Monix/src/native/logging/sound/SoundEffects.cpp` | 1–69 | Riesgo condicional de carrera: lectura de `config_.soundEnabled` sin `configMutex_` (44); depende de modificaciones concurrentes. |
| `Monix/Monix/src/native/logging/sound/SoundEffects.hpp` | 1 | Sin hallazgos en esta lectura. |

En estos diez archivos no se confirmaron defectos funcionales autónomos. Las posibles discrepancias entre declaraciones y definiciones se registran como incertidumbre, no como incompatibilidad probada.

### Registro de revisión individual — trigésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/core/FileUtils.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/StringUtils.hpp` | 1–37 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/TextUtils.cpp` | 1–425 | Validación: conversiones numéricas aceptan prefijos y sufijos no numéricos no consumidos; `stoul` puede aceptar `-1` (197–217). Robustez: `BuildBar` puede pasar límite negativo a `std::clamp` y convierte valores no finitos/fuera de rango a `int` sin validación (341). |
| `Monix/Monix/src/native/core/TextUtils.hpp` | 1–55 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/Types.hpp` | 1–67 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/anomaly/AnomalyDetector.hpp` | 1–331 | Atribución: el historial se indexa por PID y permanece tres ticks; si el sistema reutiliza el PID, el proceso nuevo puede heredar temporalmente muestras del anterior (270–275, 305–311). La relevancia depende del intervalo de sondeo. |
| `Monix/Monix/src/native/core/snapshot/AudioState.hpp` | 1–39 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/snapshot/CpuState.hpp` | 1–60 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/snapshot/DisplayState.hpp` | 1–21 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/snapshot/FilesystemState.hpp` | 1–30 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — trigésimo primer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/core/snapshot/GpuState.hpp` | 1–24 | Sin hallazgos confirmados; los contratos de valores por defecto quedan por cotejar con consumidores. |
| `Monix/Monix/src/native/core/snapshot/HardwareBoardState.hpp` | 1–33 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/KernelState.hpp` | 1–30 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/MemoryState.hpp` | 1–29 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/NetworkState.hpp` | 1–44 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/PowerState.hpp` | 1–36 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/ProcessTable.hpp` | 1–14 | Sin hallazgos confirmados; queda por cotejar el significado de sus valores por defecto. |
| `Monix/Monix/src/native/core/snapshot/RegistryState.hpp` | 1–20 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/ReliabilityState.hpp` | 1–38 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |
| `Monix/Monix/src/native/core/snapshot/SecurityState.hpp` | 1–27 | Sin hallazgos confirmados; quedan por cotejar invariantes/valores por defecto con consumidores. |

Los lotes 28–31 incorporan **40 archivos** a la cobertura anterior: **328 de 707** tienen ahora documentación individual y **379 siguen pendientes**. “Sin hallazgos” describe únicamente la lectura estática de ese archivo; no certifica integración, comportamiento en ejecución ni ausencia de defectos.

### Registro de revisión individual — trigésimo segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/quarantine/QuarantineIntegration.hpp` | 1–125 | Sin hallazgos en esta lectura. |
| `src/core/collectors/retention/RetentionPolicy.cpp` | 1–173 | Funcionalidad: no aplica límites `max_count`/`max_size_bytes`; solo ejecuta `retain` para `Delete`, pero contabiliza como removidos eventos no borrados (109–112). Incertidumbre: timestamps empatados podrían ampliar la eliminación (142–146), según semántica de `retain`. |
| `src/core/collectors/retention/RetentionPolicy.hpp` | 1–79 | API/funcionalidad: declara `Archive`, `Compact` y límites de conteo/tamaño que la implementación no aplica. |
| `src/core/collectors/ruleengine/RuleEngine.cpp` | 1–245 | Funcionalidad incompleta: la evaluación solo produce resultado para `GenerateAnalysis`; `IncreasePriority`, `TagEvent` y `LinkCorrelation` no tienen efecto (180). |
| `src/core/collectors/ruleengine/RuleEngine.hpp` | 1–144 | Sin hallazgos en esta lectura. |
| `src/core/collectors/script/ScriptCollector.cpp` | 1–119 | Robustez: con `max_events == 0`, la ruta de límite puede borrar `event_log_.begin()` de un vector vacío (109). Riesgo condicional de concurrencia: `callback_` se accede sin sincronización (45–46, 114–115). |
| `src/core/collectors/script/ScriptCollector.hpp` | 1–66 | Sin hallazgos en esta lectura. |
| `src/core/collectors/script/ScriptTypes.cpp` | 1–133 | Sin hallazgos en esta lectura. |
| `src/core/collectors/script/ScriptTypes.hpp` | 1–53 | Sin hallazgos en esta lectura. |
| `src/core/collectors/selfmonitor/SelfMonitor.cpp` | 1–266 | Calidad/telemetría: métricas agregadas creadas con `operator[]` no asignan `name` (145, 153, 161). Riesgo condicional de concurrencia: lectura de `total_recordings_` sin bloqueo (262–263). |

### Registro de revisión individual — trigésimo tercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/compiler/SlangCompiler.cpp` | 1–245 | Ciclo de vida del proceso: se ignora el resultado de `WaitForSingleObject`; al expirar el timeout el compilador puede seguir ejecutándose después de cerrar handles y reportar fallo (187–190). Incertidumbre: rutas de inclusión no incluidas explícitamente en la clave de caché (83–92, 165–166), dependiendo del registro de dependencias. |
| `Monix/Monix/src/native/renderer_vk/compiler/SlangCompiler.hpp` | 1–53 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/DebugNaming.hpp` | 1–81 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/Diagnostics.cpp` | 1–51 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/Diagnostics.hpp` | 1–37 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/FileSystem.cpp` | 1–51 | Manejo de errores: funciones de escritura devuelven éxito sin comprobar el estado del stream tras escribir (26–28, 38–39). |
| `Monix/Monix/src/native/renderer_vk/core/FileSystem.hpp` | 1–19 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/FrameContext.hpp` | 1–74 | Sin hallazgos confirmados. Incertidumbre: `canSubmit()` acepta `Recording`, pero la transición directa a `Submitted` no (41, 56–59); el contrato de la función no queda claro en el archivo. |
| `Monix/Monix/src/native/renderer_vk/core/Hash.hpp` | 1–39 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/Result.hpp` | 1–36 | Sin hallazgos confirmados en esta lectura. |

Los lotes 32–33 agregan **20 archivos**: **348 de 707** tienen documentación individual y **359 siguen pendientes** en el ledger. Las concurrencias y contratos no verificables sin integrar consumidores se mantienen identificados como condicionales o inciertos.

### Registro de revisión individual — trigésimo cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/selfmonitor/SelfMonitor.hpp` | 1–128 | Sin hallazgos en esta lectura. |
| `src/core/collectors/sensor/SensorCollector.cpp` | 1–250 | Riesgo de carrera confirmado en el código: `setCallback` escribe bajo `mu_`, mientras `emit` lee bajo otro mutex (48–50, 240–247). Hallazgos funcionales: lectura inicial no se agrega al seguimiento en ciertas condiciones (127–160); no se emite transición de `Critical` a `Warning` (175–186); `isDuplicate` no se usa antes de emitir (229–238). |
| `src/core/collectors/sensor/SensorCollector.hpp` | 1–72 | El mutex declarado para callback (65) no coincide con el usado por `setCallback`; hallazgo de sincronización documentado también en la implementación. |
| `src/core/collectors/sensor/SensorTypes.cpp` | 1–138 | Sin otro defecto confirmado en esta lectura. Incertidumbre compartida con el encabezado: `clear_threshold` no se consulta; depende de si debía ser configurable de forma independiente. |
| `src/core/collectors/sensor/SensorTypes.hpp` | 1–103 | Sin defecto confirmado. Incertidumbre: declara `clear_threshold` (58), no utilizado en `isBelowClear` según la implementación. |
| `src/core/collectors/service/ServiceCollector.cpp` | 1–279 | Hallazgos: `start()` ignora error de captura inicial (27–33); condiciones de carrera en callback/configuración por sincronización inconsistente y referencia no protegida (48–59, 95–119, 247–252, 274–275); transformaciones semánticas incorrectas de eventos cuando se desactivan filtros (262–267); divisor de deduplicación no valida cero (252); `include_description` no se aplica. |
| `src/core/collectors/service/ServiceCollector.hpp` | 1–78 | Configuración: `include_description` expuesto pero no aplicado por la implementación (29). |
| `src/core/collectors/service/ServiceTypes.cpp` | 1–112 | Sin hallazgos en esta lectura. |
| `src/core/collectors/service/ServiceTypes.hpp` | 1–78 | Sin hallazgos en esta lectura. |
| `src/core/collectors/snapshot/SnapshotEngine.cpp` | 1–174 | Riesgo de carrera en callback: `setCallback` sincroniza con `mu_`, pero `emit` lee sin bloqueo (9–11, 157–170). Incertidumbre: clasifica como `Completed` un resultado con errores y cero capturas (59–60); contrato no especificado. |

El lote 34 añade diez archivos: **358 de 707** están documentados individualmente; **349 continúan pendientes**. Los riesgos de concurrencia se refieren al acceso concurrente posible en la API y no se presentan como reproducidos en ejecución.

### Registro de revisión individual — trigésimo quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/collectors/fs/FilesystemCollector.hpp` | 1–11 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/fs/RegistryCollector.cpp` | 1–205 | Integridad: el fingerprint limita el recorrido a 128 valores, omite valores que devuelven `ERROR_MORE_DATA` y codifica los nombres usando solo el byte bajo de cada `wchar_t` (24–35, 111–112, 131); cambios omitidos/no ASCII pueden no alterar el hash. |
| `Monix/Monix/src/native/telemetry/collectors/fs/RegistryCollector.hpp` | 1–10 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/gpu/GpuDisplayCollector.cpp` | 1–117 | Estado obsoleto condicionado a reutilización del snapshot: campos no se reinician antes de las consultas y pueden conservar valores anteriores si una falla (44–57, 88–91, 96–99, 109–110). Incertidumbre: acceso a `bstrVal` sin comprobar tipo de variante (43–49), proveedor esperado suele devolver cadenas. |
| `Monix/Monix/src/native/telemetry/collectors/gpu/GpuDisplayCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/hw/HardwareBoardCollector.cpp` | 1–201 | Corrección: para WMI `VT_R4`, se lee `vt.dblVal` en vez de `vt.fltVal`, potencialmente interpretando incorrectamente el voltaje (135). |
| `Monix/Monix/src/native/telemetry/collectors/hw/HardwareBoardCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/network/NetworkCollectors.cpp` | 1–207 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/network/NetworkCollectors.hpp` | 1–15 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — trigésimo sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/RiskRule.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/risk/HeadlineGenerator.hpp` | 1–125 | Incertidumbre: conversión carácter a carácter de `char` a `wchar_t` puede corromper UTF-8 no ASCII (86); inclusión de `<cstring>` puede ser transitiva. |
| `Monix/Monix/src/native/scram/risk/RiskScorer.hpp` | 1–70 | Robustez: `SetMaxScore` acepta negativos, pero el valor se usa como límite superior de `std::clamp` con límite inferior cero, violando el orden requerido (31, 63). |
| `Monix/Monix/src/native/scram/risk/SeverityTracker.hpp` | 1–84 | Incertidumbre de configuración: setters aceptan umbrales cero/negativos que alteran la histéresis (39–40); el contrato no indica si son válidos. |
| `Monix/Monix/src/native/scram/rules/AudioMultimediaRule.cpp` | 1–238 | Detección/riesgo duplicado: latencia >100 ms también satisface umbral >50 ms, generando dos hallazgos y sumando dos veces el delta (86–91, 238–244). Etiqueta no respaldada: condición denominada “Buffer overrun” detecta bajada de latencia (94–101). |
| `Monix/Monix/src/native/scram/rules/AudioMultimediaRule.hpp` | 1–11 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/CpuIdentityRule.cpp` | 1–167 | Diagnósticos no respaldados por las métricas observadas: atribuye throttling a ratios kernel/usuario y “excursión de potencia” a temperatura >85 °C (78–96, 110–117), con riesgo de falsos hallazgos. |
| `Monix/Monix/src/native/scram/rules/CpuIdentityRule.hpp` | 1–11 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/CpuPressureRule.cpp` | 1–58 | Incertidumbre: salidas tempranas por cola inválida/excepción no reinician contadores (10–11); impacto depende de si deben interrumpir muestras consecutivas. |
| `Monix/Monix/src/native/scram/rules/CpuPressureRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — trigésimo séptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/ui/AppState.hpp` | 1–50 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/AppStateData.hpp` | 1–76 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/AppStateGroups.hpp` | 1–255 | Robustez baja e intención incierta: resta de tiempo unsigned puede desbordarse si `nowNs < windowStartNs` (179–180). |
| `Monix/Monix/src/native/ui/CoreMonitorTheme.hpp` | 1–347 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/FontManager.cpp` | 1–126 | Cambio de fuente: `LoadRuntimeAssets()` puede restaurar el índice inicial y deshacer `SwitchFont()` (14–31, 56–69). Gestión de recursos: en tema Core Monitor se carga la fuente dos veces, pero solo se conserva un booleano de estado (41, 68–69, 105–107). |
| `Monix/Monix/src/native/ui/FontManager.hpp` | 1–6 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/ThemeManifest.hpp` | 1–87 | Validación débil: cualquier archivo que se pueda abrir queda marcado `valid`, aunque esté vacío o sin secciones/campos reconocidos (77); intención de `valid` no especificada. |
| `Monix/Monix/src/native/ui/Win98AssetLoader.cpp` | 1–67 | Compatibilidad: `file.string()` depende de conversión estrecha de Windows y puede fallar con nombres Unicode no representables (17–18). Manejo de errores: devuelve bitmap aun si `LockBits` falla o no se copia la imagen (51–64). |
| `Monix/Monix/src/native/ui/Win98AssetLoader.hpp` | 1–12 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/Win98Theme.hpp` | 1–84 | Sin hallazgos en esta lectura. |

Los lotes 35–37 agregan **29 archivos**: **387 de 707** tienen documentación individual y **320 siguen pendientes**. Se mantienen aparte los riesgos dependientes del proveedor, de la reutilización de snapshots o de contratos de configuración no establecidos.

### Registro de revisión individual — trigésimo octavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/core/VulkanMemoryAllocator.hpp` | 1–180 | Errores de asignación/liberación: las nuevas asignaciones usan `usedSize` sin reutilizar huecos y pueden solapar una asignación viva (92, 128–135); `shutdown()` descarta bloques sin `vkFreeMemory` (47–51). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanOwnershipGraph.hpp` | 1–217 | Métricas incorrectas: los contadores no compensan reemplazos ni eliminaciones de nodos/aristas (42–52, 58–71). Incertidumbre de cabecera: uso de `std::string`/`std::reverse` sin includes directos (4–7, 23, 150). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanPipelineManager.hpp` | 1–176 | Cache: la clave omite estados del pipeline y reduce todos los render pass no nulos a un mismo valor, pudiendo devolver pipeline equivocado (55–65). Reemplazar registro no destruye el handle previo y vuelve a aumentar contadores (82–96). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanPresetManager.hpp` | 1–184 | Validación: `NaN` supera las comparaciones de rango y puede almacenarse (71, 156). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanQueueOwnership.hpp` | 1–140 | Concurrencia: `getDependencies()` devuelve referencia a vector compartido tras liberar mutex (113–115). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanResourceLifecycle.hpp` | 1–137 | Métricas incompletas: la destrucción permitida no decrementa `activeCount_` ni incrementa `totalDestroyed` (44, 65–71, 88–121). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanResourceTracker.hpp` | 1–177 | Re-registro de handle reemplaza registro e infla `aliveCount_`/`totalCount_` (80–88). Incertidumbre de cabecera: `std::vector` sin include directo (1–8, 142–144). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanScreenshotManager.hpp` | 1–167 | Riesgo condicional: si `nowMs` comienza en cero, las solicitudes de los primeros 500 ms se rechazan porque `lastRequestMs_` también es cero (55, 159). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanStressTestHarness.hpp` | 1–135 | Concurrencia: accesos a `enabled_`, `maxIterations_` y `timeoutMs_` no sincronizados con setters (40–46, 109–118). `beginTest()` no aplica el máximo de tests simultáneos (51–56). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanSyncTracker.hpp` | 1–151 | Contadores: re-registro incrementa de nuevo el contador del tipo (48–73); `untrack()` no verifica estado previo y una segunda llamada puede reducir el conteo de objetos vivos (76–85). Incertidumbre: falta include directo de `<unordered_map>` (1–7, 141). |

### Registro de revisión individual — trigésimo noveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/login/BootUp.cpp` | 1–88 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/BootUp.hpp` | 1–42 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/BootUpDisplay.cpp` | 1–218 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/BootUpDisplay.hpp` | 1–27 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/DiagnosticsDisplay.cpp` | 1–298 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/DiagnosticsDisplay.hpp` | 1–51 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/GdiPlusLoader.cpp` | 1–33 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/KernelDisplay.cpp` | 1–587 | UX/progreso: el denominador incluye filas de encabezado, pero el numerador solo cuenta pruebas; la barra puede no llegar al total cuando todas terminan (217–219, 310–317). |
| `Monix/Monix/login/KernelDisplay.hpp` | 1–45 | Sin hallazgos en esta lectura. |
| `Monix/Monix/login/LoginOverlay.cpp` | 1–357 | Flujo de restablecimiento/UX: el modo de confirmación no se muestra y Enter llama directamente a `ResetPassword`; puede causar restablecimiento no intencionado (151–200, 227–237, 298–300). La confirmación de contraseña inicial tampoco se identifica visualmente (159). |

### Registro de revisión individual — cuadragésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/settings/AdjustSetting.hpp` | 1–401 | Sin defectos confirmados. |
| `Monix/Monix/src/native/settings/MonixConfigTypes.hpp` | 1–197 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/settings/SettingGroups.hpp` | 1–247 | Sin defectos confirmados. Incertidumbre: `EditableSettings` omite `RelayEnabled` (170–242), aunque aparece en el registro; no se estableció si es intencional. |
| `Monix/Monix/src/native/settings/SettingHelpers.cpp` | 1–115 | Sin defectos confirmados. Incertidumbre de sincronización de índice de fuente se coteja con helpers/serializador. |
| `Monix/Monix/src/native/settings/SettingHelpers.hpp` | 1–6 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/settings/SettingsRegistry.cpp` | 1–3 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/settings/SettingsRegistry.hpp` | 1–45 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/settings/registry/SettingDefs.cpp` | 1–551 | Sin defectos confirmados. |
| `Monix/Monix/src/native/settings/registry/SettingDefs.hpp` | 1–28 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/settings/serialization/SettingSerializer.cpp` | 1–991 | Persistencia: cargar `BorderImagePreset` no sincroniza `borderImage` (928–930). Validación: se aceptan valores de hotkey fuera de `0..0xFF` (888–895), intervalo que sí aplica el ajuste interactivo. Incertidumbres: FPS aceptado al cargar no coincide con opciones de ajuste (963–966; `AdjustSetting.hpp:366–378`); sincronización de índice de fuente no confirmada. |

### Registro de revisión individual — cuadragésimo primer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/tests/renderer_vk/test_pipeline.cpp` | 1–726 | Calidad de pruebas: `test_resize_graph` reconstruye el mismo grafo y no prueba un resize real (377–403); `test_megadrive_graph` imprime el orden sin validarlo (641–646). |
| `Monix/Monix/src/native/tests/renderer_vk/test_runner.hpp` | 1–90 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/tests/renderer_vk/test_runtime.cpp` | 1–793 | El helper puede reportar `ok` sin compilar etapas ni verificar SPIR-V (95–141). Tests de render de una/dos pasadas no comprueban resultado observable (204–220, 261–273). |
| `Monix/Monix/src/native/tests/renderer_vk/test_runtime.hpp` | 1–5 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/tests/thirdparty/LibraryTests.cpp` | 1–87 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/tests/thirdparty/SensorAsmTests.cpp` | 1–234 | Robustez del test: `strlen` no acotado puede leer fuera del campo justo cuando se comprueba ausencia de NUL (97, 101). |
| `Monix/Monix/src/native/tests/thirdparty/ThemeManifestTests.cpp` | 1–56 | Aislamiento/seguridad de test: usa directorio temporal fijo y luego borra todo ese directorio; ejecuciones paralelas o datos ajenos pueden interferir/perderse (9–12, 45). Riesgo condicionado al entorno. |
| `Monix/Monix/src/native/tests/thirdparty/doctest_runner.cpp` | 1–8 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — cuadragésimo segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/storm/EventStormProtection.hpp` | 1–140 | Sin hallazgos en esta lectura. |
| `src/core/collectors/trust/DeviceTrust.cpp` | 1–157 | Carrera de datos: `setCallback()` modifica `callback_` bajo `mu_`, pero `setTrustLevel()` lo lee/invoca sin el mismo bloqueo ni copia protegida (54–57, 92–93). |
| `src/core/collectors/trust/DeviceTrust.hpp` | 1–87 | Riesgo de portabilidad: usa `std::atomic` sin incluir `<atomic>` directamente (84). |
| `src/core/collectors/usersession/UserSessionCollector.cpp` | 1–353 | Ciclo de vida/concurrencia: carreras entre `start()`/`stop()` pueden dejar hilo `joinable` sin gestionar (33–69); callbacks dentro de `mu_` permiten deadlock reentrante (190–196, 205–260). API WTS: consultas pasan `nullptr` como buffer de salida y podrían dejar datos vacíos (291–295, 308–312, 325–329). Estado obsoleto: actualiza datos solo en cambios de estado y omite username/dominio en ciertas ramas (238–242). Conversión de username trunca caracteres no ASCII (168–176). |
| `src/core/collectors/usersession/UserSessionCollector.hpp` | 1–79 | Sin hallazgos confirmados en esta lectura. |

### Registro de revisión individual — cuadragésimo tercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/build.ps1` | 1–863 | Build incremental: cambios solo en recursos pueden no provocar relink y dejar ejecutable antiguo (161–192, 729). Riesgos condicionales de cadena de suministro: ejecuta ruta `vcvarsall.path` cacheada con solo comprobación de existencia (65–67, 125–126), restaura variables como `PATH` (108–118); descarga NuGet sin hash/firma visible (818–824). |
| `Monix/Monix/publish.ps1` | 1–115 | Publicación: sustituye el último elemento de `$releaseArgs` en vez del argumento del ejecutable, dejando argumentos incorrectos (67–75). `exePath` relativo al CWD puede resolver mal tras restaurar directorio original (13, 29–39). Falla de publicación sale antes de limpiar notas temporales (109–115). Uso de `-ExecutionPolicy Bypass` es riesgo operativo condicionado (32). |
| `Monix/Monix/installer/install.bat` | 1–64 | JSON: ruta se escribe sin escapar backslashes y puede producir JSON inválido (52). Riesgo condicional de comillas/ruta en comando PowerShell (44); cierra cualquier proceso llamado `Monix.exe` (16). |
| `Monix/Monix/installer/uninstall.bat` | 1–38 | Riesgo condicional de pérdida: borra todo `%LOCALAPPDATA%\Monix` sin validar la ruta (20–22), y cierra cualquier proceso con nombre `Monix.exe` (12). Reporta `Removed` sin verificar éxito de `rmdir` (21–22). |

### Registro de revisión individual — cuadragésimo cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/snapshot/SnapshotEngine.hpp` | 1–57 | Sin hallazgos en esta lectura. |
| `src/core/collectors/snapshot/SnapshotTypes.cpp` | 1–105 | Sin hallazgos en esta lectura. |
| `src/core/collectors/snapshot/SnapshotTypes.hpp` | 1–84 | Sin hallazgos en esta lectura. |
| `src/core/collectors/storage/EventStorage.cpp` | 1–340 | Correctitud: `query()` con `max_results == 0` agrega el primer evento coincidente antes de comprobar el límite (141–157). |
| `src/core/collectors/storage/EventStorage.hpp` | 1–144 | Sin hallazgos en esta lectura. |
| `src/core/collectors/storage/StorageCollector.cpp` | 1–433 | El conteo/tracking de discos incluye también volúmenes de letras de unidad (42–49, 273–311); conversión UTF-16 mediante `reinterpret_cast` puede corromper nombres (302, 350); claves de deduplicación antiguas no se purgan (395–419); con `max_events==0` borra vector vacío (381–389); mapas de tracking accedidos sin `mu_` (31–68, 201–208). |
| `src/core/collectors/storage/StorageCollector.hpp` | 1–87 | Sin hallazgos en esta lectura. |
| `src/core/collectors/storage/StorageTypes.cpp` | 1–142 | Sin hallazgos en esta lectura. |
| `src/core/collectors/storage/StorageTypes.hpp` | 1–100 | Sin hallazgos en esta lectura. |
| `src/core/collectors/storm/EventStormProtection.cpp` | 1–248 | Deadlock reentrante: callbacks se invocan mientras `mu_` está tomado en `ingest()`/`flush()` (89–90, 124, 133, 210–245). Atribución incorrecta: pérdidas por prioridad/deduplicación/tasa se notifican como `QueueLimit` (95–124, 210–218). |

### Registro de revisión individual — cuadragésimo quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/config/MonixConfig.hpp` | 1–491 | Disponibilidad: longitud de tabla de fuente se usa para asignar memoria antes de validarla; fuente malformada puede causar asignación enorme/excepción no controlada (45–48). Incertidumbre: reinterpretación de bytes como `uint16_t` puede implicar alineación/aliasing (49–82). |
| `Monix/Monix/src/native/events/SystemEvent.hpp` | 1–78 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/vulkan_renderer.cpp` | 1–998 | Sincronización Vulkan: tratar `VK_SUBOPTIMAL_KHR` como `OUT_OF_DATE` después de adquirir imagen retorna sin consumir `imageAvailableSem_` (516–525). Limpieza incompleta: fallo de inicialización antes de `initialized_` hace que `shutdown()` retorne sin liberar recursos parciales (159–261, 289, 299). Recuperación de frame: error de `vkEndCommandBuffer` tras reset de fence retorna sin volver a señalizarla; próximo frame puede esperar indefinidamente (589–594). |
| `Monix/Monix/src/native/vulkan_renderer.h` | 1–508 | Sin hallazgos confirmados. Incertidumbre: `std::atomic` sin include directo de `<atomic>` (501–502). |

Los lotes 38–45 agregan **61 archivos** a la revisión individual: **448 de 707** documentados; **259 pendientes**. Los hallazgos de build/publicación, asignación Vulkan y concurrencia permanecen sujetos a las condiciones y límites descritos por archivo; no se ejecutaron esos flujos.

### Registro de revisión individual — cuadragésimo sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/core/VulkanThreadManager.hpp` | 1–161 | Concurrencia/ciclo de vida: inicia hilo antes de insertar worker en vector y accede a ese vector sin mutex mientras otros métodos lo modifican/protegen (54–58, 125–139); `allWorkersIdle()` considera `ShutdownRequested` como inactivo aunque el trabajo pueda continuar (65–83, 141–145); `clear()` puede destruir hilos aún `joinable`, lo que termina el proceso (116–119). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanUboValidator.hpp` | 1–192 | Validación: `field.offset + field.size` puede desbordar `uint32_t` y pasar un campo fuera del layout (100). Límite declarado `kMaxUboLayouts` no se aplica al registrar (52, 63–74). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanUploadManager.hpp` | 1–144 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/ReflectionDump.cpp` | 1–36 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/ReflectionDump.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/RenderGraphDump.cpp` | 1–32 | Serialización DOT: nombres interpolados sin escapar comillas, barras inversas o saltos de línea pueden producir DOT inválido (14, 17, 20–21). Impacto depende de nombres suministrados. |
| `Monix/Monix/src/native/renderer_vk/debug/RenderGraphDump.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/RuntimeStatistics.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/ValidationReport.cpp` | 1–45 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/debug/ValidationReport.hpp` | 1–20 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — cuadragésimo séptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/login/LoginOverlay.hpp` | 1–68 | Sin hallazgos accionables en esta lectura. |
| `Monix/Monix/login/MainWindowInternal.hpp` | 1–4 | Sin hallazgos accionables en esta lectura. |
| `Monix/Monix/login/MonixKernel.cpp` | 1–289 | Seguridad/credenciales: `password_` no se limpia tras autenticar, y sigue accesible por `GetPassword()` (253–260). Estado: `Initialize()` no reinicia `testsSkipped_` (39–62). |
| `Monix/Monix/login/MonixKernel.hpp` | 1–139 | La API expone `GetPassword()` después de autenticación (68); estado `testsSkipped_` se declara aquí (127), junto al posible estado incoherente de reinicialización de la implementación. |
| `Monix/Monix/login/login_tty.c` | 1–14 | Fiabilidad: ignora errores de `setsid()` y los tres `dup2()`, y puede devolver éxito aun si la configuración de sesión/descriptores falla (7–13). No se infiere procedencia del archivo. |

Los lotes 46–47 añaden **15 archivos**: **463 de 707** están documentados individualmente y **244 permanecen pendientes**. No se modificó la implementación; los hallazgos son estáticos.

### Registro de revisión individual — cuadragésimo octavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `src/core/collectors/usersession/UserSessionTypes.cpp` | 1–84 | Sin hallazgos en esta lectura. Conversores enum/string incluyen fallback `Unknown`; validar compatibilidad con otros consumidores queda fuera de esta lectura. |
| `src/core/collectors/usersession/UserSessionTypes.hpp` | 1–84 | Sin hallazgos en esta lectura; declaraciones y valores iniciales de los tipos son coherentes localmente. |

El lote 48 suma dos archivos: **465 de 707** documentados individualmente; **242 siguen pendientes**.

### Registro de revisión individual — cuadragésimo noveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/core/snapshot/SnapshotAdapter.hpp` | 1–391 | Sin defecto confirmado en el mapeo estático examinado. Incertidumbre de autosuficiencia: usa `memcpy` (aprox. 19–20) sin incluir explícitamente `<cstring>`; podría depender de inclusiones transitivas. |
| `Monix/Monix/src/native/core/snapshot/StorageState.hpp` | 1–25 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/snapshot/SystemSnapshot.hpp` | 1–48 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/core/snapshot/ThermalState.hpp` | 1–30 | Sin hallazgos en esta lectura. |

El lote 49 suma cuatro archivos: **469 de 707** documentados individualmente; **238 continúan pendientes**.

### Registro de revisión individual — quincuagésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/crash/CrashHandler.cpp` | 1–156 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/crash/CrashHandler.hpp` | 1–11 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/crash/CrashHandling.cpp` | 1–107 | Sin hallazgos confirmados. Incertidumbre: variables locales llamadas canaries no realizan una comprobación general de límites de pila (83–89); intención no establecida. |
| `Monix/Monix/src/native/crash/CrashHandling.hpp` | 1–12 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/platform/win32/DpiSetup.hpp` | 1–32 | Incertidumbre: ignora resultado de establecer conciencia DPI y no aplica fallback si la llamada disponible falla (14–28); depende de configuración previa del proceso. |
| `Monix/Monix/src/native/platform/win32/WindowFactory.cpp` | 1–78 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/platform/win32/WindowFactory.hpp` | 1–5 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/shader/preprocessing/GlslPreprocessor.cpp` | 1–90 | Corrección/concurrencia: la caché estática no distingue `rootDir` y sus accesos no están sincronizados (44–67); raíces distintas reutilizan módulos y llamadas concurrentes pueden competir. |
| `Monix/Monix/src/native/shader/preprocessing/GlslPreprocessor.hpp` | 1–13 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/shader/preset_parser/GlslpPresetParser.cpp` | 1–96 | Parsing: no asocia ruta de textura declarada, y acaba resolviendo la ruta vacía como directorio base (41–47, 85–90). Robustez: `shaders` negativo/excesivo llega a `resize` sin validar (38–40). Validación: `stoi` admite prefijos numéricos en claves como `shader0extra` (53; mecanismo análogo en 69, 77). |
| `Monix/Monix/src/native/shader/preset_parser/GlslpPresetParser.hpp` | 1–12 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — quincuagésimo primer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/rules/MemorySubsystemRule.cpp` | 1–219 | Falso negativo posible: el retorno cuando falta muestra previa impide detectar condiciones actuales de presión de memoria/pagefile que no dependen de comparación (11, 23–60, 130–145). |
| `Monix/Monix/src/native/scram/rules/MemorySubsystemRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/NetworkLatencyRule.cpp` | 1–86 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/scram/rules/NetworkLatencyRule.hpp` | 1–22 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/NetworkTopologyRule.cpp` | 1–124 | Clasificación: marca presencia de Wi-Fi si existe cualquier adaptador Wi-Fi, pero evalúa velocidad sin asociarla a ese adaptador; puede atribuir degradación al tipo incorrecto (72–88). Incertidumbre: compara estados como conjuntos sin identidad y podría omitir cambios individuales (49–67). |
| `Monix/Monix/src/native/scram/rules/NetworkTopologyRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/NetworkTrafficRule.cpp` | 1–150 | Detección incorrecta: heurística de “port scan” agrupa prefijos de direcciones antes de `:`, no cuenta puertos remotos (116–130); puede confundir muchos hosts con escaneo y omitir muchos puertos de un host. |
| `Monix/Monix/src/native/scram/rules/NetworkTrafficRule.hpp` | 1–19 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/OsKernelRule.cpp` | 1–345 | Incertidumbre: resta de campos antes de convertir a `long long` podría subdesbordar si son unsigned (117–119); tipos no cotejados fuera del lote. |
| `Monix/Monix/src/native/scram/rules/OsKernelRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — quincuagésimo segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/rules/PowerBatteryRule.cpp` | 1–311 | Lógica/ruido: informa que el desgaste “ha aumentado” ante cualquier cambio si supera 30, incluso cuando disminuye (93–99). Incertidumbre: inicialización de estado solo cuando no hay `previous` (13–15), posible transición espuria según ciclo de llamadas. |
| `Monix/Monix/src/native/scram/rules/PowerBatteryRule.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/ProcessTriageRule.cpp` | 1–66 | Notificación depende del delta desde el último valor notificado, no del nuevo cruce de umbral; tras bajar y volver al umbral podría omitirse alerta (20–28, 47). |
| `Monix/Monix/src/native/scram/rules/ProcessTriageRule.hpp` | 1–23 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/RamExhaustionRule.cpp` | 1–80 | Incertidumbre de ruido: puede añadir hallazgo en cada evaluación mientras persiste la alerta (49–77); no se comprobó una capa posterior de deduplicación. |
| `Monix/Monix/src/native/scram/rules/RamExhaustionRule.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/RegistryConfigRule.cpp` | 1–272 | Incertidumbre: algunos cambios comparan campos sin comprobar validez de muestra en este archivo (90–91, 232–243); no se inspeccionó productor/contrato. |
| `Monix/Monix/src/native/scram/rules/RegistryConfigRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/ReliabilityRecoveryRule.cpp` | 1–264 | Ruido/duplicados: aviso de congelación se emite cada evaluación con latencia >200 ms; al superar 500 ms también genera timeout (134–141, 154–161). |
| `Monix/Monix/src/native/scram/rules/ReliabilityRecoveryRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — quincuagésimo tercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/collectors/power/PowerCollector.cpp` | 1–170 | Clasificación incorrecta: cualquier plan no identificado como ahorro/alto rendimiento queda marcado equilibrado, incluidos planes OEM/personalizados (53–69). |
| `Monix/Monix/src/native/telemetry/collectors/power/PowerCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/security/SecurityCollector.cpp` | 1–360 | Conteo incompleto: `scheduledTaskCount` solo incrementa por directorios, omitiendo tareas almacenadas como archivos (341–355). Incertidumbres: `lsassAccessCount` cuenta presencia de proceso, no accesos (163–179); la lectura de cabecera no verifica bytes leídos completos (305–327). |
| `Monix/Monix/src/native/telemetry/collectors/security/SecurityCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/sys/OsKernelCollector.cpp` | 1–170 | Error de clase/lectura: consulta `SystemInformationClass` 3 pero interpreta respuesta como `SYSTEM_PERFORMANCE_INFORMATION` (149–164), posible lectura fuera de respuesta y campos I/O incorrectos. Conteo: usa campo reservado como número de objetos en `SYSTEM_HANDLE_INFORMATION_EX` (32–36, 134–145). |
| `Monix/Monix/src/native/telemetry/collectors/sys/OsKernelCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/sys/ReliabilityCollector.cpp` | 1–171 | Fecha local/UTC mezcladas para clasificar volcados cerca del cambio de día (138–144, 155–162). |
| `Monix/Monix/src/native/telemetry/collectors/sys/ReliabilityCollector.hpp` | 1–21 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/collectors/sys/SchedulerCollector.cpp` | 1–214 | Métrica mal asignada: `DpcTime` e `InterruptTime` se almacenan como `totalDpcCount`/`totalIsrCount` (146–147). |
| `Monix/Monix/src/native/telemetry/collectors/sys/SchedulerCollector.hpp` | 1–9 | Sin hallazgos en esta lectura. |

Los lotes 50–53 agregan **41 archivos**: **510 de 707** documentados y **197 pendientes**. Los falsos positivos/falsos negativos de reglas SCRAM y las incertidumbres de tipos/proveedores se distinguen de defectos confirmados.

### Registro de revisión individual — quincuagésimo cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/ui/Win98Types.hpp` | 1–69 | Sin hallazgos confirmados. Incertidumbre de propiedad: `Win98Assets` tiene punteros y `Clear()` pero es copiable; no hay evidencia de doble liberación en este archivo. |
| `Monix/Monix/src/native/ui/render/GdiRenderer.cpp` | 1–98 | Fiabilidad: ignora el resultado de `BitBlt` y devuelve `true` aunque falle la copia (94–95). |
| `Monix/Monix/src/native/ui/render/GdiRenderer.hpp` | 1–46 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/IRenderer.hpp` | 1–35 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/RenderCoreMonitor.cpp` | 1–105 | Sin hallazgos confirmados. Incertidumbre: ramas inicializan campos de `ctx` de forma distinta (46–55, 89–99); efecto depende de estado externo no inspeccionado. |
| `Monix/Monix/src/native/ui/render/RenderCoreMonitor.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/RenderDispatcher.cpp` | 1–92 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/ui/render/RenderDispatcher.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/overlays/RenderOverlay.cpp` | 1–277 | Robustez: `DrawClickDebug` divide por ancho del cliente sin comprobar cero (89). |
| `Monix/Monix/src/native/ui/render/overlays/RenderOverlay.hpp` | 1–2 | Sin hallazgos en esta lectura. |

El lote 54 agrega diez archivos: **520 de 707** documentados individualmente; **187 pendientes**.

### Registro de revisión individual — quincuagésimo quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/sensors/cpu.asm` | 1–580 | Exactitud de topología: `physicalCores` queda igual a lógicos cuando no está CPUID leaf `0Bh` (112–113, 171–188). Validez incompleta: rellena `cacheLineSize`, pero deja indicadores de validez y `instructionSetFlags` a cero (119; estructura declarada en `sensors.h:51,55–56`). |
| `Monix/Monix/sensors/hardware.c` | 1–647 | `htEnabled` indica capacidad CPUID, no necesariamente configuración activa (188); `physicalCpus` nunca se asigna y queda cero (176–201; campo en `sensors.h:76`); `deviceCount` se fija a 1 sin enumerar dispositivos (388). |
| `Monix/Monix/sensors/sensors.h` | 1–605 | Sin hallazgos independientes; los campos de validez/topología se documentan junto a sus productores. |
| `Monix/Monix/helper/HwMonitor.cs` | 1–268 | Métrica/unidad incorrecta: `DiskReadOps`/`DiskWriteOps` reciben valores de sensor `Load` en rango porcentual y se publican como operaciones (197–205, especialmente 203–204; salida 138–139). |

### Registro de revisión individual — quincuagésimo sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/graph/LifetimeAnalysis.cpp` | 1–36 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/graph/LifetimeAnalysis.hpp` | 1–12 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/graph/RenderGraph.hpp` | 1–74 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/graph/RenderGraphBuilder.cpp` | 1–98 | Validación de índices: comprueba tamaño respecto de pases pero indexa por `pass.index`; `resolution.passIndex` solo se verifica no negativo antes de indexar `preset.passes` (14, 53, 60–61). El acceso inválido depende de invariantes de índices/alias no comprobadas en este archivo. |
| `Monix/Monix/src/native/renderer_vk/graph/RenderGraphBuilder.hpp` | 1–21 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/library/ShaderLibrary.cpp` | 1–347 | Orden: `scan()` ordena entradas pero `rescan()` las reemplaza sin ordenar (120–124, 133–200). Concurrencia: devuelve punteros a elementos tras liberar mutex, que pueden invalidarse con `scan()`/`rescan()` (215–228, 236–251, 327–335; mutación 199). Extensiones admitidas case-insensitive se guardan sin normalizar (61–64, 107, 164). |
| `Monix/Monix/src/native/renderer_vk/library/ShaderLibrary.hpp` | 1–84 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/library/ShaderLibraryCompiler.cpp` | 1–435 | Compatibilidad: se admiten extensiones case-insensitive pero ramas comparan exactamente `.slangp`/`.glslp` (94–96, 281–283, 381–385). `compilePreset()` valida y marca éxito/módulo compilado sin compilar shaders (177–245); el impacto depende del contrato de `compileEntry()` y carga posterior. |
| `Monix/Monix/src/native/renderer_vk/library/ShaderLibraryCompiler.hpp` | 1–66 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/library/ShaderLibraryEntry.hpp` | 1–85 | Sin hallazgos en esta lectura. |

Los lotes 55–56 incorporan **14 archivos**: **534 de 707** documentados individualmente y **173 pendientes**.

### Registro de revisión individual — quincuagésimo séptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/rules/GpuThermalPowerFanRule.cpp` | 1–41 | Ruido/falso positivo: mensaje atribuye caída del ventilador “under load”, pero la condición no comprueba carga (31–36). |
| `Monix/Monix/src/native/scram/rules/GpuThermalPowerFanRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/GpuUtilizationRule.cpp` | 1–44 | Detección incompleta: utilización ≥95% solo se informa dentro de `if (previous)`, pese a que la muestra actual puede bastar (33–40; comparación de 85–<95% sin `previous` en 14–21). |
| `Monix/Monix/src/native/scram/rules/GpuUtilizationRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/GpuVramRule.cpp` | 1–47 | Estado obsoleto: si una medición se invalida, `prevVramSaturated_` no se reinicia y puede suprimir el siguiente aviso al recuperarse (12–24). |
| `Monix/Monix/src/native/scram/rules/GpuVramRule.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/HandleObjectRule.cpp` | 1–32 | Conversión/overflow: diferencia convertida a `int` y luego negada; fuera de rango puede ser no representable y negar `INT_MIN` tiene comportamiento indefinido (11–13, 21–25). |
| `Monix/Monix/src/native/scram/rules/HandleObjectRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/HardwareSensorsRule.cpp` | 1–257 | Alertas duplicadas: caída de 12 V puede coincidir con fluctuación y caída (29–49); aumento de fallos de sondeo emite dos hallazgos (98–105, 210–217); transición TPM `ready→not ready` puede generar cambio y fallo (162–179). |
| `Monix/Monix/src/native/scram/rules/HardwareSensorsRule.hpp` | 1–18 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — quincuagésimo octavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/rules/DiskStorageRule.cpp` | 1–140 | Transiciones IOPS/throughput comparan valores actuales con `previous->previousDisk…`, no con la métrica del snapshot inmediatamente anterior (88–111). |
| `Monix/Monix/src/native/scram/rules/DiskStorageRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/DisplayConfigRule.cpp` | 1–85 | Validación asimétrica: HDR/VSync/composición comprueban validez anterior pero no actual; un centinela inválido actual puede generar cambio falso y convertirse a booleano (57–78). |
| `Monix/Monix/src/native/scram/rules/DisplayConfigRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/FilesystemDataRule.cpp` | 1–274 | Inferencias no respaldadas por contadores: cambios de recuentos se etiquetan como renombrado, sobrescritura, cambio de hash o duplicación sin evidencia equivalente (37–43, 60–71, 213–230). |
| `Monix/Monix/src/native/scram/rules/FilesystemDataRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/FrameTimeRule.cpp` | 1–42 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/FrameTimeRule.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/GpuDriverRule.cpp` | 1–31 | Posible falso positivo: primer modelo detectado desde vacío se informa como cambio de hardware (12–18). |
| `Monix/Monix/src/native/scram/rules/GpuDriverRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — quincuagésimo noveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/scram/rules/SecurityIntegrityRule.cpp` | 1–270 | Lógica: una transición de firma/hash inválida puede satisfacer condiciones múltiples; aumento de `peHeaderTamper` también duplica hallazgos (26–38, 54–60, 184–224). |
| `Monix/Monix/src/native/scram/rules/SecurityIntegrityRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/TdrStabilityRule.cpp` | 1–41 | Mensaje de “carga prolongada” se genera por cruce a ≥85% en una muestra, sin comprobar duración (13–18). |
| `Monix/Monix/src/native/scram/rules/TdrStabilityRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/ThermalCoolingRule.cpp` | 1–332 | Falsos positivos: ventilador previo >500 RPM se considera parado si falta en lectura actual (121–129); listas vacías pueden activar obstrucción, y se usa máximo de RPM previa/actual (304–311). “Heat soak” se reemite en cada evaluación por encima del umbral (269–278). |
| `Monix/Monix/src/native/scram/rules/ThermalCoolingRule.hpp` | 1–34 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/ThermalDriftRule.cpp` | 1–31 | Sin hallazgos confirmados en el alcance revisado. |
| `Monix/Monix/src/native/scram/rules/ThermalDriftRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/ThreadSchedulingRule.cpp` | 1–159 | Sin hallazgos confirmados en el alcance revisado. |
| `Monix/Monix/src/native/scram/rules/ThreadSchedulingRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/scram/rules/VpnTunnelRule.cpp` | 1–30 | Cobertura limitada: solo detecta transición entre lista vacía/no vacía, no sustitución de adaptadores con lista aún no vacía (13–25). |
| `Monix/Monix/src/native/scram/rules/VpnTunnelRule.hpp` | 1–15 | Sin hallazgos en esta lectura. |

Los lotes 57–59 incorporan **32 archivos**: **566 de 707** documentados individualmente y **141 pendientes**. Varias reglas producen diagnósticos descriptivos con evidencia insuficiente o repetida; las incertidumbres por validez/tipos de sensores se conservan como tales.

### Registro de revisión individual — sexagésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/collectors/thermal/LhmClient.cpp` | 1–295 | Robustez condicional: `strtod` acepta no finitos/fuera de rango y después hay conversiones a enteros (67, 88, 122, 249–259); depende de validación de datos del helper. |
| `Monix/Monix/src/native/telemetry/collectors/thermal/LhmClient.hpp` | 1–15 | Sin hallazgos observados. |
| `Monix/Monix/src/native/telemetry/collectors/thermal/ThermalCollector.cpp` | 1–172 | Correctitud: maneja `VT_R4` leyendo `dblVal` (66–70). Estado: cuenta sensor antes de validar lectura y puede concluir `AVAILABLE` con probe sin valor (134–140, 159). Contabilidad: fallo de `CurrentReading` no incrementa `thermalSensorFailures` (136–139). |
| `Monix/Monix/src/native/telemetry/collectors/thermal/ThermalCollector.hpp` | 1–9 | Sin hallazgos observados. |
| `Monix/Monix/src/native/telemetry/contract/EntityIdentity.hpp` | 1–70 | Identidad: usa `std::hash` para módulo/driver (46–59); colisiones y falta de estabilidad entre ejecuciones importan si se exige unicidad/persistencia. |
| `Monix/Monix/src/native/telemetry/contract/SensorState.hpp` | 1–26 | Sin hallazgos observados. |
| `Monix/Monix/src/native/telemetry/correlation/CausalChain.hpp` | 1–139 | Correctitud/vida útil: compara `const char*` por dirección y conserva punteros sin copiar (71, 78–81, 100–113). Recursos: `events_` puede crecer sin límite si el llamador no limpia (57–59, 123, 132). |
| `Monix/Monix/src/native/telemetry/correlation/CorrelationEngine.cpp` | 1–61 | Sin hallazgos funcionales confirmados. Incertidumbre de portabilidad: `std::string_view` sin include directo de `<string_view>` (8). |
| `Monix/Monix/src/native/telemetry/correlation/CorrelationEngine.hpp` | 1–167 | Funcionalidad incompleta: `Lagging`/`Leading` declarados pero sin casos funcionales en `switch` (12–16, 102–118). `SetCausalChain` almacena cadena no usada por motor (146, 166). Robustez: nombres nulos permitidos y pasados a `string_view` (56–62, 152). |
| `Monix/Monix/src/native/telemetry/export/HttpBridge.hpp` | 1–179 | Recursos: hilo por conexión y threads finalizados retenidos hasta `Stop` (64–79, 108). HTTP/TCP: una llamada a `recv` puede obtener petición parcial y una a `send` respuesta parcial sin completar (114, 145). Concurrencia condicional: setters cambian proveedores que handlers leen sin sincronización (85–86, 124–126). |

### Registro de revisión individual — sexagésimo primer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/export/ScramHistoryRing.hpp` | 1–134 | Validación/robustez: no valida capacidad ni `n`; cero puede causar división por cero, negativos tamaños de reserva desmesurados (29–30, 42, 48–51). JSON: escapado no cubre todos los controles U+0000–U+001F (112–124). |
| `Monix/Monix/src/native/telemetry/export/TelemetryExport.hpp` | 1–6 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/export/TelemetryRelay.hpp` | 1–124 | JSON: serialización no escapa todos los controles U+0000–U+001F (42–56); números no finitos originados en normalización/validación pueden producir JSON no válido (67–96; incertidumbre de entrada). |
| `Monix/Monix/src/native/telemetry/export/WebSocketServer.hpp` | 1–373 | Framing TCP: asume que una llamada a `send` completa el frame y una a `recv` obtiene cabecera entera; TCP permite parciales (89–90, 102–103, 168–170, 186, 200–202). |
| `Monix/Monix/src/native/telemetry/normalization/Normalizer.hpp` | 1–172 | Validación: comparaciones de rango no detectan `NaN` ni se comprueba finitud (50–58, 83–90). |
| `Monix/Monix/src/native/telemetry/normalization/Validator.hpp` | 1–259 | Validación: comparaciones de rango no detectan `NaN` ni se comprueba finitud (66–74, 112–117). |
| `Monix/Monix/src/native/telemetry/runtime/ProcessCapture.cpp` | 1–67 | Bloqueo: lectura de pipe precede espera de 15 s y puede bloquear indefinidamente si proceso conserva writer (58–62). Captura: `CreateProcessW` usa `bInheritHandles=FALSE`, pese a configurar stdout heredable (23–25, 36–42); puede no capturar salida. |
| `Monix/Monix/src/native/telemetry/runtime/ProcessCapture.hpp` | 1–11 | Posible incompatibilidad de interfaz: declara función libre `RunProcessCapture`, mientras `.cpp` define método `MonixApp::RunProcessCapture` (9); no se cotejaron otros wrappers. |
| `Monix/Monix/src/native/telemetry/runtime/TelemetryThread.cpp` | 1–144 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/telemetry/runtime/TelemetryThread.hpp` | 1–9 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — sexagésimo segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/telemetry/snapshot/ReferenceSeeder.cpp` | 1–32 | Sin hallazgos adicionales en esta lectura. |
| `Monix/Monix/src/native/telemetry/snapshot/ReferenceSeeder.hpp` | 1–9 | Sin hallazgos adicionales; posible discrepancia entre API libre declarada y método definido se agrupa con la implementación/consumidores, no se confirma aquí. |
| `Monix/Monix/src/native/telemetry/snapshot/SnapshotConsumer.cpp` | 1–462 | Fiabilidad: no comprueba resultados de QPC/QPF y puede usar valores inválidos/dividir por cero (89–93). Telemetría: `procDelta` compara punto actual con promedio de su propia ventana pese al comentario window-over-window (416). Alerta térmica GPU depende de `gpuPctValid`, incluso con temperatura disponible (317–320). |
| `Monix/Monix/src/native/telemetry/snapshot/SnapshotConsumer.hpp` | 1–12 | Sin hallazgos independientes; posible discrepancia de interfaz libre/método C++ no confirmada sin consumidores externos. |
| `Monix/Monix/src/native/telemetry/snapshot/SnapshotPoller.cpp` | 1–826 | Fiabilidad: no comprueba resultados de QPC/QPF, pudiendo calcular tiempos con datos inválidos/divisor cero (53–57). Incertidumbre: marca `thermalSampled` antes de colectar (635), sin comprobar garantías del colector. |
| `Monix/Monix/src/native/telemetry/snapshot/SnapshotPoller.hpp` | 1–14 | Sin hallazgos independientes; incertidumbre de interfaz con implementación se describe junto a los archivos `.cpp`. |

Los lotes 60–62 suman **26 archivos**: **592 de 707** documentados individualmente; **115 continúan pendientes**. Los riesgos por datos no finitos, proveedores y consumidores externos se mantienen condicionados cuando no se verificó la fuente o el contrato.

### Registro de revisión individual — sexagésimo tercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/core/SwapchainContext.hpp` | 1–125 | Consistencia condicional: `canAcquire()`/`canPresent()` consultan solo `state`, no `needsRecreation`, y pueden autorizar operación con recreación pendiente (81–83). |
| `Monix/Monix/src/native/renderer_vk/core/VkMemoryStats.hpp` | 1–71 | Robustez: `typeIndex` indexa `perType_` sin verificar límite 64 (18–23, 26–33). |
| `Monix/Monix/src/native/renderer_vk/core/VkResultClassifier.hpp` | 1–181 | Clasificación Vulkan: `VK_SUBOPTIMAL_KHR` clasificado como error, por lo que `VkResultIsSuccess()`/`VkError::ok()` no lo aceptan ni macro de check pide recreación (53, 63–65, 85, 152–170). Incertidumbre de cabecera: faltan includes directos `<string>` y declaración de `OutputDebugStringA` (3–7, 128–130, 159–176), no verificado por build aislado. |
| `Monix/Monix/src/native/renderer_vk/core/VulkanDescriptorManager.hpp` | 1–182 | Error grave de recuperación: ante `VK_ERROR_FRAGMENTED_POOL`, destruye pool antiguo y reintenta con el mismo handle destruido (104–106, 155–163). `freeSet()` solo actualiza registro, no llama `vkFreeDescriptorSets` (124–131). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanErrorLog.hpp` | 1–112 | Concurrencia: setters protegen `policy_`/`callback_`, pero `onError()` los lee sin ese mutex (34, 37, 57–61, 84). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanFrameLifecycle.hpp` | 1–162 | Ciclo de vida condicional: `beginFrame()` puede empezar otro frame y limpiar aborto sin comprobar frame activo/aborto pendiente (57–67); depende del protocolo de llamadas. |
| `Monix/Monix/src/native/renderer_vk/core/VulkanGpuScheduler.hpp` | 1–144 | Finalización incompleta: `init()` fija `timelineCapable_` a false y no hay ruta para activarlo; `checkSubmissions()` completa solo si true, por lo que envíos positivos pueden no completarse (64–68, 102–115). Incertidumbre de cabecera: faltan includes directos `<string>`/`<algorithm>` (3–7, 13, 122). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanImageLayoutTracker.hpp` | 1–91 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/core/VulkanImmediateOps.hpp` | 1–121 | Seguimiento inconsistente: `ImmediateOp` local no se guarda y `onSubmitted()`/`onFailed()` ignoran ID; notificaciones repetidas/ajenas pueden alterar contador global. `completedOps` aumenta al notificar envío, no finalización observada (67–94). |
| `Monix/Monix/src/native/renderer_vk/core/VulkanInitState.hpp` | 1–116 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — sexagésimo cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/settings/serialization/SettingSerializer.hpp` | 1–15 | Sin hallazgos en esta lectura; declaración de funciones y tipos visible localmente. |

Los lotes 63–64 agregan **11 archivos**: **603 de 707** documentados individualmente; **104 siguen pendientes**.

### Registro de revisión individual — sexagésimo quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/ui/render/panels/tasks/RenderTasks.cpp` | 1–115 | Coherencia visual: cuando `selectedTaskIndex` queda fuera de rango, el detalle usa índice limitado, pero highlight de fila compara el valor sin limitar (79, 94–95). |
| `Monix/Monix/src/native/ui/render/panels/tasks/RenderTasks.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/primitives/RenderPrimitives.cpp` | 1–117 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/primitives/RenderPrimitives.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/shaders/ShaderBrowserPanel.cpp` | 1–517 | Filtrado: `favoriteShaders()` incluye entradas `Test`, aunque `filteredIndices()` las excluye del navegador de producción (449–455, 487–492). Incertidumbre: excepción en `compileAndActivate()` podría dejar `loadRequested` activo porque se restablece después de llamada (233, 241); no se comprobó si puede lanzar. |
| `Monix/Monix/src/native/ui/shaders/ShaderBrowserPanel.hpp` | 1–218 | Sin hallazgos en esta lectura. |

El lote 65 agrega seis archivos: **609 de 707** documentados individualmente; **98 siguen pendientes**.

### Registro de revisión individual — sexagésimo sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk_unity.cpp` | 1–34 | Unidad de compilación de agregación que incluye implementaciones `.cpp`. Sin defecto independiente confirmado; el riesgo de compilar también esas unidades por separado depende de la configuración de build, no inspeccionada en este lote. |
| `Monix/Monix/src/native/resources.rc` | 1–32 | Sin hallazgos en esta lectura; recurso de versión y metadatos estáticos. |

Reconciliación del inventario: los dos headers Khronos externos se mantienen como filas explícitamente excluidas, no como cobertura completada. Con este lote hay **611 de 705** archivos en alcance documentados y **94 pendientes** (707 inventariados en bruto).

### Registro de revisión individual — sexagésimo séptimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/preset/SlangPresetParser.cpp` | 1–265 | Resolución: `visited` conserva rutas ya procesadas fuera de la pila recursiva activa; presets válidos con dependencia compartida pueden confundirse con ciclo (90–93, 125). `parseIntValue` no verifica consumo completo del texto (53–59). Incertidumbre: directiva `#reference` se reconoce por prefijo y antes de quitar comentarios (114–125); formato no establecido. |
| `Monix/Monix/src/native/renderer_vk/preset/SlangPresetParser.hpp` | 1–21 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/StageSplitter.cpp` | 1–143 | Parsing: detecta subcadenas sin validar que la línea sea directiva real; comentario con `#pragma`, `stage` y nombre de etapa puede alterar estado y segmentar mal (14–28, 102–108). |
| `Monix/Monix/src/native/renderer_vk/preset/StageSplitter.hpp` | 1–31 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/ShaderRuntime.cpp` | 1–186 | Estado de caché obsoleto: `compileShaderFromSource` retorna resultado del adaptador sin actualizar `lastCacheStatus_` (150–183). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/ShaderRuntime.hpp` | 1–79 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/TransactionalShaderState.cpp` | 1–256 | Posible brecha: plan de ejecución valida vacío/rango, no que cada pase aparezca una vez (207–235); gravedad depende del contrato de cobertura total. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/TransactionalShaderState.hpp` | 1–80 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/CgAdapter.cpp` | 1–36 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/CgAdapter.hpp` | 1–22 | Sin hallazgos confirmados en esta lectura. |

### Registro de revisión individual — sexagésimo octavo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/library/ShaderWorkspace.cpp` | 1–94 | Correctitud: `resolveFromExecutable()` resuelve desde `current_path()`, no la ubicación del ejecutable; cwd alternativo puede elegir/crear workspace distinto (74–85). |
| `Monix/Monix/src/native/renderer_vk/library/ShaderWorkspace.hpp` | 1–37 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/library/ShaderWorkspaceConfig.cpp` | 1–167 | Integridad: parser no procesa escapes JSON y serializador no los aplica, por lo que valores con comillas/barras/controles generan JSON inválido o se leen mal (52–86, 129–138). Validación: `isValid()` restringe idioma, pero `load`/`save` solo validan rutas (35–40, 104–112, 121). Incertidumbre: `rename(tmp, destino)` puede fallar si destino existe según implementación (157–160). |
| `Monix/Monix/src/native/renderer_vk/library/ShaderWorkspaceConfig.hpp` | 1–24 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/managers/RuntimeManagers.cpp` | 1–190 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/managers/RuntimeManagers.hpp` | 1–143 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/opengl/GlBackend.cpp` | 1–612 | Fallo de limpieza: si `initialize()` falla tras crear contexto/ventana, `initialized_` sigue falso y `shutdown()` retorna sin liberar (175–181, 211–212). Ejecución ignora escala/filtro/formato FBO declarados y fuerza dimensiones/floating false (header 18–23; `.cpp` 555–566). Fallback de uniform puede sobrescribir override porque comprueba solo default del pase (478–507). Incertidumbre: no verifica todos los punteros GL usados (169–181, 234–242). |
| `Monix/Monix/src/native/renderer_vk/opengl/GlBackend.hpp` | 1–148 | Contrato/funcionalidad: declara escalas, filtrado y formato por pase que implementación no aplica (18–23, cotejo `.cpp` 555–566). |
| `Monix/Monix/src/native/renderer_vk/preset/AliasResolver.cpp` | 1–83 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/AliasResolver.hpp` | 1–47 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — sexagésimo noveno lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/GlslAdapter.cpp` | 1–296 | Robustez/concurrencia: compilaciones concurrentes con mismo nombre pisan `<stem>.input.glsl`; fallo al abrir no se informa y puede reutilizar archivo residual (103–111). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/GlslAdapter.hpp` | 1–19 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/IShaderLanguageAdapter.hpp` | 1–32 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/SlangAdapter.cpp` | 1–141 | Correctitud/API: `compile()` procesa `request.sourcePath`, no usa `request.source`; fuente proporcionada como texto puede ignorarse (48–50). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/adapters/SlangAdapter.hpp` | 1–19 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/SemanticUniforms.cpp` | 1–130 | Resolución semántica por subcadena puede asignar coincidencias incorrectas y el orden decide (42–48). Alias `SourceSize` no prevalece frente a entrada canónica anterior (23–28, 110–112). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/SemanticUniforms.hpp` | 1–74 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/ShaderDiagnostics.cpp` | 1–73 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/ShaderDiagnostics.hpp` | 1–58 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/ShaderLanguage.hpp` | 1–28 | Sin hallazgos confirmados. Incertidumbre: detección de extensiones distingue mayúsculas/minúsculas (25–30); depende de normalización del llamador. |

Los lotes 67–69 suman **30 archivos**: **641 de 705** dentro del alcance documentados; **64 pendientes**. Se registran por separado los contratos de fuente, parser y backend que no se pudieron corroborar con consumidores externos al lote.

### Registro de revisión individual — septuagésimo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/ui/render/panels/hardware/RenderHardware.cpp` | 1–72 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/hardware/RenderHardware.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/log/RenderLog.cpp` | 1–323 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/log/RenderLog.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/network/RenderNetwork.cpp` | 1–120 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/network/RenderNetwork.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/scram/RenderScram.cpp` | 1–7 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/scram/RenderScram.hpp` | 1–2 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/ui/render/panels/settings/RenderSettings.cpp` | 1–523 | Geometría baja: `rightBottom2` hereda borde inferior de `contentArea`, pero coloca `top` debajo del borde inferior del rectángulo hermano; puede quedar invertido y fuera del área (106–110). Efecto depende del manejo de rectángulos inválidos por `DrawPanel`. |
| `Monix/Monix/src/native/ui/render/panels/settings/RenderSettings.hpp` | 1–3 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — septuagésimo primer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/vk/instance/VkInstance.cpp` | 1–251 | Selección: se elige primera GPU discreta antes de verificar colas; si no sirve, falla sin probar otras GPU válidas (140–180). Extensión: habilita `VK_EXT_debug_utils` con validación aunque no se compruebe disponibilidad si falta `pfn_EnumExts` (69–93). |
| `Monix/Monix/src/native/renderer_vk/vk/instance/VkInstance.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/memory/VkMemory.cpp` | 1–69 | Incertidumbre: varias salidas `false` no limpian/inicializan `outMem`, que puede retener valor anterior (32, 46–49); impacto depende de que el llamador lo use pese al fallo. |
| `Monix/Monix/src/native/renderer_vk/vk/memory/VkMemory.hpp` | 1–13 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/pipeline/VkPipeline.cpp` | 1–281 | Sin hallazgos confirmados en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/pipeline/VkPipeline.hpp` | 1–23 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/preset/VkPreset.cpp` | 1–556 | Manejo de errores: `loadPreset()` continúa tras fallos de módulos/pipeline y retorna `true`, indicando éxito con pases inválidos (85–90, 145–151, 180). |
| `Monix/Monix/src/native/renderer_vk/vk/preset/VkPreset.hpp` | 1–36 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/sampler/VkSampler.cpp` | 1–68 | Funcionalidad: ignora cuatro componentes RGBA recibidos y fija color de borde negro (13–16, 39–48; parámetros declarados en header 14–16). |
| `Monix/Monix/src/native/renderer_vk/vk/sampler/VkSampler.hpp` | 1–17 | Sin hallazgos independientes; parámetros de color documentados junto a implementación. |

Los lotes 70–71 incorporan **20 archivos**: **661 de 705** documentados individualmente y **44 pendientes**.

### Registro de revisión individual — septuagésimo segundo lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/preset/IncludeResolver.cpp` | 1–43 | Falso rechazo: `rel.string().find("..")==0` descarta nombres relativos legítimos que empiezan por `..` (p. ej. `..foo`) aunque no sean ascendentes (31–33). |
| `Monix/Monix/src/native/renderer_vk/preset/IncludeResolver.hpp` | 1–22 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/ParameterExtractor.cpp` | 1–101 | Validación: `parseFloat` no comprueba que `from_chars` consuma todo el texto; puede aceptar prefijo numérico con sufijo (21–24). |
| `Monix/Monix/src/native/renderer_vk/preset/ParameterExtractor.hpp` | 1–29 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/PresetValidator.cpp` | 1–42 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/PresetValidator.hpp` | 1–13 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/ShaderPreprocessor.cpp` | 1–407 | Parsing: operador `defined` reconocido por prefijo sin límite de identificador, por lo que `definedFOO` puede interpretarse como `defined FOO` (154–165). Resolución: al fallar lectura directa, se almacena `resolvedPath` pero luego se usa ruta original (244–262); el fallo aparece si se activa resolución alternativa. |
| `Monix/Monix/src/native/renderer_vk/preset/ShaderPreprocessor.hpp` | 1–41 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/preset/SlangPreset.cpp` | 1–99 | Seguridad de memoria/correctitud: `prefix.data()` se pasa a `rfind` que espera cadena NUL-terminada; `string_view` no garantiza terminación (41). Validación: `from_chars` no verifica consumo completo de entero (91–96). |
| `Monix/Monix/src/native/renderer_vk/preset/SlangPreset.hpp` | 1–99 | Sin hallazgos en esta lectura. |

El lote 72 agrega diez archivos: **671 de 705** documentados individualmente; **34 pendientes**.

### Registro de revisión individual — septuagésimo tercer lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/vk/screenshot/VkScreenshot.cpp` | 1–91 | Sin hallazgos independientes. La captura depende del uso de imagen no habilitado que se documenta en `VkSwapchain.cpp`. |
| `Monix/Monix/src/native/renderer_vk/vk/screenshot/VkScreenshot.hpp` | 1–12 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/swapchain/VkSwapchain.cpp` | 1–273 | Alta: captura usa imagen como `TRANSFER_SRC`, pero swapchain no incluye ese uso (144; consumidor `.cpp:62–67`). Media: solicita `TRANSFER_DST` sin consultar `supportedUsageFlags` (144); fija `OPAQUE` sin consultar `supportedCompositeAlpha` (146). Formato condicional: puede conservar `VK_FORMAT_UNDEFINED` si es el único ofrecido (73, 103). |
| `Monix/Monix/src/native/renderer_vk/vk/swapchain/VkSwapchain.hpp` | 1–17 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/sync/VkSync.cpp` | 1–48 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/sync/VkSync.hpp` | 1–9 | Sin hallazgos en esta lectura. |

### Registro de revisión individual — septuagésimo cuarto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/vk/upload/VkUploadTexture.cpp` | 1–95 | Gestión de recursos: ante fallo de asignación deja recursos parciales sin liberar; reintento puede sobrescribir handles y perder asignaciones (28–41, 44–47). |
| `Monix/Monix/src/native/renderer_vk/vk/upload/VkUploadTexture.hpp` | 1–10 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/validation/VkValidation.cpp` | 1–22 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/validation/VkValidation.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/vk_globals.cpp` | 1–89 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/vk_globals.hpp` | 1–100 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vulkan/VulkanBackend.cpp` | 1–447 | Alta funcional: `execute()` intenta subir frame antes de `beginFrame()`, pero uploader rechaza si `frameActive_` es falso; retorna error y no inicia frame (315–321; relación con `VkUploadTexture.cpp:19`). Media: omite actualizaciones de descriptor binding 0 (370); informa loader/capacidades sin comprobar runtime y deriva timeline semaphore de headers/dynamic rendering (105–120). Incertidumbre: tamaño de `frame.bytes` solo exige positivo, pero copia usa ancho×alto (283, 315; cálculo en uploader 22, 60); depende de invariantes externos. |
| `Monix/Monix/src/native/renderer_vk/vulkan/VulkanBackend.hpp` | 1–73 | Sin hallazgos en esta lectura. |

Los lotes 73–74 suman **14 archivos**.

### Registro de revisión individual — septuagésimo quinto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/ShaderModule.hpp` | 1–59 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/core/ShaderStage.hpp` | 1–9 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/dependencies/ShaderDependencyGraph.cpp` | 1–291 | Media: `node()` retorna puntero interno tras liberar mutex; `clear()` concurrente puede invalidarlo y el puntero se usa sin protección (209–211). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/dependencies/ShaderDependencyGraph.hpp` | 1–86 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/reload/ShaderHotReload.cpp` | 1–405 | Medias: inicia vigilancia sin atender `config_.enabled` (52–60); cambios de watch roots no actualizan la vigilancia activa (38–48, 311–315); arreglo de handles no contiguo y límite de `WaitForMultipleObjects` (348–350); callback bajo mutex puede bloquearse si llama `setCallback()` (263–266). Baja: `checkForChanges()` puede devolver true sin cambios (177–179). |
| `Monix/Monix/src/native/renderer_vk/shader_runtime/reload/ShaderHotReload.hpp` | 1–105 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/validation/GpuShaderValidator.cpp` | 1–152 | Media: estadísticas dividen por `width * height` aunque recorren todos los píxeles presentes, por lo que un readback de tamaño discordante falsea resultados (14, 25, 60–63). Baja: comprobaciones NaN/Inf tras conversión a `uint8_t` son ineficaces; `allowTransparentOutput` no se aplica y puede fallar el caso negro/transparente (56–57, 77–84). |
| `Monix/Monix/src/native/renderer_vk/validation/GpuShaderValidator.hpp` | 1–118 | Sin hallazgos independientes; se documenta la opción `allowTransparentOutput` sin uso en la implementación. |
| `Monix/Monix/src/native/renderer_vk/vk/buffer/VkBuffer.cpp` | 1–160 | Media: fallo de mapeo puede conservar buffer válido pero no mapeado y `createQuadBuffer()` declara éxito igualmente (86–90, 148–151); no se hace flush para memoria host-visible no coherente (114–131). Baja: estadísticas de memoria no equilibran tamaño/tipo y omiten `onFree()` en error de bind (69, 72–76, 104). |
| `Monix/Monix/src/native/renderer_vk/vk/buffer/VkBuffer.hpp` | 1–16 | Sin hallazgos en esta lectura. |

Incertidumbres del lote 75: el índice de pasada final en `GpuShaderValidator.cpp:107` depende del llamador; el significado de canales BGRA (26–29) depende del formato efectivo del readback; no se evaluaron fuera del alcance del lote.

### Registro de revisión individual — septuagésimo sexto lote

| Archivo | Líneas leídas | Resultado individual |
|---|---:|---|
| `Monix/Monix/src/native/renderer_vk/vk/cmd/VkCmdRecording.cpp` | 1–425 | Media: transiciones no soportadas pueden emitir barreras con máscaras cero y actualizar seguimiento del layout pese al error (294–308, 399–412). Incertidumbres: límite fijo de push constants 128 bytes (104–113); render target podría usarse como destino de blit sin `TRANSFER_DST` (relación entre `VkImage.cpp:47–53` y grabación); seguimiento solo recibe mip/capa base del rango (412). |
| `Monix/Monix/src/native/renderer_vk/vk/cmd/VkCmdRecording.hpp` | 1–31 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/command/VkCommand.cpp` | 1–165 | Media: transiciones no contempladas emiten barreras con acceso cero y etapas `TOP_OF_PIPE`/`BOTTOM_OF_PIPE`, lo que puede dejar dependencias insuficientes (127–135). |
| `Monix/Monix/src/native/renderer_vk/vk/command/VkCommand.hpp` | 1–15 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/descriptor/VkDescriptor.cpp` | 1–180 | Alta: reemplazar y destruir pool tras `VK_ERROR_FRAGMENTED_POOL` invalida descriptor sets existentes (113–123). Media: no trata `VK_ERROR_OUT_OF_POOL_MEMORY` con recreación/reintento (112–126). |
| `Monix/Monix/src/native/renderer_vk/vk/descriptor/VkDescriptor.hpp` | 1–20 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/device/VkDevice.cpp` | 1–153 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/device/VkDevice.hpp` | 1–10 | Sin hallazgos en esta lectura. |
| `Monix/Monix/src/native/renderer_vk/vk/image/VkImage.cpp` | 1–130 | Baja: nodos de ownership añadidos antes de asignar memoria/crear vista no se retiran en rutas de fallo y pueden quedar obsoletos (62–74, 90–98). |
| `Monix/Monix/src/native/renderer_vk/vk/image/VkImage.hpp` | 1–14 | Sin hallazgos en esta lectura. |

Los lotes 75–76 suman **20 archivos**. Los cuatro lotes finales agregan **34**; la cobertura queda en **705 de 705 archivos en alcance, 0 pendientes**. Dos headers Khronos quedan excluidos del alcance según la metodología y constan como tales en el ledger.
