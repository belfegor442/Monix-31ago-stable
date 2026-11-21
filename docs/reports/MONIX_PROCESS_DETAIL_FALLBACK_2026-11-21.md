# Monix process detail selection fallback — 21 November 2026

## Issue

The process panel displays the ten busiest processes. The selected PID could be the Monix process itself by default. When Monix was not in the current Top 10, the view model retained that PID, then the details panel displayed “Proceso no disponible” even though valid process rows were visible.

A similar stale selection could occur after the selected process exits or falls outside the Top 10.

## Change

`DashboardViewModel.UpdateProcesses` now keeps the selected process only while its PID exists in the latest Top 10 snapshot. If it no longer exists, selection moves to the first row of the current sorted process snapshot. If the snapshot is empty, the selected PID becomes zero and the details panel uses its explicit unavailable state.

This prevents a valid Top 10 list from being paired with stale details for a PID that is no longer in the displayed snapshot.

## Validation

- WPF Release build completed with .NET SDK 10.0.404.
- Application launched and responded normally.
- UI Automation confirmed that the startup details resolve to the first displayed process when Monix itself is not among the Top 10.
- The details panel exposed a real PID, priority, working-set memory, CPU percentage and executable description state.
- The previous “Proceso no disponible” startup state was absent.
