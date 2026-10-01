# Monix — Ronda de auditoría ampliada: 200 candidatos de bug

**Fecha:** 2026-10-01  
**Repositorio:** `belfegor442/Monix-31ago-stable`  
**Rama auditada:** `fix/anomaly-thresholds`  
**Informe principal:** [MONIX_STABILIZATION_REPORT_2026-10-01.md](MONIX_STABILIZATION_REPORT_2026-10-01.md)

> **Importante:** esta ronda registra 200 candidatos de auditoría, organizados por subsistema y modo de fallo. No se presentan como 200 bugs confirmados: confirmarlos requiere localizar el flujo exacto, comprobar las condiciones y reproducirlos o demostrar el defecto por análisis de código. No se marcará un candidato como bug real solo para alcanzar una cuota. Los hallazgos confirmados se trasladarán al informe principal con evidencia concreta.

## Convenciones
- Cada entrada conserva la estructura solicitada: **Detail**, **Solution**, **Rules and validation parameters of fixes**.
- «Candidato pendiente» significa que debe comprobarse en el código o reproducirse antes de considerarlo un bug confirmado.
- Las pruebas que necesitan Windows, hardware o dependencias externas permanecen pendientes hasta ejecutarse en ese entorno.

## #015 {SnapshotPoller: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #016 {SnapshotPoller: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #017 {SnapshotPoller: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #018 {SnapshotPoller: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #019 {SnapshotPoller: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #020 {SnapshotPoller: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #021 {SnapshotPoller: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #022 {SnapshotPoller: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #023 {SnapshotPoller: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #024 {SnapshotPoller: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (polling, sampling and native Windows queries): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #025 {SnapshotConsumer: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #026 {SnapshotConsumer: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #027 {SnapshotConsumer: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #028 {SnapshotConsumer: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #029 {SnapshotConsumer: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #030 {SnapshotConsumer: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #031 {SnapshotConsumer: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #032 {SnapshotConsumer: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #033 {SnapshotConsumer: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #034 {SnapshotConsumer: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotConsumer.cpp` (snapshot consumption, baselines, risk and alerting): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #035 {Snapshot schema: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #036 {Snapshot schema: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #037 {Snapshot schema: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #038 {Snapshot schema: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #039 {Snapshot schema: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #040 {Snapshot schema: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #041 {Snapshot schema: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #042 {Snapshot schema: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #043 {Snapshot schema: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #044 {Snapshot schema: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/Snapshot.hpp` (shared telemetry data contract): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #045 {CPU collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #046 {CPU collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #047 {CPU collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #048 {CPU collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #049 {CPU collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #050 {CPU collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #051 {CPU collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #052 {CPU collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #053 {CPU collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #054 {CPU collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/cpu` (CPU counters, timing and feature detection): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #055 {RAM collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #056 {RAM collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #057 {RAM collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #058 {RAM collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #059 {RAM collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #060 {RAM collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #061 {RAM collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #062 {RAM collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #063 {RAM collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #064 {RAM collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/memory` (physical memory totals and availability): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #065 {Process collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #066 {Process collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #067 {Process collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #068 {Process collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #069 {Process collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #070 {Process collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #071 {Process collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #072 {Process collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #073 {Process collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #074 {Process collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/snapshot/SnapshotPoller.cpp` (process enumeration, handles and per-process metrics): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #075 {Network collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #076 {Network collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #077 {Network collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #078 {Network collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #079 {Network collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #080 {Network collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #081 {Network collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #082 {Network collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #083 {Network collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #084 {Network collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/network` (interfaces, TCP tables, latency and throughput): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #085 {Thermal collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #086 {Thermal collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #087 {Thermal collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #088 {Thermal collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #089 {Thermal collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #090 {Thermal collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #091 {Thermal collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #092 {Thermal collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #093 {Thermal collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #094 {Thermal collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/thermal` (temperature sampling and external sensor client): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #095 {Storage collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #096 {Storage collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #097 {Storage collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #098 {Storage collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #099 {Storage collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #100 {Storage collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #101 {Storage collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #102 {Storage collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #103 {Storage collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #104 {Storage collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/storage` (disk enumeration, capacity and throughput): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #105 {Scheduler collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #106 {Scheduler collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #107 {Scheduler collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #108 {Scheduler collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #109 {Scheduler collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #110 {Scheduler collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #111 {Scheduler collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #112 {Scheduler collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #113 {Scheduler collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #114 {Scheduler collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/scheduler` (thread counts and scheduler counters): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #115 {Security collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #116 {Security collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #117 {Security collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #118 {Security collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #119 {Security collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #120 {Security collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #121 {Security collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #122 {Security collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #123 {Security collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #124 {Security collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/security` (security state, permissions and inventories): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #125 {Kernel/OS collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #126 {Kernel/OS collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #127 {Kernel/OS collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #128 {Kernel/OS collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #129 {Kernel/OS collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #130 {Kernel/OS collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #131 {Kernel/OS collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #132 {Kernel/OS collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #133 {Kernel/OS collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #134 {Kernel/OS collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/kernel` (driver inventory and kernel counters): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #135 {Registry collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #136 {Registry collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #137 {Registry collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #138 {Registry collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #139 {Registry collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #140 {Registry collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #141 {Registry collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #142 {Registry collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #143 {Registry collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #144 {Registry collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/registry` (registry queries and environment metadata): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #145 {Power collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #146 {Power collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #147 {Power collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #148 {Power collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #149 {Power collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #150 {Power collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #151 {Power collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #152 {Power collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #153 {Power collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #154 {Power collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/power` (battery state and power plan queries): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #155 {Firmware collector: API failure leaves partial state}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #156 {Firmware collector: Successful empty result confused with failure}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #157 {Firmware collector: Counter rollback/underflow}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #158 {Firmware collector: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #159 {Firmware collector: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #160 {Firmware collector: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #161 {Firmware collector: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #162 {Firmware collector: Invalid numeric values propagate}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #163 {Firmware collector: Unit or epoch mismatch}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #164 {Firmware collector: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `telemetry/collectors/firmware` (SMBIOS and ACPI reads): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #165 {Config loader: API failure leaves partial state}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #166 {Config loader: Successful empty result confused with failure}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #167 {Config loader: Counter rollback/underflow}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #168 {Config loader: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #169 {Config loader: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #170 {Config loader: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #171 {Config loader: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #172 {Config loader: Invalid numeric values propagate}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #173 {Config loader: Unit or epoch mismatch}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #174 {Config loader: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `config/MonixConfig.hpp` (INI parsing, defaults and persistence): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #175 {Settings registry: API failure leaves partial state}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #176 {Settings registry: Successful empty result confused with failure}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #177 {Settings registry: Counter rollback/underflow}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #178 {Settings registry: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #179 {Settings registry: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #180 {Settings registry: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #181 {Settings registry: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #182 {Settings registry: Invalid numeric values propagate}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #183 {Settings registry: Unit or epoch mismatch}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #184 {Settings registry: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `settings/SettingsRegistry.cpp` (setting definitions, validation and defaults): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #185 {Notification queue: API failure leaves partial state}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #186 {Notification queue: Successful empty result confused with failure}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #187 {Notification queue: Counter rollback/underflow}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #188 {Notification queue: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #189 {Notification queue: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #190 {Notification queue: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #191 {Notification queue: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #192 {Notification queue: Invalid numeric values propagate}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #193 {Notification queue: Unit or epoch mismatch}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #194 {Notification queue: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `logging/notify/Notifications.cpp` (queue capacity, duration and notification lifecycle): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #195 {Window lifecycle: API failure leaves partial state}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #196 {Window lifecycle: Successful empty result confused with failure}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #197 {Window lifecycle: Counter rollback/underflow}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #198 {Window lifecycle: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #199 {Window lifecycle: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #200 {Window lifecycle: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #201 {Window lifecycle: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #202 {Window lifecycle: Invalid numeric values propagate}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #203 {Window lifecycle: Unit or epoch mismatch}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #204 {Window lifecycle: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `AppWindowProc.cpp / TelemetryThread.cpp` (window messages, worker synchronization and shutdown): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #205 {Build/test pipeline: API failure leaves partial state}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): On a failed native/API call, the caller may still publish fields already copied from an earlier snapshot or partially updated in this pass. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Reset owned outputs before querying; publish an explicit valid/partial/failed result and do not treat partial output as complete.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #206 {Build/test pipeline: Successful empty result confused with failure}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): An empty collection or zero measurement may be legitimate, but a consumer may infer failure from emptiness or infer success from stale non-empty data. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Represent query success separately from result cardinality; define zero/empty semantics for this specific metric.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #207 {Build/test pipeline: Counter rollback/underflow}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): A counter reset, source restart, process replacement or unexpected lower reading may produce an unsigned underflow or implausible delta. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Check monotonicity before subtraction; reset the baseline and suppress the delta when the source rolls back.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #208 {Build/test pipeline: First sample uses an uninitialized baseline}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): A delta/rate may be calculated before a previous valid sample and elapsed interval exist. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track baseline initialization per counter and emit an unavailable/zero-with-status first delta according to the metric contract.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #209 {Build/test pipeline: Stale value survives an intermittent failure}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): Copy-forward snapshot semantics may make an old value look current when this component is skipped or fails. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Track sampled/valid/last-success time independently; only display retained values as stale when that is an intentional UI policy.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #210 {Build/test pipeline: Partial enumeration reported as complete}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): A query can enumerate some records and then fail or encounter access-denied entries; totals may be presented as exhaustive. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Record enumeration status and partial counts; expose access-denied/omitted-item counts when meaningful.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #211 {Build/test pipeline: Resource handle leaks on early exit}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): Multiple native handles or allocated resources may not be released on every error/continue/exception path. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Use RAII wrappers and single-owner lifetime rules for handles, sockets, COM objects and buffers.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #212 {Build/test pipeline: Invalid numeric values propagate}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): NaN, infinity, negative values or out-of-range percentages may enter baselines, charts, risk scores or logs. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Validate finiteness, range and unit before publishing or feeding calculations; retain a clear invalid reason.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #213 {Build/test pipeline: Unit or epoch mismatch}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): Two code paths may interpret the same field as milliseconds/seconds, bytes/MB, wall-clock/monotonic time or percent/fraction. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Document units in field names/contracts and convert at boundaries exactly once.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

## #214 {Build/test pipeline: Concurrent access or stale snapshot race}

**Detail**  
Audit candidate in `build.ps1 / tests` (source discovery, compilation, test registration and exit status): UI, telemetry, configuration or shutdown paths may read shared state while another thread mutates or destroys it. This is a failure mode to verify, not a confirmed defect unless reproduced.

**Solution**  
Define ownership, lock boundaries and immutable local snapshots; avoid waiting for a worker while holding a lock it needs.

**Rules and validation parameters of fixes**
- Define expected behavior for success, partial result, failure, skipped sample and recovery.
- Add a focused regression test at the narrowest testable boundary; preserve the native integration test where the behavior depends on Windows.
- Record the exact command/environment and distinguish PASS, FAIL and BLOCKED; do not close this candidate from static inspection alone.
- **Status:** pending source-level confirmation and/or reproduction.

