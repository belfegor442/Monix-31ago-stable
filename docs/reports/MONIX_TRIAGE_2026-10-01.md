# Monix — Triage de la ronda de 200 candidatos (2026-10-01)

**Fuente:** [MONIX_AUDIT_BATCH_001_200_2026-10-01.md](MONIX_AUDIT_BATCH_001_200_2026-10-01.md)
**Método:** verificación de código fuente por subsistema contra los 10 modos de fallo genéricos.
**Resultado:** 200 candidatos → **43 CONFIRMADOS**, 82 MITIGADOS (ya tratados por la pasada de estabilización), 74 N/A, 1 RUNTIME-ONLY.

| Rango | Subsistemas | Confirmados | Mitigados | N/A | Runtime |
|-------|-------------|-------------|-----------|-----|---------|
| #015-#064 | SnapshotPoller, SnapshotConsumer, Snapshot schema, CPU, RAM | 12 | 24 | 14 | 0 |
| #065-#114 | Process, Network, Thermal, Storage, Scheduler | 13 | 27 | 5 | 1 |
| #115-#164 | Security, Kernel/OS, Registry, Power, Firmware | 5 | 30 | 15 | 0 |
| #165-#214 | Config, Settings, Notifications, Window, Build/test | 13 | 14 | 23 | 0 |

## Los 43 confirmados (con fix mínimo propuesto)

### SnapshotPoller / CPU (#015-#048)
| # | Ubicación | Defecto | Fix mínimo |
|---|-----------|---------|------------|
| 015/065 | SnapshotPoller.cpp:105 | `GetPerformanceInfo` return ignorado → 0 handles/processos/threads publicados como válidos; false "Handle mass release" | check BOOL; en fallo conservar previos + flag inválido |
| 016 | SnapshotPoller.cpp:386 | TOCTOU probe/fetch en tablas TCP/UDP sin retry → 0 conexiones publicado como real; UDP sin reset (stale) | retry en `ERROR_INSUFFICIENT_BUFFER` + flag `tcpTableValid` |
| 017/047 | SnapshotPoller.cpp:176 | `tsc - baseline_.cpuTsc` sin comprobación monótona → underflow ≈2^64 en TSC no invariante | `tsc >= baseline` antes de restar; si no, delta=0 |
| 018/048 | SnapshotPoller.cpp:176 | Primer tick resta baseline 0 → TSC crudo publicado como delta | flag `tscBaselineCaptured_`; tick1 delta=0 |
| 019 | SnapshotPoller.cpp:564 | `gpuTempC` solo se limpia si `gpuPctValid==1` → temp copiada sobrevive a fallo PDH y se consume sin gate | reset incondicional antes de PDH/LHM |
| 026 | SnapshotConsumer.cpp:21 | `ComputeRamPct` en fallo = 0% → riesgo/baseline sin gate (gpu/thermal sí están gateados) | gate en `ramSampleValid && ramTotalBytes > 0` |
| 029 | SnapshotConsumer.cpp:30 | Riesgo CPU (:30) y baseline `cpu.pct` (:104) consumen valor stale si `cpuSampleValid==false` | gate en `cpuSampleValid` |
| 030 | SnapshotConsumer.cpp:258 | `Detect()` sin gate en `processSampleValid` → EntityTracker emite Terminated masivo y re-Created | `if (!processSampleValid) skip Detect` |
| 033 | SnapshotConsumer.cpp:258 | Pasa `sampleCount` (ordinal) como `timestampNs` a `Detect` | pasar `snapshot.collectedAtMonotonicNs` |
| 046 | SnapshotPoller.cpp:153 | `meta.tscPerSec` va a miembro muerto `cpuBaseTscPerSec_`; `cpuTscPerSec`/`cpuBaseClockMhz` = 0 eterno (Validator zeroTsc cada sample, CpuIdentityRule muerto, relay freqMhz:0) | asignar `snapshot.cpuTscPerSec` y `snapshot.cpuBaseClockMhz` |

