# Dashboard Implementation Plan

> Pure logic via TDD (vitest). UI verified by `tsc` + `vite build`.

**Goal:** A web dashboard showing the transformer fleet, each device's live status, live vibration spectrum, harmonic-amplitude trends, and alerts — consuming the backend REST + WebSocket API.

**Architecture:** React + Vite + TypeScript SPA. A pure `lib/status.ts` (status→color/label, harmonic labels, score formatting) is unit-tested with vitest. `api.ts` wraps REST + WS. Components are thin views over fetched/live data; uPlot renders spectrum + trend charts. Plain hand-written CSS (dark theme) — no CSS framework, for a deterministic build.

**Tech Stack:** React 18, Vite 6, TypeScript 5, uPlot 1.6, vitest.

## File Structure
```
dashboard/
  package.json  vite.config.ts  tsconfig.json  tsconfig.node.json  index.html
  src/
    main.tsx  App.tsx  index.css  types.ts  api.ts
    lib/status.ts  lib/status.test.ts        # PURE + tested
    hooks/useLive.ts                          # WS subscription
    components/FleetList.tsx StatusBanner.tsx SpectrumChart.tsx TrendChart.tsx AlertList.tsx
```

## Data types (from backend / contract v1)
- Device: `{device_id, fw, last_status, last_seen, baseline_approved_at}`
- TelemetryRow: `{received_at, status, score, rms, nonharm, h:number[16], top:[{name,z}]}`
- Spectrum: `{received_at, bin_hz, mag:number[]}`
- LiveMsg: `{kind:"connected"|"telemetry"|"alert"|"spectrum", ...}`

## Tasks
1. **Scaffold** — package.json, vite/ts config, index.html, main.tsx, index.css.
2. **lib/status (TDD)** — `statusColor`, `statusLabel`, `harmonicLabel(i)`, `fmtScore`; vitest red→green.
3. **types + api** — typed REST fetchers + `openLive(deviceId, onMsg)` WS helper.
4. **useLive hook** — connect WS, track status/spectrum/trend buffer.
5. **components** — FleetList (status chips), StatusBanner, SpectrumChart (uPlot, harmonic gridlines), TrendChart (uPlot, key harmonic trends), AlertList.
6. **App** — fleet + selected-device detail; wire REST + live.
7. **Verify** — `npm run test` (vitest) + `npm run build` (tsc + vite) both pass.

## Notes
- uPlot is imperative: wrap each chart in a component with a ref + useEffect, destroy on unmount, update via `setData`.
- Dev proxy: Vite proxies `/api` and `/ws` to `http://localhost:8000` so the SPA and backend share an origin in dev.
