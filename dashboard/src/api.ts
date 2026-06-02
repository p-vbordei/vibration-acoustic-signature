import type { Device, TelemetryRow, Spectrum, AlertRow, LiveMsg } from './types'

const API = '/api'

async function get<T>(path: string): Promise<T> {
  const r = await fetch(`${API}${path}`)
  if (!r.ok) throw new Error(`${r.status} ${r.statusText}`)
  return (await r.json()) as T
}

export const api = {
  devices: () => get<Device[]>('/devices'),
  telemetry: (id: string, limit = 200) =>
    get<TelemetryRow[]>(`/devices/${id}/telemetry?limit=${limit}`),
  latestSpectrum: (id: string) => get<Spectrum>(`/devices/${id}/spectrum/latest`),
  alerts: (id: string, limit = 50) => get<AlertRow[]>(`/devices/${id}/alerts?limit=${limit}`),
  approveBaseline: (id: string) =>
    fetch(`${API}/devices/${id}/baseline/approve`, { method: 'POST' }).then((r) => r.json()),
}

/** Open the live WebSocket for a device; returns a disposer that closes it. */
export function openLive(deviceId: string, onMsg: (m: LiveMsg) => void): () => void {
  const proto = location.protocol === 'https:' ? 'wss' : 'ws'
  const ws = new WebSocket(`${proto}://${location.host}/ws/devices/${deviceId}/live`)
  ws.onmessage = (e) => {
    try {
      onMsg(JSON.parse(e.data) as LiveMsg)
    } catch {
      /* ignore malformed frames */
    }
  }
  return () => ws.close()
}