### Process / Network / Storage / Scheduler (#065-#107)
| # | Ubicación | Defecto | Fix mínimo |
|---|-----------|---------|------------|
| 070 | SnapshotPoller.cpp:229 | `processEnumerationSucceeded=true` con 1er registro; salida de `Process32NextW` sin comprobar; PIDs con OpenProcess denegado → 0 métricas pero sample "válido" | contar denegados; solo válido si exit=ERROR_NO_MORE_FILES y denegados==0 |
| 075 | SnapshotPoller.cpp:423 | `udpConnectionCount` sin reset por tick → fallo re-publica valor previo | reset -1 antes de query; set en éxito |
| 076 | SnapshotPoller.cpp:386 | Fallo 2ª llamada `GetExtendedTcpTable` (crecimiento) → outbound/inbound=0 con `networkSampleValid=true` → false "Firewall drop event" sev18 | flag `tcpTableValid` + retry + gate en la regla |
| 077 | SnapshotPoller.cpp:366 | `lastNetworkIn/OutBytes_` se actualizan aunque la query falle/totales=0 → tick de reconexión publica octetos de vida como tasa | solo commit si query OK y filas>0 |
| 079 | SnapshotPoller.cpp:467 | `tcpRetransmits` solo en `if(NO_ERROR)` sin reset → congelado en "actual" | reset 0 antes; flag |
| 082 | NetworkCollectors.cpp:147 | `static_cast<DWORD>(TransmitLinkSpeed)` trunca UINT64 → enlaces >4.29 Gbps corruptos, falsa saturación | uint64 extremo a extremo |
| 083 | SnapshotPoller.cpp:478 + RenderNetwork.cpp:70 | `dnsPseudo` = latencia ms pero UI la pinta "/s" | renombrar a ms y pintar "ms" |
| 085 | ThermalCollector.cpp:22-37 | `fanCount` no está en el bloque reset y hace `fanCount++` sobre valor copiado → crece 2,4,6,8… | añadir `snapshot.fanCount = 0` al reset |
| 096 | sensors/hardware.c:547-596 | `performance.*` y SMART hardcodeados (smartHealthOk=1) publicados como medidos → DiskStorageRule/OsKernelRule nunca pueden dispararse con verdad | sentinels -1 + flag, o implementar queries |
| 097 | SnapshotPoller.cpp:315 | Baseline disco se actualiza con totales=0 en fallo → siguiente tick buen multiplica por vida | solo si `processSampleValid` |
| 105 | SchedulerCollector.cpp:124 | Buffer fijo 64 sin grow-retry; early-return tras llenar contadores → muestra parcial sin flag | grow-retry + validity por etapa |
| 107 | SnapshotPoller.cpp:496 | `dpc/isrTimePerSec` sin cap de sanidad y baseline commit en fallo → tick de recuperación publica vida/elapsed, falsos alerts sev>300000 | cap como contextSwitches + skip baseline en fallo |

### Security / Kernel / Registry / Power / Firmware (#116-#156)
| # | Ubicación | Defecto | Fix mínimo |
|---|-----------|---------|------------|
| 116 | SecurityCollector.cpp:33,75 | Reset pone `selfSignatureValid=0` rompiendo el contrato tri-estado (-1 = no comprobado) de Snapshot.hpp:208 → Validator `signatureNotChecked` muerto | preservar -1 en reset |
| 126 | OsKernelCollector.cpp:113-126 | Fallo de query → driverCount=0/driverNames={} → OsKernelRule dispara sev6/14 falsos | flag de validez + gate en regla |
| 136 | RegistryCollector.cpp:99,114 | `RegQueryInfoKeyW` return ignorado; fallo RegOpenKeyEx deja 0/0/0 → tormenta falsa "value deletion"/"Run key modification" sev12 | check returns + flag por hive |
| 153 | PowerCollector.cpp:146 | `vt.lVal / 10` interpreta Kelvin como Celsius → Validator "overheating" (>60) se dispara siempre (~296K) | convertir Kelvin→C: `lVal/10 - 273.15` |
| 156 | HardwareBoardCollector.cpp:57-59 | `tpmPresent/Ready/Version=0` en reset solo set en éxito WMI → HardwareSensorsRule sev14/18 falsos | tri-state/flag + gate |

