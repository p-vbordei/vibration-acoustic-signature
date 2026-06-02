# Dashboard

React + Vite + TypeScript SPA for the transformer vibration fleet. Shows each
device's live status, vibration spectrum, harmonic trends, and alerts — over the
backend REST + WebSocket API. Charts use [uPlot](https://github.com/leeoniya/uPlot).

## Develop

```bash
cd dashboard
npm install
npm run dev          # http://localhost:5173
```

Vite proxies `/api` → `http://localhost:8000` and `/ws` → `ws://localhost:8000`,
so run the backend on :8000 alongside. Point the firmware (or a test publisher)
at the same MQTT broker and the fleet appears automatically.

## Test & build

```bash
npm run test         # vitest — pure logic (lib/status)
npm run build        # tsc --noEmit + vite build -> dist/
```

## Layout

- `lib/status.ts` — pure helpers (status→class/label, harmonic labels, formatting); unit-tested.
- `api.ts` / `types.ts` — typed REST client + WS opener for the v1 contract.
- `hooks/useLive.ts` — seeds from REST, then updates from the live WebSocket.
- `components/` — `FleetList`, `StatusBanner`, `SpectrumChart` (harmonic gridlines),
  `TrendChart` (100/200/300 Hz over time), `AlertList`.

## Production

`npm run build` emits a static bundle in `dist/`. Serve it behind a reverse proxy
that routes `/api` and `/ws` to the backend (same-origin), or extend the backend to
serve the static files.