### Config / Settings / Window / Build (#165-#211)
| # | Ubicación | Defecto | Fix mínimo |
|---|-----------|---------|------------|
| 165 | MonixConfig.hpp:332 | `SaveConfigToFile` void sin check de stream → UI toasta "saved" con disco lleno/ini truncado | retornar bool + gate del toast |
| 170 | MonixConfig.hpp:209 | `skip_permission_denied` sin registro + iteradores hermanos sin `error_code` (throw) | iteration con error_code + contar omitidos |
| 172 | MonixConfig.hpp:288 | `stod("nan"/"inf")` aceptado en load → `fontScale=nan` → UB cast en FontManager.cpp:106 | `isfinite` + rango en load |
| 174 | HistoryAppend.cpp:14 | Hilo telemetría lee `config_` sin `configMutex_` frente a LoadConfig que asigna struct no-POD → UB | usar snapshot `GetConfig()` |
| 179 | MonixConfig.hpp:288 | `RegistryLoadSetting` return descartado → typo en ini silencioso y F5 loguea "reloaded" | log de claves rechazadas |
| 182 | SettingSerializer.cpp:583 | rangos declarados (SettingDefs) nunca aplicados en load → `frame_interval_ms=0` = flood SetTimer; `delay_ms` gigante = wrap | clamp a rangeMin/Max en load |
| 184 | SettingHelpers.cpp:46 | `AdjustSetting(config_,…)` muta `config_` sin `configMutex_` frente a lectores shared_lock → data race | unique_lock como Hotkeys.cpp:129 |
| 195 | RendererBootstrap.cpp:52-94 | Publica "Vulkan active" y `available=true` antes de init fallible; fallo sin rollback/retry → atascado en GDI con status mintiendo | set initFailed/rollback + PushLog |
| 202 | TelemetryThread.cpp:112,119 | `baseDelay*5` UINT sin clamp superior → wrap a 4ms (poll storm) o loop `elapsed+=10` eterno | clamp [75,5000] + math 64-bit |
| 205 | main.cpp:31-38 | `--test` retorna 0 incondicional → CI nunca ve fallos | return FailedCount() |
| 206 | test_runtime.cpp:792 | exit code = total tests → run OK sale ≠0 | return failed count |
| 210 | build.ps1:106-185 | discovery con `-ErrorAction SilentlyContinue` sin validación → archivo ausente = link incompleto con "Build succeeded" | quitar SilentlyContinue en inputs requeridos + asserts de conteo; scan tests `-Recurse` |
| 211 | build.ps1:477-492 | temp (zip/extractDir/build-temp.bat) solo borrados en éxito → fuga en error paths | try/finally |

## Candidatos RUNTIME-ONLY
- #090 (Thermal: distinción WBEM mid-enumeración vs fin requiere fault injection).

## Duplicados internos (fix único, cierra 2)
- #015 ≡ #065 · #016 ≈ #076 · #017 ≡ #047 · #018 ≡ #048

## Estado de corrección

### Batch 1 — aplicado (build 0 avisos W4; tests 19/19 pipeline+anomaly, megadrive 2/4 por `slangc.exe` preexistente)
| # | Estado |
|---|--------|
| 015/065 | aplicado — `if (GetPerformanceInfo(...))`; en fallo se conservan los valores copiados |
| 016/076 | aplicado — retry ×3 en `ERROR_INSUFFICIENT_BUFFER` + campo `Snapshot::tcpTableValid` + gates en NetworkTrafficRule (deltas, firewall-drop sev18, portScan, networkPressure) |
| 017/047 | aplicado — `tsc >= baseline` (incluye el guard de `c1b34ed`) |
| 018/048 | aplicado — miembro `tscBaselineCaptured_`; tick1 delta=0 |
| 019 | aplicado — reset `gpuTempC`/`gpuTempEstimated` incondicional antes de LhmApply |
| 046 | aplicado — `snapshot.cpuTscPerSec`/`cpuBaseClockMhz = tscPerSec/1e6` en primer tick; miembro muerto `cpuBaseTscPerSec_` eliminado; `CpuMeta` zero-init |
| 070 | aplicado — éxito = `GetLastError() == ERROR_NO_MORE_FILES` tras el loop |
| 075 | aplicado — `udpConnectionCount = -1` pre-query + gate `>=0` en la regla |
| 077 | aplicado — commit solo si `GetIfTable` OK y totales>0; `lastNetSampleOk_` + tasas=0 en fallo |
| 079 | aplicado — `tcpRetransmits = 0` antes de `GetTcpStatistics` |
| 083 | aplicado — label "ms"/"n/a" en RenderNetwork.cpp:70 |
| 097 | aplicado — commit solo si `processSampleValid` y totales>0; `lastDiskSampleOk_` + tasas=0 en fallo |
| 107 | aplicado — heurística `schedulerOk`; cap `max(1, cpuLogicalCpus)*1e7` con publicación 0 si implausible; reset dpc/isr en else; baseline commit gateado |

**Desviaciones respecto al fix mínimo propuesto:**
- **#015:** sin flag de validez nuevo — no hay consumidor y un delta=0 ya evita el falso "Handle mass release"; en fallo se conservan los valores previos copiados.
- **#070:** NO se gatea con `denegados==0` — csrss/System/protegidos deniegan `PROCESS_VM_READ` de forma permanente, lo que dejaría `processSampleValid` false para siempre y muere detect/health.
- **#083:** solo fix de label; el rename `dnsPseudo` → `dnsLatencyMs` (6 sitios) queda diferido como opcional.
- **#077/#097:** además del gate de commit se añadió el patrón `lastXSampleOk_` con tasas=0 en fallo, para eliminar también el pico del tick de recuperación.
- **#105** (grow-retry SchedulerCollector) queda para Batch 3; Batch 1 ya es seguro solo gracias a la heurística `schedulerOk`.

### Batch 2 — aplicado (build 0 avisos W4; tests 19/19 pipeline+anomaly, megadrive 2/4 por `slangc.exe` preexistente)
| # | Estado |
|---|--------|
| 026 | aplicado — risk RAM gateado en `ramSampleValid && ramTotalBytes>0`; baseline `memory.usedPct` gateada igual; delta de RAM exige ambos samples válidos |
| 029 | aplicado — risk CPU gateado en `cpuSampleValid`; baseline `cpu.pct` gateada; delta CPU exige ambos samples válidos |
| 030 | aplicado — `processDetector.Detect` solo se invoca si `processSampleValid` (evita Terminated masivo + re-Created); `OnChangeSet` se sigue llamando (no-op con cambios vacíos) |
| 033 | aplicado — Detect recibe `snapshot.collectedAtMonotonicNs` (QPC ns) en vez de `sampleCount`; alineado con el precedente de StateStore.cpp:9 |
| 174 | aplicado — `AppendHistoryPoint` usa snapshot `GetConfig()` (copia bajo `shared_lock`) para `analyticsHistoryEnabled` y `historyCapacity` |
| 184 | aplicado — `MonixApp::AdjustSetting` muta `config_` bajo `unique_lock<shared_mutex>(configMutex_)` (patrón Hotkeys.cpp:129); lock liberado antes de `CommitSettingMutation`/`SaveConfig` (sin deadlock: ningún llamante sostiene `configMutex_` y `AdjustSetting.hpp` no toma locks internos) |

### Batch 3 — aplicado (build 0 avisos W4; tests 19/19 pipeline+anomaly, megadrive 2/4 por `slangc.exe` preexistente)
| # | Estado |
|---|--------|
| 082 | aplicado — uint64 extremo a extremo: `netAdapterSpeeds`/`adapterSpeeds` ahora `std::set<uint64_t>` en Snapshot, TelemetryBaselines y NetworkState; `speed = a->TransmitLinkSpeed` sin cast a DWORD |
| 085 | aplicado — `snapshot.fanCount = 0` añadido al bloque reset de ThermalCollector |
| 096 | aplicado (opción "sentinels") — `hardware.c` publica `smartHealthOk=-1`, `diskQueueLength/readLatencyMs/writeLatencyMs=-1.0` en vez de fabricar `1`/`0`; defaults de Snapshot alineados a `-1.0`; Validator ignora el centinela `-1` exacto en los tres checks `negative`. Las reglas no necesitan gate (todos sus thresholds son `>`/`>=` superiores o `==0`, que excluyen `-1`). Nota: IOPS/bytes siguen en 0 (uint64 no admite -1) y solo producen falsos negativos; implementar queries reales queda como mejora opción B |
| 105 | aplicado — grow-retry en SchedulerCollector para class8 y class5 (reintento ×8 ante `STATUS_INFO_LENGTH_MISMATCH=0xC0000004`, tope 64 MB) + validez por etapa `schedulerSampleValid`/`threadCountsSampleValid`; `SnapshotPoller.schedulerOk` ahora usa el flag (dejó de ser heurística `>0`); `processorQueueLength=-1` cuando la etapa de hilos es inválida (gates automáticos vía `<0` en ThreadSchedulingRule/CpuPressureRule) + gate explícito en OsKernelRule #22 y ThreadSchedulingRule #23 |
| 116 | aplicado — reset de `selfSignatureValid` a `-1` (contrato tri-estado de Snapshot.hpp) |
| 126 | aplicado — flag `driverListSampleValid` (false en reset, true solo con `EnumDeviceDrivers` exitoso) + gates en OsKernelRule checks 2/3/4/5/24 (ambos lados) |
| 136 | aplicado — returns de `RegOpenKeyExW`/`RegQueryInfoKeyW` verificados en las 17 hives + `HKCU\Environment`; bit `regHiveValidBits` (enum `RegHiveBit`, 18 bits) por hive; `FILE_NOT_FOUND` = clave ausente legítima → válida con ceros; cualquier otro error → bit apagado; `hiveOk()` gatea los 15 checks de RegistryConfigRule (current y prev). Fuera de alcance (no citados): `regHashEnvPath` (write-on-success ya existe), `envVarCount`, `startupFolderCount` |
| 153 | aplicado — Kelvin→Celsius `lVal/10.0 - 273.15` (WMI `Win32_Battery.Temperature` es deciKelvin); `Normalizer` ya recorta `< -1` a `-1` |
| 156 | aplicado — `tpmPresent/Ready/Version` a `-1` en reset (tri-state); query WMI sin instancia → `tpmPresent=0` (comprobado, ausente); `tpmReady` solo `0/1` con `VT_BOOL`; gate en HardwareSensorsRule #14 exige ambos lados comprobados; #15 no necesita gate porque `==0/==1` ya implican "comprobado" |

### Batch 4 — aplicado (build 0 avisos W4; tests 19/19 pipeline+anomaly, megadrive 2/4 por `slangc.exe` preexistente)
| # | Estado |
|---|--------|
| 165 | aplicado — `SaveConfigToFile` retorna `bool` (`false` si no abre el stream; `close()` + `!fail()` al final, detecta disco lleno/flush fallido); `MonixApp::SaveConfig` retorna el resultado y `CommitSettingMutation` solo muestra el toast "saved" si la escritura tuvo éxito |
| 170 | aplicado — scan de `Shaders` con `recursive_directory_iterator(error_code)` (sin throw) y contador `AppPaths::shaderScanOmitted` (error de entry + abort por `iterEc` + error de `exists`) logueado con `PushLog WARNING`; `ScanFontDirectory`, el scan de `borders` y `HasRepoMarkers` pasados a `error_code` (iteradores hermanos sin throw) |
| 172 | aplicado — en `RegistryLoadSetting` los `Double` no finitos (`nan`/`inf`) se rechazan (`return false`, mantiene el default) antes de cualquier cast; `isfinite` va antes del clamp (clamp de nan devuelve nan) |
| 179 | aplicado — `LoadConfigFromFile` recolecta `rejectedKeys` (out-param opcional `std::vector<std::string>*`); `MonixApp::LoadConfig` hace `PushLog WARNING "Rejected config keys: ..."` (guardado con `logManager_`), visible también en F5 en vez de solo "reloaded" |
| 182 | aplicado — pre-clamp genérico en `RegistryLoadSetting` por `SettingDef.rangeMin/rangeMax` para Int/UInt/Double (re-emite el string normalizado solo si el valor sale de rango; in-range intacto = sin drift de parseo); elimina `frame_interval_ms=0` (flood SetTimer) y `delay_ms` gigante (wrap). Los casos enum ya hacían `std::clamp` (ThemeMode/FrameTargetFps/ProcessPriority) |
| 202 | aplicado — `baseDelay` en `uint64` con `clamp[75,5000]`, factores ×5/×3/×2 en math 64-bit y `delay` final `clamp[75,5000]` (sin wrap UINT a 4ms, sin loop `elapsed+=10` eterno) |
| 205 | aplicado — `test_runner.hpp::failedCount()`; `--test` retorna fallos de pipeline + fallos de megadrive (cada runner limpia resultados con `clearResults()`, se captura entre llamadas) en vez de `return 0` incondicional |
| 206 | aplicado — `runVulkanRuntimeTests` retorna `failedCount()` en vez de `allResults().size()` (un run con todo OK no salía con 0) |
| 210 | aplicado — quitado `-ErrorAction SilentlyContinue` en todos los inputs requeridos de discovery (`src\core`, `tests\core`, directorios `src\native` y `Get-Item` puntuales de TelemetryThread/ScramEngine/AutoUpdater, `ui\render`, `collectors`); scans de tests con `-Recurse`; asserts de conteo on-disk vs seleccionado para `src\core` y `tests\core` que abortan el build con `throw` |
| 211 | aplicado — `try/finally` alrededor de `build-temp.bat` (Set-Content/invoke/throw) y `finally` por-dependencia en el loop NuGet (zip/extractDir movidos antes del `try`, limpieza con `Test-Path` en `finally`) |

- **Nota #205:** `Monix.exe --test` ahora sale con código = nº de tests fallidos (2 en un entorno sin `slangc.exe`); los scripts/CI deben leer el exit code.
